#pragma once
#include "core/integrator.hpp"

// Estimadores didácticos de la réplica "objective" (SPEC-R00, ADR-0020).
// Todos son integradores a 1 REBOTE: radiancia = emisión vista directamente +
// f·Le·cosθ/pdf con UNA muestra (rayo secundario o de sombra) por camino.
// Sirven para comparar la varianza de las cuatro técnicas de muestreo de
// iluminación directa (P2/P3 del curso) — no sustituyen a `path-mis`.
//
// Limitación deliberada: solo materiales con BSDF evaluable (pdf > 0 vía
// Material::eval). Un espejo/vidrio delta devuelve eval()=0 y sale negro.
namespace rt {
namespace core {

// Iluminación directa con muestreo DIRECCIONAL: hemisferio uniforme (1/2π),
// esfera uniforme (1/4π) o coseno-hemisférico (cosθ/π). El rayo secundario
// recoge Le del primer emisor que toque (o del background en un miss).
class DirectDirectionalIntegrator : public Integrator {
public:
    enum class Strategy { Hemisphere, Sphere, Cosine };

    explicit DirectDirectionalIntegrator(Strategy s) : strategy_(s) {}

    math::Spectrum Li(const math::Ray& r_in, int max_bounces,
                      const Hittable& world, const Hittable& lights,
                      const math::Spectrum& background, math::Rng& rng) const override {
        (void)max_bounces; (void)lights;
        HitRecord rec;
        if (!world.hit(r_in, math::Interval(0.001f, math::Infinity), rec))
            return background;

        // Emisión vista directamente (peso 1: no hay técnica rival).
        math::Spectrum radiance = rec.mat->emitted(rec);

        math::Vec3 wi;
        float pdf = 0.0f;
        switch (strategy_) {
            case Strategy::Hemisphere:
                wi = math::random_on_hemisphere(rec.normal, rng);
                pdf = 1.0f / (2.0f * math::Pi);
                break;
            case Strategy::Sphere:
                wi = math::random_unit_vector(rng);
                pdf = 1.0f / (4.0f * math::Pi);
                break;
            case Strategy::Cosine: {
                // Truco RTOW: n + vector unitario aleatorio ⇒ densidad cosθ/π.
                math::Vec3 dir = rec.normal + math::random_unit_vector(rng);
                if (dir.length_squared() < 1e-8f) dir = rec.normal;
                wi = math::unit_vector(dir);
                float cos_theta = math::dot(rec.normal, wi);
                if (cos_theta <= 0) return radiance;
                pdf = cos_theta / math::Pi;
                break;
            }
        }

        float cos_surface = math::dot(rec.normal, wi);
        if (cos_surface <= 0)
            return radiance; // bajo el horizonte (posible en Strategy::Sphere): aporta 0

        HitRecord lrec;
        math::Spectrum Le = world.hit(math::Ray(rec.p, wi), math::Interval(0.001f, math::Infinity), lrec)
                                ? lrec.mat->emitted(lrec)
                                : background;
        if (Le.x() <= 0 && Le.y() <= 0 && Le.z() <= 0)
            return radiance;

        math::Vec3 wo = -math::unit_vector(r_in.direction());
        math::Spectrum f = rec.mat->eval(wi, wo, rec);
        radiance += f * cos_surface * Le / pdf;
        return radiance;
    }

private:
    Strategy strategy_;
};

// Iluminación directa muestreando la FUENTE por área (P3): un punto uniforme
// sobre la superficie emisora, pdf_ω = d²/(A·cosθ_luz) (Hittable::sample_area),
// más un shadow ray de visibilidad. Sin MIS: una sola técnica.
class DirectAreaIntegrator : public Integrator {
public:
    math::Spectrum Li(const math::Ray& r_in, int max_bounces,
                      const Hittable& world, const Hittable& lights,
                      const math::Spectrum& background, math::Rng& rng) const override {
        (void)max_bounces;
        HitRecord rec;
        if (!world.hit(r_in, math::Interval(0.001f, math::Infinity), rec))
            return background;

        math::Spectrum radiance = rec.mat->emitted(rec);

        auto ls = lights.sample_area(rec.p, rng);
        if (ls.pdf <= 0)
            return radiance; // cara trasera de la esfera o luz sin sample_area

        math::Vec3 to_light = ls.p - rec.p;
        float dist = to_light.length();
        if (dist < 1e-6f) return radiance;
        math::Vec3 wi = to_light / dist;

        float cos_surface = math::dot(rec.normal, wi);
        if (cos_surface <= 0) return radiance;

        // Visibilidad: el hit más cercano debe ser (numéricamente) el punto de luz.
        HitRecord srec;
        if (!world.hit(math::Ray(rec.p, wi), math::Interval(0.001f, math::Infinity), srec))
            return radiance;
        if (srec.t < 0.999f * dist)
            return radiance; // ocluida

        math::Spectrum Le = srec.mat->emitted(srec);
        if (Le.x() <= 0 && Le.y() <= 0 && Le.z() <= 0)
            return radiance;

        math::Vec3 wo = -math::unit_vector(r_in.direction());
        math::Spectrum f = rec.mat->eval(wi, wo, rec);
        radiance += f * cos_surface * Le / (ls.pdf * ls.select_pdf);
        return radiance;
    }
};

// AOV de distancia (P1): t·|dir| del primer hit remapeado linealmente con
// [tmin,tmax] y clampeado a [0,1]; cerca ⇒ oscuro, lejos ⇒ claro; miss ⇒ 1.
// OJO: la salida pasa por el pipeline normal de escritura, que aplica gamma
// sRGB (sqrt) al final (invariante 6) — el gradiente queda aclarado respecto
// al remapeo lineal puro del curso, pero sigue siendo monótono en distancia.
class AovDistanceIntegrator : public Integrator {
public:
    AovDistanceIntegrator(float tmin, float tmax) : tmin_(tmin), tmax_(tmax) {}

    math::Spectrum Li(const math::Ray& r_in, int max_bounces,
                      const Hittable& world, const Hittable& lights,
                      const math::Spectrum& background, math::Rng& rng) const override {
        (void)max_bounces; (void)lights; (void)background; (void)rng;
        HitRecord rec;
        float v = 1.0f; // miss = infinitamente lejos
        if (world.hit(r_in, math::Interval(0.001f, math::Infinity), rec)) {
            // rec.t está en unidades de |dir| (la cámara NO normaliza el rayo).
            float dist = rec.t * r_in.direction().length();
            v = math::Interval(0.0f, 1.0f).clamp((dist - tmin_) / (tmax_ - tmin_));
        }
        return math::Spectrum(v, v, v);
    }

private:
    float tmin_, tmax_;
};

// AOV de normales: n·0.5+0.5 del primer hit (normal de shading, orientada a la
// cámara por set_face_normal); miss ⇒ negro. Mismo aviso de gamma que arriba.
class AovNormalIntegrator : public Integrator {
public:
    math::Spectrum Li(const math::Ray& r_in, int max_bounces,
                      const Hittable& world, const Hittable& lights,
                      const math::Spectrum& background, math::Rng& rng) const override {
        (void)max_bounces; (void)lights; (void)background; (void)rng;
        HitRecord rec;
        if (!world.hit(r_in, math::Interval(0.001f, math::Infinity), rec))
            return math::Spectrum(0, 0, 0);
        return 0.5f * (rec.normal + math::Vec3(1, 1, 1));
    }
};

} // namespace core
} // namespace rt
