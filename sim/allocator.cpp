#include "sim/allocator.h"

namespace ssg {
namespace {

using Vec6 = std::array<double, 6>;

// Solves A y = b for a symmetric positive definite A, in place.
void solve(std::array<Vec6, 6>& a, Vec6& b) {
    for (int j = 0; j < 6; ++j) {
        double d = a[j][j];
        for (int k = 0; k < j; ++k) d -= a[j][k] * a[j][k];
        d = std::sqrt(d);
        a[j][j] = d;
        for (int i = j + 1; i < 6; ++i) {
            double s = a[i][j];
            for (int k = 0; k < j; ++k) s -= a[i][k] * a[j][k];
            a[i][j] = s / d;
        }
    }
    for (int i = 0; i < 6; ++i) {
        for (int k = 0; k < i; ++k) b[i] -= a[i][k] * b[k];
        b[i] /= a[i][i];
    }
    for (int i = 5; i >= 0; --i) {
        for (int k = i + 1; k < 6; ++k) b[i] -= a[k][i] * b[k];
        b[i] /= a[i][i];
    }
}

}  // namespace

int allocate(const std::vector<Actuator>& list, const Vec6& wanted, ActiveSet& set, std::vector<double>& u, int max_steps) {
    const size_t n = std::min<size_t>(list.size(), 64);
    const u64 all = n == 64 ? ~u64(0) : (u64(1) << n) - 1;
    set.low &= all;
    set.high &= all & ~set.low;
    for (size_t i = 0; i < n; ++i) {
        const u64 bit = u64(1) << i;
        if (list[i].high - list[i].low < 1e-12) { set.low |= bit; set.high &= ~bit; }
        u[i] = set.low & bit ? list[i].low : set.high & bit ? list[i].high : std::clamp(u[i], list[i].low, list[i].high);
    }
    std::array<double, 64> best{};
    for (int step = 1; step <= max_steps; ++step) {
        // The best answer for the free actuators while the others stay at their limits needs only a 6 x 6 system.
        std::array<Vec6, 6> a{};
        Vec6 y = wanted;
        for (int r = 0; r < 6; ++r) a[r][r] = 1 / (kTrackWeight * kRowWeight[r] * kRowWeight[r]);
        for (size_t i = 0; i < n; ++i) {
            const auto& b = list[i].effect;
            if ((set.low | set.high) >> i & 1) {
                for (int r = 0; r < 6; ++r) y[r] -= b[r] * u[i];
            } else {
                const double d = 1 / (list[i].cost * list[i].cost);
                for (int r = 0; r < 6; ++r) for (int c = 0; c <= r; ++c) a[r][c] += b[r] * d * b[c];
            }
        }
        solve(a, y);

        double part = 1;
        size_t hit = n;
        bool hit_high = false;
        for (size_t i = 0; i < n; ++i) {
            if ((set.low | set.high) >> i & 1) continue;
            double x = 0;
            for (int r = 0; r < 6; ++r) x += list[i].effect[r] * y[r];
            best[i] = x / (list[i].cost * list[i].cost);
            const double move = best[i] - u[i];
            if (best[i] > list[i].high && move > 0) { if (const double t = (list[i].high - u[i]) / move; t < part) { part = t; hit = i; hit_high = true; } }
            else if (best[i] < list[i].low && move < 0) { if (const double t = (list[i].low - u[i]) / move; t < part) { part = t; hit = i; hit_high = false; } }
        }
        for (size_t i = 0; i < n; ++i)
            if (!((set.low | set.high) >> i & 1)) u[i] += (best[i] - u[i]) * part;
        if (hit < n) {
            (hit_high ? set.high : set.low) |= u64(1) << hit;
            u[hit] = hit_high ? list[hit].high : list[hit].low;
            continue;
        }
        // Nothing is over a limit. Release the actuator that most wants to come off its limit, or stop.
        double worst = 1e-9;
        size_t release = n;
        for (size_t i = 0; i < n; ++i) {
            const bool low = set.low >> i & 1, high = set.high >> i & 1;
            if ((!low && !high) || list[i].high - list[i].low < 1e-12) continue;
            double pull = -list[i].cost * list[i].cost * u[i];
            for (int r = 0; r < 6; ++r) pull += list[i].effect[r] * y[r];
            if (high) pull = -pull;
            if (pull > worst) { worst = pull; release = i; }
        }
        if (release == n) return step;
        set.low &= ~(u64(1) << release);
        set.high &= ~(u64(1) << release);
    }
    return max_steps;
}

}  // namespace ssg
