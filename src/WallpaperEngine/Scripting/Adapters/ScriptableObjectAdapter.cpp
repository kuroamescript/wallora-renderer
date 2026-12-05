#include "ScriptableObjectAdapter.h"

#include <ranges>
#include <utility>

#include <glm/gtc/matrix_transform.hpp>

#include "WallpaperEngine/Data/Model/KeyframeAnimation.h"
#include "WallpaperEngine/Data/Utils/ScopeGuard.h"
#include "WallpaperEngine/Render/Objects/CImage.h"
#include "WallpaperEngine/Render/Objects/CSound.h"
#include "WallpaperEngine/Scripting/ScriptEngine.h"
#include "WallpaperEngine/Scripting/ScriptableObject.h"
#include "WallpaperEngine/Scripting/TextureAnimation.h"
#include "WallpaperEngine/Scripting/VideoTexture.h"

using namespace WallpaperEngine::Data::Model;
using namespace WallpaperEngine::Data::Utils;
using namespace WallpaperEngine::Scripting::Adapters;

#define SCRIPTABLE_OPAQUE_MAGIC 0xdeadbeef

struct OpaqueScriptableObjectAdapter {
    unsigned int magic;
    ScriptableObjectAdapter& adapter;
    WallpaperEngine::Scripting::ScriptableObject& object;
};

void scriptableobject_finalizer (JSRuntime* rt, JSValueConst val);

JSValue scriptableobject_property_get (JSContext* ctx, JSValueConst obj_val, JSAtom atom, JSValueConst receiver) {
    JSClassID classId = 0;

    auto* container = static_cast<OpaqueScriptableObjectAdapter*> (JS_GetAnyOpaque (obj_val, &classId));

    if (!container || container->magic != SCRIPTABLE_OPAQUE_MAGIC) {
	return JS_EXCEPTION;
    }

    const char* name = JS_AtomToCString (ctx, atom);

    if (name == nullptr) {
	return JS_EXCEPTION;
    }

    ScopeGuard guard ([=] { JS_FreeCString (ctx, name); });

    // QuickJS asks here only for what the object doesn't hold itself; anything but the layer's own properties is
    // found as on any other object, through the prototype
    if (!container->object.getProperties ().contains (name)) {
	const JSValue prototype = JS_GetPrototype (ctx, obj_val);
	const JSValue result = JS_IsObject (prototype) ? JS_GetProperty (ctx, prototype, atom) : JS_UNDEFINED;
	JS_FreeValue (ctx, prototype);
	return result;
    }

    // exceptions must not unwind through the script engine's C frames
    try {
	return container->adapter.getEngine ().dynamicToJs (container->object.getProperty (name));
    } catch (const std::exception& e) {
	return JS_UNDEFINED;
    }
}

int scriptableobject_property_set (
    JSContext* ctx, JSValueConst obj_val, JSAtom atom, JSValueConst val, JSValueConst receiver, int flags
) {
    JSClassID classId = 0;

    auto* container = static_cast<OpaqueScriptableObjectAdapter*> (JS_GetAnyOpaque (obj_val, &classId));

    if (!container || container->magic != SCRIPTABLE_OPAQUE_MAGIC) {
	return -1;
    }

    const char* name = JS_AtomToCString (ctx, atom);

    if (name == nullptr) {
	return -1;
    }

    ScopeGuard guard ([=] { JS_FreeCString (ctx, name); });

    // a script's own field, kept on the object as on any other
    if (!container->object.getProperties ().contains (name)) {
	return JS_DefinePropertyValue (ctx, receiver, atom, JS_DupValue (ctx, val), JS_PROP_C_W_E);
    }

    // a missing value must not wipe a layer's position or visibility
    if (JS_IsUndefined (val) || JS_IsNull (val)) {
	return 1;
    }

    try {
	// thisLayer.visible = false and the like change the layer itself
	container->adapter.getEngine ().jsToDynamic (val, container->object.getProperty (name));
    } catch (const std::exception& e) {
	// a value the property cannot hold is ignored
    }

    // true even when ignored: strict mode scripts would throw on false and stop their update ()
    return 1;
}

