#pragma once
#include "math/math.hpp"
#include "core/sampling.hpp"
#include <memory>

namespace rt {
namespace core {

class Material;

class HitRecord {
public:
    math::Point3 p;
    math::Normal3 normal;
    std::shared_ptr<Material> mat;
    float t;
    math::Vec2 uv;
    bool front_face;

    void set_face_normal(const math::Ray& r, const math::Normal3& outward_normal) {
        front_face = math::dot(r.direction(), outward_normal) < 0;
        normal = front_face ? outward_normal : -outward_normal;
    }
};

class Hittable {
public:
    virtual ~Hittable() = default;
    virtual bool hit(const math::Ray& r, math::Interval ray_t, HitRecord& rec) const = 0;

    // Caja envolvente en espacio de mundo. Prerrequisito del BVH (SPEC-B02):
    // toda figura debe saber acotarse. Las figuras "delgadas" (quads) devuelven
    // una caja engordada por Aabb::pad para no degenerar un slab.
    virtual math::Aabb bounds() const = 0;

    virtual ShapeSample sample(const math::Point3& ref, math::Rng& rng) const {
        (void)ref; (void)rng;
        return ShapeSample{math::Point3(0,0,0), math::Normal3(0,1,0), 0.0f};
    }

    virtual float pdf(const math::Point3& ref, const math::Vec3& wi) const {
        return 0.0f;
    }

    // Muestreo por ÁREA de la superficie (réplica P3, SPEC-R00): punto uniforme
    // sobre la superficie con pdf devuelta YA convertida a ángulo sólido,
    // pdf_ω = d²/(A·cosθ_luz). A diferencia de sample() (que muestrea el cono de
    // ángulo sólido en Sphere), aquí la mitad trasera de una esfera produce
    // cosθ_luz ≤ 0 ⇒ pdf 0 (muestra desperdiciada: la varianza extra es el punto
    // didáctico del estimador `direct-area`). Default: no soportado (pdf 0).
    virtual ShapeSample sample_area(const math::Point3& ref, math::Rng& rng) const {
        (void)ref; (void)rng;
        return ShapeSample{};
    }
};

} // namespace core
} // namespace rt
