// Ship files are read once for all tests. Reading them again for every world would take most of the time.
#pragma once
#include "base/files.h"
#include "sim/catalog.h"

inline const std::shared_ptr<const ssg::Catalog>& ready_data() {
    static const std::shared_ptr<const ssg::Catalog> data = ssg::load_catalog(ssg::project_root() / "data", ssg::Catalog{}).catalog;
    return data;
}
