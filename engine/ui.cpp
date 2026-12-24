#include "engine/ui.h"
#include "base/files.h"
#include "sim/catalog.h"

#include <RmlUi/Core.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/DataVariable.h>

#include <future>

namespace ssg {
namespace {

// Lets a screen read any JSON value: {{d.speed_mps}}, data-for="e : d.engines".
Rml::DataVariable json_variable(Json* j);
struct JsonDefinition final : Rml::VariableDefinition {
    explicit JsonDefinition(Rml::DataVariableType t) : VariableDefinition(t) {}
    bool Get(void* p, Rml::Variant& out) override {
        const Json& j = *static_cast<const Json*>(p);
        if (j.is_boolean()) out = j.get<bool>();
        else if (j.is_number_integer()) out = j.get<i64>();
        else if (j.is_number()) out = j.get<double>();
        else if (j.is_string()) out = Rml::String(j.get_ref<const std::string&>());
        else if (j.is_null()) out = 0;  // not there yet: hides what depends on it and leaves bars empty
        else return false;
        return true;
    }
    int Size(void* p) override { return int(static_cast<const Json*>(p)->size()); }
    Rml::DataVariable Child(void* p, const Rml::DataAddressEntry& a) override {
        static Json none;
        Json& j = *static_cast<Json*>(p);
        if (j.is_array()) {
            if (a.name == "size") return Rml::MakeLiteralIntVariable(int(j.size()));
            return a.index >= 0 && size_t(a.index) < j.size() ? json_variable(&j[size_t(a.index)]) : json_variable(&none);
        }
        static Json clear = "transparent";  // a row that is just going away: no colour, and no complaint
        if (a.name == "colour" && !j.contains("colour")) return json_variable(&clear);
        const auto it = j.is_object() ? j.find(a.name) : j.end();
        return j.is_object() && it != j.end() ? json_variable(&*it) : json_variable(&none);
    }
};
Rml::DataVariable json_variable(Json* j) {
    static JsonDefinition scalar(Rml::DataVariableType::Scalar), list(Rml::DataVariableType::Array), object(Rml::DataVariableType::Struct);
    return {j->is_array() ? &list : j->is_object() ? &object : &scalar, j};
}

// A ship from above, bow to the right: its hit shape, lit from the bow. White, so that a screen can colour it. Alpha is already in the colours.
constexpr int kShotWide = 256, kShotHigh = 104;
std::vector<u8> ship_picture(const ShipType& type) {
    std::vector<u8> out(size_t(kShotWide) * kShotHigh * 4);
    const double scale = std::max(type.length_m / (kShotWide - 8.0), type.width_m / (kShotHigh - 8.0));  // metres in a pixel
    const Vec3 middle = (type.low + type.high) * 0.5f;
    const Vec3 light = normalized(Vec3{-0.45f, 0.8f, -0.4f});
    constexpr int kFine = 2;
    for (int y = 0; y < kShotHigh; ++y) for (int x = 0; x < kShotWide; ++x) {
        float shine = 0, cover = 0;
        for (int k = 0; k < kFine * kFine; ++k) {
            const double px = x + (k % kFine + 0.5) / kFine - kShotWide * 0.5, py = y + (k / kFine + 0.5) / kFine - kShotHigh * 0.5;
            const DVec3 top{middle.x + py * scale, double(type.high.y) + 5, middle.z - px * scale}, bottom{top.x, double(type.low.y) - 5, top.z};
            const auto hit = type.shape.first(top, bottom);
            if (!hit) continue;
            const float height = 1 - float(hit->when);  // what stands higher is a little brighter
            cover += 1;
            shine += 0.22f + 0.55f * std::max(0.f, dot(hit->normal, light)) + 0.2f * height;
        }
        const float n = kFine * kFine;
        u8* to = &out[size_t(y * kShotWide + x) * 4];
        to[0] = to[1] = to[2] = u8(std::clamp(shine / n, 0.f, 1.f) * 255);
        to[3] = u8(cover / n * 255);
    }
    return out;
}

struct Open { std::string screen; bool toggle = false; };
struct Close { std::string screen; };
struct Click { std::string element; };
struct Inspect { EntityRef ship; };
struct None {};

int modifiers() { return 0; }

}  // namespace

struct Ui::Screen : Rml::EventListener {
    Ui* ui{};
    std::string name, source;
    double every_s = 0.1, next_s = 0;
    Rml::ElementDocument* document{};
    Json data = Json::object();
    Rml::DataModelHandle model;
    std::shared_ptr<std::pair<std::mutex, std::optional<Json>>> fresh = std::make_shared<std::pair<std::mutex, std::optional<Json>>>();
    void ProcessEvent(Rml::Event& e) override { ui->clicked(e.GetTargetElement()); }
};

struct Ui::Impl final : Rml::RenderInterface, Rml::SystemInterface {
    struct Geometry { std::vector<Rml::Vertex> vertices; std::vector<int> indices; };
    struct Texture { nvrhi::TextureHandle texture; nvrhi::BindingSetHandle set; std::vector<u8> pixels; u32 width{}, height{}; };
    struct Call { Texture* texture; u32 first_index, count; bool clipped; nvrhi::Rect clip; };

