#include "base/watch.h"
#include "base/files.h"

#include <set>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace ssg {

FileWatcher::FileWatcher(fs::path folder, std::function<void(const std::vector<fs::path>&)> on_change)
    : folder_(std::move(folder)), on_change_(std::move(on_change)) {
    dir_ = CreateFileW(folder_.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                       OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
    if (dir_ == INVALID_HANDLE_VALUE) {
        log_warn("cannot watch {} for changes", shown_path(folder_));
        return;
    }
    stop_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    thread_ = std::thread([this] { run(); });
}

FileWatcher::~FileWatcher() {
    if (thread_.joinable()) {
        SetEvent(stop_);
        thread_.join();
        CloseHandle(stop_);
    }
    if (dir_ != INVALID_HANDLE_VALUE) CloseHandle(dir_);
}

void FileWatcher::run() {
    alignas(DWORD) std::array<std::byte, 64 * 1024> buffer;
    OVERLAPPED io{};
    io.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    const HANDLE handles[2] = {stop_, io.hEvent};
    const DWORD what = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE;
    std::set<fs::path> changed;
    bool reading = false;
    for (;;) {
        if (!reading) {
            ResetEvent(io.hEvent);
            reading = ReadDirectoryChangesW(dir_, buffer.data(), DWORD(buffer.size()), TRUE, what, nullptr, &io, nullptr);
            if (!reading) break;
        }
        const DWORD got = WaitForMultipleObjects(2, handles, FALSE, changed.empty() ? INFINITE : 100);
        if (got == WAIT_OBJECT_0) break;
        if (got == WAIT_TIMEOUT) {
            on_change_({changed.begin(), changed.end()});
            changed.clear();
            continue;
        }
        DWORD bytes = 0;
        reading = false;
        if (!GetOverlappedResult(dir_, &io, &bytes, FALSE)) continue;
        for (DWORD at = 0; bytes;) {
            const auto* info = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(buffer.data() + at);
            fs::path p = folder_ / std::wstring_view(info->FileName, info->FileNameLength / sizeof(wchar_t));
            if (p.extension() != ".part" && info->Action != FILE_ACTION_REMOVED && info->Action != FILE_ACTION_RENAMED_OLD_NAME)
                changed.insert(std::move(p));
            if (!info->NextEntryOffset) break;
            at += info->NextEntryOffset;
        }
    }
    if (reading) {
        CancelIo(dir_);
        DWORD bytes;
        GetOverlappedResult(dir_, &io, &bytes, TRUE);
    }
    CloseHandle(io.hEvent);
}

}  // namespace ssg
