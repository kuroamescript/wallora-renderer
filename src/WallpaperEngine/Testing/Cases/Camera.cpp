// the scene headers bring Chromium's CHECK along, which aborts: Catch2's has to win
#include "WallpaperEngine/Render/Camera.h"
#undef CHECK

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

using Catch::Approx;
using WallpaperEngine::Render::Camera;

namespace {
const glm::vec2 canvas (3840.0f, 2160.0f);
const Camera::Transforms atCorner { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, { 0.0f, 1.0f, 0.0f } };

void checkPoint (const glm::mat4& matrix, const glm::vec3& point, const glm::vec3& expected) {
    const glm::vec4 moved = matrix * glm::vec4 (point, 1.0f);

    CHECK (moved.x == Approx (expected.x).margin (1e-2));
    CHECK (moved.y == Approx (expected.y).margin (1e-2));
    CHECK (moved.z == Approx (expected.z).margin (1e-2));
}
} // namespace

TEST_CASE ("A 2D camera at the canvas' corner shows the scene as it is, wherever the scene file's eye is") {
    // the scene editor leaves the eye where it was panned to, here off the canvas' corner: the projection undoes it,
    // and scripts get eye 0 0 0 (what the camera swing sets when it rests, and what getCameraTransforms () gives)
    const glm::vec3 sceneEye (-61.5f, -629.5f, 0.0f);
    const glm::mat4 expected
	= glm::lookAt (sceneEye, sceneEye - glm::vec3 (0.0f, 0.0f, 1.0f), glm::vec3 (0.0f, 1.0f, 0.0f));
    const glm::mat4 result = Camera::orthogonalLookAt (sceneEye, atCorner, canvas);

    for (int column = 0; column < 4; column++) {
	for (int row = 0; row < 4; row++) {
	    CHECK (result[column][row] == Approx (expected[column][row]).margin (1e-3));
	}
    }
}

TEST_CASE ("Moving a 2D camera moves the layers the other way, y up as scripts count") {
    // up by 100 as scripts count: the layers, whose y points down, go down by 100
    const auto up = Camera::orthogonalLookAt (
	glm::vec3 (0.0f), { { 0.0f, 100.0f, 0.0f }, { 0.0f, 100.0f, -1.0f }, { 0.0f, 1.0f, 0.0f } }, canvas
    );
    const auto right = Camera::orthogonalLookAt (
	glm::vec3 (0.0f), { { 100.0f, 0.0f, 0.0f }, { 100.0f, 0.0f, -1.0f }, { 0.0f, 1.0f, 0.0f } }, canvas
    );

    checkPoint (up, { 0.0f, 0.0f, 0.0f }, { 0.0f, 100.0f, 0.0f });
    checkPoint (right, { 0.0f, 0.0f, 0.0f }, { -100.0f, 0.0f, 0.0f });
}

TEST_CASE ("A camera swing turns the layers around the canvas' middle") {
    // what the camera swing asset sets: the eye (the view's lower left corner) turned around the middle, up with it
    const float angle = glm::radians (2.0f);
    const glm::vec2 half = canvas / 2.0f;
    const glm::vec3 eye (
	half.x - (std::cos (angle) * half.x - std::sin (angle) * half.y),
	half.y - (std::sin (angle) * half.x + std::cos (angle) * half.y), 0.0f
    );
    const auto swing = Camera::orthogonalLookAt (
	glm::vec3 (0.0f), { eye, eye - glm::vec3 (0.0f, 0.0f, 1.0f), { -std::sin (angle), std::cos (angle), 0.0f } },
	canvas
    );

    checkPoint (swing, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f });
    checkPoint (swing, { 1000.0f, 0.0f, 0.0f }, { 1000.0f * std::cos (angle), 1000.0f * std::sin (angle), 0.0f });
}
