#pragma once
#include "math/math.hpp"

namespace rt {
namespace core {

// Camera — SOLO generación de rayos + parámetros (SPEC-B02). El bucle de
// píxeles/muestras y el integrador viven fuera (backends/cpu + core/integrator).
// `prepare()` deja precomputada la base de la cámara; tras eso `get_ray()` es
// const y thread-safe (cada hilo pasa su propia Rng).
class Camera {
public:
    float aspect_ratio = 16.0f / 9.0f;
    int image_width = 400;
    int samples_per_pixel = 10;
    int max_depth = 10;
    uint64_t seed = 7; // semilla global de reproducibilidad (default fijo, NO time(0))

    float vfov = 90;  // Vertical view angle (field of view)
    math::Point3 lookfrom = math::Point3(0,0,-1);  // Point camera is looking from
    math::Point3 lookat   = math::Point3(0,0,0);   // Point camera is looking at
    math::Vec3   vup      = math::Vec3(0,1,0);     // Camera-relative "up" direction

    float defocus_angle = 0;  // Variation angle of rays through each pixel
    float focus_dist = 10;    // Distance from camera lookfrom point to plane of perfect focus

    math::Spectrum background = math::Spectrum(0, 0, 0); // Radiancia de entorno (negro = solo luces explícitas)

    Camera(int img_width, float aspect) : aspect_ratio(aspect), image_width(img_width) {}

    // Precomputa la base de la cámara (idempotente). Llamar una vez antes de
    // usar get_ray() concurrentemente. Muta el estado derivado interno.
    void prepare() { initialize(); }

    int get_image_height() {
        initialize();
        return image_height;
    }

    // Genera el rayo primario para el píxel (i,j) con jitter y (opcional) DoF.
    // const y sin estado mutable compartido ⇒ segura desde múltiples hilos.
    math::Ray get_ray(int i, int j, math::Rng& rng) const {
        auto pixel_center = pixel00_loc + (float(i) * pixel_delta_u) + (float(j) * pixel_delta_v);
        auto pixel_sample = pixel_center + pixel_sample_square(rng);

        auto ray_origin = (defocus_angle <= 0) ? center : defocus_disk_sample(rng);
        auto ray_direction = pixel_sample - ray_origin;

        return math::Ray(ray_origin, ray_direction);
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

    math::Vec3 defocus_disk_sample(math::Rng& rng) const {
        auto p = math::random_in_unit_disk(rng);
        return center + (p.x() * defocus_disk_u) + (p.y() * defocus_disk_v);
    }

    math::Vec3 pixel_sample_square(math::Rng& rng) const {
        auto px = -0.5f + math::random_float(rng);
        auto py = -0.5f + math::random_float(rng);
        return (px * pixel_delta_u) + (py * pixel_delta_v);
    }
};

} // namespace core
} // namespace rt
