// Draws each frame, answers render commands, and publishes the numbers behind the picture. Lives on the drawing thread,
// with the camera, the keys and the screens.
#pragma once
#include "engine/graph.h"
#include "engine/image.h"
#include "engine/input.h"
#include "engine/meshes.h"
#include "engine/panels.h"
#include "engine/ui.h"

namespace ssg {

class Renderer {
public:
    Renderer(Gpu& gpu, Access& access, SceneFeed& feed, Window* window);  // adds the render, camera, input and ui commands
    void frame();
    Shaders& shaders() { return shaders_; }
    Input& input() { return input_; }
    Ui& ui() { return ui_; }
    std::optional<Image> take_picture(u32 width, u32 height, bool ui, const View& view);

private:
    struct Flame { float place[4], along[4], colour[4]; };
    void handle_input(double dt);
    void draw_frame();
    std::optional<Image> draw_picture(u32 width, u32 height, bool ui, const View& view);
    void add_scene(Graph& graph, Tex target, const View& view, std::vector<Flame>& flames);
    void draw_markers();
    void publish();

    Gpu& gpu_;
    Access& access_;
    SceneFeed& feed_;
    Window* window_;
    Shaders shaders_;
    Graph graph_, picture_graph_;      // pictures have their own, so they never disturb the player's frame or its timings
    Camera camera_;
    Input input_;
    Ui ui_;
    Panels panels_;
    Meshes meshes_;
    nvrhi::BindingLayoutHandle view_layout_;
    nvrhi::BindingSetHandle view_set_;
    nvrhi::BufferHandle flame_buffer_;
    nvrhi::CommandListHandle cmd_;
    double last_ = seconds_since_start(), next_publish_ = 0;
    std::deque<float> frame_ms_, cpu_ms_, input_ms_;
    double shown_input_s_ = 0;
    std::deque<std::pair<double, std::string>> messages_;
    u64 frames_ = 0;
};

}  // namespace ssg
