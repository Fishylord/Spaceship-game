// The battle screen: put ships of any team into space, say how their pilots behave, start the fight, and put everything
// back as it was. Also reads and writes scene files. Its panel is data/ui/screens/battle.rml.
#pragma once
#include "engine/input.h"

namespace ssg {

const char* doing_text(Doing doing);  // for the list of ships: "attacking", then its foe

class Battles {
public:
    Battles(Access& access, SceneFeed& feed, Input& input, Camera& camera);  // adds the battle and scene commands
    bool on = false;
    std::function<std::string()> role;  // the side the player will play for; empty: spectator
    std::function<void()> opened;        // shows the battle from above
    std::function<bool()> frame_all;     // moves that view so that every ship is in it; false: it is not open
    bool arranging() const { return on && !begun_ && feed_.scene().paused; }  // the fight has not begun: ships can be put anywhere
    void update();  // once a frame: looks after what was asked for and sends the screen its values
    void files_changed() { reload_ = true; }  // any thread
    u32 colour_of(const std::string& side) const;  // 0xAABBGGRR, for markers
    std::string name_of(const std::string& side) const;

    struct Team { std::string id, name, colour; };
    const std::vector<Team>& teams() const { return teams_; }
    // Places for some more ships of one type: rows on their team's side of the middle, clear of everything that is there.
    struct Spot { DVec3 at; float radius; };
    static std::vector<DVec3> places(const std::vector<Spot>& taken, int team, u32 count, float radius, double apart_m);
    static float heading(int team) { constexpr float k[] = {0, 180, 90, -90}; return k[size_t(team) % 4]; }  // towards the middle
    // The commands that build a scene, and those that give its ships orders.
    static std::pair<Json, Json> sort_out(const Json& scene, const CommandRegistry& commands);

private:
    void load();
    void send(const std::string& cmd, Json args, std::function<void(const Json&)> then = {});
    void build(Json edits, Json orders, bool fresh);
    Json as_commands() const;  // the ships as they stand now
    void show_all();
    int team_index(const std::string& side) const;
    Access& access_;
    SceneFeed& feed_;
    Input& input_;
    Camera& camera_;
    std::vector<Team> teams_;
    std::atomic<bool> reload_{true};
    std::string type_ = "x_wing_t65b", side_ = "rebel", stance_ = "hostile", scene_name_, note_;
    u32 count_ = 1;
    double apart_m_ = 6000, next_ = 0;
    bool shown_ = false;
    bool begun_ = false;
    bool held_ = false;          // opening the screen stopped the game
    Json start_;                 // how it was when the fight began
    double look_s_ = -1;         // when to move the camera to show everything; below 0: not
};

}  // namespace ssg
