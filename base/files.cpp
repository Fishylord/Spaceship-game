#include "base/files.h"

#include <cstdio>
#include <fstream>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace ssg {
namespace {

fs::path g_root;

bool looks_like_project(const fs::path& p) { return fs::exists(p / "data" / "ships") && fs::exists(p / "shaders"); }

fs::path find_root() {
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    for (fs::path start : {fs::current_path(), fs::path(exe).parent_path()})
        for (fs::path p = start; !p.empty(); p = p.parent_path()) {
            if (looks_like_project(p)) return p;
            if (p == p.parent_path()) break;
        }
    return fs::current_path();
}

struct Log {
    std::mutex mutex;
    std::ofstream file;
    std::deque<std::string> tail;
};
Log& log() {
    static Log l;
    return l;
}

}  // namespace

const fs::path& project_root() {
    if (g_root.empty()) g_root = find_root();
    return g_root;
}
void set_project_root(const fs::path& root) { g_root = fs::weakly_canonical(root); }

fs::path runs_dir(std::string_view sub) {
    fs::path p = project_root() / "runs" / sub;
    fs::create_directories(p);
    return p;
}

std::optional<std::string> read_text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return std::nullopt;
    const std::streamoff size = in.tellg();
    if (size < 0) { in.clear(); return std::string(std::istreambuf_iterator<char>(in), {}); }  // something without a size
    std::string text(size_t(size), '\0');  // in one go: models are over 100 MB
    in.seekg(0);
    in.read(text.data(), size);
    text.resize(size_t(in.gcount()));
    return text;
}

bool write_text(const fs::path& path, std::string_view text) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    fs::path part = path;
    part += ".part";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (!out.write(text.data(), static_cast<std::streamsize>(text.size()))) return false;
    }
    fs::rename(part, path, ec);
    return !ec;
}

std::string shown_path(const fs::path& path) {
    std::error_code ec;
    const fs::path rel = fs::relative(path, project_root(), ec);
    const auto text = (ec || rel.empty() || *rel.begin() == ".." ? path : rel).generic_u8string();
    return std::string(text.begin(), text.end());
}

bool inside_project(const fs::path& path) {
    std::error_code ec;
    const fs::path rel = fs::relative(fs::weakly_canonical(path, ec), fs::weakly_canonical(project_root(), ec), ec);
    return !ec && !rel.empty() && *rel.begin() != "..";
}

std::string build_id() {
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    const auto when = std::chrono::floor<std::chrono::seconds>(std::chrono::clock_cast<std::chrono::system_clock>(fs::last_write_time(exe)));
    return std::format("{}-{:%Y%m%d-%H%M%S}", SSG_PRESET, when);
}

void log_open(std::string_view program) {
    const fs::path folder = runs_dir("logs");
    std::vector<fs::directory_entry> old;
    std::error_code ec;
    for (const auto& f : fs::directory_iterator(folder, ec)) if (f.path().extension() == ".log") old.push_back(f);
    std::ranges::sort(old, std::greater{}, [](const auto& f) { std::error_code e; return f.last_write_time(e); });
    for (size_t i = 19; i < old.size(); ++i) fs::remove(old[i], ec);  // one still in use stays
    std::scoped_lock lock(log().mutex);
    log().file.open(folder / std::format("{}-{}.log", program, GetCurrentProcessId()), std::ios::trunc);
}

void log_line(LogLevel level, std::string_view text) {
    const char* tag = level == LogLevel::Error ? "ERROR" : level == LogLevel::Warn ? "WARN " : "info ";
    std::string line = std::format("{:9.3f} {} {}", seconds_since_start(), tag, text);
    std::scoped_lock lock(log().mutex);
    std::fprintf(stderr, "%s\n", line.c_str());
    if (log().file) (log().file << line << '\n').flush();
    log().tail.push_back(std::move(line));
    if (log().tail.size() > 500) log().tail.pop_front();
}

std::vector<std::string> log_tail(size_t lines) {
    std::scoped_lock lock(log().mutex);
    const size_t from = log().tail.size() > lines ? log().tail.size() - lines : 0;
    return {log().tail.begin() + static_cast<std::ptrdiff_t>(from), log().tail.end()};
}

}  // namespace ssg
