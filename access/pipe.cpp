#include "access/pipe.h"
#include "base/files.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <sddl.h>

namespace ssg {
namespace {

constexpr size_t kMaxMessage = 16 * 1024 * 1024;

// Full access for the user running the game, and nobody else.
std::string only_me() {
    HANDLE token{};
    OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token);
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    std::vector<std::byte> buffer(size);
    GetTokenInformation(token, TokenUser, buffer.data(), size, &size);
    CloseHandle(token);
    LPSTR sid{};
    ConvertSidToStringSidA(reinterpret_cast<TOKEN_USER*>(buffer.data())->User.Sid, &sid);
    std::string sddl = std::format("D:P(A;;GA;;;{})", sid);
    LocalFree(sid);
    return sddl;
}

bool write_all(HANDLE pipe, std::string_view text) {
    while (!text.empty()) {
        DWORD done = 0;
        if (!WriteFile(pipe, text.data(), DWORD(std::min<size_t>(text.size(), 1 << 20)), &done, nullptr)) return false;
        text.remove_prefix(done);
    }
    return true;
}

}  // namespace

PipeServer::PipeServer(Access& access, InstanceInfo info, std::function<void()> on_shutdown)
    : access_(access), info_(std::move(info)), on_shutdown_(std::move(on_shutdown)) {
    const DWORD pid = GetCurrentProcessId();
    name_ = std::format(R"(\\.\pipe\ssg-{})", pid);
    // The first pipe must exist before anyone is told about it.
    security_ = std::make_unique<Security>();
    next_ = open_pipe(true);
    if (next_ == INVALID_HANDLE_VALUE) throw std::runtime_error(std::format("cannot open {} (Windows error {})", name_, GetLastError()));
    file_ = runs_dir("instances") / std::format("{}.json", pid);
    write_text(file_, Json{{"pid", pid}, {"pipe", name_}, {"mode", info_.mode}, {"build_id", info_.build_id}, {"preset", info_.preset}}.dump());
    access_.provide("/engine/build", [this](std::string_view) { return Json{{"build_id", info_.build_id}, {"preset", info_.preset}, {"mode", info_.mode}}; });
    listener_ = std::thread([this] { listen(); });
}

