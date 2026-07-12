#pragma once
#include "core/hittable_list.hpp"
#include "core/camera.hpp"
#include "core/paramset.hpp"
#include <string>

namespace rt {
namespace core {

class Scene {
public:
    HittableList world;
    HittableList lights;
    Camera camera;

    // Integrador seleccionado (SPEC-R00): nombre registrado en IntegratorFactory
    // + parámetros extra del bloque JSON `render.integrator` (p. ej. tmin/tmax
    // de aov-distance). Precedencia: flag CLI --integrator > JSON > default.
    std::string integrator_type = "path-mis";
    ParamSet integrator_params;

    Scene() : camera(400, 16.0f / 9.0f) {}
};

} // namespace core
} // namespace rt
