// The local door for other programs on this PC: one JSON message per line over a named pipe that only this Windows user can open.
#pragma once
#include "access/access.h"

namespace ssg {

struct InstanceInfo {
    std::string mode, build_id, preset;
};

class PipeServer {
public:
    // on_shutdown is called when a client asks the program to end.
    PipeServer(Access& access, InstanceInfo info, std::function<void()> on_shutdown);
    ~PipeServer();
    const std::string& name() const { return name_; }

private:
    struct Security;
    void listen();
    void* open_pipe(bool first);
    void serve(void* pipe);
    Json handle(const Json& message);

    Access& access_;
    InstanceInfo info_;
    std::function<void()> on_shutdown_;
    std::string name_;
    fs::path file_;
    std::atomic<bool> quit_{false};
    std::thread listener_;
    std::mutex mutex_;
    std::vector<std::thread> clients_;
    std::unique_ptr<Security> security_;
    void* next_{};
};

}  // namespace ssg
