#include "engine/panels.h"
#include "base/files.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_stdlib.h>

namespace ssg {

Panels::Panels(Gpu& gpu, Shaders& shaders, Access& access, HWND__* window) : gpu_(gpu), shaders_(shaders), access_(access), window_(window) {
    context_ = ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;  // panel positions are not worth a hidden file yet
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;
    io.BackendRendererName = "ssg_nvrhi";
    if (window_) ImGui_ImplWin32_Init(window_);
    const fs::path font = "C:/Windows/Fonts/segoeui.ttf";
    if (fs::exists(font)) io.Fonts->AddFontFromFileTTF(font.string().c_str(), 18);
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
    if (window_) ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext(context_);
}

void Panels::send(std::string cmd, Json args) {
    access_.submit({{"cmd", std::move(cmd)}, {"args", std::move(args)}}, Caller::Player, [m = answer_mutex_, last = last_](Json r) {
        std::scoped_lock lock(*m);
        *last = r.value("ok", false) ? r.value("result", Json()).dump(2) : r["error"].dump(2);
    });
}

void Panels::build(double frame_ms, const Json& gpu_times) {
    auto& io = ImGui::GetIO();
    if (window_) ImGui_ImplWin32_NewFrame();
    else { io.DisplaySize = ImVec2(float(gpu_.width()), float(gpu_.height())); io.DeltaTime = float(std::clamp(frame_ms / 1000, 1e-4, 0.1)); }
    ImGui::NewFrame();
    if (ImGui::IsKeyPressed(ImGuiKey_F1, false)) visible = !visible;
    frames_.push_back(float(frame_ms));
    if (frames_.size() > 180) frames_.pop_front();

    if (seconds_since_start() > next_poll_) {
        next_poll_ = seconds_since_start() + 0.1;
        access_.submit({{"cmd", "query.get"}, {"args", {{"paths", "/sim/time"}}}}, Caller::Player, [m = answer_mutex_, t = time_](Json r) {
            std::scoped_lock lock(*m);
            if (r.value("ok", false)) *t = r["result"]["rows"][0]["value"];
        });
    }
    Json time;
    {
        std::scoped_lock lock(*answer_mutex_);
        time = *time_;
        answer_ = *last_;
    }
    if (visible) {
        ImGui::SetNextWindowPos(ImVec2(16, 16), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Engine (F1)", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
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
