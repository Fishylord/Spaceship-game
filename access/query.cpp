// Reading state by path: /ships/red_1, /ships/*/pos_m, /engine/loop, /types/Ship.
#include "access/access.h"

namespace ssg {
namespace {

// * matches inside one step, ** matches any number of steps.
bool glob(std::string_view pattern, std::string_view text) {
    if (pattern.empty()) return text.empty();
    if (pattern.starts_with("**")) {
        for (size_t i = 0; i <= text.size(); ++i) if (glob(pattern.substr(2), text.substr(i))) return true;
        return false;
    }
    if (pattern[0] == '*') {
        for (size_t i = 0; i <= text.size(); ++i) {
            if (glob(pattern.substr(1), text.substr(i))) return true;
            if (i < text.size() && text[i] == '/') return false;
        }
        return false;
    }
    return !text.empty() && pattern[0] == text[0] && glob(pattern.substr(1), text.substr(1));
}

// Finds "Ship.side", "side" or "velocity_mps.fwd_mps" in {component: {field: value}} or in a plain object.
const Json* find_value(const Json& row, const std::string& name) {
    if (!row.is_object()) return nullptr;
    if (const auto it = row.find(name); it != row.end()) return &*it;
    const size_t dot = name.find('.');
    if (dot != std::string::npos)
        if (const Json* first = find_value(row, name.substr(0, dot))) return find_value(*first, name.substr(dot + 1));
    for (const auto& [key, value] : row.items())
        if (value.is_object())
            if (const auto it = value.find(dot == std::string::npos ? name : name.substr(0, dot)); it != value.end())
                return dot == std::string::npos ? &*it : find_value(*it, name.substr(dot + 1));
    return nullptr;
}

// field op value, joined by && and ||, with && binding tighter.
class Filter {
public:
    explicit Filter(const std::string& text) {
        size_t at = 0;
        auto skip = [&] { while (at < text.size() && std::isspace(static_cast<unsigned char>(text[at]))) ++at; };
        groups_.emplace_back();
        for (;;) {
            skip();
            size_t start = at;
            while (at < text.size() && (std::isalnum(static_cast<unsigned char>(text[at])) || text[at] == '_' || text[at] == '.')) ++at;
            Term t;
            t.field = text.substr(start, at - start);
            skip();
            for (const char* op : {"==", "!=", "<=", ">=", "<", ">"})
                if (t.op.empty() && text.compare(at, std::strlen(op), op) == 0) t.op = op;
            if (t.field.empty() || t.op.empty()) { fail_at(at); return; }
            at += t.op.size();
            skip();
            start = at;
            if (at < text.size() && (text[at] == '\'' || text[at] == '"')) {
                const size_t end = text.find(text[at], at + 1);
                if (end == std::string::npos) { fail_at(at); return; }
                t.value = text.substr(at + 1, end - at - 1);
                at = end + 1;
            } else {
                while (at < text.size() && !std::isspace(static_cast<unsigned char>(text[at])) && text[at] != '&' && text[at] != '|') ++at;
                t.value = Json::parse(text.substr(start, at - start), nullptr, false);
                if (t.value.is_discarded()) { fail_at(start); return; }
            }
            groups_.back().push_back(std::move(t));
            skip();
            if (at >= text.size()) return;
            if (text.compare(at, 2, "&&") == 0) at += 2;
            else if (text.compare(at, 2, "||") == 0) { at += 2; groups_.emplace_back(); }
            else { fail_at(at); return; }
        }
    }
    std::string error;
    bool match(const Json& row) const {
        return std::ranges::any_of(groups_, [&](const auto& group) { return std::ranges::all_of(group, [&](const Term& t) { return t.match(row); }); });
    }

private:
    struct Term {
        std::string field, op;
        Json value;
        bool match(const Json& row) const {
            const Json* v = find_value(row, field);
            if (!v) return false;
            if (op == "==") return *v == value;
            if (op == "!=") return *v != value;
            if (v->type() != value.type() && !(v->is_number() && value.is_number())) return false;
            return op == "<" ? *v < value : op == ">" ? *v > value : op == "<=" ? *v <= value : *v >= value;
        }
    };
    void fail_at(size_t at) { error = std::format("The filter is not understood at character {}. Use: field == 'text' && other > 5", at + 1); }
    std::vector<std::vector<Term>> groups_;
};

Json type_json(const ComponentDef& c) {
    Json fields = Json::array();
    for (const auto& f : c.type.fields) {
        Json j = {{"name", f.name}};
        if (!f.help.empty()) j["help"] = f.help;
        if (!f.unit.empty()) j["unit"] = f.unit;
        if (!f.names.empty()) j["values"] = f.names;
        fields.push_back(std::move(j));
    }
    return {{"help", c.type.help}, {"fields", fields}};
}

}  // namespace

void Access::provide(std::string prefix, std::function<std::optional<Json>(std::string_view)> fn) { providers_[std::move(prefix)] = std::move(fn); }

Json Access::entity_json(u64 id) const {
    Json row = Json::object();
    const auto e = world.find(id);
    for (const auto& c : components())
        if (const void* p = c.get(world.reg, e); p && c.type.name != "Name" && c.type.name != "Parent") row[c.type.name] = to_json(c.type, p, &world, JsonMode::People);
    Json inside = Json::object();
    const std::string base = world.path_of(id) + "/";
    for (auto it = world.paths().lower_bound(base); it != world.paths().end() && it->first.starts_with(base); ++it) {
        const auto rest = std::string_view(it->first).substr(base.size());
        const std::string group(rest.substr(0, rest.find('/')));
        inside[group] = inside.value(group, 0) + 1;
    }
    if (!inside.empty()) row["inside"] = inside;
    return row;
}

// Every match of one path as [{path, value}]. `known` says whether the path makes sense even if nothing matches now.
Json Access::rows_for(std::string_view path, bool& known) const {
    Json rows = Json::array();
    auto add = [&](std::string p, Json v) { rows.push_back({{"path", std::move(p)}, {"value", std::move(v)}}); known = true; };

    if (path == "/" || path.empty()) {
        Json top = Json::object();
        for (const auto& [p, id] : world.paths()) {
            const std::string group = p.substr(0, p.find('/', 1));
            top[group] = top.value(group, 0) + 1;
        }
        top["/commands"] = commands.all().size();
        top["/types"] = components().size();
        for (const auto& [p, fn] : providers_) top[p] = "values";
        for (const auto& [p, v] : published_) top[p] = "values";
        add("/", top);
        return rows;
    }
    if (path == "/commands") {
        Json j = Json::object();
        for (const auto& [name, d] : commands.all()) j[d.domain()].push_back(name);
        add("/commands", j);
        return rows;
    }
    if (path == "/types") {
        Json j = Json::object();
        for (const auto& c : components()) j[c.type.name] = c.type.help;
        add("/types", j);
        return rows;
    }
    if (path.starts_with("/types/")) {
        if (const auto* c = find_component(path.substr(7))) add("/types/" + c->type.name, type_json(*c));
        return rows;
    }
    for (const auto& [prefix, fn] : providers_)
        if (path == prefix || (path.starts_with(prefix) && path[prefix.size()] == '/'))
            if (auto v = fn(path.size() > prefix.size() ? path.substr(prefix.size() + 1) : std::string_view{})) { add(std::string(path), std::move(*v)); return rows; }
    for (const auto& [p, v] : published_) {
        if (path == p) { add(p, v); return rows; }
        if (path.starts_with(p + "/"))
            if (const Json* part = find_value(v, std::string(path.substr(p.size() + 1)))) { add(std::string(path), *part); return rows; }
    }

    // A list such as /ships, or /ships/isd_01/turrets.
    const std::string as_list = std::string(path) + "/";
    if (path.find('*') == std::string_view::npos) {
        Json members = Json::array();
        for (auto it = world.paths().lower_bound(as_list); it != world.paths().end() && it->first.starts_with(as_list); ++it)
            if (it->first.find('/', as_list.size()) == std::string::npos) members.push_back(it->first);
        if (!members.empty() && !world.id_of(path)) { add(std::string(path), {{"members", members}}); return rows; }
        if (std::ranges::any_of(commands.all(), [&](const auto& c) { return "/" + c.second.domain() + "s" == path; })) known = true;  // an empty list such as /ships
    } else if (path.ends_with("/*")) known = true;

    // Values worked out from several parts of an object: /ships/red_1/motion/speed_mps.
    for (const auto& view : ship_view_names()) {
        std::string_view owner = path, inner;
        const size_t at = path.find("/" + view);
        if (at == std::string_view::npos) continue;
        const size_t end = at + 1 + view.size();
        if (end < path.size() && path[end] != '/') continue;
        owner = path.substr(0, at);
        if (end < path.size()) inner = path.substr(end + 1);
        for (const auto& [p, id] : world.paths()) {
            if (!glob(owner, p)) continue;
            auto v = ship_view(world, id, view);
            if (!v) continue;
            std::string name(inner);
            std::ranges::replace(name, '/', '.');
            if (name.empty()) add(p + "/" + view, std::move(*v));
            else if (const Json* one = find_value(*v, name)) add(p + "/" + view + "/" + std::string(inner), *one);
        }
        if (!rows.empty()) return rows;
    }

    // Entities, then a component or field inside one.
    std::string_view entity_part = path, inner;
    for (int depth = 0; depth < 3; ++depth) {
        for (const auto& [p, id] : world.paths()) {
            if (!glob(entity_part, p)) continue;
            Json row = entity_json(id);
            if (inner.empty()) { add(p, std::move(row)); continue; }
            std::string name(inner);
            std::ranges::replace(name, '/', '.');
            if (const auto* c = find_component(std::string_view(name).substr(0, name.find('.')))) name.replace(0, name.find('.') == std::string::npos ? name.size() : name.find('.'), c->type.name);
            if (const Json* v = find_value(row, name)) add(p + "/" + std::string(inner), *v);
        }
        if (!rows.empty()) break;
        const size_t cut = entity_part.rfind('/');
        if (cut == 0 || cut == std::string_view::npos) break;
        entity_part = path.substr(0, cut);
        inner = path.substr(cut + 1);
    }
    return rows;
}

Json Access::query(const Json& args) {
    const std::string where = args.value("where", "");
    std::optional<Filter> filter;
    if (!where.empty()) {
        filter.emplace(where);
        if (!filter->error.empty()) return {{"error", {{"code", "bad_argument"}, {"message", filter->error}}}};
    }
    std::scoped_lock lock(mutex_);  // published values
    Json matches = Json::array();
    for (const auto& p : args["paths"]) {
        const std::string path = p;
        if (!path.starts_with("/")) return {{"error", {{"code", "bad_argument"}, {"message", std::format("'{}' should start with /.", path)}}}};
        bool known = false;
        Json rows = rows_for(path, known);
        if (!known) {
            Error e{"unknown_target", std::format("Nothing is at '{}'. Read '/' for a list of what there is.", path), "paths", world.similar_paths(path), {}, {}};
            return {{"error", e.json()}};
        }
        for (auto& r : rows) if (!filter || filter->match(r["value"])) matches.push_back(std::move(r));
    }
    const size_t from = args.value("cursor", 0u), limit = args.value("limit", 100u);
    Json rows = Json::array();
    for (size_t i = from; i < matches.size() && rows.size() < limit; ++i) {
        Json& m = matches[i];
        if (const auto fields = args.find("fields"); fields != args.end() && !fields->empty()) {
            Json picked = Json::object();
            for (const auto& f : *fields) {
                const Json* v = find_value(m["value"], f);
                picked[f.get<std::string>()] = v ? *v : Json(nullptr);
            }
            m["value"] = std::move(picked);
        }
        rows.push_back(std::move(m));
    }
    Json out = {{"tick", world.tick}, {"rows", std::move(rows)}, {"matches", matches.size()}};
    if (from + limit < matches.size()) out["next_cursor"] = from + limit;
    return out;
}

}  // namespace ssg
