#include "ScriptEngine.h"

#include "Adapters/ScriptableObjectAdapter.h"
#include "ScriptPropertiesObject.h"
#include "ScriptableObject.h"
#include "TextureAnimation.h"
#include "VideoTexture.h"
#include "WallpaperEngine/Assets/AssetLoadException.h"
#include "WallpaperEngine/Audio/AudioContext.h"
#include "WallpaperEngine/Audio/Drivers/Recorders/PlaybackRecorder.h"
#include "WallpaperEngine/Data/Model/KeyframeAnimation.h"
#include "WallpaperEngine/Data/Model/Property.h"
#include "WallpaperEngine/Data/Utils/ScopeGuard.h"
#include "WallpaperEngine/Logging/Log.h"
#include "WallpaperEngine/Render/CObject.h"
#include "WallpaperEngine/Render/Objects/CSound.h"
#include "WallpaperEngine/Render/Wallpapers/CScene.h"
#include "WallpaperEngine/Scripting/Builtins.generated.h"
#include "quickjs.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstring>
#include <ctime>
#include <future>
#include <glm/gtc/type_ptr.hpp>
#include <optional>
#include <poll.h>
#include <ranges>
#include <regex>
#include <signal.h>
#include <spawn.h>
#include <sstream>
#include <string_view>
#include <sys/wait.h>
#include <tuple>
#include <unistd.h>
#include <vector>

namespace WallpaperEngine::Render::Objects {
class CSound;
}
using namespace WallpaperEngine::Scripting;
using namespace WallpaperEngine::Data::Model;

extern char** environ;
extern float g_Time;
extern float g_TimeLast;

void scriptengine_dump (JSContext* ctx, JSValueConst obj) {
    JSPropertyEnum* props;
    uint32_t len;

    if (JS_GetOwnPropertyNames (ctx, &props, &len, obj, JS_GPN_STRING_MASK | JS_GPN_SYMBOL_MASK) < 0) {
	return;
    }

    for (uint32_t i = 0; i < len; ++i) {
	const char* name = JS_AtomToCString (ctx, props[i].atom);

	JSValue val = JS_GetProperty (ctx, obj, props[i].atom);

	const char* value_str = JS_ToCString (ctx, val);

	printf ("%s = %s\n", name, value_str ? value_str : "<non-string>");

	JS_FreeCString (ctx, value_str);
	JS_FreeValue (ctx, val);
	JS_FreeCString (ctx, name);
    }

    js_free (ctx, props);
}

JSModuleDef* WallpaperEngine::Scripting::loadBuiltinModule (JSContext* ctx, const char* module, void* opaque) {
    const auto it = std::ranges::find (SCENE_SCRIPT_MODULES, std::string_view (module), [] (const auto& entry) {
	return entry.first;
    });

    if (it == std::end (SCENE_SCRIPT_MODULES)) {
	JS_ThrowReferenceError (ctx, "could not load module '%s'", module);
	return nullptr;
    }

    // the context keeps the compiled module by name, so this runs once per module
    const JSValue compiled = JS_Eval (
	ctx, it->second.data (), it->second.size (), module, JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY
    );

    if (JS_IsException (compiled)) {
	return nullptr;
    }

    auto* definition = static_cast<JSModuleDef*> (JS_VALUE_GET_PTR (compiled));
    JS_FreeValue (ctx, compiled);
    return definition;
}

JSValue ScriptEngine::dynamicToJs (DynamicValue& value) const {
    switch (value.getType ()) {
	case DynamicValue::Null:
	    return JS_NULL;
	case DynamicValue::String:
	    return JS_NewString (this->m_context, value.getString ().c_str ());
	case DynamicValue::Float:
	    return JS_NewFloat64 (this->m_context, value.getFloat ());
	case DynamicValue::Int:
	    return JS_NewInt32 (this->m_context, value.getInt ());
	case DynamicValue::Boolean:
	    return JS_NewBool (this->m_context, value.getBool ());
	case DynamicValue::Vec2:
	    return this->newVector (value.getVec2 ());
	case DynamicValue::Vec3:
	    return this->newVector (value.getVec3 ());
	case DynamicValue::Vec4:
	    return this->newVector (value.getVec4 ());
	default:
	    return JS_UNDEFINED;
    }
}

JSValue ScriptEngine::newVector (std::initializer_list<float> components) const {
    // Vec2, Vec3 and Vec4 are the classes builtins.js defines
    const std::string name = "Vec" + std::to_string (components.size ());
    const JSValue constructor = JS_GetPropertyStr (this->m_context, this->m_globalThis, name.c_str ());
    ScopeGuard guard ([this, constructor] { JS_FreeValue (this->m_context, constructor); });
    JSValue args[4];
    int count = 0;

    for (const float component : components) {
	if (count < 4) {
	    args[count++] = JS_NewFloat64 (this->m_context, component);
	}
    }

    return JS_CallConstructor (this->m_context, constructor, count, args);
}

JSValue ScriptEngine::newVector (const glm::vec2& value) const { return this->newVector ({ value.x, value.y }); }

JSValue ScriptEngine::newVector (const glm::vec3& value) const {
    return this->newVector ({ value.x, value.y, value.z });
}

JSValue ScriptEngine::newVector (const glm::vec4& value) const {
    return this->newVector ({ value.x, value.y, value.z, value.w });
}

