#pragma once
#include "math/math.hpp"

namespace rt {
namespace core {

struct ShapeSample {
    math::Point3 p;
    math::Normal3 n;
    float pdf = 0.0f;

    // Luces delta (point_light, SPEC-R00): pdf conceptualmente infinita. El
    // estimador NO divide por pdf: contribución = f·cosθ·intensity/d², sin MIS
    // (el muestreo del BSDF jamás golpea una luz de medida cero).
    bool is_delta = false;
    math::Spectrum intensity{0, 0, 0}; // solo delta: intensidad radiante I (W/sr)

    // Probabilidad de haber ELEGIDO esta luz dentro de la lista (1/N en
    // HittableList). Las luces de área ya la incluyen vía HittableList::pdf;
    // las delta y sample_area() la necesitan explícita.
    float select_pdf = 1.0f;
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
