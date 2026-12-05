#pragma once

#include <cstdint>
#include <istream>
#include <optional>

#include <glm/vec3.hpp>

namespace WallpaperEngine::Media {
/** The colours of an album cover that scripts get with mediaThumbnailChanged, as normalized RGB */
struct CoverColors {
    /** The most common colour, then two that look clearly different from it and from each other */
    glm::vec3 primary;
    glm::vec3 secondary;
    glm::vec3 tertiary;
    /** Readable on primary: secondary or tertiary when one of them is, black or white otherwise */
    glm::vec3 text;
    /** Black or white, whichever stands out more from primary */
    glm::vec3 highContrast;

    bool operator== (const CoverColors&) const = default;
};

/**
 * @param rgba width * height pixels, four bytes each
 *
 * @return The cover's colours, or nothing if the image has no opaque pixel
 */
std::optional<CoverColors> coverColors (const uint8_t* rgba, int width, int height);

/** @return The colours of an encoded image (JPEG, PNG, ...), or nothing if it cannot be decoded */
std::optional<CoverColors> coverColors (std::istream& image);
} // namespace WallpaperEngine::Media
