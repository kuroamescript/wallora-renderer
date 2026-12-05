#pragma once

#include <cstddef>
#include <optional>
#include <random>
#include <string>

namespace WallpaperEngine::Audio {
/**
 * The order a sound layer plays its files in: "loop" plays them one after another over and over, "random" picks
 * another one after a pause of mintime to maxtime seconds, anything else ("single") plays them once in order
 */
class SoundPlaylist {
public:
    struct Entry {
	/** The file to play, an index into the layer's list */
	size_t index;
	/** Seconds to wait before it starts */
	float delay;
    };

    SoundPlaylist (const std::optional<std::string>& mode, size_t count, float minDelay, float maxDelay);

    /** @return The first file, right away; nothing for a layer without files */
    std::optional<Entry> start ();
    /** @return The file after the one that just ended; nothing once a "single" layer played them all */
    std::optional<Entry> next ();
    /** @return If the layer is one file on repeat, which its stream loops by itself without a gap */
    [[nodiscard]] bool loopsOneFile () const;

private:
    enum class Mode { Loop, Random, Single };

    Mode m_mode;
    size_t m_count;
    size_t m_current = 0;
    float m_minDelay;
    float m_maxDelay;
    std::mt19937 m_random { std::random_device {}() };
};
} // namespace WallpaperEngine::Audio
