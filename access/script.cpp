#include "access/script.h"
#include "access/loop.h"
#include "base/files.h"

#include <luau/lua.h>
#include <luau/luacode.h>
#include <luau/lualib.h>

namespace ssg {
namespace {

constexpr size_t kMemoryCap = 256u * 1024 * 1024;
constexpr u32 kWorkCap = 2'000'000;  // safepoints for one call: counted, not timed, so the cut-off is the same every run

void push(lua_State* L, const Json& j) {
    luaL_checkstack(L, 4, "value too deep");
    if (j.is_boolean()) lua_pushboolean(L, j.get<bool>());
    else if (j.is_number()) lua_pushnumber(L, j.get<double>());
    else if (j.is_string()) { const auto& s = j.get_ref<const std::string&>(); lua_pushlstring(L, s.data(), s.size()); }
    else if (j.is_array()) {
        lua_createtable(L, int(j.size()), 0);
        for (size_t i = 0; i < j.size(); ++i) { push(L, j[i]); lua_rawseti(L, -2, int(i + 1)); }
    } else if (j.is_object()) {
        lua_createtable(L, 0, int(j.size()));
        for (const auto& [k, v] : j.items()) { push(L, v); lua_setfield(L, -2, k.c_str()); }
    } else lua_pushnil(L);
}

Json pull(lua_State* L, int at, int depth = 0) {
    at = lua_absindex(L, at);
    if (depth > 32) luaL_error(L, "value is nested too deeply");
    luaL_checkstack(L, 4, "value too deep");
    switch (lua_type(L, at)) {
        case LUA_TBOOLEAN: return lua_toboolean(L, at) != 0;
        case LUA_TNUMBER: {
            const double n = lua_tonumber(L, at);
            if (n == std::floor(n) && std::abs(n) < 9e15) return n < 0 ? Json(i64(n)) : Json(u64(n));
            return n;
        }
        case LUA_TSTRING: { size_t n; const char* s = lua_tolstring(L, at, &n); return std::string(s, n); }
        case LUA_TTABLE: {
            const int count = lua_objlen(L, at);
            if (count > 0) {
                Json a = Json::array();
                for (int i = 1; i <= count; ++i) { lua_rawgeti(L, at, i); a.push_back(pull(L, -1, depth + 1)); lua_pop(L, 1); }
                return a;
            }
            std::map<std::string, Json> sorted;  // table order depends on memory addresses, so sort
            for (lua_pushnil(L); lua_next(L, at); lua_pop(L, 1)) {
                if (lua_type(L, -2) != LUA_TSTRING) luaL_error(L, "table keys should be names or 1, 2, 3...");
                sorted[lua_tostring(L, -2)] = pull(L, -1, depth + 1);
            }
            Json o = Json::object();
            for (auto& [k, v] : sorted) o[k] = std::move(v);
            return o;
        }
        case LUA_TNIL: return nullptr;
        default: luaL_error(L, "a %s cannot be sent to the game", luaL_typename(L, at));
    }
}

}  // namespace

struct ScriptApi {
    static Script& self(lua_State* L) { return *static_cast<Script*>(lua_callbacks(L)->userdata); }

