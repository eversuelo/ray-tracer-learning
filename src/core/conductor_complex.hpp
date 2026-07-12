#pragma once
#include "math/math.hpp"
#include "core/material.hpp"
#include <cmath>

namespace rt {
namespace core {

// ConductorComplex — conductor de microfacetas de la réplica P4 (SPEC-R04,
// ADR-0021). NO confundir con SPEC-M02 (GGX+Schlick+VNDF): aquí es
//   * distribución **Beckmann**  D(ωh) = exp(−tan²θh/α²) / (π α² cos⁴θh)
//   * sombreado **Smith G1 racional** de Beckmann (a = 1/(α tanθ))
//   * **Fresnel conductor exacto por canal RGB** con η y κ (promedio r⊥/r∥)
//   * BRDF = F·G·D / (4 |n·ωi| |n·ωo|)
//   * muestreo de importancia de D: θh = atan(√(−α² ln(1−ξ))),
//     pdf = D(ωh)·(ωh·n) / (4 |ωo·ωh|)  (Jacobiano del reflect)
// Convención del integrador (ADR-0016): eval() devuelve solo f (el cosθ lo
// aplica el integrador); pdf() > 0 ⇒ entra al NEE+MIS como material difuso.
// Referencia: PBRT §8.4 (Beckmann), §8.2 (FrConductor); Walter et al. 2007.
class ConductorComplex : public Material {
public:
    ConductorComplex(const math::Spectrum& eta, const math::Spectrum& kappa, float alpha)
        : eta_(eta), kappa_(kappa), alpha_(alpha < 1e-4f ? 1e-4f : alpha) {}

    bool scatter(const math::Ray& r_in, const HitRecord& rec, math::Spectrum& attenuation,
                 math::Ray& scattered, math::Rng& rng) const override {
        math::Vec3 wo = -math::unit_vector(r_in.direction());
        if (math::dot(wo, rec.normal) <= 0) return false;

        // Muestreo de D (Beckmann): tan²θh = −α² ln(1−ξ₁), φ = 2πξ₂.
        float xi1 = math::random_float(rng);
        float xi2 = math::random_float(rng);
        float tan2_theta = -alpha_ * alpha_ * std::log(1.0f - xi1); // ξ₁<1 siempre (24 bits)
        float cos_theta = 1.0f / std::sqrt(1.0f + tan2_theta);
        float sin_theta = std::sqrt(std::fmax(0.0f, 1.0f - cos_theta * cos_theta));
        float phi = 2.0f * math::Pi * xi2;

        // ONB alrededor de la normal de shading.
        math::Vec3 t, b;
        onb(rec.normal, t, b);
        math::Vec3 wh = std::cos(phi) * sin_theta * t + std::sin(phi) * sin_theta * b
                      + cos_theta * rec.normal;

        math::Vec3 wi = math::reflect(-wo, wh);
        if (math::dot(wi, rec.normal) <= 0) return false; // bajo el horizonte: absorbida

        scattered = math::Ray(rec.p, wi);
        attenuation = math::Spectrum(1, 1, 1); // no usada: pdf>0 ⇒ el integrador usa eval/pdf
        return true;
    }

    float pdf(const math::Vec3& wi, const math::Vec3& wo, const math::Normal3& n) const override {
        float cos_i = math::dot(n, wi);
        float cos_o = math::dot(n, wo);
        if (cos_i <= 0 || cos_o <= 0) return 0.0f;
        math::Vec3 h = wi + wo;
        if (h.length_squared() < 1e-16f) return 0.0f;
        math::Vec3 wh = math::unit_vector(h);
        float cos_h = math::dot(wh, n);
        float dot_oh = math::dot(wo, wh);
        if (cos_h <= 0 || dot_oh <= 0) return 0.0f;
        return beckmann_d(cos_h) * cos_h / (4.0f * dot_oh);
    }

    math::Spectrum eval(const math::Vec3& wi, const math::Vec3& wo, const HitRecord& rec) const override {
        const math::Normal3& n = rec.normal;
        float cos_i = math::dot(n, wi);
        float cos_o = math::dot(n, wo);
        if (cos_i <= 0 || cos_o <= 0) return math::Spectrum(0, 0, 0);
        math::Vec3 h = wi + wo;
        if (h.length_squared() < 1e-16f) return math::Spectrum(0, 0, 0);
        math::Vec3 wh = math::unit_vector(h);
        float cos_h = math::dot(wh, n);
        if (cos_h <= 0) return math::Spectrum(0, 0, 0);

        float D = beckmann_d(cos_h);
        float G = smith_g1(cos_i) * smith_g1(cos_o);
        math::Spectrum F = fresnel_conductor(std::fabs(math::dot(wi, wh)));
        return F * (D * G / (4.0f * cos_i * cos_o));
    }

private:
    math::Spectrum eta_, kappa_;
    float alpha_;

    static void onb(const math::Normal3& n, math::Vec3& t, math::Vec3& b) {
        math::Vec3 a = (std::fabs(n.x()) > 0.9f) ? math::Vec3(0, 1, 0) : math::Vec3(1, 0, 0);
        t = math::unit_vector(math::cross(n, a));
        b = math::cross(n, t);
    }

    // D(ωh) = exp(−tan²θ/α²) / (π α² cos⁴θ)
    float beckmann_d(float cos_h) const {
        float cos2 = cos_h * cos_h;
        float tan2 = (1.0f - cos2) / cos2;
        float cos4 = cos2 * cos2;
        return std::exp(-tan2 / (alpha_ * alpha_)) / (math::Pi * alpha_ * alpha_ * cos4);
    }

    // Aproximación racional de Smith para Beckmann (Walter 2007 / PBRT):
    // a = 1/(α tanθ); a<1.6 ⇒ (3.535a+2.181a²)/(1+2.276a+2.577a²); si no, 1.
    float smith_g1(float cos_v) const {
        float cos2 = cos_v * cos_v;
        float tan_v = std::sqrt(std::fmax(0.0f, 1.0f - cos2)) / cos_v;
        if (tan_v <= 0) return 1.0f;
        float a = 1.0f / (alpha_ * tan_v);
        if (a >= 1.6f) return 1.0f;
        return (3.535f * a + 2.181f * a * a) / (1.0f + 2.276f * a + 2.577f * a * a);
    }

    // Fresnel conductor exacto por canal (PBRT §8.2, forma a²+b²): promedio de
    // r⊥ y r∥. En θ=0 se reduce a ((η−1)²+κ²)/((η+1)²+κ²).
    math::Spectrum fresnel_conductor(float cos_i) const {
        cos_i = math::Interval(0.0f, 1.0f).clamp(cos_i);
        float cos2 = cos_i * cos_i;
        float sin2 = 1.0f - cos2;
        math::Spectrum out;
        for (int c = 0; c < 3; ++c) {
            float e2 = eta_[c] * eta_[c];
            float k2 = kappa_[c] * kappa_[c];
            float t0 = e2 - k2 - sin2;
            float a2b2 = std::sqrt(std::fmax(0.0f, t0 * t0 + 4.0f * e2 * k2));
            float t1 = a2b2 + cos2;
            float a = std::sqrt(std::fmax(0.0f, 0.5f * (a2b2 + t0)));
            float t2 = 2.0f * a * cos_i;
            float rs = (t1 - t2) / (t1 + t2);
            float t3 = cos2 * a2b2 + sin2 * sin2;
            float t4 = t2 * sin2;
            float rp = rs * (t3 - t4) / (t3 + t4);
            out[c] = 0.5f * (rs + rp);
        }
        return out;
    }
};

} // namespace core
} // namespace rt
