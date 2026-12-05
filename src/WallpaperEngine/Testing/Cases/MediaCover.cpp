#include <catch2/catch_test_macros.hpp>

#include "WallpaperEngine/FileSystem/Adapters/MediaCover.h"

using WallpaperEngine::FileSystem::Adapters::filePathFromUrl;

TEST_CASE ("A cover's file:// address leads to its file, escapes decoded") {
    // MPRIS players hand over URIs: spaces and non-ASCII letters are %XX escapes
    CHECK (filePathFromUrl ("file:///home/me/My%20Music/K%C3%B6ln/cover.jpg") == "/home/me/My Music/Köln/cover.jpg");
    CHECK (filePathFromUrl ("file:///tmp/cover.png") == "/tmp/cover.png");
    // a % that starts no escape stays as it is
    CHECK (filePathFromUrl ("file:///tmp/100%/a%2") == "/tmp/100%/a%2");
    CHECK_FALSE (filePathFromUrl ("https://example.com/cover.jpg").has_value ());
}