    static int command(lua_State* L) {
        const std::string name = lua_tostring(L, lua_upvalueindex(1));
        Json args = lua_isnoneornil(L, 1) ? Json::object() : pull(L, 1);
        std::string problem;
        Json reply;
        {
            reply = self(L).access_.run({{"cmd", name}, {"args", std::move(args)}}, Caller::Script);
            if (reply.is_null()) problem = "failed: this command cannot be used in a script";
            else if (!reply["ok"].get<bool>()) problem = reply["error"]["code"].get<std::string>() + ": " + reply["error"]["message"].get<std::string>();
        }
        if (!problem.empty()) luaL_error(L, "%s", problem.c_str());
        push(L, reply.contains("result") ? reply["result"] : Json());
        return 1;
    }
    static int get(lua_State* L) {  // sg.get(path) -> value, or nil. Filters and lists: sg.query.get{}
        const Json r = self(L).access_.query({{"paths", {luaL_checkstring(L, 1)}}});
        push(L, r.contains("rows") && r["rows"].size() == 1 ? r["rows"][0]["value"] : Json());
        return 1;
    }
    static int tick(lua_State* L) { lua_pushnumber(L, double(self(L).access_.world.tick)); return 1; }
    static int time_s(lua_State* L) { lua_pushnumber(L, double(self(L).access_.world.tick) * kTickSeconds); return 1; }
    static int hash(lua_State* L) { lua_pushstring(L, hex(self(L).access_.world.hash().total).c_str()); return 1; }
    static int random(lua_State* L) {
        Script& s = self(L);
        lua_pushnumber(L, random_unit(s.access_.world.seed, 0, Stream::Test, s.access_.world.tick, s.draws_++));
        return 1;
    }
    static int log(lua_State* L) {
        std::string line;
        for (int i = 1; i <= lua_gettop(L); ++i) { size_t n; const char* t = luaL_tolstring(L, i, &n); line += (i > 1 ? " " : "") + std::string(t, n); lua_pop(L, 1); }
        log_info("[{}] {}", self(L).file_, line);
        return 0;
    }
    static int after(lua_State* L) {
        const double seconds = luaL_checknumber(L, 1);
        Script& s = self(L);
        s.timers_.push_back({s.access_.world.tick + u64(std::max(0.0, std::round(seconds / kTickSeconds))), luaL_checkstring(L, 2)});
        return 0;
    }
    static int on(lua_State* L) { self(L).on_[luaL_checkstring(L, 1)] = luaL_checkstring(L, 2); return 0; }
    static int scenario(lua_State* L) {
        Script& s = self(L);
        luaL_checktype(L, 1, LUA_TTABLE);
        lua_getfield(L, 1, "seed");
        if (lua_isnumber(L, -1)) s.access_.world.seed = u64(lua_tonumber(L, -1));
        lua_getfield(L, 1, "limit_s");
        if (lua_isnumber(L, -1)) s.limit_s = lua_tonumber(L, -1);
        lua_pop(L, 2);
        lua_getfield(L, 1, "handlers");
        if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_newtable(L); }
        lua_getfield(L, 1, "setup");
        if (lua_isfunction(L, -1)) lua_setfield(L, -2, "setup"); else lua_pop(L, 1);
        s.handlers_ = lua_ref(L, -1);
        lua_pop(L, 1);
        return 0;
    }
    static int expect(lua_State* L) {
        ++self(L).checks;
        if (!lua_toboolean(L, 1)) luaL_error(L, "expected: %s", luaL_optstring(L, 2, "a condition to be true"));
        return 0;
    }
    static int near_(lua_State* L) {
        ++self(L).checks;
        const double a = luaL_checknumber(L, 1), b = luaL_checknumber(L, 2), tolerance = luaL_checknumber(L, 3);
        if (!(std::abs(a - b) <= tolerance)) luaL_error(L, "%s", std::format("expected {} within {} of {}{}", a, tolerance, b, lua_isstring(L, 4) ? std::string(": ") + lua_tostring(L, 4) : "").c_str());
        return 0;
    }
    static int fail(lua_State* L) { luaL_error(L, "%s", luaL_optstring(L, 1, "the test gave up")); }
    static int finish(lua_State* L) { Script& s = self(L); s.done = s.passed = true; return 0; }

