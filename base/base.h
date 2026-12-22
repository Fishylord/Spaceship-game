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
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

namespace ssg {

using u8 = uint8_t;
using i8 = std::int8_t;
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

template <class T>
struct QuatT {
    T x{}, y{}, z{}, w{1};
    friend bool operator==(const QuatT&, const QuatT&) = default;
};
using Quat = QuatT<float>;
using DQuat = QuatT<double>;

template <class T> QuatT<T> operator*(QuatT<T> a, QuatT<T> b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
template <class T> QuatT<T> normalized(QuatT<T> q) {
    const T n = T(1) / std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x * n, q.y * n, q.z * n, q.w * n};
}
template <class T> QuatT<T> conjugate(QuatT<T> q) { return {-q.x, -q.y, -q.z, q.w}; }
template <class T> Vec3T<T> rotate(QuatT<T> q, Vec3T<std::type_identity_t<T>> v) {
    const Vec3T<T> u{q.x, q.y, q.z};
    const Vec3T<T> t = cross(u, v) * T(2);
    return v + t * q.w + cross(u, t);
}
inline Quat axis_angle(Vec3 axis, float rad) {
    const float s = std::sin(rad * 0.5f);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(rad * 0.5f)};
}
inline DQuat rotation(DVec3 v) {  // turn about v by its length, in radians
    const double angle = length(v);
    if (angle < 1e-12) return normalized(DQuat{v.x * 0.5, v.y * 0.5, v.z * 0.5, 1});
    const double s = std::sin(angle * 0.5) / angle;
    return {v.x * s, v.y * s, v.z * s, std::cos(angle * 0.5)};
}

inline Vec3 to_float(DVec3 v) { return {float(v.x), float(v.y), float(v.z)}; }
inline DVec3 to_double(Vec3 v) { return {v.x, v.y, v.z}; }
inline Quat to_float(DQuat q) { return {float(q.x), float(q.y), float(q.z), float(q.w)}; }
inline DQuat to_double(Quat q) { return {q.x, q.y, q.z, q.w}; }
template <class T> Vec3T<T> normalized(Vec3T<T> v) { return v * (T(1) / length(v)); }
inline Quat slerp(Quat a, Quat b, float t) {  // short steps only, so a straight blend is close enough
    const float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w, s = d < 0 ? -t : t, r = 1 - t;
    return normalized(Quat{a.x * r + b.x * s, a.y * r + b.y * s, a.z * r + b.z * s, a.w * r + b.w * s});
}

struct SymMat3 {  // inertia: xx yy zz on the diagonal, xy xz yz beside it
    double xx{}, yy{}, zz{}, xy{}, xz{}, yz{};
    friend DVec3 operator*(const SymMat3& m, DVec3 v) { return {m.xx * v.x + m.xy * v.y + m.xz * v.z, m.xy * v.x + m.yy * v.y + m.yz * v.z, m.xz * v.x + m.yz * v.y + m.zz * v.z}; }
    friend SymMat3 operator+(const SymMat3& a, const SymMat3& b) { return {a.xx + b.xx, a.yy + b.yy, a.zz + b.zz, a.xy + b.xy, a.xz + b.xz, a.yz + b.yz}; }
    friend SymMat3 operator-(const SymMat3& a, const SymMat3& b) { return {a.xx - b.xx, a.yy - b.yy, a.zz - b.zz, a.xy - b.xy, a.xz - b.xz, a.yz - b.yz}; }
    static SymMat3 point(double m, DVec3 r) { return {m * (r.y * r.y + r.z * r.z), m * (r.x * r.x + r.z * r.z), m * (r.x * r.x + r.y * r.y), -m * r.x * r.y, -m * r.x * r.z, -m * r.y * r.z}; }
    static SymMat3 box(double m, DVec3 size) { return {m / 12 * (size.y * size.y + size.z * size.z), m / 12 * (size.x * size.x + size.z * size.z), m / 12 * (size.x * size.x + size.y * size.y)}; }
    SymMat3 inverse() const {
        const double a = yy * zz - yz * yz, b = xz * yz - xy * zz, c = xy * yz - xz * yy, d = 1 / (xx * a + xy * b + xz * c);
        return {a * d, (xx * zz - xz * xz) * d, (xx * yy - xy * xy) * d, b * d, c * d, (xy * xz - xx * yz) * d};
    }
};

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
