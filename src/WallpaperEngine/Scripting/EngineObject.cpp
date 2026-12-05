#include "EngineObject.h"
#include "ScriptEngine.h"
#include "WallpaperEngine/Audio/AudioContext.h"
#include "WallpaperEngine/Logging/Log.h"
#include "WallpaperEngine/Render/Wallpapers/CScene.h"

#include <algorithm>
#include <cstring>

using namespace WallpaperEngine::Scripting;

extern float g_Time;
extern float g_TimeLast;
extern float g_Daytime;

static uint32_t EngineInstanceId = 0;
std::map<uint32_t, EngineObject&> engineInstances;

JSValue engine_set_value (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) { return JS_EXCEPTION; }

JSValue engine_open_user_shortcut (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    return JS_UNDEFINED;
}

JSValue engine_get_frametime (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    return JS_NewFloat64 (ctx, g_Time - g_TimeLast);
}

JSValue engine_get_runtime (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    return JS_NewFloat64 (ctx, g_Time);
}

JSValue engine_get_daytime (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    return JS_NewFloat64 (ctx, g_Daytime);
}

JSValue engine_stop_interval (
    JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv, int magic, JSValueConst* func_data
) {
    const auto it = engineInstances.find (magic);

    if (it == engineInstances.end ()) {
	return JS_EXCEPTION;
    }

    // the id is bound to this stop function when setInterval creates it
    int id = 0;

    JS_ToInt32 (ctx, &id, func_data[0]);

    it->second.clearInterval (id);

    return JS_UNDEFINED;
}

JSValue engine_stop_timeout (
    JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv, int magic, JSValueConst* func_data
) {
    const auto it = engineInstances.find (magic);

    if (it == engineInstances.end ()) {
	return JS_EXCEPTION;
    }

    int id = 0;

    JS_ToInt32 (ctx, &id, func_data[0]);

    it->second.clearTimeout (id);

    return JS_UNDEFINED;
}

JSValue engine_set_interval (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv, int magic) {
    if (argc < 1) {
	return JS_ThrowTypeError (ctx, "setInterval: no function");
    }

    int delay = 0;

    if (argc > 1) {
	JS_ToInt32 (ctx, &delay, argv[1]);
    }

    JSValue function = argv[0];

    if (!JS_IsFunction (ctx, function)) {
	return JS_ThrowTypeError (ctx, "setInterval: not a function");
    }

    const auto it = engineInstances.find (magic);

    if (it == engineInstances.end ()) {
	return JS_ThrowInternalError (ctx, "setInterval: the wallpaper is gone");
    }

    // a negative delay would wrap around to one that never comes
    int id = it->second.reserveNextIntervalId (function, std::max (delay, 0));

    JSValue args[] = { JS_NewInt32 (ctx, id) };

    return JS_NewCFunctionData (ctx, engine_stop_interval, 2, magic, 1, args);
}

JSValue engine_set_timeout (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv, int magic) {
    if (argc < 1) {
	return JS_ThrowTypeError (ctx, "setTimeout: no function");
    }

    int delay = 0;

    if (argc > 1) {
	JS_ToInt32 (ctx, &delay, argv[1]);
    }

    JSValue function = argv[0];

    if (!JS_IsFunction (ctx, function)) {
	return JS_ThrowTypeError (ctx, "setTimeout: not a function");
    }

    const auto it = engineInstances.find (magic);

    if (it == engineInstances.end ()) {
	return JS_ThrowInternalError (ctx, "setTimeout: the wallpaper is gone");
    }

    // a negative delay would wrap around to one that never comes
    int id = it->second.reserveNextTimeoutId (function, std::max (delay, 0));

    JSValue args[] = { JS_NewInt32 (ctx, id) };

    return JS_NewCFunctionData (ctx, engine_stop_timeout, 2, magic, 1, args);
}

JSValue engine_get_canvas_size (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);
    const auto& scene = engine.getScene ();

    return engine.newVector ({ static_cast<float> (scene.getWidth ()), static_cast<float> (scene.getHeight ()) });
}

JSValue engine_register_audio_buffers (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    int resolution = 16;

    if (argc > 0) {
	JS_ToInt32 (ctx, &resolution, argv[0]);
    }

    return engineOf (ctx).getEngineObject ().registerAudioBuffers (resolution);
}

/** engine.isRunningInEditor (): never, this is the wallpaper itself */
JSValue engine_is_running_in_editor (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    return JS_FALSE;
}

