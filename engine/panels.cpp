#include "engine/panels.h"
#include "base/files.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <imgui.h>
#include <imgui_stdlib.h>

namespace ssg {

Panels::Panels(Gpu& gpu, Shaders& shaders, Access& access) : gpu_(gpu), shaders_(shaders), access_(access) {
    context_ = ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;  // panel positions are not worth a hidden file yet
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;
    io.BackendRendererName = "ssg_nvrhi";
    const fs::path font = "C:/Windows/Fonts/segoeui.ttf";
    if (fs::exists(font)) io.Fonts->AddFontFromFileTTF(font.string().c_str(), 18);
    if (const fs::path nicer = "C:/Windows/Fonts/bahnschrift.ttf"; fs::exists(nicer)) lettering_ = io.Fonts->AddFontFromFileTTF(nicer.string().c_str(), 18);
    ImGui::StyleColorsDark();
    auto& s = ImGui::GetStyle();
    s.WindowRounding = 4;
    s.Colors[ImGuiCol_WindowBg] = ImVec4(0.05f, 0.08f, 0.12f, 0.88f);

    auto* d = gpu_.device();
    sampler_ = d->createSampler(nvrhi::SamplerDesc().setAllFilters(true).setAllAddressModes(nvrhi::SamplerAddressMode::Clamp));
    nvrhi::BindingLayoutDesc l;
    l.visibility = nvrhi::ShaderType::All;
    l.bindings = {nvrhi::BindingLayoutItem::PushConstants(0, 16), nvrhi::BindingLayoutItem::Texture_SRV(0), nvrhi::BindingLayoutItem::Sampler(0)};
    layout_ = d->createBindingLayout(l);
    shaders_.add({"panels", "panels.slang", [this](nvrhi::GraphicsPipelineDesc& p, nvrhi::IDevice* dev, nvrhi::IShader* vs) {
        const nvrhi::VertexAttributeDesc a[] = {
            nvrhi::VertexAttributeDesc().setName("POSITION").setFormat(nvrhi::Format::RG32_FLOAT).setOffset(offsetof(ImDrawVert, pos)).setElementStride(sizeof(ImDrawVert)),
            nvrhi::VertexAttributeDesc().setName("TEXCOORD").setFormat(nvrhi::Format::RG32_FLOAT).setOffset(offsetof(ImDrawVert, uv)).setElementStride(sizeof(ImDrawVert)),
            nvrhi::VertexAttributeDesc().setName("COLOR").setFormat(nvrhi::Format::RGBA8_UNORM).setOffset(offsetof(ImDrawVert, col)).setElementStride(sizeof(ImDrawVert))};
        p.inputLayout = dev->createInputLayout(a, 3, vs);
        p.bindingLayouts = {layout_};
        auto& b = p.renderState.blendState.targets[0];
        b.enableBlend().setSrcBlend(nvrhi::BlendFactor::SrcAlpha).setDestBlend(nvrhi::BlendFactor::InvSrcAlpha).setSrcBlendAlpha(nvrhi::BlendFactor::One).setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha);
        p.renderState.rasterState.scissorEnable = true;
    }});
}

Panels::~Panels() {
    for (auto* t : ImGui::GetPlatformIO().Textures) { t->SetTexID(ImTextureID_Invalid); t->SetStatus(ImTextureStatus_Destroyed); }
    ImGui::DestroyContext(context_);
}

void Panels::send(std::string cmd, Json args) {
    access_.submit({{"cmd", std::move(cmd)}, {"args", std::move(args)}}, Caller::Player, [m = answer_mutex_, last = last_](Json r) {
        std::scoped_lock lock(*m);
        *last = r.value("ok", false) ? r.value("result", Json()).dump(2) : r["error"].dump(2);
    });
}

