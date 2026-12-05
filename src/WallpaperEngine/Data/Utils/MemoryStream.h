#pragma once

#include <iostream>
#include <memory>

namespace WallpaperEngine::Data::Utils {
struct MemoryStream : std::istream, private std::streambuf {
    MemoryStream (std::unique_ptr<char[]> buffer, const size_t size) :
	std::istream (this), m_buffer (std::move (buffer)) {
	this->setg (this->m_buffer.get (), this->m_buffer.get (), this->m_buffer.get () + size);
    }

    std::streambuf::pos_type
    seekoff (std::streambuf::off_type off, std::ios_base::seekdir dir, std::ios_base::openmode which) override {
	char* from = dir == std::ios_base::cur ? gptr () : dir == std::ios_base::end ? egptr () : eback ();

	// a place outside the buffer fails, as in a string stream: a read past the end copied a negative size
	if (off < eback () - from || off > egptr () - from) {
	    return std::streambuf::pos_type (std::streambuf::off_type (-1));
	}

	setg (eback (), from + off, egptr ());
	return gptr () - eback ();
    }

    std::unique_ptr<char[]> m_buffer;
};

using MemoryStreamSharedPtr = std::shared_ptr<MemoryStream>;
using MemoryStreamUniquePtr = std::unique_ptr<MemoryStream>;
}