#pragma once
#include "math/math.hpp"
#include "core/hittable.hpp"
#include "core/material.hpp"
#include "core/sampling.hpp"

namespace rt {
namespace core {

// Integrator — interfaz mínima de un estimador de radiancia (SPEC-R00).
// El backend deja de instanciar PathIntegrator a pelo: recibe el integrador
// construido vía IntegratorFactory (invariante 2). Sin estado mutable:
// compartible entre hilos.
class Integrator {
public:
    virtual ~Integrator() = default;
    virtual math::Spectrum Li(const math::Ray& r_in, int max_bounces,
                              const Hittable& world, const Hittable& lights,
                              const math::Spectrum& background, math::Rng& rng) const = 0;
};

// PathIntegrator — path tracer iterativo con NEE + MIS de dos muestras
// (power heuristic), emisión unidireccional y Ruleta Rusa sobre el throughput
// (ADR-0016). Se extrae de Camera (SPEC-B02) para que el backend CPU sea el
// dueño del bucle de píxeles y el integrador viva en `core` como unidad
// invocable, SIN duplicar su lógica (invariante 1: sin I/O ni backend aquí).
//
// La lógica es idéntica byte-a-byte a la que vivía en Camera::ray_color: el
// orden de consumo del RNG no cambia, por lo que el render es reproducible y
// equivalente al pre-refactor con la misma semilla.
class PathIntegrator : public Integrator {
public:
    // Estimador del integrando f(wo,wi)·|cosθi|·Li. `background` es la radiancia
    // de entorno (antes miembro de Camera). El coseno se aplica explícitamente
    // aquí; Material::eval() devuelve solo la BSDF f.
    math::Spectrum Li(const math::Ray& r_in, int max_bounces,
                      const Hittable& world, const Hittable& lights,
                      const math::Spectrum& background, math::Rng& rng) const override {
        math::Spectrum radiance(0, 0, 0);
        math::Spectrum throughput(1, 1, 1);
        math::Ray r = r_in;

        // Tras un rebote delta (o en el rayo primario) la emisión se acumula
        // con peso 1: no existe técnica de luz rival con la cual combinar.
        bool specular_bounce = true;
        float prev_bsdf_pdf = 0.0f;

        for (int bounce = 0; bounce < max_bounces; ++bounce) {
            HitRecord rec;
            if (!world.hit(r, math::Interval(0.001f, math::Infinity), rec)) {
                radiance += throughput * background;
                break;
            }

            // Emisión en el punto de impacto. Si el rebote anterior fue difuso,
            // esta misma luz pudo generarse vía NEE: se pondera con MIS.
            math::Spectrum emission = rec.mat->emitted(rec);
            if (emission.x() > 0 || emission.y() > 0 || emission.z() > 0) {
                float weight = 1.0f;
                if (!specular_bounce) {
                    float p_light = lights.pdf(r.origin(), math::unit_vector(r.direction()));
                    weight = power_heuristic(prev_bsdf_pdf, p_light);
                }
                radiance += throughput * emission * weight;
            }

            math::Ray scattered;
            math::Spectrum attenuation;
            if (!rec.mat->scatter(r, rec, attenuation, scattered, rng))
                break; // material puramente emisivo o rayo absorbido

            math::Vec3 wo = -math::unit_vector(r.direction());
            math::Vec3 wi = math::unit_vector(scattered.direction());
            float pdf_bsdf = rec.mat->pdf(wi, wo, rec.normal);

            if (pdf_bsdf <= 0) {
                // BSDF delta (espejo/cristal): NEE es imposible y attenuation
                // ya equivale a f·cos/pdf de la distribución delta.
                throughput = throughput * attenuation;
                specular_bounce = true;
            } else {
                // Next Event Estimation: muestra explícita de las luces.
                radiance += throughput * sample_direct_light(rec, wo, world, lights, rng);

                // Rebote BSDF: throughput ← f · cosθ / pdf.
                float cos_theta = math::dot(rec.normal, wi);
                math::Spectrum f = rec.mat->eval(wi, wo, rec);
                throughput = throughput * f * cos_theta / pdf_bsdf;
                specular_bounce = false;
                prev_bsdf_pdf = pdf_bsdf;
            }

            r = math::Ray(rec.p, wi);

            // Ruleta Rusa sobre el throughput acumulado (estilo PBRT): solo se
            // aplica a caminos ya atenuados (<1) para no inflar los brillantes;
            // la terminación de los demás la garantiza max_bounces.
            if (bounce >= 4) {
                float rr = math::max_component(throughput);
                if (rr < 1.0f) {
                    float survive_prob = std::fmax(0.05f, rr);
                    if (math::random_float(rng) > survive_prob)
                        break;
                    throughput /= survive_prob;
                }
            }
        }

        return radiance;
    }

private:
    // Contribución directa de las luces en rec.p (una muestra de área sobre las
    // luces, shadow ray de visibilidad, peso MIS frente al muestreo del BSDF).
    // Devuelve f·cosθ·Le·w / p_light, listo para multiplicar por el throughput.
    math::Spectrum sample_direct_light(const HitRecord& rec, const math::Vec3& wo,
                                       const Hittable& world, const Hittable& lights,
                                       math::Rng& rng) const {
        auto l_samp = lights.sample(rec.p, rng);
        if (l_samp.pdf <= 0)
            return math::Spectrum(0, 0, 0); // escena sin luces muestreables

        math::Vec3 to_light = l_samp.p - rec.p;
        float dist = to_light.length();
        if (dist < 1e-6f)
            return math::Spectrum(0, 0, 0);
        math::Vec3 wi = to_light / dist;

        float cos_surface = math::dot(rec.normal, wi);
        if (cos_surface <= 0)
            return math::Spectrum(0, 0, 0); // la luz queda bajo el horizonte

        // Luz DELTA (point_light, SPEC-R00): pdf conceptualmente infinita ⇒ sin
        // MIS (el BSDF no puede golpear una luz de medida cero). Contribución
        // determinista = f·cosθ·I/d², dividida solo por la prob. de selección
        // de la luz (1/N). Este branch no altera el flujo ni el consumo de RNG
        // de las luces de área (corpus byte-idéntico).
        if (l_samp.is_delta) {
            HitRecord shadow_rec;
            if (world.hit(math::Ray(rec.p, wi), math::Interval(0.001f, math::Infinity), shadow_rec)
                && shadow_rec.t < 0.999f * dist)
                return math::Spectrum(0, 0, 0); // ocluida
            math::Spectrum f = rec.mat->eval(wi, wo, rec);
            return f * cos_surface * l_samp.intensity / (dist * dist * l_samp.select_pdf);
        }

        // Densidad real de la técnica en ángulo sólido: incluye el Jacobiano
        // d²/(cos_l·A) y el 1/N de la selección de luz (HittableList::pdf).
        float p_light = lights.pdf(rec.p, wi);
        if (p_light <= 0)
            return math::Spectrum(0, 0, 0);

        // Visibilidad: el hit más cercano del shadow ray debe ser la propia luz.
        HitRecord shadow_rec;
        if (!world.hit(math::Ray(rec.p, wi), math::Interval(0.001f, math::Infinity), shadow_rec))
            return math::Spectrum(0, 0, 0);
        if (shadow_rec.t < 0.999f * dist)
            return math::Spectrum(0, 0, 0); // ocluida

        math::Spectrum Le = shadow_rec.mat->emitted(shadow_rec);
        if (Le.x() <= 0 && Le.y() <= 0 && Le.z() <= 0)
            return math::Spectrum(0, 0, 0);

        math::Spectrum f = rec.mat->eval(wi, wo, rec);
        float w_light = power_heuristic(p_light, rec.mat->pdf(wi, wo, rec.normal));

        return (f * cos_surface * Le * w_light) / p_light;
    }
};

} // namespace core
} // namespace rt
