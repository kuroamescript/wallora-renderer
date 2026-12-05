#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "WallpaperEngine/Render/TextureAnimation.h"
#include "WallpaperEngine/Scripting/TextureAnimation.h"
#include "quickjs.h"

using WallpaperEngine::Render::TextureAnimation;

namespace {
// three frames of a quarter second each, on a scene clock the test moves
struct Animation {
    double now = 0.0;
    TextureAnimation animation { { 0.25, 0.25, 0.25 }, [this] { return this->now; } };
};
} // namespace

TEST_CASE ("An animated texture follows the scene clock until a script takes it over") {
    Animation a;

    CHECK (a.animation.getFrameCount () == 3);
    CHECK (a.animation.getDuration () == 0.75);
    CHECK (a.animation.isPlaying ());

    const std::pair<double, size_t> frames[] = { { 0.0, 0 }, { 0.1, 0 }, { 0.3, 1 }, { 0.6, 2 }, { 0.8, 0 } };

    for (const auto& [time, frame] : frames) {
	a.now = time;
	CHECK (a.animation.getFrame () == frame);
    }
}

TEST_CASE ("Stop shows the first frame, play runs on from there") {
    Animation a;

    a.now = 0.6;
    a.animation.stop ();
    CHECK (a.animation.getFrame () == 0);
    CHECK_FALSE (a.animation.isPlaying ());

    a.now = 5.0;
    CHECK (a.animation.getFrame () == 0);

    a.animation.play ();
    a.now = 5.3;
    CHECK (a.animation.getFrame () == 1);
    a.now = 5.6;
    CHECK (a.animation.getFrame () == 2);
}

TEST_CASE ("Pause holds the frame, setFrame picks one") {
    Animation a;

    a.now = 0.3;
    a.animation.pause ();
    a.now = 2.0;
    CHECK (a.animation.getFrame () == 1);

    a.animation.setFrame (2);
    CHECK (a.animation.getFrame () == 2);
    a.animation.setFrame (99);
    CHECK (a.animation.getFrame () == 2);
    a.animation.setFrame (0);
    CHECK (a.animation.getFrame () == 0);

    // from the middle of the first frame
    a.animation.play ();
    a.now = 2.2;
    CHECK (a.animation.getFrame () == 1);
}

TEST_CASE ("The rate speeds an animation up, join puts it back in step") {
    Animation a;

    a.animation.setRate (2.0);
    a.now = 0.2;
    CHECK (a.animation.getFrame () == 1);

    a.animation.setRate (-1.0);
    a.now = 0.5;
    CHECK (a.animation.getFrame () == 0);

    a.animation.join ();
    CHECK (a.animation.getFrame () == 1);
    CHECK (a.animation.isPlaying ());
}

TEST_CASE ("A texture without frames stays on its first one") {
    TextureAnimation animation ({}, [] { return 3.0; });

    animation.setFrame (2);
    animation.play ();
    CHECK (animation.getFrame () == 0);
    CHECK (animation.getPosition () == 0.0);
    CHECK (animation.getFrameCount () == 0);
}

TEST_CASE ("Scripts drive a texture animation") {
    double now = 0.6;
    auto animation
	= std::make_shared<TextureAnimation> (std::vector<double> { 0.25, 0.25, 0.25 }, [&now] { return now; });
    JSRuntime* runtime = JS_NewRuntime ();
    JSContext* context = JS_NewContext (runtime);

    WallpaperEngine::Scripting::registerTextureAnimation (context);
    const JSValue globals = JS_GetGlobalObject (context);
    JS_SetPropertyStr (context, globals, "ani", WallpaperEngine::Scripting::newTextureAnimation (context, animation));
    JS_FreeValue (context, globals);

    const auto run = [context] (const std::string& code) {
	const JSValue result = JS_Eval (context, code.c_str (), code.size (), "<test>", JS_EVAL_TYPE_GLOBAL);
	const JSValue value = JS_IsException (result) ? JS_GetException (context) : JS_DupValue (context, result);
	const char* text = JS_ToCString (context, value);
	std::string output = text == nullptr ? "" : text;

	JS_FreeCString (context, text);
	JS_FreeValue (context, value);
	JS_FreeValue (context, result);
	return output;
    };

    CHECK (run ("ani.getFrame ()") == "2");
    CHECK (run ("ani.frameCount + ' ' + ani.duration + ' ' + ani.rate") == "3 0.75 1");
    CHECK (run ("ani.stop (); ani.isPlaying () + ' ' + ani.getFrame ()") == "false 0");
    CHECK (run ("ani.setFrame (1); ani.getFrame ()") == "1");
    // what localStorage gives back is text
    CHECK (run ("ani.setFrame ('2'); ani.getFrame ()") == "2");
    CHECK (run ("ani.setFrame ({}); ani.setFrame (); ani.setFrame (-4); ani.getFrame ()") == "0");
    CHECK (run ("ani.setFrame (1e300); ani.getFrame ()") == "2");
    CHECK (run ("ani.play (); ani.pause (); ani.isPlaying ()") == "false");
    CHECK (run ("ani.rate = 2; ani.rate = 'fast'; ani.rate") == "2");
    CHECK (run ("ani.join (); ani.isPlaying ()") == "true");
    CHECK (run ("ani.frameCount = 7; ani.frameCount") == "3");
    CHECK (run ("ani.getFrame.call ({})") == "TypeError: not an ITextureAnimation");

    JS_FreeContext (context);
    JS_FreeRuntime (runtime);
}

TEST_CASE ("An animation that plays once starts over when played after its end") {
    double now = 0.0;
    TextureAnimation once { { 0.25, 0.25, 0.25 }, [&now] { return now; }, true };
    TextureAnimation looping { { 0.25, 0.25, 0.25 }, [&now] { return now; } };

    now = 2.0;
    once.play ();
    looping.play ();
    // the one that plays once reached its end long ago and starts over, the looping one plays on
    CHECK (once.elapsed () == 0.0);
    CHECK (looping.elapsed () == 2.0);

    now = 2.5;
    once.play ();
    // still playing, it goes on
    CHECK (once.elapsed () == 0.5);
}
