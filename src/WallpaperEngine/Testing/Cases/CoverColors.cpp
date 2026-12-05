#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "WallpaperEngine/Media/CoverColors.h"

using Catch::Approx;
using WallpaperEngine::Media::coverColors;

namespace {
struct Area {
    int pixels;
    uint8_t r, g, b, a = 255;
};

/** A one-row image made of the areas, one after another */
std::vector<uint8_t> cover (std::initializer_list<Area> areas) {
    std::vector<uint8_t> image;

    for (const auto& area : areas) {
	for (int index = 0; index < area.pixels; index++) {
	    image.insert (image.end (), { area.r, area.g, area.b, area.a });
	}
    }

    return image;
}

void checkColor (const glm::vec3& color, int r, int g, int b) {
    CHECK (color.r == Approx (r / 255.0f));
    CHECK (color.g == Approx (g / 255.0f));
    CHECK (color.b == Approx (b / 255.0f));
}
} // namespace

TEST_CASE ("A cover's most common colours come first, the text colour comes from the cover when readable") {
    const auto image = cover ({ { 60, 20, 30, 90 }, { 10, 128, 128, 128 }, { 30, 240, 220, 120 } });
    const auto colors = coverColors (image.data (), 100, 1);

    REQUIRE (colors.has_value ());
    checkColor (colors->primary, 20, 30, 90);
    checkColor (colors->secondary, 240, 220, 120);
    checkColor (colors->tertiary, 128, 128, 128);
    // light yellow on navy is easily readable
    checkColor (colors->text, 240, 220, 120);
    checkColor (colors->highContrast, 255, 255, 255);
}

TEST_CASE ("Shades of the primary colour do not count as other colours") {
    const auto image = cover ({ { 50, 200, 40, 40 }, { 30, 215, 50, 50 }, { 20, 20, 20, 200 } });
    const auto colors = coverColors (image.data (), 100, 1);

    REQUIRE (colors.has_value ());
    // both reds share the primary, the blue is the second colour
    CHECK (colors->primary.r > 0.75f);
    checkColor (colors->secondary, 20, 20, 200);
}

TEST_CASE ("The text colour falls back to black or white when no cover colour is readable on the primary") {
    // blue (2.1:1) and white (4.0:1) on red are both below 4.5:1, black reaches 5.3:1
    const auto image = cover ({ { 70, 255, 0, 0 }, { 20, 0, 0, 255 }, { 10, 255, 255, 255 } });
    const auto colors = coverColors (image.data (), 100, 1);

    REQUIRE (colors.has_value ());
    checkColor (colors->primary, 255, 0, 0);
    checkColor (colors->text, 0, 0, 0);
    checkColor (colors->highContrast, 0, 0, 0);
}

TEST_CASE ("A cover of one colour repeats it, see-through pixels do not count") {
    const auto image = cover ({ { 80, 0, 0, 0, 0 }, { 20, 200, 200, 200 } });
    const auto colors = coverColors (image.data (), 100, 1);

    REQUIRE (colors.has_value ());
    checkColor (colors->primary, 200, 200, 200);
    checkColor (colors->secondary, 200, 200, 200);
    checkColor (colors->tertiary, 200, 200, 200);
    checkColor (colors->text, 0, 0, 0);

    const auto clear = cover ({ { 4, 255, 255, 255, 0 } });
    CHECK_FALSE (coverColors (clear.data (), 2, 2).has_value ());
}