PipeServer::~PipeServer() {
    quit_ = true;
    // Wake the listener by connecting to our own pipe, and free any client thread stuck in a read.
    const HANDLE poke = CreateFileA(name_.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (poke != INVALID_HANDLE_VALUE) CloseHandle(poke);
    listener_.join();
    for (auto& t : clients_) {
        while (WaitForSingleObject(t.native_handle(), 20) == WAIT_TIMEOUT) CancelSynchronousIo(t.native_handle());
        t.join();
    }
    std::error_code ec;
    fs::remove(file_, ec);
}

struct PipeServer::Security {
    SECURITY_ATTRIBUTES attributes{sizeof attributes, nullptr, FALSE};
    Security() { ConvertStringSecurityDescriptorToSecurityDescriptorA(only_me().c_str(), SDDL_REVISION_1, &attributes.lpSecurityDescriptor, nullptr); }
    ~Security() { LocalFree(attributes.lpSecurityDescriptor); }
};

void* PipeServer::open_pipe(bool first) {
    return CreateNamedPipeA(name_.c_str(), PIPE_ACCESS_DUPLEX | (first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
                            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, PIPE_UNLIMITED_INSTANCES, 1 << 16, 1 << 16, 0, &security_->attributes);
}

void PipeServer::listen() {
    while (!quit_) {
        const HANDLE pipe = next_;
        const bool connected = ConnectNamedPipe(pipe, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED;
        if (quit_) { CloseHandle(pipe); return; }
        next_ = open_pipe(false);  // before serving this one, so the next client never finds the door shut
        if (connected) {
            std::scoped_lock lock(mutex_);
            for (size_t i = 0; i < clients_.size();) {  // forget clients that have left
                if (WaitForSingleObject(clients_[i].native_handle(), 0) == WAIT_OBJECT_0) { clients_[i].join(); clients_.erase(clients_.begin() + std::ptrdiff_t(i)); }
                else ++i;
            }
            clients_.emplace_back([this, pipe] { serve(pipe); });
        } else CloseHandle(pipe);
        if (next_ == INVALID_HANDLE_VALUE) { log_error("cannot open {} again (Windows error {})", name_, GetLastError()); return; }
    }
}

void PipeServer::serve(void* pipe) {
    std::string pending;
    std::array<char, 1 << 16> chunk;
    while (!quit_) {
        DWORD got = 0;
        if (!ReadFile(pipe, chunk.data(), DWORD(chunk.size()), &got, nullptr) || !got) break;
        pending.append(chunk.data(), got);
        if (pending.size() > kMaxMessage) break;
        for (size_t end; (end = pending.find('\n')) != std::string::npos;) {
            const Json message = Json::parse(pending.substr(0, end), nullptr, false);
            pending.erase(0, end + 1);
            Json reply = {{"id", message.is_object() ? message.value("id", Json()) : Json()}};
            if (!message.is_object() || !message.contains("method") || !message["method"].is_string()) reply["error"] = "Each line should be {\"id\":1,\"method\":\"run\",\"params\":{}}.";
            else {
                try {
                    reply["result"] = handle(message);
                } catch (const std::exception& e) {
                    reply["error"] = e.what();
                }
            }
            if (!write_all(pipe, reply.dump(-1, ' ', false, Json::error_handler_t::replace) + "\n")) { quit_ ? void() : log_warn("a client left before its reply was sent"); break; }
        }
    }
    FlushFileBuffers(pipe);
    DisconnectNamedPipe(pipe);
    CloseHandle(pipe);
}

Json PipeServer::handle(const Json& message) {
    const std::string method = message["method"];
    const Json params = message.value("params", Json::object());
    if (method == "hello") return {{"pid", GetCurrentProcessId()}, {"mode", info_.mode}, {"build_id", info_.build_id}, {"preset", info_.preset}, {"commands", access_.commands.all().size()}};
    if (method == "run") {
        // Several edits become one all-or-nothing batch. A mixed list runs in order and stops at the first failure.
        const Json list = params.value("commands", Json::array());
        const bool dry = params.value("dry_run", false);
        if (!list.is_array() || list.empty()) return {{"ok", false}, {"error", {{"code", "bad_argument"}, {"message", "'commands' should be a list of {cmd, args}."}}}};
        const bool all_edits = std::ranges::all_of(list, [&](const Json& c) {
            const auto* d = c.is_object() && c.contains("cmd") && c["cmd"].is_string() ? access_.commands.find(c["cmd"].get<std::string>()) : nullptr;
            return d && d->kind == CommandKind::Edit && !d->history && d->name != "cmd.batch" && !c.contains("at_tick");
        });
        if (list.size() > 1 && all_edits) return access_.call({{"cmd", "cmd.batch"}, {"args", {{"items", list}}}, {"dry_run", dry}}, Caller::Agent);
        Json results = Json::array();
        for (Json c : list) {
            if (c.is_object() && dry) c["dry_run"] = true;
            results.push_back(access_.call(std::move(c), Caller::Agent));
            if (!results.back().value("ok", false)) break;
        }
        if (list.size() == 1) return results[0];
        const bool good = results.size() == list.size() && results.back().value("ok", false);
        Json out = {{"ok", good}, {"results", results}};
        if (!good && results.size() < list.size()) out["not_run"] = list.size() - results.size();
        return out;
    }
    if (method == "log") return {{"lines", log_tail(params.value("lines", 50u))}};
    if (method == "shutdown") {
        std::string snapshot;
        if (params.contains("snapshot")) {
            const Json saved = access_.call({{"cmd", "sim.snapshot"}, {"args", {{"label", params["snapshot"]}}}}, Caller::Agent);
            if (!saved.value("ok", false)) return saved;
            snapshot = saved["result"]["file"];
        }
        on_shutdown_();
        return {{"ok", true}, {"snapshot", snapshot}};
    }
    throw std::runtime_error("Unknown method '" + method + "'. There are hello, run, log and shutdown.");
}

}  // namespace ssg
