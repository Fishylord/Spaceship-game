// Shares a wanted push and twist between engines, thrusters, gimbals and torquers, each within its limits.
// Bounded weighted least squares by an active set method: exact at the limits, where a damaged ship lives.
#pragma once
#include "base/base.h"

namespace ssg {

struct Actuator {
    std::array<double, 6> effect{};  // force (3) then torque (3) at u = 1, already divided by the ship's usual force and torque
    double low = 0, high = 1;        // limits on u
    double cost = 1;                 // higher is used less
};

struct ActiveSet { u64 low{}, high{}; };  // which actuators sit at a limit; carried from tick to tick

// `u` holds the starting point and receives the answer. Returns the number of steps taken.
int allocate(const std::vector<Actuator>& actuators, const std::array<double, 6>& wanted, ActiveSet& set, std::vector<double>& u, int max_steps = 24);

constexpr double kTrackWeight = 1000;                                  // meeting the demand against using little
constexpr std::array<double, 6> kRowWeight{1, 1, 1, 3, 3, 3};          // when short of thrust, keep the turn and give up push

}  // namespace ssg
