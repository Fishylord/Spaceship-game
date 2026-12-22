#include "engine/renderer.h"
#include "base/files.h"

namespace ssg {
namespace {

struct ViewConstants {  // must match shaders/common.slang
    float right[4], up[4], forward[4], grid[4], dust[4], streak[4], size_px[2], unused[2];
};
struct ShipConstants {  // must match shaders/ship.slang
    float rows[3][4], to_clip[3][4], near_m, tint[3];
};
static_assert(sizeof(ViewConstants) <= 128 && sizeof(ShipConstants) <= 128);
constexpr float kNear = 0.1f, kDustBox = 160;
constexpr u32 kDustCount = 1400, kMaxFlames = 8192, kSamples = 4;

ViewConstants constants_of(const View& v, float width, float height, Vec3 streak) {
    ViewConstants c{};
    const Vec3 right = rotate(v.rot, {1, 0, 0}), up = rotate(v.rot, {0, 1, 0}), forward = forward_of(v.rot);
    const float tan_y = std::tan(v.fov_deg * 0.5f * kRadPerDeg);
    auto put = [](float* to, Vec3 a, float w) { to[0] = a.x; to[1] = a.y; to[2] = a.z; to[3] = w; };
    auto wrap = [](double x, double size) { return float(x - std::floor(x / size) * size); };  // keeps small numbers small, however far out we are
    put(c.right, right, tan_y * width / height);
    put(c.up, up, tan_y);
    put(c.forward, forward, kNear);
    put(c.grid, {wrap(v.pos.x, 1000), float(std::clamp(v.pos.y, -1e7, 1e7)), wrap(v.pos.z, 1000)}, 1);
    put(c.dust, {wrap(v.pos.x, kDustBox), wrap(v.pos.y, kDustBox), wrap(v.pos.z, kDustBox)}, kDustBox);
    put(c.streak, streak, 0);
    c.size_px[0] = width;
    c.size_px[1] = height;
    return c;
}

struct Screenshot { u32 width = 1280, height = 720; bool ui = false; std::string path; Json camera; };
struct ReloadAsset { std::string path = "all"; };

Json spread(const std::deque<float>& values) {
    if (values.empty()) return nullptr;
    std::vector<float> s(values.begin(), values.end());
    std::ranges::sort(s);
    auto at = [&](double q) { return std::round(double(s[size_t(q * double(s.size() - 1))]) * 1000) / 1000; };
    return {{"median_ms", at(0.5)}, {"p95_ms", at(0.95)}, {"p99_ms", at(0.99)}, {"worst_ms", at(1)}};
}

}  // namespace

Renderer::Renderer(Gpu& gpu, Access& access, SceneFeed& feed, Window* window)
    : gpu_(gpu), access_(access), feed_(feed), window_(window), shaders_(gpu, access), graph_(gpu), picture_graph_(gpu), camera_(access, feed), input_(access, feed, camera_), ui_(gpu, shaders_, access),
      panels_(gpu, shaders_, access), meshes_(gpu) {
    auto* d = gpu_.device();
    nvrhi::BindingLayoutDesc l;
    l.visibility = nvrhi::ShaderType::All;
    l.bindings = {nvrhi::BindingLayoutItem::PushConstants(0, sizeof(ViewConstants))};
    view_layout_ = d->createBindingLayout(l);
    nvrhi::BindingSetDesc b;
    b.bindings = {nvrhi::BindingSetItem::PushConstants(0, sizeof(ViewConstants))};
    view_set_ = d->createBindingSet(b, view_layout_);
    static_assert(sizeof(ViewConstants) == sizeof(ShipConstants));

    const auto behind = [this](nvrhi::GraphicsPipelineDesc& p, bool write) {  // depth runs from 1 near to 0 far
        p.bindingLayouts = {view_layout_};
        p.renderState.rasterState.multisampleEnable = true;
        p.renderState.depthStencilState.depthTestEnable = true;
        p.renderState.depthStencilState.depthWriteEnable = write;
        p.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Greater;
    };
    const auto glow = [behind](nvrhi::GraphicsPipelineDesc& p) {
        behind(p, false);
        p.renderState.blendState.targets[0].enableBlend().setSrcBlend(nvrhi::BlendFactor::One).setDestBlend(nvrhi::BlendFactor::One).setSrcBlendAlpha(nvrhi::BlendFactor::Zero).setDestBlendAlpha(nvrhi::BlendFactor::One);
    };
    shaders_.add({"sky", "sky.slang", [this](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice*, nvrhi::IShader*) { p.bindingLayouts = {view_layout_}; }});
    shaders_.add({"grid", "grid.slang", [glow](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice*, nvrhi::IShader*) { glow(p); }});
    shaders_.add({"dust", "dust.slang", [glow](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice*, nvrhi::IShader*) { glow(p); p.primType = nvrhi::PrimitiveType::TriangleStrip; }});
    const auto attribute = [](const char* name, nvrhi::Format f, size_t offset, size_t stride) { return nvrhi::VertexAttributeDesc().setName(name).setFormat(f).setOffset(u32(offset)).setElementStride(u32(stride)); };
    shaders_.add({"ship", "ship.slang", [behind, attribute](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice* dev, nvrhi::IShader* vs) {
        behind(p, true);
        const nvrhi::VertexAttributeDesc a[] = {attribute("POSITION", nvrhi::Format::RGB32_FLOAT, offsetof(MeshVertex, position), sizeof(MeshVertex)), attribute("NORMAL", nvrhi::Format::RGB32_FLOAT, offsetof(MeshVertex, normal), sizeof(MeshVertex)),
                                                attribute("COLOR", nvrhi::Format::RGBA8_UNORM, offsetof(MeshVertex, colour), sizeof(MeshVertex))};
        p.inputLayout = dev->createInputLayout(a, 3, vs);
    }});
    shaders_.add({"plume", "plume.slang", [glow, attribute](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice* dev, nvrhi::IShader* vs) {
        glow(p);
        p.primType = nvrhi::PrimitiveType::TriangleStrip;
        nvrhi::VertexAttributeDesc a[] = {attribute("POSITION", nvrhi::Format::RGBA32_FLOAT, offsetof(Flame, place), sizeof(Flame)), attribute("TEXCOORD", nvrhi::Format::RGBA32_FLOAT, offsetof(Flame, along), sizeof(Flame)),
                                          attribute("COLOR", nvrhi::Format::RGBA32_FLOAT, offsetof(Flame, colour), sizeof(Flame))};
        for (auto& x : a) x.setIsInstanced(true);
        p.inputLayout = dev->createInputLayout(a, 3, vs);
    }});
    nvrhi::BufferDesc f;
    f.byteSize = kMaxFlames * sizeof(Flame);
    f.debugName = "flames";
    f.isVertexBuffer = true;
    f.initialState = nvrhi::ResourceStates::VertexBuffer;
    f.keepInitialState = true;
    flame_buffer_ = d->createBuffer(f);
    cmd_ = d->createCommandList();
    panels_.visible = window == nullptr;
    input_.developer_panels = panels_.visible;

    gpu_.crash_details = [this] { return Json{{"passes", graph_.list()}, {"shaders", shaders_.list()}, {"frame", frames_}, {"size", {gpu_.width(), gpu_.height()}}}; };
    gpu_.let_go_of_screen = [this] { graph_.begin(); };
    access_.publish("/render/device", gpu_.adapter());

    using K = CommandKind;
    {
        auto c = access_.commands.add<Screenshot>("render.screenshot", K::Session, "Draws one picture, saves it as a PNG and returns its path with brightness numbers. The player's view is untouched.");
        c.arg("width", &Screenshot::width).range(64, 7680);
        c.arg("height", &Screenshot::height).range(64, 4320);
        c.arg("ui", &Screenshot::ui).doc("also draw the panels");
        c.arg("camera", &Screenshot::camera).doc("{'follow': ship}, {'orbit': ship, 'distance_m', 'az_deg', 'el_deg'}, {'frame': [ships]} or empty for the player's own view");
        c.arg("path", &Screenshot::path).doc("where to save it, inside the project; empty picks a name in runs/screenshots");
        c.example({{"width", 1280}, {"height", 720}}).see({"/render/graph"}).on_host();
        c.check([](Context&, const Screenshot& a) {
            if (!a.path.empty() && (!a.path.ends_with(".png") || !inside_project(project_root() / a.path))) return fail("bad_argument", "'path' should be a .png file inside the project.", "path");
            return ok();
        });
        c.apply([this](Context&, const Screenshot& a) {
            const double start = seconds_since_start();
            if (Result r = camera_.view_for(a.camera, float(a.width) / float(a.height)); !r) return r;
            const auto image = take_picture(a.width, a.height, a.ui, camera_.made);
            if (!image) return fail("device_lost", "The graphics card stopped working. See /render/crash/last.");
            static u32 count = 0;
            const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
            const fs::path file = a.path.empty() ? runs_dir("screenshots") / std::format("{:%Y%m%d-%H%M%S}-{:03}.png", now, ++count % 1000) : project_root() / a.path;
            std::error_code ec;
            fs::create_directories(file.parent_path(), ec);
            if (!save_png(file, *image)) return fail("io_failed", std::format("Cannot write {}.", shown_path(file)));
            return ok({{"file", shown_path(file)}, {"width", a.width}, {"height", a.height}, {"stats", image_stats(*image)}, {"ms", std::round((seconds_since_start() - start) * 10000) / 10}});
        });
    }
    {
        auto c = access_.commands.add<ReloadAsset>("asset.reload", K::Session, "Compiles the shaders again and swaps them in. A shader with a mistake keeps its last good version.");
        c.arg("path", &ReloadAsset::path).doc("'all' or a file in shaders/");
        c.example({{"path", "all"}}).raises({"asset.reloaded", "render.shader_failed"}).see({"/render/shaders"}).on_host();
        c.check([](Context&, const ReloadAsset& a) {
            if (a.path != "all" && !(a.path.starts_with("shaders/") && a.path.ends_with(".slang"))) return fail("bad_argument", "'path' should be 'all' or a .slang file in shaders/.", "path");
            return ok();
        });
        c.apply([this](Context&, const ReloadAsset&) {
            const auto problems = shaders_.reload_now();
            if (problems.empty()) return ok({{"shaders", shaders_.list()}});
            Result r = fail("shader_failed", std::format("{}:{}: {}", problems[0].file, problems[0].line, problems[0].message));
            Json all = Json::array();
            for (const auto& p : problems) all.push_back({{"file", p.file}, {"line", p.line}, {"message", p.message}});
            r.error->detail = {{"problems", all}};
            return r;
        });
    }
}

void Renderer::add_scene(Graph& graph, Tex target, const View& view, std::vector<Flame>& flames) {
    const nvrhi::TextureDesc desc = graph.texture(target) ? graph.texture(target)->getDesc() : graph.desc(target);  // a copy: the list grows below
    const float w = float(desc.width), h = float(desc.height);
    const Scene& scene = feed_.scene();
    const Tex colour = graph.create("scene", desc.width, desc.height, nvrhi::Format::RGBA8_UNORM, kSamples);
    const Tex depth = graph.create("depth", desc.width, desc.height, nvrhi::Format::D32, kSamples);

    // The dust streaks with the speed of the ship we ride on.
    Vec3 streak;
    if (const SceneShip* s = scene.find(input_.ship); s && !scene.paused && camera_.mode != CameraMode::Free) streak = to_float(s->velocity * (-1.0 / 90));
    const ViewConstants v = constants_of(view, w, h, streak);

    struct Item { const Meshes::Mesh* mesh; ShipConstants constants; };
    auto items = std::make_shared<std::vector<Item>>();
    const Vec3 right = rotate(view.rot, {1, 0, 0}), up = rotate(view.rot, {0, 1, 0}), forward = forward_of(view.rot);
    for (const SceneShip& s : scene.ships) {
        const Pose p = feed_.pose(s, s.path == input_.ship);
        const Vec3 at = to_float(p.pos - view.pos);
        const float ahead = dot(at, forward);
        if (ahead < -s.type->radius_m || s.type->radius_m / std::max(ahead, 1.f) * h / v.up[3] < 0.3f) continue;  // behind us, or far too small to see
        const Vec3 x = rotate(p.rot, {1, 0, 0}), y = rotate(p.rot, {0, 1, 0}), z = rotate(p.rot, {0, 0, 1});
        if (s.path != view.hide) {
            ShipConstants c{};
            const float rows[3][4] = {{x.x, y.x, z.x, at.x}, {x.y, y.y, z.y, at.y}, {x.z, y.z, z.z, at.z}};
            std::memcpy(c.rows, rows, sizeof rows);
            const float clip[3][4] = {{right.x / v.right[3], right.y / v.right[3], right.z / v.right[3], 0}, {up.x / v.up[3], up.y / v.up[3], up.z / v.up[3], 0}, {forward.x, forward.y, forward.z, 0}};
            std::memcpy(c.to_clip, clip, sizeof clip);
            c.near_m = kNear;
            c.tint[0] = c.tint[1] = c.tint[2] = 1;
            items->push_back({&meshes_.of(*s.type, cmd_), c});
        }
        for (const SceneEngine& e : s.engines) {
            if (std::abs(e.output_frac) < 0.02f || flames.size() + 2 > kMaxFlames) continue;
            const Vec3 place = at + rotate(p.rot, e.pos_m), back = rotate(p.rot, e.axis) * -1.f;
            // In reverse the flame is turned round: it leaves forwards and outwards past the nozzle.
            const Vec3 aside = rotate(p.rot, normalized(Vec3{e.pos_m.x, e.pos_m.y, 0} + Vec3{0, 1e-3f, 0}));
            const Vec3 out = e.output_frac > 0 ? back : normalized(back * -0.8f + aside * 0.6f);
            const float power = std::sqrt(std::abs(e.output_frac)), size = std::cbrt(e.force_max_n / 150e3f);
            const float reach = (e.thruster ? 1.6f : e.output_frac > 0 ? 7.f : 4.5f) * size * power, radius = (e.thruster ? 0.16f : 0.42f) * size, glow = (e.thruster ? 0.35f : 1.f) * power;
            const Vec3 c = e.thruster ? Vec3{0.45f, 0.6f, 0.85f} : e.output_frac > 0 ? Vec3{1.f, 0.42f, 0.22f} : Vec3{0.45f, 0.65f, 1.f};
            flames.push_back({{place.x, place.y, place.z, radius}, {out.x * reach, out.y * reach, out.z * reach, 0}, {c.x * glow, c.y * glow, c.z * glow, 1}});
            flames.push_back({{place.x, place.y, place.z, radius * (e.thruster ? 1.6f : 2.2f)}, {0, 0, 0, 1}, {c.x * glow, c.y * glow, c.z * glow, 1}});
        }
    }
    if (!flames.empty()) cmd_->writeBuffer(flame_buffer_, flames.data(), flames.size() * sizeof(Flame));

    const auto start = [=, this, &graph](nvrhi::ICommandList* cmd, const char* shader, bool with_depth, nvrhi::IBuffer* vertices = nullptr) {
        auto* frame = with_depth ? graph.framebuffer(colour, depth) : graph.framebuffer(colour);
        nvrhi::GraphicsState state;
        state.pipeline = shaders_.pipeline(shader, frame);
        state.framebuffer = frame;
        state.bindings = {view_set_};
        if (vertices) state.vertexBuffers = {{vertices, 0, 0}};
        state.viewport.addViewportAndScissorRect(nvrhi::Viewport(w, h));
        cmd->setGraphicsState(state);
    };
    graph.add({"sky", {}, {colour}, [=](nvrhi::ICommandList* cmd) { start(cmd, "sky", false); cmd->setPushConstants(&v, sizeof v); cmd->draw(nvrhi::DrawArguments().setVertexCount(3)); }});
    graph.add({"ships", {colour}, {colour, depth}, [=, &graph](nvrhi::ICommandList* cmd) {
        cmd->clearDepthStencilTexture(graph.texture(depth), nvrhi::AllSubresources, true, 0, false, 0);
        for (const Item& i : *items) { start(cmd, "ship", true, i.mesh->vertices); cmd->setPushConstants(&i.constants, sizeof i.constants); cmd->draw(nvrhi::DrawArguments().setVertexCount(i.mesh->count)); }
    }});
    graph.add({"glow", {colour, depth}, {colour}, [=, this, count = u32(flames.size())](nvrhi::ICommandList* cmd) {
        start(cmd, "grid", true);
        cmd->setPushConstants(&v, sizeof v);
        cmd->draw(nvrhi::DrawArguments().setVertexCount(3));
        start(cmd, "dust", true);
        cmd->setPushConstants(&v, sizeof v);
        cmd->draw(nvrhi::DrawArguments().setVertexCount(4).setInstanceCount(kDustCount));
        if (!count) return;
        start(cmd, "plume", true, flame_buffer_);
        cmd->setPushConstants(&v, sizeof v);
        cmd->draw(nvrhi::DrawArguments().setVertexCount(4).setInstanceCount(count));
    }});
    graph.add({"resolve", {colour}, {target}, [=, &graph](nvrhi::ICommandList* cmd) { cmd->resolveTexture(graph.texture(target), nvrhi::AllSubresources, graph.texture(colour), nvrhi::AllSubresources); }});
}

void Renderer::handle_input(double dt) {
    if (window_) {
        const bool hold = !input_.mouse_free && window_->focused();
        window_->hold_mouse(hold);
        for (const InputEvent& e : window_->take_events()) {
            if (e.kind == InputEvent::Focus && !e.down) { input_.lose_focus(); continue; }
            if (hold) { if (e.kind != InputEvent::MousePlace && e.kind != InputEvent::Text) input_.feed(e); continue; }
            // The pointer is free: screens first, since they are on top, then panels, then the keys that still make sense.
            const bool used = ui_.feed(e) || panels_.feed(e);
            if (e.kind == InputEvent::Key && (!used || !e.down)) input_.feed(e);
            if (e.kind == InputEvent::Button && e.down && e.code == 0 && !used) input_.mouse_free = false;  // clicking the view flies again
        }
    }
    input_.update(dt);
    panels_.visible = input_.developer_panels;
    ui_.ship = input_.ship;
}

// The aim point, the nose and where the ship is really going. Drawn each frame from the newest mouse position.
void Renderer::draw_markers() {
    const Scene& scene = feed_.scene();
    const View& view = camera_.view();
    const float w = float(gpu_.width()), h = float(gpu_.height()), tan_y = std::tan(view.fov_deg * 0.5f * kRadPerDeg), s = h / 1080;
    auto on_screen = [&](Vec3 d) -> std::optional<std::pair<float, float>> {
        const Vec3 p = rotate(conjugate(view.rot), d);
        if (p.z > -0.01f * length(d)) return std::nullopt;
        return std::pair{w * 0.5f + p.x / -p.z / tan_y * h * 0.5f, h * 0.5f - p.y / -p.z / tan_y * h * 0.5f};
    };
    const SceneShip* own = scene.find(input_.ship);
    if (own && camera_.mode != CameraMode::Free) {
        const Pose p = feed_.pose(*own, true);
        const Vec3 nose = forward_of(p.rot);
        if (const auto at = on_screen(nose)) panels_.cross(at->first, at->second, 9 * s, 0xffdbe6f0);
        if (const auto at = on_screen(input_.aim.value_or(nose))) panels_.ring(at->first, at->second, 15 * s, 0xffffb758, 2 * s);
        if (length(own->velocity) > 5) {
            const Vec3 going = to_float(normalized(own->velocity));
            if (const auto at = on_screen(going)) panels_.diamond(at->first, at->second, 8 * s, 0xff70e08a);
        }
    }
    std::vector<std::pair<float, float>> taken;  // so that labels never lie on top of each other
    for (const SceneShip& o : scene.ships) {
        if (o.path == input_.ship) continue;
        const Vec3 d = to_float(feed_.pose(o, false).pos - view.pos);
        const auto at = on_screen(d);
        if (!at) continue;
        const float far = length(d), size = o.type->radius_m / far / tan_y * h * 0.5f;
        const std::string distance = far < 1000 ? std::format("{:.0f} m", far) : std::format("{:.1f} km", far / 1000);
        if (size < 10 * s) panels_.ring(at->first, at->second, 10 * s, 0x90dbe6f0, 1);
        const float y = at->second + std::max(std::min(size * 0.35f, h * 0.3f), 10 * s) + 6 * s;
        if (std::ranges::any_of(taken, [&](const auto& t) { return std::abs(t.first - at->first) < 110 * s && std::abs(t.second - y) < 20 * s; })) continue;
        taken.emplace_back(at->first, y);
        panels_.label(at->first, y, std::format("{}  {}", o.path.substr(o.path.rfind('/') + 1), distance), 0xb0dbe6f0);
    }
    std::string clock;
    if (scene.paused) clock = "Paused";
    else if (std::abs(scene.speed - 1) > 1e-6 || std::abs(scene.achieved - scene.speed) > 0.05 * scene.speed + 0.03) clock = std::format("{:g}x ({:.2f} actual)", scene.speed, scene.achieved);
    if (!clock.empty()) panels_.label(w * 0.5f, 18 * s, clock, 0xffffffff);
    if (window_ && !window_->holding_mouse()) panels_.label(w * 0.5f, 42 * s, "Mouse free: click the view or press Esc to fly", 0xffdbe6f0);
    else if (input_.decoupled()) panels_.label(w * 0.5f, 42 * s, "Decoupled", 0xff47b3ff);
    else if (input_.drifting()) panels_.label(w * 0.5f, 42 * s, "Drift", 0xff47b3ff);

    const double now = seconds_since_start();
    for (auto& e : feed_.take_events()) if (e.subject.empty() || e.subject.starts_with(input_.ship)) messages_.emplace_back(now + 5, std::move(e.text));
    while (!messages_.empty() && (messages_.front().first < now || messages_.size() > 6)) messages_.pop_front();
    float y = h * 0.14f;
    for (const auto& [until, text] : messages_) { panels_.label(w * 0.5f, y, text, 0xff47b3ff); y += 22 * s; }
}

void Renderer::frame() {
    gpu_.guard("frame", [this] { draw_frame(); });
}

std::optional<Image> Renderer::take_picture(u32 width, u32 height, bool ui, const View& view) {
    std::optional<Image> image;
    if (!gpu_.guard("screenshot", [&] { image = draw_picture(width, height, ui, view); })) return std::nullopt;
    return image;
}

void Renderer::draw_frame() {
    shaders_.swap_if_ready();
    nvrhi::ITexture* back = gpu_.begin_frame();  // waits; so the state, mouse and keys read below are as new as they can be
    const double now = seconds_since_start(), ms = (now - last_) * 1000;
    last_ = now;
    frame_ms_.push_back(float(ms));
    if (frame_ms_.size() > 600) frame_ms_.pop_front();

    graph_.collect_times();
    feed_.begin_frame(now);
    camera_.ship = input_.ship.empty() ? camera_.ship : input_.ship;
    handle_input(std::min(ms / 1000, 0.1));
    camera_.update(std::min(ms / 1000, 0.1), input_.aim);
    panels_.begin(ms);
    draw_markers();
    panels_.build(ms, graph_.times(), feed_.scene(), input_.ship);
    ui_.update(gpu_.width(), gpu_.height());
    graph_.begin();
    const Tex target = back ? graph_.import("screen", back) : graph_.create("screen", gpu_.width(), gpu_.height(), nvrhi::Format::RGBA8_UNORM);
    cmd_->open();
    panels_.upload(cmd_);
    ui_.upload(cmd_);
    std::vector<Flame> flames;
    add_scene(graph_, target, camera_.view(), flames);
    graph_.add({"panels", {target}, {target}, [&](nvrhi::ICommandList* c) { panels_.draw(c, graph_.framebuffer(target)); ui_.draw(c, graph_.framebuffer(target)); }, back == nullptr});
    graph_.run(cmd_, true);
    cmd_->close();
    gpu_.device()->executeCommandList(cmd_);
    cpu_ms_.push_back(float((seconds_since_start() - now) * 1000));
    if (cpu_ms_.size() > 600) cpu_ms_.pop_front();
    gpu_.end_frame();
    if (const double at = feed_.scene().input_s; at > shown_input_s_) {  // the first picture in which this input has moved the ship
        shown_input_s_ = at;
        input_ms_.push_back(float((seconds_since_start() - at) * 1000));
        if (input_ms_.size() > 600) input_ms_.pop_front();
    }
    ++frames_;
    if (now > next_publish_) { next_publish_ = now + 0.25; publish(); }
}

void Renderer::publish() {
    Json memory = gpu_.memory();
    memory.update(graph_.pools());
    memory["screenshot_targets_mb"] = picture_graph_.pools()["render_targets_mb"];
    access_.publish("/render/stats/memory", std::move(memory));
    access_.publish("/render/stats/passes", graph_.times());
    access_.publish("/render/stats/frame", {{"frames", frames_}, {"frame", spread(frame_ms_)}, {"cpu", spread(cpu_ms_)}, {"width", gpu_.width()}, {"height", gpu_.height()}, {"validation_errors", gpu_.errors->load()}});
    access_.publish("/render/stats/input_to_picture", {{"time", spread(input_ms_)}, {"samples", input_ms_.size()}, {"note", "from the key or mouse event until the picture that shows the ship reacting is handed to the screen"}});
    access_.publish("/camera", camera_.json());
    access_.publish("/render/graph", graph_.list());
    access_.publish("/render/shaders", shaders_.list());
}

std::optional<Image> Renderer::draw_picture(u32 width, u32 height, bool ui, const View& view) {
    auto* d = gpu_.device();
    picture_graph_.begin();
    const Tex target = picture_graph_.create("picture", width, height, nvrhi::Format::RGBA8_UNORM);
    nvrhi::StagingTextureHandle staging;
    {
        nvrhi::TextureDesc t;
        t.width = width;
        t.height = height;
        t.format = nvrhi::Format::RGBA8_UNORM;
        t.debugName = "picture_readback";
        staging = d->createStagingTexture(t, nvrhi::CpuAccessMode::Read);
    }
    cmd_->open();
    std::vector<Flame> flames;
    add_scene(picture_graph_, target, view, flames);
    if (ui) picture_graph_.add({"panels", {target}, {target}, [&](nvrhi::ICommandList* c) { panels_.draw(c, picture_graph_.framebuffer(target)); ui_.draw(c, picture_graph_.framebuffer(target)); }});
    picture_graph_.add({"read_back", {target}, {}, [&](nvrhi::ICommandList* c) { c->copyTexture(staging, nvrhi::TextureSlice(), picture_graph_.texture(target), nvrhi::TextureSlice()); }, true});
    picture_graph_.run(cmd_, false);
    cmd_->close();
    d->executeCommandList(cmd_);
    if (!d->waitForIdle()) { gpu_.check_alive("screenshot"); return std::nullopt; }

    size_t pitch = 0;
    const auto* from = static_cast<const u8*>(d->mapStagingTexture(staging, nvrhi::TextureSlice(), nvrhi::CpuAccessMode::Read, &pitch));
    if (!from) { gpu_.check_alive("screenshot"); return std::nullopt; }
    Image image{width, height, std::vector<u8>(size_t(width) * height * 4)};
    for (u32 y = 0; y < height; ++y) std::memcpy(&image.rgba[size_t(y) * width * 4], from + size_t(y) * pitch, size_t(width) * 4);
    d->unmapStagingTexture(staging);
    for (size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = 255;
    return image;
}

}  // namespace ssg