    Ui& ui;
    Rml::Context* context{};
    nvrhi::SamplerHandle sampler;
    nvrhi::BindingLayoutHandle layout;
    nvrhi::BufferHandle vertices, indices;
    std::set<Texture*> waiting;                                   // pixels not yet on the card
    std::vector<std::pair<u64, std::unique_ptr<Texture>>> dying;  // kept a few frames, since the card may still read them
    Texture white;
    std::vector<Rml::Vertex> v;
    std::vector<u32> i;
    std::vector<Call> calls;
    bool clipped = false;
    nvrhi::Rect clip;
    u64 frame = 0;
    std::vector<std::string> errors;
    std::map<std::string, std::shared_future<std::vector<u8>>> shots;  // pictures of ships, made once each in the background
    std::map<Texture*, std::string> drying;                            // textures whose picture is still being made

    explicit Impl(Ui& u) : ui(u) {}

    double GetElapsedTime() override { return seconds_since_start(); }
    bool LogMessage(Rml::Log::Type type, const Rml::String& text) override {
        if (type == Rml::Log::LT_ERROR || type == Rml::Log::LT_ASSERT || type == Rml::Log::LT_WARNING) {
            log_warn("ui: {}", text);
            errors.push_back(text);
            if (errors.size() > 20) errors.erase(errors.begin());
        }
        return true;
    }
    Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> a, Rml::Span<const int> b) override {
        return Rml::CompiledGeometryHandle(new Geometry{{a.begin(), a.end()}, {b.begin(), b.end()}});
    }
    void ReleaseGeometry(Rml::CompiledGeometryHandle g) override { delete reinterpret_cast<Geometry*>(g); }
    void RenderGeometry(Rml::CompiledGeometryHandle g, Rml::Vector2f move, Rml::TextureHandle t) override {
        const auto& shape = *reinterpret_cast<const Geometry*>(g);
        Texture* texture = t ? reinterpret_cast<Texture*>(t) : &white;
        const u32 base = u32(v.size()), first = u32(i.size());
        for (Rml::Vertex x : shape.vertices) { x.position += move; v.push_back(x); }
        for (const int k : shape.indices) i.push_back(base + u32(k));
        if (!calls.empty()) {  // join with the call before if nothing changed
            Call& last = calls.back();
            if (last.texture == texture && last.clipped == clipped && (!clipped || (last.clip.minX == clip.minX && last.clip.maxX == clip.maxX && last.clip.minY == clip.minY && last.clip.maxY == clip.maxY))) { last.count += u32(shape.indices.size()); return; }
        }
        calls.push_back({texture, first, u32(shape.indices.size()), clipped, clip});
    }
    void make(Texture& t) {
        nvrhi::TextureDesc d;
        d.width = t.width;
        d.height = t.height;
        d.format = nvrhi::Format::RGBA8_UNORM;
        d.debugName = "ui_texture";
        d.initialState = nvrhi::ResourceStates::ShaderResource;
        d.keepInitialState = true;
        t.texture = ui.gpu_.device()->createTexture(d);
        nvrhi::BindingSetDesc b;
        b.bindings = {nvrhi::BindingSetItem::PushConstants(0, 16), nvrhi::BindingSetItem::Texture_SRV(0, t.texture), nvrhi::BindingSetItem::Sampler(0, sampler)};
        t.set = ui.gpu_.device()->createBindingSet(b, layout);
        waiting.insert(&t);
    }
    Rml::TextureHandle LoadTexture(Rml::Vector2i& size, const Rml::String& source) override {
        const size_t at = source.rfind("ship:");
        const auto data = ui.catalog ? ui.catalog() : nullptr;
        const std::string id = at == std::string::npos ? "" : source.substr(at + 5);
        if (!data || !data->ships.contains(id)) { log_warn("ui: there is no picture {}", source); return 0; }
        if (!shots.contains(id)) shots[id] = std::async(std::launch::async, [data, id] { return ship_picture(data->ships.at(id)); }).share();
        size = {kShotWide, kShotHigh};
        auto* t = new Texture;
        t->width = kShotWide;
        t->height = kShotHigh;
        t->pixels.assign(size_t(kShotWide) * kShotHigh * 4, 0);
        make(*t);
        drying[t] = id;
        return Rml::TextureHandle(t);
    }
    Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> source, Rml::Vector2i size) override {
        auto* t = new Texture;
        t->width = u32(size.x);
        t->height = u32(size.y);
        t->pixels.assign(source.begin(), source.end());
        make(*t);
        return Rml::TextureHandle(t);
    }
    void ReleaseTexture(Rml::TextureHandle h) override {
        auto* t = reinterpret_cast<Texture*>(h);
        waiting.erase(t);
        drying.erase(t);
        dying.emplace_back(frame + 4, t);
    }
    void EnableScissorRegion(bool on) override { clipped = on; }
    void SetScissorRegion(Rml::Rectanglei r) override { clip = nvrhi::Rect(r.Left(), r.Right(), r.Top(), r.Bottom()); }
};

