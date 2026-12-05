#pragma once

#include <memory>

#include "WallpaperEngine/Render/TextureAnimation.h"

extern "C" {
#include "quickjs.h"
}

namespace WallpaperEngine::Scripting {
/** Registers the ITextureAnimation class and its methods; once per context */
void registerTextureAnimation (JSContext* ctx);
/**
 * The ITextureAnimation of a layer's sprite sheet or GIF (thisLayer.getTextureAnimation ()): plays, pauses and picks
 * its frames
 *
 * @param animation The layer's animation; the script object keeps it alive
 */
JSValue newTextureAnimation (JSContext* ctx, std::shared_ptr<Render::TextureAnimation> animation);
} // namespace WallpaperEngine::Scripting
