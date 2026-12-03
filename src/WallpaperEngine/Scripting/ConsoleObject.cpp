#include "ConsoleObject.h"

#include "EngineObject.h"
#include "ScriptEngine.h"
#include "WallpaperEngine/Data/Utils/ScopeGuard.h"
#include "WallpaperEngine/Render/Wallpapers/CScene.h"

using namespace WallpaperEngine::Scripting;

namespace {
/** console.log (magic 0) and console.error (magic 1): the arguments joined by spaces, like browsers print them */
JSValue console_write (JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv, int error) {
    std::string message;

    for (int i = 0; i < argc; i++) {
	const char* text = JS_ToCString (ctx, argv[i]);

	// a symbol, or a toString () that throws
	if (text == nullptr) {
	    return JS_EXCEPTION;
	}

	message += (i > 0 ? " " : "") + std::string (text);
	JS_FreeCString (ctx, text);
    }

    static_cast<ScriptEngine*> (JS_GetContextOpaque (ctx))->logScriptMessage (message, error != 0);
    return JS_UNDEFINED;
}
} // namespace

ConsoleObject::ConsoleObject (ScriptEngine& engine, Render::Wallpapers::CScene& scene) :
    m_scene (scene), m_engine (engine), m_classId (0) {
    this->m_definition = { .class_name = "IConsole" };
    JS_NewClassID (this->m_engine.getRuntime (), &this->m_classId);
    JS_NewClass (this->m_engine.getRuntime (), this->m_classId, &this->m_definition);
    this->m_instance = JS_NewObjectClass (this->m_engine.getContext (), this->m_classId);

    JS_DupValue (this->m_engine.getContext (), this->m_instance);

    // set properties
    JS_SetOpaque (this->m_instance, this);
    // writable, as in browsers: obfuscated scripts replace the methods to silence themselves
    JS_DefinePropertyValueStr (
	this->m_engine.getContext (), this->m_instance, "log",
	JS_NewCFunctionMagic (this->m_engine.getContext (), console_write, "log", 1, JS_CFUNC_generic_magic, 0),
	JS_PROP_C_W_E
    );
    JS_DefinePropertyValueStr (
	this->m_engine.getContext (), this->m_instance, "error",
	JS_NewCFunctionMagic (this->m_engine.getContext (), console_write, "error", 1, JS_CFUNC_generic_magic, 1),
	JS_PROP_C_W_E
    );
}

ConsoleObject::~ConsoleObject () { JS_FreeValue (this->m_engine.getContext (), this->m_instance); }