/** thisLayer.getParent (): the group or layer this one sits in, or null */
JSValue scriptableobject_get_parent (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = WallpaperEngine::Scripting::engineOf (ctx);
    const auto* object = engine.getAdapters ().object->toObject (this_val);

    if (object == nullptr) {
	return JS_ThrowTypeError (ctx, "getParent: not a layer");
    }

    const auto& parentId = object->getObject ().parent;
    auto* parent = parentId.has_value () ? engine.getScene ().getObject (*parentId) : nullptr;

    if (parent == nullptr || !parent->is<WallpaperEngine::Scripting::ScriptableObject> ()) {
	return JS_NULL;
    }

    return JS_DupValue (ctx, engine.getLayer (*parent->as<WallpaperEngine::Scripting::ScriptableObject> ()));
}

/** thisLayer.getVideoTexture (): the video an image layer shows, or null */
JSValue scriptableobject_get_video_texture (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto* object = WallpaperEngine::Scripting::engineOf (ctx).getAdapters ().object->toObject (this_val);

    if (object == nullptr) {
	return JS_ThrowTypeError (ctx, "getVideoTexture: not a layer");
    }

    if (!object->is<WallpaperEngine::Render::Objects::CImage> ()) {
	return JS_NULL;
    }

    auto texture = object->as<WallpaperEngine::Render::Objects::CImage> ()->getTexture ();

    if (texture == nullptr || texture->getVideoPlayer () == nullptr) {
	return JS_NULL;
    }

    return WallpaperEngine::Scripting::newVideoTexture (ctx, std::move (texture));
}

/** thisLayer.getTextureAnimation (): the sprite sheet or GIF an image layer shows, or null */
JSValue scriptableobject_get_texture_animation (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto* object = WallpaperEngine::Scripting::engineOf (ctx).getAdapters ().object->toObject (this_val);

    if (object == nullptr) {
	return JS_ThrowTypeError (ctx, "getTextureAnimation: not a layer");
    }

    if (!object->is<WallpaperEngine::Render::Objects::CImage> ()) {
	return JS_NULL;
    }

    const auto* image = object->as<WallpaperEngine::Render::Objects::CImage> ();
    const auto texture = image->getTexture ();

    if (texture == nullptr || !texture->isAnimated () || image->getTextureAnimation () == nullptr) {
	return JS_NULL;
    }

    return WallpaperEngine::Scripting::newTextureAnimation (ctx, image->getTextureAnimation ());
}

/**
 * thisLayer.getAnimation (name): plays, pauses or picks a frame of one of the layer's timeline animations; without a
 * name, of the timeline of the property the running script belongs to (thisObject.getAnimation ().play ())
 */
JSValue scriptableobject_get_animation (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    auto& engine = WallpaperEngine::Scripting::engineOf (ctx);
    const auto* object = engine.getAdapters ().object->toObject (this_val);

    if (object == nullptr) {
	return JS_ThrowTypeError (ctx, "getAnimation: not a layer");
    }

    const char* name = argc > 0 && JS_IsString (argv[0]) ? JS_ToCString (ctx, argv[0]) : nullptr;
    ScopeGuard guard ([ctx, name] {
	if (name != nullptr) {
	    JS_FreeCString (ctx, name);
	}
    });
    const auto* running = engine.getRunningModule ();
    const auto* own = name == nullptr && running != nullptr ? &running->value : nullptr;

    for (const auto& entry : object->getProperties () | std::views::values) {
	const auto& animation = entry.value.getAnimation ();

	if (animation == nullptr || (name != nullptr ? animation->name != name : &entry.value != own)) {
	    continue;
	}

	const JSValue result
	    = WallpaperEngine::Scripting::newTextureAnimation (ctx, engine.getPropertyAnimation (entry.value));

	if (!JS_IsException (result)) {
	    JS_DefinePropertyValueStr (ctx, result, "fps", JS_NewFloat64 (ctx, animation->fps), JS_PROP_ENUMERABLE);
	    JS_DefinePropertyValueStr (
		ctx, result, "name", JS_NewString (ctx, animation->name.c_str ()), JS_PROP_ENUMERABLE
	    );
	}

	return result;
    }

    return JS_NULL;
}

/** thisLayer.getTransformMatrix (): where the layer sits in the scene, moved, turned and scaled with its parents */
JSValue scriptableobject_get_transform_matrix (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    const auto& engine = WallpaperEngine::Scripting::engineOf (ctx);
    const auto* object = engine.getAdapters ().object->toObject (this_val);

    if (object == nullptr) {
	return JS_ThrowTypeError (ctx, "getTransformMatrix: not a layer");
    }

    const auto [origin, scale, angle] = object->resolveTransform (object->getObject ());
    const glm::mat4 turned
	= glm::rotate (glm::translate (glm::mat4 (1.0f), origin), angle, glm::vec3 (0.0f, 0.0f, 1.0f));

    return engine.newMatrix (glm::scale (turned, scale));
}

