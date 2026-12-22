#include "engine/renderer.h"
#include "base/files.h"

namespace ssg {
namespace {

struct ViewConstants {  // must match shaders/common.slang
    float width_px, height_px, aspect, unused;
};
struct Screenshot { u32 width = 1280, height = 720; bool ui = false; std::string path; };
struct ReloadAsset { std::string path = "all"; };

Json spread(const std::deque<float>& values) {
    if (values.empty()) return nullptr;
    std::vector<float> s(values.begin(), values.end());
    std::ranges::sort(s);
    auto at = [&](double q) { return std::round(double(s[size_t(q * double(s.size() - 1))]) * 1000) / 1000; };
    return {{"median_ms", at(0.5)}, {"p95_ms", at(0.95)}, {"p99_ms", at(0.99)}, {"worst_ms", at(1)}};
}

}  // namespace

Renderer::Renderer(Gpu& gpu, Access& access, HWND__* window) : gpu_(gpu), access_(access), shaders_(gpu, access), graph_(gpu), picture_graph_(gpu) {
    auto* d = gpu_.device();
    nvrhi::BindingLayoutDesc l;
    l.visibility = nvrhi::ShaderType::All;
    l.bindings = {nvrhi::BindingLayoutItem::PushConstants(0, sizeof(ViewConstants))};
    view_layout_ = d->createBindingLayout(l);
    nvrhi::BindingSetDesc b;
    b.bindings = {nvrhi::BindingSetItem::PushConstants(0, sizeof(ViewConstants))};
    view_set_ = d->createBindingSet(b, view_layout_);
    const auto plain = [this](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice*, nvrhi::IShader*) { p.bindingLayouts = {view_layout_}; };
    shaders_.add({"background", "background.slang", plain});
    shaders_.add({"triangle", "triangle.slang", plain});
    panels_ = std::make_unique<Panels>(gpu_, shaders_, access_, window);
    cmd_ = d->createCommandList();

    gpu_.crash_details = [this] { return Json{{"passes", graph_.list()}, {"shaders", shaders_.list()}, {"frame", frames_}, {"size", {gpu_.width(), gpu_.height()}}}; };
    gpu_.let_go_of_screen = [this] { graph_.begin(); };
    access_.publish("/render/device", gpu_.adapter());

    using K = CommandKind;
    {
        auto c = access_.commands.add<Screenshot>("render.screenshot", K::Session, "Draws one picture, saves it as a PNG and returns its path with brightness numbers. The player's view is untouched.");
        c.arg("width", &Screenshot::width).range(64, 7680);
        c.arg("height", &Screenshot::height).range(64, 4320);
        c.arg("ui", &Screenshot::ui).doc("also draw the panels");
        c.arg("path", &Screenshot::path).doc("where to save it, inside the project; empty picks a name in runs/screenshots");
        c.example({{"width", 1280}, {"height", 720}}).see({"/render/graph"}).on_host();
        c.check([](Context&, const Screenshot& a) {
            if (!a.path.empty() && (!a.path.ends_with(".png") || !inside_project(project_root() / a.path))) return fail("bad_argument", "'path' should be a .png file inside the project.", "path");
            return ok();
        });
        c.apply([this](Context&, const Screenshot& a) {
            const double start = seconds_since_start();
            const auto image = take_picture(a.width, a.height, a.ui);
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

void Renderer::add_scene(Graph& graph, Tex target) {
    const auto full = [this, &graph, target](const char* shader, u32 vertices) {
        return [this, &graph, target, shader, vertices](nvrhi::ICommandList* cmd) {
            auto* frame = graph.framebuffer(target);
            const auto info = frame->getFramebufferInfo();
            const ViewConstants view{float(info.width), float(info.height), float(info.width) / float(info.height), 0};
            nvrhi::GraphicsState s;
            s.pipeline = shaders_.pipeline(shader, frame);
            s.framebuffer = frame;
            s.bindings = {view_set_};
            s.viewport.addViewportAndScissorRect(nvrhi::Viewport(view.width_px, view.height_px));
            cmd->setGraphicsState(s);
            cmd->setPushConstants(&view, sizeof view);
            cmd->draw(nvrhi::DrawArguments().setVertexCount(vertices));
        };
    };
    graph.add({"background", {}, {target}, full("background", 3)});
    graph.add({"triangle", {target}, {target}, full("triangle", 3)});
}

void Renderer::frame() {
    gpu_.guard("frame", [this] { draw_frame(); });
}

std::optional<Image> Renderer::take_picture(u32 width, u32 height, bool ui) {
    std::optional<Image> image;
    if (!gpu_.guard("screenshot", [&] { image = draw_picture(width, height, ui); })) return std::nullopt;
    return image;
}

void Renderer::draw_frame() {
    shaders_.swap_if_ready();
    nvrhi::ITexture* back = gpu_.begin_frame();
    const double now = seconds_since_start(), ms = (now - last_) * 1000;
    last_ = now;
    frame_ms_.push_back(float(ms));
    if (frame_ms_.size() > 600) frame_ms_.pop_front();

    graph_.collect_times();
    panels_->build(ms, graph_.times());
    graph_.begin();
    const Tex target = back ? graph_.import("screen", back) : graph_.create("screen", gpu_.width(), gpu_.height(), nvrhi::Format::RGBA8_UNORM);
    cmd_->open();
    panels_->upload(cmd_);
    add_scene(graph_, target);
    graph_.add({"panels", {target}, {target}, [&](nvrhi::ICommandList* c) { panels_->draw(c, graph_.framebuffer(target)); }, back == nullptr});
    graph_.run(cmd_, true);
    cmd_->close();
    gpu_.device()->executeCommandList(cmd_);
    cpu_ms_.push_back(float((seconds_since_start() - now) * 1000));
    if (cpu_ms_.size() > 600) cpu_ms_.pop_front();
    gpu_.end_frame();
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
    access_.publish("/render/graph", graph_.list());
    access_.publish("/render/shaders", shaders_.list());
}

std::optional<Image> Renderer::draw_picture(u32 width, u32 height, bool ui) {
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
    add_scene(picture_graph_, target);
    if (ui) picture_graph_.add({"panels", {target}, {target}, [&](nvrhi::ICommandList* c) { panels_->draw(c, picture_graph_.framebuffer(target)); }});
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