bool Panels::feed(const InputEvent& e) {
    auto& io = ImGui::GetIO();
    switch (e.kind) {
        case InputEvent::MousePlace: io.AddMousePosEvent(e.x, e.y); return false;
        case InputEvent::Button: io.AddMouseButtonEvent(e.code, e.down); return io.WantCaptureMouse;
        case InputEvent::Wheel: io.AddMouseWheelEvent(0, e.y); return io.WantCaptureMouse;
        case InputEvent::Text: io.AddInputCharacter(u32(e.code)); return io.WantTextInput;
        case InputEvent::Key: {
            static const std::map<int, ImGuiKey> keys{{VK_LEFT, ImGuiKey_LeftArrow}, {VK_RIGHT, ImGuiKey_RightArrow}, {VK_UP, ImGuiKey_UpArrow}, {VK_DOWN, ImGuiKey_DownArrow}, {VK_HOME, ImGuiKey_Home}, {VK_END, ImGuiKey_End},
                {VK_BACK, ImGuiKey_Backspace}, {VK_DELETE, ImGuiKey_Delete}, {VK_RETURN, ImGuiKey_Enter}, {VK_TAB, ImGuiKey_Tab}, {VK_ESCAPE, ImGuiKey_Escape}, {'A', ImGuiKey_A}, {'C', ImGuiKey_C}, {'V', ImGuiKey_V}, {'X', ImGuiKey_X}, {'Z', ImGuiKey_Z}};
            if (e.code == VK_LCONTROL || e.code == VK_RCONTROL) io.AddKeyEvent(ImGuiMod_Ctrl, e.down);
            if (e.code == VK_LSHIFT || e.code == VK_RSHIFT) io.AddKeyEvent(ImGuiMod_Shift, e.down);
            if (const auto k = keys.find(e.code); k != keys.end()) io.AddKeyEvent(k->second, e.down);
            return io.WantTextInput && e.code != VK_F12;
        }
        default: return false;
    }
}

void Panels::begin(double frame_ms) {
    taken_.clear();
    sides_before_ = std::exchange(sides_, {});
    auto& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(float(std::max(1u, gpu_.width())), float(std::max(1u, gpu_.height())));
    io.DeltaTime = float(std::clamp(frame_ms / 1000, 1e-4, 0.1));
    ImGui::NewFrame();
}

void Panels::ring(float x, float y, float radius, u32 colour, float width) { ImGui::GetBackgroundDrawList()->AddCircle({x, y}, radius, colour, 0, width); }
void Panels::cross(float x, float y, float size, u32 colour) {
    auto* d = ImGui::GetBackgroundDrawList();
    for (const auto& [dx, dy] : {std::pair{1.f, 0.f}, {-1.f, 0.f}, {0.f, 1.f}}) d->AddLine({x + dx * size * 0.4f, y + dy * size * 0.4f}, {x + dx * size, y + dy * size}, colour, 2);
}
void Panels::diamond(float x, float y, float size, u32 colour) { ImGui::GetBackgroundDrawList()->AddQuad({x, y - size}, {x + size, y}, {x, y + size}, {x - size, y}, colour, 1.5f); }
void Panels::path(const std::vector<std::pair<float, float>>& points, u32 colour, float width, bool closed) {
    std::vector<ImVec2> p;
    for (const auto& [x, y] : points) p.emplace_back(x, y);
    ImGui::GetBackgroundDrawList()->AddPolyline(p.data(), int(p.size()), colour, closed ? ImDrawFlags_Closed : 0, width);
}
void Panels::shape(const std::vector<std::pair<float, float>>& points, u32 colour) {
    std::vector<ImVec2> p;
    for (const auto& [x, y] : points) p.emplace_back(x, y);
    ImGui::GetBackgroundDrawList()->AddConcavePolyFilled(p.data(), int(p.size()), colour);
}
void Panels::text(float x, float y, const std::string& text, u32 colour, float size, float middle) {
    ImFont* font = lettering_ ? static_cast<ImFont*>(lettering_) : ImGui::GetFont();
    const ImVec2 wide = font->CalcTextSizeA(size, 1e6f, 0, text.c_str());
    auto* d = ImGui::GetBackgroundDrawList();
    const ImVec2 at{std::round(x - wide.x * middle), std::round(y)};
    const u32 dark = (colour >> 24) * 2 / 5 << 24;  // a soft edge all round, not a hard shadow to one side
    for (const auto& [dx, dy] : {std::pair{-1.f, 0.f}, {1.f, 0.f}, {0.f, -1.f}, {0.f, 1.f}}) d->AddText(font, size, {at.x + dx, at.y + dy}, dark, text.c_str());
    d->AddText(font, size, at, colour, text.c_str());
}
std::string distance_text(double m) {
    if (m < 100) return std::format("{:.0f} m", m);
    if (m < 995) return std::format("{:.0f} m", std::round(m / 10) * 10);
    return m < 9950 ? std::format("{:.1f} km", m / 1000) : std::format("{:.0f} km", m / 1000);
}