Ui::Ui(Gpu& gpu, Shaders& shaders, Access& access) : gpu_(gpu), shaders_(shaders), access_(access), impl_(std::make_unique<Impl>(*this)) {
    auto* d = gpu_.device();
    impl_->sampler = d->createSampler(nvrhi::SamplerDesc().setAllFilters(true).setAllAddressModes(nvrhi::SamplerAddressMode::Clamp));
    nvrhi::BindingLayoutDesc l;
    l.visibility = nvrhi::ShaderType::All;
    l.bindings = {nvrhi::BindingLayoutItem::PushConstants(0, 16), nvrhi::BindingLayoutItem::Texture_SRV(0), nvrhi::BindingLayoutItem::Sampler(0)};
    impl_->layout = d->createBindingLayout(l);
    shaders_.add({"ui", "panels.slang", [this](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice* dev, nvrhi::IShader* vs) {
        const auto attribute = [](const char* name, nvrhi::Format f, size_t offset) { return nvrhi::VertexAttributeDesc().setName(name).setFormat(f).setOffset(u32(offset)).setElementStride(sizeof(Rml::Vertex)); };
        const nvrhi::VertexAttributeDesc a[] = {attribute("POSITION", nvrhi::Format::RG32_FLOAT, offsetof(Rml::Vertex, position)), attribute("TEXCOORD", nvrhi::Format::RG32_FLOAT, offsetof(Rml::Vertex, tex_coord)),
                                                attribute("COLOR", nvrhi::Format::RGBA8_UNORM, offsetof(Rml::Vertex, colour))};
        p.inputLayout = dev->createInputLayout(a, 3, vs);
        p.bindingLayouts = {impl_->layout};
        p.renderState.blendState.targets[0].enableBlend().setSrcBlend(nvrhi::BlendFactor::One).setDestBlend(nvrhi::BlendFactor::InvSrcAlpha).setSrcBlendAlpha(nvrhi::BlendFactor::One).setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha);
        p.renderState.rasterState.scissorEnable = true;
    }});
    impl_->white.width = impl_->white.height = 1;
    impl_->white.pixels.assign(4, 255);
    impl_->make(impl_->white);

    Rml::SetSystemInterface(impl_.get());
    Rml::SetRenderInterface(impl_.get());
    if (!Rml::Initialise()) throw std::runtime_error("the user interface library did not start");
    for (const char* font : {"C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/segoeuib.ttf", "C:/Windows/Fonts/bahnschrift.ttf", "C:/Windows/Fonts/SegoeIcons.ttf", "C:/Windows/Fonts/segmdl2.ttf"})
        if (fs::exists(font)) Rml::LoadFontFace(font, font == std::string("C:/Windows/Fonts/segoeui.ttf"));
    impl_->context = Rml::CreateContext("player", {int(gpu.width()), int(gpu.height())});

    using K = CommandKind;
    auto exists = [](Context&, const std::string& name) {
        std::vector<std::string> all;
        std::error_code ec;
        for (const auto& f : fs::directory_iterator(project_root() / "data" / "ui" / "screens", ec)) if (f.path().extension() == ".rml") all.push_back(f.path().stem().string());
        if (std::ranges::find(all, name) != all.end()) return ok();
        Result r = fail("unknown_target", std::format("There is no screen called '{}'.", name), "screen");
        r.error->did_you_mean = closest(name, all);
        return r;
    };
    {
        auto c = access_.commands.add<Open>("ui.open", K::Session, "Shows a screen from data/ui/screens.");
        c.arg("screen", &Open::screen).need().doc("File name without .rml");
        c.arg("toggle", &Open::toggle).doc("Hide it if it is already open");
        c.example({{"screen", "inspector"}}).see({"/ui"}).on_host();
        c.check([exists](Context& x, const Open& a) { return exists(x, a.screen); });
        c.apply([this](Context&, const Open& a) {
            if (a.toggle && open(a.screen)) { hide(a.screen); return ok({{"open", false}}); }
            if (Result r = show(a.screen); !r) return r;
            return ok({{"open", true}});
        });
    }
    {
        auto c = access_.commands.add<Close>("ui.close", K::Session, "Hides a screen.");
        c.arg("screen", &Close::screen).need();
        c.example({{"screen", "inspector"}}).on_host();
        c.check([exists](Context& x, const Close& a) { return exists(x, a.screen); });
        c.apply([this](Context&, const Close& a) { hide(a.screen); return ok(); });
    }
    {
        auto c = access_.commands.add<None>("ui.reload", K::Session, "Reads the screens and styles again. Saving a file does this by itself.");
        c.example(Json::object()).see({"/ui"}).on_host();
        c.apply([this](Context&, const None&) { reload(); return impl_->errors.empty() ? ok() : fail("bad_data", impl_->errors.back()); });
    }
    {
        auto c = access_.commands.add<Click>("ui.click", K::Session, "Clicks an element with the real mouse path, so a hidden or covered button fails as it would for a person.");
        c.arg("element", &Click::element).need().doc("Id of the element, from /ui/tree");
        c.example({{"element", "kill_engine_s_d"}}).see({"/ui"}).on_host();
        c.apply([this](Context&, const Click& a) {
            for (auto& [name, s] : screens_) {
                Rml::Element* e = s->document ? s->document->GetElementById(a.element) : nullptr;
                if (!e || !e->IsVisible(true)) continue;
                e->ScrollIntoView(Rml::ScrollIntoViewOptions(Rml::ScrollAlignment::Nearest));
                impl_->context->Update();
                const auto at = e->GetAbsoluteOffset(Rml::BoxArea::Border), size = e->GetBox().GetSize(Rml::BoxArea::Border);
                impl_->context->ProcessMouseMove(int(at.x + size.x / 2), int(at.y + size.y / 2), modifiers());
                Rml::Element* hit = impl_->context->GetHoverElement();
                while (hit && hit != e) hit = hit->GetParentNode();
                if (!hit) return fail("precondition_failed", std::format("'{}' is covered by something else or off the screen.", a.element), "element");
                impl_->context->ProcessMouseButtonDown(0, modifiers());
                impl_->context->ProcessMouseButtonUp(0, modifiers());
                return ok({{"screen", name}});
            }
            return fail("unknown_target", std::format("No open screen shows '{}'.", a.element), "element");
        });
    }
    {
        auto c = access_.commands.add<Inspect>("ui.inspect", K::Session, "Opens the inspector.");
        c.arg("ship", &Inspect::ship).need().has("Ship");
        c.example({{"ship", "/ships/red_1"}}).on_host();
        c.apply([this](Context& x, const Inspect& a) { (void)x; (void)a; return show("inspector"); });
    }
}

