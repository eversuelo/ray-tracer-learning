#pragma once
#include "math/math.hpp"

namespace rt {
namespace core {

struct ShapeSample {
    math::Point3 p;
    math::Normal3 n;
    float pdf;
};

struct BsdfSample {
    math::Vec3 wi;      // incident direction (generated)
    math::Spectrum f;   // bsdf evaluated value
    float pdf;          // probability density
    bool is_specular;   // true for pure mirrors/glass
};

// Power heuristic (beta=2, Veach 1997) para combinar dos técnicas de muestreo.
// Devuelve el peso de la técnica con densidad pf frente a la de densidad pg.
inline float power_heuristic(float pf, float pg) {
    float f2 = pf * pf;
    float g2 = pg * pg;
    float denom = f2 + g2;
    return denom > 0 ? f2 / denom : 0.0f;
}

} // namespace core
} // namespace rt