/** thisLayer.play () (magic 1) and .stop () (magic 0): starts or stops a sound layer, other layers have no sound */
JSValue scriptableobject_set_playing (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv, int magic) {
    auto* object = WallpaperEngine::Scripting::engineOf (ctx).getAdapters ().object->toObject (this_val);

    if (object == nullptr) {
	return JS_ThrowTypeError (ctx, "not a layer");
    }

    if (object->is<WallpaperEngine::Render::Objects::CSound> ()) {
	object->as<WallpaperEngine::Render::Objects::CSound> ()->setPlaying (magic != 0);
    }

    return JS_UNDEFINED;
}

/** thisLayer.isPlaying (): if a sound layer is playing, false for other layers */
JSValue scriptableobject_is_playing (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
    const auto* object = WallpaperEngine::Scripting::engineOf (ctx).getAdapters ().object->toObject (this_val);

    if (object == nullptr) {
	return JS_ThrowTypeError (ctx, "not a layer");
    }

    return JS_NewBool (
	ctx,
	object->is<WallpaperEngine::Render::Objects::CSound> ()
	    && object->as<WallpaperEngine::Render::Objects::CSound> ()->isPlaying ()
    );
}

// static: QuickJS keeps pointers to these entries and creates each function on its first use
const JSCFunctionListEntry layerMethods[] = {
    JS_CFUNC_DEF ("getParent", 0, scriptableobject_get_parent),
    JS_CFUNC_DEF ("getVideoTexture", 0, scriptableobject_get_video_texture),
    JS_CFUNC_DEF ("getTextureAnimation", 0, scriptableobject_get_texture_animation),
    JS_CFUNC_DEF ("getTransformMatrix", 0, scriptableobject_get_transform_matrix),
    JS_CFUNC_DEF ("getAnimation", 1, scriptableobject_get_animation),
    JS_CFUNC_MAGIC_DEF ("play", 0, scriptableobject_set_playing, 1),
    JS_CFUNC_MAGIC_DEF ("stop", 0, scriptableobject_set_playing, 0),
    JS_CFUNC_DEF ("isPlaying", 0, scriptableobject_is_playing),
};

ScriptableObjectAdapter::ScriptableObjectAdapter (ScriptEngine& engine, std::string name) :
    ObjectAdapter (engine), m_exoticMethods (), m_name (std::move (name)) {
    // reads and writes of the layer's properties (thisLayer.origin, .visible, ...) reach the layer
    this->m_exoticMethods.get_property = scriptableobject_property_get;
    this->m_exoticMethods.set_property = scriptableobject_property_set;
    this->registerType (
	{
	    .class_name = m_name.c_str (),
	    .finalizer = scriptableobject_finalizer,
	    .exotic = &m_exoticMethods,
	}
    );

    // the layer methods, found through the prototype by the property getter above
    JSContext* ctx = engine.getContext ();
    const JSValue prototype = JS_NewObject (ctx);
    JS_SetPropertyFunctionList (ctx, prototype, layerMethods, std::size (layerMethods));
    JS_SetClassProto (ctx, this->m_classId, prototype);
}

JSValue ScriptableObjectAdapter::instantiate (ScriptableObject& object) {
    JSValue result = this->ObjectAdapter::instantiate (object);
    JS_SetOpaque (
	result,
	new OpaqueScriptableObjectAdapter { .magic = SCRIPTABLE_OPAQUE_MAGIC, .adapter = *this, .object = object }
    );

    return result;
}

WallpaperEngine::Scripting::ScriptableObject* ScriptableObjectAdapter::toObject (JSValueConst value) const {
    // checks the class: a script can pass any object here
    const auto* container = static_cast<OpaqueScriptableObjectAdapter*> (JS_GetOpaque (value, this->m_classId));

    return container == nullptr ? nullptr : &container->object;
}

void scriptableobject_finalizer (JSRuntime* rt, JSValueConst val) {
    JSClassID classId = 0;

    const auto* container = static_cast<OpaqueScriptableObjectAdapter*> (JS_GetAnyOpaque (val, &classId));

    if (container == nullptr || container->magic != SCRIPTABLE_OPAQUE_MAGIC) {
	return;
    }

    delete container;
}

JSValue ScriptableObjectAdapter::instantiate (DynamicValue& value) {
    throw std::runtime_error ("Cannot create a ScriptableObject instance from a DynamicValue");
}