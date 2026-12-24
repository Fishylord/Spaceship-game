// Orders of a commander: where to go and how to lie there, whom to attack or protect, and how to behave meanwhile.
// The pilot of each ship carries out the first order it has. See docs/04-control/fleet/orders.md.
#include "sim/command.h"

namespace ssg {
namespace {

constexpr float kGreatM = 60, kLostS = 60;
constexpr size_t kMostOrders = 32;  // of one ship

struct MoveArgs { std::vector<std::string> ships; DVec3 at; std::optional<Quat> face; bool queue = false; Formation formation{}; float radius_m = 0; bool together = true; };
struct TargetArgs { std::vector<std::string> ships; EntityRef target; bool queue = false; };
struct ShipsArgs { std::vector<std::string> ships; };
struct DutyArgs { std::vector<std::string> ships; std::string duty; };
struct FireArgs { std::vector<std::string> ships; std::string fire; };

Result ships_known(Context& x, const std::vector<std::string>& paths) {
    if (paths.empty()) return fail("bad_argument", "'ships' should name at least one ship.", "ships");
    for (const std::string& p : paths) {
        const u64 id = x.world.id_of(p);
        if (!id || !x.world.get<Ship>(id)) {
            Result r = fail("unknown_target", std::format("There is no ship at '{}'.", p), "ships");
            r.error->did_you_mean = x.world.similar_paths(p);
            return r;
        }
        if (!x.world.get<Pilot>(id) || !x.world.get<Handling>(id)) return fail("precondition_failed", std::format("{} cannot fly.", p), "ships");
    }
    return ok();
}
std::vector<u64> ids_of(const World& w, const std::vector<std::string>& paths) {
    std::vector<u64> out;
    for (const std::string& p : paths) if (const u64 id = w.id_of(p); id && std::ranges::find(out, id) == out.end()) out.push_back(id);
    return out;
}
const ShipType* type_of(const World& w, u64 id) {
    const auto t = w.catalog->ships.find(w.get<Ship>(id)->type);
    return t == w.catalog->ships.end() ? nullptr : &t->second;
}
void crew(Pilot& p) { if (p.stance == Stance::None) p.stance = Stance::Hostile; }  // an order brings somebody to carry it out
void clear(World& w, u64 ship) { std::erase_if(w.orders, [&](const Order& o) { return o.ship.id == ship; }); }
void own_order(World& w, u64 ship) { if (Berth* b = w.find_part<Berth>(ship)) { b->own = true; b->called = false; } }  // what a commander tells a craft goes before its squadron's order
bool room_for(const World& w, u64 ship) { return size_t(std::ranges::count_if(w.orders, [&](const Order& o) { return o.ship.id == ship; })) < kMostOrders; }

}  // namespace

DVec3 place_beside(const World& w, u64 ship, u64 target) {
    const ShipType *type = type_of(w, ship), *kept = type_of(w, target);
    if (!type || !kept) return {};
    const Transform& t = *w.get<Transform>(target);
    // Counts who is there already, so that each gets a place of its own.
    const u32 small = u32(std::ranges::count_if(w.orders, [&](const Order& o) { const ShipType* k = o.kind == OrderKind::Protect && o.target.id == target && o.ship.id != ship && w.get<Ship>(o.ship.id) ? type_of(w, o.ship.id) : nullptr; return k && k->radius_m <= kGreatM; }));
    if (type->radius_m > kGreatM) {  // a great ship keeps the side it is on, but near
        DVec3 beside = rotate(conjugate(normalized(to_double(t.rot))), w.get<Transform>(ship)->pos_m - t.pos_m);
        const double room = 1.6 * (type->radius_m + kept->radius_m) + 30;
        beside.y *= 0.5;
        return beside * (std::clamp(length(beside), room, 3 * room) / std::max(1.0, length(beside)));
    }
    if (kept->radius_m > kGreatM) {  // small ones spread round a great one
        const double turn = small * 2.399963, up = 0.5 - double(small % 7) / 7;
        return DVec3{std::cos(turn), up, std::sin(turn)} * (kept->radius_m * 1.1 + 150 + 20 * (small % 5));
    }
    const u32 pair = small / 2 + 1;  // wingmen: left, right, left, each a little farther back
    const double step = 2.2 * (type->radius_m + kept->radius_m) + 8;
    return {(small % 2 ? 1 : -1) * step * pair, 0.15 * step * pair, step * 0.8 * pair};
}

std::vector<DVec3> formation_places(Formation how, std::span<const float> radii, std::span<const DVec3> at, DVec3 centre, DQuat face) {
    const size_t n = radii.size();
    std::vector<DVec3> out(n, centre);
    if (n < 2) return out;
    std::vector<size_t> order(n);  // the largest in the middle; those of a size stay on the side where they are now
    for (size_t i = 0; i < n; ++i) order[i] = i;
    std::ranges::stable_sort(order, [&](size_t a, size_t b) { return radii[a] > radii[b]; });
    const auto gap = [&](size_t a, size_t b) { return 1.45 * (radii[a] + radii[b]) + 25; };
    std::vector<DVec3> local(n);
    if (how == Formation::Keep) {  // as they stand, pushed apart where they would touch
        DVec3 middle;
        for (const DVec3& p : at) middle = middle + p * (1.0 / double(n));
        // Which way the group looks now is not known, so its shape is only moved, not turned.
        for (size_t i = 0; i < n; ++i) local[i] = at[i] - middle;
        double widest = 0, fair = 0;
        for (size_t i = 0; i < n; ++i) { widest = std::max(widest, length(local[i])); fair += 2.2 * radii[i] + 25; }
        if (widest > fair * 2.5) for (DVec3& p : local) p = p * (fair * 2.5 / widest);  // scattered ships come together
        for (int round = 0; round < 60; ++round) {
            bool moved = false;
            for (size_t i = 0; i < n; ++i) for (size_t j = i + 1; j < n; ++j) {
                DVec3 d = local[j] - local[i];
                const double far = length(d), want = gap(i, j);
                if (far >= want) continue;
                d = far > 1 ? d * (1 / far) : normalized(DVec3{1, 0.01 * double(j), 0.3 * double(i)});
                const double share = radii[i] / (radii[i] + radii[j]);
                local[i] = local[i] - d * ((want - far) * (1 - share) * 1.01);
                local[j] = local[j] + d * ((want - far) * share * 1.01);
                moved = true;
            }
            if (!moved) break;
        }
        for (size_t i = 0; i < n; ++i) out[i] = centre + local[i];
        return out;
    }
    const size_t wide = how == Formation::Wall ? size_t(std::ceil(std::sqrt(2.0 * double(n)))) : n;
    if (how == Formation::Wall) {  // rows on top of each other, the largest at the bottom
        double up = 0;
        for (size_t row = 0; row * wide < n; ++row) {
            const size_t from = row * wide, to = std::min(n, from + wide);
            double left = 0, right = 0;
            for (size_t k = from; k < to; ++k) {
                const size_t i = order[k];
                if (k == from) { local[i] = {0, up, 0}; continue; }
                double& side = (k - from) % 2 ? right : left;
                const size_t next = order[k - from >= 2 ? k - 2 : from];
                side += gap(next, i);
                local[i] = {(k - from) % 2 ? side : -side, up, 0};
            }
            if (to < n) up += gap(order[from], order[to]);
        }
    } else {
        double side[2]{};
        for (size_t k = 1; k < n; ++k) {
            const size_t i = order[k], s = how == Formation::Column ? 0 : k % 2, before = how == Formation::Column ? order[k - 1] : order[k >= 2 ? k - 2 : 0];
            side[s] += gap(before, i);
            const double d = side[s], x = s ? d : -d;
            local[i] = how == Formation::Line ? DVec3{x, 0, 0} : how == Formation::Wedge ? DVec3{x * 0.75, 0, d * 0.75} : DVec3{0, 0, d};
        }
    }
    DVec3 middle;
    if (how == Formation::Column) for (const DVec3& p : local) middle = middle + p * (1.0 / double(n));
    for (size_t i = 0; i < n; ++i) out[i] = centre + rotate(face, local[i] - middle);
    return out;
}

void run_orders(World& w) {
    if (w.orders.empty()) return;
    std::set<u64> seen;
    std::erase_if(w.orders, [&](Order& o) {
        const Hull* hull = w.get<Hull>(o.ship.id);
        if (!w.get<Ship>(o.ship.id) || (hull && hull->destroyed)) return true;
        if (!seen.insert(o.ship.id).second) return false;  // waits for the one before it
        Pilot& p = *w.find_part<Pilot>(o.ship.id);
        auto over = [&](const char* how, const char* why) { w.emit(how, o.ship.id, {{"kind", o.kind == OrderKind::Move ? "move" : o.kind == OrderKind::Attack ? "attack" : o.kind == OrderKind::Protect ? "protect" : "circle"}, {"why", why}}); return true; };
        auto stay = [&] { p.home = w.get<Transform>(o.ship.id)->pos_m; p.settled = true; p.post_faces = false; };
        if (o.kind == OrderKind::Move) {
            if (!o.done) return false;
            p.home = o.at;
            p.settled = true;
            p.post_faces = o.faces;
            p.post_rot = o.face;
            p.post_m = o.radius_m;
            return over("order.completed", "there");
        }
        const Hull* theirs = w.get<Hull>(o.target.id);
        const bool gone = !w.get<Ship>(o.target.id) || (theirs && theirs->destroyed);
        if (o.kind == OrderKind::Protect || o.kind == OrderKind::Circle) { if (gone) { stay(); return over("order.failed", "lost whom to protect"); } return false; }
        if (gone) { stay(); return over("order.completed", "destroyed"); }
        const Contact* c = w.contact(w.get<Ship>(o.ship.id)->side, o.target.id);
        o.lost_s = c && c->now >= Sight::Track ? 0 : o.lost_s + float(kTickSeconds);
        if (o.lost_s > kLostS) { stay(); return over("order.failed", "lost sight of it"); }
        return false;
    });
}

void register_order_commands(CommandRegistry& r) {
    using K = CommandKind;
    const auto many = [](FieldDef& f) { f.need().doc("One path or several"); };
    {
        auto c = r.add<MoveArgs>("order.move", K::Intent, "Sends ships to a place, and has them lie there as told. Several take up a formation round it. With a radius they guard the area from then on. Turrets fire on the way.");
        many(c.arg("ships", &MoveArgs::ships));
        c.arg("at", &MoveArgs::at).in("m").need().doc("Place in the star system");
        c.arg("face", &MoveArgs::face).doc("How they lie there; left out: as they arrive");
        c.arg("queue", &MoveArgs::queue).doc("After the orders they have, instead of at once");
        c.arg("formation", &MoveArgs::formation).one_of({"keep", "line", "wedge", "wall", "column"}).doc("keep: as they stand now");
        c.arg("radius_m", &MoveArgs::radius_m).in("m").range(0, 1e6).doc("Guard this area from then on");
        c.arg("together", &MoveArgs::together).doc("All as fast as the slowest");
        c.example({{"ships", "/ships/red_1"}, {"at", {{"right_m", 2000}, {"up_m", 300}, {"fwd_m", 4000}}}, {"face", {{"yaw_deg", 90}}}});
        c.raises({"order.given", "order.completed", "order.failed"}).see({"/orders", "/ships/<id>/Pilot"});
        c.check([](Context& x, const MoveArgs& a) { return ships_known(x, a.ships); });
        c.apply([](Context& x, const MoveArgs& a) {
            World& w = x.world;
            const auto ids = ids_of(w, a.ships);
            std::vector<float> radii;
            std::vector<DVec3> at;
            float pace = 1e9f;
            for (const u64 id : ids) {
                const ShipType* t = type_of(w, id);
                radii.push_back(t ? t->radius_m : 10);
                at.push_back(w.get<Transform>(id)->pos_m);
                pace = std::min(pace, w.get<Handling>(id)->speed_limit_mps);
            }
            // Without a direction the group forms up along its way.
            DVec3 middle;
            for (const DVec3& p : at) middle = middle + p * (1.0 / double(at.size()));
            const DVec3 way = a.at - middle;
            const float yaw = float(std::atan2(way.x, -way.z)) / kRadPerDeg;
            const Quat face = a.face ? normalized(*a.face) : from_yaw_pitch_roll(length(way) > 1 ? yaw : 0, 0, 0);
            const auto places = formation_places(a.formation, radii, at, a.at, to_double(face));
            Json where = Json::object();
            for (size_t i = 0; i < ids.size(); ++i) {
                where[w.path_of(ids[i])] = {{"right_m", std::round(places[i].x)}, {"up_m", std::round(places[i].y)}, {"fwd_m", std::round(-places[i].z)}};
                if (x.dry_run) continue;
                Pilot& p = *w.find_part<Pilot>(ids[i]);
                crew(p);
                own_order(w, ids[i]);
                if (!a.queue) clear(w, ids[i]);
                if (!room_for(w, ids[i])) return fail("precondition_failed", std::format("{} has {} orders already.", w.path_of(ids[i]), kMostOrders), "queue");
                // Who is sent somewhere stays there: otherwise it would leave at once to hunt.
                const bool great = radii[i] > kGreatM;
                if (a.radius_m > 0 || p.duty == Duty::Hunt) p.duty = a.face && great && a.radius_m <= 0 ? Duty::Hold : Duty::Guard;
                w.give({0, {ids[i]}, {}, OrderKind::Move, places[i], a.face.has_value(), face, a.radius_m, a.together && ids.size() > 1 ? pace : 0});
                w.emit("order.given", ids[i], {{"kind", "move"}});
            }
            return ok({{"places", std::move(where)}});
        });
    }
    {
        auto c = r.add<TargetArgs>("order.attack", K::Intent, "Sends ships after one enemy until it is destroyed, or nobody has seen it for a minute.");
        many(c.arg("ships", &TargetArgs::ships));
        c.arg("target", &TargetArgs::target).need().has("Ship");
        c.arg("queue", &TargetArgs::queue).doc("After the orders they have, instead of at once");
        c.example({{"ships", "/ships/red_1"}, {"target", "/ships/tie_1"}}).raises({"order.given", "order.completed", "order.failed"}).see({"/orders"});
        c.check([](Context& x, const TargetArgs& a) {
            if (Result r = ships_known(x, a.ships); !r) return r;
            for (const u64 id : ids_of(x.world, a.ships)) if (x.world.get<Ship>(id)->side == x.world.get<Ship>(a.target.id)->side) return fail("bad_argument", "The target is on the same side.", "target");
            return ok();
        });
        c.apply([](Context& x, const TargetArgs& a) {
            for (const u64 id : ids_of(x.world, a.ships)) {
                if (x.dry_run) break;
                Pilot& p = *x.world.find_part<Pilot>(id);
                crew(p);
                if (p.stance == Stance::Passive) p.stance = Stance::Hostile;
                if (p.fire == FireRule::Hold) p.fire = FireRule::Free;
                own_order(x.world, id);
                if (!a.queue) clear(x.world, id);
                if (!room_for(x.world, id)) return fail("precondition_failed", std::format("{} has {} orders already.", x.world.path_of(id), kMostOrders), "queue");
                x.world.give({0, {id}, a.target, OrderKind::Attack});
                x.world.emit("order.given", id, {{"kind", "attack"}});
            }
            return ok();
        });
    }
    {
        auto c = r.add<TargetArgs>("order.protect", K::Intent, "Has ships stay beside another of their side, wherever it goes, and fight whoever comes near it.");
        many(c.arg("ships", &TargetArgs::ships));
        c.arg("target", &TargetArgs::target).need().has("Ship").doc("Whom to protect");
        c.arg("queue", &TargetArgs::queue).doc("After the orders they have, instead of at once");
        c.example({{"ships", "/ships/red_1"}, {"target", "/ships/tie_1"}}).raises({"order.given", "order.failed"}).see({"/orders"});
        c.check([](Context& x, const TargetArgs& a) { return ships_known(x, a.ships); });
        c.apply([](Context& x, const TargetArgs& a) {
            World& w = x.world;
            for (const u64 id : ids_of(w, a.ships)) {
                if (id == a.target.id || x.dry_run) continue;
                Pilot& p = *w.find_part<Pilot>(id);
                crew(p);
                if (!a.queue) clear(w, id);
                if (!room_for(w, id)) return fail("precondition_failed", std::format("{} has {} orders already.", w.path_of(id), kMostOrders), "queue");
                own_order(w, id);
                w.give({0, {id}, a.target, OrderKind::Protect, place_beside(w, id, a.target.id)});
                w.emit("order.given", id, {{"kind", "protect"}});
            }
            return ok();
        });
    }
    {
        auto c = r.add<ShipsArgs>("order.stop", K::Intent, "Takes all orders back. The ships stay where they are.");
        many(c.arg("ships", &ShipsArgs::ships));
        c.example({{"ships", "/ships/red_1"}}).see({"/orders"});
        c.check([](Context& x, const ShipsArgs& a) { return ships_known(x, a.ships); });
        c.apply([](Context& x, const ShipsArgs& a) {
            if (x.dry_run) return ok();
            for (const u64 id : ids_of(x.world, a.ships)) {
                own_order(x.world, id);
                clear(x.world, id);
                Pilot& p = *x.world.find_part<Pilot>(id);
                crew(p);
                p.home = x.world.get<Transform>(id)->pos_m;
                p.settled = true;
                p.post_faces = false;
                p.post_m = 0;
                p.timer_s = 0;
                if (p.duty == Duty::Hunt) p.duty = Duty::Guard;
            }
            return ok();
        });
    }
    {
        auto c = r.add<DutyArgs>("order.set_duty", K::Intent, "Says how ships behave: hunt any enemy, guard their post, hold it whatever happens, or avoid every fight.");
        many(c.arg("ships", &DutyArgs::ships));
        c.arg("duty", &DutyArgs::duty).need().one_of({"hunt", "guard", "hold", "avoid"}).doc("hunt: goes after any enemy. guard: fights near its post and comes back. hold: stays exactly there and shoots. avoid: runs from enemies");
        c.example({{"ships", "/ships/red_1"}, {"duty", "guard"}}).see({"/ships/<id>/Pilot"});
        c.check([](Context& x, const DutyArgs& a) { return ships_known(x, a.ships); });
        c.apply([](Context& x, const DutyArgs& a) {
            if (x.dry_run) return ok();
            for (const u64 id : ids_of(x.world, a.ships)) {
                own_order(x.world, id);
                Pilot& p = *x.world.find_part<Pilot>(id);
                const Duty now = a.duty == "guard" ? Duty::Guard : a.duty == "hold" ? Duty::Hold : Duty::Hunt;
                if (now != Duty::Hunt && p.duty == Duty::Hunt && !x.world.order_of(id)) { p.home = x.world.get<Transform>(id)->pos_m; p.settled = true; p.post_faces = false; p.post_m = 0; }
                p.duty = now;
                p.stance = a.duty == "avoid" ? Stance::Passive : Stance::Hostile;
            }
            return ok();
        });
    }
    {
        auto c = r.add<FireArgs>("order.set_fire", K::Intent, "Says when ships may shoot: at will, only at a side that hit them, or at nobody but missiles.");
        many(c.arg("ships", &FireArgs::ships));
        c.arg("fire", &FireArgs::fire).need().one_of({"free", "answer", "hold"});
        c.example({{"ships", "/ships/red_1"}, {"fire", "answer"}}).see({"/ships/<id>/Pilot"});
        c.check([](Context& x, const FireArgs& a) { return ships_known(x, a.ships); });
        c.apply([](Context& x, const FireArgs& a) {
            if (x.dry_run) return ok();
            for (const u64 id : ids_of(x.world, a.ships)) x.world.find_part<Pilot>(id)->fire = a.fire == "answer" ? FireRule::Answer : a.fire == "hold" ? FireRule::Hold : FireRule::Free;
            return ok();
        });
    }
}

}  // namespace ssg
