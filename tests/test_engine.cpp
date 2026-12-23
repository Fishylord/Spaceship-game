// Parts of the graphics engine that can be checked without a graphics card. The rest is in tools/test_graphics.py.
#include <doctest/doctest.h>

#include "base/files.h"
#include "engine/graph.h"
#include "engine/image.h"
#include "tests/shared.h"

using namespace ssg;

TEST_CASE("the render graph skips passes nobody needs") {
    // 0 screen (outside), 1 depth, 2 bloom, 3 unused debug view
    const std::vector<Graph::Pass> passes = {
        {"depth", {}, {1}, {}, false}, {"debug", {1}, {3}, {}, false}, {"bloom", {1}, {2}, {}, false}, {"scene", {1, 2}, {0}, {}, false}, {"late", {0}, {2}, {}, false}, {"count", {}, {}, {}, true}};
    CHECK(Graph::needed(passes, {true, false, false, false}) == std::vector<bool>{true, false, true, true, false, true});
}

TEST_CASE("pictures are saved as PNG and measured") {
    Image half{64, 32, std::vector<u8>(64 * 32 * 4, 255)};
    for (size_t i = 0; i < half.rgba.size() / 2; ++i) half.rgba[i] = i % 4 == 3 ? u8(255) : u8(0);
    const Json s = image_stats(half);
    CHECK(s["black_frac"] == 0.5);
    CHECK(s["clipped_frac"] == 0.5);
    CHECK(s["brightness_mean"].get<double>() == doctest::Approx(0.5));
    const fs::path file = own_temp() / "ssg_png_test.png";
    REQUIRE(save_png(file, half));
    CHECK(read_text(file)->substr(1, 3) == "PNG");
    fs::remove(file);
}