Ui::~Ui() {
    for (auto& [name, s] : screens_) if (s->document) s->document->RemoveEventListener(Rml::EventId::Click, s.get());
    screens_.clear();
    Rml::Shutdown();
}

std::string Ui::fill(std::string text) const {
    const std::string name = ship.substr(ship.rfind('/') + 1);
    if (text == "{ship}") return ship;
    for (size_t at; (at = text.find("{ship}")) != std::string::npos;) text.replace(at, 6, name);
    return text;
}

bool Ui::open(const std::string& name) const {
    const auto it = screens_.find(name);
    return it != screens_.end() && it->second->document;
}

void Ui::set(const std::string& name, bool shown) {
    if (open(name) == shown || (shown && seconds_since_start() < try_again_s_)) return;
    if (!shown) hide(name);
    else if (Result r = show(name); !r) { log_warn("ui: {}: {}", name, r.error->message); try_again_s_ = seconds_since_start() + 1; }
}

Result Ui::show(const std::string& name) {
    if (open(name)) return ok();
    auto s = std::make_unique<Screen>();
    s->ui = this;
    s->name = name;
    Rml::DataModelConstructor c = impl_->context->CreateDataModel(name);
    if (!c) return fail("failed", "The screen is still closing. Try again.");
    c.BindCustomDataVariable("d", json_variable(&s->data));
    s->model = c.GetModelHandle();
    impl_->errors.clear();
    s->document = impl_->context->LoadDocument((project_root() / "data" / "ui" / "screens" / (name + ".rml")).string());
    if (!s->document) {
        impl_->context->RemoveDataModel(name);
        return fail("bad_data", impl_->errors.empty() ? "The screen could not be read." : impl_->errors.back());
    }
    s->source = s->document->GetAttribute<Rml::String>("q-source", "");
    s->every_s = 1.0 / std::clamp(s->document->GetAttribute<double>("q-rate", 10), 1.0, 60.0);
    s->document->AddEventListener(Rml::EventId::Click, s.get());
    s->document->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
    screens_[name] = std::move(s);
    return ok();
}

