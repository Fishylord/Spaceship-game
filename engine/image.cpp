#include "engine/image.h"

#include <cstdio>
#include <png.h>

namespace ssg {

bool save_png(const fs::path& path, const Image& image) {
    png_image p{};
    p.version = PNG_IMAGE_VERSION;
    p.width = image.width;
    p.height = image.height;
    p.format = PNG_FORMAT_RGBA;
    p.flags = PNG_IMAGE_FLAG_FAST;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"wb") || !f) return false;
    const bool ok = png_image_write_to_stdio(&p, f, 0, image.rgba.data(), 0, nullptr) != 0;
    return std::fclose(f) == 0 && ok;
}

Json image_stats(const Image& image) {
    std::array<u64, 256> bins{};
    std::array<u64, 3> sum{};
    const size_t n = image.rgba.size() / 4;
    size_t black = 0, clipped = 0;
    for (size_t i = 0; i < n; ++i) {
        const u8* p = &image.rgba[i * 4];
        for (int c = 0; c < 3; ++c) sum[size_t(c)] += p[c];
        ++bins[size_t((p[0] * 54 + p[1] * 183 + p[2] * 19) >> 8)];
        black += p[0] + p[1] + p[2] == 0;
        clipped += p[0] == 255 || p[1] == 255 || p[2] == 255;
    }
    if (!n) return nullptr;
    auto at = [&](double q) { u64 want = u64(q * double(n)), got = 0; for (int i = 0; i < 256; ++i) if ((got += bins[size_t(i)]) > want) return i; return 255; };
    auto round = [](double v) { return std::round(v * 1e4) / 1e4; };
    double mean = 0;
    for (int i = 0; i < 256; ++i) mean += double(bins[size_t(i)]) * i;
    return {{"brightness_mean", round(mean / double(n) / 255)}, {"brightness_p01", round(at(0.01) / 255.0)}, {"brightness_p99", round(at(0.99) / 255.0)},
            {"black_frac", round(double(black) / double(n))}, {"clipped_frac", round(double(clipped) / double(n))},
            {"mean_colour", {round(double(sum[0]) / double(n) / 255), round(double(sum[1]) / double(n) / 255), round(double(sum[2]) / double(n) / 255)}}};
}

}  // namespace ssg
