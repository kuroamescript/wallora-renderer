#include "CRenderable.h"

#include "WallpaperEngine/Data/Model/Material.h"
#include "WallpaperEngine/Data/Model/Object.h"
#include "WallpaperEngine/Data/Parsers/MaterialParser.h"

using namespace WallpaperEngine;
using namespace WallpaperEngine::Render::Objects;
using namespace WallpaperEngine::Render::Objects::Effects;
using namespace WallpaperEngine::Data::Parsers;
using namespace WallpaperEngine::Data::Builders;

CRenderable::CRenderable (Wallpapers::CScene& scene, const Object& object, const Material& material) :
    CObject (scene, object), Render::FBOProvider (&scene), m_material (material) { }

void CRenderable::detectTexture () {
    if (TextureMap* textures = &(*this->m_material.passes.begin ())->textures; !textures->empty ()) {
	std::string textureName = textures->begin ()->second;

	if (textureName.find ("_rt_") == 0 || textureName.find ("_alias_") == 0) {
	    this->m_texture = this->getScene ().findFBO (textureName);
	} else {
	    this->m_texture = this->getContext ().resolveTexture (textureName);
	}
    }
}

void CRenderable::setup () {
    CObject::setup ();

    std::vector<double> frameTimes;

    for (const auto& cur : this->getTexture ()->getFrames ()) {
	frameTimes.push_back (cur->frametime);
    }

    // the clock animated textures always ran by; the driver outlives every scene
    this->m_textureAnimation
	= std::make_shared<TextureAnimation> (std::move (frameTimes), [&driver = this->getContext ().getDriver ()] {
	      return static_cast<double> (driver.getRenderTime ());
	  });
}

std::shared_ptr<const TextureProvider> CRenderable::getTexture () const { return this->m_texture; }

const std::shared_ptr<TextureAnimation>& CRenderable::getTextureAnimation () const { return this->m_textureAnimation; }