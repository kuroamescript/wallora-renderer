#pragma once

#include "WallpaperEngine/Render/Wallpapers/CScene.h"
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "WallpaperEngine/Data/Model/Wallpaper.h"

namespace WallpaperEngine::Render::Wallpapers {
class CScene;
}

namespace WallpaperEngine::Render {
using namespace WallpaperEngine::Data::Model;

class Camera {
public:
    /** Where a camera is and looks */
    struct Transforms {
	glm::vec3 eye;
	glm::vec3 center;
	glm::vec3 up;
    };

    Camera (Wallpapers::CScene& scene, const SceneData::Camera& camera);
    ~Camera ();

    void setOrthogonalProjection (const float width, const float height);
    /**
     * Points the camera elsewhere, as thisScene.setCameraTransforms () does: eye, center and up in scene units as
     * Wallpaper Engine gives them to scripts, where a 2D camera's eye is the canvas' lower left corner
     */
    void setTransforms (const glm::vec3& eye, const glm::vec3& center, const glm::vec3& up);
    /**
     * The look-at matrix of a 2D scene whose camera a script moved. Scripts count from the canvas' lower left corner
     * with y up, where eye 0 0 0 shows the scene as it is, whatever eye the scene file gives
     *
     * @param sceneEye The eye the scene file gives, which the projection carries
     * @param script The camera the script asks for
     * @param size The canvas' width and height
     */
    [[nodiscard]] static glm::mat4
    orthogonalLookAt (const glm::vec3& sceneEye, const Transforms& script, const glm::vec2& size);

    [[nodiscard]] const glm::vec3& getCenter () const;
    [[nodiscard]] const glm::vec3& getEye () const;
    [[nodiscard]] const glm::vec3& getUp () const;
    [[nodiscard]] const glm::mat4& getProjection () const;
    [[nodiscard]] const glm::mat4& getLookAt () const;
    [[nodiscard]] Wallpapers::CScene& getScene () const;
    [[nodiscard]] bool isOrthogonal () const;
    [[nodiscard]] float getWidth () const;
    [[nodiscard]] float getHeight () const;
    [[nodiscard]] float getFov () const;
    [[nodiscard]] float getNearZ () const;
    [[nodiscard]] float getFarZ () const;

private:
    float m_width;
    float m_height;
    bool m_isOrthogonal = false;
    glm::mat4 m_projection = {};
    glm::mat4 m_lookat = {};
    glm::vec3 m_eye;
    glm::vec3 m_center;
    glm::vec3 m_up;
    const SceneData::Camera& m_camera;
    Wallpapers::CScene& m_scene;
};
} // namespace WallpaperEngine::Render
