// Developer panels (Dear ImGui). They act only through commands, like everyone else.
#pragma once
#include "engine/shaders.h"

struct ImGuiContext;

namespace ssg {

class Panels {
public:
    Panels(Gpu& gpu, Shaders& shaders, Access& access, HWND__* window);
    ~Panels();
    Panels(const Panels&) = delete;

    void build(double frame_ms, const Json& gpu_times);                       // window thread, once a frame
    void upload(nvrhi::ICommandList* cmd);                                    // fonts and vertices, before drawing
    void draw(nvrhi::ICommandList* cmd, nvrhi::IFramebuffer* target);         // stretches to the size of the target
    bool visible = true;

private:
    void send(std::string cmd, Json args);
    Gpu& gpu_;
    Shaders& shaders_;
    Access& access_;
    HWND__* window_;
    ImGuiContext* context_{};
    nvrhi::SamplerHandle sampler_;
    nvrhi::BindingLayoutHandle layout_;
    nvrhi::BufferHandle vertices_, indices_;
    std::vector<std::pair<nvrhi::TextureHandle, nvrhi::BindingSetHandle>> textures_;
    std::string line_, answer_;
    std::deque<float> frames_;
    std::shared_ptr<std::mutex> answer_mutex_ = std::make_shared<std::mutex>();
    std::shared_ptr<Json> time_ = std::make_shared<Json>();
    std::shared_ptr<std::string> last_ = std::make_shared<std::string>();
    double next_poll_ = 0;
};

}  // namespace ssg
