#include "SoundPlaylist.h"

#include <algorithm>

using namespace WallpaperEngine::Audio;

SoundPlaylist::SoundPlaylist (
    const std::optional<std::string>& mode, const size_t count, const float minDelay, const float maxDelay
) :
    m_mode (
	mode == "loop"         ? Mode::Loop
	    : mode == "random" ? Mode::Random
			       : Mode::Single
    ),
    m_count (count), m_minDelay (std::max (0.0f, std::min (minDelay, maxDelay))),
    m_maxDelay (std::max (0.0f, std::max (minDelay, maxDelay))) { }

std::optional<SoundPlaylist::Entry> SoundPlaylist::start () {
    if (this->m_count == 0) {
	return std::nullopt;
    }

    this->m_current = this->m_mode == Mode::Random
	? std::uniform_int_distribution<size_t> (0, this->m_count - 1) (this->m_random)
	: 0;

    return Entry { this->m_current, 0.0f };
}

std::optional<SoundPlaylist::Entry> SoundPlaylist::next () {
    if (this->m_count == 0) {
	return std::nullopt;
    }

    switch (this->m_mode) {
	case Mode::Loop:
	    this->m_current = (this->m_current + 1) % this->m_count;
	    return Entry { this->m_current, 0.0f };
	case Mode::Random:
	    // another file than the one that just played, when there is another
	    if (this->m_count > 1) {
		const size_t pick = std::uniform_int_distribution<size_t> (0, this->m_count - 2) (this->m_random);
		this->m_current = pick >= this->m_current ? pick + 1 : pick;
	    }

	    return Entry {
		this->m_current,
		std::uniform_real_distribution<float> (this->m_minDelay, this->m_maxDelay) (this->m_random)
	    };
	case Mode::Single:
	    break;
    }

    if (this->m_current + 1 >= this->m_count) {
	return std::nullopt;
    }

    return Entry { ++this->m_current, 0.0f };
}

bool SoundPlaylist::loopsOneFile () const { return this->m_mode == Mode::Loop && this->m_count == 1; }
