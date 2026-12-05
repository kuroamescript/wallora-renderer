#include <catch2/catch_test_macros.hpp>

#include <chrono>

#include "WallpaperEngine/Media/MediaSource.h"

namespace {
/** Counts how often it would ask the player */
class CountingSource final : public WallpaperEngine::Media::MediaSource {
public:
    using MediaSource::MediaSource;

    int polls = 0;

protected:
    void performUpdate () override { this->polls++; }
};
} // namespace

TEST_CASE ("A media source asks the player once per interval, not on every frame") {
    CountingSource slow (std::chrono::hours (1));
    CountingSource always (std::chrono::milliseconds (0));

    // the render loop updates the source on every frame: a blocking DBus call each time held up every frame
    for (int frame = 0; frame < 3; frame++) {
	slow.update ();
	always.update ();
    }

    CHECK (slow.polls == 1);
    CHECK (always.polls == 3);
}
