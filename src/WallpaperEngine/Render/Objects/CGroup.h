#pragma once

#include "WallpaperEngine/Scripting/ScriptableObject.h"

namespace WallpaperEngine::Render::Objects {
/**
 * An object that draws nothing itself: a group the layers inside it move, scale and hide with. Scripts reach it as a
 * layer (thisLayer.getParent (), thisScene.getLayer ()) and its own properties can have scripts
 */
class CGroup final : public Scripting::ScriptableObject {
public:
    CGroup (Wallpapers::CScene& scene, const Data::Model::Object& object) :
	CObject (scene, object), ScriptableObject (scene, object) { }

    void setup () override { this->registerGroupProperties (); }
};
}