    static void* allocate(void* ud, void* p, size_t old_size, size_t new_size) {
        auto& used = *static_cast<size_t*>(ud);
        if (new_size > old_size && used + new_size - old_size > kMemoryCap) return nullptr;
        used = used + new_size - (p ? old_size : 0);
        if (!new_size) { std::free(p); return nullptr; }
        return std::realloc(p, new_size);
    }
    static void interrupt(lua_State* L, int gc) {
        if (gc < 0 && ++self(L).work_ > kWorkCap) luaL_error(L, "stopped: one handler did too much work");
    }
    static int set_metatable(lua_State* L) {  // weak tables depend on when memory is cleaned up
        luaL_checktype(L, 1, LUA_TTABLE);
        luaL_checktype(L, 2, LUA_TTABLE);
        lua_getfield(L, 2, "__mode");
        if (!lua_isnil(L, -1)) luaL_error(L, "weak tables are not allowed: they would break replays");
        lua_settop(L, 2);
        lua_setmetatable(L, 1);
        return 1;
    }
};

Script::Script(Access& access) : access_(access) {
    if (!access_.events().empty()) seen_event_ = access_.events().back().id;
    L_ = lua_newstate(ScriptApi::allocate, &memory_);
    lua_callbacks(L_)->userdata = this;
    lua_callbacks(L_)->interrupt = ScriptApi::interrupt;
    luaL_openlibs(L_);
    for (const char* gone : {"os", "coroutine", "collectgarbage", "gcinfo", "getfenv", "setfenv", "debug", "newproxy"}) { lua_pushnil(L_); lua_setglobal(L_, gone); }
    lua_getglobal(L_, "math");
    for (const char* gone : {"random", "randomseed"}) { lua_pushnil(L_); lua_setfield(L_, -2, gone); }
    lua_pop(L_, 1);
    lua_pushcfunction(L_, ScriptApi::set_metatable, "setmetatable");
    lua_setglobal(L_, "setmetatable");
    lua_pushcfunction(L_, ScriptApi::log, "print");
    lua_setglobal(L_, "print");

    auto set = [&](const char* name, lua_CFunction fn) { lua_pushcfunction(L_, fn, name); lua_setfield(L_, -2, name); };
    lua_newtable(L_);  // sg
    set("get", ScriptApi::get); set("tick", ScriptApi::tick); set("time_s", ScriptApi::time_s); set("hash", ScriptApi::hash);
    set("random", ScriptApi::random); set("log", ScriptApi::log); set("after", ScriptApi::after); set("on", ScriptApi::on); set("scenario", ScriptApi::scenario);
    lua_newtable(L_);  // sg.test; commands of the test group are added to it below
    set("expect", ScriptApi::expect); set("near", ScriptApi::near_); set("fail", ScriptApi::fail); set("finish", ScriptApi::finish);
    lua_setfield(L_, -2, "test");
    for (const auto& [name, def] : access_.commands.all()) {
        if (def.on_host) continue;
        lua_getfield(L_, -1, def.domain().c_str());
        if (lua_isnil(L_, -1)) {
            lua_pop(L_, 1);
            lua_newtable(L_);
            lua_pushvalue(L_, -1);
            lua_setfield(L_, -3, def.domain().c_str());
        }
        lua_pushstring(L_, name.c_str());
        lua_pushcclosure(L_, ScriptApi::command, name.c_str(), 1);
        lua_setfield(L_, -2, name.c_str() + name.find('.') + 1);
        lua_pop(L_, 1);
    }
    for (lua_pushnil(L_); lua_next(L_, -2); lua_pop(L_, 1)) if (lua_istable(L_, -1)) lua_setreadonly(L_, -1, true);
    lua_setglobal(L_, "sg");
    luaL_sandbox(L_);
    luaL_sandboxthread(L_);
}

Script::~Script() { lua_close(L_); }

void Script::fail(std::string why) {
    done = true;
    passed = false;
    message = std::move(why);
}

