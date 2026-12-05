#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Camera.h"

using namespace WallpaperEngine;
using namespace WallpaperEngine::Render;

Camera::Camera (Wallpapers::CScene& scene, const SceneData::Camera& camera) :
    m_width (0), m_height (0), m_eye (camera.configuration.eye), m_center (camera.configuration.center),
    m_up (camera.configuration.up), m_camera (camera), m_scene (scene) {
    // get the lookat position
    // TODO: ENSURE THIS IS ONLY USED WHEN NOT DOING AN ORTOGRAPHIC CAMERA AS IT THROWS OFF POINTS
    this->m_lookat = glm::lookAt (this->getEye (), this->getCenter (), this->getUp ());
}

Camera::~Camera () = default;

const glm::vec3& Camera::getCenter () const { return this->m_center; }

const glm::vec3& Camera::getEye () const { return this->m_eye; }

const glm::vec3& Camera::getUp () const { return this->m_up; }

const glm::mat4& Camera::getProjection () const { return this->m_projection; }

const glm::mat4& Camera::getLookAt () const { return this->m_lookat; }

bool Camera::isOrthogonal () const { return this->m_isOrthogonal; }

Wallpapers::CScene& Camera::getScene () const { return this->m_scene; }

float Camera::getWidth () const { return this->m_width; }

float Camera::getHeight () const { return this->m_height; }

float Camera::getFov () const { return this->m_camera.projection.fov->value->getFloat (); }

float Camera::getNearZ () const { return this->m_camera.projection.nearz->value->getFloat (); }

float Camera::getFarZ () const { return this->m_camera.projection.farz->value->getFloat (); }

void Camera::setOrthogonalProjection (const float width, const float height) {
    this->m_width = width;
    this->m_height = height;

    float nearz = this->m_camera.projection.nearz->value->getFloat ();
    float farz = this->m_camera.projection.farz->value->getFloat ();

    this->m_projection = glm::ortho<float> (-width / 2.0, width / 2.0, -height / 2.0, height / 2.0, nearz, farz);
    // the scene file's eye cancels the look-at matrix' one: it shows nothing, the editor left it where it was panned to
    this->m_projection = glm::translate (this->m_projection, this->m_camera.configuration.eye);
    this->m_isOrthogonal = true;
    // so scripts get the camera every 2D scene has, from the canvas' lower left corner: eye 0 0 0 is the scene as it is
    this->m_center = this->m_camera.configuration.center - this->m_camera.configuration.eye;
    this->m_eye = glm::vec3 (0.0f);
}

void Camera::setTransforms (const glm::vec3& eye, const glm::vec3& center, const glm::vec3& up) {
    this->m_eye = eye;
    this->m_center = center;
    this->m_up = up;

    if (!this->m_isOrthogonal) {
	this->m_lookat = glm::lookAt (eye, center, up);
	return;
    }

    this->m_lookat = orthogonalLookAt (
	this->m_camera.configuration.eye, { eye, center, up }, glm::vec2 (this->m_width, this->m_height)
    );
}

glm::mat4 Camera::orthogonalLookAt (const glm::vec3& sceneEye, const Transforms& script, const glm::vec2& size) {
    // layers sit around the canvas' middle with y pointing down, scripts count from its lower left corner with y up
    const glm::vec3 middle (size / 2.0f, 0.0f);
    const glm::mat4 flip = glm::scale (glm::mat4 (1.0f), glm::vec3 (1.0f, -1.0f, 1.0f));

    // the projection still carries the scene file's eye: taken out first, a scene whose eye is not 0 0 0 moved with
    // every camera a script set (by twice the eye's height for the camera getCameraTransforms () gave)
    return glm::translate (glm::mat4 (1.0f), -sceneEye)
	* (flip * glm::translate (glm::mat4 (1.0f), -middle) * glm::lookAt (script.eye, script.center, script.up)
	   * glm::translate (glm::mat4 (1.0f), middle) * flip);
}
