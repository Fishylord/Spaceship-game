// Draws each frame, answers render commands, and publishes the numbers behind the picture. Lives on the drawing thread,
// with the camera, the keys and the screens.
#pragma once
#include "engine/battles.h"
#include "engine/command.h"
#include "engine/graph.h"
#include "engine/image.h"
#include "engine/input.h"
#include "engine/meshes.h"
#include "engine/panels.h"
#include "engine/squadron_panel.h"
#include "engine/sounds.h"
#include "engine/ui.h"
#include "engine/viewer.h"

namespace ssg {

class Renderer {
public:
    Renderer(Gpu& gpu, Access& access, SceneFeed& feed, Window* window, bool speakers);  // adds the render, camera, input and ui commands
    void frame();
    Shaders& shaders() { return shaders_; }
    Input& input() { return input_; }
    Ui& ui() { return ui_; }
    Battles& battles() { return battles_; }
    Commander& commander() { return commander_; }
    Sounds& sounds() { return sounds_; }
    std::optional<Image> take_picture(u32 width, u32 height, bool ui, const View& view);

private:
    struct Flame { float place[4], along[4], colour[4]; };  // along[3]: which kind, see shaders/plume.slang
    struct Instance { float rows[3][4], look[4]; u32 state[4]; };          // must match shaders/ship.slang
    struct Lamp { float at[4], colour[4]; };  // must match shaders/ship.slang. The first one holds only their number
    struct Draw { const Meshes::Mesh* mesh; u32 part, first, count, first_index, indices; bool cut; };
    struct Mark { float at[4], normal[4], along[4], look[4], bare[4]; };  // must match shaders/marks.slang
    void handle_input(double dt);
    void draw_frame();
    std::optional<Image> draw_picture(u32 width, u32 height, bool ui, const View& view);
    void add_scene(Graph& graph, Tex target, const View& view, bool viewer, std::vector<Flame>& flames);
    double missile_lag(const SceneMissile& m) const;
    void add_ships(const View& view, const SceneShip* shown, float height_px, float tan_x, float tan_y, std::vector<Draw>& draws);
    void add_holograms(const View& view, float height_px, float tan_y);
    void add_marks(const View& view, float height_px, float tan_x, float tan_y);
    void add_lamps(const View& view, const SceneShip* shown, const std::vector<Flame>& flames);
    void add_effects(const View& view, std::vector<Flame>& flames);
    void draw_markers();
    void turret_markers(const SceneShip& own, const Pose& pose, const View& view, float s, const std::function<std::optional<std::pair<float, float>>(Vec3)>& on_screen);
    void ship_markers(const SceneShip* own, const View& view, float s, const std::function<std::optional<std::pair<float, float>>(Vec3)>& on_screen);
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
    Viewer viewer_;
    Battles battles_;
    Commander commander_;
    SquadronPanel squadrons_;
    std::vector<Draw> holograms_;                            // where the commander would put ships
    bool had_hud_ = false, off_ship_ = false;
    Sounds sounds_;
    nvrhi::BufferHandle part_buffer_;                        // what the viewer colours: boxes in the ship's frame
    std::vector<PartBox> part_boxes_;
    u32 first_zone_ = 0, first_turret_ = 0;
    nvrhi::BindingLayoutHandle view_layout_;
    nvrhi::BindingSetHandle view_set_;
    nvrhi::BindingLayoutHandle ship_layout_, down_layout_, post_layout_, mark_layout_;
    nvrhi::BufferHandle zone_buffer_, mark_buffer_;          // zones of ships that have lost some; marks on hulls
    std::vector<PartBox> zone_boxes_;
    std::vector<Mark> marks_;
    nvrhi::TextureHandle no_marks_;
    nvrhi::TextureHandle metal_;                             // what hulls are made of, see engine/surfaces.h
    nvrhi::BufferHandle lamp_buffer_;                        // flames, bolts and blasts that light up what is near them
    std::vector<Lamp> lamps_;
    nvrhi::SamplerHandle smooth_, tiled_;
    nvrhi::rt::AccelStructHandle world_rays_;                // every ship and turret, for shadow rays
    std::vector<Instance> instances_;
    std::vector<nvrhi::rt::InstanceDesc> ray_instances_;
    std::vector<SceneFlash> effects_;
    nvrhi::BufferHandle flame_buffer_, instance_buffer_;
    nvrhi::CommandListHandle cmd_;
    bool viewer_picture_ = false;                            // the next picture shows what the player sees, viewer included
    double last_ = seconds_since_start(), next_publish_ = 0;
    std::deque<float> frame_ms_, cpu_ms_, input_ms_;
    double shown_input_s_ = 0;
    std::deque<std::pair<double, std::string>> messages_;
    u64 frames_ = 0;
};

}  // namespace ssg
