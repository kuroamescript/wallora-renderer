#include <catch2/catch_test_macros.hpp>

#include <string>

#include <glm/glm.hpp>

#include "WallpaperEngine/Scripting/Builtins.generated.h"
#include "WallpaperEngine/Scripting/ScriptEngine.h"
#include "WallpaperEngine/Scripting/VideoTexture.h"
#include "quickjs.h"

namespace {
// runs the scene script builtins and then the given expression, returning it as a string. A module expression
// (one that imports) leaves its result in globalThis.result instead
std::string evaluate (const std::string& expression, bool module = false) {
    JSRuntime* runtime = JS_NewRuntime ();
    JSContext* context = JS_NewContext (runtime);
    // a video texture without a video: what a script gets is checked, not the playback
    WallpaperEngine::Scripting::registerVideoTexture (context);
    const JSValue globals = JS_GetGlobalObject (context);
    JS_SetPropertyStr (context, globals, "emptyVideo", WallpaperEngine::Scripting::newVideoTexture (context, nullptr));
    JS_FreeValue (context, globals);
    JS_SetModuleLoaderFunc (runtime, nullptr, WallpaperEngine::Scripting::loadBuiltinModule, nullptr);
    const std::string builtins = WallpaperEngine::Scripting::SCENE_SCRIPT_BUILTINS;
    JS_FreeValue (context, JS_Eval (context, builtins.c_str (), builtins.size (), "<builtins>", JS_EVAL_TYPE_GLOBAL));

    JSValue result = JS_Eval (
	context, expression.c_str (), expression.size (), "<test>", module ? JS_EVAL_TYPE_MODULE : JS_EVAL_TYPE_GLOBAL
    );

    // a module evaluates to a promise, rejected when the module throws
    if (module && !JS_IsException (result)) {
	const JSValue promise = result;
	const JSValue global = JS_GetGlobalObject (context);
	result = JS_PromiseState (context, promise) == JS_PROMISE_REJECTED
	    ? JS_PromiseResult (context, promise)
	    : JS_GetPropertyStr (context, global, "result");
	JS_FreeValue (context, global);
	JS_FreeValue (context, promise);
    }

    const char* text = JS_ToCString (context, JS_IsException (result) ? JS_GetException (context) : result);
    std::string output = text == nullptr ? "" : text;

    JS_FreeCString (context, text);
    JS_FreeValue (context, result);
    JS_FreeContext (context);
    JS_FreeRuntime (runtime);
    return output;
}
} // namespace

TEST_CASE ("Script vectors are built from numbers, vectors and strings") {
    CHECK (evaluate ("new Vec3 (1, 2, 3).toString ()") == "1 2 3");
    CHECK (evaluate ("new Vec3 (2).toString ()") == "2 2 2");
    CHECK (evaluate ("new Vec3 (1, 2).toString ()") == "1 2 0");
    CHECK (evaluate ("new Vec3 ().toString ()") == "0 0 0");
    CHECK (evaluate ("new Vec3 ('4 5 6').toString ()") == "4 5 6");
    CHECK (evaluate ("new Vec3 (new Vec2 (1, 2)).toString ()") == "1 2 0");
    CHECK (evaluate ("new Vec4 (1, 2, 3, 4).toString ()") == "1 2 3 4");
}

TEST_CASE ("Script vector methods keep the receiver first and return new vectors") {
    CHECK (evaluate ("const a = new Vec3 (1, 2, 3); a.subtract (new Vec3 (4, 5, 6)); a.toString ()") == "1 2 3");
    CHECK (evaluate ("new Vec3 (1, 2, 3).subtract (new Vec3 (4, 5, 6)).toString ()") == "-3 -3 -3");
    CHECK (evaluate ("new Vec2 (1, 2).divide (2).toString ()") == "0.5 1");
    CHECK (evaluate ("new Vec2 (0, 10).mix (new Vec2 (10, 20), 0.25).toString ()") == "2.5 12.5");
    CHECK (evaluate ("new Vec3 (1, 0, 0).cross (new Vec3 (0, 1, 0)).toString ()") == "0 0 1");
    CHECK (evaluate ("new Vec3 (1, 2, 3).add (new Vec2 (1, 1)).toString ()") == "2 3 3");
    CHECK (evaluate ("new Vec4 (1, 2, 3, 4).min (new Vec4 (2)).toString ()") == "1 2 2 2");
    CHECK (evaluate ("new Vec2 (3, 4).length ()") == "5");
    CHECK (evaluate ("new Vec2 (3, 4).lengthSqr ()") == "25");
    CHECK (evaluate ("new Vec3 (1, -1, 0).reflect (new Vec3 (0, 1, 0)).toString ()") == "1 1 0");
}

