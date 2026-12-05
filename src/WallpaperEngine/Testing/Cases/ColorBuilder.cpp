#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "WallpaperEngine/Data/Builders/ColorBuilder.h"

using Catch::Approx;
using WallpaperEngine::Data::Builders::ColorBuilder;
using WallpaperEngine::Data::Model::Color;

namespace {
void checkColor (const Color& color, float r, float g, float b, float a) {
    CHECK (color.r == Approx (r));
    CHECK (color.g == Approx (g));
    CHECK (color.b == Approx (b));
    CHECK (color.a == Approx (a));
}
} // namespace

TEST_CASE ("Whole-number colours up to 1 are fractions") {
    // Wallpaper Engine writes white as "1 1 1"; read as 0-255 it turned nearly black
    checkColor (ColorBuilder::parse ("1 1 1"), 1.0f, 1.0f, 1.0f, 1.0f);
    checkColor (ColorBuilder::parse ("1 0 0"), 1.0f, 0.0f, 0.0f, 1.0f);
    checkColor (ColorBuilder::parse ("0 0 0", 0.5f), 0.0f, 0.0f, 0.0f, 0.5f);
    checkColor (ColorBuilder::parse ("0 1 0 1"), 0.0f, 1.0f, 0.0f, 1.0f);
}

TEST_CASE ("Whole-number colours with a component above 1 are 0-255") {
    checkColor (ColorBuilder::parse ("255 128 0"), 1.0f, 128 / 255.0f, 0.0f, 1.0f);
    checkColor (ColorBuilder::parse ("255,128,0"), 1.0f, 128 / 255.0f, 0.0f, 1.0f);
    checkColor (ColorBuilder::parse ("0 0 0 128"), 0.0f, 0.0f, 0.0f, 128 / 255.0f);
}

TEST_CASE ("Fractional colours keep their values") {
    checkColor (ColorBuilder::parse ("0.5 0.25 1", 0.75f), 0.5f, 0.25f, 1.0f, 0.75f);
    checkColor (ColorBuilder::parse ("0.5 0.25 1 0.5"), 0.5f, 0.25f, 1.0f, 0.5f);
}

TEST_CASE ("Hex colours are RGB with an optional alpha") {
    checkColor (ColorBuilder::parse ("#ff8000"), 1.0f, 128 / 255.0f, 0.0f, 1.0f);
    checkColor (ColorBuilder::parse ("#ff800080"), 1.0f, 128 / 255.0f, 0.0f, 128 / 255.0f);
    checkColor (ColorBuilder::parse ("#f80"), 1.0f, 136 / 255.0f, 0.0f, 1.0f);
    checkColor (ColorBuilder::parse ("#f808"), 1.0f, 136 / 255.0f, 0.0f, 136 / 255.0f);
}
