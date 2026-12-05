#pragma once

#include "Adapters/ScriptableObjectAdapter.h"
#include "ConsoleObject.h"
#include "EngineObject.h"
#include "InputObject.h"
#include "SceneObject.h"

#include <chrono>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "WallpaperEngine/Data/Model/DynamicValue.h"
#include "WallpaperEngine/Data/Model/Types.h"
#include "WallpaperEngine/Media/CoverColors.h"
#include "WallpaperEngine/Media/MediaSource.h"
#include "WallpaperEngine/Render/TextureAnimation.h"

namespace WallpaperEngine::Media {
class MediaSource;
}
extern "C" {
#include "quickjs.h"
}

namespace WallpaperEngine::Render::Wallpapers {
class CScene;
}

namespace WallpaperEngine::Scripting {
class ScriptPropertiesObject;
namespace Adapters {
    class ScriptableObjectAdapter;
}
using namespace WallpaperEngine::Data::Model;

/** The module loader for scripts: compiles the built-in module (WEMath, WEColor, WEVector) they import */
JSModuleDef* loadBuiltinModule (JSContext* ctx, const char* module, void* opaque);

/**
 * Puts what a script gave into a value: a number, boolean, string or vector; undefined and null clear it, and an
 * object that is no vector leaves it as it is
 */
void jsToDynamicValue (JSContext* ctx, JSValue val, DynamicValue& source);

/**
 * Hands a property's timeline animation to a playback a script controls, going on from where the timeline is
 *
 * @param value A property with a timeline animation, which must outlive the playback
 * @param renderTime The time the timelines run on, in seconds
 */
std::shared_ptr<Render::TextureAnimation> takeOverTimeline (DynamicValue& value, std::function<double ()> renderTime);

// Opaque handle returned by createLayerScript. 0 means invalid / not created.
using ScriptLayerHandle = int;
static constexpr ScriptLayerHandle kInvalidLayerHandle = 0;

class ScriptEngine {
public:
    struct LoadedModule {
	/** The property the script belongs to, as error messages name it */
	std::string name;
	DynamicValue& value;
	JSValue module;
	/** The script's thisLayer, owned by m_layerObjects */
	JSValue layer;
	bool initialized = false;
	/** Whether the script has heard the media state since its init, so it gets every part once */
	bool heardMedia = false;
    };
    struct JSObjectAdapters {
	std::unique_ptr<Adapters::ScriptableObjectAdapter> object;
    };

    ~ScriptEngine ();
    ScriptEngine (Render::Wallpapers::CScene& scene, Media::MediaSource& mediaSource);
    ScriptEngine (const ScriptEngine&) = delete;
    ScriptEngine& operator= (const ScriptEngine&) = delete;

    JSRuntime* getRuntime () const { return m_runtime; }
    JSContext* getContext () const { return m_context; }
    JSValue getGlobalThis () const { return m_globalThis; }
    LoadedModule* getRunningModule () const { return m_runningModule; }
    /** Makes the module the running one: its scriptProperties, its thisLayer and thisObject */
    void enterModule (LoadedModule& module);
    JSValue dynamicToJs (DynamicValue& value) const;
    /** A new Vec2, Vec3 or Vec4 script object, by the number of components */
    JSValue newVector (std::initializer_list<float> components) const;
    JSValue newVector (const glm::vec2& value) const;
    JSValue newVector (const glm::vec3& value) const;
    JSValue newVector (const glm::vec4& value) const;
    /** A new Mat4 script object */
    JSValue newMatrix (const glm::mat4& value) const;
    /** Stores a script's value (number, boolean, string or vector) in a property */
    void jsToDynamic (JSValue value, DynamicValue& target) const;
    /**
     * The playback of a property's timeline animation (thisLayer.getAnimation ()), made once per property: a script
     * that plays it in one call and picks a frame in the next drives the same animation
     *
     * @param value A property with a timeline animation
     */
    std::shared_ptr<Render::TextureAnimation> getPropertyAnimation (DynamicValue& value);
    /** The one script object of a layer, so what a script adds to it stays; owned by the engine */
    JSValue getLayer (ScriptableObject& object);
    /** Logs what a script reports, each distinct message once: a script failing every frame would flood the log */
    void logScriptMessage (const std::string& message, bool error);
    /** Takes the pending exception and logs it, naming where it came from */
    void logException (const char* context);

    /**
     * Evaluate a WallpaperEngine script's update() function.
     *
     * @param key The full JS script text (ES6 module with export function update(value))
     * @param currentValue The current value to pass to update()
     * @return The modified value from update(), or a copy of currentValue on error
     */
    void queueScript (const std::string& key, DynamicValue& currentValue, ScriptableObject& object);

    /**
     * Runs a frame tick in the javascript engine. Dispatches any pending events,
     * timeouts, intervals AND calls any update() functions.
     */
    void tick ();

    // -------------------------------------------------------------------
    // Layer-script API (Phase 2 — dynamic text)
    // -------------------------------------------------------------------
    //
    // Wallpaper Engine text-object scripts follow a lifecycle pattern that
    // cannot be evaluated with the simple `update(value) -> value` contract
    // above. They typically look like:
    //
    //   'use strict';
    //   export var scriptProperties = createScriptProperties()…finish();
    //   export function init()   { /* subscribe to events, cache data    */ }
    //   export function update() { thisLayer.text = computeCurrentText(); }
    //
    // The script mutates a `thisLayer` object in place instead of returning
    // a value, and lifecycle functions are optional. The API below keeps
    // per-layer state alive across frames so `init()` runs once and
    // `update()` re-runs every tick.

