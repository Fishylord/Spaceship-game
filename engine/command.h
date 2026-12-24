// The command view: the battle from above, where ships are chosen and given orders. As a spectator one sees everything; as the
// commander of a side only one's own ships and those they have found. Orders are commands of sim/orders.cpp; the panels round it
// are data/ui/screens/command.rml. See docs/04-control/ui/tactical-view.md.
#pragma once
#include "engine/battles.h"
#include "engine/panels.h"

namespace ssg {

class Commander {
public:
    Commander(Access& access, SceneFeed& feed, Input& input, Camera& camera, Battles& battles);  // adds the command commands
    bool on() const { return camera_.mode == CameraMode::Command; }
    bool hidden = false;                                    // the panels are put away, for a clear view
    void feed(const InputEvent& e, bool over_panel);        // pointer, buttons and wheel
    void key(const std::string& what, const Json& action);  // from the bindings, see actions.json
    void update(double dt, float width, float height);
    void draw(Panels& p);

    struct Ghost { const ShipType* type; DVec3 at; Quat rot; Vec3 colour; };
    const std::vector<Ghost>& ghosts() const { return ghosts_; }  // where ships would be put, drawn as light
    double plane_m() const { return plane_; }               // height of the grid

    std::string note() const { return seconds_since_start() < note_until_ ? note_ : ""; }  // for while its panels are away

    // Also for the squadron panel, in the view from the ship.
    struct Picture { float x, y, far, size; };              // of a ship on the screen
    std::optional<Picture> picture(DVec3 at, float radius = 0) const;
    const SceneShip* under(float x, float y) const;         // the ship at a place on the screen
    std::string doing_of(const SceneShip& s) const;
    float width() const { return w_; }
    float height() const { return h_; }

    static std::string nice_name(std::string_view path);    // /ships/tie_3: TIE 3
    // Where the pointer lies on a level plane, and how a drag turns into a direction. On their own so that they can be tested.
    static DVec3 on_plane(DVec3 eye, DVec3 way, double height, double farthest);
    // Which way a ship at `middle` points when the pointer takes its bow: the bow rides on a ball round the ship, right under the pointer.
    // Of the near and the far side of the ball it takes the one closer to level, or the other if asked. Far outside the ball it is level.
    static DVec3 on_ball(DVec3 eye, DVec3 way, DVec3 middle, double radius, bool other);
    static float yaw_to(DVec3 from, DVec3 to) { return float(std::atan2(to.x - from.x, -(to.z - from.z))) / kRadPerDeg; }

private:
    enum class Tool : u8 { None, Move, Zone, Attack, Protect };
    struct Placing {
        bool on = false, pressed = false, turned = false, faces = false, quick = false, locked = false;  // locked: its place is set, now its direction
        DVec3 spot;
        double base = 0, radius = 3000;  // base: height of the ships that are to go
        float yaw = 0, pitch = 0, roll = 0, press_x = 0, press_y = 0;
    };
    void open(bool yes);
    void frame(const std::vector<const SceneShip*>& ships);
    void take_tool(Tool t);
    void press(bool right);
    void release(bool right);
    void point();                                          // turns what is being placed towards the pointer
    double ball_m() const;                                 // the size of the ball on which its bow rides
    void place();                                          // sends the order
    void send(const std::string& cmd, Json args);
    void order(const std::string& cmd, Json args);         // for the chosen ships
    void tell(const std::string& what, const std::string& value, const std::string& row = "");
    void make_ghosts();
    void publish();
    Json details(const SceneShip& s) const;
    std::string task_of(const SceneShip& s) const;
    std::string trouble_of(const SceneShip& s) const;
    bool may_order(const SceneShip& s) const { return eyes().empty() || s.side == eyes(); }
    std::vector<const SceneShip*> of_row(const std::string& row) const;  // the ships behind a row of the fleet list
    std::string eyes() const { return battles_.on ? "" : side_; }  // the side a player plays for; empty: spectator, who sees and orders everything
    std::vector<const SceneShip*> chosen() const;          // that still exist
    std::vector<const SceneShip*> led() const;             // of those, the ones that take orders: all of one side
    DVec3 way_at(float x, float y) const;
    bool holding(const char* what) const { return input_.holding.contains(std::string(what) == "command_height" ? "command_add" : what); }
    // drawing
    void line(Panels& p, DVec3 a, DVec3 b, u32 colour, float width, bool dashed = false) const;
    void circle(Panels& p, DVec3 middle, double radius, u32 colour, float width, bool dashed = false) const;
    void badge(Panels& p, const ShipType& type, Quat rot, float x, float y, float size, u32 colour, bool filled) const;

    Access& access_;
    SceneFeed& feed_;
    Input& input_;
    Camera& camera_;
    Battles& battles_;
    std::string side_, was_flying_;
    std::set<std::string> unfolded_;                       // rows of the fleet list that show their ships one by one
    std::vector<std::string> rows_;                        // of the fleet list, from top to bottom
    std::string anchor_;                                   // where a range begins
    bool wants_setup_ = false;                             // and the battle set-up comes after it
    bool switching_ = false;                               // the choice of the role is on the screen
    std::map<std::string, u32> known_;                     // the sides that have had ships here
    std::vector<u64> chosen_;
    std::map<int, std::vector<u64>> groups_;
    Formation formation_{};
    Tool tool_{};
    Placing placing_;
    std::vector<Ghost> ghosts_;
    bool was_on_ = false, ranges_ = false, box_ = false, orbiting_ = false, left_ = false, over_panel_ = false;
    float w_ = 1920, h_ = 1080, x_ = 960, y_ = 540, box_x_ = 0, box_y_ = 0, click_x_ = -100, click_y_ = -100;
    double click_s_ = -1, next_ = 0, plane_ = 0, note_until_ = 0;
    std::string note_;
    Json one_;
    u64 hover_ = 0, follow_ = 0;
    DVec3 focus_, focus_goal_;
    float yaw_ = 20, pitch_ = -38, yaw_goal_ = 20, pitch_goal_ = -38;
    double away_ = 3000, away_goal_ = 3000;
};

}  // namespace ssg
