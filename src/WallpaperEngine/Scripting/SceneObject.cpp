#include "SceneObject.h"

#include "Adapters/ScriptableObjectAdapter.h"
#include "ScriptEngine.h"
#include "ScriptableObject.h"
#include "WallpaperEngine/Data/Utils/ScopeGuard.h"
#include "WallpaperEngine/Render/Camera.h"
#include "WallpaperEngine/Render/Wallpapers/CScene.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

using namespace WallpaperEngine::Scripting;

JSValue get_bloom (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewBool (ctx, engine.getScene ().getScene ().camera.bloom.enabled->value->getBool ());
}

JSValue get_bloomstrength (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewInt32 (ctx, engine.getScene ().getScene ().camera.bloom.strength->value->getInt ());
}

JSValue get_bloomthreshold (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewInt32 (ctx, engine.getScene ().getScene ().camera.bloom.threshold->value->getInt ());
}

JSValue get_clearenabled (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewBool (ctx, engine.getScene ().getScene ().camera.bloom.enabled->value->getBool ());
}

JSValue get_clearcolor (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return engine.newVector (engine.getScene ().getScene ().colors.clear->value->getVec3 ());
}

JSValue get_ambientcolor (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return engine.newVector (engine.getScene ().getScene ().colors.ambient->value->getVec3 ());
}

JSValue get_skylightcolor (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return engine.newVector (engine.getScene ().getScene ().colors.ambient->value->getVec3 ());
}

JSValue get_fov (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewFloat64 (ctx, engine.getScene ().getScene ().camera.projection.fov->value->getFloat ());
}

JSValue get_nearz (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewFloat64 (ctx, engine.getScene ().getScene ().camera.projection.nearz->value->getFloat ());
}

JSValue get_farz (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewFloat64 (ctx, engine.getScene ().getScene ().camera.projection.farz->value->getFloat ());
}

JSValue get_camerafade (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewBool (ctx, engine.getScene ().getScene ().camera.fade->value->getBool ());
}

JSValue get_camerashake (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewBool (ctx, engine.getScene ().getScene ().camera.shake.enabled->value->getBool ());
}

JSValue get_camerashakespeed (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewFloat64 (ctx, engine.getScene ().getScene ().camera.shake.speed->value->getFloat ());
}

JSValue get_camerashakeamplitude (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewFloat64 (ctx, engine.getScene ().getScene ().camera.shake.amplitude->value->getFloat ());
}

JSValue get_camerashakeroughness (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewFloat64 (ctx, engine.getScene ().getScene ().camera.shake.roughness->value->getFloat ());
}

JSValue get_cameraparallax (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewBool (ctx, engine.getScene ().getScene ().camera.parallax.enabled->value->getBool ());
}

JSValue get_cameraparallaxamount (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewFloat64 (ctx, engine.getScene ().getScene ().camera.parallax.amount->value->getFloat ());
}

JSValue get_cameraparallaxdelay (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewFloat64 (ctx, engine.getScene ().getScene ().camera.parallax.delay->value->getFloat ());
}

JSValue get_cameraparallaxmouseinfluence (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    return JS_NewFloat64 (ctx, engine.getScene ().getScene ().camera.parallax.mouseInfluence->value->getFloat ());
}

/** thisScene.getLayer (id or name): the layer's script object, or undefined */
JSValue get_layer (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    if (argc < 1) {
	return JS_UNDEFINED;
    }

    auto& engine = engineOf (ctx);
    const bool byId = JS_IsNumber (argv[0]);
    int id = 0;
    std::string name;

    if (byId) {
	JS_ToInt32 (ctx, &id, argv[0]);
    } else {
	const char* text = JS_ToCString (ctx, argv[0]);

	if (text == nullptr) {
	    return JS_EXCEPTION;
	}

	name = text;
	JS_FreeCString (ctx, text);
    }

    for (auto* object : engine.getScene ().getObjectsByRenderOrder ()) {
	const bool match = byId ? object->getId () == id : object->getObject ().name == name;

	if (match && object->is<ScriptableObject> ()) {
	    return JS_DupValue (ctx, engine.getLayer (*object->as<ScriptableObject> ()));
	}
    }

    return JS_UNDEFINED;
}

