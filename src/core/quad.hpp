#pragma once
#include "core/hittable.hpp"
#include "math/math.hpp"
#include <memory>
#include <cmath>

namespace rt {
namespace core {

class Quad : public Hittable {
public:
    Quad(const math::Point3& _Q, const math::Vec3& _u, const math::Vec3& _v, std::shared_ptr<Material> m)
      : Q(_Q), u(_u), v(_v), mat(m)
    {
        auto n = math::cross(u, v);
        normal = math::unit_vector(n);
        D = math::dot(normal, Q);
        w = n / math::dot(n, n);
        area = n.length();
    }

    bool hit(const math::Ray& r, math::Interval ray_t, HitRecord& rec) const override {
        auto denom = math::dot(normal, r.direction());

        // No hit if the ray is parallel to the plane.
        if (std::fabs(denom) < 1e-8)
            return false;

        // Return false if the hit point parameter t is outside the ray interval.
        auto t = (D - math::dot(normal, r.origin())) / denom;
        if (!ray_t.contains(t))
            return false;

        // Determine the hit point lies within the planar shape using its plane coordinates.
        auto intersection = r.at(t);
        math::Vec3 planar_hitpt_vector = intersection - Q;
        auto alpha = math::dot(w, math::cross(planar_hitpt_vector, v));
        auto beta = math::dot(w, math::cross(u, planar_hitpt_vector));

        if (!is_interior(alpha, beta, rec))
            return false;

        // Ray hits the 2D shape; set the rest of the hit record and return true.
        rec.t = t;
        rec.p = intersection;
        rec.mat = mat;
        rec.set_face_normal(r, normal);

        return true;
    }

    math::Aabb bounds() const override {
        // Envolvente de las cuatro esquinas (dos diagonales). El quad es plano,
        // así que un eje queda degenerado: Aabb lo engorda con pad (RTNW).
        math::Aabb diag1(Q, Q + u + v);
        math::Aabb diag2(Q + u, Q + v);
        return math::Aabb(diag1, diag2);
    }

private:
    math::Point3 Q;
    math::Vec3 u, v;
    std::shared_ptr<Material> mat;
    math::Vec3 normal;
    float D;
    math::Vec3 w;

    bool is_interior(float a, float b, HitRecord& rec) const {
        if ((a < 0) || (1 < a) || (b < 0) || (1 < b))
            return false;
        rec.uv = math::Vec2(a, b);
        return true;
    }

public:
    ShapeSample sample(const math::Point3& ref, math::Rng& rng) const override {
        (void)ref;
        auto p = Q + (math::random_float(rng) * u) + (math::random_float(rng) * v);
        return ShapeSample{p, normal, 1.0f / area};
    }

    float pdf(const math::Point3& ref, const math::Vec3& wi) const override {
        HitRecord rec;
        if (!this->hit(math::Ray(ref, wi), math::Interval(0.001f, math::Infinity), rec))
            return 0;

        auto distance_squared = rec.t * rec.t * wi.length_squared();
        auto cosine = std::fabs(math::dot(wi, rec.normal) / wi.length());
        
        return distance_squared / (cosine * area);
    }
private:
    float area;
};

} // namespace core
} // namespace rt
