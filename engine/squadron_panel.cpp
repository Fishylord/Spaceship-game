#include "engine/squadron_panel.h"

namespace ssg {
namespace {

struct RowArgs { std::string row; bool add = false, range = false, unfold = false; };
struct TellArgs { std::string what, row; EntityRef target; };
struct ClickArgs { float x = 0.5f, y = 0.5f; std::string button = "left"; };

constexpr std::array kWhat{"attack", "protect", "circle", "hunt", "launch", "home"};
constexpr u32 kSquadRing = 0xffffb44f, kFoeRing = 0xff4a62ff, kFriendRing = 0xff8cd06f;  // 0xAABBGGRR

int percent(float share) { return int(std::lround(std::clamp(share, 0.f, 1.f) * 100)); }
std::string last_part(const std::string& path) { return path.substr(path.find_last_of("_/") + 1); }

}  // namespace

SquadronPanel::SquadronPanel(Access& access, SceneFeed& feed, Input& input, Commander& commander) : access_(access), feed_(feed), input_(input), commander_(commander) {
    using K = CommandKind;
    {
        auto c = access.commands.add<RowArgs>("squadron.select", K::Session, "Chooses squadrons or single craft in the panel beside the flight display. Its buttons then go to them.");
        c.arg("row", &RowArgs::row).doc("From /squadron_panel: s2 is squadron 2, c and an id is one craft. Empty: choose nothing");
        c.arg("add", &RowArgs::add).doc("As well as those already chosen, as with Ctrl; a row that is chosen already is taken out");
        c.arg("range", &RowArgs::range).doc("Every row from the one chosen last to this one, as with Shift");
        c.arg("unfold", &RowArgs::unfold).doc("Only show the craft of the squadron one by one, or together again");
        c.example({{"row", "s1"}}).see({"/squadron_panel", "/squadrons"}).on_host();
        c.apply([this](Context&, const RowArgs& a) {
            next_ = 0;
            if (a.row.empty()) { chosen_.clear(); return ok(); }
            const auto end = std::ranges::find(rows_, a.row), begin = std::ranges::find(rows_, anchor_);
            if (end == rows_.end()) return fail("unknown_target", "There is no such row. They are in /squadron_panel.", "row");
            if (a.unfold) { const u32 n = u32(std::atoi(a.row.c_str() + 1)); if (a.row[0] == 's' && !unfolded_.erase(n)) unfolded_.insert(n); return ok(); }
            const bool add = a.add || input_.held("key:lctrl");
            if ((a.range || input_.held("key:lshift")) && begin != rows_.end()) {
                if (!add) chosen_.clear();
                chosen_.insert(std::min(begin, end), std::max(begin, end) + 1);
                return ok({{"chosen", chosen_.size()}});
            }
            anchor_ = a.row;
            const bool was = chosen_.contains(a.row), alone = chosen_.size() == 1;
            if (!add) chosen_.clear();
            if (was && (add || alone)) chosen_.erase(a.row); else chosen_.insert(a.row);
            return ok({{"chosen", chosen_.size()}});
        });
    }
    {
        auto c = access.commands.add<TellArgs>("squadron.tell", K::Session, "Gives an order to what is chosen in the squadron panel, or to all squadrons if nothing is.");
        c.arg("what", &TellArgs::what).need().one_of({"attack", "protect", "circle", "hunt", "launch", "home"}).doc("As in squadron.order. attack without a target or a lock: the next click in the view says whom");
        c.arg("row", &TellArgs::row).doc("Only this row; if it is among the chosen ones, all of those");
        c.arg("target", &TellArgs::target).doc("Whom to attack, protect or circle");
        c.example({{"what", "circle"}, {"row", "s1"}}).see({"/squadron_panel"}).on_host();
        c.apply([this](Context&, const TellArgs& a) { if (!carrier()) return fail("precondition_failed", "The ship being flown has no squadrons."); tell(a.what, a.row, a.target.id); return ok({{"picking", picking_}}); });
    }
    {
        auto c = access.commands.add<ClickArgs>("squadron.click", K::Session, "Clicks in the view while the mouse is free, as a person would: the right button orders the chosen squadrons to attack or protect the ship there. For tests and for Claude.");
        c.arg("x", &ClickArgs::x).range(0, 1).doc("Share of the width, from the left");
        c.arg("y", &ClickArgs::y).range(0, 1).doc("Share of the height, from the top");
        c.arg("button", &ClickArgs::button).one_of({"none", "left", "right"}).doc("none: only points there");
        c.example({{"x", 0.5}, {"y", 0.4}, {"button", "right"}}).see({"/squadron_panel"}).on_host();
        c.apply([this](Context&, const ClickArgs& a) {
            point(a.x * commander_.width(), a.y * commander_.height(), false);
            return ok({{"order", a.button != "none" && click(a.button == "right")}});
        });
    }
}

const SceneShip* SquadronPanel::carrier() const {
    const auto& all = feed_.scene().ships;
    const auto at = std::ranges::find(all, carrier_, &SceneShip::id);
    return carrier_ && at != all.end() ? &*at : nullptr;
}

std::vector<SquadronPanel::Squad> SquadronPanel::squads(const SceneShip& c) const {
    std::vector<Squad> out;
    std::vector<const SceneHangar*> bays;
    for (const SceneHangar& b : c.bays) if (b.index < c.type->hangars.size()) bays.push_back(&b);
    std::ranges::sort(bays, {}, [](const SceneHangar* b) { return b->index; });
    for (const SceneHangar* b : bays) {
        const HangarType& kind = c.type->hangars[b->index];
        const u32 size = squadron_size(kind);
        for (u32 k = 0; k < squadrons_in(kind); ++k) {
            Squad q{u32(out.size()) + 1, std::min(size, kind.most_out - std::min(kind.most_out, k * size)), k, size, b, &kind};
            if (k < b->wings.size()) { q.task = b->wings[k].first; q.target = b->wings[k].second; }
            for (const SceneShip& o : feed_.scene().ships) if (o.home == c.id && o.bay == b->id && o.place / size == k && !o.destroyed) q.craft.push_back(&o);
            std::ranges::sort(q.craft, {}, [](const SceneShip* o) { return std::pair(o->place, o->id); });
            out.push_back(std::move(q));
        }
    }
    return out;
}

const SceneShip* SquadronPanel::foe_at_pointer() const {
    const SceneShip* o = over_ ? nullptr : commander_.under(x_, y_);
    return o && !o->destroyed && o->home != carrier_ ? o : nullptr;
}

void SquadronPanel::tell(const std::string& what, const std::string& row, u64 target) {
    const SceneShip* c = carrier();
    if (!c) return;
    next_ = 0;
    if (!row.empty() && !chosen_.contains(row)) { chosen_ = {row}; anchor_ = row; }  // a button on a row: like choosing that row first
    if (what == "attack" && !target) {
        const SceneShip* o = c->fire.target.id ? feed_.scene().find(c->fire.target.id) : nullptr;
        if (!o || o->destroyed || o->side == c->side) { picking_ = true; return; }
        target = o->id;
    }
    picking_ = false;
    const auto send = [&](Json args) {
        args["ship"] = c->path;
        args["order"] = what;
        if (const SceneShip* o = target ? feed_.scene().find(target) : nullptr; o && what != "home" && what != "hunt" && what != "launch") args["target"] = o->path;
        access_.submit({{"cmd", "squadron.order"}, {"args", std::move(args)}, {"input_s", seconds_since_start()}}, Caller::Player, [this](const Json& r) {
            if (r.value("ok", false)) return;
            note_ = r["error"].value("message", "");
            note_until_ = seconds_since_start() + 4;
        });
    };
    if (chosen_.empty()) { send(Json::object()); return; }
    Json single = Json::array();
    for (const Squad& q : squads(*c)) {
        if (chosen_.contains(std::format("s{}", q.number))) { send({{"squadron", q.number}}); continue; }
        for (const SceneShip* o : q.craft) if (chosen_.contains(std::format("c{}", o->id))) single.push_back(o->path);
    }
    if (!single.empty()) send({{"craft", std::move(single)}});
}

bool SquadronPanel::click(bool right) {
    const SceneShip *c = carrier(), *o = c ? foe_at_pointer() : nullptr;
    if (!c || (!right && !picking_)) return false;
    if (right && !o && picking_) { picking_ = false; next_ = 0; return true; }
    if (!o) return picking_;  // a miss: goes on asking
    if (o->side == c->side) { if (!right) return true; tell("protect", "", o->id); }
    else tell("attack", "", o->id);
    return true;
}

void SquadronPanel::update(const SceneShip* c) {
    const u64 id = c ? c->id : 0;
    if (id != carrier_) { carrier_ = id; chosen_.clear(); unfolded_.clear(); anchor_.clear(); picking_ = false; next_ = 0; }
    input_.choosing = c && input_.mouse_free;
    if (!input_.mouse_free) picking_ = false;
    if (const double now = seconds_since_start(); now > next_) { next_ = now + 0.1; publish(); }
}

std::string SquadronPanel::task_text(WingTask task, u64 target, bool capital) const {
    const SceneShip* o = target ? feed_.scene().find(target) : nullptr;
    const std::string whom = target == carrier_ ? "you" : o ? Commander::nice_name(o->path) : "a ship out of sight";
    std::string t = task == WingTask::Attack ? "attacking " + whom : task == WingTask::Protect ? "protecting " + whom : task == WingTask::Circle ? "circling " + whom : task == WingTask::Home ? "coming home" : "hunting freely";
    if (capital) t[0] = char(std::toupper(t[0]));
    return t;
}

void SquadronPanel::publish() {
    const SceneShip* c = carrier();
    if (!c) { access_.publish("/squadron_panel", {{"open", false}, {"free", false}, {"rows", Json::array()}}); return; }
    Json rows = Json::array();
    rows_.clear();
    std::set<std::string> there;
    for (const Squad& q : squads(*c)) {
        const std::string id = std::format("s{}", q.number);
        const auto craft = feed_.scene().catalog->ships.find(q.kind->craft);
        const std::string kind = craft == feed_.scene().catalog->ships.end() ? "" : craft->second.name;
        const bool open = unfolded_.contains(q.number), leaving = !q.bay->lost && q.bay->wanted && (!q.bay->squads || q.bay->squads >> q.place & 1) && q.craft.size() < q.full;
        rows_.push_back(id);
        there.insert(id);
        Json pips = Json::array(), those = Json::array();
        float worst = 1;
        for (u32 i = 0; i < q.full; ++i) {
            const auto o = std::ranges::find_if(q.craft, [&](const SceneShip* s) { return s->place % q.size == i; });
            if (o != q.craft.end()) worst = std::min(worst, (*o)->hull_frac);
            pips.push_back({{"out", o != q.craft.end()}, {"hurt", o != q.craft.end() && (*o)->hull_frac < 0.6f}});
        }
        const bool going_home = std::ranges::any_of(q.craft, [&](const SceneShip* o) { return q.bay->recall || o->called; });
        std::string state = q.bay->lost ? "Hangar lost" : leaving && q.craft.empty() ? "Launching" : q.craft.empty() ? (q.bay->stored ? "In the hangar" : "None left") : going_home ? "Coming home" : task_text(q.task, q.target, true);
        if (leaving && !q.craft.empty()) state += ", more launching";
        for (const SceneShip* o : q.craft) {
            const std::string row = std::format("c{}", o->id);
            there.insert(row);
            if (open) rows_.push_back(row);
            const bool own = o->own_order;
            std::string doing = o->inside ? "Being made ready" : o->called || q.bay->recall ? "Coming home"
                : !o->orders.empty() && (own || o->doing == Doing::Holding) ? task_text(o->orders[0].kind == OrderKind::Attack ? WingTask::Attack : o->orders[0].kind == OrderKind::Circle ? WingTask::Circle : WingTask::Protect, o->orders[0].target, true)
                : commander_.doing_of(*o);
            if (open) those.push_back({{"id", row}, {"label", last_part(o->path)}, {"doing", doing}, {"own", own}, {"on", chosen_.contains(row)}, {"hull", percent(o->hull_frac)}, {"shield", percent(o->shield_frac)}, {"shielded", o->shielded}, {"far", distance_text(length(o->pos1 - c->pos1))}});
        }
        rows.push_back({{"id", id}, {"name", std::format("Squadron {}", q.number)}, {"kind", kind}, {"hangar", q.kind->name}, {"picture", "ship:" + q.kind->craft}, {"out", q.craft.size()}, {"full", q.full}, {"aboard", q.bay->lost ? 0 : q.bay->stored},
                        {"state", state}, {"warn", q.bay->lost || (q.craft.empty() && !q.bay->stored)}, {"idle", q.craft.empty()}, {"on", chosen_.contains(id)}, {"unfolded", open}, {"foldable", !q.craft.empty()}, {"pips", std::move(pips)}, {"craft", std::move(those)}});
    }
    std::erase_if(chosen_, [&](const std::string& r) { return !there.contains(r); });
    u32 squadrons = 0;
    for (const std::string& r : chosen_) squadrons += r[0] == 's';
    const u32 craft = u32(chosen_.size()) - squadrons;
    std::string whom = chosen_.empty() ? "All squadrons" : "";
    if (squadrons) whom = squadrons == 1 ? "Squadron " + std::ranges::find_if(chosen_, [](const std::string& r) { return r[0] == 's'; })->substr(1) : std::format("{} squadrons", squadrons);
    if (craft) whom += std::format("{}{} fighter{}", squadrons ? ", " : "", craft, craft == 1 ? "" : "s");
    const SceneShip* target = c->fire.target.id ? feed_.scene().find(c->fire.target.id) : nullptr;
    u32 out = 0, aboard = 0;
    for (const SceneHangar& b : c->bays) { out += b.out; aboard += b.lost ? 0 : b.stored; }
    access_.publish("/squadron_panel", {{"open", true}, {"free", input_.mouse_free}, {"picking", picking_}, {"rows", std::move(rows)}, {"chosen", chosen_.size()}, {"whom", whom}, {"out", out}, {"aboard", aboard},
        {"target", target && !target->destroyed && target->side != c->side ? Commander::nice_name(target->path) : ""}, {"note", seconds_since_start() < note_until_ ? note_ : ""}});
}

std::string SquadronPanel::hint() const {
    if (picking_) return "Click the ship to attack";
    return "Mouse free: Caps Lock or a click on the view to fly on";
}

void SquadronPanel::draw(Panels& p, float s) const {
    const SceneShip* c = carrier();
    if (!c || !input_.mouse_free) return;
    const auto ring = [&](const SceneShip& o, u32 colour, float width) {
        const auto at = commander_.picture(feed_.pose(o, false).pos, o.type->radius_m);
        if (at) p.ring(at->x, at->y, std::clamp(at->size * 0.7f, 11 * s, 260 * s), colour, width * s);
        return at;
    };
    for (const Squad& q : squads(*c)) for (const SceneShip* o : q.craft)
        if (!o->inside && (chosen_.contains(std::format("s{}", q.number)) || chosen_.contains(std::format("c{}", o->id)))) ring(*o, kSquadRing, 1.6f);
    if (const SceneShip* o = foe_at_pointer(); o && o->id != carrier_) {
        const bool foe = o->side != c->side;
        if (!foe && picking_) return;
        if (const auto at = ring(*o, foe ? kFoeRing : kFriendRing, 2)) p.label(at->x, at->y - std::clamp(at->size * 0.7f, 11 * s, 260 * s) - 20 * s, foe ? (picking_ ? "Attack" : "Right click: attack") : "Right click: protect", foe ? kFoeRing : kFriendRing);
    }
}

}  // namespace ssg
