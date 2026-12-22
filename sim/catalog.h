// Read-only game data loaded from data/. A reload builds a new catalogue and swaps it in between two ticks.
#pragma once
#include "base/reflect.h"

namespace ssg {

struct ShipType {
    std::string id, name, file;
    double length_m{}, width_m{}, height_m{}, hull_structure{};
    u32 zones{};
    u64 content_hash{};
    Json json() const;
};

struct Catalog {
    std::map<std::string, ShipType, std::less<>> ships;
};

struct CatalogLoad {
    std::shared_ptr<const Catalog> catalog;  // broken files keep their previous entry
    std::vector<std::string> changed;        // ids that are new or different
    std::vector<Error> errors;               // file and line for each broken file
};
CatalogLoad load_catalog(const fs::path& data_folder, const Catalog& previous);

}  // namespace ssg
