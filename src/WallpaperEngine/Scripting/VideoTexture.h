#pragma once

#include <memory>

#include "WallpaperEngine/Render/TextureProvider.h"

extern "C" {
#include "quickjs.h"
}

namespace WallpaperEngine::Scripting {
/** Registers the IVideoTexture class and its methods; once per context */
void registerVideoTexture (JSContext* ctx);
/**
 * The IVideoTexture of a layer's video (thisLayer.getVideoTexture ()): plays, pauses and seeks it
 *
 * @param texture A texture with a video player; the script object keeps it alive
 */
JSValue newVideoTexture (JSContext* ctx, std::shared_ptr<const Render::TextureProvider> texture);
}
