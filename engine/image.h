// Saving pictures, and simple numbers about them.
#pragma once
#include "base/base.h"

namespace ssg {

struct Image {
    u32 width{}, height{};
    std::vector<u8> rgba;  // 4 bytes a pixel, rows from the top
};
bool save_png(const fs::path& path, const Image& image);
Json image_stats(const Image& image);  // brightness, black and clipped shares, mean colour

}  // namespace ssg
