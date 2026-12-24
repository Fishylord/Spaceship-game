// The squadrons of the ship being flown, on the right of the flight display: who is out, what they do, and what they are told.
// Orders are squadron.order of sim/squadrons.cpp; the panel is data/ui/screens/squadrons.rml. See docs/04-control/fleet/squadrons-and-drones.md.
#pragma once
#include "engine/command.h"

namespace ssg {

class SquadronPanel {
public:
    SquadronPanel(Access& access, SceneFeed& feed, Input& input, Commander& commander);  // adds its commands
    void update(const SceneShip* carrier);              // null: put away
    bool shown() const { return carrier_ != 0; }
    void point(float x, float y, bool over_panel) { x_ = x; y_ = y; over_ = over_panel; }
    bool click(bool right);                             // in the view, with the pointer free; true if it was an order
    void draw(Panels& p, float s) const;
    std::string hint() const;                           // for the top of the picture while the pointer is free

private:
    struct Squad { u32 number{}, full{}, place{}, size{}; const SceneHangar* bay{}; const HangarType* kind{}; WingTask task{}; u64 target{}; std::vector<const SceneShip*> craft; };
    std::vector<Squad> squads(const SceneShip& c) const;
    const SceneShip* carrier() const;
    const SceneShip* foe_at_pointer() const;            // or a friend: whoever an order could be about
    void tell(const std::string& what, const std::string& row, u64 target = 0);
    std::string task_text(WingTask task, u64 target, bool capital) const;
    void publish();

    Access& access_;
    SceneFeed& feed_;
    Input& input_;
    Commander& commander_;
    u64 carrier_ = 0;
    std::set<std::string> chosen_;                      // rows: s and the number of a squadron, or c and the id of a craft
    std::set<u32> unfolded_;
    std::vector<std::string> rows_;                     // from top to bottom
    std::string anchor_, note_;
    bool picking_ = false, over_ = false;               // picking: the next click says whom to attack
    float x_ = 0, y_ = 0;
    double next_ = 0, note_until_ = 0;
};

}  // namespace ssg