namespace {
/** The layer configuration a script passes to createLayer: an asset path or a scene.json style object */
std::optional<WallpaperEngine::Data::JSON::JSON> toConfiguration (JSContext* ctx, JSValueConst value) {
    const JSValue text = JS_IsString (value) ? JS_DupValue (ctx, value)
	: JS_IsObject (value)                ? JS_JSONStringify (ctx, value, JS_UNDEFINED, JS_UNDEFINED)
					     : JS_UNDEFINED;
    const char* string = JS_IsString (text) ? JS_ToCString (ctx, text) : nullptr;
    ScopeGuard guard ([ctx, text, string] {
	JS_FreeCString (ctx, string);
	JS_FreeValue (ctx, text);
    });

    if (string == nullptr) {
	return std::nullopt;
    }

    if (JS_IsString (value)) {
	return WallpaperEngine::Data::JSON::JSON { { "image", string } };
    }

    return WallpaperEngine::Data::JSON::JSON::parse (string, nullptr, false);
}

/**
 * Where a Workshop script's own asset lies: the editor stores the assets of a script published as its own item
 * under <folder>/workshop/<id>/, and the script names that id in its __workshopId export
 */
std::optional<std::string> workshopPath (ScriptEngine& engine, const std::string& path) {
    const auto* module = engine.getRunningModule ();
    const auto separator = path.find ('/');

    if (module == nullptr || separator == std::string::npos) {
	return std::nullopt;
    }

    JSContext* ctx = engine.getContext ();
    const JSValue id = JS_GetPropertyStr (ctx, module->module, "__workshopId");
    const char* text = JS_IsString (id) ? JS_ToCString (ctx, id) : nullptr;
    ScopeGuard guard ([ctx, id, text] {
	JS_FreeCString (ctx, text);
	JS_FreeValue (ctx, id);
    });

    // only digits: the id becomes part of a path
    if (text == nullptr || *text == '\0' || !std::all_of (text, text + strlen (text), ::isdigit)) {
	return std::nullopt;
    }

    return path.substr (0, separator) + "/workshop/" + text + path.substr (separator);
}

} // namespace

/** thisScene.createLayer (asset path or layer configuration): a new layer, drawn above the others */
JSValue create_layer (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);
    auto configuration = argc > 0 ? toConfiguration (ctx, argv[0]) : std::nullopt;

    if (!configuration.has_value () || !configuration->is_object ()) {
	return JS_ThrowTypeError (ctx, "createLayer expects an asset path or a layer configuration");
    }

    // the script's own asset first, then the path as it is
    std::vector<WallpaperEngine::Data::JSON::JSON> candidates;
    const auto image = configuration->find ("image");

    if (image != configuration->end () && image->is_string ()) {
	if (const auto path = workshopPath (engine, image->get<std::string> ()); path.has_value ()) {
	    candidates.push_back (*configuration);
	    candidates.back ()["image"] = *path;
	}
    }

    candidates.push_back (*configuration);
    std::string error;

    // exceptions must not unwind through the script engine's C frames
    for (auto& candidate : candidates) {
	try {
	    if (auto* object = engine.getScene ().createLayer (std::move (candidate));
		object != nullptr && object->is<ScriptableObject> ()) {
		return JS_DupValue (ctx, engine.getLayer (*object->as<ScriptableObject> ()));
	    }
	} catch (const std::exception& e) {
	    error = e.what ();
	}
    }

    return JS_ThrowInternalError (ctx, "could not create a layer: %s", error.c_str ());
}

/** thisScene.getLayerIndex (layer): its place in the drawing order, or -1 */
JSValue get_layer_index (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);
    const auto* object = argc > 0 ? engine.getAdapters ().object->toObject (argv[0]) : nullptr;

    return JS_NewInt32 (ctx, object == nullptr ? -1 : engine.getScene ().getLayerIndex (*object));
}

/** thisScene.sortLayer (layer, index): moves the layer to that place in the drawing order */
JSValue sort_layer (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);
    const auto* object = argc > 1 ? engine.getAdapters ().object->toObject (argv[0]) : nullptr;
    int index = 0;

    if (object == nullptr || JS_ToInt32 (ctx, &index, argv[1]) < 0) {
	return JS_ThrowTypeError (ctx, "sortLayer expects a layer and an index");
    }

    engine.getScene ().sortLayer (*object, index);
    return JS_UNDEFINED;
}

/** thisScene.getCameraTransforms (): where the camera is (eye), what it looks at (center) and which way is up */
JSValue get_camera_transforms (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);
    const auto& camera = engine.getScene ().getCamera ();
    const JSValue result = JS_NewObject (ctx);

    JS_SetPropertyStr (ctx, result, "eye", engine.newVector (camera.getEye ()));
    JS_SetPropertyStr (ctx, result, "center", engine.newVector (camera.getCenter ()));
    JS_SetPropertyStr (ctx, result, "up", engine.newVector (camera.getUp ()));
    // shortcut: zoom is always 1 and setting it changes nothing, until a wallpaper zooms its camera from a script
    JS_SetPropertyStr (ctx, result, "zoom", JS_NewFloat64 (ctx, 1.0));

    return result;
}