EngineObject::EngineObject (ScriptEngine& engine, Render::Wallpapers::CScene& scene) :
    m_scene (scene), m_engine (engine), m_instanceId (++EngineInstanceId), m_classId (0) {
    // setTimeout and setInterval find their engine here by the id they carry
    engineInstances.emplace (this->m_instanceId, *this);
    this->m_definition = { .class_name = "IEngine" };
    JS_NewClassID (this->m_engine.getRuntime (), &this->m_classId);
    JS_NewClass (this->m_engine.getRuntime (), this->m_classId, &this->m_definition);
    this->m_instance = JS_NewObjectClass (this->m_engine.getContext (), this->m_classId);

    JS_DupValue (this->m_engine.getContext (), this->m_instance);

    // set properties
    JS_SetOpaque (this->m_instance, this);
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "frametime"),
	JS_NewCFunction (this->m_engine.getContext (), engine_get_frametime, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), engine_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "runtime"),
	JS_NewCFunction (this->m_engine.getContext (), engine_get_runtime, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), engine_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "timeOfDay"),
	JS_NewCFunction (this->m_engine.getContext (), engine_get_daytime, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), engine_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyValueStr (
	this->m_engine.getContext (), this->m_instance, "AUDIO_RESOLUTION_16",
	JS_NewInt32 (this->m_engine.getContext (), 16), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyValueStr (
	this->m_engine.getContext (), this->m_instance, "AUDIO_RESOLUTION_32",
	JS_NewInt32 (this->m_engine.getContext (), 32), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyValueStr (
	this->m_engine.getContext (), this->m_instance, "AUDIO_RESOLUTION_64",
	JS_NewInt32 (this->m_engine.getContext (), 64), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyValueStr (
	this->m_engine.getContext (), this->m_instance, "setInterval",
	JS_NewCFunctionMagic (
	    this->m_engine.getContext (), engine_set_interval, "setInterval", 2, JS_CFUNC_generic_magic,
	    this->m_instanceId
	),
	JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyValueStr (
	this->m_engine.getContext (), this->m_instance, "setTimeout",
	JS_NewCFunctionMagic (
	    this->m_engine.getContext (), engine_set_timeout, "setTimeout", 2, JS_CFUNC_generic_magic,
	    this->m_instanceId
	),
	JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyValueStr (
	this->m_engine.getContext (), this->m_instance, "openUserShortcut",
	JS_NewCFunction (this->m_engine.getContext (), engine_open_user_shortcut, "openUserShortcut", 0),
	JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "canvasSize"),
	JS_NewCFunction (this->m_engine.getContext (), engine_get_canvas_size, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), engine_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyValueStr (
	this->m_engine.getContext (), this->m_instance, "registerAudioBuffers",
	JS_NewCFunction (this->m_engine.getContext (), engine_register_audio_buffers, "registerAudioBuffers", 1),
	JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyValueStr (
	this->m_engine.getContext (), this->m_instance, "isRunningInEditor",
	JS_NewCFunction (this->m_engine.getContext (), engine_is_running_in_editor, "isRunningInEditor", 0),
	JS_PROP_ENUMERABLE
    );
    // TODO: ADD THE REST OF THE DEFINITION!
}

EngineObject::~EngineObject () {
    // clear all the timeouts and intervals
    for (const auto& [id, timeout] : this->m_timeouts) {
	JS_FreeValue (this->m_engine.getContext (), timeout.callback);
    }
    for (const auto& [id, interval] : this->m_intervals) {
	JS_FreeValue (this->m_engine.getContext (), interval.callback);
    }

    for (const auto& buffers : this->m_audioBuffers) {
	JS_FreeValue (this->m_engine.getContext (), buffers.value);
    }

    engineInstances.erase (this->m_instanceId);
    this->m_intervals.clear ();
    this->m_timeouts.clear ();

    JS_FreeValue (this->m_engine.getContext (), this->m_instance);
}

/** For a callback that runs later: makes the script running now the running one again, so thisLayer is its layer */
static std::function<void ()> comeBackTo (ScriptEngine& engine) {
    ScriptEngine::LoadedModule* module = engine.getRunningModule ();

    return [&engine, module] {
	if (module != nullptr) {
	    engine.enterModule (*module);
	}
    };
}

uint32_t EngineObject::reserveNextTimeoutId (JSValue function, uint64_t duration) {
    const auto id = ++this->m_nextTimeoutId;

    this->m_timeouts[id] = Timeout { .callback = JS_DupValue (this->m_engine.getContext (), function),
				     .duration = std::chrono::milliseconds (duration),
				     .next = std::chrono::steady_clock::now () + std::chrono::milliseconds (duration),
				     .enter = comeBackTo (this->m_engine) };

    return id;
}

uint32_t EngineObject::reserveNextIntervalId (JSValue function, uint64_t duration) {
    const auto id = ++this->m_nextIntervalId;

    this->m_intervals[id]
	= Timeout { .callback = JS_DupValue (this->m_engine.getContext (), function),
		    .duration = std::chrono::milliseconds (duration),
		    .next = std::chrono::steady_clock::now () + std::chrono::milliseconds (duration),
		    .enter = comeBackTo (this->m_engine) };

    return id;
}

void EngineObject::clearInterval (uint32_t id) {
    const auto it = this->m_intervals.find (id);

    if (it == this->m_intervals.end ()) {
	return;
    }

    JS_FreeValue (this->getEngine ().getContext (), it->second.callback);

    this->m_intervals.erase (id);
}

void EngineObject::clearTimeout (uint32_t id) {
    const auto it = this->m_timeouts.find (id);

    if (it == this->m_timeouts.end ()) {
	return;
    }

    JS_FreeValue (this->getEngine ().getContext (), it->second.callback);

    this->m_timeouts.erase (id);
}

JSValue EngineObject::registerAudioBuffers (int resolution) {
    JSContext* ctx = this->m_engine.getContext ();
    // the recorder has spectra of 16, 32 and 64 bands
    resolution = resolution <= 16 ? 16 : resolution <= 32 ? 32 : 64;

    JSValue buffers = JS_NewObject (ctx);
    JSValue length = JS_NewInt32 (ctx, resolution);

    // the recorder mixes both channels, so left, right and average hold the same spectrum
    for (const char* name : { "left", "right", "average" }) {
	JS_SetPropertyStr (ctx, buffers, name, JS_NewTypedArray (ctx, 1, &length, JS_TYPED_ARRAY_FLOAT32));
    }

    JS_SetPropertyStr (ctx, buffers, "resolution", length);
    this->m_audioBuffers.push_back ({ .resolution = resolution, .value = JS_DupValue (ctx, buffers) });

    return buffers;
}

void EngineObject::updateAudioBuffers () {
    JSContext* ctx = this->m_engine.getContext ();
    const auto& recorder = this->m_scene.getAudioContext ().getRecorder ();

    for (const auto& buffers : this->m_audioBuffers) {
	const float* spectrum = recorder.audio64;

	if (buffers.resolution == 16) {
	    spectrum = recorder.audio16;
	} else if (buffers.resolution == 32) {
	    spectrum = recorder.audio32;
	}

	for (const char* name : { "left", "right", "average" }) {
	    JSValue array = JS_GetPropertyStr (ctx, buffers.value, name);
	    size_t offset = 0, length = 0, elementSize = 0;
	    JSValue arrayBuffer = JS_GetTypedArrayBuffer (ctx, array, &offset, &length, &elementSize);
	    size_t size = 0;
	    uint8_t* data = JS_IsException (arrayBuffer) ? nullptr : JS_GetArrayBuffer (ctx, &size, arrayBuffer);

	    // a script may have replaced the array: only fill a float array of the registered size
	    if (data != nullptr && elementSize == sizeof (float)
		&& length == static_cast<size_t> (buffers.resolution) * sizeof (float) && offset + length <= size) {
		std::memcpy (data + offset, spectrum, length);
	    } else if (JS_IsException (arrayBuffer)) {
		JS_FreeValue (ctx, JS_GetException (ctx));
	    }

	    JS_FreeValue (ctx, arrayBuffer);
	    JS_FreeValue (ctx, array);
	}
    }
}

void EngineObject::tick () {
    JSContext* ctx = this->m_engine.getContext ();
    const auto now = std::chrono::steady_clock::now ();

    this->updateAudioBuffers ();

    // collect what is due first: callbacks may set or clear timers, which changes the maps
    std::vector<uint32_t> dueIntervals;
    std::vector<uint32_t> dueTimeouts;
    const auto run = [this, ctx] (JSValue callback, const std::function<void ()>& enter, const char* context) {
	enter ();
	const JSValue result = JS_Call (ctx, callback, JS_NULL, 0, nullptr);
	if (JS_IsException (result)) {
	    this->m_engine.logException (context);
	}
	JS_FreeValue (ctx, result);
    };

    for (const auto& [id, interval] : this->m_intervals) {
	if (interval.next <= now) {
	    dueIntervals.push_back (id);
	}
    }

    for (const auto& [id, timeout] : this->m_timeouts) {
	if (timeout.next <= now) {
	    dueTimeouts.push_back (id);
	}
    }

    for (const auto id : dueIntervals) {
	const auto it = this->m_intervals.find (id);

	// cleared by an earlier callback
	if (it == this->m_intervals.end ()) {
	    continue;
	}

	it->second.next = now + it->second.duration;
	// own reference: the callback may clear its own interval while it runs
	JSValue callback = JS_DupValue (ctx, it->second.callback);
	run (callback, it->second.enter, "setInterval");
	JS_FreeValue (ctx, callback);
    }

    for (const auto id : dueTimeouts) {
	const auto it = this->m_timeouts.find (id);

	if (it == this->m_timeouts.end ()) {
	    continue;
	}

	JSValue callback = it->second.callback;
	const auto enter = std::move (it->second.enter);
	this->m_timeouts.erase (it);
	run (callback, enter, "setTimeout");
	JS_FreeValue (ctx, callback);
    }
}
