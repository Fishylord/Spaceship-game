// Tells us which files changed in a folder tree. Changes are collected for 100 ms, since editors save in several steps.
#pragma once
#include "base/base.h"

namespace ssg {

class FileWatcher {
public:
    FileWatcher(fs::path folder, std::function<void(const std::vector<fs::path>&)> on_change);  // called on the watcher's own thread
    ~FileWatcher();
    FileWatcher(const FileWatcher&) = delete;

private:
    void run();
    fs::path folder_;
    std::function<void(const std::vector<fs::path>&)> on_change_;
    void* dir_{};
    void* stop_{};
    std::thread thread_;
};

}  // namespace ssg