TEST_CASE ("Scripts import the built-in modules") {
    CHECK (
	evaluate (
	    "import { mix, smoothStep } from 'WEMath'; globalThis.result = [mix (2, 4, 0.5), smoothStep (0, 1, 2)];",
	    true
	)
	== "3,1"
    );
    CHECK (
	evaluate (
	    "import * as WEVector from 'WEVector'; globalThis.result = WEVector.angleVector2 (90).round ();", true
	)
	== "0 1"
    );
    CHECK (
	evaluate ("import { vectorAngle2 } from 'WEVector'; globalThis.result = vectorAngle2 (new Vec2 (0, 1));", true)
	== "90"
    );
    // hue is 0..1 and wraps: a running time cycles through the colors
    CHECK (
	evaluate (
	    "import { hsv2rgb } from 'WEColor'; globalThis.result = hsv2rgb ({ x: 2 / 3, y: 1, z: 1 }).round ();", true
	)
	== "0 0 1"
    );
    CHECK (
	evaluate (
	    "import { hsv2rgb } from 'WEColor'; globalThis.result = hsv2rgb ({ x: 1 / 3 + 5, y: 1, z: 1 }).round ();",
	    true
	)
	== "0 1 0"
    );
    CHECK (
	evaluate (
	    "import { rgb2hsv } from 'WEColor'; globalThis.result = rgb2hsv (new Vec3 (0, 0, 1)).multiply (3).round "
	    "();",
	    true
	)
	== "2 3 3"
    );
    CHECK (
	evaluate (
	    "import { normalizeColor } from 'WEColor'; globalThis.result = normalizeColor ({ x: 255, y: 0, z: 51 });",
	    true
	)
	== "1 0 0.2"
    );
    CHECK (
	evaluate ("import 'WEMissing'; globalThis.result = 1;", true)
	== "ReferenceError: could not load module 'WEMissing'"
    );
}

TEST_CASE ("Video texture methods only work on a video texture") {
    CHECK (evaluate ("typeof emptyVideo.play") == "function");
    CHECK (evaluate ("emptyVideo.play.call ({})") == "TypeError: not an IVideoTexture");
    CHECK (evaluate ("emptyVideo.setCurrentTime.call (new Vec3 (), 1)") == "TypeError: not an IVideoTexture");
    CHECK (evaluate ("emptyVideo.isPlaying ()") == "TypeError: not an IVideoTexture");
}

TEST_CASE ("Script matrices start as the identity and hold a translation") {
    CHECK (evaluate ("new Mat4 ().toString ()") == "1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1");
    CHECK (evaluate ("const m = new Mat4 (); m.translation (new Vec3 (3, 4, 5)); m.m[12] + ' ' + m.m[14]") == "3 5");
    // a Vec2 keeps the depth
    CHECK (
	evaluate ("const m = new Mat4 (); m.m[14] = 5; m.translation (new Vec2 (3, 4)); m.translation ().toString ()")
	== "3 4 5"
    );
    CHECK (evaluate ("const m = new Mat4 (); const c = m.copy (); c.m[0] = 2; m.m[0] + ' ' + c.m[0]") == "1 2");
}

TEST_CASE ("What a script gives that is no vector leaves a vector as it is") {
    JSRuntime* runtime = JS_NewRuntime ();
    JSContext* context = JS_NewContext (runtime);
    WallpaperEngine::Data::Model::DynamicValue value (glm::vec2 (5.0f, 6.0f));
    const auto convert = [&] (const std::string& code) {
	const JSValue result = JS_Eval (context, code.c_str (), code.size (), "<test>", JS_EVAL_TYPE_GLOBAL);
	// a C++ exception here unwinds through the script engine's C frames: setCameraTransforms () broke the
	// runtime, and a property script returning an array ended the wallpaper
	CHECK_NOTHROW (WallpaperEngine::Scripting::jsToDynamicValue (context, result, value));
	JS_FreeValue (context, result);
    };

    for (const auto* code : { "[1, 2, 3]", "({})", "({ x: 1, y: '2' })" }) {
	convert (code);
	CHECK (value.getVec2 () == glm::vec2 (5.0f, 6.0f));
    }

    convert ("({ x: 1, y: 2 })");
    CHECK (value.getVec2 () == glm::vec2 (1.0f, 2.0f));

    JS_FreeContext (context);
    JS_FreeRuntime (runtime);
}
