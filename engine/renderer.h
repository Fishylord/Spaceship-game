// Draws each frame, answers render commands, and publishes the numbers behind the picture. Lives on the window thread.
#pragma once
#include "engine/graph.h"
#include "engine/image.h"
#include "engine/panels.h"

namespace ssg {

class Renderer {
public:
    Renderer(Gpu& gpu, Access& access, HWND__* window);  // adds the render commands
    void frame();
    Shaders& shaders() { return shaders_; }
    std::optional<Image> take_picture(u32 width, u32 height, bool ui);

private:
    void draw_frame();
    std::optional<Image> draw_picture(u32 width, u32 height, bool ui);
    void add_scene(Graph& graph, Tex target);
    void publish();

    Gpu& gpu_;
    Access& access_;
    Shaders shaders_;
    Graph graph_, picture_graph_;      // pictures have their own, so they never disturb the player's frame or its timings
    nvrhi::BindingLayoutHandle view_layout_;
    nvrhi::BindingSetHandle view_set_;
    nvrhi::CommandListHandle cmd_;
    std::unique_ptr<Panels> panels_;
    double last_ = seconds_since_start(), next_publish_ = 0;
    std::deque<float> frame_ms_, cpu_ms_;
    u64 frames_ = 0;
};

}  // namespace ssg
