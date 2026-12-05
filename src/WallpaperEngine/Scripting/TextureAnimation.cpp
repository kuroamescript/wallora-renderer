#include "TextureAnimation.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

using namespace WallpaperEngine;
using Render::TextureAnimation;

namespace {
// QuickJS numbers classes per runtime, so each runtime keeps the id it gave this class
// shortcut: no lock, every ScriptEngine is built and freed on the render thread; add a mutex if that changes
std::map<JSRuntime*, JSClassID> textureAnimationClassIds;

JSClassID classIdOf (JSContext* ctx) {
    const auto it = textureAnimationClassIds.find (JS_GetRuntime (ctx));
    return it == textureAnimationClassIds.end () ? JS_INVALID_CLASS_ID : it->second;
}

void finalize (JSRuntime* rt, JSValueConst value) {
    JSClassID classId = 0;
    // QuickJS runs a class's finalizer only on objects of that class
    delete static_cast<std::shared_ptr<TextureAnimation>*> (JS_GetAnyOpaque (value, &classId));
}

/** The animation behind `this`, or nullptr (with a TypeError thrown) when a script calls the method on anything else */
TextureAnimation* animationOf (JSContext* ctx, JSValueConst value) {
    const auto* animation = static_cast<std::shared_ptr<TextureAnimation>*> (JS_GetOpaque (value, classIdOf (ctx)));

    if (animation == nullptr || *animation == nullptr) {
	JS_ThrowTypeError (ctx, "not an ITextureAnimation");
	return nullptr;
    }

    return animation->get ();
}

/** The number a script passes, also written as text ("2" from localStorage) */
std::optional<double> argument (JSContext* ctx, JSValueConst value) {
    double number = 0.0;

    // converting an object could run script code or throw
    if ((!JS_IsNumber (value) && !JS_IsString (value)) || JS_ToFloat64 (ctx, &number, value) < 0
	|| !std::isfinite (number)) {
	return std::nullopt;
    }

    return number;
}

enum Control { Play, Pause, Stop, Join };

/** play (), pause (), stop () and join (), told apart by magic */
JSValue control (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv, int magic) {
    auto* animation = animationOf (ctx, this_val);

    if (animation == nullptr) {
	return JS_EXCEPTION;
    }

    switch (magic) {
	case Play:
	    animation->play ();
	    break;
	case Pause:
	    animation->pause ();
	    break;
	case Stop:
	    animation->stop ();
	    break;
	default:
	    animation->join ();
	    break;
    }

    return JS_UNDEFINED;
}

JSValue isPlaying (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    const auto* animation = animationOf (ctx, this_val);

    return animation == nullptr ? JS_EXCEPTION : JS_NewBool (ctx, animation->isPlaying ());
}

JSValue getFrame (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    const auto* animation = animationOf (ctx, this_val);

    return animation == nullptr ? JS_EXCEPTION : JS_NewInt64 (ctx, static_cast<int64_t> (animation->getFrame ()));
}

JSValue setFrame (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto* animation = animationOf (ctx, this_val);

    if (animation == nullptr) {
	return JS_EXCEPTION;
    }

    // clamped before the cast: a huge number does not fit a size_t
    if (const auto frame = argc < 1 ? std::nullopt : argument (ctx, argv[0])) {
	animation->setFrame (
	    static_cast<size_t> (
		std::clamp (std::floor (*frame), 0.0, static_cast<double> (animation->getFrameCount ()))
	    )
	);
    }

    return JS_UNDEFINED;
}

JSValue getFrameCount (JSContext* ctx, JSValueConst this_val) {
    const auto* animation = animationOf (ctx, this_val);

    return animation == nullptr ? JS_EXCEPTION : JS_NewInt64 (ctx, static_cast<int64_t> (animation->getFrameCount ()));
}

JSValue getDuration (JSContext* ctx, JSValueConst this_val) {
    const auto* animation = animationOf (ctx, this_val);

    return animation == nullptr ? JS_EXCEPTION : JS_NewFloat64 (ctx, animation->getDuration ());
}

JSValue getRate (JSContext* ctx, JSValueConst this_val) {
    const auto* animation = animationOf (ctx, this_val);

    return animation == nullptr ? JS_EXCEPTION : JS_NewFloat64 (ctx, animation->getRate ());
}

JSValue setRate (JSContext* ctx, JSValueConst this_val, JSValueConst value) {
    auto* animation = animationOf (ctx, this_val);

    if (animation == nullptr) {
	return JS_EXCEPTION;
    }

    if (const auto rate = argument (ctx, value)) {
	animation->setRate (*rate);
    }

    return JS_UNDEFINED;
}

// static: QuickJS keeps pointers to these entries and creates each function on its first use
const JSCFunctionListEntry methods[] = {
    JS_CFUNC_MAGIC_DEF ("play", 0, control, Play),
    JS_CFUNC_MAGIC_DEF ("pause", 0, control, Pause),
    JS_CFUNC_MAGIC_DEF ("stop", 0, control, Stop),
    JS_CFUNC_MAGIC_DEF ("join", 0, control, Join),
    JS_CFUNC_DEF ("isPlaying", 0, isPlaying),
    JS_CFUNC_DEF ("getFrame", 0, getFrame),
    JS_CFUNC_DEF ("setFrame", 1, setFrame),
    JS_CGETSET_DEF ("frameCount", getFrameCount, nullptr),
    JS_CGETSET_DEF ("duration", getDuration, nullptr),
    JS_CGETSET_DEF ("rate", getRate, setRate),
};
} // namespace

void Scripting::registerTextureAnimation (JSContext* ctx) {
    const JSClassDef definition = { .class_name = "ITextureAnimation", .finalizer = finalize };
    JSRuntime* runtime = JS_GetRuntime (ctx);
    JSClassID classId = 0;

    JS_NewClassID (runtime, &classId);
    JS_NewClass (runtime, classId, &definition);
    // a runtime made where a freed one was replaces its entry
    textureAnimationClassIds[runtime] = classId;

    const JSValue prototype = JS_NewObject (ctx);
    JS_SetPropertyFunctionList (ctx, prototype, methods, std::size (methods));
    JS_SetClassProto (ctx, classId, prototype);
}

JSValue Scripting::newTextureAnimation (JSContext* ctx, std::shared_ptr<TextureAnimation> animation) {
    const JSValue result = JS_NewObjectClass (ctx, classIdOf (ctx));

    if (!JS_IsException (result)) {
	JS_SetOpaque (result, new std::shared_ptr<TextureAnimation> (std::move (animation)));
    }

    return result;
}
