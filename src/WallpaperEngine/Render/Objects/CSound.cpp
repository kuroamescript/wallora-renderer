#include "CSound.h"

#include <utility>

#include "WallpaperEngine/FileSystem/Container.h"
#include "WallpaperEngine/Logging/Log.h"

using namespace WallpaperEngine::Render::Objects;

CSound::CSound (Wallpapers::CScene& scene, const Sound& sound) :
    CObject (scene, sound), ScriptableObject (scene, sound), m_sound (sound),
    m_audioEnabled (this->getContext ().getApp ().getContext ().settings.audio.enabled),
    m_playlist (sound.playbackmode, sound.sounds.size (), sound.mintime, sound.maxtime) {
    if (!sound.startsilent) {
	this->setPlaying (true);
    }
}

CSound::~CSound () { this->stopFile (); }

void CSound::render () {
    if (this->m_stream != nullptr) {
	this->m_stream->setVolume (this->m_sound.volume->value->getFloat ());

	if (this->m_stream->isPlaying ()) {
	    return;
	}

	// the file ended: on to the next one, after a pause in random mode
	// shortcut: the next file starts a frame and an audio buffer later (about 0.1 s of silence), open it ahead of
	// time if a wallpaper needs a seamless loop over several files
	this->stopFile ();
	this->schedule (this->m_playlist.next ());
    }

    if (this->m_next.has_value () && this->getScene ().getTime () >= this->m_nextAt) {
	this->playFile (std::exchange (this->m_next, std::nullopt)->index);
    }
}

void CSound::setPlaying (const bool playing) {
    if (!this->m_audioEnabled || playing == this->isPlaying ()) {
	return;
    }

    this->stopFile ();
    this->schedule (playing ? this->m_playlist.start () : std::nullopt);
}

bool CSound::isPlaying () const { return this->m_stream != nullptr || this->m_next.has_value (); }

void CSound::playFile (const size_t index) {
    const auto& file = this->m_sound.sounds[index];

    try {
	this->m_stream
	    = new Audio::AudioStream (this->getScene ().getAudioContext (), this->getAssetLocator ().read (file));
    } catch (const std::exception& e) {
	// a broken file silences its layer, not the whole wallpaper
	sLog.error ("Cannot play sound ", file, ": ", e.what ());
	return;
    }

    this->m_stream->setRepeat (this->m_playlist.loopsOneFile ());
    this->m_stream->setVolume (this->m_sound.volume->value->getFloat ());
    this->m_streamId = this->getScene ().getAudioContext ().addStream (this->m_stream);
}

void CSound::stopFile () {
    if (this->m_stream == nullptr) {
	return;
    }

    // waits for the mixer to let go of the stream
    this->getScene ().getAudioContext ().removeStream (this->m_streamId);
    delete this->m_stream;
    this->m_stream = nullptr;
}

void CSound::schedule (const std::optional<Audio::SoundPlaylist::Entry>& next) {
    this->m_next = next;
    this->m_nextAt = this->getScene ().getTime () + (next.has_value () ? next->delay : 0.0f);
}
