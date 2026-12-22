// Small things every other file uses: integer names, vectors, rotations, results and JSON.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <format>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

namespace ssg {

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using i32 = int32_t;
using i64 = int64_t;

namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

// Engine axes: +X right, +Y up, -Z forward. One unit is one metre.
template <class T>
struct Vec3T {
    T x{}, y{}, z{};
    friend Vec3T operator+(Vec3T a, Vec3T b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    friend Vec3T operator-(Vec3T a, Vec3T b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    friend Vec3T operator*(Vec3T a, T s) { return {a.x * s, a.y * s, a.z * s}; }
    friend bool operator==(const Vec3T&, const Vec3T&) = default;
};
using Vec3 = Vec3T<float>;
using DVec3 = Vec3T<double>;

template <class T> T dot(Vec3T<T> a, Vec3T<T> b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
template <class T> T length(Vec3T<T> a) { return std::sqrt(dot(a, a)); }
template <class T> Vec3T<T> cross(Vec3T<T> a, Vec3T<T> b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

struct Quat {
    float x{}, y{}, z{}, w{1};
    friend bool operator==(const Quat&, const Quat&) = default;
};
inline Quat operator*(Quat a, Quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Quat normalized(Quat q) {
    const float n = 1.0f / std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x * n, q.y * n, q.z * n, q.w * n};
}
inline Vec3 rotate(Quat q, Vec3 v) {
    const Vec3 u{q.x, q.y, q.z};
    const Vec3 t = cross(u, v) * 2.0f;
    return v + t * q.w + cross(u, t);
}
inline Quat axis_angle(Vec3 axis, float rad) {
    const float s = std::sin(rad * 0.5f);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(rad * 0.5f)};
}

constexpr float kRadPerDeg = 3.14159265358979323846f / 180.0f;

// Yaw is positive to the right, pitch up, roll to the right. Applied in that order.
inline Quat from_yaw_pitch_roll(float yaw_deg, float pitch_deg, float roll_deg) {
    return normalized(axis_angle({0, 1, 0}, -yaw_deg * kRadPerDeg) * axis_angle({1, 0, 0}, pitch_deg * kRadPerDeg) *
                      axis_angle({0, 0, 1}, -roll_deg * kRadPerDeg));
}

inline bool has_text(std::string_view text, std::string_view part) { return text.find(part) != std::string_view::npos; }

inline double seconds_since_start() {
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace ssg
