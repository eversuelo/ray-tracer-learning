#pragma once
#include "core/hittable_list.hpp"
#include "core/camera.hpp"

namespace rt {
namespace core {

class Scene {
public:
    HittableList world;
    HittableList lights;
    Camera camera;

    Scene() : camera(400, 16.0f / 9.0f) {}
};

} // namespace core
} // namespace rt
