// What several test files need.
#pragma once
#include "base/files.h"
#include "sim/catalog.h"

// Ship files are read once for all tests. Reading them again for every world would take most of the time.
inline const std::shared_ptr<const ssg::Catalog>& ready_data() {
    static const std::shared_ptr<const ssg::Catalog> data = ssg::load_catalog(ssg::project_root() / "data", ssg::Catalog{}).catalog;
    return data;
}

// A folder for files that a test writes. Each run has its own, so that two runs at the same time do not disturb each other.
inline const ssg::fs::path& own_temp() {
    struct Folder {
        ssg::fs::path path = ssg::fs::temp_directory_path() / std::format("ssg_tests_{:x}", std::chrono::system_clock::now().time_since_epoch().count() ^ ssg::i64(std::hash<std::thread::id>{}(std::this_thread::get_id())));
        Folder() { ssg::fs::create_directories(path); }
        ~Folder() { std::error_code ignored; ssg::fs::remove_all(path, ignored); }
    };
    static const Folder folder;
    return folder.path;
}