u32 Panels::mix(u32 a, u32 b, float share) {
    u32 out = 0;
    for (int i = 0; i < 32; i += 8) out |= u32(std::lround(float(a >> i & 255) * (1 - share) + float(b >> i & 255) * share)) << i;
    return out;
}

bool Panels::tag(u64 id, float x, float y, float half, const std::string& name, const std::string& detail, u32 colour, float strength, bool must, std::pair<float, float>* under) {
    const float s = ImGui::GetIO().DisplaySize.y / 1080, big = 14 * s, small = 12.5f * s, gap = 5 * s;
    ImFont* font = lettering_ ? static_cast<ImFont*>(lettering_) : ImGui::GetFont();
    const float wide = std::max(font->CalcTextSizeA(big, 1e6f, 0, name.c_str()).x, font->CalcTextSizeA(small, 1e6f, 0, detail.c_str()).x);
    const float high = (name.empty() ? 0 : big + 1 * s) + (detail.empty() ? 0 : small) + (under ? 10 * s : 0);
    auto box = [&](int side) -> std::array<float, 4> {
        const float x0 = side == 1 ? x + half * 1.7f + gap : side == 2 ? x - half * 1.7f - gap - wide : x - wide / 2, y0 = side == 0 ? y + half + gap : side == 3 ? y - half - gap - high : y - high / 2;
        return {x0, y0, x0 + wide, y0 + high};
    };
    auto free = [&](const std::array<float, 4>& b) {
        return std::ranges::none_of(taken_, [&](const auto& t) { return b[0] < t[2] + 4 * s && t[0] < b[2] + 4 * s && b[1] < t[3] + 2 * s && t[1] < b[3] + 2 * s; });
    };
    const auto before = sides_before_.find(id);
    const int first = before == sides_before_.end() ? 0 : before->second;
    int side = free(box(first)) ? first : -1;
    for (int i = 0; i < 4 && side < 0; ++i) if (free(box(i))) side = i;
    if (side < 0) { if (!must) return false; side = first; }
    const auto b = box(side);
    taken_.push_back(b);
    sides_[id] = side;
    const float middle = side == 1 ? 0.f : side == 2 ? 1.f : 0.5f, at = side == 1 ? b[0] : side == 2 ? b[2] : x;
    const u32 seen = u32(255 * strength) << 24, quiet = u32(205 * strength) << 24;
    float top = b[1];
    if (!name.empty()) { text(at, top, name, (mix(colour, 0xffffffff, 0.45f) & 0xffffff) | seen, big, middle); top += big + 1 * s; }
    if (!detail.empty()) { text(at, top, detail, 0xe6dcd2u | quiet, small, middle); top += small; }
    if (under) *under = {side == 1 ? b[0] : side == 2 ? b[2] - 56 * s : x - 28 * s, top + 4 * s};
    return true;
}

void Panels::gauge(float x, float y, float wide, float shield, float hull) {
    const float s = ImGui::GetIO().DisplaySize.y / 1080;
    auto* d = ImGui::GetBackgroundDrawList();
    for (const auto& [share, colour] : {std::pair{shield, 0xffffb44fu}, {hull, hull < 0.35f ? 0xff4a5effu : 0xfff1eae6u}}) {
        if (share < 0) continue;
        d->AddRectFilled({x, y}, {x + wide, y + 2 * s}, 0x46ffffffu);
        d->AddRectFilled({x, y}, {x + wide * std::min(share, 1.f), y + 2 * s}, colour);
        y += 4 * s;
    }
}

void Panels::label(float x, float y, const std::string& text_, u32 colour) { text(x, y, text_, colour, 14 * ImGui::GetIO().DisplaySize.y / 1080, 0.5f); }

