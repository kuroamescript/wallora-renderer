#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "WallpaperEngine/Data/Model/DynamicValue.h"
#include "WallpaperEngine/Data/Model/KeyframeAnimation.h"
#include "WallpaperEngine/Data/Parsers/DynamicValueParser.h"
#include "WallpaperEngine/Render/TextureAnimation.h"
#include "WallpaperEngine/Scripting/ScriptEngine.h"

using Catch::Approx;
using WallpaperEngine::Data::JSON::JSON;
using WallpaperEngine::Data::Model::DynamicValue;
using WallpaperEngine::Data::Model::KeyframeAnimation;
using WallpaperEngine::Data::Parsers::DynamicValueParser;

namespace {
// 30 frames per second, keys at frame 0 (value 0) and frame 30 (value 1), linear
KeyframeAnimation linear (const KeyframeAnimation::Mode mode, const float length) {
    KeyframeAnimation animation;
    animation.length = length;
    animation.mode = mode;
    animation.channels[0] = { { .frame = 0.0f, .value = 0.0f }, { .frame = 30.0f, .value = 1.0f } };
    return animation;
}
} // namespace

TEST_CASE ("Linear keys interpolate and hold the last value in single mode") {
    const auto animation = linear (KeyframeAnimation::Mode::Single, 30.0f);

    CHECK (animation.sample (0.0f, {}).x == Approx (0.0f).margin (1e-6));
    CHECK (animation.sample (0.5f, {}).x == Approx (0.5f).margin (1e-4));
    CHECK (animation.sample (5.0f, {}).x == Approx (1.0f));
}

TEST_CASE ("Loop restarts the timeline, mirror plays it backwards") {
    const auto loop = linear (KeyframeAnimation::Mode::Loop, 30.0f);
    const auto mirror = linear (KeyframeAnimation::Mode::Mirror, 30.0f);

    CHECK (loop.sample (1.25f, {}).x == Approx (0.25f).margin (1e-4));
    CHECK (mirror.sample (1.25f, {}).x == Approx (0.75f).margin (1e-4));
}

TEST_CASE ("Wraploop blends the last key into the first") {
    auto animation = linear (KeyframeAnimation::Mode::Loop, 60.0f);
    animation.wrapLoop = true;

    // frame 45: halfway from the last key (frame 30, value 1) to the first one again (frame 60, value 0)
    CHECK (animation.sample (1.5f, {}).x == Approx (0.5f).margin (1e-4));
}

TEST_CASE ("Enabled flat handles ease in and out") {
    auto animation = linear (KeyframeAnimation::Mode::Single, 30.0f);
    animation.channels[0][0].front = { .x = 1.0f, .y = 0.0f, .enabled = true };
    animation.channels[0][1].back = { .x = -1.0f, .y = 0.0f, .enabled = true };

    const float early = animation.sample (0.1f, {}).x;

    CHECK (early < 0.1f);
    CHECK (animation.sample (0.5f, {}).x == Approx (0.5f).margin (1e-4));
}

TEST_CASE ("Components without keys keep their value") {
    const auto animation = linear (KeyframeAnimation::Mode::Single, 30.0f);

    CHECK (animation.sample (0.5f, { 9.0f, 2.0f, 3.0f, 4.0f }).y == Approx (2.0f));
}

TEST_CASE ("Parsed animations move their value every frame") {
    const JSON data = JSON::parse (R"({
	"value": 1,
	"animation": {
	    "c0": [ { "frame": 0, "value": 1 }, { "frame": 30, "value": 0 } ],
	    "options": { "fps": 30, "length": 30, "mode": "single", "wraploop": null }
	}
    })");

    const auto value = DynamicValueParser::parse (data, {}, false);

    DynamicValue::advanceAnimations (10.0f);
    CHECK (value->getFloat () == Approx (1.0f));
    DynamicValue::advanceAnimations (10.5f);
    CHECK (value->getFloat () == Approx (0.5f).margin (1e-4));
    DynamicValue::advanceAnimations (12.0f);
    CHECK (value->getFloat () == Approx (0.0f));
}

TEST_CASE ("A clock takes over a named timeline animation") {
    const JSON data = JSON::parse (R"({
	"value": 0,
	"animation": {
	    "c0": [ { "frame": 0, "value": 0 }, { "frame": 30, "value": 1 } ],
	    "options": { "fps": 30, "length": 30, "mode": "single", "name": "opacity" }
	}
    })");

    const auto value = DynamicValueParser::parse (data, {}, false);
    float seconds = 0.25f;

    REQUIRE (value->getAnimation () != nullptr);
    CHECK (value->getAnimation ()->name == "opacity");

    // the render time no longer matters, the clock says where the animation is
    value->setAnimationClock ([&seconds] { return seconds; });
    DynamicValue::advanceAnimations (50.0f);
    CHECK (value->getFloat () == Approx (0.25f).margin (1e-4));
    seconds = 0.75f;
    DynamicValue::advanceAnimations (50.1f);
    CHECK (value->getFloat () == Approx (0.75f).margin (1e-4));
}

