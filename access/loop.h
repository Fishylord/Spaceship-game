// Runs ticks at 60 per simulated second on its own thread. A tick is never skipped, merged or stretched.
#pragma once
#include "access/access.h"

namespace ssg {

class Loop {
public:
    explicit Loop(Access& access);  // adds the sim commands
    ~Loop();
    void start(bool paused);
    void stop();
    void tick_once();  // everything one tick does; also used directly by tests and scenarios

private:
    void run();
    void wake();
    Json status() const;

    Access& access_;
    std::thread thread_;
    std::atomic<bool> quit_{false};
    void* timer_{};
    void* wake_event_{};

    // Simulation thread only.
    bool& paused_ = access_.clock.paused;
    double &speed_ = access_.clock.speed, &achieved_ = access_.clock.achieved;
    double debt_s_ = 0.0;
    u64 steps_until_ = 0;
    std::deque<float> tick_ms_;
    double window_start_ = 0;
    u64 window_tick_ = 0;
    bool behind_ = false;
    StateHash last_hash_;
};

}  // namespace ssg
