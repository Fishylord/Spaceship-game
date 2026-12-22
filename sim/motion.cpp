#include "sim/motion.h"
#include "sim/allocator.h"
#include "sim/world.h"

namespace ssg {

Spin spin_step(const SymMat3& inertia, DVec3 rate, DVec3 torque, double dt) {
    const SymMat3 inverse = inertia.inverse();
    DVec3 after = rate, mid = rate;
    for (int i = 0; i < 4; ++i) {
        mid = (rate + after) * 0.5;
        after = rate + inverse * (torque - cross(mid, inertia * mid)) * dt;
    }
    return {(rate + after) * 0.5, after};
}

namespace {

constexpr double kRad = 3.14159265358979323846 / 180;
constexpr double kStrafeShare = 0.25;   // full sideways stick asks for this share of the speed limit
constexpr double kShortLimit = 0.05;    // report when a push or turn falls short by more than this

double& part(DVec3& v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }
double part(const DVec3& v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }

// The two sideways directions a main engine can swing towards.
std::pair<DVec3, DVec3> sideways(DVec3 axis) {
    const DVec3 up = std::abs(axis.y) > 0.9 ? DVec3{0, 0, 1} : DVec3{0, 1, 0};
    const DVec3 right = normalized(cross(axis, up));
    return {right, cross(right, axis)};
}

struct Wish { DVec3 force_n, torque_nm; };

// What the pilot asks for, as a push and a twist about the ship's own axes.
Wish read_helm(const Helm& helm, const Handling& profile, const Mass& mass, double full_kg, DQuat rot, DVec3 velocity, DVec3 rate) {
    Handling h = profile;  // accelerations are for a full ship; the same engines push a lighter one harder
    for (float* a : {&h.fwd_mps2, &h.rev_mps2, &h.side_mps2, &h.up_mps2, &h.down_mps2}) *a = float(*a * full_kg / mass.mass_kg);
    const DQuat to_ship = conjugate(rot);
    const DVec3 v = rotate(to_ship, velocity);
    const double limit = helm.speed_limit_mps > 0 ? std::min(helm.speed_limit_mps, h.speed_limit_mps) : h.speed_limit_mps;
    const double forward = std::clamp(double(helm.throttle) + helm.forward, -1.0, 1.0);
    const double kg = mass.mass_kg;

    DVec3 missing;  // velocity still wanted
    DVec3 accel;
    if (helm.assist_translation) {
        DVec3 want{helm.right * limit * kStrafeShare, helm.up * limit * kStrafeShare, -forward * limit};
        if (const double speed = length(want); helm.assist_limiter && speed > limit) want = want * (limit / speed);
        missing = want - v;
        accel = missing * double(h.velocity_gain);
    } else {
        accel = {helm.right * h.side_mps2, helm.up * (helm.up > 0 ? h.up_mps2 : h.down_mps2), -forward * (forward > 0 ? h.fwd_mps2 : h.rev_mps2)};
        if (const double speed = length(v); helm.assist_limiter && speed > limit)
            if (const double along = dot(accel, v) / speed; along > 0) accel = accel - v * (along / speed);
    }
    accel.x = std::clamp(accel.x, -double(h.side_mps2), double(h.side_mps2));
    accel.y = std::clamp(accel.y, -double(h.down_mps2), double(h.up_mps2));
    accel.z = std::clamp(accel.z, -double(h.fwd_mps2), double(h.rev_mps2));

    // Body axes: turning about x pitches up, about y yaws left, about z rolls left.
    const DVec3 rate_max{h.pitch_dps * kRad, h.yaw_dps * kRad, h.roll_dps * kRad};
    const DVec3 spin_up = rate_max * (1.0 / h.time_to_turn_s);
    const SymMat3 inertia = mass.inertia();
    if (!helm.assist_rotation) {
        const DVec3 stick{helm.pitch * spin_up.x, -helm.yaw * spin_up.y, -helm.roll * spin_up.z};
        return {accel * kg, inertia * stick};
    }
    const double gain = turn_gain(h), aim_gain = gain / 4;
    DVec3 turn{helm.pitch * rate_max.x, -helm.yaw * rate_max.y, -helm.roll * rate_max.z};
    if (helm.aiming) {
        const DVec3 to = rotate(to_ship, to_double(helm.aim));
        DVec3 axis{to.y, -to.x, 0};  // nose x target
        const double sine = length(axis), angle = std::atan2(sine, -to.z);
        axis = sine > 1e-9 ? axis * (1 / sine) : DVec3{1, 0, 0};
        const double ax = std::abs(axis.x), ay = std::abs(axis.y);
        const double fastest = std::min(ax > 1e-6 ? rate_max.x / ax : 1e9, ay > 1e-6 ? rate_max.y / ay : 1e9);
        const double hardest = std::min(ax > 1e-6 ? spin_up.x / ax : 1e9, ay > 1e-6 ? spin_up.y / ay : 1e9);
        const double speed = std::min({fastest, aim_gain * angle, std::sqrt(1.6 * hardest * angle)});  // slows down in time, with 20% in reserve
        turn.x = axis.x * speed;
        turn.y = axis.y * speed;
    }
    // Banking: the belly thrusters are by far the strongest, so in a turn roll them towards where the path has to bend.
    // Only for hard turns at speed: a strafe, a slow manoeuvre or a small correction must never roll the ship.
    if (h.bank == BankMode::Aircraft && helm.assist_translation && helm.roll == 0 && helm.right == 0 && helm.up == 0 && h.bank_strength > 0) {
        const double sideways_need = std::hypot(missing.x, missing.y) * h.velocity_gain / std::max(1.0f, h.side_mps2);
        const double weight = std::clamp(sideways_need - 0.5, 0.0, 1.0) * std::clamp(-v.z / (0.2 * h.speed_limit_mps), 0.0, 1.0)
                            * std::clamp((std::hypot(turn.x, turn.y) / rate_max.y - 0.5) / 0.4, 0.0, 1.0);  // small corrections stay flat
        const double error = std::atan2(missing.x, std::abs(missing.y));
        turn.z = std::clamp(-h.bank_strength * weight * aim_gain * error, -rate_max.z, rate_max.z);
    }
    DVec3 alpha = (turn - rate) * gain;
    for (int i = 0; i < 3; ++i) part(alpha, i) = std::clamp(part(alpha, i), -part(spin_up, i), part(spin_up, i));
    return {accel * kg, inertia * alpha + cross(rate, inertia * rate)};
}

struct Seat { Engine* engine; Gimbal* gimbal; float limit; };  // limit: the most this engine can give now

void fly(World& world, const Rig& rig, const Mass& mass, DQuat rot, DVec3 velocity, DVec3 rate, std::vector<Seat>& seats, std::vector<Event>& events) {
    auto& reg = world.reg;
    const Helm& helm = reg.get<Helm>(rig.e);
    const Handling& h = reg.get<Handling>(rig.e);
    FlightComputer& fc = reg.get<FlightComputer>(rig.e);
    Torquers& torquers = reg.get<Torquers>(rig.e);
    if (!helm.engaged) {
        for (auto& s : seats) { s.engine->command_frac = s.engine->override_frac >= 0 ? std::min(s.engine->override_frac, s.limit) : 0; if (s.gimbal) s.gimbal->right_deg = s.gimbal->up_deg = 0; }
        fc = {};
        torquers.output_nm = {};
        return;
    }
    const Fuel* fuel = reg.try_get<Fuel>(rig.e);
    const Wish wish = read_helm(helm, h, mass, fuel ? mass.mass_kg - fuel->weighed_kg + fuel->capacity_kg : mass.mass_kg, rot, velocity, rate);
    const SymMat3 inertia = mass.inertia();
    const DVec3 spin_up = DVec3{h.pitch_dps * kRad, h.yaw_dps * kRad, h.roll_dps * kRad} * (1.0 / h.time_to_turn_s);
    const double f0 = std::max(1.0, mass.mass_kg * h.fwd_mps2);
    const double t0 = std::max({1.0, inertia.xx * spin_up.x, inertia.yy * spin_up.y, inertia.zz * spin_up.z});
    const DVec3 com = to_double(mass.com_m);

    // Without rotation assist the throttle goes evenly to the main engines and nobody balances them.
    const bool direct = !helm.assist_rotation;
    DVec3 force = wish.force_n;
    if (direct) {
        double installed = 0;
        for (const auto& s : seats) if (!s.engine->thruster) installed += s.engine->force_max_n;
        const float even = installed > 0 ? float(std::clamp(-force.z / installed, 0.0, 1.0)) : 0;
        for (auto& s : seats) if (!s.engine->thruster) s.engine->command_frac = std::min(s.engine->override_frac >= 0 ? s.engine->override_frac : even, s.limit);
        force.z = std::max(force.z, 0.0);
    }

    std::vector<Actuator> list;
    std::vector<double> u;
    list.reserve(64);
    auto add = [&](DVec3 f, DVec3 twist, double low, double high, double cost, double start) {
        list.push_back({{f.x / f0, f.y / f0, f.z / f0, twist.x / t0, twist.y / t0, twist.z / t0}, low, high, cost});
        u.push_back(start);
    };
    for (const auto& s : seats) {
        if (direct && !s.engine->thruster) continue;
        const DVec3 f = to_double(s.engine->axis) * double(s.engine->force_max_n), arm = to_double(s.engine->pos_m) - com;
        const double fixed = std::min(s.engine->override_frac, s.limit);
        add(f, cross(arm, f), fixed >= 0 ? fixed : 0, fixed >= 0 ? fixed : s.limit, s.engine->thruster ? 1 : 0.5, s.engine->command_frac);
    }
    const size_t gimbals = list.size();
    for (const auto& s : seats) {
        if (!s.gimbal || s.gimbal->max_deg <= 0) continue;
        if (direct) { s.gimbal->right_deg = s.gimbal->up_deg = 0; continue; }
        const auto [right, up] = sideways(to_double(s.engine->axis));
        const double side = s.engine->force_max_n * s.engine->output_frac * std::sin(s.gimbal->max_deg * kRad);
        const double reach = s.gimbal->slew_dps * kTickSeconds / s.gimbal->max_deg;  // it cannot swing further than this in one tick
        for (const auto& [axis, now_deg] : {std::pair{right, s.gimbal->right_deg}, std::pair{up, s.gimbal->up_deg}}) {
            const DVec3 f = axis * side, arm = to_double(s.engine->pos_m) - com;
            const double now = now_deg / s.gimbal->max_deg, low = std::max(-1.0, now - reach), high = std::min(1.0, now + reach);
            const double home = std::clamp(0.0, low, high);
            add(f, cross(arm, f), helm.gimbal_lock ? home : low, helm.gimbal_lock ? home : high, 2, now);
        }
    }
    const size_t gyros = list.size();
    add({}, {torquers.pitch_nm, 0, 0}, -1, 1, 3, 0);
    add({}, {0, torquers.yaw_nm, 0}, -1, 1, 3, 0);
    add({}, {0, 0, torquers.roll_nm}, -1, 1, 3, 0);

    ActiveSet set{fc.at_low, fc.at_high};
    const std::array<double, 6> want{force.x / f0, force.y / f0, force.z / f0, wish.torque_nm.x / t0, wish.torque_nm.y / t0, wish.torque_nm.z / t0};
    allocate(list, want, set, u);
    fc.at_low = set.low;
    fc.at_high = set.high;

    std::array<double, 6> got{};
    for (size_t i = 0; i < list.size(); ++i) for (size_t r = 0; r < 6; ++r) got[r] += list[i].effect[r] * u[i];
    size_t next = 0;
    for (auto& s : seats) if (!direct || s.engine->thruster) s.engine->command_frac = float(u[next++]);
    next = gimbals;
    for (auto& s : seats) {
        if (!s.gimbal || s.gimbal->max_deg <= 0 || direct) continue;
        s.gimbal->right_deg = float(u[next++] * s.gimbal->max_deg);
        s.gimbal->up_deg = float(u[next++] * s.gimbal->max_deg);
    }
    torquers.output_nm = {float(u[gyros] * torquers.pitch_nm), float(u[gyros + 1] * torquers.yaw_nm), float(u[gyros + 2] * torquers.roll_nm)};

    // Says when the ship cannot do what is asked, once it has lasted a quarter of a second.
    auto shortfall = [&](size_t from) {
        double miss = 0, size = 0;
        for (size_t r = from; r < from + 3; ++r) { miss += (want[r] - got[r]) * (want[r] - got[r]); size += want[r] * want[r]; }
        return std::sqrt(miss) / std::max(std::sqrt(size), 0.1);
    };
    fc.wanted_force_n = to_float(force);
    fc.wanted_torque_nm = to_float(wish.torque_nm);
    fc.got_force_n = {float(got[0] * f0), float(got[1] * f0), float(got[2] * f0)};
    fc.got_torque_nm = {float(got[3] * t0), float(got[4] * t0), float(got[5] * t0)};
    const double less_force = shortfall(0), less_torque = shortfall(3);
    fc.short_of_force = less_force > kShortLimit;
    fc.short_of_torque = less_torque > kShortLimit;
    if (!fc.short_of_force && !fc.short_of_torque) fc.short_ticks = 0;
    else if (++fc.short_ticks == 15)
        events.push_back({0, world.tick, 0, "helm.saturated", world.path_of(rig.id), {{"force_short_frac", std::round(less_force * 100) / 100}, {"torque_short_frac", std::round(less_torque * 100) / 100}}});
}

}  // namespace

void move_alone(World& world, const Rig& rig, Move& move, std::vector<Event>& events) {
    auto& reg = world.reg;
    const Transform& t = reg.get<Transform>(rig.e);
    const RigidBody& b = reg.get<RigidBody>(rig.e);
    move.id = rig.id;
    move.e = rig.e;
    move.rot0 = normalized(to_double(t.rot));
    move.origin0 = t.pos_m;
    const DVec3 rate = to_double(b.turn_rate_radps);
    ForceSink sink;

    if (Mass* mass = reg.try_get<Mass>(rig.e)) {
        Fuel* fuel = reg.try_get<Fuel>(rig.e);
        if (!rig.engines.empty() && reg.all_of<Helm, Handling, FlightComputer, Torquers>(rig.e)) {
            const Handling& h = reg.get<Handling>(rig.e);
            const bool dry = !fuel || fuel->mass_kg <= 0;
            std::vector<Seat> seats;
            seats.reserve(rig.engines.size());
            for (const auto e : rig.engines) {
                Engine& engine = reg.get<Engine>(e);
                seats.push_back({&engine, reg.try_get<Gimbal>(e), engine.enabled && !dry ? engine.health_frac : 0});
            }
            fly(world, rig, *mass, move.rot0, b.velocity_mps, rate, seats, events);

            sink.com = to_double(mass->com_m);
            const double main_step = 1 - std::exp(-kTickSeconds / h.spool_s), thruster_step = 1 - std::exp(-kTickSeconds / (h.spool_s / 4));
            double used = 0, installed = 0;
            for (const auto& s : seats) {
                Engine& e = *s.engine;
                const float target = std::min(e.command_frac, s.limit);
                e.output_frac = e.health_frac <= 0 || dry ? 0 : float(e.output_frac + (target - e.output_frac) * (e.thruster ? thruster_step : main_step));
                if (e.command_frac == 0 && e.output_frac < 1e-6f) e.output_frac = 0;
                if (!e.thruster) installed += e.force_max_n;
                if (e.output_frac == 0) continue;
                const double n = double(e.force_max_n) * e.output_frac;
                used += n;
                DVec3 axis = to_double(e.axis);
                if (s.gimbal && (s.gimbal->right_deg != 0 || s.gimbal->up_deg != 0)) {
                    const auto [right, up] = sideways(axis);
                    const double r = std::sin(s.gimbal->right_deg * kRad), v = std::sin(s.gimbal->up_deg * kRad);
                    axis = axis * std::sqrt(std::max(0.0, 1 - r * r - v * v)) + right * r + up * v;
                }
                sink.force_at(axis * n, to_double(e.pos_m));
            }
            sink.torque(to_double(reg.get<Torquers>(rig.e).output_nm));

            if (fuel && installed > 0 && used > 0) {
                fuel->mass_kg = std::max(0.0, fuel->mass_kg - fuel->full_burn_kgps * used / installed * kTickSeconds);
                if (fuel->mass_kg == 0) events.push_back({0, world.tick, 0, "engine.fuel_empty", world.path_of(rig.id), nullptr});
            }
        }
        move.mass_kg = mass->mass_kg;
        move.inertia = mass->inertia();
        move.com_m = to_double(mass->com_m);
    }

    // Movement of the centre of mass and turning about it, both in 64-bit.
    const double dt = kTickSeconds;
    move.at0 = t.pos_m + rotate(move.rot0, move.com_m);
    const DVec3 accel = rotate(move.rot0, sink.force * (1 / move.mass_kg)) + sink.accel;
    move.at1 = move.at0 + b.velocity_mps * dt + accel * (0.5 * dt * dt);
    move.velocity = b.velocity_mps + accel * dt;
    const Spin s = spin_step(move.inertia, rate, sink.twist, dt);
    move.rot1 = normalized(move.rot0 * rotation(s.mid * dt));
    move.spin_mid = rotate(move.rot0, s.mid);
    move.spin = rotate(move.rot1, s.after);

    // Weigh again once a tenth of a percent has burnt. The centre of mass shifts a little; the hull stays where it is.
    if (Fuel* fuel = reg.try_get<Fuel>(rig.e); fuel && std::abs(fuel->mass_kg - fuel->weighed_kg) >= 0.001 * move.mass_kg) {
        const auto& ships = world.catalog->ships;
        if (const auto type = ships.find(reg.get<Ship>(rig.e).type); type != ships.end()) {
            fuel->weighed_kg = fuel->mass_kg;
            reg.get<Mass>(rig.e) = type->second.mass_with(fuel->mass_kg);
        }
    }
}

}  // namespace ssg
