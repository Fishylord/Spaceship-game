#include "sim/components.h"

namespace ssg {
namespace {

template <class T> const ComponentDef* g_def = nullptr;

template <class T>
TypeDef& add(std::deque<ComponentDef>& all, std::string name, std::string help) {
    ComponentDef& c = all.emplace_back();
    c.type = describe<T>(std::move(name), std::move(help));
    c.get = [](const entt::registry& r, entt::entity e) -> const void* { return r.try_get<T>(e); };
    c.make = [](entt::registry& r, entt::entity e) -> void* { return &r.get_or_emplace<T>(e); };
    c.remove = [](entt::registry& r, entt::entity e) { r.remove<T>(e); };
    c.prepare = [](entt::registry& r) { r.storage<T>(); };
    g_def<T> = &c;
    return c.type;
}

std::deque<ComponentDef> build() {
    std::deque<ComponentDef> all;
    {
        auto& t = add<Name>(all, "Name", "Where the object sits in the path tree.");
        t.field("group", &Name::group).doc("The list it belongs to, such as ships");
        t.field("id", &Name::id).doc("Its own name, which never changes");
        t.check_complete<Name>();
    }
    {
        auto& t = add<Parent>(all, "Parent", "The object this one belongs to.");
        t.field("owner", &Parent::owner);
        t.check_complete<Parent>();
    }
    {
        auto& t = add<Transform>(all, "Transform", "Position and direction in the star system.");
        t.field("pos_m", &Transform::pos_m).in("m").doc("Position");
        t.field("rot", &Transform::rot).doc("Direction the nose points, and roll");
        t.check_complete<Transform>();
    }
    {
        auto& t = add<RigidBody>(all, "RigidBody", "Motion of a solid object.");
        t.field("velocity_mps", &RigidBody::velocity_mps).in("mps").doc("Velocity");
        t.field("turn_rate_radps", &RigidBody::turn_rate_radps).in("radps").doc("Turn rate about the object's own axes");
        t.check_complete<RigidBody>();
    }
    {
        auto& t = add<Ship>(all, "Ship", "A ship and who it belongs to.");
        t.field("type", &Ship::type).doc("Folder name in data/ships");
        t.field("side", &Ship::side).doc("Side in the battle");
        t.check_complete<Ship>();
    }
    {
        auto& t = add<Mass>(all, "Mass", "Weight and how it is spread. Computed from hull zones, engines and fuel.");
        t.field("mass_kg", &Mass::mass_kg).is_derived();
        t.field("com_m", &Mass::com_m).in("m").is_derived().doc("Centre of mass in the ship's own frame");
        t.field("i_pitch_kgm2", &Mass::i_pitch_kgm2).is_derived();
        t.field("i_yaw_kgm2", &Mass::i_yaw_kgm2).is_derived();
        t.field("i_roll_kgm2", &Mass::i_roll_kgm2).is_derived();
        t.field("i_pitch_yaw_kgm2", &Mass::i_pitch_yaw_kgm2).is_derived();
        t.field("i_pitch_roll_kgm2", &Mass::i_pitch_roll_kgm2).is_derived();
        t.field("i_yaw_roll_kgm2", &Mass::i_yaw_roll_kgm2).is_derived();
        t.check_complete<Mass>();
    }
    {
        auto& t = add<Fuel>(all, "Fuel", "Propellant for engines and thrusters.");
        t.field("mass_kg", &Fuel::mass_kg);
        t.field("capacity_kg", &Fuel::capacity_kg);
        t.field("full_burn_kgps", &Fuel::full_burn_kgps).doc("Use with every main engine at full");
        t.field("weighed_kg", &Fuel::weighed_kg).is_derived().doc("Fuel when the ship was last weighed");
        t.check_complete<Fuel>();
    }
    {
        auto& t = add<Engine>(all, "Engine", "A main engine or thruster nozzle. It pushes the ship at its own position.");
        t.field("pos_m", &Engine::pos_m).in("m").doc("Position in the ship's frame");
        t.field("axis", &Engine::axis).doc("Direction of the push on the ship");
        t.field("force_max_n", &Engine::force_max_n);
        t.field("health_frac", &Engine::health_frac).range(0, 1);
        t.field("command_frac", &Engine::command_frac).range(-1, 1).doc("What the flight computer asks for; below 0 is reverse");
        t.field("output_frac", &Engine::output_frac).range(-1, 1).doc("What it gives now; below 0 it pulls backwards");
        t.field("override_frac", &Engine::override_frac).doc("A fixed setting; below 0 the flight computer decides");
        t.field("reverse_frac", &Engine::reverse_frac).range(0, 1).doc("Share of its push it can give in reverse");
        t.field("thruster", &Engine::thruster).doc("A small nozzle, not a main engine");
        t.field("enabled", &Engine::enabled);
        t.check_complete<Engine>();
    }
    {
        auto& t = add<Gimbal>(all, "Gimbal", "Swings a main engine's push sideways.");
        t.field("max_deg", &Gimbal::max_deg);
        t.field("slew_dps", &Gimbal::slew_dps);
        t.field("right_deg", &Gimbal::right_deg);
        t.field("up_deg", &Gimbal::up_deg);
        t.check_complete<Gimbal>();
    }
    {
        auto& t = add<Torquers>(all, "Torquers", "Gyros that turn the ship without fuel. Weak, but they work with every thruster dead.");
        t.field("pitch_nm", &Torquers::pitch_nm);
        t.field("yaw_nm", &Torquers::yaw_nm);
        t.field("roll_nm", &Torquers::roll_nm);
        t.field("output_nm", &Torquers::output_nm).in("nm");
        t.check_complete<Torquers>();
    }
    {
        auto& t = add<Handling>(all, "Handling", "How the ship feels. helm.set_profile_value changes one ship; the ship file changes all of its type.");
        t.field("speed_limit_mps", &Handling::speed_limit_mps).range(1, 1e6);
        t.field("pitch_dps", &Handling::pitch_dps).range(0.01, 720).doc("Highest rate allowed. What is reached depends on where the engines sit; see /ships/<id>/turning");
        t.field("yaw_dps", &Handling::yaw_dps).range(0.01, 720);
        t.field("roll_dps", &Handling::roll_dps).range(0.01, 720);
        t.field("time_to_turn_s", &Handling::time_to_turn_s).range(0.05, 120);
        t.field("spool_s", &Handling::spool_s).range(0.01, 60).doc("Time for main engines to reach 63% of a new setting; thrusters take a quarter");
        t.field("velocity_gain", &Handling::velocity_gain).range(0.01, 20).doc("How hard the assist chases the wanted speed");
        t.field("fwd_mps2", &Handling::fwd_mps2).range(0, 1e5);
        t.field("rev_mps2", &Handling::rev_mps2).range(0, 1e5);
        t.field("side_mps2", &Handling::side_mps2).range(0, 1e5);
        t.field("up_mps2", &Handling::up_mps2).range(0, 1e5);
        t.field("down_mps2", &Handling::down_mps2).range(0, 1e5);
        t.field("bank", &Handling::bank).one_of({"flat", "aircraft", "level"});
        t.field("bank_strength", &Handling::bank_strength).range(0, 1);
        t.field("turn_build_s", &Handling::turn_build_s).range(0, 120).doc("How long a turn is held before it reaches its full rate. Higher feels heavier and makes small corrections easier");
        t.field("thruster_turn_share", &Handling::thruster_turn_share).range(0, 1).doc("What the small thrusters add to a turn, as a share of the highest rates");
        t.check_complete<Handling>();
    }
    {
        auto& t = add<Helm>(all, "Helm", "What the pilot wants, whoever the pilot is.");
        t.field("engaged", &Helm::engaged).doc("false: nobody flies, and the ship coasts");
        t.field("throttle", &Helm::throttle).range(-1, 1).doc("Share of the speed limit, or of full thrust with drift cancel off");
        t.field("pitch", &Helm::pitch).range(-1, 1).doc("Nose up");
        t.field("yaw", &Helm::yaw).range(-1, 1).doc("Nose right");
        t.field("roll", &Helm::roll).range(-1, 1).doc("Right wing down");
        t.field("right", &Helm::right).range(-1, 1);
        t.field("up", &Helm::up).range(-1, 1);
        t.field("forward", &Helm::forward).range(-1, 1);
        t.field("aiming", &Helm::aiming).doc("Turn the nose to 'aim'");
        t.field("aim", &Helm::aim).doc("Direction in the star system");
        t.field("assist_rotation", &Helm::assist_rotation);
        t.field("assist_translation", &Helm::assist_translation).doc("Drift cancel");
        t.field("assist_limiter", &Helm::assist_limiter);
        t.field("gimbal_lock", &Helm::gimbal_lock).doc("Holds main engines straight");
        t.field("speed_limit_mps", &Helm::speed_limit_mps).range(0, 1e6).doc("0 uses the ship's own limit");
        t.check_complete<Helm>();
    }
    {
        auto& t = add<FlightComputer>(all, "FlightComputer", "What was asked of the engines and what they could give, about the ship's own axes.");
        t.field("wanted_force_n", &FlightComputer::wanted_force_n).in("n");
        t.field("got_force_n", &FlightComputer::got_force_n).in("n");
        t.field("wanted_torque_nm", &FlightComputer::wanted_torque_nm).in("nm");
        t.field("got_torque_nm", &FlightComputer::got_torque_nm).in("nm");
        t.field("build", &FlightComputer::build).doc("How far each turn has built up: pitch, yaw, roll");
        t.field("at_low", &FlightComputer::at_low).is_derived();
        t.field("at_high", &FlightComputer::at_high).is_derived();
        t.field("short_of_force", &FlightComputer::short_of_force).doc("The engines cannot push as hard as asked");
        t.field("short_of_torque", &FlightComputer::short_of_torque).doc("The engines cannot turn the ship as hard as asked");
        t.field("short_ticks", &FlightComputer::short_ticks).is_derived();
        t.check_complete<FlightComputer>();
    }
    {
        auto& t = add<Hull>(all, "Hull", "How much damage the whole ship can still take. At 0 it is lost.");
        t.field("structure", &Hull::structure);
        t.field("structure_max", &Hull::structure_max);
        t.field("destroyed", &Hull::destroyed);
        t.field("gone", &Hull::gone).doc("A bit for every zone that has broken off");
        t.field("gone_more", &Hull::gone_more).doc("The same, for zones from the 65th on");
        t.field("from", &Hull::from).doc("A wreck: the ship it broke off");
        t.field("pieces", &Hull::pieces).is_derived();
        t.field("power", &Hull::power).range(0, 1).doc("What the reactors still give: reloading and shields go by it");
        t.field("blind", &Hull::blind).doc("The bridge is lost: no fire adjustment");
        t.field("loose", &Hull::loose).doc("A zone has come off; it is taken apart at the end of the tick");
        t.field("mend", &Hull::mend).doc("Takes away every mark at the next tick");
        t.field("ajar", &Hull::ajar).range(0, 1).doc("A wreck: how far the hangar doors of the ship were open when it broke off");
        t.check_complete<Hull>();
    }
    {
        auto& t = add<Shield>(all, "Shield", "Deflector energy per facing.");
        t.field("facings", &Shield::facings).doc("6; or 2: fore and aft; or 1: only fore, for all round");
        t.field("layers", &Shield::layers).doc("Nets one over the other. Each has patches of its own, which wear and heal by themselves; all draw on the energy of their side");
        t.field("strength", &Shield::strength).doc("Full energy of each facing");
        t.field("recharge_per_s", &Shield::recharge_per_s).doc("Shared by the sides that are not full and have been quiet for delay_s");
        t.field("delay_s", &Shield::delay_s).doc("Quiet time after a hit on a side before that side recharges");
        t.field("per_m2", &Shield::per_m2).doc("What a square metre of the net holds before it breaks");
        t.field("fore", &Shield::fore);
        t.field("aft", &Shield::aft);
        t.field("port", &Shield::port);
        t.field("starboard", &Shield::starboard);
        t.field("dorsal", &Shield::dorsal);
        t.field("ventral", &Shield::ventral);
        t.field("fore_quiet_s", &Shield::fore_quiet_s).doc("Since the last hit on this side");
        t.field("aft_quiet_s", &Shield::aft_quiet_s);
        t.field("port_quiet_s", &Shield::port_quiet_s);
        t.field("starboard_quiet_s", &Shield::starboard_quiet_s);
        t.field("dorsal_quiet_s", &Shield::dorsal_quiet_s);
        t.field("ventral_quiet_s", &Shield::ventral_quiet_s);
        t.field("fore_power", &Shield::fore_power).doc("From the ship file and its shield projectors: times strength, per_m2 and recharge on this side");
        t.field("aft_power", &Shield::aft_power);
        t.field("port_power", &Shield::port_power);
        t.field("starboard_power", &Shield::starboard_power);
        t.field("dorsal_power", &Shield::dorsal_power);
        t.field("ventral_power", &Shield::ventral_power);
        t.field("heat", &Shield::heat).range(0, 1).doc("From plasma. A hot shield recharges slower");
        t.field("mend", &Shield::mend).doc("Makes the whole net new at the next tick");
        t.check_complete<Shield>();
    }
    {
        auto& t = add<Zone>(all, "Zone", "One 3D block of the hull and its armour.");
        t.field("low", &Zone::low).in("m").is_derived();
        t.field("high", &Zone::high).in("m").is_derived();
        t.field("structure", &Zone::structure);
        t.field("structure_max", &Zone::structure_max);
        t.field("armour_mm", &Zone::armour_mm).doc("Thins as it melts");
        t.field("armour_max_mm", &Zone::armour_max_mm);
        t.field("temperature_k", &Zone::temperature_k).doc("Hot armour stops less, and melts at melt_k in data/weapons.json");
        t.field("hold", &Zone::hold).range(0, 1).doc("How firmly a gutted zone still hangs on; at 0 it comes off");
        t.check_complete<Zone>();
    }
    {
        auto& t = add<Module>(all, "Module", "A machine inside the hull: shield projector, reactor, magazine or bridge.");
        t.field("kind", &Module::kind).one_of({"shield_projector", "reactor", "magazine", "bridge"});
        t.field("index", &Module::index).is_derived();
        t.field("pos_m", &Module::pos_m).in("m");
        t.field("hp_max", &Module::hp_max);
        t.field("health_frac", &Module::health_frac).range(0, 1);
        t.field("fuse_s", &Module::fuse_s).doc("Destroyed, and this long until it blows up; below 0: not");
        t.check_complete<Module>();
    }
    {
        auto& t = add<Gun>(all, "Gun", "A gun barrel.");
        t.field("pos_m", &Gun::pos_m).in("m").doc("Muzzle, in the ship's frame");
        t.field("weapon", &Gun::weapon).doc("A name in data/weapons.json");
        t.field("hp_max", &Gun::hp_max);
        t.field("health_frac", &Gun::health_frac).range(0, 1);
        t.field("wait_s", &Gun::wait_s).doc("Until it can fire again");
        t.check_complete<Gun>();
    }
    {
        auto& t = add<Launcher>(all, "Launcher", "A tube for missiles or torpedoes.");
        t.field("pos_m", &Launcher::pos_m).in("m").doc("Its mouth, in the ship's frame");
        t.field("axis", &Launcher::axis).doc("The way it points");
        t.field("weapon", &Launcher::weapon).doc("A name in data/weapons.json");
        t.field("hp_max", &Launcher::hp_max);
        t.field("health_frac", &Launcher::health_frac).range(0, 1);
        t.field("loaded", &Launcher::loaded).doc("How many it has");
        t.field("most", &Launcher::most);
        t.field("wait_s", &Launcher::wait_s).doc("Until it can send off the next");
        t.field("restock_s", &Launcher::restock_s).doc("How long one more takes to come from the magazine; 0: only a hangar brings new ones");
        t.field("restocked_s", &Launcher::restocked_s).doc("Of that, done");
        t.field("hatch", &Launcher::hatch).is_derived();
        t.check_complete<Launcher>();
    }
    {
        auto& t = add<TubeHatch>(all, "TubeHatch", "Doors in front of a group of missile tubes. They open before the first missile leaves and shut a while after the last.");
        t.field("index", &TubeHatch::index).is_derived();
        t.field("open", &TubeHatch::open).range(0, 1).doc("How far they are open");
        t.field("idle_s", &TubeHatch::idle_s).is_derived();
        t.field("held", &TubeHatch::held).doc("Told to stay open");
        t.check_complete<TubeHatch>();
    }
    {
        auto& t = add<Hangar>(all, "Hangar", "Where small ships start, land and are made ready again.");
        t.field("index", &Hangar::index).is_derived();
        t.field("stored", &Hangar::stored).doc("Craft that are ready inside");
        t.field("out", &Hangar::out).doc("Craft that belong here and fly");
        t.field("wanted", &Hangar::wanted).doc("How many are still to be sent out");
        t.field("recall", &Hangar::recall).doc("Its craft come home and stay");
        t.field("lost", &Hangar::lost).doc("Shot to pieces, with everything in it");
        t.field("wait_s", &Hangar::wait_s).doc("Until the next can leave");
        t.field("made", &Hangar::made).is_derived();
        t.field("doors", &Hangar::doors).range(0, 1).doc("How far its doors are open. Without doors always 1");
        t.field("hatch", &Hangar::hatch).range(0, 1).doc("How far the small hatch in its doors is open");
        t.field("idle_s", &Hangar::idle_s).is_derived();
        t.field("order", &Hangar::order).one_of({"auto", "open", "shut"}).doc("auto: the doors open when a craft wants through, and close again");
        t.field("squads", &Hangar::squads).is_derived();
        t.check_complete<Hangar>();
    }
    {
        auto& t = add<Berth>(all, "Berth", "Of a small ship: which hangar it uses, and whether it is in it.");
        t.field("home", &Berth::home).doc("The ship that carries it");
        t.field("hangar", &Berth::hangar);
        t.field("phase", &Berth::phase).one_of({"out", "coming", "inside", "leaving"}).doc("coming: a tractor beam pulls it in. inside: it is repaired, fuelled and armed, and nobody can hit it");
        t.field("timer_s", &Berth::timer_s);
        t.field("from", &Berth::from).is_derived();
        t.field("asked", &Berth::asked).doc("It wants to land: the next hangar of its side within reach takes it in");
        t.field("place", &Berth::place).doc("Its own waiting place in front of the opening");
        t.field("called", &Berth::called).doc("It is on its way home, to stay there");
        t.field("own", &Berth::own).doc("It was told something of its own and does not follow its squadron");
        t.check_complete<Berth>();
    }
    {
        auto& t = add<Turret>(all, "Turret", "A gun house on the hull. It has health of its own and can be destroyed.");
        t.field("kind", &Turret::kind).doc("A kind in the ship's layout.json");
        t.field("index", &Turret::index).is_derived();
        t.field("pos_m", &Turret::pos_m).in("m").doc("Its foot, in the ship's frame");
        t.field("up", &Turret::up).doc("Straight up from the hull there");
        t.field("heading_deg", &Turret::heading_deg);
        t.field("hp_max", &Turret::hp_max);
        t.field("health_frac", &Turret::health_frac).range(0, 1);
        t.field("turn_deg", &Turret::turn_deg).doc("Where it points, from straight ahead to the right");
        t.field("raise_deg", &Turret::raise_deg).doc("How far its barrels are raised from the deck it stands on");
        t.field("turn_dps", &Turret::turn_dps);
        t.field("raise_dps", &Turret::raise_dps);
        t.field("wait_s", &Turret::wait_s).doc("Until it is loaded");
        t.field("state", &Turret::state).one_of({"rest", "turning", "on_target", "hull_in_the_way", "too_far", "no_target"});
        t.field("target", &Turret::target).doc("Its own choice, when the ship lets turrets choose");
        t.field("missile", &Turret::missile).doc("The number of the missile it tries to shoot down; 0: none");
        t.field("aim_m", &Turret::aim_m).doc("Distance to the spot it aims at; 0 at rest");
        t.field("section", &Turret::section).doc("The block of a great target that its battery fires at, by its place in that ship's layout; -1: none");
        t.field("spot", &Turret::spot).in("m").doc("Where on that block, in the target's frame");
        t.field("ranged", &Turret::ranged).range(0, 1).doc("How well it has found the range. Grows with every salvo at the same target and narrows its spread");
        t.field("ranged_on", &Turret::ranged_on);
        t.check_complete<Turret>();
    }
    {
        auto& t = add<FireControl>(all, "FireControl", "The trigger, and the computer that adjusts fire.");
        t.field("firing", &FireControl::firing);
        t.field("adjust", &FireControl::adjust).doc("Fire adjustment. Off: guns fire straight ahead");
        t.field("convergence_m", &FireControl::convergence_m).range(10, 1e5);
        t.field("target", &FireControl::target);
        t.field("locked", &FireControl::locked).doc("The pilot chose this target; it is kept wherever the ship points");
        t.field("looking", &FireControl::looking).doc("Turrets follow the pilot");
        t.field("look", &FireControl::look).in("m").doc("The spot the pilot points at, from the ship, in system axes");
        t.field("look_on", &FireControl::look_on).doc("The ship whose hull is under the reticle; look then stays on the same place of it");
        t.field("look_spot", &FireControl::look_spot).in("m").doc("That place, in its axes");
        t.field("self_choose", &FireControl::self_choose).one_of({"off", "idle", "all"}).doc("Which turrets pick targets and fire by themselves: none, those the pilot has no use for, or all");
        t.field("chosen", &FireControl::chosen).doc("The weapon whose turrets follow the pilot; empty: all");
        t.field("next_gun", &FireControl::next_gun).is_derived();
        t.field("gap_s", &FireControl::gap_s).is_derived();
        t.field("track_s", &FireControl::track_s).doc("How long this target has been followed");
        t.field("ranged", &FireControl::ranged).range(0, 1).doc("How well the turrets that follow the pilot have found the range, on average");
        t.field("seen_velocity", &FireControl::seen_velocity).in("mps").is_derived();
        t.field("seen_accel", &FireControl::seen_accel).in("mps2").doc("How the target is accelerating, smoothed");
        t.field("solved", &FireControl::solved);
        t.field("in_reach", &FireControl::in_reach).doc("The nose is close enough to the lead point for the guns to swing onto it");
        t.field("lead", &FireControl::lead).in("m").doc("From this ship to where the target should be when a shot arrives");
        t.field("flight_s", &FireControl::flight_s);
        t.field("chance", &FireControl::chance).doc("That one shot hits");
        t.field("area_rr", &FireControl::area_rr).is_derived();
        t.field("area_ru", &FireControl::area_ru).is_derived();
        t.field("area_uu", &FireControl::area_uu).is_derived();
        t.field("shots", &FireControl::shots);
        t.field("hits", &FireControl::hits);
        t.field("rounds", &FireControl::rounds).doc("Shots left in the fixed guns, all together");
        t.field("rounds_max", &FireControl::rounds_max).doc("0: as good as endless");
        t.field("launch", &FireControl::launch).doc("Missiles still to be sent off");
        t.field("seeker_s", &FireControl::seeker_s).doc("How long the missiles have had the target in view. They follow it only after lock_s of their weapon");
        t.field("salvo_s", &FireControl::salvo_s).is_derived();
        t.check_complete<FireControl>();
    }
    {
        auto& t = add<Pilot>(all, "Pilot", "Who flies the ship when the player does not.");
        t.field("stance", &Pilot::stance).one_of({"none", "neutral", "hostile", "passive"}).doc("neutral: fights only those who hit it. passive: runs away and shoots back");
        t.field("manned", &Pilot::manned).doc("The player has the controls");
        t.field("doing", &Pilot::doing).one_of({"waiting", "closing", "attacking", "breaking_off", "fleeing", "looking_back", "dodging", "landing", "moving", "holding", "searching"});
        t.field("foe", &Pilot::foe).doc("Whom it fights or runs from");
        t.field("hit_by", &Pilot::hit_by);
        t.field("angry_at", &Pilot::angry_at).doc("The side that hit it");
        t.field("angry_s", &Pilot::angry_s).doc("How much longer it holds that against them");
        t.field("hurt_s", &Pilot::hurt_s).doc("Since the last hit");
        t.field("settled", &Pilot::settled).is_derived();
        t.field("home", &Pilot::home).in("m").doc("It stays around here while there is nothing to do");
        t.field("way", &Pilot::way).is_derived();
        t.field("timer_s", &Pilot::timer_s).is_derived();
        t.field("run", &Pilot::run).is_derived();
        t.field("lie_deg", &Pilot::lie_deg).doc("How the captain of a great ship lays it: turned to the right from the line to the foe");
        t.field("lie_up_deg", &Pilot::lie_up_deg).doc("And with the nose this far up");
        t.field("lie_roll_deg", &Pilot::lie_roll_deg).doc("And rolled over to the right");
        t.field("seek", &Pilot::seek).doc("Where a captain would rather be to get at the worn side of its foe, from here, 0 to 1 long");
        t.field("spot_zone", &Pilot::spot_zone).doc("The block of a great foe that this run goes for; -1: none yet");
        t.field("spot", &Pilot::spot).in("m").doc("Where on it, in the foe's frame");
        t.field("spot_run", &Pilot::spot_run).is_derived();
        t.field("missile_wait_s", &Pilot::missile_wait_s).doc("Until it sends off more missiles");
        t.field("duty", &Pilot::duty).one_of({"hunt", "guard", "hold"}).doc("hunt: goes after any enemy. guard: fights near its post (home) and comes back. hold: stays there and only shoots");
        t.field("fire", &Pilot::fire).one_of({"free", "answer", "hold"}).doc("answer: shoots only at a side that hit it. hold: only at missiles");
        t.field("post_m", &Pilot::post_m).in("m").doc("How far round its post it guards; 0: the usual distance");
        t.field("post_faces", &Pilot::post_faces);
        t.field("post_rot", &Pilot::post_rot).doc("How it lies at its post, if post_faces");
        t.check_complete<Pilot>();
    }
    return all;
}

}  // namespace

TurretAxes turret_axes(Vec3 up) {
    const Vec3 ahead = normalized(Vec3{0, 0, -1} - up * dot(Vec3{0, 0, -1}, up)), side = cross(ahead, up);
    return {ahead, side.x < 0 ? side * -1.f : side, up};
}
Quat turret_rotation(Vec3 up, float turn_deg) {
    const auto [ahead, side, top] = turret_axes(up);
    const float turn = turn_deg * kRadPerDeg;
    const Vec3 fwd = ahead * std::cos(turn) + side * std::sin(turn), x = cross(fwd, up), y = up, z = fwd * -1.f;
    // From three axes to a rotation.
    const float trace = x.x + y.y + z.z;
    Quat q;
    if (trace > 0) { const float s = std::sqrt(trace + 1) * 2; q = {(y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, s / 4}; }
    else if (x.x > y.y && x.x > z.z) { const float s = std::sqrt(1 + x.x - y.y - z.z) * 2; q = {s / 4, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s}; }
    else if (y.y > z.z) { const float s = std::sqrt(1 + y.y - x.x - z.z) * 2; q = {(y.x + x.y) / s, s / 4, (z.y + y.z) / s, (z.x - x.z) / s}; }
    else { const float s = std::sqrt(1 + z.z - x.x - y.y) * 2; q = {(z.x + x.z) / s, (z.y + y.z) / s, s / 4, (x.y - y.x) / s}; }
    return normalized(q);
}

const TypeDef& net_cell_type() {
    static const TypeDef type = [] {
        TypeDef t = describe<NetCell>("NetCell", "A worn or broken patch of a ship's shield.");
        t.field("ship", &NetCell::ship);
        t.field("side", &NetCell::side);
        t.field("q", &NetCell::q);
        t.field("r", &NetCell::r);
        t.field("layer", &NetCell::layer).doc("0: the outermost");
        t.field("at", &NetCell::at).in("m");
        t.field("normal", &NetCell::normal);
        t.field("whole", &NetCell::whole).doc("0: gone");
        t.field("solid", &NetCell::solid).doc("Stops shots. A broken patch does not, until it has grown back far enough");
        t.field("quiet_s", &NetCell::quiet_s);
        t.check_complete<NetCell>();
        return t;
    }();
    return type;
}

const TypeDef& wing_type() {
    static const TypeDef type = [] {
        TypeDef t = describe<Wing>("Wing", "The standing order of one squadron of a hangar.");
        t.field("hangar", &Wing::hangar);
        t.field("number", &Wing::number).doc("Within its hangar, from 0");
        t.field("task", &Wing::task).one_of({"hunt", "attack", "protect", "circle", "home"});
        t.field("target", &Wing::target);
        t.check_complete<Wing>();
        return t;
    }();
    return type;
}

const TypeDef& order_type() {
    static const TypeDef type = [] {
        TypeDef t = describe<Order>("Order", "What a commander told a ship to do.");
        t.field("id", &Order::id);
        t.field("ship", &Order::ship);
        t.field("target", &Order::target);
        t.field("kind", &Order::kind).one_of({"move", "attack", "protect", "circle"});
        t.field("at", &Order::at).in("m").doc("Where to go; for protect the place beside the target, in its frame");
        t.field("faces", &Order::faces);
        t.field("face", &Order::face).doc("How to lie there, if faces");
        t.field("radius_m", &Order::radius_m).in("m").doc("The area to guard from there on; 0: none");
        t.field("pace_mps", &Order::pace_mps).in("mps").doc("No faster than this; 0: its own speed");
        t.field("lost_s", &Order::lost_s).doc("How long nobody has seen the target");
        t.field("done", &Order::done).is_derived();
        t.check_complete<Order>();
        return t;
    }();
    return type;
}

const TypeDef& contact_type() {
    static const TypeDef type = [] {
        TypeDef t = describe<Contact>("Contact", "What one side knows of a ship of another.");
        t.field("side", &Contact::side).doc("Who knows it");
        t.field("ship", &Contact::ship);
        t.field("now", &Contact::now).one_of({"none", "signal", "track", "known"}).doc("signal: something is about there. track: seen, but not what it is. known: type and name");
        t.field("best", &Contact::best).one_of({"none", "signal", "track", "known"}).doc("What was found out before");
        t.field("at", &Contact::at).in("m").doc("Where it is, or was last seen");
        t.field("velocity", &Contact::velocity_mps).in("mps");
        t.field("error_m", &Contact::error_m).in("m").doc("How far off that may be");
        t.field("age_s", &Contact::age_s).doc("Since it was last seen");
        t.check_complete<Contact>();
        return t;
    }();
    return type;
}

const TypeDef& scar_type() {
    static const TypeDef type = [] {
        TypeDef t = describe<Scar>("Scar", "A mark that a hit left on a hull.");
        t.field("ship", &Scar::ship);
        t.field("zone", &Scar::zone);
        t.field("kind", &Scar::kind);
        t.field("at", &Scar::at).in("m");
        t.field("normal", &Scar::normal);
        t.field("size_m", &Scar::size_m).in("m");
        t.field("depth", &Scar::depth);
        t.field("heat", &Scar::heat);
        t.field("tick", &Scar::tick);
        t.check_complete<Scar>();
        return t;
    }();
    return type;
}

static size_t net_slot(u64 ship, i32 side, i32 q, i32 r) {
    u64 h = ship * 0x9e3779b97f4a7c15ull ^ (u64(u32(q)) << 32 | u32(r)) ^ u64(side) << 29;
    h = (h ^ h >> 32) * 0xd6e8feb86659fd93ull;
    return size_t(h ^ h >> 32);
}
const NetCell* NetTable::find(const std::vector<NetCell>& net, u64 ship, i32 side, i32 q, i32 r, i32 layer) const {
    if (slots_.empty()) return nullptr;
    for (size_t i = net_slot(ship, side + 6 * layer, q, r) & (slots_.size() - 1); slots_[i]; i = (i + 1) & (slots_.size() - 1))
        if (const NetCell& c = net[slots_[i] - 1]; c.q == q && c.r == r && c.side == side && c.layer == layer && c.ship.id == ship) return &c;
    return nullptr;
}
void NetTable::add(const std::vector<NetCell>& net, u32 index) {
    if (net.size() * 2 > slots_.size()) { rebuild(net); return; }
    const NetCell& c = net[index];
    size_t i = net_slot(c.ship.id, c.side + 6 * c.layer, c.q, c.r) & (slots_.size() - 1);
    while (slots_[i]) i = (i + 1) & (slots_.size() - 1);
    slots_[i] = index + 1;
    ++count_;
}
void NetTable::rebuild(const std::vector<NetCell>& net) {
    slots_.assign(std::bit_ceil(std::max<size_t>(64, net.size() * 4)), 0);
    count_ = 0;
    for (u32 i = 0; i < net.size(); ++i) add(net, i);
}

const NetFrame& net_frame(i32 side) {
    static const NetFrame all[6]{{{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}, {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
                                 {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}, {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}};
    return all[std::clamp(side, 0, 5)];
}

std::pair<i32, i32> net_index(i32 side, Vec3 at, float cell_m) {
    const NetFrame& f = net_frame(side);
    const float r = dot(at, f.v) / (cell_m * 0.8660254f), q = dot(at, f.u) / cell_m - r * 0.5f, s = -q - r;
    float a = std::round(q), b = std::round(r);
    const float c = std::round(s), da = std::abs(a - q), db = std::abs(b - r), dc = std::abs(c - s);
    if (da > db && da > dc) a = -b - c; else if (db > dc) b = -a - c;
    return {i32(a), i32(b)};
}

Vec3 net_middle(i32 side, i32 q, i32 r, float cell_m) {
    const NetFrame& f = net_frame(side);
    return f.u * (cell_m * (float(q) + float(r) * 0.5f)) + f.v * (cell_m * 0.8660254f * float(r));
}
const TypeDef& missile_type() {
    static const TypeDef type = [] {
        TypeDef t = describe<Missile>("Missile", "A guided missile or torpedo in flight.");
        t.field("id", &Missile::id);
        t.field("owner", &Missile::owner).doc("Who sent it off");
        t.field("side", &Missile::side);
        t.field("weapon", &Missile::weapon);
        t.field("target", &Missile::target).doc("None: it flies straight on");
        t.field("zone", &Missile::zone);
        t.field("spot", &Missile::spot).in("m");
        t.field("age", &Missile::age);
        t.field("pos_m", &Missile::pos_m).in("m");
        t.field("velocity_mps", &Missile::velocity_mps).in("mps");
        t.field("nose", &Missile::nose).doc("Where it points");
        t.field("turn_radps", &Missile::turn_radps);
        t.field("fuel_s", &Missile::fuel_s).doc("Seconds of full thrust left");
        t.field("hp", &Missile::hp);
        t.field("lost_s", &Missile::lost_s).doc("Since it last saw its target");
        t.field("round", &Missile::round).doc("The way round its own ship, while that is in between; zero: the way is free");
        t.field("push", &Missile::push).doc("Of its motor now");
        t.field("jets", &Missile::jets).doc("Of its side jets now");
        t.check_complete<Missile>();
        return t;
    }();
    return type;
}
const TypeDef& shot_type() {
    static const TypeDef type = [] {
        TypeDef t = describe<Shot>("Shot", "A bolt or shell in flight.");
        t.field("id", &Shot::id);
        t.field("owner", &Shot::owner);
        t.field("weapon", &Shot::weapon);
        t.field("age", &Shot::age);
        t.field("life", &Shot::life);
        t.field("pos_m", &Shot::pos_m).in("m");
        t.field("velocity_mps", &Shot::velocity_mps).in("mps");
        t.check_complete<Shot>();
        return t;
    }();
    return type;
}

const std::deque<ComponentDef>& components() {
    static const std::deque<ComponentDef> all = build();
    return all;
}

const ComponentDef* find_component(std::string_view name) {
    for (const auto& c : components())
        if (std::ranges::equal(c.type.name, name, [](char a, char b) { return std::tolower(a) == std::tolower(b); })) return &c;
    return nullptr;
}

template <class T> const ComponentDef& component_of() { components(); return *g_def<T>; }
template const ComponentDef& component_of<Name>();
template const ComponentDef& component_of<Parent>();
template const ComponentDef& component_of<Transform>();
template const ComponentDef& component_of<RigidBody>();
template const ComponentDef& component_of<Ship>();
template const ComponentDef& component_of<Mass>();
template const ComponentDef& component_of<Fuel>();
template const ComponentDef& component_of<Engine>();
template const ComponentDef& component_of<Gimbal>();
template const ComponentDef& component_of<Torquers>();
template const ComponentDef& component_of<Handling>();
template const ComponentDef& component_of<Helm>();
template const ComponentDef& component_of<FlightComputer>();
template const ComponentDef& component_of<Hull>();
template const ComponentDef& component_of<Shield>();
template const ComponentDef& component_of<Zone>();
template const ComponentDef& component_of<Module>();
template const ComponentDef& component_of<Gun>();
template const ComponentDef& component_of<Launcher>();
template const ComponentDef& component_of<Hangar>();
template const ComponentDef& component_of<TubeHatch>();
template const ComponentDef& component_of<Berth>();
template const ComponentDef& component_of<Turret>();
template const ComponentDef& component_of<FireControl>();
template const ComponentDef& component_of<Pilot>();

}  // namespace ssg
