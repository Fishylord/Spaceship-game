// Where the player looks from. Runs on real time and never touches the simulation.
#pragma once
#include "engine/scene.h"

namespace ssg {

struct View {  // everything drawing needs
    DVec3 pos;
    Quat rot;
    float fov_deg = 70;  // from top to bottom
    std::string hide;    // a ship whose cockpit we sit in
};

enum class CameraMode : u8 { Chase, Cockpit, Free, Fixed };

class Camera {
public:
    Camera(Access& access, SceneFeed& feed);  // adds the camera commands
    std::string ship;             // the one being flown or followed: a path
    CameraMode mode = CameraMode::Chase;
    float fov_deg = 70, chase_lengths = 2.5f, lag_s = 0.12f, look_share = 0.5f;

    void update(double dt, std::optional<Vec3> aim);  // aim: direction the player points at, in system axes
    const View& view() const { return view_; }
    void next_mode();                                 // cockpit, chase and back
    void toggle_free();
    void look(float right, float up) { free_yaw_ += right; free_pitch_ = std::clamp(free_pitch_ + up, -89.f, 89.f); }  // degrees, in free mode or while looking around
    void move(Vec3 own_axes_m);                       // free mode
    void look_around(bool on) {
        if (orbit_ && on != looking_) { if (on) { kept_[0] = free_yaw_; kept_[1] = free_pitch_; } else { free_yaw_ = kept_[0]; free_pitch_ = kept_[1]; } }
        else if (looking_ && !on) free_yaw_ = free_pitch_ = 0;
        looking_ = on;
    }
    void orbit(bool on, Vec3 nose);  // for ships with turrets: the view stays where the mouse left it while the ship turns
    float zoom = 1;                  // how much closer things look
    Json json() const;

    // For screenshots: {"follow": path}, {"orbit": path, "distance_m", "az_deg", "el_deg"}, {"frame": [paths]}, {"player": true}.
    Result view_for(const Json& form, float aspect) const;
    View made;  // result of view_for

private:
    View chase(const SceneShip& s, const Pose& p) const;
    SceneFeed& feed_;
    View view_;
    Quat chase_rot_;
    std::string chased_;
    CameraMode before_free_ = CameraMode::Chase;
    float free_yaw_ = 0, free_pitch_ = 0, zoomed_ = 1, kept_[2]{};
    bool looking_ = false, orbit_ = false;
    std::optional<View> fixed_;
    std::string fixed_anchor_;
    DVec3 fixed_offset_;
};

inline Vec3 forward_of(Quat q) { return rotate(q, {0, 0, -1}); }
Quat facing(Vec3 forward, Vec3 up);  // looks along forward with up as near to the top as possible

}  // namespace ssg
