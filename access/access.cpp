#include "access/access.h"
#include "base/bytes.h"
#include "base/files.h"

namespace ssg {
namespace {
constexpr size_t kMaxBatch = 500, kUndoDepth = 200, kEventsKept = 200'000, kAnswersKept = 1'000;
Json error_reply(const Error& e) { return {{"ok", false}, {"error", e.json()}}; }
}  // namespace

Json LoggedCommand::json() const {
    Json j = {{"tick", tick}, {"seq", seq}, {"caller", name_of(caller)}, {"cmd", name}, {"args", args}, {"ok", ok}};
    if (!ok) j["error"] = error;
    return j;
}

Access::Access(World& w, Jobs& j) : world(w), jobs(j) {
    register_ship_commands(commands);
    register_helm_commands(commands);
    register_weapon_commands(commands);
    register_order_commands(commands);
    register_squadron_commands(commands);
    register_core_commands();
    provide("/data/ships", [this](std::string_view rest) -> std::optional<Json> {
        Json all = Json::object();
        for (const auto& [id, t] : world.catalog->ships) {
            if (rest == id) return t.json();
            all[id] = {{"name", t.name}, {"length_m", t.length_m}, {"zones", t.zones.size()}, {"can_fly", t.handling.has_value()}};
        }
        return rest.empty() ? std::optional(all) : std::nullopt;
    });
    provide("/engine/command_log", [this](std::string_view) -> std::optional<Json> {
        Json last = Json::array();
        for (size_t i = recent_.size() > 50 ? recent_.size() - 50 : 0; i < recent_.size(); ++i) last.push_back(recent_[i].json());
        return Json{{"last", last}, {"replay_log", replay_log_.size()}};
    });
    provide("/missiles", [this](std::string_view) -> std::optional<Json> {
        Json all = Json::array();
        for (const Missile& m : world.missiles) {
            const WeaponType* t = world.catalog->weapon(m.weapon);
            const Transform* at = m.target.id ? world.get<Transform>(m.target.id) : nullptr;
            all.push_back({{"id", m.id}, {"weapon", t ? t->id : ""}, {"by", world.path_of(m.owner.id)}, {"side", m.side}, {"target", m.target.id ? world.path_of(m.target.id) : ""}, {"sees", m.target.id && m.lost_s <= 0}, {"speed_mps", std::round(length(m.velocity_mps))},
                           {"distance_m", at ? Json(std::round(length(at->pos_m - m.pos_m))) : Json(nullptr)}, {"fuel_s", std::round(m.fuel_s * 10) / 10}, {"age_s", std::round(m.age * kTickSeconds * 10) / 10}, {"hp", m.hp},
                           {"at", {{"right_m", std::round(m.pos_m.x)}, {"up_m", std::round(m.pos_m.y)}, {"fwd_m", std::round(-m.pos_m.z)}}}});
        }
        return all;
    });
    provide("/orders", [this](std::string_view) -> std::optional<Json> {
        Json all = Json::array();
        for (const Order& o : world.orders) all.push_back(to_json(order_type(), &o, &world, JsonMode::People));
        return all;
    });
    provide("/squadrons", [this](std::string_view) -> std::optional<Json> {  // every squadron that flies or was told something, by carrier
        Json all = Json::array();
        for (const auto& [id, e] : world.ordered()) {
            const Ship* ship = world.reg.try_get<Ship>(e);
            const auto type = ship ? world.catalog->ships.find(ship->type) : world.catalog->ships.end();
            if (type == world.catalog->ships.end() || type->second.hangars.empty()) continue;
            std::map<u32, std::pair<u64, const Hangar*>> bays;
            for (const u64 p : world.children(id)) if (const Hangar* h = world.get<Hangar>(p); h && h->index < type->second.hangars.size()) bays[h->index] = {p, h};
            u32 number = 0;
            for (const auto& [index, bay] : bays) {
                const HangarType& kind = type->second.hangars[index];
                for (u32 k = 0; k < squadrons_in(kind); ++k) {
                    ++number;
                    Json craft = Json::array();
                    for (const auto& [c, ce] : world.ordered()) if (const Berth* b = world.reg.try_get<Berth>(ce); b && b->hangar.id == bay.first && b->home.id == id && b->place / squadron_size(kind) == k) craft.push_back(world.path_of(c));
                    const Wing* g = world.wing(bay.first, k);
                    all.push_back({{"ship", world.path_of(id)}, {"squadron", number}, {"hangar", kind.id}, {"order", g ? to_json(wing_type(), g, &world, JsonMode::People)["task"] : Json("hunt")}, {"target", g && g->target.id ? Json(world.path_of(g->target.id)) : Json(nullptr)}, {"craft", std::move(craft)}});
                }
            }
        }
        return all;
    });
    provide("/contacts", [this](std::string_view side) -> std::optional<Json> {  // /contacts/rebel: what that side knows
        Json all = Json::array();
        for (const Contact& c : world.contacts) if (side.empty() || c.side == side) all.push_back(to_json(contact_type(), &c, &world, JsonMode::People));
        return all;
    });
    provide("/engine/log", [](std::string_view) -> std::optional<Json> { return Json(log_tail(50)); });
}

// ---- other threads

void Access::post(std::function<void()> work) {
    {
        std::scoped_lock lock(mutex_);
        inbox_.push_back(std::move(work));
    }
    wake_sim();
}

void Access::submit(Json envelope, Caller caller, Reply reply) {
    post([this, envelope = std::move(envelope), caller, reply = std::move(reply)] {
        Json r = run(envelope, caller, reply);
        if (!r.is_null()) reply(std::move(r));
    });
}

Json Access::call(Json envelope, Caller caller) {
    auto promise = std::make_shared<std::promise<Json>>();
    auto future = promise->get_future();
    submit(std::move(envelope), caller, [promise](Json r) { promise->set_value(std::move(r)); });
    return future.get();
}

void Access::publish(std::string path, Json value) {
    std::scoped_lock lock(mutex_);
    published_[std::move(path)] = std::move(value);
}

void Access::emit_from_outside(std::string type, std::string subject, Json data) {
    std::scoped_lock lock(mutex_);
    outside_events_.push_back({0, 0, 0, std::move(type), std::move(subject), std::move(data)});
}

void Access::pump_host() {
    std::vector<HostWork> work;
    {
        std::scoped_lock lock(mutex_);
        work.swap(host_inbox_);
    }
    for (auto& w : work) {
        Context ctx{world, nullptr, w.caller, w.dry_run, {}};  // host commands must not touch the world
        Result r;
        try {
            r = w.def->check ? w.def->check(ctx, w.args.get()) : ok();
            if (r && !w.dry_run) r = w.def->apply(ctx, w.args.get());
        } catch (const std::exception& e) {  // one bad argument must never close the game
            log_error("{} failed: {}", w.def->name, e.what());
            r = fail("internal", std::format("{} failed: {}", w.def->name, e.what()));
        }
        w.reply(r ? Json{{"ok", true}, {"result", r.value}} : error_reply(*r.error));
    }
}

void Access::open_host() {
    std::scoped_lock lock(mutex_);
    host_open_ = true;
}

void Access::close() {
    {
        std::scoped_lock lock(mutex_);
        host_open_ = false;
    }
    pump_host();
    post([this] {
        closing_ = true;
        for (auto& w : waiting_) w.reply(error_reply({"closing", "The game is closing.", {}, {}, {}, {}}));
        waiting_.clear();
    });
}

// ---- running commands

void Access::pump() {
    for (;;) {
        std::vector<std::function<void()>> work;
        {
            std::scoped_lock lock(mutex_);
            work.swap(inbox_);
        }
        if (work.empty()) break;
        for (auto& w : work) w();
    }
    after_tick();
}

std::optional<Error> Access::prepare(const CommandDef& def, const Json& args, Context& ctx, void* out) {
    if (auto e = from_json(def.args, args.is_null() ? Json::object() : args, out, &ctx.world, JsonMode::People)) {
        if (e->code == "unknown_target" && e->did_you_mean.size() == 1) {  // only one thing it can be: give the corrected call
            Json fixed = args;
            fixed[e->arg] = e->did_you_mean[0];
            e->fix = {{"cmd", def.name}, {"args", fixed}};
        }
        return e;
    }
    for (const auto& f : def.args.fields) {
        if (f.type != FieldType::Ref || f.needs.empty()) continue;
        const auto* ref = static_cast<const EntityRef*>(f.at(static_cast<const void*>(out)));
        if (!ref || !ref->id) continue;
        const ComponentDef* need = find_component(f.needs);
        if (need && !need->get(ctx.world.reg, ctx.world.find(ref->id)))
            return Error{"missing_component", std::format("{} is not a {}.", ctx.world.path_of(ref->id), f.needs), f.name, {}, {}, {}};
    }
    if (def.kind == CommandKind::Edit && ctx.caller == Caller::Ai) return Error{"not_allowed", "The built-in AI may not edit the simulation directly.", {}, {}, {}, {}};
    return std::nullopt;
}

Result Access::invoke(const CommandDef& def, const Json& args, Context& ctx) {
    const Instance a = make_instance(def.args);
    if (auto e = prepare(def, args, ctx, a.get())) return {std::move(e), {}};
    if (def.check)
        if (Result r = def.check(ctx, a.get()); !r) return r;
    if (ctx.dry_run && !ctx.tx) return ok();
    return def.apply(ctx, a.get());
}

Json Access::finish(const Json& envelope, const CommandDef* def, Caller caller, Json reply, const std::optional<Json>& log_args) {
    const bool good = reply.value("ok", false);
    const bool dry = envelope.value("dry_run", false);
    if (def && !dry && !reply.contains("pending")) {
        if (seq_tick_ != world.tick) { seq_tick_ = world.tick; seq_ = 0; }
        LoggedCommand entry{world.tick, seq_, caller, def->name, log_args ? *log_args : envelope.value("args", Json::object()), good, good ? "" : reply["error"]["code"].get<std::string>()};
        entry.replayed = good && def->kind != CommandKind::Session && (caller != Caller::Script || record_scripts) && caller != Caller::Ai;
        if (entry.replayed) { ++seq_; replay_log_.push_back(entry); }
        recent_.push_back(std::move(entry));
        if (recent_.size() > 1000) recent_.pop_front();
    }
    if (!good) world.emit("cmd.rejected", 0, {{"caller", name_of(caller)}, {"cmd", envelope.value("cmd", "")}, {"code", reply["error"]["code"]}});
    reply["tick"] = world.tick;
    if (const auto id = envelope.find("request_id"); id != envelope.end() && id->is_string()) {
        answered_.emplace_back(id->get<std::string>(), reply);
        if (answered_.size() > kAnswersKept) answered_.pop_front();
    }
    return reply;
}

Json Access::run(const Json& envelope, Caller caller, Reply later) {
    if (!envelope.is_object() || !envelope.contains("cmd") || !envelope["cmd"].is_string())
        return error_reply({"bad_argument", "A command needs 'cmd' and usually 'args'.", "cmd", {}, {}, {}});
    if (const auto id = envelope.find("request_id"); id != envelope.end() && id->is_string())
        for (const auto& [key, reply] : answered_) if (key == id->get_ref<const std::string&>()) return reply;

    const std::string name = envelope["cmd"];
    const Json args = envelope.value("args", Json::object());
    const bool dry = envelope.value("dry_run", false);
    const CommandDef* def = commands.find(name);
    if (const auto at = envelope.find("input_s"); at != envelope.end() && at->is_number()) newest_input_s = std::max(newest_input_s, at->get<double>());
    if (!def) {
        if (name.starts_with("render.")) {
            std::scoped_lock lock(mutex_);
            if (!host_open_) return finish(envelope, nullptr, caller, error_reply({"precondition_failed", std::format("{} needs graphics, and this is headless.exe. Start game.exe, with --offscreen if no window is wanted.", name), "cmd", {}, {}, {}}));
        }
        std::vector<std::string> names;
        for (const auto& [n, d] : commands.all()) names.push_back(n);
        return finish(envelope, nullptr, caller, error_reply({"unknown_command", std::format("There is no command '{}'.", name), "cmd", closest(name, names), {}, {}}));
    }

    Context ctx{world, nullptr, caller, dry, {}};
    if (const auto at = envelope.find("at_tick"); at != envelope.end() && !at->is_null() && !dry) {
        if (!at->is_number_integer() || at->get<i64>() < i64(world.tick) || def->kind == CommandKind::Session) {
            Error e{"bad_argument", std::format("'at_tick' should be tick {} or later, and only works for commands that change the simulation.", world.tick), "at_tick", {}, {}, {}};
            return finish(envelope, def, caller, error_reply(e));
        }
        if (at->get<u64>() > world.tick) {
            const Instance a = make_instance(def->args);
            if (auto e = prepare(*def, args, ctx, a.get())) return finish(envelope, def, caller, error_reply(*e));
            Json stamped = envelope;
            stamped.erase("at_tick");
            stamped.erase("request_id");
            scheduled_.push_back({at->get<u64>(), std::move(stamped), caller});
            return finish(envelope, def, caller, {{"ok", true}, {"pending", true}, {"applies_at", at->get<u64>()}});
        }
    }

    if (def->on_host) {
        const Instance a = make_instance(def->args);
        if (auto e = prepare(*def, args, ctx, a.get())) return finish(envelope, def, caller, error_reply(*e));
        if (!later) return finish(envelope, def, caller, error_reply({"not_allowed", std::format("{} cannot be used from here.", name), {}, {}, {}, {}}));
        const u64 tick = world.tick;
        {
            std::scoped_lock lock(mutex_);
            if (host_open_) {
                host_inbox_.push_back({def, a, dry, caller, [later, tick](Json r) { r["tick"] = tick; later(std::move(r)); }});
                return nullptr;
            }
        }
        return finish(envelope, def, caller, error_reply({"precondition_failed", std::format("{} needs a running game.exe; headless.exe has no graphics.", name), {}, {}, {}, {}}));
    }

    if (def->kind != CommandKind::Edit || def->history) {
        const Result r = invoke(*def, args, ctx);
        if (!r) return finish(envelope, def, caller, error_reply(*r.error));
        Json reply = finish(envelope, def, caller, {{"ok", true}, {"result", r.value}}, ctx.log_args);
        if (ctx.reply_at_tick && *ctx.reply_at_tick > world.tick && later && !closing_) {
            waiting_.push_back({*ctx.reply_at_tick, std::move(later), std::move(reply), std::move(ctx.late_result)});
            return nullptr;
        }
        return reply;
    }

    Tx tx(world);
    ctx.tx = &tx;
    const Result r = invoke(*def, args, ctx);
    if (!r) {
        tx.rollback();
        return finish(envelope, def, caller, error_reply(*r.error));
    }
    Json reply = {{"ok", true}, {"result", r.value}, {"changes", tx.summary()}};
    if (dry) {
        tx.rollback();
        reply["dry_run"] = true;
        return finish(envelope, def, caller, std::move(reply));
    }
    auto extras = std::move(tx.extras);
    Changes changes = tx.commit();
    if (!changes.empty() || !extras.empty()) {
        auto& stack = undo_[caller];
        stack.push_back({world.tick, name, std::move(changes), std::move(extras)});
        if (stack.size() > kUndoDepth) stack.pop_front();
        redo_[caller].clear();
    }
    return finish(envelope, def, caller, std::move(reply), ctx.log_args);
}

Result Access::step_history(Caller caller, u32 count, bool undo) {
    auto& from = (undo ? undo_ : redo_)[caller];
    auto& to = (undo ? redo_ : undo_)[caller];
    if (from.empty()) return fail("precondition_failed", undo ? "There is nothing to undo." : "There is nothing to redo.");
    Json done = Json::array();
    for (u32 i = 0; i < count && !from.empty(); ++i) {
        Transaction& t = from.back();
        if (auto e = Tx::apply(world, t.changes, undo)) {
            if (done.empty()) return {std::move(e), {}};
            return ok({{undo ? "undone" : "redone", done}, {"stopped", e->json()}});
        }
        if (undo) for (auto x = t.extras.rbegin(); x != t.extras.rend(); ++x) x->first(world);
        else for (auto& x : t.extras) x.second(world);
        done.push_back({{"cmd", t.command}, {"tick", t.tick}});
        to.push_back(std::move(t));
        from.pop_back();
    }
    return ok({{undo ? "undone" : "redone", done}, {"left", from.size()}});
}

void Access::run_scheduled() {
    for (size_t i = 0; i < scheduled_.size();) {
        if (scheduled_[i].tick > world.tick) { ++i; continue; }
        const Scheduled s = std::move(scheduled_[i]);
        scheduled_.erase(scheduled_.begin() + std::ptrdiff_t(i));
        run(s.envelope, s.caller);  // a failure shows up as cmd.rejected
    }
}

void Access::after_tick() {
    std::vector<Event> outside;
    {
        std::scoped_lock lock(mutex_);
        outside.swap(outside_events_);
    }
    for (auto& e : outside) { e.tick = world.tick; world.events.push_back(std::move(e)); }
    for (auto& e : world.events) {
        e.id = next_event_++;
        events_.push_back(std::move(e));
    }
    world.events.clear();
    while (events_.size() > kEventsKept) events_.pop_front();
    if (world.tick != last_tick_) {
        last_tick_ = world.tick;
        if (world.tick % 60 == 0 && !record_start_.is_null()) record_hashes_.push_back(world.hash());
        for (size_t i = 0; i < each_tick.size(); ++i) each_tick[i].second();
        std::erase_if(each_tick, [&](const auto& e) { return e.first <= world.tick; });
    }
    on_state();  // before anyone is told that a wait is over, so that a picture taken next shows it
    for (size_t i = 0; i < waiting_.size();) {
        if (waiting_[i].tick > world.tick) { ++i; continue; }
        waiting_[i].value["tick"] = world.tick;
        if (waiting_[i].late) waiting_[i].value["result"] = waiting_[i].late();
        waiting_[i].reply(std::move(waiting_[i].value));
        waiting_.erase(waiting_.begin() + std::ptrdiff_t(i));
    }
}

// ---- snapshots and data

std::string Access::save_snapshot(const std::string& label, bool readable) {
    Json program = Json::object();
    for (const auto& [name, fns] : snapshot_extras) program[name] = fns.first();
    const fs::path file = runs_dir("snapshots") / (label + (readable ? ".json" : ".sgsnap"));
    if (readable) {
        Json s = world.save();
        s["program"] = std::move(program);
        return write_text(file, s.dump()) ? shown_path(file) : "";
    }
    ByteWriter w;
    w.text(program.dump());
    const std::string state = world.save_bytes();
    w.raw(state.data(), state.size());
    return write_text(file, pack(w.data)) ? shown_path(file) : "";
}

std::optional<Error> Access::load_snapshot(const fs::path& file) {
    const auto text = read_text(file);
    if (!text) return Error{"unknown_target", std::format("Cannot read {}.", shown_path(file)), {}, {}, {}, {}};
    const Error damaged{"bad_snapshot", std::format("{} is damaged or not a snapshot.", shown_path(file)), {}, {}, {}, {}};
    Json program;
    if (file.extension() == ".json") {
        const Json s = Json::parse(*text, nullptr, false);
        if (s.is_discarded()) return damaged;
        if (auto e = world.load(s)) return e;
        program = s.value("program", Json::object());
    } else {
        const auto bytes = unpack(*text);
        if (!bytes || bytes->size() < 4) return damaged;
        ByteReader r{*bytes};
        try { program = Json::parse(r.text()); } catch (const std::exception&) { return damaged; }
        if (auto e = world.load_bytes(std::string_view(*bytes).substr(r.at))) return e;
    }
    undo_.clear();
    redo_.clear();
    for (const auto& [name, fns] : snapshot_extras) if (program.contains(name)) fns.second(program[name]);
    if (!record_start_.is_null()) start_recording();
    world.emit("sim.restored", 0, {{"file", shown_path(file)}, {"entities", world.ordered().size()}});
    return std::nullopt;
}

CatalogLoad Access::reload_data() { return use_data(read_catalog_texts(project_root() / "data")); }

CatalogLoad Access::use_data(std::map<std::string, std::string> texts) {
    CatalogLoad load = build_catalog(std::move(texts), *world.catalog);
    world.catalog = load.catalog;
    for (const auto& e : load.errors) {
        log_error("{}", e.message);
        emit_from_outside("data.load_failed", "", e.json());  // must survive the failed command being rolled back
    }
    if (!load.changed.empty()) world.emit("data.reloaded", 0, {{"ships", load.changed}});
    return load;
}

// ---- recording

void Access::start_recording() {
    record_start_ = world.save();
    record_start_["data"] = world.catalog->texts;
    record_hashes_.clear();
    replay_log_.clear();
}

Json Access::recording() const {
    Json commands_run = Json::array(), hashes = Json::array();
    for (const auto& c : replay_log_) commands_run.push_back(c.json());
    for (const auto& h : record_hashes_) hashes.push_back(h.json());
    return {{"build", build_id()}, {"start", record_start_}, {"end_tick", world.tick}, {"commands", std::move(commands_run)}, {"hashes", std::move(hashes)}, {"end_hash", world.hash().json()}};
}

std::string Access::save_replay(const std::string& name) const {
    const fs::path file = runs_dir("replays") / (name + ".sgreplay");
    return write_text(file, pack(recording().dump())) ? shown_path(file) : "";
}

// ---- commands about commands

namespace {
struct Search { std::string text, domain; u32 limit = 20; };
struct Names { std::vector<std::string> names; };
struct Batch { Json items; };
struct Count { u32 count = 1; };
struct Label { std::string label = "manual"; bool readable = false; };
struct ReplayName { std::string name = "last"; };
struct Sample { std::vector<std::string> paths, fields; u32 ticks = 60, every_ticks = 1; };
struct FindEvents { std::vector<std::string> types; std::string subject; u64 since_tick = 0; u32 limit = 50; };
struct GetQuery { std::vector<std::string> paths, fields; std::string where; u32 limit = 100, cursor = 0; };
struct ReloadData { std::string path = "all"; Json files; };

std::vector<std::string> words(std::string_view text) {
    std::vector<std::string> out(1);
    for (const char c : text) {
        if (std::isalnum(static_cast<unsigned char>(c))) out.back() += char(std::tolower(c));
        else if (!out.back().empty()) out.emplace_back();
    }
    if (out.back().empty()) out.pop_back();
    return out;
}
Result file_name(const std::string& name, const char* arg) {
    const bool good = !name.empty() && name.size() <= 60 && std::ranges::all_of(name, [](unsigned char ch) { return std::isalnum(ch) || ch == '_' || ch == '-'; });
    return good ? ok() : fail("bad_argument", std::format("'{}' may only have letters, digits, - and _.", arg), arg);
}
}  // namespace

void Access::register_core_commands() {
    using K = CommandKind;
    {
        auto c = commands.add<Search>("cmd.search", K::Session, "Finds commands by words in their name, help or arguments.");
        c.arg("text", &Search::text).doc("Words to look for; empty lists everything");
        c.arg("domain", &Search::domain).doc("Only this group, such as ship");
        c.arg("limit", &Search::limit).range(1, 500);
        c.example({{"text", "spawn ship"}}).see({"/commands"});
        c.apply([this](Context&, const Search& a) {
            const auto wanted = words(a.text);
            std::vector<std::pair<int, const CommandDef*>> hits;
            for (const auto& [name, d] : commands.all()) {
                if (!a.domain.empty() && d.domain() != a.domain) continue;
                std::string in_name = " ", in_help;
                for (const auto& w : words(d.name)) in_name += w + " ";
                for (const auto& w : words(d.help)) in_help += w + " ";
                for (const auto& f : d.args.fields) in_help += f.name + " ";
                int score = wanted.empty() ? 1 : 0;
                for (const auto& w : wanted) score += has_text(in_name, " " + w + " ") ? 4 : has_text(in_name, w) ? 2 : has_text(in_help, w) ? 1 : 0;
                if (score) hits.emplace_back(score, &d);
            }
            std::ranges::stable_sort(hits, std::greater{}, &std::pair<int, const CommandDef*>::first);
            Json out = Json::array();
            for (size_t i = 0; i < std::min<size_t>(a.limit, hits.size()); ++i) out.push_back({{"name", hits[i].second->name}, {"help", hits[i].second->help}});
            return ok({{"commands", out}, {"found", hits.size()}});
        });
    }
    {
        auto c = commands.add<Names>("cmd.describe", K::Session, "Gives the arguments, examples and kind of commands.");
        c.arg("names", &Names::names).need().doc("One name or several");
        c.example({{"names", "ship.spawn"}});
        c.apply([this](Context&, const Names& a) {
            Json out = Json::array();
            for (const auto& n : a.names) {
                if (const auto* d = commands.find(n)) { out.push_back(d->json()); continue; }
                std::vector<std::string> all;
                for (const auto& [name, d] : commands.all()) all.push_back(name);
                Result e = fail("unknown_command", std::format("There is no command '{}'.", n), "names");
                e.error->did_you_mean = closest(n, all);
                return e;
            }
            return ok({{"commands", out}});
        });
    }
    {
        auto c = commands.add<Batch>("cmd.batch", K::Edit, "Runs several edits in one tick as one step. If one fails, none of them happen.");
        c.arg("items", &Batch::items).need().doc("A list of {cmd, args}, at most 500");
        c.example({{"items", Json::array({{{"cmd", "ship.spawn"}, {"args", {{"type", "tie_ln"}, {"id", "alpha_1"}}}}, {{"cmd", "ship.spawn"}, {"args", {{"type", "tie_ln"}, {"id", "alpha_2"}}}}})}});
        c.apply([this](Context& x, const Batch& a) {
            if (!a.items.is_array() || a.items.empty() || a.items.size() > kMaxBatch) return fail("bad_argument", std::format("'items' should be a list of 1 to {} commands.", kMaxBatch), "items");
            Json results = Json::array();
            for (size_t i = 0; i < a.items.size(); ++i) {
                const Json& item = a.items[i];
                const CommandDef* d = item.is_object() && item.contains("cmd") && item["cmd"].is_string() ? commands.find(item["cmd"].get<std::string>()) : nullptr;
                Result r;
                if (!d) r = fail("unknown_command", std::format("Item {} is not a known command.", i), "items");
                else if (d->kind != CommandKind::Edit || d->history || d->name == "cmd.batch") r = fail("not_allowed", std::format("{} cannot be part of a batch; only edits can.", d->name), "items");
                else r = invoke(*d, item.value("args", Json::object()), x);
                if (!r) {
                    r.error->detail["index"] = i;
                    return r;
                }
                results.push_back(std::move(r.value));
            }
            return ok({{"results", results}});
        });
    }
    {
        auto c = commands.add<Count>("cmd.undo", K::Edit, "Takes back your last edits.");
        c.arg("count", &Count::count).range(1, 200).doc("How many steps");
        c.example({{"count", 1}}).history().see({"/engine/command_log"});
        c.apply([this](Context& x, const Count& a) { return x.dry_run ? ok() : step_history(x.caller, a.count, true); });
    }
    {
        auto c = commands.add<Count>("cmd.redo", K::Edit, "Does your undone edits again.");
        c.arg("count", &Count::count).range(1, 200).doc("How many steps");
        c.example({{"count", 1}}).history();
        c.apply([this](Context& x, const Count& a) { return x.dry_run ? ok() : step_history(x.caller, a.count, false); });
    }
    {
        auto c = commands.add<GetQuery>("query.get", K::Session, "Reads state by path. * matches one step of a path and ** any number.");
        c.arg("paths", &GetQuery::paths).need().doc("One path or several, such as /ships/*");
        c.arg("fields", &GetQuery::fields).doc("Only these fields, such as pos_m or Ship.side");
        c.arg("where", &GetQuery::where).doc("A filter such as: side == 'rebel' && velocity_mps.fwd_mps > 10");
        c.arg("limit", &GetQuery::limit).range(1, 2000);
        c.arg("cursor", &GetQuery::cursor).doc("Where to go on, from next_cursor of the last reply");
        c.example({{"paths", "/ships/*"}, {"fields", {"type", "side"}}}).see({"/"});
        c.apply([this](Context&, const GetQuery& a) {
            Json r = query({{"paths", a.paths}, {"fields", a.fields}, {"where", a.where}, {"limit", a.limit}, {"cursor", a.cursor}});
            if (r.contains("error")) {
                Result e = fail(r["error"]["code"], r["error"]["message"], "paths");
                if (r["error"].contains("did_you_mean")) e.error->did_you_mean = r["error"]["did_you_mean"];
                return e;
            }
            return ok(std::move(r));
        });
    }
    {
        auto c = commands.add<FindEvents>("event.find", K::Session, "Searches the event log, newest first.");
        c.arg("types", &FindEvents::types).doc("Such as ship.spawned; ship.* matches a whole group");
        c.arg("subject", &FindEvents::subject).doc("Path of the object it happened to");
        c.arg("since_tick", &FindEvents::since_tick);
        c.arg("limit", &FindEvents::limit).range(1, 1000);
        c.example({{"types", "ship.*"}, {"limit", 10}});
        c.apply([this](Context&, const FindEvents& a) {
            after_tick();
            Json out = Json::array();
            for (auto e = events_.rbegin(); e != events_.rend() && out.size() < a.limit; ++e) {
                if (e->tick < a.since_tick || (!a.subject.empty() && e->subject != a.subject)) continue;
                const bool match = a.types.empty() || std::ranges::any_of(a.types, [&](const std::string& t) {
                    return t.ends_with(".*") ? e->type.starts_with(t.substr(0, t.size() - 1)) : e->type == t;
                });
                if (!match) continue;
                Json j = {{"id", e->id}, {"tick", e->tick}, {"type", e->type}};
                if (!e->subject.empty()) j["subject"] = e->subject;
                if (e->cause) j["cause"] = e->cause;
                if (!e->data.is_null()) j["data"] = e->data;
                out.push_back(std::move(j));
            }
            return ok({{"events", out}});
        });
    }
    {
        auto c = commands.add<Label>("sim.snapshot", K::Session, "Saves the whole state under a name in runs/snapshots.");
        c.arg("label", &Label::label).doc("Letters, digits, - and _");
        c.arg("readable", &Label::readable).doc("As JSON, for reading or editing by hand");
        c.example({{"label", "before_test"}});
        c.check([](Context&, const Label& a) { return file_name(a.label, "label"); });
        c.apply([this](Context&, const Label& a) {
            const std::string file = save_snapshot(a.label, a.readable);
            return file.empty() ? fail("failed", "The snapshot could not be written.") : ok({{"file", file}, {"hash", hex(world.hash().total)}});
        });
    }
    {
        auto c = commands.add<ReplayName>("sim.save_replay", K::Session, "Saves everything since the start in runs/replays: starting state, ship files, commands and hashes.");
        c.arg("name", &ReplayName::name).doc("Letters, digits, - and _");
        c.example({{"name", "first_flight"}}).see({"/engine/command_log"});
        c.check([this](Context&, const ReplayName& a) { return record_start_.is_null() ? fail("precondition_failed", "Nothing is being recorded here.") : file_name(a.name, "name"); });
        c.apply([this](Context&, const ReplayName& a) {
            const std::string file = save_replay(a.name);
            return file.empty() ? fail("failed", "The replay could not be written.") : ok({{"file", file}, {"seconds", double(world.tick - record_start_["tick"].get<u64>()) * kTickSeconds}, {"commands", replay_log_.size()}});
        });
    }
    {
        auto c = commands.add<Sample>("query.sample", K::Session, "Reads values again and again over the next ticks and returns a table. Steps the simulation if it is paused.");
        c.arg("paths", &Sample::paths).need().doc("One path or several, such as /ships/red_1/motion");
        c.arg("fields", &Sample::fields).doc("Only these fields, such as speed_mps");
        c.arg("ticks", &Sample::ticks).range(1, 36'000).doc("How long to watch; 60 ticks are one second");
        c.arg("every_ticks", &Sample::every_ticks).range(1, 3'600);
        c.example({{"paths", "/sim/time"}, {"fields", {"tick"}}, {"ticks", 60}, {"every_ticks", 10}}).see({"/sim/time"});
        c.check([](Context&, const Sample& a) { return a.ticks / a.every_ticks <= 2'000 ? ok() : fail("bad_argument", "At most 2,000 rows at once. Raise 'every_ticks'.", "every_ticks"); });
        c.apply([this](Context& x, const Sample& a) {
            const Json what = {{"paths", a.paths}, {"fields", a.fields}, {"where", ""}, {"limit", 100}, {"cursor", 0}};
            auto rows = std::make_shared<Json>(Json::array());
            auto take = [this, what, rows] {
                const Json r = query(what);
                Json row = {{"tick", world.tick}};
                if (r.contains("rows")) for (const auto& m : r["rows"]) row[m["path"].get<std::string>()] = m["value"];
                rows->push_back(std::move(row));
            };
            if (const Json first = query(what); first.contains("error")) return fail(first["error"]["code"], first["error"]["message"], "paths");
            take();
            const u64 from = world.tick, until = from + a.ticks;
            each_tick.emplace_back(until, [this, take, from, every = a.every_ticks] { if ((world.tick - from) % every == 0) take(); });
            x.reply_at_tick = until;
            x.late_result = [rows] { return Json{{"rows", *rows}}; };
            step_until(until);
            return ok();
        });
    }
    {
        auto c = commands.add("perf.report", K::Session, "Times of the simulation, the frame and each drawing pass, and memory use.");
        c.example(Json::object()).see({"/engine/loop", "/render/stats/frame", "/render/stats/passes"});
        c.apply([this](Context&, const NoArgs&) {
            Json out = Json::object();
            if (const auto loop = providers_.find("/engine/loop"); loop != providers_.end()) out["simulation"] = *loop->second({});
            const auto [groups, bodies] = world.near_groups();
            out["collisions"] = {{"groups", groups}, {"bodies", bodies}};
            std::scoped_lock lock(mutex_);
            for (const auto& [path, value] : published_) if (path.starts_with("/render/stats/")) out[path.substr(14)] = value;
            return ok(std::move(out));
        });
    }
    {
        auto c = commands.add<ReloadData>("data.reload", K::Edit, "Reads data files again and applies them from the next tick. Saving a file does this by itself.");
        c.arg("path", &ReloadData::path).doc("Only 'all' for now");
        c.arg("files", &ReloadData::files).doc("Contents by path to use instead of the files on disk; replays do this");
        c.example({{"path", "all"}}).raises({"data.reloaded", "data.load_failed"}).see({"/data/ships"});
        c.check([](Context&, const ReloadData& a) {
            if (a.files.is_null()) return ok();
            const bool good = a.files.is_object() && std::ranges::all_of(a.files, [](const Json& v) { return v.is_string() || v.is_null(); });
            return good ? ok() : fail("bad_argument", "'files' should be an object of path and text.", "files");
        });
        c.apply([this](Context& x, const ReloadData& a) {
            const auto old = world.catalog;
            std::map<std::string, std::string> texts;
            if (a.files.is_null()) texts = read_catalog_texts(project_root() / "data");
            else {
                texts = old->texts;
                for (const auto& [path, text] : a.files.items()) if (text.is_null()) texts.erase(path); else texts[path] = text;
            }
            // A replay cannot read what was on disk back then, so it is told what changed.
            Json files = Json::object();
            for (const auto& [path, text] : texts) if (const auto t = old->texts.find(path); t == old->texts.end() || t->second != text) files[path] = text;
            for (const auto& [path, text] : old->texts) if (!texts.contains(path)) files[path] = nullptr;
            x.log_args = Json{{"files", std::move(files)}};
            const CatalogLoad load = use_data(std::move(texts));
            for (const auto& [id, e] : std::vector(world.ordered()))
                if (const Ship* ship = world.get<Ship>(id); ship && std::ranges::find(load.changed, ship->type) != load.changed.end()) fit_out(*x.tx, id, load.catalog->ships.at(ship->type));
            const auto now = world.catalog;
            x.tx->on_undo([old](World& w) { w.catalog = old; }, [now](World& w) { w.catalog = now; });
            Json errors = Json::array();
            for (const auto& e : load.errors) errors.push_back(e.json());
            if (load.changed.empty() && !load.errors.empty()) {
                Result r = fail("bad_data", load.errors[0].message);
                r.error->detail = {{"errors", errors}};
                return r;
            }
            return ok({{"changed", load.changed}, {"errors", errors}});
        });
    }
}

}  // namespace ssg
