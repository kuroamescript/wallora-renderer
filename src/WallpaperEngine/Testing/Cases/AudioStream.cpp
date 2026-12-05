#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>

#include "WallpaperEngine/Application/ApplicationContext.h"
#include "WallpaperEngine/Audio/AudioContext.h"
#include "WallpaperEngine/Audio/AudioStream.h"
#include "WallpaperEngine/Audio/Drivers/AudioDriver.h"
#include "WallpaperEngine/Audio/Drivers/Detectors/AudioPlayingDetector.h"
#include "WallpaperEngine/Audio/Drivers/Recorders/PlaybackRecorder.h"
#include "WallpaperEngine/Audio/Drivers/SDLAudioDriver.h"
#include "WallpaperEngine/Render/Drivers/Detectors/FullScreenDetector.h"

using namespace WallpaperEngine;
using Application::ApplicationContext;
using Audio::AudioContext;
using Audio::AudioStream;
using Audio::Drivers::AudioDriver;
using Audio::Drivers::SDLAudioDriver;
using Audio::Drivers::Detectors::AudioPlayingDetector;
using Audio::Drivers::Recorders::PlaybackRecorder;
using Render::Drivers::Detectors::FullScreenDetector;

namespace {
const char* streamArgv[] = { "linux-wallpaperengine" };

/** Asks for the format SDL usually opens; the test does the audio thread's decoding itself */
class SilentDriver final : public AudioDriver {
public:
    using AudioDriver::AudioDriver;

    int addStream (AudioStream* stream) override { return 0; }
    void removeStream (int streamId) override { }
    [[nodiscard]] AVSampleFormat getFormat () const override { return AV_SAMPLE_FMT_FLT; }
    [[nodiscard]] int getSampleRate () const override { return 48000; }
    [[nodiscard]] int getChannels () const override { return 2; }
};

/** A tenth of a second (or the given number of samples) of 16 bit mono PCM as a WAV file */
std::string wav (const size_t count = 4800) {
    const std::string samples (count * 2, '\x10');
    std::ostringstream out;
    const auto write
	= [&out] (const uint32_t value, const int bytes) { out.write (reinterpret_cast<const char*> (&value), bytes); };

    out << "RIFF";
    write (36 + samples.size (), 4);
    out << "WAVEfmt ";
    write (16, 4);
    write (1, 2); // PCM
    write (1, 2); // mono
    write (48000, 4);
    write (48000 * 2, 4);
    write (2, 2);
    write (16, 2);
    out << "data";
    write (samples.size (), 4);
    out << samples;

    return out.str ();
}

/** Gives its bytes, then fails to read on instead of reaching the end, as a broken file does */
struct BreakingStream final : std::istream, private std::stringbuf {
    explicit BreakingStream (const std::string& data) : std::istream (this), std::stringbuf (data) { }

    std::stringbuf::int_type underflow () override { throw std::ios_base::failure ("read error"); }
};

/** Decodes like the audio thread while the stream plays; @return the bytes it decoded */
size_t playToEnd (AudioStream& stream) {
    static uint8_t buffer[192000];
    size_t decoded = 0;
    const auto deadline = std::chrono::steady_clock::now () + std::chrono::seconds (5);

    while (stream.isPlaying () && std::chrono::steady_clock::now () < deadline) {
	if (const int size = stream.decodeFrame (buffer, sizeof (buffer)); size > 0) {
	    decoded += size;
	} else {
	    std::this_thread::sleep_for (std::chrono::milliseconds (1));
	}
    }

    return decoded;
}
} // namespace

TEST_CASE ("Sounds end, start over on play and stay silent on stop") {
    ApplicationContext context (1, const_cast<char**> (streamArgv));
    // set by loadSettingsFromArgv, which needs a wallpaper; the read thread stops without it
    context.state.general.keepRunning = true;
    FullScreenDetector fullscreen (context);
    AudioPlayingDetector detector (context, fullscreen);
    PlaybackRecorder recorder;
    SilentDriver driver (context, detector, recorder);
    AudioContext audio (driver);
    AudioStream stream (audio, std::make_shared<std::istringstream> (wav ()));

    REQUIRE (stream.isPlaying ());

    const size_t once = playToEnd (stream);

    CHECK (once > 0);
    CHECK_FALSE (stream.isPlaying ());

    // the whole sound again, not what was left of it
    stream.setPlaying (true);
    CHECK (stream.isPlaying ());
    CHECK (playToEnd (stream) == once);

    stream.setPlaying (true);
    stream.setPlaying (false);
    CHECK_FALSE (stream.isPlaying ());
}

