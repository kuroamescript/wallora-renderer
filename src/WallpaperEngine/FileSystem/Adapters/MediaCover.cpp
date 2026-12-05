#include <cctype>
#include <filesystem>
#include <fstream>
#include <memory>

#include "MediaCover.h"

#include "WallpaperEngine/Assets/AssetLoadException.h"
#include "WallpaperEngine/Logging/Log.h"
#include "WallpaperEngine/Media/MediaSource.h"

using namespace WallpaperEngine::FileSystem;
using namespace WallpaperEngine::FileSystem::Adapters;

std::optional<std::filesystem::path> WallpaperEngine::FileSystem::Adapters::filePathFromUrl (const std::string& url) {
    if (!url.starts_with ("file://")) {
	return std::nullopt;
    }

    std::string path;
    const auto hex = [&url] (size_t index) { return std::isxdigit (static_cast<unsigned char> (url[index])) != 0; };

    for (size_t index = 7; index < url.size (); index++) {
	if (url[index] == '%' && index + 2 < url.size () && hex (index + 1) && hex (index + 2)) {
	    path += static_cast<char> (std::stoi (url.substr (index + 1, 2), nullptr, 16));
	    index += 2;
	} else {
	    path += url[index];
	}
    }

    return path;
}

ReadStreamSharedPtr MediaCoverAdapter::open (const std::filesystem::path& path) const {
    if (path != "$mediaThumbnail") {
	throw std::filesystem::filesystem_error (
	    "MediaCoverAdapter only supports $mediaThumbnail", path, std::error_code ()
	);
    }

    if (!source.getMediaInfo ().url.has_value ()) {
	throw std::filesystem::filesystem_error ("Media source does not have a valid URL", path, std::error_code ());
    }

    const std::string& album = *source.getMediaInfo ().url;
    const auto cover = filePathFromUrl (album);

    if (!cover.has_value ()) {
	throw std::filesystem::filesystem_error (
	    "Only file:// URLs are supported for media covers", album, std::error_code ()
	);
    }

    std::filesystem::path file = std::filesystem::absolute (*cover);

    if (std::filesystem::exists (file) == false) {
	throw std::filesystem::filesystem_error ("Media file does not exist", file, std::error_code ());
    }

    if (std::filesystem::is_regular_file (file) == false) {
	throw std::filesystem::filesystem_error ("Media file is not a regular file", file, std::error_code ());
    }

    return std::make_shared<std::ifstream> (file);
}

bool MediaCoverAdapter::exists (const std::filesystem::path& path) const { return path == ""; }

std::filesystem::path MediaCoverAdapter::physicalPath (const std::filesystem::path& path) const {
    sLog.exception ("MediaCoverAdapter does not support realpath");
}

bool MediaCoverFactory::handlesMountpoint (const std::filesystem::path& path) const {
    return path == "$mediaThumbnail";
}

AdapterSharedPtr MediaCoverFactory::create (const std::filesystem::path& path) const {
    if (path != "$mediaThumbnail") {
	sLog.exception ("MediaCoveradapter only supports $mediaThumbnail");
    }

    return std::make_unique<MediaCoverAdapter> (source);
}