TEST_CASE ("A script taking over a timeline goes on where the timeline is") {
    const JSON data = JSON::parse (R"({
	"value": 1,
	"animation": {
	    "c0": [ { "frame": 0, "value": 1 }, { "frame": 30, "value": 0 } ],
	    "options": { "fps": 30, "length": 30, "mode": "single", "name": "fade" }
	}
    })");

    const auto value = DynamicValueParser::parse (data, {}, false);
    double now = 100.0;

    // the timeline starts long after the program did, as after a playlist switch
    DynamicValue::advanceAnimations (100.0f);
    now = 100.25;
    DynamicValue::advanceAnimations (100.25f);
    REQUIRE (value->getFloat () == Approx (0.75f).margin (1e-4));

    // getAnimation () alone must not jump to the time since the program started (a single fade sat at its end)
    const auto playback = WallpaperEngine::Scripting::takeOverTimeline (*value, [&now] { return now; });
    DynamicValue::advanceAnimations (100.25f);
    CHECK (value->getFloat () == Approx (0.75f).margin (1e-4));

    playback->pause ();
    now = 100.75;
    DynamicValue::advanceAnimations (100.75f);
    CHECK (value->getFloat () == Approx (0.75f).margin (1e-4));
}

TEST_CASE ("A timeline a script takes over before its first frame starts with that frame") {
    const JSON data = JSON::parse (R"({
	"value": 1,
	"animation": {
	    "c0": [ { "frame": 0, "value": 1 }, { "frame": 30, "value": 0 } ],
	    "options": { "fps": 30, "length": 30, "mode": "single", "name": "fade" }
	}
    })");

    const auto value = DynamicValueParser::parse (data, {}, false);
    double now = 50.0;

    // a script's top level runs while the scene loads: the scene's first frame comes seconds later
    const auto playback = WallpaperEngine::Scripting::takeOverTimeline (*value, [&now] { return now; });
    CHECK (playback->elapsed () == Approx (0.0));

    now = 60.0;
    DynamicValue::advanceAnimations (60.0f);
    CHECK (value->getFloat () == Approx (1.0f).margin (1e-4));

    now = 60.25;
    DynamicValue::advanceAnimations (60.25f);
    CHECK (value->getFloat () == Approx (0.75f).margin (1e-4));
}

TEST_CASE ("A timeline that starts paused waits on its first frame until a script plays it") {
    const JSON data = JSON::parse (R"({
	"value": 0,
	"animation": {
	    "c0": [ { "frame": 0, "value": 0 }, { "frame": 15, "value": 1 }, { "frame": 30, "value": 0 } ],
	    "options": { "fps": 30, "length": 30, "mode": "single", "startpaused": true }
	}
    })");

    const auto value = DynamicValueParser::parse (data, {}, false);
    // a layer property, which scripts here reach; no script here plays an effect constant's timeline yet, so that
    // one still runs
    const auto constant = DynamicValueParser::parse (data, {}, false);
    value->markScriptable ();
    double now = 70.0;

    DynamicValue::advanceAnimations (70.0f);
    now = 70.5;
    DynamicValue::advanceAnimations (70.5f);
    CHECK (value->getFloat () == Approx (0.0f).margin (1e-4));
    CHECK (constant->getFloat () == Approx (1.0f).margin (1e-4));

    const auto playback = WallpaperEngine::Scripting::takeOverTimeline (*value, [&now] { return now; });
    now = 71.0;
    DynamicValue::advanceAnimations (71.0f);
    CHECK (value->getFloat () == Approx (0.0f).margin (1e-4));

    playback->play ();
    now = 71.25;
    DynamicValue::advanceAnimations (71.25f);
    CHECK (value->getFloat () == Approx (0.5f).margin (1e-4));

    // played to its end it stays there, and the next play () starts it over: a play icon flashes on every song
    now = 73.0;
    DynamicValue::advanceAnimations (73.0f);
    CHECK (value->getFloat () == Approx (0.0f).margin (1e-4));

    playback->play ();
    now = 73.5;
    DynamicValue::advanceAnimations (73.5f);
    CHECK (value->getFloat () == Approx (1.0f).margin (1e-4));
}
