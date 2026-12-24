// Developer panels (Dear ImGui). They act only through commands, like everyone else.
#pragma once
#include "engine/scene.h"
#include "engine/shaders.h"
#include "engine/window.h"

struct ImGuiContext;

namespace ssg {

class Panels {
public:
    Panels(Gpu& gpu, Shaders& shaders, Access& access);
    ~Panels();
    Panels(const Panels&) = delete;

    bool feed(const InputEvent& e);                                           // true if a panel used it
    void begin(double frame_ms);                                              // once a frame, then markers, then build
    void ring(float x, float y, float radius, u32 colour, float width);       // markers, in pixels; colours are 0xAABBGGRR
    void cross(float x, float y, float size, u32 colour);
    void diamond(float x, float y, float size, u32 colour);
    void path(const std::vector<std::pair<float, float>>& points, u32 colour, float width, bool closed);
    void label(float x, float y, const std::string& text, u32 colour);        // centred
    void shape(const std::vector<std::pair<float, float>>& points, u32 colour);  // filled
    void text(float x, float y, const std::string& text, u32 colour, float size, float middle);  // middle: 0 begins at x, 0.5 is centred
    void build(double frame_ms, const Json& gpu_times, const Scene& scene, const std::string& ship);
    void upload(nvrhi::ICommandList* cmd);                                    // fonts and vertices, before drawing
    void draw(nvrhi::ICommandList* cmd, nvrhi::IFramebuffer* target);         // stretches to the size of the target
    bool visible = true;

private:
    void send(std::string cmd, Json args);
    void ship_window(const Scene& scene, const std::string& ship);
    Gpu& gpu_;
    Shaders& shaders_;
    Access& access_;
    ImGuiContext* context_{};
    void* lettering_{};                                                       // the font of the player's screens
    nvrhi::SamplerHandle sampler_;
    nvrhi::BindingLayoutHandle layout_;
    nvrhi::BufferHandle vertices_, indices_;
    std::vector<std::pair<nvrhi::TextureHandle, nvrhi::BindingSetHandle>> textures_;
    std::string line_, answer_;
    std::deque<float> frames_;
    std::shared_ptr<std::mutex> answer_mutex_ = std::make_shared<std::mutex>();
    std::shared_ptr<Json> time_ = std::make_shared<Json>(), ship_ = std::make_shared<Json>(Json::object());
    std::shared_ptr<std::string> last_ = std::make_shared<std::string>();
    double next_poll_ = 0;
};

}  // namespace ssg
