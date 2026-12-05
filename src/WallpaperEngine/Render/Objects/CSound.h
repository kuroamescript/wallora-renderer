#pragma once

#include <optional>

#include "WallpaperEngine/Audio/AudioStream.h"
#include "WallpaperEngine/Audio/SoundPlaylist.h"
#include "WallpaperEngine/Scripting/ScriptableObject.h"

using namespace WallpaperEngine;

namespace WallpaperEngine::Render::Wallpapers {
class CScene;
}

namespace WallpaperEngine::Render::Objects {
using namespace WallpaperEngine::Data::Model;

/**
 * A sound layer: plays its files one at a time in the order of its playback mode; scripts play and stop it
 * (thisScene.getLayer (name).play ())
 */
class CSound final : public Scripting::ScriptableObject {
public:
    CSound (Wallpapers::CScene& scene, const Sound& sound);
    ~CSound () override;

    /** Follows the layer's volume and starts the next file once the one before has ended */
    void render () override;

    /** Plays the layer from the start (if it was not playing) or stops it */
    void setPlaying (bool playing);
    /** @return If the layer is playing, also in the pause between two files */
    [[nodiscard]] bool isPlaying () const;

private:
    /** Plays the given file of the layer */
    void playFile (size_t index);
    /** Stops and frees the file that is playing */
    void stopFile ();
    /** The file to play next, nothing to stop the layer */
    void schedule (const std::optional<Audio::SoundPlaylist::Entry>& next);

    const Sound& m_sound;
    const bool m_audioEnabled;
    Audio::SoundPlaylist m_playlist;
    /** The file playing now; one at a time keeps a long playlist out of memory */
    Audio::AudioStream* m_stream = nullptr;
    int m_streamId = 0;
    /** The file to play next, nothing once the layer is done or stopped */
    std::optional<Audio::SoundPlaylist::Entry> m_next = std::nullopt;
    /** The scene time the next file starts at */
    float m_nextAt = 0.0f;
};
} // namespace WallpaperEngine::Render::Objects
