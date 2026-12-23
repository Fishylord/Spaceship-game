#include "engine/surfaces.h"

#include <future>

namespace ssg {
namespace {

constexpr int kSize = 1024;

float dice(u32 x, u32 y, u32 seed) {
    u32 h = x * 374761393u + y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xffffff) / float(0xffffff);
}

// Smooth noise that repeats after `nx` by `ny` cells, which cover the whole texture.
float noise(float u, float v, int nx, int ny, u32 seed) {
    const float x = u * float(nx), y = v * float(ny), fx = std::floor(x), fy = std::floor(y);
    float a = x - fx, b = y - fy;
    a = a * a * (3 - 2 * a);
    b = b * b * (3 - 2 * b);
    const int x0 = int(fx) % nx, y0 = int(fy) % ny, x1 = (x0 + 1) % nx, y1 = (y0 + 1) % ny;
    auto at = [&](int i, int k) { return dice(u32(i), u32(k), seed); };
    return std::lerp(std::lerp(at(x0, y0), at(x1, y0), a), std::lerp(at(x0, y1), at(x1, y1), a), b);
}
float layers(float u, float v, int nx, int ny, int count, u32 seed) {
    float sum = 0, size = 0.5f, all = 0;
    for (int i = 0; i < count; ++i, nx *= 2, ny *= 2, size *= 0.5f) { sum += noise(u, v, nx, ny, seed + u32(i)) * size; all += size; }
    return sum / all;
}
float step_up(float from, float to, float x) { const float t = std::clamp((x - from) / (to - from), 0.f, 1.f); return t * t * (3 - 2 * t); }

}  // namespace

nvrhi::TextureHandle make_metal(nvrhi::IDevice* device, nvrhi::ICommandList* cmd) {
    constexpr size_t n = kSize;
    std::vector<float> height(n * n), worn(n * n), grime(n * n);
    auto rows = [&](const std::function<void(int)>& row) {
        std::vector<std::future<void>> parts;
        for (int p = 0; p < 8; ++p) parts.push_back(std::async(std::launch::async, [&, p] { for (int y = p * kSize / 8; y < (p + 1) * kSize / 8; ++y) row(y); }));
        for (auto& f : parts) f.get();
    };
    rows([&](int y) {
        for (int x = 0; x < kSize; ++x) {
            const float u = (float(x) + 0.5f) / kSize, v = (float(y) + 0.5f) / kSize;
            const size_t i = size_t(y) * n + size_t(x);
            const float rolled = noise(u, v, 340, 9, 3) * 0.6f + noise(u, v, 500, 21, 4) * 0.4f;  // fine lines along the way it was rolled
            const float skin = layers(u, v, 48, 48, 3, 11), waves = layers(u, v, 5, 5, 2, 23);     // paint like orange peel, and plates that are not quite flat
            height[i] = rolled * 0.35f + skin * 0.9f + waves * 5;
            const float spots = layers(u, v, 9, 9, 5, 31), fine = layers(u, v, 60, 60, 3, 37);
            worn[i] = step_up(0.60f, 0.70f, spots * 0.72f + fine * 0.28f);
            const float runs = layers(u, v, 46, 4, 3, 41), clouds = layers(u, v, 4, 4, 5, 47);
            grime[i] = std::clamp((clouds - 0.25f) * 1.1f + (runs - 0.5f) * 0.7f, 0.f, 1.f);
        }
    });
    // Scratches: most follow the plate, some cross it. They wrap round at the borders.
    for (u32 k = 0; k < 620; ++k) {
        const float long_ = 12 + 230 * std::pow(dice(k, 1, 61), 3.f), turn = (dice(k, 2, 61) < 0.7f ? 1.57f + (dice(k, 3, 61) - 0.5f) * 0.5f : dice(k, 3, 61) * 6.28f), deep = 0.25f + 0.75f * dice(k, 4, 61), bend = (dice(k, 7, 61) - 0.5f) * 0.004f;
        float x = dice(k, 5, 61) * kSize, y = dice(k, 6, 61) * kSize, a = turn;
        for (float s = 0; s < long_; s += 0.7f, a += bend) {
            x += std::cos(a) * 0.7f;
            y += std::sin(a) * 0.7f;
            const float fade = std::min(1.f, 4 * std::min(s, long_ - s) / long_);
            const size_t i = size_t(int(std::floor(y)) & (kSize - 1)) * n + size_t(int(std::floor(x)) & (kSize - 1));
            height[i] -= 0.10f * deep * fade;
            worn[i] = std::max(worn[i], deep * fade * 0.9f);
        }
    }
    for (u32 k = 0; k < 90; ++k) {  // dings
        const int cx = int(dice(k, 1, 71) * kSize), cy = int(dice(k, 2, 71) * kSize), r = 4 + int(14 * std::pow(dice(k, 3, 71), 2.f));
        const float deep = float(r) * 0.045f * (0.5f + dice(k, 4, 71));
        for (int y = -r; y <= r; ++y) for (int x = -r; x <= r; ++x) {
            const float d = std::hypot(float(x), float(y)) / float(r);
            if (d < 1) height[size_t((cy + y) & (kSize - 1)) * n + size_t((cx + x) & (kSize - 1))] -= deep * (1 - d * d) * (1 - d * d);
        }
    }

    std::vector<std::array<float, 4>> now(n * n);
    rows([&](int y) {
        for (int x = 0; x < kSize; ++x) {
            auto at = [&](int i, int k) { return height[size_t((y + k) & (kSize - 1)) * n + size_t((x + i) & (kSize - 1))]; };
            const size_t i = size_t(y) * n + size_t(x);
            now[i] = {std::clamp((at(-1, 0) - at(1, 0)) * 1.4f, -1.f, 1.f), std::clamp((at(0, -1) - at(0, 1)) * 1.4f, -1.f, 1.f), worn[i], grime[i]};
        }
    });

    u32 sizes = 1;
    while (kSize >> sizes) ++sizes;
    const nvrhi::TextureHandle out = device->createTexture(nvrhi::TextureDesc().setWidth(kSize).setHeight(kSize).setMipLevels(sizes).setFormat(nvrhi::Format::RGBA8_UNORM).setDebugName("metal").setInitialState(nvrhi::ResourceStates::ShaderResource).setKeepInitialState(true));
    size_t w = n;
    for (u32 level = 0; level < sizes; ++level) {
        std::vector<u8> bytes(w * w * 4);
        for (size_t i = 0; i < w * w; ++i) for (size_t c = 0; c < 4; ++c) bytes[i * 4 + c] = u8(std::clamp(c < 2 ? 0.5f + 0.5f * now[i][c] : now[i][c], 0.f, 1.f) * 255 + 0.5f);
        cmd->writeTexture(out, 0, level, bytes.data(), w * 4);
        if (w == 1) break;
        std::vector<std::array<float, 4>> next(w * w / 4);
        for (size_t y = 0; y < w / 2; ++y) for (size_t x = 0; x < w / 2; ++x) for (size_t c = 0; c < 4; ++c)
            next[y * (w / 2) + x][c] = (now[y * 2 * w + x * 2][c] + now[y * 2 * w + x * 2 + 1][c] + now[(y * 2 + 1) * w + x * 2][c] + now[(y * 2 + 1) * w + x * 2 + 1][c]) * 0.25f;
        now = std::move(next);
        w /= 2;
    }
    return out;
}

}  // namespace ssg
