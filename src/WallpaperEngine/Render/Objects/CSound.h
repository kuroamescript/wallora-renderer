#pragma once

#include "WallpaperEngine/Audio/AudioStream.h"
#include "WallpaperEngine/Scripting/ScriptableObject.h"

using namespace WallpaperEngine;

namespace WallpaperEngine::Render::Wallpapers {
class CScene;
}

namespace WallpaperEngine::Render::Objects {
using namespace WallpaperEngine::Data::Model;

/** A sound layer; scripts play and stop it (thisScene.getLayer (name).play ()) */
class CSound final : public Scripting::ScriptableObject {
public:
    CSound (Wallpapers::CScene& scene, const Sound& sound);
    ~CSound () override;

    void render () override;

    /** Plays (from the beginning, if it was not playing) or stops every sound of the layer */
    void setPlaying (bool playing);
    /** @return If any sound of the layer is playing */
    [[nodiscard]] bool isPlaying () const;

protected:
    void load ();

private:
    std::map<int, Audio::AudioStream*> m_audioStreams = {};

    const Sound& m_sound;
};
} // namespace WallpaperEngine::Render::Objects
