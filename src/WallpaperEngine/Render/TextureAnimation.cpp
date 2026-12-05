#include "TextureAnimation.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

using namespace WallpaperEngine::Render;

TextureAnimation::TextureAnimation (std::vector<double> frameTimes, std::function<double ()> clock, const bool once) :
    m_frameTimes (std::move (frameTimes)), m_clock (std::move (clock)),
    m_duration (std::accumulate (m_frameTimes.begin (), m_frameTimes.end (), 0.0)), m_once (once) { }

double TextureAnimation::elapsed () const {
    if (this->m_joined) {
	return this->m_clock ();
    }

    return this->m_playing ? this->m_offset + (this->m_clock () - this->m_since) * this->m_rate : this->m_offset;
}

double TextureAnimation::getPosition () const {
    if (this->m_duration <= 0.0) {
	return 0.0;
    }

    // a negative rate plays backwards, below 0
    const double position = std::fmod (this->elapsed (), this->m_duration);

    return position < 0.0 ? position + this->m_duration : position;
}

size_t TextureAnimation::getFrame () const {
    double left = this->getPosition ();

    // the rule CPass picks the frame to draw by: a frame shows up to and including the end of its time
    for (size_t frame = 0; frame < this->m_frameTimes.size (); frame++) {
	left -= this->m_frameTimes[frame];

	if (left <= 0.0) {
	    return frame;
	}
    }

    return 0;
}

void TextureAnimation::detach () {
    if (!this->m_joined) {
	return;
    }

    this->m_since = this->m_clock ();
    this->m_offset = this->m_since;
    this->m_joined = false;
}

void TextureAnimation::setFrame (size_t frame) {
    if (this->m_frameTimes.empty ()) {
	return;
    }

    frame = std::min (frame, this->m_frameTimes.size () - 1);
    this->detach ();
    // the middle of the frame, so rounding never shows a neighbour
    this->m_offset = std::accumulate (this->m_frameTimes.begin (), this->m_frameTimes.begin () + frame, 0.0)
	+ this->m_frameTimes[frame] / 2.0;
    this->m_since = this->m_clock ();
}

void TextureAnimation::play () {
    this->detach ();

    // played to its end, it starts over: icons that flash on every song call play () each time
    if (this->m_once && this->m_rate > 0.0 && this->elapsed () >= this->m_duration) {
	this->m_offset = 0.0;
	this->m_since = this->m_clock ();
	this->m_playing = true;
	return;
    }

    if (this->m_playing) {
	return;
    }

    this->m_since = this->m_clock ();
    this->m_playing = true;
}

void TextureAnimation::pause () {
    this->detach ();

    if (!this->m_playing) {
	return;
    }

    this->m_offset = this->elapsed ();
    this->m_playing = false;
}

void TextureAnimation::stop () {
    this->m_joined = false;
    this->m_playing = false;
    this->m_offset = 0.0;
}

void TextureAnimation::join () {
    this->m_joined = true;
    this->m_playing = true;
}

bool TextureAnimation::isPlaying () const { return this->m_playing; }

size_t TextureAnimation::getFrameCount () const { return this->m_frameTimes.size (); }

double TextureAnimation::getDuration () const { return this->m_duration; }

double TextureAnimation::getRate () const { return this->m_rate; }

void TextureAnimation::setRate (const double rate) {
    this->detach ();
    // the time played so far ran at the old rate
    this->m_offset = this->elapsed ();
    this->m_since = this->m_clock ();
    this->m_rate = rate;
}
