// the scene header brings CEF's logging header along, whose CHECK replaces Catch2's and counts nothing
#include "WallpaperEngine/Render/CObject.h"
#undef CHECK

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <memory>

#include "WallpaperEngine/Data/Model/DynamicValue.h"
#include "WallpaperEngine/Data/Model/Object.h"
#include "WallpaperEngine/Data/Model/UserSetting.h"
#include "WallpaperEngine/Data/Parsers/DynamicValueParser.h"
#include "WallpaperEngine/Scripting/ScriptEngine.h"

using Catch::Approx;
using WallpaperEngine::Data::JSON::JSON;
using WallpaperEngine::Data::Model::DynamicValue;
using WallpaperEngine::Data::Parsers::DynamicValueParser;

TEST_CASE ("A particle layer's children follow the angles and scale the particles draw with") {
    // the particles and their group transform are parsed from the same keys, but scripts and the timelines they play
    // change only the particles' own values: a child turned with the group value while the particles waited
    const JSON data = JSON::parse (R"({
	"value": "0 0 0",
	"animation": {
	    "c2": [ { "frame": 0, "value": 0 }, { "frame": 30, "value": 1 } ],
	    "options": { "fps": 30, "length": 30, "mode": "loop", "startpaused": true }
	}
    })");
    const auto setting = [] (WallpaperEngine::Data::Model::DynamicValueUniquePtr value) {
	return std::make_unique<WallpaperEngine::Data::Model::UserSetting> (WallpaperEngine::Data::Model::UserSetting {
	    .value = std::move (value) });
    };

    const WallpaperEngine::Data::Model::Particle particle (
	WallpaperEngine::Data::Model::ObjectData {
	    .id = 1,
	    .name = "particles",
	    .origin = setting (std::make_unique<DynamicValue> (glm::vec3 (0.0f))),
	    .groupScale = setting (std::make_unique<DynamicValue> (glm::vec3 (1.0f))),
	    .groupAngles = setting (DynamicValueParser::parse (data, {}, false)),
	    .groupVisible = setting (std::make_unique<DynamicValue> (true)),
	},
	WallpaperEngine::Data::Model::ParticleData {
	    .scale = setting (std::make_unique<DynamicValue> (glm::vec3 (2.0f))),
	    .angles = setting (DynamicValueParser::parse (data, {}, false)),
	    .visible = setting (std::make_unique<DynamicValue> (true)),
	}
    );
    // registered as the layer's angles, the group value under the same name is not
    particle.angles->value->markScriptable ();
    double now = 80.0;

    DynamicValue::advanceAnimations (80.0f);
    now = 80.25;
    DynamicValue::advanceAnimations (80.25f);
    const auto playback
	= WallpaperEngine::Scripting::takeOverTimeline (*particle.angles->value, [&now] { return now; });
    playback->play ();
    now = 80.5;
    DynamicValue::advanceAnimations (80.5f);

    const auto transform = WallpaperEngine::Render::CObject::localTransform (particle);
    CHECK (particle.angles->value->getVec3 ().z == Approx (0.25f).margin (1e-4));
    CHECK (transform.angle == Approx (0.25f).margin (1e-4));
    CHECK (transform.scale.x == Approx (2.0f));
}