void Ui::hide(const std::string& name) {
    const auto it = screens_.find(name);
    if (it == screens_.end()) return;
    it->second->document->RemoveEventListener(Rml::EventId::Click, it->second.get());
    it->second->document->Close();
    impl_->context->Update();  // closing happens here; only then may the values go
    impl_->context->RemoveDataModel(name);
    screens_.erase(it);
}

void Ui::reload() {
    reload_ = false;
    std::vector<std::string> names;
    for (const auto& [name, s] : screens_) names.push_back(name);
    Rml::Factory::ClearStyleSheetCache();
    Rml::Factory::ClearTemplateCache();
    std::vector<std::string> errors;
    for (const auto& name : names) {
        hide(name);
        if (Result r = show(name); !r) access_.emit_from_outside("ui.reloaded", "", {{"screen", name}, {"error", r.error->message}});
        errors.insert(errors.end(), impl_->errors.begin(), impl_->errors.end());
    }
    impl_->errors = errors;
}

void Ui::clicked(Rml::Element* e) {
    while (e && !e->HasAttribute("cmd")) e = e->GetParentNode();
    if (!e) return;
    Json args = Json::object();
    for (const auto& [key, value] : e->GetAttributes()) {
        if (!key.starts_with("arg-")) continue;
        const std::string text = fill(value.Get<Rml::String>());
        Json j = Json::parse(text, nullptr, false);
        args[key.substr(4)] = j.is_discarded() || j.is_string() ? Json(text) : j;
    }
    const std::string cmd = e->GetAttribute<Rml::String>("cmd", ""), id = e->GetId();
    access_.submit({{"cmd", cmd}, {"args", args}, {"input_s", seconds_since_start()}}, Caller::Player, [this, cmd, id](const Json& r) {
        const bool good = r.value("ok", false);
        if (!good) log_warn("ui: {} was refused: {}", cmd, r["error"].value("message", ""));
        access_.emit_from_outside("ui.clicked", "", {{"element", id}, {"cmd", cmd}, {"ok", good}});
    });
}

