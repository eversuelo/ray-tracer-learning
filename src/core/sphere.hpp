#pragma once
#include "core/hittable.hpp"
#include <memory>

namespace rt {
namespace core {

class Sphere : public Hittable {
public:
    // El radio puede ser negativo: la normal (p−centro)/radio se invierte y la
    // esfera queda "del revés" (truco RTOW de la esfera hueca de vidrio, SPEC-E04).
    Sphere(const math::Point3& center, float radius, std::shared_ptr<Material> m)
        : center(center), radius(radius), mat(m) {}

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

    math::Aabb bounds() const override {
        // |radius|: una esfera de radio negativo (RTOW hueca) ocupa el mismo volumen.
        float r = std::fabs(radius);
        math::Vec3 rvec(r, r, r);
        return math::Aabb(center - rvec, center + rvec);
    }

    // Muestreo del ángulo sólido subtendido por la esfera desde `ref`
    // (cono uniforme; RTiOW "Sampling Lights Directionally" / PBRT §6.2).
    // Devuelve un punto sobre la esfera en la dirección muestreada y la pdf
    // en ángulo sólido, lista para NEE. Habilita esferas emisivas en el NEE.
    ShapeSample sample(const math::Point3& ref, math::Rng& rng) const override {
        math::Vec3 dir = center - ref;
        float dist2 = dir.length_squared();
        float r2 = radius * radius;

        // ref dentro (o sobre) la esfera: cae a muestreo direccional uniforme.
        if (dist2 <= r2) {
            math::Vec3 wi = math::random_unit_vector(rng);
            math::Point3 p = ref + wi; // punto arbitrario en la dirección
            return ShapeSample{p, math::unit_vector(p - center), 1.0f / (4.0f * math::Pi)};
        }

        float cos_theta_max = std::sqrt(std::fmax(0.0f, 1.0f - r2 / dist2));

        // Base ortonormal (ONB) alrededor de la dirección al centro.
        math::Vec3 w = math::unit_vector(dir);
        math::Vec3 a = (std::fabs(w.x()) > 0.9f) ? math::Vec3(0, 1, 0) : math::Vec3(1, 0, 0);
        math::Vec3 vb = math::unit_vector(math::cross(w, a));
        math::Vec3 ub = math::cross(w, vb);

        float r1 = rng.next_float();
        float r2s = rng.next_float();
        float cos_theta = 1.0f - r2s * (1.0f - cos_theta_max);
        float sin_theta = std::sqrt(std::fmax(0.0f, 1.0f - cos_theta * cos_theta));
        float phi = 2.0f * math::Pi * r1;

        math::Vec3 wi = ub * (std::cos(phi) * sin_theta) + vb * (std::sin(phi) * sin_theta) + w * cos_theta;
        wi = math::unit_vector(wi);

        // Punto real de impacto sobre la esfera (para el shadow ray y la distancia).
        HitRecord rec;
        math::Point3 p;
        math::Normal3 n;
        if (hit(math::Ray(ref, wi), math::Interval(0.001f, math::Infinity), rec)) {
            p = rec.p;
            n = rec.normal;
        } else {
            p = center - std::fabs(radius) * w; // punto más cercano (fallback numérico)
            n = math::unit_vector(p - center);
        }

        float solid_angle = 2.0f * math::Pi * (1.0f - cos_theta_max);
        float pdf = solid_angle > 0 ? 1.0f / solid_angle : 0.0f;
        return ShapeSample{p, n, pdf};
    }

    // Muestreo por ÁREA (réplica P3, SPEC-R00): punto uniforme sobre la esfera,
    // pdf_area = 1/(4πr²), convertida a ángulo sólido con el Jacobiano
    // d²/cosθ_luz ⇒ pdf_ω = d²/(A·cosθ_luz). Si el punto cae en la cara trasera
    // (cosθ_luz ≤ 0) devuelve pdf 0: la muestra se desperdicia (a propósito —
    // es el estimador didáctico naive, con el doble de varianza que el cono).
    ShapeSample sample_area(const math::Point3& ref, math::Rng& rng) const override {
        float r_abs = std::fabs(radius);
        math::Point3 p = center + r_abs * math::random_unit_vector(rng);
        math::Normal3 n = math::unit_vector(p - center);

        math::Vec3 to_p = p - ref;
        float dist2 = to_p.length_squared();
        if (dist2 < 1e-12f) return ShapeSample{};
        math::Vec3 wi = to_p / std::sqrt(dist2);

        float cos_light = math::dot(n, -wi);
        if (cos_light <= 0) return ShapeSample{}; // cara trasera: pdf 0

        float area = 4.0f * math::Pi * r_abs * r_abs;
        float pdf_omega = dist2 / (area * cos_light);
        return ShapeSample{p, n, pdf_omega};
    }

    float pdf(const math::Point3& ref, const math::Vec3& wi) const override {
        HitRecord rec;
        if (!hit(math::Ray(ref, wi), math::Interval(0.001f, math::Infinity), rec))
            return 0.0f; // la dirección no cae dentro del cono de la esfera

        float dist2 = (center - ref).length_squared();
        float r2 = radius * radius;
        if (dist2 <= r2)
            return 1.0f / (4.0f * math::Pi);

        float cos_theta_max = std::sqrt(std::fmax(0.0f, 1.0f - r2 / dist2));
        float solid_angle = 2.0f * math::Pi * (1.0f - cos_theta_max);
        return solid_angle > 0 ? 1.0f / solid_angle : 0.0f;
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