// Everything about one ship's engines, straight from the simulation's own copy, with kill buttons.
void Panels::ship_window(const Scene& scene, const std::string& path) {
    const SceneShip* s = scene.find(path);
    if (!s) return;
    ImGui::SetNextWindowPos(ImVec2(float(gpu_.width()) - 16, 16), ImGuiCond_FirstUseEver, ImVec2(1, 0));
    ImGui::SetNextWindowSize(ImVec2(430, 520), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Ship")) {
        ImGui::Text("%s, %s, %.0f m/s", path.c_str(), s->type->name.c_str(), length(s->velocity));
        Json panel;
        {
            std::scoped_lock lock(*answer_mutex_);
            panel = *ship_;
        }
        if (ImGui::CollapsingHeader("Engines", ImGuiTreeNodeFlags_DefaultOpen) && ImGui::BeginTable("engines", 3))
        {
            for (const char* group : {"engines", "thrusters"})
                for (const auto& e : panel.value(group, Json::array())) {
                    const std::string id = e.value("id", "");
                    const bool alive = e.value("health_pct", 0.0) > 0;
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(id.c_str());
                    ImGui::TableNextColumn();
                    ImGui::ProgressBar(e.value("output_pct", 0.f) / 100, ImVec2(-1, 0));
                    ImGui::TableNextColumn();
                    ImGui::PushID(id.c_str());
                    if (ImGui::SmallButton(alive ? "Kill" : "Repair")) send("damage.set_component", {{"ship", path}, {"component", id}, {"health_frac", alive ? 0 : 1}});
                    ImGui::PopID();
                }
            ImGui::EndTable();
        }
        if (s->can_fly && ImGui::CollapsingHeader("Handling", ImGuiTreeNodeFlags_DefaultOpen)) {
            for (const auto& f : component_of<Handling>().type.fields) {
                if (f.type != FieldType::F32) continue;
                float v = *static_cast<const float*>(f.at(&s->handling));
                ImGui::SetNextItemWidth(150);
                if (ImGui::InputFloat(f.name.c_str(), &v, 0, 0, "%.3g", ImGuiInputTextFlags_EnterReturnsTrue)) send("helm.set_profile_value", {{"ship", path}, {"field", f.name}, {"value", v}});
                if (!f.help.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", f.help.c_str());
            }
        }
    }
    ImGui::End();
}

void Panels::build(double frame_ms, const Json& gpu_times, const Scene& scene, const std::string& ship) {
    frames_.push_back(float(frame_ms));
    if (frames_.size() > 180) frames_.pop_front();

    if (seconds_since_start() > next_poll_) {
        next_poll_ = seconds_since_start() + 0.1;
        access_.submit({{"cmd", "query.get"}, {"args", {{"paths", "/sim/time"}}}}, Caller::Player, [m = answer_mutex_, t = time_](Json r) {
            std::scoped_lock lock(*m);
            if (r.value("ok", false)) *t = r["result"]["rows"][0]["value"];
        });
        if (visible && !ship.empty()) access_.submit({{"cmd", "query.get"}, {"args", {{"paths", ship + "/panel"}}}}, Caller::Player, [m = answer_mutex_, to = ship_](Json r) {
            std::scoped_lock lock(*m);
            if (r.value("ok", false)) *to = r["result"]["rows"][0]["value"];
        });
    }
    Json time;
    {
        std::scoped_lock lock(*answer_mutex_);
        time = *time_;
        answer_ = *last_;
    }
    if (visible) {
        ship_window(scene, ship);
        ImGui::SetNextWindowPos(ImVec2(16, 16), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Engine (F12)", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            if (time.is_object()) {
                const bool paused = time.value("paused", false);
                ImGui::Text("Tick %llu, %.1f s, speed %.2f x", static_cast<unsigned long long>(time.value("tick", u64(0))), time.value("seconds", 0.0), time.value("achieved", 0.0));
                if (ImGui::Button(paused ? "Resume" : "Pause", ImVec2(90, 0))) send("sim.pause", {{"paused", !paused}});
                ImGui::SameLine();
                ImGui::BeginDisabled(!paused);
                if (ImGui::Button("One tick", ImVec2(90, 0))) send("sim.step", {{"ticks", 1}});
                ImGui::EndDisabled();
                for (const double speed : {0.25, 1.0, 4.0, 16.0}) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton(std::format("{}x", speed).c_str())) send("sim.set_speed", {{"factor", speed}});
                }
            }
            ImGui::Separator();
            const std::vector<float> f(frames_.begin(), frames_.end());
            ImGui::Text("Frame %.2f ms", frame_ms);
            ImGui::PlotLines("##frames", f.data(), int(f.size()), 0, nullptr, 0, 40, ImVec2(360, 40));
            if (ImGui::BeginTable("passes", 3, ImGuiTableFlags_BordersInnerH, ImVec2(360, 0))) {
                ImGui::TableSetupColumn("Pass");
                ImGui::TableSetupColumn("median ms");
                ImGui::TableSetupColumn("95% ms");
                ImGui::TableHeadersRow();
                for (const auto& [name, t] : gpu_times.items()) {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(name.c_str());
                    ImGui::TableNextColumn();
                    ImGui::Text("%.3f", t.value("median_ms", 0.0));
                    ImGui::TableNextColumn();
                    if (t.contains("p95_ms")) ImGui::Text("%.3f", t["p95_ms"].get<double>());
                }
                ImGui::EndTable();
            }
        }
        ImGui::End();

        ImGui::SetNextWindowPos(ImVec2(16, float(gpu_.height()) - 16), ImGuiCond_FirstUseEver, ImVec2(0, 1));
        ImGui::SetNextWindowSize(ImVec2(620, 220), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Commands")) {
            ImGui::SetNextItemWidth(-1);
            if (ImGui::InputTextWithHint("##line", "ship.spawn {\"type\": \"tie_ln\", \"id\": \"alpha_1\"}", &line_, ImGuiInputTextFlags_EnterReturnsTrue) && !line_.empty()) {
                const size_t space = line_.find(' ');
                Json args = space == std::string::npos ? Json::object() : Json::parse(line_.substr(space + 1), nullptr, false);
                if (args.is_discarded()) { std::scoped_lock lock(*answer_mutex_); *last_ = "The part after the name should be JSON, such as {\"id\": \"alpha_1\"}"; }
                else { send(line_.substr(0, space), std::move(args)); line_.clear(); }
            }
            ImGui::BeginChild("answer");
            ImGui::TextWrapped("%s", answer_.empty() ? "Type a command name and its arguments. cmd.search lists them all." : answer_.c_str());
            ImGui::EndChild();
        }
        ImGui::End();
    }
    if (!shaders_.problems().empty()) {  // always shown, even with the panels hidden
        ImGui::SetNextWindowPos(ImVec2(float(gpu_.width()) - 16, 16), ImGuiCond_Always, ImVec2(1, 0));
        ImGui::SetNextWindowSize(ImVec2(float(gpu_.width()) * 0.5f, 0));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.35f, 0.05f, 0.05f, 0.94f));
        ImGui::Begin("A shader has a mistake; the last good one is still in use", nullptr, ImGuiWindowFlags_NoSavedSettings);
        for (const auto& e : shaders_.problems()) ImGui::TextWrapped("%s:%d\n%s", e.file.c_str(), e.line, e.message.c_str());
        ImGui::End();
        ImGui::PopStyleColor();
    }
    ImGui::Render();
}

