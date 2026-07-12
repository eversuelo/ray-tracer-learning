#pragma once
#include "core/hittable.hpp"
#include <memory>

namespace rt {
namespace core {

class Sphere : public Hittable {
public:
    Sphere(const math::Point3& center, float radius, std::shared_ptr<Material> m) 
        : center(center), radius(std::fmax(0.0f, radius)), mat(m) {}

    bool hit(const math::Ray& r, math::Interval ray_t, HitRecord& rec) const override {
        math::Vec3 oc = center - r.origin();
        auto a = r.direction().length_squared();
        auto h = math::dot(r.direction(), oc);
        auto c = oc.length_squared() - radius * radius;

        auto discriminant = h * h - a * c;
        if (discriminant < 0) return false;

        auto sqrtd = std::sqrt(discriminant);

        auto root = (h - sqrtd) / a;
        if (!ray_t.surrounds(root)) {
            root = (h + sqrtd) / a;
            if (!ray_t.surrounds(root)) return false;
        }

        rec.t = root;
        rec.p = r.at(rec.t);
        math::Vec3 outward_normal = (rec.p - center) / radius;
        rec.set_face_normal(r, outward_normal);
        get_sphere_uv(outward_normal, rec.uv);
        rec.mat = mat;

        return true;
    }

private:
    math::Point3 center;
    float radius;
    std::shared_ptr<Material> mat;

    static void get_sphere_uv(const math::Vec3& p, math::Vec2& uv) {
        // p: a given point on the sphere of radius one, centered at the origin.
        // u: returned value [0,1] of angle around the Y axis from X=-1.
        // v: returned value [0,1] of angle from Y=-1 to Y=+1.
        auto theta = std::acos(-p.y());
        auto phi = std::atan2(-p.z(), p.x()) + math::Pi;

        uv[0] = phi / (2 * math::Pi);
        uv[1] = theta / math::Pi;
    }
};

} // namespace core
} // namespace rt
