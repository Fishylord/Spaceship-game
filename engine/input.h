// Keys and mouse to commands, through the files in data/input. What gets recorded are the commands, so changing a key
// never breaks a replay.
#pragma once
#include "engine/camera.h"
#include "engine/window.h"

namespace ssg {

class Input {
public:
    Input(Access& access, SceneFeed& feed, Camera& camera);  // adds the input commands and control.take

    void files_changed() { reload_ = true; }                 // any thread
    void feed(const InputEvent& e);                          // what the panels did not use
    void let_go_of_ship();                                   // centres everything we hold on the ship being left
    void watch(const std::string& path);                     // follows a ship without flying it
    void lose_focus();                                       // lets go of everything held
    void update(double dt);                                  // once a frame: turns held keys and mouse movement into commands

    void leave();                                            // gives the ship back to its pilot
    std::function<void(const std::string&, const Json&)> command_key;  // what a key means in the command view
    std::set<std::string> holding;                           // the specials whose keys are held now, in the command view
    std::string ship;                                        // the one being flown: a path, or empty
    bool watching = false;                                   // flies none, on purpose: pilots fly them all
    std::optional<Vec3> aim;                                 // where the player points, in system axes
    bool mouse_free = false, developer_panels = false;
    bool choosing = false;                                   // the pointer is on the squadron panel: Ctrl and Shift choose there, and do not touch the speed
    bool held(const std::string& input) const { return held_.contains(input); }  // key:lctrl
    bool gunner() const { return gunner_; }                  // the ship has turrets: the mouse points them and the keys steer
    bool drifting() const { return drift_; }
    bool decoupled() const { return decoupled_; }
    float throttle() const { return throttle_; }

    // Also checked by a test: every binding names an action, every action a real command, and nothing is bound twice.
    static std::vector<std::string> problems(const Json& bindings, const Json& actions, const CommandRegistry& commands);
    static std::string key_name(const InputEvent& e);        // key:w, mouse:left; empty if it has no name

private:
    struct Held { double since, until_tick; bool injected; };
    void load();
    void press(const std::string& input, double time_s);
    void act(const std::string& name, const Json& action, double time_s);
    void send(const std::string& cmd, Json args, double time_s);
    void send_ship(const std::string& cmd, Json args, double time_s);
    void set_throttle(float v, double time_s);
    std::string context() const;
    void point_turrets(const SceneShip& s);
    const SceneShip* pointed_at(const SceneShip& s) const;   // the ship closest to where the player looks
    std::string action_of(const std::string& input) const;
    float held_sum(const std::string& cmd, const char* field) const;

    Access& access_;
    SceneFeed& feed_;
    Camera& camera_;
    Json bindings_, actions_;
    std::atomic<bool> reload_{true};
    void show_keys();                                        // publishes the key menu, for the keys that work now
    std::string shown_for_;
    std::vector<std::string> problems_;
    std::map<std::string, Held> held_;
    std::map<std::string, double> repeat_at_;
    float mouse_x_ = 0, mouse_y_ = 0;
    double mouse_s_ = 0;                   // when the mouse last moved
    float throttle_ = 0;                   // the setting that stays, even while drifting
    float sent_throttle_ = 0, sent_[3]{}, turn_[2]{};  // last sent: throttle; right, up, roll; the turn keys, sideways and up
    float speed_way_ = 0, speed_held_s_ = 0, zero_wait_s_ = 0;  // the speed keys: which way, for how long, and the stop at zero
    bool firing_ = false, aim_changed_ = false, turning_[2]{}, drift_ = false, decoupled_ = false, gunner_ = false;
    u64 look_on_ = 0;                      // whose hull it was on
    std::optional<Vec3> look_sent_;        // the last spot given to the turrets
    float sight_zoom_ = 0;                 // how much the gunsight magnifies; the wheel changes it while the sight is up
    u64 look_tick_ = 0;
    double manned_sent_s_ = -1;
    double sent_s_ = -1;                   // when we last changed the helm ourselves
    u64 face_tick_ = 0, throttle_tick_ = 0;
    float camera_speed_ = 60;
    struct MouseInject { float x, y; double until_tick; u64 last_tick; };
    std::vector<MouseInject> mouse_inject_;
};

}  // namespace ssg
