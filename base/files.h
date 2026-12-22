// Project folders, whole-file reads and writes, and the log.
#pragma once
#include "base/base.h"

namespace ssg {

// The folder that holds data/, shaders/ and runs/: --root, or the first parent of the program or working folder that has them.
const fs::path& project_root();
void set_project_root(const fs::path& root);
fs::path runs_dir(std::string_view sub);  // runs/<sub>, created if missing

std::optional<std::string> read_text(const fs::path& path);
bool write_text(const fs::path& path, std::string_view text);  // writes beside the file, then swaps it in
std::string shown_path(const fs::path& path);                  // relative to the project, with forward slashes
bool inside_project(const fs::path& path);
std::string build_id();  // when this program file was linked

enum class LogLevel : u8 { Info, Warn, Error };
void log_open(std::string_view program);  // runs/logs/<program>-<pid>.log; only the newest 20 logs are kept
void log_line(LogLevel level, std::string_view text);
std::vector<std::string> log_tail(size_t lines);

template <class... A>
void log_info(std::format_string<A...> f, A&&... a) { log_line(LogLevel::Info, std::format(f, std::forward<A>(a)...)); }
template <class... A>
void log_warn(std::format_string<A...> f, A&&... a) { log_line(LogLevel::Warn, std::format(f, std::forward<A>(a)...)); }
template <class... A>
void log_error(std::format_string<A...> f, A&&... a) { log_line(LogLevel::Error, std::format(f, std::forward<A>(a)...)); }

}  // namespace ssg
