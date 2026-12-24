#include "engine/renderer.h"
#include "base/files.h"
#include "engine/surfaces.h"

#include <numbers>

namespace ssg {
namespace {

struct ViewConstants {  // must match shaders/common.slang
    float right[4], up[4], forward[4], grid[4], dust[4], streak[4], size_px[2], parts[2];
};
struct GlowConstants { float pixel[2], a, b; };  // must match shaders/down.slang and post.slang
static_assert(sizeof(ViewConstants) <= 128);
enum Kind : int { kFlame, kRound, kBolt, kDisc, kFire, kNet, kTrail };  // must match shaders/plume.slang
constexpr float kNear = 0.1f, kDustBox = 160;
constexpr u32 kDustCount = 1400, kMaxFlames = 65536, kMaxInstances = 16384, kMaxParts = 2048, kSamples = 4, kGlowSteps = 5, kMaxMarks = 8192, kMaxZoneRows = 4096, kMaxLamps = 48;

ViewConstants constants_of(const View& v, float width, float height, Vec3 streak) {
    ViewConstants c{};
    const Vec3 right = rotate(v.rot, {1, 0, 0}), up = rotate(v.rot, {0, 1, 0}), forward = forward_of(v.rot);
    const float tan_y = std::tan(v.fov_deg * 0.5f * kRadPerDeg);
    auto put = [](float* to, Vec3 a, float w) { to[0] = a.x; to[1] = a.y; to[2] = a.z; to[3] = w; };
    auto wrap = [](double x, double size) { return float(x - std::floor(x / size) * size); };  // keeps small numbers small, however far out we are
    put(c.right, right, tan_y * width / height);
    put(c.up, up, tan_y);
    put(c.forward, forward, kNear);
    put(c.grid, {wrap(v.pos.x, 10000), float(std::clamp(v.pos.y, -1e7, 1e7)), wrap(v.pos.z, 10000)}, 1);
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

Renderer::Renderer(Gpu& gpu, Access& access, SceneFeed& feed, Window* window, bool speakers)
    : gpu_(gpu), access_(access), feed_(feed), window_(window), shaders_(gpu, access), graph_(gpu), picture_graph_(gpu), camera_(access, feed), input_(access, feed, camera_), ui_(gpu, shaders_, access),
      panels_(gpu, shaders_, access), meshes_(gpu), viewer_(access, feed), battles_(access, feed, input_, camera_), commander_(access, feed, input_, camera_, battles_), squadrons_(access, feed, input_, commander_), sounds_(access, feed, speakers) {
    auto* d = gpu_.device();
    nvrhi::BindingLayoutDesc l;
    l.visibility = nvrhi::ShaderType::All;
    l.bindings = {nvrhi::BindingLayoutItem::PushConstants(0, sizeof(ViewConstants))};
    view_layout_ = d->createBindingLayout(l);
    nvrhi::BindingSetDesc b;
    b.bindings = {nvrhi::BindingSetItem::PushConstants(0, sizeof(ViewConstants))};
    view_set_ = d->createBindingSet(b, view_layout_);

    nvrhi::rt::AccelStructDesc rays;
    rays.setTopLevelMaxInstances(kMaxInstances).setDebugName("world_rays");
    world_rays_ = d->createAccelStruct(rays);
    nvrhi::BufferDesc boxes;
    boxes.byteSize = kMaxParts * sizeof(PartBox);
    boxes.structStride = sizeof(PartBox);
    boxes.debugName = "ship_parts";
    boxes.initialState = nvrhi::ResourceStates::ShaderResource;
    boxes.keepInitialState = true;
    part_buffer_ = d->createBuffer(boxes);
    boxes.byteSize = kMaxZoneRows * sizeof(PartBox);
    boxes.debugName = "broken_zones";
    zone_buffer_ = d->createBuffer(boxes);
    boxes.byteSize = (kMaxLamps + 1) * sizeof(Lamp);
    boxes.structStride = sizeof(Lamp);
    boxes.debugName = "lamps";
    lamp_buffer_ = d->createBuffer(boxes);
    l.bindings = {nvrhi::BindingLayoutItem::PushConstants(0, sizeof(ViewConstants)), nvrhi::BindingLayoutItem::RayTracingAccelStruct(0), nvrhi::BindingLayoutItem::StructuredBuffer_SRV(1),
                  nvrhi::BindingLayoutItem::Texture_SRV(2), nvrhi::BindingLayoutItem::StructuredBuffer_SRV(3), nvrhi::BindingLayoutItem::Texture_SRV(4), nvrhi::BindingLayoutItem::Texture_SRV(5),
                  nvrhi::BindingLayoutItem::Texture_SRV(6), nvrhi::BindingLayoutItem::StructuredBuffer_SRV(7), nvrhi::BindingLayoutItem::Sampler(0)};
    ship_layout_ = d->createBindingLayout(l);
    l.bindings = {nvrhi::BindingLayoutItem::PushConstants(0, sizeof(ViewConstants)), nvrhi::BindingLayoutItem::Texture_SRV(0)};
    mark_layout_ = d->createBindingLayout(l);
    no_marks_ = d->createTexture(nvrhi::TextureDesc().setWidth(1).setHeight(1).setFormat(nvrhi::Format::RGBA8_UNORM).setDebugName("no_marks").setInitialState(nvrhi::ResourceStates::ShaderResource).setKeepInitialState(true));
    l.bindings = {nvrhi::BindingLayoutItem::PushConstants(0, sizeof(GlowConstants)), nvrhi::BindingLayoutItem::Texture_SRV(0), nvrhi::BindingLayoutItem::Sampler(0)};
    down_layout_ = d->createBindingLayout(l);
    l.bindings = {nvrhi::BindingLayoutItem::PushConstants(0, sizeof(GlowConstants)), nvrhi::BindingLayoutItem::Sampler(0)};
    for (u32 i = 0; i <= kGlowSteps; ++i) l.bindings.push_back(nvrhi::BindingLayoutItem::Texture_SRV(i));
    post_layout_ = d->createBindingLayout(l);
    smooth_ = d->createSampler(nvrhi::SamplerDesc().setAllFilters(true).setAllAddressModes(nvrhi::SamplerAddressMode::Clamp));
    tiled_ = d->createSampler(nvrhi::SamplerDesc().setAllFilters(true).setMaxAnisotropy(8).setAllAddressModes(nvrhi::SamplerAddressMode::Wrap));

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
    // Ships are drawn twice: first only their depth, then their light where nothing is in front. Light costs rays, so it pays to work it out once.
    // One that has lost zones needs its own first pass, which leaves out what is gone.
    for (const char* name : {"ship_depth", "ship_depth_cut", "ship", "hologram"}) shaders_.add({name, std::string_view(name) == "ship_depth_cut" ? "hull_depth.slang" : std::string_view(name) == "hologram" ? "hologram.slang" : "ship.slang", [this, behind, glow, attribute, holo = std::string_view(name) == "hologram", light = std::string_view(name) == "ship" || std::string_view(name) == "hologram", cut = std::string_view(name) == "ship_depth_cut"](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice* dev, nvrhi::IShader* vs) {
        if (holo) glow(p); else behind(p, !light);
        if (light) p.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::GreaterOrEqual;
        else { if (!cut) p.PS = nullptr; p.renderState.blendState.targets[0].setColorWriteMask(nvrhi::ColorMask(0)); }
        p.bindingLayouts = {ship_layout_};
        const nvrhi::VertexAttributeDesc a[] = {attribute("POSITION", nvrhi::Format::RGB32_FLOAT, offsetof(MeshVertex, position), sizeof(MeshVertex)), attribute("NORMAL", nvrhi::Format::RGBA8_SNORM, offsetof(MeshVertex, normal), sizeof(MeshVertex)),
                                                attribute("COLOR", nvrhi::Format::RGBA8_UNORM, offsetof(MeshVertex, colour), sizeof(MeshVertex)).setArraySize(2),
                                                attribute("TEXCOORD", nvrhi::Format::RGBA32_FLOAT, 0, sizeof(Instance)).setArraySize(4).setBufferIndex(1).setIsInstanced(true),
                                                attribute("STATE", nvrhi::Format::RGBA32_UINT, offsetof(Instance, state), sizeof(Instance)).setBufferIndex(1).setIsInstanced(true)};
        p.inputLayout = dev->createInputLayout(a, 5, vs);
    }});
    shaders_.add({"marks", "marks.slang", [this, attribute](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice* dev, nvrhi::IShader* vs) {
        p.bindingLayouts = {mark_layout_};
        p.renderState.rasterState.setCullMode(nvrhi::RasterCullMode::Front);  // the far side of each box, so that it still works from inside
        p.renderState.rasterState.frontCounterClockwise = true;
        p.renderState.rasterState.depthClipEnable = false;
        p.renderState.depthStencilState.depthTestEnable = p.renderState.depthStencilState.depthWriteEnable = false;
        for (u32 i = 0; i < 3; ++i) {  // the stronger mark wins; dents and soot add up
            auto& b = p.renderState.blendState.targets[i].enableBlend().setSrcBlend(nvrhi::BlendFactor::One).setDestBlend(nvrhi::BlendFactor::One).setSrcBlendAlpha(nvrhi::BlendFactor::One).setDestBlendAlpha(nvrhi::BlendFactor::One);
            b.setBlendOp(i == 1 ? nvrhi::BlendOp::Add : nvrhi::BlendOp::Max).setBlendOpAlpha(i == 2 ? nvrhi::BlendOp::Add : nvrhi::BlendOp::Max);
        }
        nvrhi::VertexAttributeDesc a[] = {attribute("POSITION", nvrhi::Format::RGBA32_FLOAT, offsetof(Mark, at), sizeof(Mark)), attribute("NORMAL", nvrhi::Format::RGBA32_FLOAT, offsetof(Mark, normal), sizeof(Mark)), attribute("TANGENT", nvrhi::Format::RGBA32_FLOAT, offsetof(Mark, along), sizeof(Mark)),
                                          attribute("TEXCOORD", nvrhi::Format::RGBA32_FLOAT, offsetof(Mark, look), sizeof(Mark)), attribute("COLOR", nvrhi::Format::RGBA32_FLOAT, offsetof(Mark, bare), sizeof(Mark))};
        for (auto& x : a) x.setIsInstanced(true);
        p.inputLayout = dev->createInputLayout(a, 5, vs);
    }});
    shaders_.add({"down", "down.slang", [this](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice*, nvrhi::IShader*) { p.bindingLayouts = {down_layout_}; }});
    shaders_.add({"post", "post.slang", [this](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice*, nvrhi::IShader*) { p.bindingLayouts = {post_layout_}; }});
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
    f.byteSize = kMaxInstances * sizeof(Instance);
    f.debugName = "ship_instances";
    instance_buffer_ = d->createBuffer(f);
    f.byteSize = kMaxMarks * sizeof(Mark);
    f.debugName = "marks";
    mark_buffer_ = d->createBuffer(f);
    cmd_ = d->createCommandList();
    panels_.visible = window == nullptr;
    input_.developer_panels = panels_.visible;

    gpu_.crash_details = [this] { return Json{{"passes", graph_.list()}, {"shaders", shaders_.list()}, {"frame", frames_}, {"size", {gpu_.width(), gpu_.height()}}}; };
    gpu_.let_go_of_screen = [this] { graph_.begin(); };
    access_.publish("/render/device", gpu_.adapter());

    viewer_.model_facts = [this](const std::string& id) { const Json all = meshes_.list(); return all.contains(id) ? all[id] : Json::object(); };
    ui_.catalog = [this] { return feed_.scene().catalog; };
    viewer_.opened = [this] { input_.lose_focus(); };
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
            feed_.begin_frame(start);  // the newest state, not that of the last frame
            camera_.update(0, input_.aim);
            viewer_picture_ = a.camera.is_null() || a.camera.empty() || a.camera.contains("player");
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

// Lists what to draw, one entry per part of a model with all its copies, and what shadow rays can hit.
// Seconds between the newest state of a missile and where it is drawn: it leaves our ship where that is drawn and arrives where others are, a tick behind.
double Renderer::missile_lag(const SceneMissile& m) const {
    const Scene& scene = feed_.scene();
    if (scene.paused) return 0;
    const SceneShip* own = scene.find(input_.ship);
    return feed_.now() - double(scene.tick) * kTickSeconds - (own && own->id == m.owner ? std::min(1.f, m.age_s / 0.3f) : 1.f) * kTickSeconds;
}

void Renderer::add_ships(const View& view, const SceneShip* shown, float height_px, float tan_x, float tan_y, std::vector<Draw>& draws) {
    const Vec3 right = rotate(view.rot, {1, 0, 0}), up = rotate(view.rot, {0, 1, 0}), forward = forward_of(view.rot);
    const float wide = std::sqrt(1 + tan_x * tan_x), tall = std::sqrt(1 + tan_y * tan_y);
    auto pixels = [&](Vec3 at, float radius) { return radius / std::max(length(at), 0.1f) * height_px / tan_y; };  // across, on the screen
    auto seen = [&](Vec3 at, float radius) {
        const float z = dot(at, forward);
        return z > -radius && std::abs(dot(at, right)) < z * tan_x + radius * wide && std::abs(dot(at, up)) < z * tan_y + radius * tall;
    };
    struct One { const Meshes::Mesh* mesh; u32 part; Instance instance; u32 first_index, indices; bool cut; };
    std::vector<One> all;
    instances_.clear();
    ray_instances_.clear();
    zone_boxes_.clear();
    std::map<std::pair<const ShipType*, ZoneSet>, u32> rows;  // where the zones of a type begin in that list, with a mark on those that are gone
    auto add = [&](const Meshes::Mesh& mesh, u32 part, Vec3 x, Vec3 y, Vec3 z, Vec3 at, const float (&look)[4], bool visible, const Meshes::Cut* cut = nullptr, u32 row = 0, u32 zones = 0) {
        One o{&mesh, part, {{{x.x, y.x, z.x, at.x}, {x.y, y.y, z.y, at.y}, {x.z, y.z, z.z, at.z}}, {look[0], look[1], look[2], look[3]}, {row, zones, 0, 0}}, mesh.parts[part].first_index, mesh.parts[part].indices, cut != nullptr};
        if (const auto& rays = cut ? cut->rays : mesh.parts[part].rays; rays && ray_instances_.size() < kMaxInstances && !(shown && viewer_.apart() > 0)) {  // a ship pulled apart throws no shadows on itself
            static_assert(sizeof(nvrhi::rt::AffineTransform) == sizeof o.instance.rows);
            nvrhi::rt::InstanceDesc r;
            u32 shade = 0;  // its paint, for reflections in others
            for (int k = 0; k < 3; ++k) shade |= u32(std::min(255.f, float(mesh.mean_colour >> (8 * k) & 255) * std::sqrt(std::min(1.f, look[0])))) << (8 * k);
            std::memcpy(&r.transform, o.instance.rows, sizeof o.instance.rows);
            r.setBLAS(rays).setInstanceMask(0xff).setInstanceID(shade).setFlags(nvrhi::rt::InstanceFlags::TriangleCullDisable);
            ray_instances_.push_back(r);
        }
        if (!visible) return;
        if (!cut) { if (all.size() < kMaxInstances) all.push_back(o); return; }
        for (const auto& [first, count] : cut->ranges) if (count && all.size() < kMaxInstances) { o.first_index = first; o.indices = count; all.push_back(o); }
    };
    const double now = feed_.now();
    auto draw = [&](const SceneShip& s, const Pose& p) {
        const Vec3 at = to_float(p.pos - view.pos);
        const float radius = s.type->radius_m, size = pixels(at, radius);
        if (size < 0.6f) return;
        const Vec3 x = rotate(p.rot, {1, 0, 0}), y = rotate(p.rot, {0, 1, 0}), z = rotate(p.rot, {0, 0, 1});
        const Meshes::Ship& model = meshes_.of(*s.type, cmd_);
        // From far away the solid shape will do; the more triangles a model has, the sooner.
        const bool solid = shown && viewer_.mode == Viewer::Solid, detailed = model.detailed && !solid && size > std::max(14.f, std::sqrt(float(model.triangles)) / 40), visible = s.path != view.hide && seen(at, radius * (shown ? 2.5f : 1.1f));
        const Meshes::Mesh& mesh = detailed ? model.close : model.solid;
        if (mesh.parts[0].indices == 0) return;
        // The last number says how to colour it: 0 as painted, 1 by the boxes of its parts, 3 by the zone of each body, 10 and up one box's colour.
        const float reach_m = 0.25f * std::pow(radius, 0.75f);
        const float look[4] = {s.destroyed ? 0.55f : 1.f, s.destroyed ? 0.f : 1.f, reach_m, !shown ? 0.f : solid ? 3.f : 1.f};
        if (s.now.gone && !shown && zone_boxes_.size() + s.type->zones.size() <= kMaxZoneRows) {
            const auto [row, fresh] = rows.try_emplace({s.type, s.now.gone}, u32(zone_boxes_.size()) + 1);
            if (fresh) for (u32 i = 0; i < s.type->zones.size(); ++i) { ZoneBox b = s.type->zones[i]; if (s.type->door_in(i)) b.low = b.high = {1e9f, 1e9f, 1e9f}; zone_boxes_.push_back({{b.low.x, b.low.y, b.low.z, float(s.now.gone.has(i))}, {b.high.x, b.high.y, b.high.z, 0}, {}}); }
            add(mesh, 0, x, y, z, at, look, visible, &meshes_.cut(mesh, s.now.gone, cmd_), row->second, u32(s.type->zones.size()));
        } else add(mesh, 0, x, y, z, at, look, visible);
        for (u32 i = 0; i < s.type->doors.size(); ++i) {
            const DoorType& d = s.type->doors[i];
            if (s.now.gone.has(d.zone) || !mesh.parts[mesh.of_door[i]].indices) continue;
            Placed moved = s.type->door_place(i, s.now);
            if (shown) moved.at = moved.at + viewer_.pulled(d.zone);
            const float own[4] = {look[0], look[1], look[2], shown ? 10.f + float(first_zone_ + d.zone) : 0.f};
            auto turned = [&](Vec3 v) { return rotate(p.rot, rotate(moved.turn, v)); };
            add(mesh, mesh.of_door[i], turned({1, 0, 0}), turned({0, 1, 0}), turned({0, 0, 1}), at + rotate(p.rot, moved.at), own, visible);
        }
        for (const SceneTurret& t : s.turrets) {
            const TurretType& u = s.type->turrets[t.index];
            if (s.now.gone.has(u.zone)) continue;
            const u32 part_index = mesh.of_kind[u.kind];
            const Meshes::Part& part = mesh.parts[part_index];
            const bool dead = t.health_frac <= 0;
            const Vec3 moved = u.pos_m + (shown ? viewer_.pulled(u.zone) : Vec3{});
            const Vec3 foot = dead ? moved - u.up * (part.high.y * 0.16f) : moved;  // a wreck has sunk into its seat
            const Vec3 place = at + rotate(p.rot, foot);
            const float reach = std::max(length(part.low), length(part.high));
            if (!part_index || pixels(place, reach) < 1.5f) continue;
            const float since = shown || dead ? 0 : std::clamp(float(now - double(feed_.scene().tick) * kTickSeconds) - (s.path == input_.ship ? 0.f : float(kTickSeconds)), -1.f / 60, 0.03f);
            Quat turn = turret_rotation(u.up, t.turn_deg + t.turn_dps * since);
            if (dead) turn = normalized(turn * from_yaw_pitch_roll(0, -7.f - float(t.index % 5), float(t.index % 7) - 3));
            const float own[4] = {dead ? 0.3f : look[0], dead ? 0.f : look[1], look[2], shown ? 10.f + float(first_turret_ + t.index) : 0.f};
            auto turned = [&](Vec3 v) { return rotate(p.rot, rotate(turn, v)); };
            add(mesh, part_index, turned({1, 0, 0}), turned({0, 1, 0}), turned({0, 0, 1}), place, own, visible && seen(place, reach));
            if (const u32 guns = mesh.guns_of_kind[u.kind]) {  // the barrels tilt about their pivot
                const Quat tilt = to_float(rotation({(t.raise_deg + t.raise_dps * since) * kRadPerDeg, 0, 0}));
                const Vec3 pivot = s.type->turret_kinds[u.kind].pivot;
                auto raised = [&](Vec3 v) { return turned(rotate(tilt, v)); };
                add(mesh, guns, raised({1, 0, 0}), raised({0, 1, 0}), raised({0, 0, 1}), place + turned(pivot - rotate(tilt, pivot)), own, visible && seen(place, reach + length(pivot)));
            }
        }
    };
    if (shown) draw(*shown, {});
    else for (const SceneShip& s : feed_.scene().ships) if (!s.inside) draw(s, feed_.pose(s, s.path == input_.ship));
    if (!shown) for (const SceneMissile& m : feed_.scene().missiles) {
        const Vec3 at = to_float(m.pos + m.velocity * missile_lag(m) - view.pos);
        const float size = m.type->flight->body_m;
        if (pixels(at, size) < 3) continue;
        const Vec3 z = m.nose * -1.f, x = normalized(cross(std::abs(z.y) < 0.95f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, z)), y = cross(z, x);
        const float look[4] = {1, 1, size * 0.25f, 0};
        add(meshes_.missile(*m.type, cmd_), 0, x * size, y * size, z * size, at, look, seen(at, size));
    }
    std::ranges::stable_sort(all, [](const One& a, const One& b) { return std::tuple{a.mesh, a.part, a.cut, a.first_index, a.indices} < std::tuple{b.mesh, b.part, b.cut, b.first_index, b.indices}; });
    for (const One& o : all) {
        if (draws.empty() || draws.back().mesh != o.mesh || draws.back().part != o.part || draws.back().cut != o.cut || draws.back().first_index != o.first_index || draws.back().indices != o.indices) draws.push_back({o.mesh, o.part, u32(instances_.size()), 0, o.first_index, o.indices, o.cut});
        ++draws.back().count;
        instances_.push_back(o.instance);
    }
}

// The ships a commander is about to put somewhere, as light. After the real ones in the same list of copies.
void Renderer::add_holograms(const View& view, float height_px, float tan_y) {
    for (const Commander::Ghost& g : commander_.ghosts()) {
        const Vec3 at = to_float(g.at - view.pos), x = rotate(g.rot, {1, 0, 0}), y = rotate(g.rot, {0, 1, 0}), z = rotate(g.rot, {0, 0, 1});
        const float size = g.type->radius_m / std::max(length(at), 0.1f) * height_px / tan_y;
        if (size < 2) continue;
        const Meshes::Ship& model = meshes_.of(*g.type, cmd_);
        const Meshes::Mesh& mesh = model.detailed && size > 14 ? model.close : model.solid;
        auto add = [&](u32 part, Vec3 px, Vec3 py, Vec3 pz, Vec3 place) {
            if (!mesh.parts[part].indices || instances_.size() >= kMaxInstances) return;
            holograms_.push_back({&mesh, part, u32(instances_.size()), 1, mesh.parts[part].first_index, mesh.parts[part].indices, false});
            instances_.push_back({{{px.x, py.x, pz.x, place.x}, {px.y, py.y, pz.y, place.y}, {px.z, py.z, pz.z, place.z}}, {g.colour.x, g.colour.y, g.colour.z, 0}, {0, 0, 0, 0}});
        };
        add(0, x, y, z, at);
        for (u32 i = 0; i < g.type->doors.size(); ++i) add(mesh.of_door[i], x, y, z, at);
        if (size > 60) for (const TurretType& u : g.type->turrets) {
            const Quat turn = normalized(g.rot * turret_rotation(u.up, u.heading_deg));
            const Vec3 place = at + rotate(g.rot, u.pos_m);
            const u32 part = mesh.of_kind[u.kind];
            if (!part || std::max(length(mesh.parts[part].low), length(mesh.parts[part].high)) / std::max(1.f, length(place)) * height_px / tan_y < 3) continue;
            add(part, rotate(turn, {1, 0, 0}), rotate(turn, {0, 1, 0}), rotate(turn, {0, 0, 1}), place);
        }
    }
}

// What hits have left on hulls. Fixed to the ship, and glowing until it has cooled.
void Renderer::add_marks(const View& view, float height_px, float tan_x, float tan_y) {
    marks_.clear();
    const Scene& scene = feed_.scene();
    if (!scene.catalog) return;
    const Vec3 right = rotate(view.rot, {1, 0, 0}), up = rotate(view.rot, {0, 1, 0}), forward = forward_of(view.rot);
    const float wide = std::sqrt(1 + tan_x * tan_x), tall = std::sqrt(1 + tan_y * tan_y);
    const double now = scene.paused ? double(scene.tick) * kTickSeconds : feed_.now();
    const SceneShip* s = nullptr;
    Pose p{};
    u64 last = 0;
    for (const SceneScar& c : scene.scars) {
        if (c.ship != last) {
            last = c.ship;
            s = nullptr;
            for (const SceneShip& o : scene.ships) if (o.id == last) { s = &o; p = feed_.pose(o, o.path == input_.ship); break; }
        }
        if (!s || s->path == view.hide || c.zone >= s->type->zones.size() || s->now.gone.has(c.zone) || marks_.size() >= kMaxMarks) continue;
        const Vec3 at = to_float(p.pos - view.pos) + rotate(p.rot, c.at);
        const float r = c.size_m, z = dot(at, forward), far = length(at);
        if (z < -r * 4.f || std::abs(dot(at, right)) > z * tan_x + r * 4.f * wide || std::abs(dot(at, up)) > z * tan_y + r * 4.f * tall || r / std::max(far, 0.1f) * height_px / tan_y < 1.2f) continue;
        const Material& m = scene.catalog->material(s->type->zones[c.zone].material);
        const Vec3 n = rotate(p.rot, c.normal), along = rotate(p.rot, std::abs(c.normal.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0});
        const float age = float(std::max(0.0, now - c.at_s)), cool = c.kind == Scar::kBreach ? 30.f : 3 + 2 * std::sqrt(r), seed = float((u32(std::abs(c.at.x) * 97) + u32(std::abs(c.at.z) * 31) + u32(std::abs(c.at.y) * 53)) % 61);
        auto part = [&](int shift) { return float(m.bare >> shift & 255) / 255; };
        marks_.push_back({{at.x, at.y, at.z, r}, {n.x, n.y, n.z, float(c.kind)}, {along.x, along.y, along.z, seed}, {c.depth, c.heat * std::exp(-age / cool), m.chars, 0}, {part(16), part(8), part(0), 0}});
    }
}

// Engine flames, bolts, and whatever flashes, burns or sparks.
void Renderer::add_effects(const View& view, std::vector<Flame>& flames) {
    const Scene& scene = feed_.scene();
    auto put = [&](Kind kind, Vec3 at, float radius, Vec3 along, Vec3 colour, float extra = 1) {
        if (flames.size() < kMaxFlames) flames.push_back({{at.x, at.y, at.z, radius}, {along.x, along.y, along.z, float(kind)}, {colour.x, colour.y, colour.z, extra}});
    };
    auto colour_of = [](u32 c) { auto one = [&](int shift) { return std::pow(float(c >> shift & 255) / 255, 2.2f); }; return Vec3{one(16), one(8), one(0)}; };
    for (const SceneShip& s : scene.ships) {
        const Pose p = feed_.pose(s, s.path == input_.ship);
        const Vec3 at = to_float(p.pos - view.pos);
        for (const SceneEngine& e : s.engines) {
            if (std::abs(e.output_frac) < 0.02f) continue;
            const Vec3 place = at + rotate(p.rot, e.pos_m), back = rotate(p.rot, e.axis) * -1.f;
            // In reverse the flame is turned round: it leaves forwards and outwards past the nozzle.
            const Vec3 aside = rotate(p.rot, normalized(Vec3{e.pos_m.x, e.pos_m.y, 0} + Vec3{0, 1e-3f, 0}));
            const Vec3 out = e.output_frac > 0 ? back : normalized(back * -0.8f + aside * 0.6f);
            const float power = std::sqrt(std::abs(e.output_frac)), size = std::cbrt(e.force_max_n / 150e3f);
            const float reach = (e.thruster ? 1.6f : e.output_frac > 0 ? 5.5f : 4.f) * size * power, radius = e.radius_m > 0 ? e.radius_m * 0.85f : (e.thruster ? 0.13f : 0.27f) * size, glow = (e.thruster ? 0.5f : 1.7f) * power;
            const Vec3 c = (e.thruster ? Vec3{0.45f, 0.6f, 0.85f} : e.output_frac > 0 ? colour_of(e.glow) : Vec3{0.35f, 0.6f, 1.f}) * glow;
            put(kFlame, place, radius, out * reach, c);
            put(kRound, place, radius * (e.thruster ? 1.5f : 1.9f), {}, c * (e.thruster ? 1.f : 0.8f));
        }
        for (const SceneTurret& t : s.turrets) {  // wrecks go on burning
            if (t.health_frac > 0 || s.destroyed) continue;
            const TurretType& u = s.type->turrets[t.index];
            if (s.now.gone.has(u.zone)) continue;
            const float size = s.type->turret_kinds[u.kind].reach_m * 0.35f, beat = float(std::fmod(feed_.now() * 0.55 + t.index * 0.37, 1.0));
            const Vec3 place = at + rotate(p.rot, u.pos_m + u.up * (size * (0.5f + beat)));
            if (size / std::max(1.f, length(place)) < 0.002f) continue;
            put(kFire, place, size * (0.6f + 0.6f * beat), rotate(p.rot, u.up), Vec3{1.f, 0.5f, 0.2f} * 1.6f, float(t.index % 64) + std::min(0.99f, 0.15f + 0.85f * beat));
            put(kRound, at + rotate(p.rot, u.pos_m + u.up * (size * 0.4f)), size * 0.7f, {}, Vec3{1.f, 0.32f, 0.08f} * (0.7f + 0.3f * std::sin(float(std::fmod(feed_.now(), 100.0)) * 9 + float(t.index))));
        }
    }

    const double now = scene.paused ? double(scene.tick) * kTickSeconds : feed_.now(), past = now - double(scene.tick) * kTickSeconds;
    const SceneShip* own = scene.find(input_.ship);
    const DVec3 ride = own && camera_.mode != CameraMode::Free && camera_.mode != CameraMode::Command ? own->velocity : DVec3{};
    for (const SceneShot& s : scene.shots) {
        // Bolts leave our own guns where the ship is drawn, guessed ahead, and arrive where others are drawn, a tick behind.
        const double lag = scene.paused ? 0 : std::min(1.0, s.age_s / 0.3) * kTickSeconds;
        const DVec3 way = s.velocity - ride;
        const float speed = float(length(way));
        if (speed < 1) continue;
        const Vec3 ahead = to_float(way * (1 / speed));
        const float half = std::min(s.length_m * 0.5f, speed * (s.age_s + 0.01f) * 0.5f);
        put(kBolt, to_float(s.pos + s.velocity * (past - lag) - view.pos) - ahead * half, s.width_m * 1.8f, ahead * half, colour_of(s.colour) * 14.f);
    }

    for (const SceneMissile& m : scene.missiles) {  // the motor and the jets on its sides
        const MissileFlight& f = *m.type->flight;
        const DVec3 place = m.pos + m.velocity * missile_lag(m);
        const Vec3 at = to_float(place - view.pos), tint = colour_of(m.type->colour);
        const float body = f.body_m, wide = m.type->width_m;
        const float flicker = 0.88f + 0.12f * std::sin(float(std::fmod(now, 100.0)) * 47 + float(m.id % 97));
        if (m.push > 0.05f) {
            const Vec3 end = at - m.nose * (body * 0.49f);
            put(kFlame, end, wide * 1.1f, m.nose * (-m.type->length_m * (0.7f + 0.8f * m.push) * flicker), (tint * 0.6f + Vec3{0.5f, 0.5f, 0.5f}) * (5 * std::sqrt(m.push)));
            put(kRound, end, wide * 3.2f, {}, tint * (2.6f * std::sqrt(m.push) * flicker));
        }
        if (m.type->role == "anti_ship") put(kRound, at + m.nose * (body * 0.33f), body * 0.16f, {}, tint * 0.5f);  // the charge shines
        if (const float jet = length(m.jets); jet > 0.08f) for (const float s : {-0.28f, 0.28f}) put(kFlame, at + m.nose * (body * s), body * 0.05f, m.jets * (-body * 0.9f), Vec3{0.7f, 0.85f, 1.f} * (2.5f * std::min(1.f, jet)));
    }

    // Trails, from piece to piece, so a missile that turned hard has drawn its curve. Bright for two seconds where the motor burnt, then a faint line.
    const auto& rule = scene.catalog->rules.missiles;
    std::unordered_map<u64, u32> beside;  // lines from one ship lie side by side and add up: each of a great salvo is dimmer than one alone
    for (const SceneTrail& t : scene.trails) ++beside[t.owner];
    for (const SceneTrail& t : scene.trails) {
        const Vec3 tint = colour_of(t.type->colour), smoke = (tint * 0.35f + Vec3{0.52f, 0.58f, 0.66f}) * (rule.trail_light * std::max(0.28f, 1 / std::sqrt(float(t.owner ? beside[t.owner] : 1))));
        const float wide = t.type->width_m;
        const DVec3 origin = t.origin + t.drift * past;
        DVec3 from = t.points.empty() ? DVec3{} : origin + t.points[0].at;
        bool burnt = !t.points.empty() && t.points[0].burnt;
        double born = now;
        if (t.missile) if (const auto m = std::ranges::lower_bound(scene.missiles, t.missile, {}, &SceneMissile::id); m != scene.missiles.end() && m->id == t.missile) {
            from = m->pos + m->velocity * missile_lag(*m) - to_double(m->nose) * double(m->type->flight->body_m * 0.5f);
            burnt = m->push > 0.05f;
        }
        auto faint = [&](double born_s, bool hot) {  // it comes out from under the bright smoke, stays, and fades
            const float age = float(std::max(0.0, now - born_s)), left = std::min(1.f, age / std::max(0.1f, rule.trail_s));
            return (hot ? std::min(1.f, age / 1.5f) : 0.7f) * (1 - left * left);
        };
        for (const TrailPoint& p : t.points) {
            const DVec3 to = origin + p.at;
            const Vec3 a = to_float(from - view.pos), b = to_float(to - view.pos), half = (b - a) * 0.5f;
            const bool hot = burnt && p.burnt;
            const float old = float(now - p.born_s) / 2, near = faint(born, burnt), far = faint(p.born_s, p.burnt), most = std::max(near, far);
            from = to; burnt = p.burnt; born = p.born_s;
            if (length(half) < 0.01f) continue;
            if (hot && old < 1) put(kBolt, a + half, wide * (0.4f + 0.9f * old), half * 1.15f, (tint * 0.8f + Vec3{0.12f, 0.12f, 0.12f}) * (0.32f * (1 - old) * (1 - old)));
            if (most > 0.01f) put(kTrail, a + half, wide * (0.6f + 0.08f * float(now - p.born_s)), near >= far ? half : half * -1.f, smoke * most, std::min(near, far) / most);
        }
    }

    const SceneShip* under = nullptr;
    Pose lies{};
    for (const SceneScar& c : scene.scars) {  // blocks that burst open burn for a while
        const float age = float(std::max(0.0, now - c.at_s)), burns = c.kind == Scar::kBreach ? 45.f : 0.f;
        if (age >= burns) continue;
        if (!under || under->id != c.ship) {
            under = nullptr;
            for (const SceneShip& o : scene.ships) if (o.id == c.ship) { under = &o; lies = feed_.pose(o, &o == own); break; }
        }
        if (!under || under->now.gone.has(c.zone)) continue;
        const Vec3 out = rotate(lies.rot, c.normal), at = to_float(lies.pos - view.pos) + rotate(lies.rot, c.at);
        if (c.size_m / std::max(1.f, length(at)) < 0.004f) continue;
        const float left = 1 - age / burns, seed = std::fmod(std::abs(c.at.x * 7 + c.at.z * 3), 60.f);
        const Vec3 across = normalized(cross(out, std::abs(out.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0})), other = cross(out, across);
        for (int i = 0; i < 4; ++i) {
            const float beat = float(std::fmod(now * (0.35 + 0.06 * i) + 0.27 * i + double(seed) * 0.13, 1.0)), turn = seed + float(i) * 1.7f, off = c.size_m * 0.32f;
            put(kFire, at + (across * std::cos(turn) + other * std::sin(turn)) * off + out * (c.size_m * (0.55f * beat - 0.15f)), c.size_m * (0.16f + 0.20f * beat) * (0.4f + 0.6f * left), out, Vec3{1.f, 0.45f, 0.16f} * (1.5f * left), float(int(seed) + i) + std::min(0.99f, 0.12f + 0.88f * beat));
        }
        put(kRound, at + out * (c.size_m * 0.05f), c.size_m * 0.75f, {}, Vec3{1.f, 0.30f, 0.07f} * (0.35f * left * (0.8f + 0.2f * std::sin(float(std::fmod(now, 100.0)) * 11 + seed))));
    }
    under = nullptr;
    for (const SceneNet& c : scene.net) {  // the shield net: every worn patch, each fixed to its place on the hull. Holes are what is left out
        if (!under || under->id != c.ship) {
            under = nullptr;
            for (const SceneShip& o : scene.ships) if (o.id == c.ship) { under = &o; lies = feed_.pose(o, &o == own); break; }
        }
        if (!under || under->destroyed || under->path == view.hide || c.whole <= 0) continue;
        const bool solid = c.solid;
        const float cell = scene.catalog->rules.net.cell_size(under->type->radius_m), glow = (!solid ? 0.35f : c.torn ? 0.5f : 0.12f + 0.3f * (1 - c.whole)) + 1.1f * std::exp(-c.quiet_s * 0.9f);
        const Vec3 out = rotate(lies.rot, c.normal), at = to_float(lies.pos - view.pos) + rotate(lies.rot, c.at) + out * (cell * (0.3f + 0.9f * float(c.under)));
        put(kNet, at, cell * 0.5f, out, rotate(lies.rot, net_frame(c.side).u) * glow, float(c.torn + 64 * c.seed + (solid ? 0 : 2048) + 4096 * std::min(c.under, 7u)) + 0.98f * std::min(1.f, solid ? c.whole : c.whole / std::max(0.01f, scene.catalog->rules.net.form_at)));
    }

    static constexpr float lives[] = {0.07f, 3.f, 0.4f, 0.45f, 1.3f, 0.35f, 4.f};  // by Flash::Kind, seconds
    std::erase_if(effects_, [&](const SceneFlash& f) { const double age = now - f.at_s; return age > lives[f.flash.kind] || age < -1; });
    for (const SceneFlash& f : effects_) {
        const float age = std::max(0.f, float(now - f.at_s)), t = age / lives[f.flash.kind], size = f.flash.size_m;
        Vec3 at, along = f.flash.along, moving = f.flash.drift;
        if (f.flash.ship) {
            const SceneShip* s = nullptr;
            for (const SceneShip& o : scene.ships) if (o.id == f.flash.ship) { s = &o; break; }
            if (!s) continue;
            const Pose p = feed_.pose(*s, s == own);
            at = to_float(p.pos - view.pos) + rotate(p.rot, to_float(f.flash.at));
            along = rotate(p.rot, along);
            moving = {};
        } else at = to_float(f.flash.at + to_double(moving) * double(age) - view.pos);
        const Vec3 c = colour_of(f.flash.colour), hot = {1.f, 0.55f, 0.22f};
        u32 dice = f.seed * 2654435761u + 12345;
        auto chance = [&] { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return float(dice >> 8) / float(1 << 24); };
        auto any_way = [&] { const float u = chance() * 2 - 1, a = chance() * 6.2831853f, r = std::sqrt(1 - u * u); return Vec3{r * std::cos(a), r * std::sin(a), u}; };
        auto sparks = [&](int count, float life, float speed, float cone, Vec3 colour) {
            for (int i = 0; i < count; ++i) {
                const float own_life = life * (0.4f + 0.6f * chance()), q = age / own_life;
                const Vec3 way = normalized(along + any_way() * cone);
                const float v = speed * (0.3f + 0.7f * chance());
                if (q < 1) put(kBolt, at + way * (v * age * (1 - 0.4f * q)), std::min(0.07f, 0.02f * std::max(1.f, size)), way * std::max(0.12f, v * 0.018f * (1 - q)), colour * (6 * (1 - q)));
            }
        };
        const u32 seed = f.seed % 64;
        switch (f.flash.kind) {
            case Flash::Muzzle: put(kRound, at, size * 0.7f * (1 - 0.4f * t), {}, (c + hot * 0.3f) * (10 * (1 - t))); break;
            case Flash::Hull: {
                sparks(10, 0.55f, 28 * std::sqrt(size), 0.75f, hot);
                if (age < 0.09f) put(kRound, at, size * 1.8f, {}, (c + hot) * (8 * (1 - age / 0.09f)));
                if (age < 0.6f) put(kFire, at + along * (age * 2 * size), size * (0.7f + age * 1.6f), along, hot * 3.f, float(seed) + std::min(0.99f, age / 0.6f));
                if (f.flash.heat > 0) put(kRound, at, size * 0.6f, {}, Vec3{1.f, 0.35f, 0.08f} * (2.5f * std::min(1.f, f.flash.heat) * std::pow(1 - t, 2.f)));  // the plate stays hot for a while
                break;
            }
            case Flash::Shield: put(kDisc, at, size * (1 + 0.8f * t), along, (c * 0.5f + Vec3{0.10f, 0.35f, 1.f}) * (4 * (1 - t)), 0.15f + 0.8f * t); break;
            case Flash::Ricochet: sparks(7, 0.4f, 60, 0.3f, {1.f, 0.8f, 0.5f}); break;
            case Flash::Burst:
                if (age < 0.1f) put(kRound, at, size * 1.3f, {}, Vec3{1.f, 0.8f, 0.55f} * (5 * (1 - age / 0.1f)));
                put(kFire, at, size * (0.45f + 0.75f * std::sqrt(t)), {0, 0, 1}, hot * 2.4f, float(seed) + std::min(0.99f, t));
                break;
            case Flash::Cone: {  // splinters racing ahead inside the cone; heat holds the cone's slope
                for (int i = 0; i < 26; ++i) {
                    const Vec3 way = normalized(along + any_way() * (f.flash.heat * std::sqrt(chance())));
                    const float v = size * (2.2f + chance()) / lives[Flash::Cone];
                    put(kBolt, at + way * (v * age), 0.035f, way * (0.8f + v * 0.01f), Vec3{1.f, 0.7f, 0.35f} * (5 * (1 - t)));
                }
                break;
            }
            case Flash::Lost:
                if (age < 0.25f) put(kRound, at, size * 3, {}, Vec3{1.f, 0.85f, 0.65f} * (12 * (1 - age / 0.25f)));
                for (int i = 0; i < 9; ++i) {
                    const Vec3 way = any_way();
                    const float late = chance() * 0.25f, q = (t - late) / 0.75f, big = size * (0.35f + 0.5f * chance());
                    if (q > 0 && q < 1) put(kFire, at + way * (size * (0.35f + 0.9f * q)), big * (0.6f + q), way, hot * 2.6f, float((seed + u32(i) * 7) % 64) + std::min(0.99f, q));
                }
                along = {0, 0, 0};
                sparks(60, 3.5f, size * 5, 1, hot);
                break;
        }
    }
}

// What glows lights up the hulls round it. Out of everything that does, the ones that matter most from here.
void Renderer::add_lamps(const View& view, const SceneShip* shown, const std::vector<Flame>& flames) {
    std::vector<std::pair<float, Lamp>> all;
    auto shine = [&](const SceneShip& s, const Pose& p) {  // the lamps ships carry
        if (s.type->lamps.empty() || s.destroyed || length(to_float(p.pos - view.pos)) > s.type->radius_m * 30) return;
        for (const LampType& l : s.type->lamps) {
            float on = l.strength;
            if (l.zone >= 0 && s.now.gone.has(u32(l.zone))) continue;
            if (l.hangar >= 0) {
                float open = 0;
                for (u32 i = 0; i < s.type->doors.size(); ++i) if (const DoorType& d = s.type->doors[i]; d.hangar == u32(l.hangar)) open = std::max(open, s.now.gone.has(d.zone) ? 1.f : s.now.open[i]);
                on *= std::min(1.f, open * 3);
            }
            if (on <= 0) continue;
            const Vec3 at = to_float(p.pos - view.pos) + rotate(p.rot, l.pos_m);
            auto part = [&](int shift) { return std::pow(float(l.colour >> shift & 255) / 255, 2.2f) * on * l.reach_m * l.reach_m / 16; };
            all.push_back({on * l.reach_m * l.reach_m / 16 / (dot(at, at) + l.reach_m * l.reach_m * 0.05f), {{at.x, at.y, at.z, l.reach_m}, {part(16), part(8), part(0), -l.size_m}}});
        }
    };
    if (shown) shine(*shown, {});
    else for (const SceneShip& s : feed_.scene().ships) if (!s.inside) shine(s, feed_.pose(s, s.path == input_.ship));
    for (const Flame& f : flames) {
        const int kind = int(f.along[3] + 0.5f);
        if (kind != kRound && kind != kFire && kind != kBolt) continue;
        const float r = f.place[3], bright = std::max({f.colour[0], f.colour[1], f.colour[2]}), far2 = f.place[0] * f.place[0] + f.place[1] * f.place[1] + f.place[2] * f.place[2];
        const float size = kind == kBolt ? r * 2 + 0.25f * std::sqrt(f.along[0] * f.along[0] + f.along[1] * f.along[1] + f.along[2] * f.along[2]) : r;
        const float power = bright * size * size * (kind == kBolt ? 0.6f : kind == kFire ? 2.5f : 1.8f), reach = std::sqrt(power / 0.01f);
        if (reach * reach < far2 * 1e-4f) continue;  // lights up less than a few pixels
        const float k = power / std::max(1e-6f, bright);
        all.push_back({power / (far2 + reach * reach * 0.05f), {{f.place[0], f.place[1], f.place[2], reach}, {f.colour[0] * k, f.colour[1] * k, f.colour[2] * k, size}}});
    }
    const size_t n = std::min<size_t>(all.size(), kMaxLamps);
    std::ranges::partial_sort(all, all.begin() + std::ptrdiff_t(n), std::greater{}, [](const auto& a) { return a.first; });
    lamps_.assign(1, {{float(n), 0, 0, 0}, {}});
    for (size_t i = 0; i < n; ++i) lamps_.push_back(all[i].second);
}

void Renderer::add_scene(Graph& graph, Tex target, const View& view, bool viewer, std::vector<Flame>& flames) {
    const nvrhi::TextureDesc desc = graph.texture(target) ? graph.texture(target)->getDesc() : graph.desc(target);  // a copy: the list grows below
    const float w = float(desc.width), h = float(desc.height);
    const Scene& scene = feed_.scene();
    const auto light = nvrhi::Format::RGBA16_FLOAT;  // real amounts of light, turned into a picture at the end
    const Tex colour = graph.create("scene", desc.width, desc.height, light, kSamples);
    const Tex depth = graph.create("depth", desc.width, desc.height, nvrhi::Format::D32, kSamples);
    const Tex whole = graph.create("scene_resolved", desc.width, desc.height, light);
    std::vector<Tex> glows;
    for (u32 i = 1; i <= kGlowSteps; ++i) glows.push_back(graph.create(std::format("glow_{}", i), std::max(1u, desc.width >> i), std::max(1u, desc.height >> i), light));

    // The dust streaks with the speed of the ship we ride on.
    Vec3 streak;
    if (const SceneShip* s = scene.find(input_.ship); s && !viewer && !scene.paused && camera_.mode != CameraMode::Free && camera_.mode != CameraMode::Command) streak = to_float(s->velocity * (-1.0 / 90));
    const bool above = commander_.on() && !viewer && view.pos == camera_.view().pos && view.rot == camera_.view().rot;
    ViewConstants v = constants_of(view, w, h, streak);
    if (above) { v.grid[1] = float(std::clamp(view.pos.y - commander_.plane_m(), -1e7, 1e7)); v.grid[3] = 2; }
    const SceneShip* shown = viewer ? viewer_.ship(seconds_since_start()) : nullptr;
    if (shown) {
        viewer_.table(part_boxes_, first_zone_, first_turret_);
        if (part_boxes_.size() > kMaxParts) part_boxes_.resize(kMaxParts);
        if (!part_boxes_.empty()) cmd_->writeBuffer(part_buffer_, part_boxes_.data(), part_boxes_.size() * sizeof(PartBox));
        v.parts[0] = float(first_zone_);
        v.parts[1] = float(first_turret_);
        v.grid[3] = 0;
        v.streak[3] = viewer_.apart();
    }

    auto draws = std::make_shared<std::vector<Draw>>();
    marks_.clear();
    if (!viewer) add_marks(view, h, v.right[3], v.up[3]);
    if (!viewer || shown) add_ships(view, shown, h, v.right[3], v.up[3], *draws);
    else { instances_.clear(); ray_instances_.clear(); }
    holograms_.clear();
    if (above) add_holograms(view, h, v.up[3]);
    if (!viewer) add_effects(view, flames);
    add_lamps(view, shown, flames);
    if (!metal_) metal_ = make_metal(gpu_.device(), cmd_);
    cmd_->writeBuffer(lamp_buffer_, lamps_.data(), lamps_.size() * sizeof(Lamp));
    if (!instances_.empty()) cmd_->writeBuffer(instance_buffer_, instances_.data(), instances_.size() * sizeof(Instance));
    if (!zone_boxes_.empty()) cmd_->writeBuffer(zone_buffer_, zone_boxes_.data(), zone_boxes_.size() * sizeof(PartBox));
    if (!marks_.empty()) cmd_->writeBuffer(mark_buffer_, marks_.data(), marks_.size() * sizeof(Mark));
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
    graph.add({"rays", {}, {}, [this](nvrhi::ICommandList* cmd) { cmd->buildTopLevelAccelStruct(world_rays_, ray_instances_.data(), ray_instances_.size(), nvrhi::rt::AccelStructBuildFlags::PreferFastTrace); }, true});
    graph.add({"sky", {}, {colour}, [=](nvrhi::ICommandList* cmd) { start(cmd, "sky", false); cmd->setPushConstants(&v, sizeof v); cmd->draw(nvrhi::DrawArguments().setVertexCount(3)); }});
    const bool marked = !marks_.empty();
    std::vector<Tex> hurt;
    if (marked) hurt = {graph.create("marks", desc.width, desc.height, nvrhi::Format::RGBA8_UNORM), graph.create("dents", desc.width, desc.height, nvrhi::Format::RGBA8_SNORM), graph.create("metals", desc.width, desc.height, nvrhi::Format::RGBA8_UNORM)};
    const auto ships = [=, this, &graph](nvrhi::ICommandList* cmd, bool light) {
        auto* frame = graph.framebuffer(colour, depth);
        nvrhi::BindingSetDesc b;
        auto picture = [&](u32 slot, u32 i) { return nvrhi::BindingSetItem::Texture_SRV(slot, light && marked ? graph.texture(hurt[i]) : no_marks_.Get()); };
        b.bindings = {nvrhi::BindingSetItem::PushConstants(0, sizeof(ViewConstants)), nvrhi::BindingSetItem::RayTracingAccelStruct(0, world_rays_), nvrhi::BindingSetItem::StructuredBuffer_SRV(1, part_buffer_),
                      picture(2, 0), nvrhi::BindingSetItem::StructuredBuffer_SRV(3, zone_buffer_), picture(4, 1), picture(5, 2),
                      nvrhi::BindingSetItem::Texture_SRV(6, metal_), nvrhi::BindingSetItem::StructuredBuffer_SRV(7, lamp_buffer_), nvrhi::BindingSetItem::Sampler(0, tiled_)};
        const nvrhi::BindingSetHandle set = gpu_.device()->createBindingSet(b, ship_layout_);
        for (const Draw& i : *draws) {
            nvrhi::GraphicsState state;
            state.pipeline = shaders_.pipeline(light ? "ship" : i.cut ? "ship_depth_cut" : "ship_depth", frame);
            state.framebuffer = frame;
            state.bindings = {set};
            state.vertexBuffers = {{i.mesh->vertices, 0, 0}, {instance_buffer_, 1, 0}};
            state.indexBuffer = {i.mesh->indices, nvrhi::Format::R32_UINT, 0};
            state.viewport.addViewportAndScissorRect(nvrhi::Viewport(w, h));
            cmd->setGraphicsState(state);
            cmd->setPushConstants(&v, sizeof v);
            cmd->drawIndexed(nvrhi::DrawArguments().setVertexCount(i.indices).setStartIndexLocation(i.first_index).setStartVertexLocation(i.mesh->parts[i.part].first_vertex).setInstanceCount(i.count).setStartInstanceLocation(i.first));
        }
    };
    graph.add({"ship_depth", {colour}, {colour, depth}, [=, &graph](nvrhi::ICommandList* cmd) { cmd->clearDepthStencilTexture(graph.texture(depth), nvrhi::AllSubresources, true, 0, false, 0); ships(cmd, false); }});
    if (marked) graph.add({"marks", {depth}, hurt, [=, this, &graph, count = u32(marks_.size())](nvrhi::ICommandList* cmd) {
        for (const Tex t : hurt) cmd->clearTextureFloat(graph.texture(t), nvrhi::AllSubresources, nvrhi::Color(0));
        nvrhi::BindingSetDesc b;
        b.bindings = {nvrhi::BindingSetItem::PushConstants(0, sizeof(ViewConstants)), nvrhi::BindingSetItem::Texture_SRV(0, graph.texture(depth))};
        const nvrhi::BindingSetHandle set = gpu_.device()->createBindingSet(b, mark_layout_);
        auto* frame = graph.framebuffer(hurt);
        nvrhi::GraphicsState state;
        state.pipeline = shaders_.pipeline("marks", frame);
        state.framebuffer = frame;
        state.bindings = {set};
        state.vertexBuffers = {{mark_buffer_, 0, 0}};
        state.viewport.addViewportAndScissorRect(nvrhi::Viewport(w, h));
        cmd->setGraphicsState(state);
        cmd->setPushConstants(&v, sizeof v);
        cmd->draw(nvrhi::DrawArguments().setVertexCount(36).setInstanceCount(count));
    }});
    std::vector<Tex> seen = {colour, depth};
    seen.insert(seen.end(), hurt.begin(), hurt.end());
    graph.add({"ships", seen, {colour, depth}, [=](nvrhi::ICommandList* cmd) { ships(cmd, true); }});
    // Holograms: first only how near they are, so that only their front shows, then their light.
    if (!holograms_.empty()) graph.add({"holograms", {colour, depth}, {colour, depth}, [=, this, &graph, list = holograms_](nvrhi::ICommandList* cmd) {
        auto* frame = graph.framebuffer(colour, depth);
        nvrhi::BindingSetDesc b;
        b.bindings = {nvrhi::BindingSetItem::PushConstants(0, sizeof(ViewConstants)), nvrhi::BindingSetItem::RayTracingAccelStruct(0, world_rays_), nvrhi::BindingSetItem::StructuredBuffer_SRV(1, part_buffer_),
                      nvrhi::BindingSetItem::Texture_SRV(2, no_marks_), nvrhi::BindingSetItem::StructuredBuffer_SRV(3, zone_buffer_), nvrhi::BindingSetItem::Texture_SRV(4, no_marks_), nvrhi::BindingSetItem::Texture_SRV(5, no_marks_),
                      nvrhi::BindingSetItem::Texture_SRV(6, metal_), nvrhi::BindingSetItem::StructuredBuffer_SRV(7, lamp_buffer_), nvrhi::BindingSetItem::Sampler(0, tiled_)};
        const nvrhi::BindingSetHandle set = gpu_.device()->createBindingSet(b, ship_layout_);
        for (const char* shader : {"ship_depth", "hologram"}) for (const Draw& i : list) {
            nvrhi::GraphicsState state;
            state.pipeline = shaders_.pipeline(shader, frame);
            state.framebuffer = frame;
            state.bindings = {set};
            state.vertexBuffers = {{i.mesh->vertices, 0, 0}, {instance_buffer_, 1, 0}};
            state.indexBuffer = {i.mesh->indices, nvrhi::Format::R32_UINT, 0};
            state.viewport.addViewportAndScissorRect(nvrhi::Viewport(w, h));
            cmd->setGraphicsState(state);
            cmd->setPushConstants(&v, sizeof v);
            cmd->drawIndexed(nvrhi::DrawArguments().setVertexCount(i.indices).setStartIndexLocation(i.first_index).setStartVertexLocation(i.mesh->parts[i.part].first_vertex).setInstanceCount(i.count).setStartInstanceLocation(i.first));
        }
    }});
    graph.add({"glow", {colour, depth}, {colour}, [=, this, count = u32(flames.size())](nvrhi::ICommandList* cmd) {
        if (viewer) return;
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
    graph.add({"resolve", {colour}, {whole}, [=, &graph](nvrhi::ICommandList* cmd) { cmd->resolveTexture(graph.texture(whole), nvrhi::AllSubresources, graph.texture(colour), nvrhi::AllSubresources); }});

    const auto full = [this, &graph](nvrhi::ICommandList* cmd, const char* shader, nvrhi::IBindingLayout* layout, std::span<const Tex> from, Tex to, GlowConstants c) {
        nvrhi::BindingSetDesc b;
        b.bindings = {nvrhi::BindingSetItem::PushConstants(0, sizeof c), nvrhi::BindingSetItem::Sampler(0, smooth_)};
        for (u32 i = 0; i < from.size(); ++i) b.bindings.push_back(nvrhi::BindingSetItem::Texture_SRV(i, graph.texture(from[i])));
        auto* frame = graph.framebuffer(to);
        nvrhi::GraphicsState state;
        state.pipeline = shaders_.pipeline(shader, frame);
        state.framebuffer = frame;
        const nvrhi::BindingSetHandle set = gpu_.device()->createBindingSet(b, layout);
        state.bindings = {set};
        const auto& d = graph.texture(to)->getDesc();
        state.viewport.addViewportAndScissorRect(nvrhi::Viewport(float(d.width), float(d.height)));
        cmd->setGraphicsState(state);
        cmd->setPushConstants(&c, sizeof c);
        cmd->draw(nvrhi::DrawArguments().setVertexCount(3));
    };
    graph.add({"bloom", {whole}, glows, [=, this, &graph](nvrhi::ICommandList* cmd) {
        for (u32 i = 0; i < kGlowSteps; ++i) {
            const Tex from = i ? glows[i - 1] : whole;
            const auto& d = graph.texture(from)->getDesc();
            full(cmd, "down", down_layout_, std::span(&from, 1), glows[i], {{1.f / float(d.width), 1.f / float(d.height)}, i ? 0.f : 1.f, 0});
        }
    }});
    std::vector<Tex> all = {whole};
    all.insert(all.end(), glows.begin(), glows.end());
    graph.add({"post", all, {target}, [=, this](nvrhi::ICommandList* cmd) { full(cmd, "post", post_layout_, all, target, {{1 / w, 1 / h}, 0.10f, 0.78f}); }});
}

void Renderer::handle_input(double dt) {
    if (window_ && viewer_.on) {
        window_->hold_mouse(false);
        for (const InputEvent& e : window_->take_events()) {
            if (e.kind == InputEvent::Key) {  // only the keys that open screens, and Esc to go back
                if (e.down && e.code == 0x1b) access_.submit({{"cmd", "viewer.close"}, {"args", Json::object()}}, Caller::Player, [](Json) {});
                else if (e.code >= 0x70 && e.code <= 0x7b) input_.feed(e);
                continue;
            }
            const bool used = ui_.feed(e);
            if (!used || (e.kind == InputEvent::Button && !e.down)) viewer_.feed(e, float(gpu_.width()), float(gpu_.height()));
        }
    } else if (window_) {
        const bool hold = !input_.mouse_free && window_->focused();
        window_->hold_mouse(hold);
        for (const InputEvent& e : window_->take_events()) {
            if (e.kind == InputEvent::Focus && !e.down) { input_.lose_focus(); continue; }
            if (hold) { if (e.kind != InputEvent::MousePlace && e.kind != InputEvent::Text) input_.feed(e); continue; }
            // The pointer is free: screens first, since they are on top, then panels, then the keys that still make sense.
            const bool used = ui_.feed(e) || panels_.feed(e);
            if (commander_.on()) {  // the view from above: what the panels leave over chooses ships and places them
                if (e.kind == InputEvent::MousePlace || !used || (e.kind == InputEvent::Button && !e.down)) commander_.feed(e, used);
                if (e.kind == InputEvent::Key && (!used || !e.down)) input_.feed(e);
                continue;
            }
            if (e.kind == InputEvent::Key && (!used || !e.down)) input_.feed(e);
            if (e.kind == InputEvent::MousePlace) squadrons_.point(e.x, e.y, used);
            if (e.kind == InputEvent::Button && e.down && !used && e.code < 2 && squadrons_.shown() && squadrons_.click(e.code == 1)) continue;  // an order for the squadrons
            if (e.kind == InputEvent::Button && e.down && e.code == 0 && !used) input_.mouse_free = false;  // clicking the view flies again
        }
    }
    input_.update(dt);
    panels_.visible = input_.developer_panels && !viewer_.on && !battles_.on;
    ui_.ship = input_.ship;
    battles_.update();
    commander_.update(viewer_.on ? 0 : dt, float(gpu_.width()), float(gpu_.height()));
    // Its panels take the place of the flight display.
    const bool commands = commander_.on() && !viewer_.on;
    ui_.set("command", commands && !commander_.hidden);
    // The flight display belongs to the view from the ship: away with it in the command view and the free camera, and back afterwards.
    const bool off_ship = commander_.on() || camera_.mode == CameraMode::Free;
    if (off_ship && !viewer_.on && ui_.open("hud")) { had_hud_ = true; ui_.set("hud", false); }
    else if (!off_ship && off_ship_ && had_hud_) { had_hud_ = false; if (!viewer_.on) ui_.set("hud", true); }
    off_ship_ = off_ship;
    const SceneShip* own = off_ship || viewer_.on || !ui_.open("hud") || ui_.open("inspector") || ui_.open("keys") ? nullptr : feed_.scene().find(input_.ship);
    if (own && (own->bays.empty() || own->destroyed)) own = nullptr;
    squadrons_.update(own);
    ui_.set("squadrons", own != nullptr);
}

// The aim point, the nose and where the ship is really going. Drawn each frame from the newest mouse position.
// What the turrets are doing, all in one ring round the reticle.
void Renderer::turret_markers(const SceneShip& own, const Pose& pose, const View& view, float s, const std::function<std::optional<std::pair<float, float>>(Vec3)>& on_screen) {
    const float cx = float(gpu_.width()) * 0.5f, cy = float(gpu_.height()) * 0.5f;
    for (const float q : {0.f, 0.5f, 1.f, 1.5f}) {  // the reticle
        const float a = q * std::numbers::pi_v<float>, x = std::cos(a), y = std::sin(a);
        panels_.path({{cx + x * 5 * s, cy + y * 5 * s}, {cx + x * 14 * s, cy + y * 14 * s}}, 0xffffffff, 2 * s, false);
    }
    // One ring round the reticle, with a part for each kind of gun. Each part fills up as its guns reload and is green once they point at the mark.
    // Turrets still on their way are small dots that drift in.
    constexpr float kPi2 = 2 * std::numbers::pi_v<float>;
    struct Part { float loaded, reach; int on, able, blocked, far; };
    std::vector<Part> parts(own.type->turret_kinds.size());
    std::vector<std::array<float, 3>> dots;
    const Quat to_view = conjugate(view.rot);
    for (const SceneTurret& t : own.turrets) {
        if (t.health_frac <= 0 || t.aim_m <= 0) continue;
        const TurretType& u = own.type->turrets[t.index];
        const TurretKind& k = own.type->turret_kinds[u.kind];
        if (!own.fire.chosen.empty() && own.fire.chosen != k.weapon) continue;
        Part& part = parts[u.kind];
        part.reach = k.reach_m;
        if (t.state == TurretState::HullInTheWay) { ++part.blocked; continue; }
        if (t.state == TurretState::TooFar) ++part.far;
        ++part.able;
        part.on += t.state == TurretState::OnTarget;
        part.loaded += t.loaded;
        if (t.state != TurretState::Turning) continue;
        const Quat turn = turret_rotation(u.up, t.turn_deg), tilt = to_float(rotation({t.raise_deg * kRadPerDeg, 0, 0}));
        const Vec3 pivot = u.pos_m + rotate(turn, k.pivot), along = rotate(turn, rotate(tilt, Vec3{0, 0, -1}));
        const Vec3 place = to_float(pose.pos - view.pos) + rotate(pose.rot, pivot + along * t.aim_m);
        if (rotate(to_view, place).z > 0) continue;
        const auto at = on_screen(place);
        if (!at || at->first < 0 || at->second < 0 || at->first > 2 * cx || at->second > 2 * cy || std::hypot(at->first - cx, at->second - cy) < 34 * s) continue;
        const float size = (k.reach_m > 12 ? 3.6f : 2.2f) * s;
        const auto d = std::ranges::find_if(dots, [&](const auto& o) { return std::hypot(o[0] - at->first, o[1] - at->second) < 9 * s; });
        if (d == dots.end()) dots.push_back({at->first, at->second, size}); else (*d)[2] = std::max((*d)[2], size);
    }
    for (const auto& [x, y, size] : dots) panels_.ring(x, y, size * 0.5f, 0xd047b3ffu, size);
    std::erase_if(parts, [](const Part& p) { return p.able + p.blocked == 0; });
    std::ranges::stable_sort(parts, [](const Part& a, const Part& b) { return a.reach > b.reach; });
    const float r = 27 * s, wide = kPi2 / float(std::max<size_t>(1, parts.size())), gap = parts.size() > 1 ? 0.16f : 0.f;
    auto arc = [&](float from, float to, u32 colour, float width) {
        std::vector<std::pair<float, float>> points;
        const int n = std::max(2, int((to - from) * 10));
        for (int i = 0; i <= n; ++i) { const float a = from + (to - from) * float(i) / float(n) - kPi2 / 4; points.emplace_back(cx + r * std::cos(a), cy + r * std::sin(a)); }
        panels_.path(points, colour, width, false);
    };
    int on = 0, able = 0, blocked = 0, far = 0;
    for (size_t i = 0; i < parts.size(); ++i) {
        const Part& p = parts[i];
        const float from = wide * float(i) + gap / 2, to = wide * float(i + 1) - gap / 2, loaded = p.able ? p.loaded / float(p.able) : 0;
        const u32 tone = !p.able ? 0x5a5affu : p.far == p.able ? 0xb0a090u : p.on * 10 >= p.able * 9 ? 0x7ae05cu : 0x47b3ffu;  // 0xBBGGRR
        arc(from, to, tone | (p.able ? 0x48000000u : 0x70000000u), 1.4f * s);
        if (loaded > 0.02f) arc(from, from + (to - from) * loaded, tone | 0xf0000000u, (loaded > 0.995f ? 3.f : 2.2f) * s);
        on += p.on; able += p.able; blocked += p.blocked; far += p.far;
    }
    if (able + blocked) panels_.label(cx, cy + 40 * s, std::format("{} of {}", on, able + blocked) + (far ? ", too far" : ""), far ? 0xc0b0a090u : 0xc0dbe6f0u);
}

// The other ships: a small sign for those too small to see, and for those that matter a name with the distance below it.
void Renderer::ship_markers(const SceneShip* own, const View& view, float s, const std::function<std::optional<std::pair<float, float>>(Vec3)>& on_screen) {
    const Scene& scene = feed_.scene();
    const bool aboard = own && camera_.mode != CameraMode::Free;  // from outside there is no target and no reticle, and the own ship is one of the others
    const float w = float(gpu_.width()), h = float(gpu_.height()), tan_y = std::tan(view.fov_deg * 0.5f * kRadPerDeg);
    struct Mark { const SceneShip* o; float x, y, half, far; int rank, count; };
    std::vector<Mark> marks;
    if (aboard) panels_.keep_clear(w * 0.5f - 42 * s, h * 0.5f - 34 * s, w * 0.5f + 42 * s, h * 0.5f + 56 * s);  // the reticle stays open
    for (const SceneShip& o : scene.ships) {
        if ((aboard && o.id == own->id) || o.wreck || o.inside) continue;
        const Pose p = feed_.pose(o, false);
        const Vec3 d = to_float(p.pos - view.pos);
        const float far = length(d), size = o.type->radius_m / far / tan_y * h * 0.5f;
        const bool target = aboard && own->has_guns && own->fire.target.id == o.id;
        const auto at = on_screen(d);
        if (target && (!at || at->first < 0 || at->second < 0 || at->first > w || at->second > h)) {  // off the picture: an arrow at the edge of a ring says where to turn
            const Vec3 v = rotate(conjugate(view.rot), d);
            const float n = std::max(1e-3f, std::hypot(v.x, v.y)), x = v.x / n, y = -v.y / n, r = 0.36f * h, cx = w * 0.5f + x * r, cy = h * 0.5f + y * r, big = 8 * s;
            panels_.shape({{cx + x * big, cy + y * big}, {cx - x * big * 0.4f - y * big * 0.8f, cy - y * big * 0.4f + x * big * 0.8f}, {cx - x * big * 0.4f + y * big * 0.8f, cy - y * big * 0.4f - x * big * 0.8f}}, 0xff4a62ffu);
            panels_.tag(o.id, cx, cy, big, Commander::nice_name(o.path), distance_text(far), battles_.colour_of(o.side), 1, true);
            continue;
        }
        if (!at) continue;
        Mark m{&o, at->first, at->second, std::clamp(size * 0.4f, 6 * s, h * 0.3f), far, target ? 0 : o.type->radius_m > 60 ? 1 : 2, 1};
        if (target) {  // corners round what can be seen of the target
            const bool locked = own->fire.locked;
            float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
            bool whole = true;
            for (const Vec3& point : o.type->outermost) {
                const auto q = on_screen(d + rotate(p.rot, point));
                if (!q) { whole = false; break; }
                x0 = std::min(x0, q->first); x1 = std::max(x1, q->first); y0 = std::min(y0, q->second); y1 = std::max(y1, q->second);
            }
            if (whole) {
                const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, rx = std::max((x1 - x0) / 2 + 4 * s, 13 * s), ry = std::max((y1 - y0) / 2 + 4 * s, 13 * s), k = std::min(std::min(rx, ry) * 0.4f, 16 * s);
                for (const auto& [sx, sy] : {std::pair{-1.f, -1.f}, {1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}})
                    panels_.path({{cx + sx * rx, cy + sy * (ry - k)}, {cx + sx * rx, cy + sy * ry}, {cx + sx * (rx - k), cy + sy * ry}}, 0xff4a62ff, (locked ? 2.2f : 1.2f) * s, false);
                m.x = std::clamp(cx, 90 * s, w - 90 * s); m.y = cy; m.half = std::min(ry, h - 70 * s - cy);
            } else { m.x = w * 0.5f; m.y = h * 0.07f; m.half = 0; }  // too close to go round it: its name moves to the top
        } else if (size < 10 * s && !o.destroyed) {
            if (m.rank == 2) {  // small ships in one spot share a sign
                const auto near = std::ranges::find_if(marks, [&](const Mark& b) { return b.rank == 2 && b.o->side == o.side && !b.o->destroyed && std::hypot(b.x - m.x, b.y - m.y) < 24 * s; });
                if (near != marks.end()) { ++near->count; near->far = std::min(near->far, far); continue; }
            }
            m.half = -(m.rank == 2 ? 4.f : 5.5f) * s;  // less than nothing: draw a sign
        }
        marks.push_back(m);
    }
    std::ranges::stable_sort(marks, {}, [](const Mark& m) { return std::pair{m.rank, m.far}; });
    for (Mark& m : marks) {
        const SceneShip& o = *m.o;
        const u32 team = battles_.colour_of(o.side) & 0xffffff;
        const float strength = o.destroyed ? 0.45f : m.rank == 0 ? 1.f : std::clamp(1.2f - m.far / 50000, 0.7f, 1.f);
        if (m.half < 0) {
            m.half = -m.half;
            const float r = m.half;
            const u32 fill = team | u32(255 * strength) << 24;
            if (own && own->side != o.side) panels_.shape({{m.x, m.y - r}, {m.x + r, m.y}, {m.x, m.y + r}, {m.x - r, m.y}}, fill);
            else panels_.ring(m.x, m.y, r * 0.8f, fill, 1.4f * s);
            if (m.count > 1) panels_.text(m.x + r + 3 * s, m.y - 7 * s, std::to_string(m.count), fill, 12.5f * s, 0);
        }
        const bool aimed = aboard && std::hypot(m.x - w * 0.5f, m.y - h * 0.5f) < 90 * s;
        if (m.rank == 2 && m.far > 2500 && !(aimed && m.count == 1)) continue;  // the sign is enough
        const bool named = m.rank < 2 || (aimed && m.count == 1);
        std::string detail = o.destroyed ? "Lost" : distance_text(m.far);
        const bool secret = !scene.eyes.empty() && o.side != scene.eyes, bars = m.rank == 0 && !o.destroyed && !secret;  // a commander sees from outside only
        if (bars) if (const auto left = std::ranges::count_if(o.turrets, [](const SceneTurret& t) { return t.health_frac > 0; }); size_t(left) < o.turrets.size()) detail += std::format("   {} of {} turrets", left, o.turrets.size());
        if (m.rank == 0 && own->fire.locked && !o.destroyed) detail += "   Locked";
        std::pair<float, float> under;
        if (!panels_.tag(o.id, m.x, m.y, m.half, named ? Commander::nice_name(o.path) : "", detail, team | 0xff000000u, strength, m.rank == 0, bars ? &under : nullptr) || !bars) continue;
        panels_.gauge(under.first, under.second, 56 * s, o.shielded ? o.shield_frac : -1.f, o.hull_frac);
    }
}

void Renderer::draw_markers() {
    const Scene& scene = feed_.scene();
    const View view = viewer_.on ? viewer_.view() : camera_.view();
    const float w = float(gpu_.width()), h = float(gpu_.height()), tan_y = std::tan(view.fov_deg * 0.5f * kRadPerDeg), s = h / 1080;
    auto on_screen = [&](Vec3 d) -> std::optional<std::pair<float, float>> {
        const Vec3 p = rotate(conjugate(view.rot), d);
        if (p.z > -0.01f * length(d)) return std::nullopt;
        return std::pair{w * 0.5f + p.x / -p.z / tan_y * h * 0.5f, h * 0.5f - p.y / -p.z / tan_y * h * 0.5f};
    };
    if (viewer_.on) {
        if (const auto l = viewer_.label())
            if (const auto at = on_screen(to_float(to_double(l->at) - view.pos))) {
                panels_.ring(at->first, at->second, 7 * s, 0xff47b3ff, 2 * s);
                panels_.label(at->first, at->second - 34 * s, l->text, 0xffffffff);
            }
        return;
    }
    if (commander_.on()) commander_.draw(panels_);
    const SceneShip* own = commander_.on() ? nullptr : scene.find(input_.ship);
    if (own && camera_.mode != CameraMode::Free) {
        const Pose p = feed_.pose(*own, true);
        const Vec3 nose = forward_of(p.rot);
        if (const auto at = on_screen(nose)) panels_.cross(at->first, at->second, 9 * s, 0xffdbe6f0);
        if (camera_.sighted()) {
            const float cx = w * 0.5f, cy = h * 0.5f;
            const float big = 0.44f * 2 * cy;
            panels_.ring(cx, cy, big, 0x50dbe6f0u, 1.5f * s);
            for (int i = 0; i < 4; ++i) { const float x = std::cos((2 * std::numbers::pi_v<float>) * float(i) / 4), y = std::sin((2 * std::numbers::pi_v<float>) * float(i) / 4); panels_.path({{cx + x * big, cy + y * big}, {cx + x * big * 0.9f, cy + y * big * 0.9f}}, 0x80dbe6f0u, 1.5f * s, false); }
            panels_.label(cx + big * 0.76f, cy - big * 0.76f, std::format("{:.1f}x", camera_.zoom), 0xffdbe6f0u);
        }
        if (input_.gunner()) turret_markers(*own, p, view, s, on_screen);
        else if (const auto at = on_screen(input_.aim.value_or(nose))) panels_.ring(at->first, at->second, 15 * s, 0xffffb758, 2 * s);
        if (length(own->velocity) > 5) {
            const Vec3 going = to_float(normalized(own->velocity));
            if (const auto at = on_screen(going)) panels_.diamond(at->first, at->second, 8 * s, 0xff70e08a);
        }
        // Where the fire computer expects the target, and how widely it could have moved by then: aim inside the ring.
        const FireControl& f = own->fire;
        if (own->has_guns && f.adjust && f.solved && f.target.id) {
            const Vec3 x = rotate(p.rot, {1, 0, 0}), y = rotate(p.rot, {0, 1, 0});
            const Vec3 lead = f.lead + (input_.gunner() ? to_float(p.pos - view.pos) : Vec3{});  // from far behind a great ship, the place counts and not only the direction
            const float a = std::sqrt(std::max(0.01f, f.area_rr)), b = f.area_ru / a, c = std::sqrt(std::max(0.01f, f.area_uu - b * b));
            const u32 tone = f.in_reach ? 0xff5ce07a : 0xb047b3ff;
            std::vector<std::pair<float, float>> ring;
            for (int i = 0; i < 40; ++i) {
                const float q = float(i) / 40 * 2 * std::numbers::pi_v<float>, u = 1.5f * std::cos(q), t = 1.5f * std::sin(q);
                if (const auto at = on_screen(lead + x * (a * u) + y * (b * u + c * t))) ring.push_back(*at);
            }
            if (ring.size() == 40) panels_.path(ring, tone, 1.5f * s, true);
            if (const auto at = on_screen(lead)) {
                panels_.cross(at->first, at->second, 5 * s, tone);
                panels_.label(at->first + 34 * s, at->second - 24 * s, std::format("{:.0f}%", 100 * f.chance), tone);
            }
        }
    }
    for (const SceneMissile& m : scene.missiles) {  // ours, and those that come for us: how far and how soon
        const bool aboard = own && camera_.mode != CameraMode::Free, ours = aboard && m.owner == own->id, coming = aboard && m.target == own->id;
        if (!ours && !coming) continue;
        const Vec3 d = to_float(m.pos + m.velocity * missile_lag(m) - view.pos);
        const auto at = on_screen(d);
        const float far = length(d);
        const u32 tone = coming ? (std::fmod(seconds_since_start() * 3, 1.0) < 0.6 ? 0xff4a62ffu : 0x804a62ffu) : m.sees ? 0xd0ffb758u : 0x90a0a0a0u;
        if (at) {
            const float r = (coming ? 9.f : 6.f) * s;
            panels_.path({{at->first, at->second - r}, {at->first + r, at->second + r * 0.8f}, {at->first - r, at->second + r * 0.8f}}, tone, (coming ? 2.2f : 1.4f) * s, true);
            if (coming) panels_.tag(m.id, at->first, at->second, r, "", distance_text(far), tone, 1, true);
        } else if (coming) {  // behind us or off the picture: an arrow at the edge of a ring
            const Vec3 p = rotate(conjugate(view.rot), d);
            const float n = std::max(1e-3f, std::hypot(p.x, p.y)), x = p.x / n, y = -p.y / n, r = 0.30f * h, big = 11 * s;
            const float cx = w * 0.5f + x * r, cy = h * 0.5f + y * r;
            panels_.path({{cx + x * big, cy + y * big}, {cx - y * big * 0.7f, cy + x * big * 0.7f}, {cx + y * big * 0.7f, cy - x * big * 0.7f}}, tone, 2.4f * s, true);
            panels_.label(cx - x * 26 * s, cy - y * 26 * s - 7 * s, distance_text(far), 0xe0e6dcd2u);
        }
    }
    if (!commander_.on()) ship_markers(own, view, s, on_screen);
    if (!commander_.on()) squadrons_.draw(panels_, s);
    std::string clock;
    if (commander_.on()) {}  // its panels say so
    else if (scene.paused) clock = "Paused";
    else if (std::abs(scene.speed - 1) > 1e-6 || std::abs(scene.achieved - scene.speed) > 0.05 * scene.speed + 0.03) clock = std::format("{:g}x ({:.2f} actual)", scene.speed, scene.achieved);
    if (!clock.empty()) panels_.label(w * 0.5f, 18 * s, clock, 0xffffffff);
    if (!commander_.on() && !commander_.note().empty()) panels_.label(w * 0.5f, 66 * s, commander_.note(), 0xffffffff);
    if (commander_.on()) {}
    else if (window_ ? !window_->holding_mouse() : squadrons_.shown() && input_.mouse_free) panels_.label(w * 0.5f, 42 * s, squadrons_.shown() ? squadrons_.hint() : "Mouse free: click the view or press Esc to fly", 0xffdbe6f0);
    else if (input_.decoupled()) panels_.label(w * 0.5f, 42 * s, "Decoupled", 0xff47b3ff);
    else if (input_.drifting()) panels_.label(w * 0.5f, 42 * s, "Drift", 0xff47b3ff);

    const double now = seconds_since_start();
    for (auto& e : feed_.take_events()) {
        const bool own = !input_.ship.empty() && e.subject.starts_with(input_.ship) && (e.subject.size() == input_.ship.size() || e.subject[input_.ship.size()] == '/');
        if (own) sounds_.event(e.type);
        if (!own && !e.subject.empty() && e.type != "ship.destroyed") continue;
        if (e.type == "ship.destroyed") e.text = Commander::nice_name(e.subject) + " destroyed";
        std::erase_if(messages_, [&](const auto& m) { return m.second == e.text; });  // said again: only once on the screen
        messages_.emplace_back(now + 5, std::move(e.text));
    }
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
    std::vector<SceneFlash> flashes = feed_.take_flashes();
    sounds_.flashes(flashes);
    for (SceneFlash& f : flashes) effects_.push_back(std::move(f));
    if (effects_.size() > 6000) effects_.erase(effects_.begin(), effects_.end() - 6000);
    camera_.ship = input_.ship.empty() ? camera_.ship : input_.ship;
    handle_input(std::min(ms / 1000, 0.1));
    camera_.update(std::min(ms / 1000, 0.1), input_.aim);
    sounds_.update(camera_, input_.ship, viewer_.on);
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
    add_scene(graph_, target, viewer_.on ? viewer_.view() : camera_.view(), viewer_.on, flames);
    if (viewer_.on) viewer_.publish();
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
    access_.publish("/render/models", meshes_.list());
    if (!viewer_.on) viewer_.publish();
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
    const bool viewer = viewer_.on && viewer_picture_;
    add_scene(picture_graph_, target, viewer ? viewer_.view() : view, viewer, flames);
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
