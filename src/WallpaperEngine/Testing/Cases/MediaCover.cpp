#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

#include "WallpaperEngine/FileSystem/Adapters/MediaCover.h"
#include "WallpaperEngine/FileSystem/Container.h"

using WallpaperEngine::FileSystem::Adapters::filePathFromUrl;

TEST_CASE ("A cover's file:// address leads to its file, escapes decoded") {
    // MPRIS players hand over URIs: spaces and non-ASCII letters are %XX escapes
    CHECK (filePathFromUrl ("file:///home/me/My%20Music/K%C3%B6ln/cover.jpg") == "/home/me/My Music/Köln/cover.jpg");
    CHECK (filePathFromUrl ("file:///tmp/cover.png") == "/tmp/cover.png");
    // a % that starts no escape stays as it is
    CHECK (filePathFromUrl ("file:///tmp/100%/a%2") == "/tmp/100%/a%2");
    CHECK_FALSE (filePathFromUrl ("https://example.com/cover.jpg").has_value ());
}

TEST_CASE ("A cover that cannot be opened fails as a file system error") {
    // the media code catches file system errors: anything else from a cover the browser deletes while it is read, or
    // one without read rights, ended the renderer
    const auto folder = std::filesystem::temp_directory_path () / ("wallora-cover-test-" + std::to_string (getpid ()));
    std::filesystem::create_directories (folder);
    std::ofstream (folder / "cover.png") << "png";
    std::filesystem::permissions (folder / "cover.png", std::filesystem::perms::none);

    WallpaperEngine::FileSystem::Container container;
    container.mount (folder, "");

    CHECK_THROWS_AS (container.read ("cover.png"), std::filesystem::filesystem_error);

    std::filesystem::permissions (folder / "cover.png", std::filesystem::perms::owner_all);
    std::filesystem::remove_all (folder);
}
