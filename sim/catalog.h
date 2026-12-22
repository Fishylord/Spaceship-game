// Ship types as read from data/ships/<id>/layout.json (3D zones) and ship.json (mass, engines, handling).
// A catalogue depends only on the texts it was made from, so a replay can carry its own.
#pragma once
#include "base/reflect.h"
#include "sim/components.h"

namespace ssg {

struct ZoneBox {  // one 3D block of the hull, in engine axes
    std::string id;
    Vec3 low, high;
    double mass_kg{};
};
struct EngineType {
    std::string id;
    Vec3 pos_m, axis;
    float force_max_n{}, gimbal_deg{}, gimbal_dps{}, reverse_frac{};
    bool thruster{};
};

struct ShipType {
    std::string id, name, file;
    float length_m{}, width_m{}, height_m{};
    float hull_structure{};
    std::vector<ZoneBox> zones;
    double mass_kg{};              // full load; 0 if there is no ship.json
    DVec3 dry_moment;              // sum of mass x position, without fuel
    SymMat3 dry_inertia;           // about the ship's origin, without fuel
    double fuel_kg{}, endurance_s{};
    Vec3 fuel_at, fuel_size;
    std::vector<EngineType> engines;
    std::optional<Handling> handling;  // ships without one cannot be flown yet
    Torquers torquers;
    Json visual, cameras;          // for the renderer
    float radius_m{};              // of a ball around the origin that holds the whole hull
    u64 content_hash{};
    Json json() const;

    Mass mass_with(double fuel_kg_now) const;
};

struct Catalog {
    std::map<std::string, ShipType> ships;
    std::map<std::string, std::string> texts;  // by path below data/, such as ships/tie_ln/ship.json
};

struct CatalogLoad {
    std::shared_ptr<const Catalog> catalog;
    std::vector<std::string> changed;  // ship ids that are new or different
    std::vector<Error> errors;         // one per problem; that ship keeps its old values
};
std::map<std::string, std::string> read_catalog_texts(const fs::path& data_folder);
CatalogLoad build_catalog(std::map<std::string, std::string> texts, const Catalog& previous);
inline CatalogLoad load_catalog(const fs::path& data_folder, const Catalog& previous) { return build_catalog(read_catalog_texts(data_folder), previous); }

float turn_gain(const Handling& h);  // how hard the flight computer chases a turn rate, 1/s: slower than the thrusters

}  // namespace ssg
