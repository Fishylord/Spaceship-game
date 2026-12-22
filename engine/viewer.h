// The ship viewer: one ship on its own in empty space, to turn round and take apart. Shows the real model, the model
// coloured by component, or the solid shape that shots and collisions use. Its panel is data/ui/screens/viewer.rml.
#pragma once
#include "engine/camera.h"
#include "engine/window.h"

namespace ssg {

struct PartBox { float low[4], high[4], colour[4]; };  // must match shaders/ship.slang. colour[3]: how much it covers the paint

class Viewer {
public:
    enum Mode : u8 { Real, Components, Solid };
    Viewer(Access& access, SceneFeed& feed);  // adds the viewer commands

    bool on = false;
    Mode mode = Real;
    std::function<Json(const std::string&)> model_facts = [](const std::string&) { return Json::object(); };  // triangles and so on
    std::function<void()> opened = [] {};

    void feed(const InputEvent& e, float width, float height);  // mouse on the picture
    const SceneShip* ship(double now);                         // what to draw; null while there is none
    View view() const;
    float apart() const { return apart_; }
    void table(std::vector<PartBox>& rows, u32& first_zone, u32& first_turret) const;  // engines and guns, then zones, then turrets
    Vec3 pulled(u32 zone) const;                               // where a zone has moved to when the ship is pulled apart
    struct Label { Vec3 at; std::string text; };
    std::optional<Label> label() const;
    void publish();                                            // once a frame; only sends what changed

private:
    struct Part { std::string id, group, title; Vec3 low, high; };
    const ShipType* type() const;
    std::vector<Part> parts(const ShipType& t) const;
    void click(float x, float y, float width, float height);
    void close();
    void refresh();                                            // takes over ship files that were read again
    Access& access_;
    SceneFeed& feed_;
    SceneShip shown_;
    std::shared_ptr<const Catalog> catalog_;                   // keeps the shown type alive
    std::string type_ = "isd_imperial_1", part_, group_ = "zones", sent_;
    float az_ = 35, el_ = 18, far_ = 1, goal_far_ = 1, apart_ = 0, goal_apart_ = 0;
    std::optional<Vec3> focus_;                                // the part that was clicked, in the ship's frame
    bool down_ = false, was_paused_ = false;
    float x_ = 0, y_ = 0, moved_ = 0;
    double last_ = 0;
};

}  // namespace ssg