void Panels::upload(nvrhi::ICommandList* cmd) {
    auto* d = gpu_.device();
    for (auto* t : ImGui::GetPlatformIO().Textures) {
        if (t->Status == ImTextureStatus_WantCreate) {
            nvrhi::TextureDesc desc;
            desc.width = u32(t->Width);
            desc.height = u32(t->Height);
            desc.format = nvrhi::Format::RGBA8_UNORM;
            desc.debugName = "panel_font";
            desc.initialState = nvrhi::ResourceStates::ShaderResource;
            desc.keepInitialState = true;
            const auto texture = d->createTexture(desc);
            nvrhi::BindingSetDesc b;
            b.bindings = {nvrhi::BindingSetItem::PushConstants(0, 16), nvrhi::BindingSetItem::Texture_SRV(0, texture), nvrhi::BindingSetItem::Sampler(0, sampler_)};
            textures_.emplace_back(texture, d->createBindingSet(b, layout_));
            t->SetTexID(ImTextureID(textures_.size()));  // 1 is the first; 0 means none
        }
        if (t->Status == ImTextureStatus_WantCreate || t->Status == ImTextureStatus_WantUpdates) {
            cmd->writeTexture(textures_[size_t(t->GetTexID()) - 1].first, 0, 0, t->GetPixels(), size_t(t->GetPitch()));
            t->SetStatus(ImTextureStatus_OK);
        }
        if (t->Status == ImTextureStatus_WantDestroy && t->UnusedFrames > 3) {
            textures_[size_t(t->GetTexID()) - 1] = {};
            t->SetTexID(ImTextureID_Invalid);
            t->SetStatus(ImTextureStatus_Destroyed);
        }
    }
    const ImDrawData* data = ImGui::GetDrawData();
    if (!data || !data->TotalVtxCount) return;
    std::vector<ImDrawVert> v;
    std::vector<ImDrawIdx> i;
    v.reserve(size_t(data->TotalVtxCount));
    i.reserve(size_t(data->TotalIdxCount) + 1);
    for (const ImDrawList* list : data->CmdLists) {
        v.insert(v.end(), list->VtxBuffer.begin(), list->VtxBuffer.end());
        i.insert(i.end(), list->IdxBuffer.begin(), list->IdxBuffer.end());
    }
    if (i.size() % 2) i.push_back(0);  // copies are in steps of 4 bytes
    auto room = [&](nvrhi::BufferHandle& b, size_t bytes, bool vertex) {
        if (b && b->getDesc().byteSize >= bytes) return;
        nvrhi::BufferDesc desc;
        desc.byteSize = bytes * 2;
        desc.debugName = vertex ? "panel_vertices" : "panel_indices";
        desc.isVertexBuffer = vertex;
        desc.isIndexBuffer = !vertex;
        desc.initialState = vertex ? nvrhi::ResourceStates::VertexBuffer : nvrhi::ResourceStates::IndexBuffer;
        desc.keepInitialState = true;
        b = d->createBuffer(desc);
    };
    room(vertices_, v.size() * sizeof(ImDrawVert), true);
    room(indices_, i.size() * sizeof(ImDrawIdx), false);
    cmd->writeBuffer(vertices_, v.data(), v.size() * sizeof(ImDrawVert));
    cmd->writeBuffer(indices_, i.data(), i.size() * sizeof(ImDrawIdx));
}

