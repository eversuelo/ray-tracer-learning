#pragma once
#include "math/math.hpp"
#include "core/film.hpp"
#include "core/hittable.hpp"
#include "core/material.hpp"
#include <iostream>

namespace rt {
namespace core {

class Camera {
public:
    float aspect_ratio = 16.0f / 9.0f;
    int image_width = 400;
    int samples_per_pixel = 10;
    int max_depth = 10;

    float vfov = 90;  // Vertical view angle (field of view)
    math::Point3 lookfrom = math::Point3(0,0,-1);  // Point camera is looking from
    math::Point3 lookat   = math::Point3(0,0,0);   // Point camera is looking at
    math::Vec3   vup      = math::Vec3(0,1,0);     // Camera-relative "up" direction

    float defocus_angle = 0;  // Variation angle of rays through each pixel
    float focus_dist = 10;    // Distance from camera lookfrom point to plane of perfect focus

    math::Spectrum background = math::Spectrum(0, 0, 0); // Radiancia de entorno (negro = solo luces explícitas)

    Camera(int img_width, float aspect) : image_width(img_width), aspect_ratio(aspect) {}

    void render(const Hittable& world, const Hittable& lights, Film& film) {
        initialize();
        
        for (int j = 0; j < image_height; ++j) {
            for (int i = 0; i < image_width; ++i) {
                math::Spectrum pixel_color(0,0,0);
                for (int sample = 0; sample < samples_per_pixel; ++sample) {
                    math::Ray r = get_ray(i, j);
                    pixel_color += ray_color(r, max_depth, world, lights);
                }
                film.add_sample(i, j, pixel_color / samples_per_pixel);
            }
        }
    }

    int get_image_height() {
        initialize();
        return image_height;
    }

private:
    int image_height = 0;
    math::Point3 center;
    math::Point3 pixel00_loc;
    math::Vec3 pixel_delta_u;
    math::Vec3 pixel_delta_v;
    math::Vec3 u, v, w;
    math::Vec3 defocus_disk_u;
    math::Vec3 defocus_disk_v;

    void initialize() {
        if (image_height > 0) return;
        image_height = int(image_width / aspect_ratio);
        image_height = (image_height < 1) ? 1 : image_height;

        center = lookfrom;

        auto theta = math::degrees_to_radians(vfov);
        auto h = std::tan(theta/2);
        auto viewport_height = 2.0f * h * focus_dist;
        auto viewport_width = viewport_height * (float(image_width)/image_height);

        w = math::unit_vector(lookfrom - lookat);
        u = math::unit_vector(math::cross(vup, w));
        v = math::cross(w, u);

        auto viewport_u = viewport_width * u;
        auto viewport_v = viewport_height * -v;

        pixel_delta_u = viewport_u / image_width;
        pixel_delta_v = viewport_v / image_height;

        auto viewport_upper_left = center - (focus_dist * w) - viewport_u/2 - viewport_v/2;
        pixel00_loc = viewport_upper_left + 0.5f * (pixel_delta_u + pixel_delta_v);

        auto defocus_radius = focus_dist * std::tan(math::degrees_to_radians(defocus_angle / 2));
        defocus_disk_u = u * defocus_radius;
        defocus_disk_v = v * defocus_radius;
    }

    math::Ray get_ray(int i, int j) const {
        auto pixel_center = pixel00_loc + (float(i) * pixel_delta_u) + (float(j) * pixel_delta_v);
        auto pixel_sample = pixel_center + pixel_sample_square();

        auto ray_origin = (defocus_angle <= 0) ? center : defocus_disk_sample();
        auto ray_direction = pixel_sample - ray_origin;

        return math::Ray(ray_origin, ray_direction);
    }

    math::Vec3 defocus_disk_sample() const {
        auto p = math::random_in_unit_disk();
        return center + (p.x() * defocus_disk_u) + (p.y() * defocus_disk_v);
    }

    math::Vec3 pixel_sample_square() const {
        auto px = -0.5f + math::random_float();
        auto py = -0.5f + math::random_float();
        return (px * pixel_delta_u) + (py * pixel_delta_v);
    }

    // Path tracer iterativo con NEE + MIS de dos muestras (power heuristic) y
    // Ruleta Rusa sobre el throughput acumulado. Estimador del integrando
    // f(wo,wi) · |cosθi| · Li — el coseno se aplica explícitamente aquí; los
    // Material::eval() devuelven solo la BSDF f.
    math::Spectrum ray_color(const math::Ray& r_in, int max_bounces, const Hittable& world, const Hittable& lights) const {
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
            if (!rec.mat->scatter(r, rec, attenuation, scattered))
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
                radiance += throughput * sample_direct_light(rec, wo, world, lights);

                // Rebote BSDF: throughput ← f · cosθ / pdf.
                float cos_theta = math::dot(rec.normal, wi);
                math::Spectrum f = rec.mat->eval(wi, wo, rec.normal);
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
                    if (math::random_float() > survive_prob)
                        break;
                    throughput /= survive_prob;
                }
            }
        }

        return radiance;
    }

    // Contribución directa de las luces en rec.p (una muestra de área sobre las
    // luces, shadow ray de visibilidad, peso MIS frente al muestreo del BSDF).
    // Devuelve f·cosθ·Le·w / p_light, listo para multiplicar por el throughput.
    math::Spectrum sample_direct_light(const HitRecord& rec, const math::Vec3& wo,
                                       const Hittable& world, const Hittable& lights) const {
        auto l_samp = lights.sample(rec.p);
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

        math::Spectrum f = rec.mat->eval(wi, wo, rec.normal);
        float w_light = power_heuristic(p_light, rec.mat->pdf(wi, wo, rec.normal));

        return (f * cos_surface * Le * w_light) / p_light;
    }
};

} // namespace core
} // namespace rt
