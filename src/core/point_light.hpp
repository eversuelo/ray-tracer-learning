#pragma once
#include "core/hittable.hpp"
#include "core/material.hpp"
#include <memory>

namespace rt {
namespace core {

// PointLight — luz puntual delta (SPEC-R00, mínima para R04). Es un Hittable
// de medida cero: ningún rayo la golpea (hit() siempre falso), por lo que solo
// existe para el NEE. sample() devuelve una muestra DELTA (is_delta=true) con
// la intensidad radiante I (W/sr) tomada del material emisivo; el integrador
// la consume como f·cosθ·I/d² SIN MIS (no hay técnica de BSDF rival) y sin
// dividir por pdf. pdf() devuelve 0: no rompe HittableList::pdf ni el peso MIS
// de las luces de área que convivan en la lista.
class PointLight : public Hittable {
public:
    PointLight(const math::Point3& center, std::shared_ptr<Material> m)
        : center_(center), mat_(std::move(m)) {}

    bool hit(const math::Ray& r, math::Interval ray_t, HitRecord& rec) const override {
        (void)r; (void)ray_t; (void)rec;
        return false; // medida cero: invisible para rayos de cámara y de BSDF
    }

    math::Aabb bounds() const override {
        // Caja puntual; Aabb::pad_to_minimums la engorda para el BVH.
        return math::Aabb(center_, center_);
    }

    ShapeSample sample(const math::Point3& ref, math::Rng& rng) const override {
        (void)rng;
        ShapeSample s;
        s.p = center_;
        s.n = math::unit_vector(ref - center_); // radia isotrópicamente
        s.pdf = 1.0f;      // marcador > 0 (delta); el estimador NO divide por él
        s.is_delta = true;
        HitRecord fake;
        fake.front_face = true; // DiffuseLight emite por la cara frontal
        s.intensity = mat_ ? mat_->emitted(fake) : math::Spectrum(0, 0, 0);
        return s;
    }

    float pdf(const math::Point3& ref, const math::Vec3& wi) const override {
        (void)ref; (void)wi;
        return 0.0f; // una dirección jamás acierta un punto (densidad delta)
    }

private:
    math::Point3 center_;
    std::shared_ptr<Material> mat_;
};

} // namespace core
} // namespace rt