JSValue ScriptEngine::newMatrix (const glm::mat4& value) const {
    // Mat4 is the class builtins.js defines; its m holds the matrix column by column, as glm does
    const JSValue constructor = JS_GetPropertyStr (this->m_context, this->m_globalThis, "Mat4");
    const JSValue matrix = JS_CallConstructor (this->m_context, constructor, 0, nullptr);
    JS_FreeValue (this->m_context, constructor);

    if (JS_IsException (matrix)) {
	return matrix;
    }

    const JSValue components = JS_NewArray (this->m_context);
    const float* values = glm::value_ptr (value);

    for (uint32_t i = 0; i < 16; i++) {
	JS_SetPropertyUint32 (this->m_context, components, i, JS_NewFloat64 (this->m_context, values[i]));
    }

    JS_SetPropertyStr (this->m_context, matrix, "m", components);
    return matrix;
}

void WallpaperEngine::Scripting::jsToDynamicValue (JSContext* ctx, JSValue val, DynamicValue& source) {
    if (JS_IsException (val)) {
	return;
    }

    // scalar types returned directly
    int tag = JS_VALUE_GET_TAG (val);

    if (tag == JS_TAG_UNDEFINED || tag == JS_TAG_UNINITIALIZED || tag == JS_TAG_NULL) {
	source.update (DynamicValue::UpdateSource::Script);
	return;
    }

    if (tag == JS_TAG_INT) {
	source.update (JS_VALUE_GET_INT (val), DynamicValue::UpdateSource::Script);
	return;
    }

    if (tag == JS_TAG_BOOL) {
	source.update (static_cast<bool> (JS_VALUE_GET_BOOL (val)), DynamicValue::UpdateSource::Script);
	return;
    }

    if (JS_TAG_IS_FLOAT64 (tag)) {
	source.update (static_cast<float> (JS_VALUE_GET_FLOAT64 (val)), DynamicValue::UpdateSource::Script);
	return;
    }

    if (tag == JS_TAG_STRING) {
	const char* str = JS_ToCString (ctx, val);
	source.update (str == nullptr ? "" : str, DynamicValue::UpdateSource::Script);
	JS_FreeCString (ctx, str);
	return;
    }

    // look into the object and extract x/y/z/w properties
    if (tag == JS_TAG_OBJECT) {
	JSValue x = JS_GetPropertyStr (ctx, val, "x");
	JSValue y = JS_GetPropertyStr (ctx, val, "y");
	JSValue z = JS_GetPropertyStr (ctx, val, "z");
	JSValue w = JS_GetPropertyStr (ctx, val, "w");
	ScopeGuard guard ([=] {
	    JS_FreeValue (ctx, x);
	    JS_FreeValue (ctx, y);
	    JS_FreeValue (ctx, z);
	    JS_FreeValue (ctx, w);
	});

	// no vector (an array, {}, a layer): the target keeps its value; throwing here unwound through QuickJS' C
	// frames from setCameraTransforms () and ended the wallpaper from a property script's return value
	if (!JS_IsNumber (x) || !JS_IsNumber (y)) {
	    return;
	}

	double xVal = 0.0f, yVal = 0.0f, zVal = 0.0f, wVal = 0.0f;

	JS_ToFloat64 (ctx, &xVal, x);
	JS_ToFloat64 (ctx, &yVal, y);

	if (!JS_IsNumber (z)) {
	    source.update (glm::vec2 (xVal, yVal), DynamicValue::UpdateSource::Script);
	    return;
	}

	JS_ToFloat64 (ctx, &zVal, z);

	if (!JS_IsNumber (w)) {
	    source.update (glm::vec3 (xVal, yVal, zVal), DynamicValue::UpdateSource::Script);
	    return;
	}

	JS_ToFloat64 (ctx, &wVal, w);
	source.update (glm::vec4 (xVal, yVal, zVal, wVal), DynamicValue::UpdateSource::Script);
    }
}

void ScriptEngine::jsToDynamic (JSValue value, DynamicValue& target) const {
    jsToDynamicValue (this->m_context, value, target);
}

std::shared_ptr<Render::TextureAnimation> ScriptEngine::getPropertyAnimation (DynamicValue& value) {
    if (const auto known = this->m_propertyAnimations.find (&value); known != this->m_propertyAnimations.end ()) {
	return known->second;
    }

    // the time advanceAnimations moves the timelines on
    auto playback = takeOverTimeline (value, [] { return static_cast<double> (g_Time); });

    return this->m_propertyAnimations.emplace (&value, std::move (playback)).first->second;
}

std::shared_ptr<WallpaperEngine::Render::TextureAnimation>
WallpaperEngine::Scripting::takeOverTimeline (DynamicValue& value, std::function<double ()> renderTime) {
    const auto& animation = *value.getAnimation ();
    // every frame of the timeline shows for one frame of its frame rate; a broken scene may give any length
    // shortcut: getFrame () wraps around as in a loop, also in single and mirror mode, until a script needs those
    const auto frames = static_cast<size_t> (std::max (1.0f, std::min (std::round (animation.length), 100000.0f)));
    // the timeline's own time, 0 until its first frame: the playback goes on from where the timeline is instead of
    // jumping to the render time, which counts from the program's start
    // the value outlives the playback: both belong to the scene, and only the scene's scripts and frames read it
    auto playback = std::make_shared<Render::TextureAnimation> (
	std::vector<double> (frames, 1.0 / animation.fps),
	[&value, renderTime = std::move (renderTime)] {
	    const auto start = value.getAnimationStart ();
	    return start.has_value () ? renderTime () - *start : 0.0;
	},
	animation.mode == Data::Model::KeyframeAnimation::Mode::Single
    );

    // a timeline that starts paused waits on its first frame for the script's play ()
    if (animation.startPaused) {
	playback->stop ();
    }

    // the property follows the script's playback from now on, single and mirror mode run on from its time
    value.setAnimationClock ([playback] { return static_cast<float> (playback->elapsed ()); });
    return playback;
}

