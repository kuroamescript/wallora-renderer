#include "VideoTexture.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

#include "WallpaperEngine/VideoPlayback/MPV/GLPlayer.h"

using namespace WallpaperEngine;
using VideoPlayback::MPV::GLPlayer;

namespace {
// QuickJS numbers classes per runtime, so each runtime keeps the id it gave this class
// shortcut: no lock, every ScriptEngine is built and freed on the render thread; add a mutex if that changes
std::map<JSRuntime*, JSClassID> videoTextureClassIds;

JSClassID classIdOf (JSContext* ctx) {
    const auto it = videoTextureClassIds.find (JS_GetRuntime (ctx));
    return it == videoTextureClassIds.end () ? JS_INVALID_CLASS_ID : it->second;
}

void finalize (JSRuntime* rt, JSValueConst value) {
    JSClassID classId = 0;
    // QuickJS runs a class's finalizer only on objects of that class
    delete static_cast<std::shared_ptr<const Render::TextureProvider>*> (JS_GetAnyOpaque (value, &classId));
}

/** The player behind `this`, or nullptr (with a TypeError thrown) when a script calls the method on anything else */
GLPlayer* playerOf (JSContext* ctx, JSValueConst value) {
    const auto* texture
	= static_cast<std::shared_ptr<const Render::TextureProvider>*> (JS_GetOpaque (value, classIdOf (ctx)));
    auto* player = texture == nullptr || *texture == nullptr ? nullptr : (*texture)->getVideoPlayer ();

    if (player == nullptr) {
	JS_ThrowTypeError (ctx, "not an IVideoTexture");
    }

    return player;
}

/** The number a script passes, if it is one that makes sense for a time or speed */
std::optional<double> argument (JSContext* ctx, int argc, JSValueConst* argv) {
    double value = 0.0;

    // numbers only: converting anything else can run script code or throw
    if (argc < 1 || !JS_IsNumber (argv[0]) || JS_ToFloat64 (ctx, &value, argv[0]) < 0 || !std::isfinite (value)) {
	return std::nullopt;
    }

    return value;
}

JSValue play (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto* player = playerOf (ctx, this_val);

    if (player == nullptr) {
	return JS_EXCEPTION;
    }

    player->clearPaused ();
    return JS_UNDEFINED;
}

JSValue pause (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto* player = playerOf (ctx, this_val);

    if (player == nullptr) {
	return JS_EXCEPTION;
    }

    player->setPaused ();
    return JS_UNDEFINED;
}

JSValue stop (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto* player = playerOf (ctx, this_val);

    if (player == nullptr) {
	return JS_EXCEPTION;
    }

    player->setPaused ();
    player->seek (0.0);
    return JS_UNDEFINED;
}

JSValue isPlaying (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    const auto* player = playerOf (ctx, this_val);

    return player == nullptr ? JS_EXCEPTION : JS_NewBool (ctx, !player->isPaused ());
}

JSValue getCurrentTime (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    const auto* player = playerOf (ctx, this_val);

    return player == nullptr ? JS_EXCEPTION : JS_NewFloat64 (ctx, player->getPosition ());
}

JSValue setCurrentTime (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto* player = playerOf (ctx, this_val);

    if (player == nullptr) {
	return JS_EXCEPTION;
    }

    if (const auto seconds = argument (ctx, argc, argv)) {
	player->seek (std::max (0.0, *seconds));
    }

    return JS_UNDEFINED;
}

JSValue getDuration (JSContext* ctx, JSValueConst this_val) {
    const auto* player = playerOf (ctx, this_val);

    return player == nullptr ? JS_EXCEPTION : JS_NewFloat64 (ctx, player->getDuration ());
}

JSValue getRate (JSContext* ctx, JSValueConst this_val) {
    const auto* player = playerOf (ctx, this_val);

    return player == nullptr ? JS_EXCEPTION : JS_NewFloat64 (ctx, player->getSpeed ());
}

JSValue setRate (JSContext* ctx, JSValueConst this_val, JSValueConst value) {
    auto* player = playerOf (ctx, this_val);

    if (player == nullptr) {
	return JS_EXCEPTION;
    }

    // mpv plays from 0.01 to 100 times the normal speed
    if (const auto rate = argument (ctx, 1, &value); rate && *rate > 0.0) {
	player->setSpeed (std::clamp (*rate, 0.01, 100.0));
    }

    return JS_UNDEFINED;
}

// static: QuickJS keeps pointers to these entries and creates each function on its first use
const JSCFunctionListEntry methods[] = {
    JS_CFUNC_DEF ("play", 0, play),
    JS_CFUNC_DEF ("pause", 0, pause),
    JS_CFUNC_DEF ("stop", 0, stop),
    JS_CFUNC_DEF ("isPlaying", 0, isPlaying),
    JS_CFUNC_DEF ("getCurrentTime", 0, getCurrentTime),
    JS_CFUNC_DEF ("setCurrentTime", 1, setCurrentTime),
    JS_CGETSET_DEF ("duration", getDuration, nullptr),
    JS_CGETSET_DEF ("rate", getRate, setRate),
};
} // namespace

void Scripting::registerVideoTexture (JSContext* ctx) {
    const JSClassDef definition = { .class_name = "IVideoTexture", .finalizer = finalize };
    JSRuntime* runtime = JS_GetRuntime (ctx);
    JSClassID classId = 0;

    JS_NewClassID (runtime, &classId);
    JS_NewClass (runtime, classId, &definition);
    // a runtime made where a freed one was replaces its entry
    videoTextureClassIds[runtime] = classId;

    const JSValue prototype = JS_NewObject (ctx);
    JS_SetPropertyFunctionList (ctx, prototype, methods, std::size (methods));
    JS_SetClassProto (ctx, classId, prototype);
}

JSValue Scripting::newVideoTexture (JSContext* ctx, std::shared_ptr<const Render::TextureProvider> texture) {
    const JSValue result = JS_NewObjectClass (ctx, classIdOf (ctx));

    if (!JS_IsException (result)) {
	JS_SetOpaque (result, new std::shared_ptr<const Render::TextureProvider> (std::move (texture)));
    }

    return result;
}
