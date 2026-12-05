#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <memory>
#include <string>

#include "WallpaperEngine/Data/Utils/MemoryStream.h"

using WallpaperEngine::Data::Utils::MemoryStream;

namespace {
std::unique_ptr<MemoryStream> file (const std::string& text) {
    auto buffer = std::make_unique<char[]> (text.size ());
    std::memcpy (buffer.get (), text.data (), text.size ());

    return std::make_unique<MemoryStream> (std::move (buffer), text.size ());
}
} // namespace

TEST_CASE ("A file read from a package refuses to seek outside itself") {
    const auto stream = file ("abcdef");
    char read[2] = {};

    // a broken sound or mesh asks for a place past the end: reading there copied a negative size
    stream->seekg (10, std::ios::beg);
    CHECK (stream->fail ());
    stream->clear ();
    CHECK (stream->tellg () == 0);

    stream->seekg (-1, std::ios::beg);
    CHECK (stream->fail ());
    stream->clear ();

    stream->seekg (-2, std::ios::end);
    stream->read (read, 2);
    CHECK (std::string (read, 2) == "ef");

    stream->seekg (-4, std::ios::cur);
    stream->read (read, 2);
    CHECK (std::string (read, 2) == "cd");

    stream->seekg (3, std::ios::cur);
    CHECK (stream->fail ());
    stream->clear ();
    CHECK (stream->tellg () == 4);

    // the end itself is a place, where reading gives nothing
    stream->seekg (0, std::ios::end);
    CHECK_FALSE (stream->fail ());
    CHECK (stream->tellg () == 6);
}
