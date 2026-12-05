#include <catch2/catch_test_macros.hpp>

#include <string>

#include "WallpaperEngine/Data/Model/DynamicValue.h"
#include "WallpaperEngine/Data/Parsers/DynamicValueParser.h"

using WallpaperEngine::Data::JSON::JSON;
using WallpaperEngine::Data::Model::DynamicValue;
using WallpaperEngine::Data::Parsers::DynamicValueParser;

TEST_CASE ("Words stay text, numbers with spaces between them are vectors") {
    // a script property naming a layer, a text layer's words, a name with a number in it
    for (const std::string text : { "Media Left", "Now playing on the radio", "1 fish 2" }) {
	const auto value = DynamicValueParser::parse (JSON::parse ("\"" + text + "\""), {}, false);

	CHECK (value->getType () == DynamicValue::String);
	CHECK (value->getString () == text);
    }

    const auto vector = DynamicValueParser::parse (JSON::parse (R"("0.5 -1 2")"), {}, false);

    CHECK (vector->getType () == DynamicValue::Vec3);
    CHECK (vector->getVec3 ().y == -1.0f);
}
