#include "sim/catalog.h"
#include "base/files.h"

namespace ssg {

Json ShipType::json() const {
    return {{"id", id}, {"name", name}, {"length_m", length_m}, {"width_m", width_m}, {"height_m", height_m},
            {"hull_structure", hull_structure}, {"zones", zones}, {"file", file}};
}

static Result read_ship(const fs::path& file, const std::string& text) {
    const std::string shown = shown_path(file);
    Json j;
    try {
        j = Json::parse(text, nullptr, true, true);
    } catch (const nlohmann::json::parse_error& e) {
        const size_t at = std::min(e.byte, text.size());
        const auto line = 1 + std::count(text.begin(), text.begin() + std::ptrdiff_t(at), '\n');
        Result r = fail("bad_data", std::format("{}:{}: not valid JSON.", shown, line));
        r.error->detail = {{"file", shown}, {"line", line}, {"reason", e.what()}};
        return r;
    }
    auto bad = [&](const char* field, const char* expected) {
        Result r = fail("bad_data", std::format("{}: '{}' should be {}.", shown, field, expected), field);
        r.error->detail = {{"file", shown}};
        return r;
    };
    if (!j.is_object() || !j.contains("id") || !j["id"].is_string()) return bad("id", "text");
    if (j["id"] != file.parent_path().filename().string()) return bad("id", "the same as its folder name");
    if (!j.contains("name") || !j["name"].is_string()) return bad("name", "text");
    if (!j.contains("dimensions") || !j["dimensions"].is_object()) return bad("dimensions", "an object");
    for (const char* key : {"length_m", "width_m", "height_m"})
        if (!j["dimensions"].contains(key) || !j["dimensions"][key].is_number() || j["dimensions"][key].get<double>() <= 0) return bad(key, "a number above 0");
    if (!j.contains("hull_structure") || !j["hull_structure"].is_number() || j["hull_structure"].get<double>() <= 0) return bad("hull_structure", "a number above 0");
    if (!j.contains("zones") || !j["zones"].is_array() || j["zones"].empty()) return bad("zones", "a list with at least one zone");
    return ok(std::move(j));
}

CatalogLoad load_catalog(const fs::path& data_folder, const Catalog& previous) {
    auto next = std::make_shared<Catalog>();
    CatalogLoad out;
    std::vector<fs::path> files;
    std::error_code ec;
    for (const auto& dir : fs::directory_iterator(data_folder / "ships", ec))
        if (fs::exists(dir.path() / "layout.json")) files.push_back(dir.path() / "layout.json");
    std::ranges::sort(files);
    for (const auto& file : files) {
        const std::string id = file.parent_path().filename().string();
        const std::string text = read_text(file).value_or("");
        Result r = read_ship(file, text);
        const auto old = previous.ships.find(id);
        if (!r) {
            out.errors.push_back(*r.error);
            if (old != previous.ships.end()) next->ships.insert(*old);
            continue;
        }
        const Json& j = r.value;
        ShipType t{id, j["name"], shown_path(file), j["dimensions"]["length_m"], j["dimensions"]["width_m"], j["dimensions"]["height_m"], j["hull_structure"]};
        for (const auto& z : j["zones"]) t.zones += z.contains("mirror") ? 2 : 1;
        t.content_hash = hash_bytes(text.data(), text.size());
        if (old == previous.ships.end() || old->second.content_hash != t.content_hash) out.changed.push_back(id);
        next->ships.emplace(id, std::move(t));
    }
    out.catalog = std::move(next);
    return out;
}

}  // namespace ssg