void Panels::draw(nvrhi::ICommandList* cmd, nvrhi::IFramebuffer* target) {
    const ImDrawData* data = ImGui::GetDrawData();
    if (!data || !data->TotalVtxCount) return;
    const auto info = target->getFramebufferInfo();
    const float w = float(info.width), h = float(info.height), sx = w / data->DisplaySize.x, sy = h / data->DisplaySize.y;
    const float to_screen[4] = {2 / data->DisplaySize.x, -2 / data->DisplaySize.y, -1 - 2 * data->DisplayPos.x / data->DisplaySize.x, 1 + 2 * data->DisplayPos.y / data->DisplaySize.y};
    nvrhi::GraphicsState state;
    state.pipeline = shaders_.pipeline("panels", target);
    state.framebuffer = target;
    state.vertexBuffers = {{vertices_, 0, 0}};
    state.indexBuffer = {indices_, sizeof(ImDrawIdx) == 2 ? nvrhi::Format::R16_UINT : nvrhi::Format::R32_UINT, 0};
    state.bindings.resize(1);
    state.viewport.viewports = {nvrhi::Viewport(w, h)};
    state.viewport.scissorRects.resize(1);
    u32 first_vertex = 0, first_index = 0;
    for (const ImDrawList* list : data->CmdLists) {
        for (const ImDrawCmd& c : list->CmdBuffer) {
            if (c.UserCallback) continue;
            const int x0 = std::max(0, int((c.ClipRect.x - data->DisplayPos.x) * sx)), y0 = std::max(0, int((c.ClipRect.y - data->DisplayPos.y) * sy));
            const int x1 = std::min(int(w), int((c.ClipRect.z - data->DisplayPos.x) * sx)), y1 = std::min(int(h), int((c.ClipRect.w - data->DisplayPos.y) * sy));
            if (x1 <= x0 || y1 <= y0) continue;
            state.viewport.scissorRects[0] = nvrhi::Rect(x0, x1, y0, y1);
            state.bindings[0] = textures_[size_t(c.GetTexID()) - 1].second;
            cmd->setGraphicsState(state);
            cmd->setPushConstants(to_screen, sizeof to_screen);
            nvrhi::DrawArguments a;
            a.vertexCount = c.ElemCount;
            a.startIndexLocation = first_index + c.IdxOffset;
            a.startVertexLocation = first_vertex + c.VtxOffset;
            cmd->drawIndexed(a);
        }
        first_vertex += u32(list->VtxBuffer.Size);
        first_index += u32(list->IdxBuffer.Size);
    }
}

}  // namespace ssg