bool Ui::feed(const InputEvent& e) {
    auto* c = impl_->context;
    switch (e.kind) {
        case InputEvent::MousePlace: pointer_on_screen_ = !c->ProcessMouseMove(int(e.x), int(e.y), 0); return pointer_on_screen_;
        case InputEvent::Button: return e.down ? !c->ProcessMouseButtonDown(e.code, 0) : !c->ProcessMouseButtonUp(e.code, 0);
        case InputEvent::Wheel: return pointer_on_screen_ && !c->ProcessMouseWheel(-e.y, 0);
        default: return false;
    }
}

void Ui::update(u32 width, u32 height) {
    if (reload_) reload();
    auto* c = impl_->context;
    c->SetDimensions({int(width), int(height)});
    c->SetDensityIndependentPixelRatio(std::max(0.5f, float(height) / 1440));
    const double now = seconds_since_start();
    for (auto& [name, s] : screens_) {
        std::optional<Json> fresh;
        {
            std::scoped_lock lock(s->fresh->first);
            fresh.swap(s->fresh->second);
        }
        if (fresh && *fresh != s->data) { s->data = std::move(*fresh); s->model.DirtyVariable("d"); }
        if (s->source.empty() || now < s->next_s) continue;
        s->next_s = now + s->every_s;
        access_.submit({{"cmd", "query.get"}, {"args", {{"paths", fill(s->source)}}}}, Caller::Player, [to = s->fresh](Json r) {
            Json value = Json::object();
            if (r.value("ok", false) && !r["result"]["rows"].empty()) value = std::move(r["result"]["rows"][0]["value"]);
            std::scoped_lock lock(to->first);
            to->second = std::move(value);
        });
    }
    impl_->v.clear();
    impl_->i.clear();
    impl_->calls.clear();
    impl_->clipped = false;
    c->Update();
    c->Render();
    ++impl_->frame;
    std::erase_if(impl_->dying, [&](const auto& t) { return t.first < impl_->frame; });
    if (impl_->frame % 15 == 0) publish();
}

void Ui::publish() {
    Json open = Json::array(), tree = Json::array();
    for (const auto& [name, s] : screens_) {
        open.push_back(name);
        Rml::ElementList all;
        s->document->QuerySelectorAll(all, "[id]");
        for (auto* e : all) {
            if (!e->IsVisible(true)) continue;
            const auto at = e->GetAbsoluteOffset(Rml::BoxArea::Border), size = e->GetBox().GetSize(Rml::BoxArea::Border);
            Json j = {{"screen", name}, {"id", e->GetId()}, {"at_px", {int(at.x), int(at.y), int(size.x), int(size.y)}}};
            if (e->HasAttribute("cmd")) j["cmd"] = e->GetAttribute<Rml::String>("cmd", "");
            if (Rml::String text = e->GetInnerRML(); text.size() < 80 && text.find('<') == Rml::String::npos) j["text"] = text;
            tree.push_back(std::move(j));
        }
    }
    access_.publish("/ui", {{"screens", open}, {"errors", impl_->errors}, {"tree", tree}});
}