    /**
     * Create a persistent "layer script" from a WE text-object script.
     *
     * @param scriptSource The full JS script text.
     * @param initialScriptProps Initial values for scriptProperties entries.
     *        Ownership stays with the caller; we only snapshot current values.
     * @param initialText Initial value of `thisLayer.text` (usually the
     *        static placeholder carried in the JSON).
     * @return A positive handle, or kInvalidLayerHandle if evaluation failed.
     */
    ScriptLayerHandle createLayerScript (
	const std::string& scriptSource, std::map<std::string, UserSettingUniquePtr>& initialScriptProps,
	const std::string& initialText
    );

    /**
     * Advance a layer by one frame.
     *
     * On the first call, invokes `init()` (if defined) before `update()`.
     * Updates a `thisScene` context visible to the script (time, fps).
     * Silently no-ops if the handle is invalid.
     */
    void tickLayer (ScriptLayerHandle handle, double time, double deltaTime, double fps);

    /**
     * Read the current value of `thisLayer.text` for the given layer.
     * Returns an empty string if the handle is invalid.
     */
    std::string layerText (ScriptLayerHandle handle);

    /**
     * Tear down a layer: invokes `destroy()` (if defined) and frees state.
     */
    void destroyLayer (ScriptLayerHandle handle);

    const JSObjectAdapters& getAdapters () const { return m_adapters; }
    const Render::Wallpapers::CScene& getScene () const { return m_scene; }
    Render::Wallpapers::CScene& getScene () { return m_scene; }
    EngineObject& getEngineObject () const { return *m_engineObject; }
    ScriptPropertiesObject& getScriptPropertiesObject () const { return *m_scriptPropertiesObject; }

private:
    /** Runs a module's top level and returns its exports, or undefined (logged) if it fails */
    JSValue evalModule (const std::string& source, const std::string& name);
    JSValue call (JSValue module, int argc, JSValueConst argv[], const char* name);

    void installBuiltins ();

    /**
     * Sends scripts the media events whose part changed
     *
     * @param coverChanged Whether the cover is another one, so mediaThumbnailChanged goes out
     */
    void notifyMediaUpdate (const Media::MediaSource::MediaInfo& media, bool coverChanged);

    // Installs globalThis.__layers and related helpers. Called lazily.
    void ensureLayerRegistry ();

    JSRuntime* m_runtime = nullptr;
    JSContext* m_context = nullptr;
    JSValue m_globalThis;
    Render::Wallpapers::CScene& m_scene;
    std::unique_ptr<EngineObject> m_engineObject;
    std::unique_ptr<InputObject> m_inputObject;
    std::unique_ptr<SceneObject> m_sceneObject;
    std::unique_ptr<ConsoleObject> m_consoleObject;
    std::unique_ptr<ScriptPropertiesObject> m_scriptPropertiesObject;

    std::map<std::string, LoadedModule> m_scriptModules = {};
    /**
     * The modules in the order the scene loaded them, as Wallpaper Engine runs them: a script reads in init () what an
     * earlier layer's init () set up (shared.size = ...), the keys sort differently ("color_275" before "scale_267")
     */
    std::vector<LoadedModule*> m_moduleOrder = {};
    std::map<const DynamicValue*, std::shared_ptr<Render::TextureAnimation>> m_propertyAnimations = {};
    /** One thisLayer object per layer, so properties a script adds to it survive between frames */
    std::map<const ScriptableObject*, JSValue> m_layerObjects = {};
    std::unordered_set<std::string> m_loggedMessages = {};

    LoadedModule* m_runningModule = nullptr;

    /** Calls one of the module's functions with its value and keeps what it returns, if anything; false if it threw */
    void runApplyUserProperties (LoadedModule& module);
    bool runModuleFunction (LoadedModule& module, const char* name);
    /** Runs the module's init, undoing what it changed on its layer if it fails */
    void runInit (LoadedModule& module);
    /** The colours of the cover $mediaThumbnail shows, read the way AlbumTexture reads it */
    std::optional<Media::CoverColors> readCoverColors () const;

    /** The colours of the current cover, nothing while there is none or it cannot be read */
    std::optional<Media::CoverColors> m_coverColors = std::nullopt;
    /** The media state scripts heard last */
    std::optional<Media::MediaSource::MediaInfo> m_lastMedia = std::nullopt;

    ScriptLayerHandle m_nextLayerId = 1;
    bool m_layerRegistryReady = false;
    std::map<ScriptLayerHandle, bool> m_layerInitialized;
    bool m_builtinsInstalled = false;
    Media::MediaSource& m_mediaSource;
    std::function<void ()> m_unregisterMediaUpdateCallback;
    std::function<void ()> m_unregisterAlbumArtUpdateCallback;

    JSObjectAdapters m_adapters;
};

/**
 * The engine running a context's scripts. Native functions reach their objects through it, never through `this`:
 * a script can call them with any object as `this`, and taking its internals for another type corrupts memory
 */
inline ScriptEngine& engineOf (JSContext* ctx) { return *static_cast<ScriptEngine*> (JS_GetContextOpaque (ctx)); }
} // namespace WallpaperEngine::Scripting