/** thisScene.setCameraTransforms (transforms): moves the camera, a vector the object leaves out stays as it is */
JSValue set_camera_transforms (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = engineOf (ctx);

    if (argc < 1 || !JS_IsObject (argv[0])) {
	return JS_ThrowTypeError (ctx, "setCameraTransforms expects the object getCameraTransforms gives");
    }

    auto& camera = engine.getScene ().getCamera ();
    glm::vec3 vectors[] = { camera.getEye (), camera.getCenter (), camera.getUp () };
    const char* names[] = { "eye", "center", "up" };

    for (size_t index = 0; index < std::size (names); index++) {
	const JSValue value = JS_GetPropertyStr (ctx, argv[0], names[index]);
	DynamicValue converted;

	if (JS_IsException (value)) {
	    return JS_EXCEPTION;
	}

	engine.jsToDynamic (value, converted);
	JS_FreeValue (ctx, value);

	const auto type = converted.getType ();

	if (type == DynamicValue::Vec2 || type == DynamicValue::Vec3 || type == DynamicValue::Vec4) {
	    vectors[index] = converted.getVec3 ();
	}
    }

    camera.setTransforms (vectors[0], vectors[1], vectors[2]);
    return JS_UNDEFINED;
}

// the scene's settings are read-only here: writes are ignored instead of failing the script
JSValue scene_set_value (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) { return JS_UNDEFINED; }

SceneObject::SceneObject (ScriptEngine& engine, Render::Wallpapers::CScene& scene) :
    m_scene (scene), m_engine (engine), m_classId (0) {
    this->m_definition = { .class_name = "IScene" };
    JS_NewClassID (this->m_engine.getRuntime (), &this->m_classId);
    JS_NewClass (this->m_engine.getRuntime (), this->m_classId, &this->m_definition);
    this->m_instance = JS_NewObjectClass (this->m_engine.getContext (), this->m_classId);

    JS_DupValue (this->m_engine.getContext (), this->m_instance);

    // set properties
    JS_SetOpaque (this->m_instance, this);
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "bloom"),
	JS_NewCFunction (this->m_engine.getContext (), get_bloom, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "bloomstrength"),
	JS_NewCFunction (this->m_engine.getContext (), get_bloomstrength, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "bloomthreshold"),
	JS_NewCFunction (this->m_engine.getContext (), get_bloomthreshold, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "clearenabled"),
	JS_NewCFunction (this->m_engine.getContext (), get_clearenabled, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "clearcolor"),
	JS_NewCFunction (this->m_engine.getContext (), get_clearcolor, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "ambientcolor"),
	JS_NewCFunction (this->m_engine.getContext (), get_ambientcolor, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "skylightcolor"),
	JS_NewCFunction (this->m_engine.getContext (), get_skylightcolor, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "fov"),
	JS_NewCFunction (this->m_engine.getContext (), get_fov, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "nearz"),
	JS_NewCFunction (this->m_engine.getContext (), get_nearz, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "farz"),
	JS_NewCFunction (this->m_engine.getContext (), get_farz, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "camerafade"),
	JS_NewCFunction (this->m_engine.getContext (), get_camerafade, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "camerashake"),
	JS_NewCFunction (this->m_engine.getContext (), get_camerashake, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "camerashakespeed"),
	JS_NewCFunction (this->m_engine.getContext (), get_camerashakespeed, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance,
	JS_NewAtom (this->m_engine.getContext (), "camerashakeamplitude"),
	JS_NewCFunction (this->m_engine.getContext (), get_camerashakeamplitude, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance,
	JS_NewAtom (this->m_engine.getContext (), "camerashakeroughness"),
	JS_NewCFunction (this->m_engine.getContext (), get_camerashakeroughness, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance, JS_NewAtom (this->m_engine.getContext (), "cameraparallax"),
	JS_NewCFunction (this->m_engine.getContext (), get_cameraparallax, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance,
	JS_NewAtom (this->m_engine.getContext (), "cameraparallaxamount"),
	JS_NewCFunction (this->m_engine.getContext (), get_cameraparallaxamount, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance,
	JS_NewAtom (this->m_engine.getContext (), "cameraparallaxdelay"),
	JS_NewCFunction (this->m_engine.getContext (), get_cameraparallaxdelay, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    JS_DefinePropertyGetSet (
	this->m_engine.getContext (), this->m_instance,
	JS_NewAtom (this->m_engine.getContext (), "cameraparallaxmouseinfluence"),
	JS_NewCFunction (this->m_engine.getContext (), get_cameraparallaxmouseinfluence, "get", 0),
	JS_NewCFunction (this->m_engine.getContext (), scene_set_value, "set", 1), JS_PROP_ENUMERABLE
    );
    const std::pair<const char*, JSCFunction*> functions[] = {
	{ "getLayer", get_layer },
	{ "createLayer", create_layer },
	{ "getLayerIndex", get_layer_index },
	{ "sortLayer", sort_layer },
	{ "getCameraTransforms", get_camera_transforms },
	{ "setCameraTransforms", set_camera_transforms },
    };

    for (const auto& [name, function] : functions) {
	JS_DefinePropertyValueStr (
	    this->m_engine.getContext (), this->m_instance, name,
	    JS_NewCFunction (this->m_engine.getContext (), function, name, 2), JS_PROP_ENUMERABLE
	);
    }
    // TODO: ADD REST OF THE METHODS
}

SceneObject::~SceneObject () { JS_FreeValue (this->m_engine.getContext (), this->m_instance); }