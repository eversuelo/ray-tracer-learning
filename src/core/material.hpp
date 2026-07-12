#pragma once

#include "math/math.hpp"
#include "core/hittable.hpp"
#include "core/texture.hpp"
#include <memory>

namespace rt {
namespace core {

class HitRecord;

class Material {
public:
    virtual ~Material() = default;

    virtual math::Spectrum emitted(const HitRecord& rec) const {
        (void)rec;
        return math::Spectrum(0,0,0);
    }

    virtual bool scatter(
        const math::Ray& r_in, const HitRecord& rec, math::Spectrum& attenuation,
        math::Ray& scattered, math::Rng& rng
    ) const = 0;

    virtual float pdf(const math::Vec3& wi, const math::Vec3& wo, const math::Normal3& n) const {
        return 0.0f;
    }

    // Recibe el HitRecord completo (y no solo la normal) para que los
    // materiales texturizados evalúen su albedo en rec.uv.
    virtual math::Spectrum eval(const math::Vec3& wi, const math::Vec3& wo, const HitRecord& rec) const {
        (void)wi; (void)wo; (void)rec;
        return math::Spectrum(0,0,0);
    }

    // Marca los materiales que aportan radiancia propia (luces). El parser lo usa
    // para poblar la lista de luces muestreables sin ramificar por tipo concreto.
    virtual bool is_emissive() const { return false; }
};

class DiffuseLight : public Material {
public:
    DiffuseLight(math::Spectrum emit) : emit(emit) {}

    bool scatter(const math::Ray& r_in, const HitRecord& rec, math::Spectrum& attenuation, math::Ray& scattered, math::Rng& rng) const override {
        return false;
    }

    bool is_emissive() const override { return true; }

    // Emisión unidireccional (solo por la cara frontal). Sin esto, NEE contra
    // la cara trasera de una luz pegada a otra superficie diverge como 1/d².
    math::Spectrum emitted(const HitRecord& rec) const override {
        return rec.front_face ? emit : math::Spectrum(0,0,0);
    }

private:
    math::Spectrum emit;
};

class Lambertian : public Material {
public:
    Lambertian(const math::Spectrum& a) : albedo(std::make_shared<SolidColor>(a)) {}
    explicit Lambertian(std::shared_ptr<Texture> tex) : albedo(std::move(tex)) {}

    bool scatter(const math::Ray& r_in, const HitRecord& rec, math::Spectrum& attenuation, math::Ray& scattered, math::Rng& rng) const override {
        (void)r_in;
        auto scatter_direction = rec.normal + math::random_unit_vector(rng);

        // Catch degenerate scatter direction
        if (scatter_direction.length_squared() < 1e-8)
            scatter_direction = rec.normal;

        scattered = math::Ray(rec.p, scatter_direction);
        attenuation = albedo->value(rec.uv);
        return true;
    }

    float pdf(const math::Vec3& wi, const math::Vec3& wo, const math::Normal3& n) const override {
        auto cosine = math::dot(n, wi);
        return cosine < 0 ? 0 : cosine / math::Pi;
    }

    math::Spectrum eval(const math::Vec3& wi, const math::Vec3& wo, const HitRecord& rec) const override {
        auto cosine = math::dot(rec.normal, wi);
        return cosine < 0 ? math::Spectrum(0,0,0) : albedo->value(rec.uv) / math::Pi;
    }

private:
    std::shared_ptr<Texture> albedo;
};

class Metal : public Material {
public:
    Metal(const math::Spectrum& a, float f) : albedo(a), fuzz(f < 1 ? f : 1) {}

    bool scatter(const math::Ray& r_in, const HitRecord& rec, math::Spectrum& attenuation, math::Ray& scattered, math::Rng& rng) const override {
        math::Vec3 reflected = math::reflect(math::unit_vector(r_in.direction()), rec.normal);
        scattered = math::Ray(rec.p, reflected + fuzz * math::random_unit_vector(rng));
        attenuation = albedo;
        return (math::dot(scattered.direction(), rec.normal) > 0);
    }

private:
    math::Spectrum albedo;
    float fuzz;
};

class Dielectric : public Material {
public:
    Dielectric(float index_of_refraction) : ir(index_of_refraction) {}

    bool scatter(const math::Ray& r_in, const HitRecord& rec, math::Spectrum& attenuation, math::Ray& scattered, math::Rng& rng) const override {
        attenuation = math::Spectrum(1.0, 1.0, 1.0);
        float refraction_ratio = rec.front_face ? (1.0 / ir) : ir;

        math::Vec3 unit_direction = math::unit_vector(r_in.direction());
        float cos_theta = std::fmin(math::dot(-unit_direction, rec.normal), 1.0);
        float sin_theta = std::sqrt(1.0 - cos_theta*cos_theta);

        bool cannot_refract = refraction_ratio * sin_theta > 1.0;
        math::Vec3 direction;

        if (cannot_refract || reflectance(cos_theta, refraction_ratio) > math::random_float(rng))
            direction = math::reflect(unit_direction, rec.normal);
        else
            direction = math::refract(unit_direction, rec.normal, refraction_ratio);

        scattered = math::Ray(rec.p, direction);
        return true;
    }

private:
    float ir; // Index of Refraction

    static float reflectance(float cosine, float ref_idx) {
        // Use Schlick's approximation for reflectance.
        auto r0 = (1 - ref_idx) / (1 + ref_idx);
        r0 = r0 * r0;
        return r0 + (1 - r0) * std::pow((1 - cosine), 5);
    }
};

} // namespace core
} // namespace rt
