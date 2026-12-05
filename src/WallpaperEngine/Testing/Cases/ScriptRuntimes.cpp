#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "WallpaperEngine/Render/TextureAnimation.h"
#include "WallpaperEngine/Scripting/TextureAnimation.h"
#include "WallpaperEngine/Scripting/VideoTexture.h"
#include "quickjs.h"

using WallpaperEngine::Scripting::newTextureAnimation;
using WallpaperEngine::Scripting::registerTextureAnimation;
using WallpaperEngine::Scripting::registerVideoTexture;

TEST_CASE ("Every scene's script runtime hands out class IDs of its own") {
    // two screens or a playlist give each scene its own runtime: an ID kept from the first one was handed out again
    // in the second, the engine object got the texture animation's class and its finalizer freed the engine object
    JSRuntime* first = JS_NewRuntime ();
    JSContext* firstContext = JS_NewContext (first);
    registerVideoTexture (firstContext);
    registerTextureAnimation (firstContext);

    JSRuntime* second = JS_NewRuntime ();
    JSContext* secondContext = JS_NewContext (second);
    registerVideoTexture (secondContext);
    registerTextureAnimation (secondContext);

    // the second runtime's next class, as the engine object asks for it
    JSClassID next = 0;
    const JSClassDef definition = { .class_name = "INext" };
    JS_NewClassID (second, &next);

    CHECK (JS_NewClass (second, next, &definition) == 0);

    JS_FreeContext (secondContext);
    JS_FreeRuntime (second);
    JS_FreeContext (firstContext);
    JS_FreeRuntime (first);
}

TEST_CASE ("Runtimes that register different classes keep their objects working side by side") {
    // a runtime that registers only some classes numbers them differently from a scene's runtime
    JSRuntime* animationsOnly = JS_NewRuntime ();
    JSContext* first = JS_NewContext (animationsOnly);
    registerTextureAnimation (first);

    JSRuntime* both = JS_NewRuntime ();
    JSContext* second = JS_NewContext (both);
    registerVideoTexture (second);
    registerTextureAnimation (second);

    const auto animation
	= std::make_shared<WallpaperEngine::Render::TextureAnimation> (std::vector<double> { 0.25, 0.25, 0.25 }, [] {
	      return 0.0;
	  });

    for (JSContext* context : { first, second }) {
	const JSValue globals = JS_GetGlobalObject (context);
	JS_SetPropertyStr (context, globals, "ani", newTextureAnimation (context, animation));
	JS_FreeValue (context, globals);

	const std::string code = "ani.frameCount";
	const JSValue result = JS_Eval (context, code.c_str (), code.size (), "<test>", JS_EVAL_TYPE_GLOBAL);
	int32_t frames = 0;

	CHECK (JS_ToInt32 (context, &frames, result) == 0);
	CHECK (frames == 3);
	JS_FreeValue (context, result);
    }

    JS_FreeContext (second);
    JS_FreeRuntime (both);
    JS_FreeContext (first);
    JS_FreeRuntime (animationsOnly);

    // both script objects let go of the animation
    CHECK (animation.use_count () == 1);
}