std::optional<std::string> Script::load(const fs::path& file) {
    file_ = file.stem().string();
    const auto text = read_text(file);
    if (!text) return "cannot read " + shown_path(file);
    size_t size = 0;
    lua_CompileOptions options{};
    options.optimizationLevel = 1;
    options.debugLevel = 1;
    const char* checked[] = {"setmetatable", nullptr};  // the compiler's shortcut for it would skip our check
    options.disabledBuiltins = checked;
    char* code = luau_compile(text->data(), text->size(), &options, &size);
    const int loaded = luau_load(L_, ("=" + shown_path(file)).c_str(), code, size, 0);
    std::free(code);
    work_ = 0;
    if (loaded != 0 || lua_pcall(L_, 0, 0, 0) != 0) {
        std::string e = lua_tostring(L_, -1);
        lua_pop(L_, 1);
        return e;
    }
    if (!handlers_) return shown_path(file) + " does not call sg.scenario{}";
    call("setup", nullptr);
    return done && !passed ? std::optional(message) : std::nullopt;
}

void Script::call(const std::string& handler, const Json* argument) {
    if (done) return;
    lua_getref(L_, handlers_);
    lua_getfield(L_, -1, handler.c_str());
    lua_remove(L_, -2);
    if (!lua_isfunction(L_, -1)) {
        lua_pop(L_, 1);
        if (handler != "setup") fail("there is no handler called " + handler);
        return;
    }
    work_ = 0;
    if (argument) push(L_, *argument);
    if (lua_pcall(L_, argument ? 1 : 0, 0, 0) != 0) {
        fail(lua_tostring(L_, -1) ? lua_tostring(L_, -1) : "unknown error");
        lua_pop(L_, 1);
    }
}

void Script::before_tick() {
    draws_ = 0;
    const u64 now = access_.world.tick;
    std::vector<Json> fresh;
    if (!on_.empty())
        for (auto e = access_.events().rbegin(); e != access_.events().rend() && e->id > seen_event_; ++e)
            if (on_.contains(e->type)) fresh.push_back({{"type", e->type}, {"tick", e->tick}, {"path", e->subject}, {"data", e->data}});
    if (!access_.events().empty()) seen_event_ = access_.events().back().id;
    for (auto e = fresh.rbegin(); e != fresh.rend(); ++e) call(on_[(*e)["type"].get<std::string>()], &*e);
    for (size_t i = 0; i < timers_.size() && !done;) {
        if (timers_[i].tick > now) { ++i; continue; }
        const std::string handler = timers_[i].handler;
        timers_.erase(timers_.begin() + std::ptrdiff_t(i));
        call(handler, nullptr);
    }
}

void Script::time_limit() {
    lua_getref(L_, handlers_);
    lua_getfield(L_, -1, "on_time_limit");
    const bool has = lua_isfunction(L_, -1);
    lua_pop(L_, 2);
    if (has) call("on_time_limit", nullptr);
    if (!done) fail(std::format("not finished after {} s", limit_s));
}

ScenarioResult run_scenario(const fs::path& file, Jobs& jobs) {
    World world;
    Access access(world, jobs);
    access.reload_data();
    access.after_tick();
    Loop loop(access);  // not started: ticks are run from here
    Script script(access);
    ScenarioResult r{file.stem().string()};
    access.record_scripts = true;  // so that a failure can be watched and debugged as a replay
    access.start_recording();
    auto keep_failure = [&] { if (!r.passed) r.replay = access.save_replay("failed_" + r.name); };
    if (auto e = script.load(file)) { r.message = *e; r.hash = world.hash(); keep_failure(); return r; }
    const u64 limit = u64(script.limit_s / kTickSeconds);
    while (!script.done) {
        script.before_tick();
        if (script.done) break;
        if (world.tick >= limit) { script.time_limit(); break; }
        loop.tick_once();
        if (world.tick % 60 == 0) r.hashes.push_back(world.hash());
    }
    r.passed = script.passed;
    r.message = script.message;
    r.checks = script.checks;
    r.ticks = world.tick;
    r.hash = world.hash();
    keep_failure();
    return r;
}

}  // namespace ssg
