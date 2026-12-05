#pragma once

#include <cstddef>
#include <functional>
#include <vector>

namespace WallpaperEngine::Render {
/**
 * Where a layer's animated texture (a sprite sheet or GIF) or a property's timeline animation is. Every animation
 * follows the scene clock, so they all run in step, until a script takes it over (thisLayer.getTextureAnimation (),
 * getAnimation ()) to play, pause or pick a frame itself. join () hands it back to the scene clock
 */
class TextureAnimation {
public:
    /**
     * @param frameTimes How long each frame shows, in seconds
     * @param clock The scene time, in seconds
     * @param once If it plays once and stays on its end (a timeline in single mode): play () then starts it over
     */
    TextureAnimation (std::vector<double> frameTimes, std::function<double ()> clock, bool once = false);

    /** @return Seconds into the animation, from 0 up to its duration */
    [[nodiscard]] double getPosition () const;
    /** @return The frame showing now */
    [[nodiscard]] size_t getFrame () const;
    /** Shows the given frame, playing on from there if the animation plays */
    void setFrame (size_t frame);
    void play ();
    void pause ();
    /** Pauses on the first frame */
    void stop ();
    /** Follows the scene clock again, in step with the other layers */
    void join ();
    /** @return If the animation moves, also while it follows the scene clock */
    [[nodiscard]] bool isPlaying () const;
    [[nodiscard]] size_t getFrameCount () const;
    /** @return Seconds to show every frame once */
    [[nodiscard]] double getDuration () const;
    /** @return How fast the animation plays on its own, 1 is its normal speed */
    [[nodiscard]] double getRate () const;
    void setRate (double rate);
    /** @return Seconds into the animation, not wrapped to its duration */
    [[nodiscard]] double elapsed () const;

private:
    /** Takes the animation off the scene clock, where it is now */
    void detach ();

    std::vector<double> m_frameTimes;
    std::function<double ()> m_clock;
    double m_duration = 0.0;
    bool m_once = false;
    bool m_joined = true;
    bool m_playing = true;
    double m_rate = 1.0;
    /** Seconds into the animation at the scene time m_since, once a script took it over */
    double m_offset = 0.0;
    double m_since = 0.0;
};
} // namespace WallpaperEngine::Render
