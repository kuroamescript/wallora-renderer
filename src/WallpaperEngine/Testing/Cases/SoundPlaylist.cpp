#include <catch2/catch_test_macros.hpp>

#include <set>

#include "WallpaperEngine/Audio/SoundPlaylist.h"

using WallpaperEngine::Audio::SoundPlaylist;

TEST_CASE ("Loop plays the files one after another, over and over") {
    SoundPlaylist playlist ("loop", 3, 1.0f, 5.0f);

    REQUIRE (playlist.start ().has_value ());
    CHECK (playlist.start ()->index == 0);

    for (const size_t expected : { 1, 2, 0, 1 }) {
	const auto next = playlist.next ();

	REQUIRE (next.has_value ());
	CHECK (next->index == expected);
	CHECK (next->delay == 0.0f);
    }

    CHECK_FALSE (playlist.loopsOneFile ());
    // a single file repeats inside its stream, without a gap
    CHECK (SoundPlaylist ("loop", 1, 1.0f, 5.0f).loopsOneFile ());
}

TEST_CASE ("Single plays the files once, also without a playback mode") {
    for (const auto& mode : { std::optional<std::string> ("single"), std::optional<std::string> () }) {
	SoundPlaylist playlist (mode, 2, 1.0f, 5.0f);

	REQUIRE (playlist.start ().has_value ());
	CHECK (playlist.start ()->index == 0);
	REQUIRE (playlist.next ().has_value ());
	CHECK_FALSE (playlist.next ().has_value ());
	CHECK_FALSE (playlist.loopsOneFile ());
    }

    // starting over plays the list again
    SoundPlaylist playlist ("single", 1, 1.0f, 5.0f);

    playlist.start ();
    CHECK_FALSE (playlist.next ().has_value ());
    REQUIRE (playlist.start ().has_value ());
    CHECK (playlist.start ()->index == 0);
}

TEST_CASE ("Random plays another file after a pause") {
    SoundPlaylist playlist ("random", 4, 1.0f, 5.0f);
    const auto first = playlist.start ();

    REQUIRE (first.has_value ());
    CHECK (first->delay == 0.0f);

    std::set<size_t> played = { first->index };
    size_t previous = first->index;

    for (int i = 0; i < 200; i++) {
	const auto next = playlist.next ();

	REQUIRE (next.has_value ());
	CHECK (next->index < 4);
	CHECK (next->index != previous);
	CHECK (next->delay >= 1.0f);
	CHECK (next->delay <= 5.0f);

	played.insert (next->index);
	previous = next->index;
    }

    CHECK (played.size () == 4);
}

TEST_CASE ("Random repeats a single file after a pause") {
    // Wallpaper Engine stores the pause bounds as typed, also the wrong way round
    SoundPlaylist playlist ("random", 1, 1.0f, 0.0f);

    playlist.start ();

    for (int i = 0; i < 20; i++) {
	const auto next = playlist.next ();

	REQUIRE (next.has_value ());
	CHECK (next->index == 0);
	CHECK (next->delay >= 0.0f);
	CHECK (next->delay <= 1.0f);
    }
}

TEST_CASE ("A layer without files plays nothing") {
    SoundPlaylist playlist ("loop", 0, 1.0f, 5.0f);

    CHECK_FALSE (playlist.start ().has_value ());
    CHECK_FALSE (playlist.next ().has_value ());
}
