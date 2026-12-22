#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>

#include "WallpaperEngine/Assets/AssetLocator.h"
#include "WallpaperEngine/Render/Shaders/GLSLContext.h"
#include "WallpaperEngine/Render/Shaders/Shader.h"

using namespace WallpaperEngine::Data::Model;
using WallpaperEngine::Assets::AssetLocator;
using WallpaperEngine::FileSystem::Container;
using WallpaperEngine::Render::Shaders::GLSLContext;
using WallpaperEngine::Render::Shaders::Shader;

namespace {
const std::string PLAIN_VERTEX = R"(
attribute vec3 a_Position;
varying vec4 v_ScreenCoord;

void main() {
	v_ScreenCoord = vec4(a_Position, 1.0);
	gl_Position = v_ScreenCoord;
}
)";

const std::string PLAIN_FRAGMENT = R"(
varying vec4 v_ScreenCoord;

void main() {
	gl_FragColor = v_ScreenCoord;
}
)";

/** Whether the shader makes it through the preprocessing and the compiler; files are paths below shaders/ */
bool compiles (const std::map<std::string, std::string>& files, const ComboMap& combos) {
    auto container = std::make_unique<Container> ();
    for (const auto& [name, content] : files) {
	container->getVFS ().add ("shaders/" + name, content);
    }

    const AssetLocator assets (std::move (container));
    // the shader keeps references to all of these
    const ComboMap overrideCombos;
    const TextureMap textures, overrideTextures;
    const ShaderConstantMap constants;
    Shader shader (assets, "test", combos, overrideCombos, textures, overrideTextures, constants);

    return !GLSLContext::get ().toGlsl (shader.vertex (), shader.fragment ()).second.empty ();
}
} // namespace

TEST_CASE ("An include inside an #if block is only there when the block is active") {
    // genericparticle.frag since the assets of 2026-12-12: the header needs the define next to its #include
    const std::map<std::string, std::string> files = {
	{ "test.vert", PLAIN_VERTEX },
	{ "test.frag", R"(
#if SOFTBLENDING
#define SOFTBLEND_DEPTH_SAMPLER g_Texture2
uniform sampler2D g_Texture2; // {"default":"_rt_FullDepthBuffer","hidden":true}
#include "common_softblending.h"
#endif

varying vec4 v_ScreenCoord;

void main() {
	gl_FragColor = v_ScreenCoord;
#if SOFTBLENDING
	gl_FragColor.a *= ComputeSoftBlend(v_ScreenCoord);
#endif
}
)" },
	{ "common_softblending.h", R"(
float ComputeSoftBlend(vec4 screenCoord) {
	return texSample2D(SOFTBLEND_DEPTH_SAMPLER, screenCoord.xy).r;
}
)" },
    };

    CHECK (compiles (files, { { "SOFTBLENDING", 0 } }));
    CHECK (compiles (files, { { "SOFTBLENDING", 1 } }));
}

TEST_CASE ("Includes in #elif and #else branches belong to their branch") {
    // both headers define the same function, so more than one of them active is an error
    const std::map<std::string, std::string> files = {
	{ "test.vert", PLAIN_VERTEX },
	{ "test.frag", R"(
#if MODE == 1
#include "one.h"
#elif MODE == 2
#if NESTED
#include "one.h"
#else
#include "two.h"
#endif
#else
#include "two.h"
#endif
#include "always.h"

varying vec4 v_ScreenCoord;

void main() {
	gl_FragColor = always(branch(v_ScreenCoord));
}
)" },
	{ "one.h", "vec4 branch(vec4 value) { return value; }\n" },
	{ "two.h", "vec4 branch(vec4 value) { return value * 2.0; }\n" },
	{ "always.h", "vec4 always(vec4 value) { return value; }\n" },
    };

    for (int mode = 0; mode < 3; mode++) {
	for (int nested = 0; nested < 2; nested++) {
	    CAPTURE (mode, nested);
	    CHECK (compiles (files, { { "MODE", mode }, { "NESTED", nested } }));
	}
    }
}

TEST_CASE ("An include is available to both main functions of an #if/#else pair") {
    // genericropeparticle.vert
    const std::map<std::string, std::string> files = {
	{ "test.vert", R"(
#include "common_particles.h"

#if GS_ENABLED
attribute vec4 a_PositionVec4;
varying vec4 v_ScreenCoord;

void main() {
	v_ScreenCoord = particlePosition(a_PositionVec4.xyz);
	gl_Position = v_ScreenCoord;
}
#else
attribute vec3 a_Position;
varying vec4 v_ScreenCoord;

void main() {
	v_ScreenCoord = particlePosition(a_Position);
	gl_Position = v_ScreenCoord;
}
#endif
)" },
	{ "test.frag", PLAIN_FRAGMENT },
	{ "common_particles.h", "vec4 particlePosition(vec3 position) { return vec4(position, 1.0); }\n" },
    };

    CHECK (compiles (files, { { "GS_ENABLED", 0 } }));
    CHECK (compiles (files, { { "GS_ENABLED", 1 } }));
}