ScriptEngine::ScriptEngine (Wallpapers::CScene& scene, Media::MediaSource& mediaSource) :
    m_scene (scene), m_mediaSource (mediaSource) {
    // a song that was playing before the scene loaded sends no cover event until its cover changes
    this->m_coverColors = this->readCoverColors ();
    this->m_unregisterMediaUpdateCallback
	= mediaSource.addMetadataListener ([this] (const Media::MediaSource::MediaInfo& info) {
	      this->notifyMediaUpdate (info, false);
	  });

    this->m_unregisterAlbumArtUpdateCallback
	= mediaSource.addAlbumArtListener ([this] (const Media::MediaSource::MediaInfo& info) {
	      // players announce the cover again on other changes (an album title, Chromium before it wrote the new
	      // picture): the thumbnail event goes out when the colours change
	      // shortcut: two covers with exactly the same five colours count as one, until a script must tell them
	      // apart
	      auto colors = this->readCoverColors ();
	      const bool changed = colors != this->m_coverColors;

	      this->m_coverColors = std::move (colors);
	      this->notifyMediaUpdate (info, changed);
	  });

    this->m_runtime = JS_NewRuntime ();

    if (!this->m_runtime) {
	sLog.exception ("ScriptEngine: Failed to create JS runtime");
    }

    // debug leaks on termination
    JS_SetDumpFlags (this->m_runtime, JS_DUMP_LEAKS);

    this->m_context = JS_NewContext (this->m_runtime);

    if (!this->m_context) {
	JS_FreeRuntime (this->m_runtime);
	sLog.exception ("ScriptEngine: Failed to create JS context");
    }

    this->m_globalThis = JS_GetGlobalObject (this->m_context);
    // lets functions the scripts call find their way back to this engine
    JS_SetContextOpaque (this->m_context, this);

    registerVideoTexture (this->m_context);
    registerTextureAnimation (this->m_context);

    this->m_adapters = {
	.object
	= std::unique_ptr<Adapters::ScriptableObjectAdapter> (new Adapters::ScriptableObjectAdapter (*this, "ILayer")),
    };

    this->m_engineObject = std::make_unique<EngineObject> (*this, scene);
    this->m_inputObject = std::make_unique<InputObject> (*this, scene);
    this->m_sceneObject = std::make_unique<SceneObject> (*this, scene);
    this->m_consoleObject = std::make_unique<ConsoleObject> (*this, scene);
    this->m_scriptPropertiesObject = std::make_unique<ScriptPropertiesObject> (*this, scene);

    JS_SetModuleLoaderFunc (this->m_runtime, nullptr, loadBuiltinModule, nullptr);
    // setup scene objects and other things
    this->installBuiltins ();
    // add engine to the global
    JS_DefinePropertyValueStr (
	this->m_context, this->m_globalThis, "engine", this->m_engineObject->getInstance (), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyValueStr (
	this->m_context, this->m_globalThis, "input", this->m_inputObject->getInstance (), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyValueStr (
	this->m_context, this->m_globalThis, "thisScene", this->m_sceneObject->getInstance (), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyValueStr (
	this->m_context, this->m_globalThis, "console", this->m_consoleObject->getInstance (), JS_PROP_C_W_E
    );
    JS_DefinePropertyValueStr (
	this->m_context, this->m_globalThis, "shared", JS_NewObject (this->m_context), JS_PROP_ENUMERABLE
    );
}

ScriptEngine::~ScriptEngine () {
    this->m_unregisterMediaUpdateCallback ();
    this->m_unregisterAlbumArtUpdateCallback ();

    for (const auto& module : this->m_scriptModules | std::views::values) {
	JS_FreeValue (this->m_context, module.module);
    }

    for (const auto& layer : this->m_layerObjects | std::views::values) {
	JS_FreeValue (this->m_context, layer);
    }

    JS_FreeValue (this->m_context, this->m_globalThis);

    this->m_adapters.object.reset ();

    this->m_consoleObject.reset ();
    this->m_engineObject.reset ();
    this->m_inputObject.reset ();
    this->m_sceneObject.reset ();
    this->m_scriptPropertiesObject.reset ();
    this->m_scriptModules.clear ();

    if (this->m_context) {
	JS_FreeContext (this->m_context);
    }
    if (this->m_runtime) {
	JS_FreeRuntime (this->m_runtime);
    }
}

void ScriptEngine::logScriptMessage (const std::string& message, bool error) {
    // bounded, so a script printing a changing value every frame can't grow it forever either
    static constexpr size_t maxMessages = 256;

    if (this->m_loggedMessages.size () > maxMessages || !this->m_loggedMessages.insert (message).second) {
	return;
    }

    if (this->m_loggedMessages.size () > maxMessages) {
	sLog.out ("ScriptEngine: too many script messages, further ones are not shown");
    } else if (error) {
	sLog.error (message);
    } else {
	sLog.out (message);
    }
}

void ScriptEngine::logException (const char* context) {
    const JSValue exception = JS_GetException (this->m_context);
    const char* text = JS_ToCString (this->m_context, exception);
    ScopeGuard guard ([this, exception, text] {
	JS_FreeCString (this->m_context, text);
	JS_FreeValue (this->m_context, exception);
    });

    if (text == nullptr) {
	// an exception whose text can't be read leaves one of its own behind
	JS_FreeValue (this->m_context, JS_GetException (this->m_context));
	return;
    }

    this->logScriptMessage (std::string ("ScriptEngine [") + context + "]: " + text, true);
}

void ScriptEngine::installBuiltins () {
    if (this->m_builtinsInstalled || !this->m_context) {
	return;
    }

    JSValue result = JS_Eval (
	this->m_context, SCENE_SCRIPT_BUILTINS, strlen (SCENE_SCRIPT_BUILTINS), "<scene-script-builtins>",
	JS_EVAL_TYPE_GLOBAL
    );
    if (JS_IsException (result)) {
	this->logException ("installBuiltins");
    }
    JS_FreeValue (this->m_context, result);

    // text layer scripts run as plain scripts and can't `import`; expose the built-in modules for them
    static constexpr const char* bridge = "import * as WEMath from 'WEMath';\n"
					  "import * as WEColor from 'WEColor';\n"
					  "import * as WEVector from 'WEVector';\n"
					  "globalThis.__weModules = { WEMath, WEColor, WEVector };\n";
    JSValue bridged = JS_Eval (this->m_context, bridge, strlen (bridge), "<we-modules>", JS_EVAL_TYPE_MODULE);
    if (JS_IsException (bridged)) {
	this->logException ("installBuiltins (modules)");
    }
    JS_FreeValue (this->m_context, bridged);
    this->m_builtinsInstalled = true;
}

// ---------------------------------------------------------------------------
// Layer-script API (Phase 2)
// ---------------------------------------------------------------------------

namespace {
/**
 * Text layer scripts are wrapped into a function, where ES module imports are a syntax error. Turn them into
 * plain variables bound to the built-in modules (installed as globalThis.__weModules), e.g.
 *   import * as WEMath from 'WEMath';  →  var WEMath = …['WEMath'];
 *   import { mix, clamp as c } from 'WEMath';  →  var mix = ….mix, c = ….clamp;
 */
std::string rewriteModuleImports (const std::string& source) {
    static const std::regex statement (
	R"re(\bimport\s+(?:(\*\s*as\s+[A-Za-z_$][\w$]*)|(\{[^}]*\})|([A-Za-z_$][\w$]*))?\s*(?:from\s*)?['"]([^'"]+)['"]\s*;?)re"
    );
    std::string result;
    auto last = source.cbegin ();
    for (auto it = std::sregex_iterator (source.begin (), source.end (), statement); it != std::sregex_iterator ();
	 ++it) {
	const auto& match = *it;
	result.append (last, match[0].first);
	last = match[0].second;
	const std::string module = "((globalThis.__weModules || {})['" + match[4].str () + "'] || {})";
	if (match[1].matched) {
	    const std::string name = match[1].str ().substr (match[1].str ().find_last_of (" \t*") + 1);
	    result += "var " + name + " = " + module + ";";
	} else if (match[2].matched) {
	    static const std::regex binding (R"re(([A-Za-z_$][\w$]*)(?:\s+as\s+([A-Za-z_$][\w$]*))?)re");
	    const std::string list = match[2].str ();
	    std::string declarations;
	    for (auto b = std::sregex_iterator (list.begin (), list.end (), binding); b != std::sregex_iterator ();
		 ++b) {
		const std::string imported = (*b)[1].str ();
		const std::string local = (*b)[2].matched ? (*b)[2].str () : imported;
		declarations += (declarations.empty () ? "var " : ", ") + local + " = " + module + "." + imported;
	    }
	    result += declarations.empty () ? "" : declarations + ";";
	} else if (match[3].matched) {
	    result += "var " + match[3].str () + " = " + module + ".default;";
	}
    }
    result.append (last, source.cend ());
    return result;
}
} // namespace

void ScriptEngine::ensureLayerRegistry () {
    if (this->m_layerRegistryReady || !this->m_context) {
	return;
    }
    JSContext* ctx = this->m_context;
    JSValue globalObj = JS_GetGlobalObject (ctx);
    JS_SetPropertyStr (ctx, globalObj, "__textLayers", JS_NewObject (ctx));
    JS_FreeValue (ctx, globalObj);
    this->m_layerRegistryReady = true;
}

ScriptLayerHandle ScriptEngine::createLayerScript (
    const std::string& scriptSource, std::map<std::string, UserSettingUniquePtr>& initialScriptProps,
    const std::string& initialText
) {
    if (!this->m_context) {
	sLog.error ("ScriptEngine: No JS context available");
	return kInvalidLayerHandle;
    }

    this->ensureLayerRegistry ();

    JSContext* ctx = this->m_context;
    JSValue globalObj = JS_GetGlobalObject (ctx);

    // Seed initial scriptProperties and text as temporary globals the IIFE reads.
    JSValue seedProps = JS_NewObject (ctx);

    for (auto& [name, dynVal] : initialScriptProps) {
	JS_SetPropertyStr (ctx, seedProps, name.c_str (), this->dynamicToJs (*dynVal->value));
    }

    JS_SetPropertyStr (ctx, globalObj, "__layerSeedProps", seedProps);
    JS_SetPropertyStr (ctx, globalObj, "__layerSeedText", JS_NewString (ctx, initialText.c_str ()));

    const ScriptLayerHandle id = this->m_nextLayerId++;

    // Same stripping logic as evaluate(): WE scripts come as ES6 modules but
    // QuickJS is easier to drive as plain script evaluation.
    std::string body = scriptSource;
    size_t pos;
    while ((pos = body.find ("'use strict';")) != std::string::npos) {
	body.erase (pos, 13);
    }
    while ((pos = body.find ("\"use strict\";")) != std::string::npos) {
	body.erase (pos, 13);
    }
    while ((pos = body.find ("export ")) != std::string::npos) {
	body.erase (pos, 7);
    }
    body = rewriteModuleImports (body);

    // The IIFE gives every layer its own closure for top-level vars and
    // functions, so two layers that both define `function update()` or a
    // top-level `var scriptProperties` don't clobber each other. Lifecycle
    // hooks are captured into globalThis.__textLayers[id] so tick/destroy can
    // reach them later. `typeof init === 'function'` is safe even when
    // `init` was never declared — bare-identifier `typeof` never throws.
    std::ostringstream wrapper;
    wrapper
	<< "(function() {\n"
	<< "  var __id = " << id << ";\n"
	<< "  var __props = Object.assign({}, globalThis.__layerSeedProps || {});\n"
	<< "  var thisLayer = { text: String(globalThis.__layerSeedText || '') };\n"
	// the global one is the layer of the module that ran last
	<< "  var thisObject = thisLayer;\n"
	<< "  var thisScene = {\n"
	<< "    get time()        { var c = globalThis.__sceneCtx; return c ? c.time : 0; },\n"
	<< "    get currentTime() { var c = globalThis.__sceneCtx; return c ? c.time : 0; },\n"
	<< "    get dt()          { var c = globalThis.__sceneCtx; return c ? c.dt   : 0; },\n"
	<< "    get fps()         { var c = globalThis.__sceneCtx; return c ? c.fps  : 60; },\n"
	<< "  };\n"
	// Minimal WE `engine` shim. Real Wallpaper Engine exposes a broad API
	// (media events, audio buffer, user input); we provide just enough for
	// the common built-in text scripts to run without ReferenceError.
	// `frametime` is the per-frame delta in seconds (what InsertFPS reads).
	<< "  var engine = {\n"
	<< "    get frametime() { var c = globalThis.__sceneCtx; return c ? c.dt : 0; },\n"
	<< "    get time()      { var c = globalThis.__sceneCtx; return c ? c.time : 0; },\n"
	<< "  };\n"
	<< "  function createScriptProperties() {\n"
	<< "    var builder = {\n"
	<< "      addSlider:   function(o){ if (!(o.name in __props)) __props[o.name] = o.value; return builder; },\n"
	<< "      addCheckbox: function(o){ if (!(o.name in __props)) __props[o.name] = o.value; return builder; },\n"
	<< "      addCombo:    function(o){ if (!(o.name in __props)) __props[o.name] = o.value; return builder; },\n"
	<< "      addColor:    function(o){ if (!(o.name in __props)) __props[o.name] = o.value; return builder; },\n"
	<< "      addText:     function(o){ if (!(o.name in __props)) __props[o.name] = o.value; return builder; },\n"
	<< "      finish:      function(){ return __props; }\n"
	<< "    };\n"
	<< "    return builder;\n"
	<< "  }\n"
	// the script gets a scope of its own, so it may declare thisLayer, thisObject, thisScene or engine itself
	<< "  (function() {\n"
	<< body
	<< "\n"
	// `_tick` wraps the user's `update()` so both WE text conventions work:
	//   A) `export function update() { thisLayer.text = …; }` (mutates in place)
	//   B) `export function update(value) { …; return value; }` (returns new text)
	// We pass the current text in, and if the return value is a string we
	// adopt it as the new `thisLayer.text`. Non-string / undefined return
	// leaves `thisLayer.text` as whatever the function assigned itself.
	<< "  globalThis.__textLayers[__id] = {\n"
	<< "    thisLayer: thisLayer,\n"
	<< "    thisScene: thisScene,\n"
	<< "    _init:    (typeof init    === 'function') ? init    : null,\n"
	<< "    _destroy: (typeof destroy === 'function') ? destroy : null,\n"
	<< "    _tick:    (typeof update  === 'function')\n"
	<< "              ? function() {\n"
	<< "                  var r = update(thisLayer.text);\n"
	<< "                  if (typeof r === 'string') thisLayer.text = r;\n"
	<< "                }\n"
	<< "              : null,\n"
	<< "    _scriptProperties: (typeof scriptProperties !== 'undefined') ? scriptProperties : __props\n"
	<< "  };\n"
	<< "  })();\n"
	<< "})();\n";

    const std::string evalScript = wrapper.str ();
    JSValue result = JS_Eval (ctx, evalScript.c_str (), evalScript.size (), "<layer-script>", JS_EVAL_TYPE_GLOBAL);

    // Unset seeds so they don't leak into the next createLayerScript call.
    JS_SetPropertyStr (ctx, globalObj, "__layerSeedProps", JS_UNDEFINED);
    JS_SetPropertyStr (ctx, globalObj, "__layerSeedText", JS_UNDEFINED);
    JS_FreeValue (ctx, globalObj);

    if (JS_IsException (result)) {
	this->logException ("createLayerScript");
	JS_FreeValue (ctx, result);
	return kInvalidLayerHandle;
    }
    JS_FreeValue (ctx, result);

    this->m_layerInitialized[id] = false;
    return id;
}

void ScriptEngine::tickLayer (ScriptLayerHandle handle, double time, double deltaTime, double fps) {
    if (!this->m_context || handle == kInvalidLayerHandle) {
	return;
    }
    JSContext* ctx = this->m_context;
    JSValue globalObj = JS_GetGlobalObject (ctx);

    JSValue sceneCtx = JS_NewObject (ctx);
    JS_SetPropertyStr (ctx, sceneCtx, "time", JS_NewFloat64 (ctx, time));
    JS_SetPropertyStr (ctx, sceneCtx, "dt", JS_NewFloat64 (ctx, deltaTime));
    JS_SetPropertyStr (ctx, sceneCtx, "fps", JS_NewFloat64 (ctx, fps));
    JS_SetPropertyStr (ctx, globalObj, "__sceneCtx", sceneCtx);

    JSValue layers = JS_GetPropertyStr (ctx, globalObj, "__textLayers");
    JSValue layerObj = JS_GetPropertyUint32 (ctx, layers, static_cast<uint32_t> (handle));
    JS_FreeValue (ctx, layers);

    if (JS_IsUndefined (layerObj) || JS_IsNull (layerObj)) {
	JS_FreeValue (ctx, layerObj);
	JS_FreeValue (ctx, globalObj);
	return;
    }

    auto callHook = [&] (const char* prop, const char* tag) {
	JSValue fn = JS_GetPropertyStr (ctx, layerObj, prop);
	if (JS_IsFunction (ctx, fn)) {
	    JSValue ret = JS_Call (ctx, fn, layerObj, 0, nullptr);
	    if (JS_IsException (ret)) {
		this->logException (tag);
	    }
	    JS_FreeValue (ctx, ret);
	}
	JS_FreeValue (ctx, fn);
    };

    auto it = this->m_layerInitialized.find (handle);
    if (it != this->m_layerInitialized.end () && !it->second) {
	callHook ("_init", "layer.init");
	it->second = true;
    }
    callHook ("_tick", "layer.update");

    JS_FreeValue (ctx, layerObj);
    JS_FreeValue (ctx, globalObj);
}

std::string ScriptEngine::layerText (ScriptLayerHandle handle) {
    if (!this->m_context || handle == kInvalidLayerHandle) {
	return {};
    }
    JSContext* ctx = this->m_context;
    JSValue globalObj = JS_GetGlobalObject (ctx);
    JSValue layers = JS_GetPropertyStr (ctx, globalObj, "__textLayers");
    JSValue layerObj = JS_GetPropertyUint32 (ctx, layers, static_cast<uint32_t> (handle));

    std::string result;
    if (!JS_IsUndefined (layerObj) && !JS_IsNull (layerObj)) {
	JSValue thisLayer = JS_GetPropertyStr (ctx, layerObj, "thisLayer");
	JSValue textVal = JS_GetPropertyStr (ctx, thisLayer, "text");
	if (!JS_IsUndefined (textVal) && !JS_IsNull (textVal)) {
	    const char* cstr = JS_ToCString (ctx, textVal);
	    if (cstr) {
		result.assign (cstr);
		JS_FreeCString (ctx, cstr);
	    }
	}
	JS_FreeValue (ctx, textVal);
	JS_FreeValue (ctx, thisLayer);
    }

    JS_FreeValue (ctx, layerObj);
    JS_FreeValue (ctx, layers);
    JS_FreeValue (ctx, globalObj);
    return result;
}

void ScriptEngine::destroyLayer (ScriptLayerHandle handle) {
    if (!this->m_context || handle == kInvalidLayerHandle) {
	return;
    }
    JSContext* ctx = this->m_context;
    JSValue globalObj = JS_GetGlobalObject (ctx);
    JSValue layers = JS_GetPropertyStr (ctx, globalObj, "__textLayers");
    JSValue layerObj = JS_GetPropertyUint32 (ctx, layers, static_cast<uint32_t> (handle));

    if (!JS_IsUndefined (layerObj) && !JS_IsNull (layerObj)) {
	JSValue fn = JS_GetPropertyStr (ctx, layerObj, "_destroy");
	if (JS_IsFunction (ctx, fn)) {
	    JSValue ret = JS_Call (ctx, fn, layerObj, 0, nullptr);
	    if (JS_IsException (ret)) {
		this->logException ("layer.destroy");
	    }
	    JS_FreeValue (ctx, ret);
	}
	JS_FreeValue (ctx, fn);
    }
    JS_FreeValue (ctx, layerObj);
    JS_FreeValue (ctx, layers);
    JS_FreeValue (ctx, globalObj);

    // Remove the entry from globalThis.__textLayers so GC can reclaim its closures.
    const std::string delScript = "delete globalThis.__textLayers[" + std::to_string (handle) + "];";
    JSValue delResult = JS_Eval (ctx, delScript.c_str (), delScript.size (), "<layer-destroy>", JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException (delResult)) {
	this->logException ("layer.destroy.delete");
    }
    JS_FreeValue (ctx, delResult);

    this->m_layerInitialized.erase (handle);
}

JSValue ScriptEngine::call (JSValue module, int argc, JSValue argv[], const char* name) {
    // a module that failed to load has no exports to look into
    if (!JS_IsObject (module)) {
	return JS_UNDEFINED;
    }

    // check if there's an update method and run it
    JSValue function = JS_GetPropertyStr (this->m_context, module, name);
    ScopeGuard guard ([&] () { JS_FreeValue (this->m_context, function); });

    if (!JS_IsFunction (this->m_context, function)) {
	return JS_UNDEFINED;
    }

    return JS_Call (this->m_context, function, module, argc, argv);
}

void ScriptEngine::enterModule (LoadedModule& module) {
    this->m_runningModule = &module;
    JS_SetPropertyStr (this->m_context, this->m_globalThis, "thisLayer", JS_DupValue (this->m_context, module.layer));
    // the object the script's property belongs to: its layer, as effect and material scripts do not run yet
    JS_SetPropertyStr (this->m_context, this->m_globalThis, "thisObject", JS_DupValue (this->m_context, module.layer));
}

void ScriptEngine::runInit (LoadedModule& module) {
    // a failing init (mostly on a part of the API missing here) leaves the layer as it was: half set up, a script
    // may have hidden its layer for good
    std::vector<std::pair<DynamicValue*, DynamicValue>> before;

    if (const auto* layer = this->m_adapters.object->toObject (module.layer); layer != nullptr) {
	before.reserve (layer->getProperties ().size ());

	for (const auto& entry : layer->getProperties () | std::views::values) {
	    before.emplace_back (&entry.value, entry.value);
	}
    }

    if (!this->runModuleFunction (module, "init")) {
	for (auto& [property, value] : before) {
	    property->update (value, DynamicValue::UpdateSource::Script);
	}
    }
}

void ScriptEngine::runApplyUserProperties (LoadedModule& module) {
    // values as the script reads them: changedUserProperties.music is the combo's value, a slider its number
    JSValue properties = JS_NewObject (this->m_context);

    for (const auto& [name, property] : this->m_scene.getScene ().project.properties) {
	JS_SetPropertyStr (this->m_context, properties, name.c_str (), this->dynamicToJs (*property));
    }

    this->enterModule (module);
    JSValue args[] = { properties };
    JSValue result = this->call (module.module, 1, args, "applyUserProperties");
    ScopeGuard guard ([this, properties, result] () {
	JS_FreeValue (this->m_context, result);
	JS_FreeValue (this->m_context, properties);
    });

    if (JS_IsException (result)) {
	this->logException ((module.name + ".applyUserProperties").c_str ());
    }
}

bool ScriptEngine::runModuleFunction (LoadedModule& module, const char* name) {
    JSValue args[] = { this->dynamicToJs (module.value) };
    JSValue result = this->call (module.module, 1, args, name);
    ScopeGuard guard ([this, args, result] () {
	JS_FreeValue (this->m_context, result);
	JS_FreeValue (this->m_context, args[0]);
    });

    if (JS_IsException (result)) {
	this->logException ((module.name + "." + name).c_str ());
	return false;
    }

    // no return value (or no such function) keeps the value as it is
    if (!JS_IsUndefined (result)) {
	jsToDynamicValue (this->m_context, result, module.value);
    }

    return true;
}

JSValue ScriptEngine::evalModule (const std::string& source, const std::string& name) {
    // evaluating a module yields a promise; its exports (update, init, ...) live in its namespace
    const JSValue compiled = JS_Eval (
	this->m_context, source.c_str (), source.size (), name.c_str (), JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY
    );

    if (JS_IsException (compiled)) {
	this->logException (name.c_str ());
	return JS_UNDEFINED;
    }

    auto* definition = static_cast<JSModuleDef*> (JS_VALUE_GET_PTR (compiled));
    const JSValue evaluated = JS_EvalFunction (this->m_context, compiled);
    ScopeGuard guard ([this, evaluated] { JS_FreeValue (this->m_context, evaluated); });

    if (JS_IsException (evaluated)) {
	this->logException (name.c_str ());
	return JS_UNDEFINED;
    }

    if (JS_PromiseState (this->m_context, evaluated) == JS_PROMISE_REJECTED) {
	JS_Throw (this->m_context, JS_PromiseResult (this->m_context, evaluated));
	this->logException (name.c_str ());
	return JS_UNDEFINED;
    }

    return JS_GetModuleNamespace (this->m_context, definition);
}

void ScriptEngine::queueScript (const std::string& key, DynamicValue& currentValue, ScriptableObject& object) {
    const auto source = currentValue.getScriptSource ();

    if (!source.has_value () || this->m_scriptModules.contains (key)) {
	return;
    }

    auto& module
	= this->m_scriptModules
	      .emplace (
		  key,
		  LoadedModule {
		      .name = key, .value = currentValue, .module = JS_UNDEFINED, .layer = this->getLayer (object) }
	      )
	      .first->second;

    // map entries stay where they are, so the pointer holds while modules are added
    this->m_moduleOrder.push_back (&module);

    // the module's top level already runs as this layer's script: createScriptProperties ().finish () reads the
    // running module's stored values
    LoadedModule* caller = this->m_runningModule;
    this->enterModule (module);
    module.module = this->evalModule (*source, key);

    // a script whose thisScene.createLayer () got here goes on as itself, not as the new layer's script
    if (caller != nullptr) {
	this->enterModule (*caller);
    }
}

JSValue ScriptEngine::getLayer (ScriptableObject& object) {
    auto layer = this->m_layerObjects.find (&object);

    if (layer == this->m_layerObjects.end ()) {
	layer = this->m_layerObjects.emplace (&object, this->m_adapters.object->instantiate (object)).first;
    }

    return layer->second;
}

void ScriptEngine::tick () {
    // run intervals
    this->m_engineObject->tick ();

    // Wallpaper Engine runs every init once the whole scene is loaded and before any update: scripts find and sort
    // every layer there and set up what others read (shared.size = ...). Each runs as its own layer's script. A layer
    // a script creates may add modules on the way: counted loops, as a vector moves its items when it grows
    std::vector<size_t> initializedNow;

    for (size_t index = 0; index < this->m_moduleOrder.size (); index++) {
	auto& module = *this->m_moduleOrder[index];

	if (!module.initialized) {
	    module.initialized = true;
	    this->enterModule (module);
	    this->runInit (module);
	    initializedNow.push_back (index);
	}
    }

    // after init, Wallpaper Engine hands every script the user properties once (a song picked by the user starts here);
    // they never change while running: Wallora restarts the renderer for a new value
    for (const size_t index : initializedNow) {
	this->runApplyUserProperties (*this->m_moduleOrder[index]);
    }

    // a script that just ran its init hears what is playing now: this frame's media update came before the inits, so
    // with the music paused nothing would reach it until the next song or pause (titles stayed empty)
    const auto& media = this->m_mediaSource.getMediaInfo ();
    const bool playing = !media.title.empty () || (media.url.has_value () && !media.url->empty ());

    if (playing && std::ranges::any_of (this->m_moduleOrder, [] (const LoadedModule* module) {
	    return module->initialized && !module->heardMedia;
	})) {
	this->notifyMediaUpdate (media, false);
    }

    for (size_t index = 0; index < this->m_moduleOrder.size (); index++) {
	auto& module = *this->m_moduleOrder[index];

	// added by an update just now: its init comes first, on the next frame
	if (!module.initialized) {
	    continue;
	}

	this->enterModule (module);
	this->runModuleFunction (module, "update");
    }
}

std::optional<Media::CoverColors> ScriptEngine::readCoverColors () const {
    for (const auto& project : this->m_scene.getContext ().getApp ().getBackgrounds () | std::views::values) {
	try {
	    if (auto colors = Media::coverColors (*project->assetLocator->read ("$mediaThumbnail"))) {
		return colors;
	    }
	} catch (Assets::AssetLoadException&) {
	    // no cover right now, or one that is not a local file
	}
    }

    return std::nullopt;
}

void ScriptEngine::notifyMediaUpdate (const Media::MediaSource::MediaInfo& media, bool coverChanged) {
    JSContext* ctx = this->m_context;
    // the position changes every two seconds while a song plays: a title that slides in on mediaPropertiesChanged
    // started over each time
    const auto& last = this->m_lastMedia;
    const bool properties
	= !last || last->title != media.title || last->artist != media.artist || last->album != media.album;
    const bool playback = !last || last->playbackState != media.playbackState;
    const bool timeline = !last || last->position != media.position || last->duration != media.duration;
    const bool thumbnail = !last || coverChanged;

    this->m_lastMedia = media;

    // without a cover: dark greys, with white readable on them
    const auto colors = this->m_coverColors.value_or (
	Media::CoverColors {
	    .primary = glm::vec3 (0.12f),
	    .secondary = glm::vec3 (0.0f),
	    .tertiary = glm::vec3 (0.25f),
	    .text = glm::vec3 (1.0f),
	    .highContrast = glm::vec3 (1.0f),
	}
    );
    JSValue primaryColor = this->newVector (colors.primary);
    JSValue secondaryColor = this->newVector (colors.secondary);
    JSValue tertiaryColor = this->newVector (colors.tertiary);
    JSValue highContrastColor = this->newVector (colors.highContrast);
    JSValue textColor = this->newVector (colors.text);

    JSValue propertiesEvent = JS_NewObject (ctx);

    // set properties
    JS_SetPropertyStr (ctx, propertiesEvent, "title", JS_NewString (ctx, media.title.c_str ()));
    JS_SetPropertyStr (ctx, propertiesEvent, "artist", JS_NewString (ctx, media.artist.c_str ()));
    JS_SetPropertyStr (ctx, propertiesEvent, "albumTitle", JS_NewString (ctx, media.album.c_str ()));

    JSValue playbackEvent = JS_NewObject (ctx);

    JS_SetPropertyStr (ctx, playbackEvent, "state", JS_NewInt32 (ctx, media.playbackState));

    JSValue mediaTimelineEvent = JS_NewObject (ctx);

    // MPRIS counts microseconds, scripts get seconds
    JS_SetPropertyStr (ctx, mediaTimelineEvent, "position", JS_NewFloat64 (ctx, media.position / 1e6));
    JS_SetPropertyStr (ctx, mediaTimelineEvent, "duration", JS_NewFloat64 (ctx, media.duration / 1e6));

    JSValue mediaThumbnailEvent = JS_NewObject (ctx);

    JS_SetPropertyStr (ctx, mediaThumbnailEvent, "hasThumbnail", JS_NewBool (ctx, this->m_coverColors.has_value ()));
    JS_SetPropertyStr (ctx, mediaThumbnailEvent, "primaryColor", primaryColor);
    JS_SetPropertyStr (ctx, mediaThumbnailEvent, "secondaryColor", secondaryColor);
    JS_SetPropertyStr (ctx, mediaThumbnailEvent, "tertiaryColor", tertiaryColor);
    JS_SetPropertyStr (ctx, mediaThumbnailEvent, "highContrastColor", highContrastColor);
    JS_SetPropertyStr (ctx, mediaThumbnailEvent, "textColor", textColor);

    const std::tuple<const char*, JSValue, bool> events[] = {
	{ "mediaPropertiesChanged", propertiesEvent, properties },
	{ "mediaPlaybackChanged", playbackEvent, playback },
	{ "mediaTimelineChanged", mediaTimelineEvent, timeline },
	{ "mediaThumbnailChanged", mediaThumbnailEvent, thumbnail },
    };

    for (size_t index = 0; index < this->m_moduleOrder.size (); index++) {
	auto& module = *this->m_moduleOrder[index];

	// a script hears of the media after its init, then everything once
	if (!module.initialized) {
	    continue;
	}

	const bool fresh = !module.heardMedia;

	module.heardMedia = true;
	// a handler changes its own layer through thisLayer, as update () does
	this->enterModule (module);

	for (auto [name, event, changed] : events) {
	    if (!changed && !fresh) {
		continue;
	    }

	    const JSValue result = this->call (module.module, 1, &event, name);

	    // logging takes the exception, a left over one would show up as the next script's error
	    if (JS_IsException (result)) {
		this->logException ((module.name + "." + name).c_str ());
	    }

	    JS_FreeValue (ctx, result);
	}
    }

    // free all created objects as we don't keep a ref to them anymore
    JS_FreeValue (ctx, propertiesEvent);
    JS_FreeValue (ctx, playbackEvent);
    JS_FreeValue (ctx, mediaTimelineEvent);
    JS_FreeValue (ctx, mediaThumbnailEvent);
}