TEST_CASE ("Removing a sound waits for the mixer") {
    ApplicationContext context (1, const_cast<char**> (streamArgv));
    context.state.general.keepRunning = true;
    context.state.audio.volume = 0;
    FullScreenDetector fullscreen (context);
    AudioPlayingDetector detector (context, fullscreen);
    PlaybackRecorder recorder;
    // SDL's dummy output runs the mixer without a sound card
    setenv ("SDL_AUDIODRIVER", "dummy", 1);
    SDLAudioDriver driver (context, detector, recorder);
    unsetenv ("SDL_AUDIODRIVER");
    AudioContext audio (driver);
    AudioStream stream (audio, std::make_shared<std::istringstream> (wav ()));
    const int id = driver.addStream (&stream);
    std::atomic<bool> removed = false;

    // the audio callback is mixing the stream
    SDL_LockMutex (driver.getStreamMutex ());

    std::thread remover ([&] {
	driver.removeStream (id);
	removed = true;
    });

    std::this_thread::sleep_for (std::chrono::milliseconds (50));
    // the stream's owner deletes it right after: it must not go while the mixer uses it
    CHECK_FALSE (removed);

    SDL_UnlockMutex (driver.getStreamMutex ());
    remover.join ();

    CHECK (removed);
    CHECK (driver.getStreams ().empty ());
}

TEST_CASE ("Sounds read from a file give the file back") {
    ApplicationContext context (1, const_cast<char**> (streamArgv));
    context.state.general.keepRunning = true;
    FullScreenDetector fullscreen (context);
    AudioPlayingDetector detector (context, fullscreen);
    PlaybackRecorder recorder;
    SilentDriver driver (context, detector, recorder);
    AudioContext audio (driver);
    const auto path = std::filesystem::temp_directory_path () / "linux-wallpaperengine-audiostream-test.wav";
    const auto openFiles = [] {
	return std::distance (
	    std::filesystem::directory_iterator ("/proc/self/fd"), std::filesystem::directory_iterator {}
	);
    };

    std::ofstream (path, std::ios::binary) << wav ();

    const auto before = openFiles ();

    // one file left open per sound would add up
    for (int i = 0; i < 5; i++) {
	AudioStream stream (audio, path.string ());
	playToEnd (stream);
    }

    CHECK (openFiles () == before);

    std::filesystem::remove (path);
}

TEST_CASE ("A sound that breaks off ends, also a repeating one") {
    ApplicationContext context (1, const_cast<char**> (streamArgv));
    context.state.general.keepRunning = true;
    FullScreenDetector fullscreen (context);
    AudioPlayingDetector detector (context, fullscreen);
    PlaybackRecorder recorder;
    SilentDriver driver (context, detector, recorder);
    AudioContext audio (driver);

    for (const bool repeat : { false, true }) {
	AudioStream stream (audio, std::make_shared<BreakingStream> (wav ()));
	stream.setRepeat (repeat);

	CHECK (playToEnd (stream) > 0);
	// still playing, its sound layer would never go on to its next file
	CHECK_FALSE (stream.isPlaying ());
    }
}

TEST_CASE ("A repeating sound with nothing to play ends instead of reading its end forever") {
    ApplicationContext context (1, const_cast<char**> (streamArgv));
    context.state.general.keepRunning = true;
    FullScreenDetector fullscreen (context);
    AudioPlayingDetector detector (context, fullscreen);
    PlaybackRecorder recorder;
    SilentDriver driver (context, detector, recorder);
    AudioContext audio (driver);
    AudioStream stream (audio, std::make_shared<std::istringstream> (wav (0)));

    stream.setRepeat (true);
    // starts over even if the read thread already reached the end
    stream.setPlaying (true);
    playToEnd (stream);

    CHECK_FALSE (stream.isPlaying ());
}

TEST_CASE ("A layer's volume scales the overall volume") {
    CHECK (SDLAudioDriver::mixVolume (128, 1.0f) == 128);
    CHECK (SDLAudioDriver::mixVolume (128, 0.5f) == 64);
    // Wallpaper Engine layers go up to twice as loud
    CHECK (SDLAudioDriver::mixVolume (15, 2.0f) == 30);
    CHECK (SDLAudioDriver::mixVolume (100, 2.0f) == SDL_MIX_MAXVOLUME);
    CHECK (SDLAudioDriver::mixVolume (128, 0.0f) == 0);
}