void Ui::upload(nvrhi::ICommandList* cmd) {
    std::erase_if(impl_->drying, [&](const auto& d) {
        const auto& shot = impl_->shots[d.second];
        if (shot.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
        d.first->pixels = shot.get();
        impl_->waiting.insert(d.first);
        return true;
    });
    for (auto* t : impl_->waiting) cmd->writeTexture(t->texture, 0, 0, t->pixels.data(), size_t(t->width) * 4);
    for (auto* t : impl_->waiting) t->pixels = {};
    impl_->waiting.clear();
    if (impl_->i.empty()) return;
    auto room = [&](nvrhi::BufferHandle& b, size_t bytes, bool vertex) {
        if (b && b->getDesc().byteSize >= bytes) return;
        nvrhi::BufferDesc desc;
        desc.byteSize = bytes * 2;
        desc.debugName = vertex ? "ui_vertices" : "ui_indices";
        desc.isVertexBuffer = vertex;
        desc.isIndexBuffer = !vertex;
        desc.initialState = vertex ? nvrhi::ResourceStates::VertexBuffer : nvrhi::ResourceStates::IndexBuffer;
        desc.keepInitialState = true;
        b = gpu_.device()->createBuffer(desc);
    };
    room(impl_->vertices, impl_->v.size() * sizeof(Rml::Vertex), true);
    room(impl_->indices, impl_->i.size() * sizeof(u32), false);
    cmd->writeBuffer(impl_->vertices, impl_->v.data(), impl_->v.size() * sizeof(Rml::Vertex));
    cmd->writeBuffer(impl_->indices, impl_->i.data(), impl_->i.size() * sizeof(u32));
}

void Ui::draw(nvrhi::ICommandList* cmd, nvrhi::IFramebuffer* target) {
    if (impl_->i.empty()) return;
    const auto info = target->getFramebufferInfo();
    const auto size = impl_->context->GetDimensions();
    const float sx = float(info.width) / float(size.x), sy = float(info.height) / float(size.y);
    const float to_screen[4] = {2 / float(size.x), -2 / float(size.y), -1, 1};
    nvrhi::GraphicsState state;
    state.pipeline = shaders_.pipeline("ui", target);
    state.framebuffer = target;
    state.vertexBuffers = {{impl_->vertices, 0, 0}};
    state.indexBuffer = {impl_->indices, nvrhi::Format::R32_UINT, 0};
    state.bindings.resize(1);
    state.viewport.viewports = {nvrhi::Viewport(float(info.width), float(info.height))};
    state.viewport.scissorRects.resize(1);
    for (const auto& c : impl_->calls) {
        nvrhi::Rect r(0, int(info.width), 0, int(info.height));
        if (c.clipped) r = nvrhi::Rect(std::max(0, int(float(c.clip.minX) * sx)), std::min(int(info.width), int(float(c.clip.maxX) * sx)), std::max(0, int(float(c.clip.minY) * sy)), std::min(int(info.height), int(float(c.clip.maxY) * sy)));
        if (r.maxX <= r.minX || r.maxY <= r.minY) continue;
        state.viewport.scissorRects[0] = r;
        state.bindings[0] = c.texture->set;
        cmd->setGraphicsState(state);
        cmd->setPushConstants(to_screen, sizeof to_screen);
        cmd->drawIndexed(nvrhi::DrawArguments().setVertexCount(c.count).setStartIndexLocation(c.first_index));
    }
}

}  // namespace ssg
