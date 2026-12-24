// Developer panels (Dear ImGui). They act only through commands, like everyone else.
#pragma once
#include "engine/scene.h"
#include "engine/shaders.h"
#include "engine/window.h"

#include <array>
#include <map>

struct ImGuiContext;

namespace ssg {

std::string distance_text(double m);  // "490 m", "7.4 km", "13 km": never more figures than one can read in passing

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
    // The name of something and a quieter line below it, always the same size, beside its mark of `half` pixels. It takes the first free
    // side (below, right, left, above) and stays there. False if there is no room; `must` writes it anyway. Gives the place below the text.
    bool tag(u64 id, float x, float y, float half, const std::string& name, const std::string& detail, u32 colour, float strength, bool must, std::pair<float, float>* under = nullptr);
    void keep_clear(float x0, float y0, float x1, float y1) { taken_.push_back({x0, y0, x1, y1}); }  // no tag goes here in this frame
    void gauge(float x, float y, float wide, float shield, float hull);        // two thin bars, shield over hull; less than 0: has none
    static u32 mix(u32 a, u32 b, float share);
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
    std::vector<std::array<float, 4>> taken_;                                 // where tags lie in this frame
    std::map<u64, int> sides_, sides_before_;                                 // which side each tag took
    std::string line_, answer_;
    std::deque<float> frames_;
    std::shared_ptr<std::mutex> answer_mutex_ = std::make_shared<std::mutex>();
    std::shared_ptr<Json> time_ = std::make_shared<Json>(), ship_ = std::make_shared<Json>(Json::object());
    std::shared_ptr<std::string> last_ = std::make_shared<std::string>();
    double next_poll_ = 0;
};

}  // namespace ssg
