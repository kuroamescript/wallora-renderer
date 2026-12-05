#include "CoverColors.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <string>
#include <vector>

#include <glm/geometric.hpp>

#include "WallpaperEngine/Data/Utils/ScopeGuard.h"
#include "stb_image.h"

namespace WallpaperEngine::Media {
namespace {
    /** Colours closer than this (in normalized RGB) count as shades of one colour */
    constexpr float kDistinct = 0.25f;
    /** WCAG AA for normal text, so the text colour stays readable at any size */
    constexpr float kReadable = 4.5f;

    /** WCAG relative luminance of a normalized sRGB colour */
    float luminance (const glm::vec3& color) {
	const auto linear = [] (float channel) {
	    return channel <= 0.03928f ? channel / 12.92f : std::pow ((channel + 0.055f) / 1.055f, 2.4f);
	};

	return 0.2126f * linear (color.r) + 0.7152f * linear (color.g) + 0.0722f * linear (color.b);
    }

    float contrast (const glm::vec3& first, const glm::vec3& second) {
	const float one = luminance (first);
	const float other = luminance (second);

	return (std::max (one, other) + 0.05f) / (std::min (one, other) + 0.05f);
    }
} // namespace

std::optional<CoverColors> coverColors (const uint8_t* rgba, int width, int height) {
    struct Bucket {
	int count = 0;
	glm::vec3 sum = glm::vec3 (0.0f);
    };

    // shortcut: a coarse histogram (8 levels per channel), a gradient spread over two buckets can lose to a smaller
    // flat area; move to median cut if covers come out with the wrong primary colour
    std::array<Bucket, 512> buckets = {};
    // a few thousand pixels tell the colours as well as all of them
    const int step = std::max (1, static_cast<int> (std::sqrt (static_cast<float> (width) * height / 4096.0f)));

    for (int y = 0; y < height; y += step) {
	for (int x = 0; x < width; x += step) {
	    const uint8_t* pixel = rgba + (static_cast<size_t> (y) * width + x) * 4;

	    // see-through parts are not part of the cover
	    if (pixel[3] < 128) {
		continue;
	    }

	    auto& bucket = buckets[(pixel[0] >> 5) << 6 | (pixel[1] >> 5) << 3 | pixel[2] >> 5];

	    bucket.count++;
	    bucket.sum += glm::vec3 (pixel[0], pixel[1], pixel[2]) / 255.0f;
	}
    }

    std::vector<const Bucket*> common;

    for (const auto& bucket : buckets) {
	if (bucket.count > 0) {
	    common.push_back (&bucket);
	}
    }

    if (common.empty ()) {
	return std::nullopt;
    }

    std::ranges::stable_sort (common, std::greater {}, &Bucket::count);

    std::vector<glm::vec3> picked;

    for (const auto* bucket : common) {
	const glm::vec3 color = bucket->sum / static_cast<float> (bucket->count);

	if (std::ranges::all_of (picked, [&color] (const glm::vec3& other) {
		return glm::distance (color, other) > kDistinct;
	    })) {
	    picked.push_back (color);
	}

	if (picked.size () == 3) {
	    break;
	}
    }

    // a cover of one or two colours repeats its last one
    picked.resize (3, picked.back ());

    const glm::vec3 black (0.0f);
    const glm::vec3 white (1.0f);
    const glm::vec3 highContrast = contrast (picked[0], black) > contrast (picked[0], white) ? black : white;
    glm::vec3 text = highContrast;

    for (const auto& candidate : { picked[1], picked[2] }) {
	if (contrast (picked[0], candidate) >= kReadable) {
	    text = candidate;
	    break;
	}
    }

    return CoverColors {
	.primary = picked[0],
	.secondary = picked[1],
	.tertiary = picked[2],
	.text = text,
	.highContrast = highContrast,
    };
}

std::optional<CoverColors> coverColors (std::istream& image) {
    const std::string bytes { std::istreambuf_iterator<char> (image), {} };
    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_uc* pixels = stbi_load_from_memory (
	reinterpret_cast<const stbi_uc*> (bytes.data ()), static_cast<int> (bytes.size ()), &width, &height, &channels,
	4
    );

    if (pixels == nullptr) {
	return std::nullopt;
    }

    Data::Utils::ScopeGuard guard ([pixels] { stbi_image_free (pixels); });

    return coverColors (pixels, width, height);
}
} // namespace WallpaperEngine::Media
