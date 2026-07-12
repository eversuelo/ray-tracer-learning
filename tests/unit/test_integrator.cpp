#include <catch2/catch_all.hpp>
#include "core/camera.hpp"
#include "core/film.hpp"
#include "core/sphere.hpp"
#include "core/quad.hpp"
#include "core/hittable_list.hpp"
#include "core/material.hpp"
#include "core/sampling.hpp"
#include "backends/cpu/cpu_renderer.hpp"

using namespace rt;
using Catch::Approx;

// Helper: render de referencia single-thread vía el backend CPU (SPEC-B02).
static void render_ref(core::Camera& cam, const core::Hittable& world,
                       const core::Hittable& lights, core::Film& film) {
    backends::cpu::CpuRenderer{}.render_tiles(
        cam, world, lights, film,
        cam.samples_per_pixel, cam.max_depth, cam.seed, 1);
}

TEST_CASE("Power heuristic: partición de la unidad", "[mis]") {
    // w(f,g) + w(g,f) == 1 para densidades positivas cualesquiera
    float pairs[][2] = {{0.5f, 0.5f}, {1.0f, 3.0f}, {0.001f, 100.0f}, {7.0f, 0.0f}};
    for (auto& p : pairs) {
        float sum = core::power_heuristic(p[0], p[1]) + core::power_heuristic(p[1], p[0]);
        if (p[0] + p[1] > 0)
            REQUIRE(sum == Approx(1.0f).margin(1e-6f));
    }
    // Ambas densidades nulas: peso 0, sin división por cero
    REQUIRE(core::power_heuristic(0.0f, 0.0f) == 0.0f);
}

TEST_CASE("Lambertian: pdf integra a 1 sobre el hemisferio", "[bsdf]") {
    core::Lambertian mat(math::Spectrum(0.7f, 0.7f, 0.7f));
    math::Normal3 n(0, 1, 0);
    math::Vec3 wo(0, 1, 0);
    math::Rng rng(2024);

    // MC con direcciones uniformes en el hemisferio (pdf uniforme = 1/2π):
    // E[pdf_bsdf / pdf_unif] = ∫ pdf_bsdf dω = 1
    const int N = 200000;
    double sum = 0.0;
    for (int i = 0; i < N; ++i) {
        math::Vec3 wi = math::random_on_hemisphere(n, rng);
        sum += mat.pdf(wi, wo, n) * 2.0 * math::Pi;
    }
    REQUIRE(sum / N == Approx(1.0).margin(0.02));
}

TEST_CASE("Lambertian: reciprocidad y f·cos/pdf == albedo", "[bsdf]") {
    math::Spectrum albedo(0.65f, 0.05f, 0.05f);
    core::Lambertian mat(albedo);
    math::Normal3 n(0, 1, 0);
    math::Rng rng(99);

    // eval() ahora toma el HitRecord (para materiales texturizados); para un
    // material sólido basta la normal.
    core::HitRecord rec;
    rec.normal = n;

    for (int i = 0; i < 1000; ++i) {
        math::Vec3 wi = math::random_on_hemisphere(n, rng);
        math::Vec3 wo = math::random_on_hemisphere(n, rng);

        // Reciprocidad de Helmholtz: f(wi,wo) == f(wo,wi)
        auto f_ab = mat.eval(wi, wo, rec);
        auto f_ba = mat.eval(wo, wi, rec);
        REQUIRE(f_ab.x() == Approx(f_ba.x()).margin(1e-6f));

        // Con muestreo coseno, el peso del camino f·cosθ/pdf debe ser
        // exactamente el albedo (el estimador no infla ni pierde energía)
        float pdf = mat.pdf(wi, wo, n);
        if (pdf > 1e-6f) {
            float cos_theta = math::dot(n, wi);
            auto weight = f_ab * cos_theta / pdf;
            REQUIRE(weight.x() == Approx(albedo.x()).margin(1e-4f));
            REQUIRE(weight.y() == Approx(albedo.y()).margin(1e-4f));
            REQUIRE(weight.z() == Approx(albedo.z()).margin(1e-4f));
        }
    }
}

TEST_CASE("Quad: consistencia sample()/pdf() (Jacobiano área→ángulo sólido)", "[sampling]") {
    // Quad de 2x2 en z=2 visto desde el origen
    auto mat = std::make_shared<core::Lambertian>(math::Spectrum(0.5f, 0.5f, 0.5f));
    core::Quad quad(math::Point3(-1, -1, 2), math::Vec3(2, 0, 0), math::Vec3(0, 2, 0), mat);
    math::Point3 ref(0, 0, 0);
    math::Rng rng(7);

    // (a) Ángulo sólido vía sample()+pdf(): E[1/p_sa(wi)] = Ω
    const int Ns = 50000;
    double omega_sampled = 0.0;
    for (int i = 0; i < Ns; ++i) {
        auto s = quad.sample(ref, rng);
        math::Vec3 wi = s.p - ref;
        float p_sa = quad.pdf(ref, wi);
        REQUIRE(p_sa > 0);
        omega_sampled += 1.0 / p_sa;
    }
    omega_sampled /= Ns;

    // (b) Ángulo sólido por fuerza bruta: fracción de direcciones uniformes
    // de la esfera que impactan el quad, por 4π
    const int Nb = 400000;
    int hits = 0;
    core::HitRecord rec;
    for (int i = 0; i < Nb; ++i) {
        math::Vec3 d = math::random_unit_vector(rng);
        if (quad.hit(math::Ray(ref, d), math::Interval(0.001f, math::Infinity), rec))
            ++hits;
    }
    double omega_brute = 4.0 * math::Pi * double(hits) / Nb;

    REQUIRE(omega_sampled == Approx(omega_brute).epsilon(0.05));
}

TEST_CASE("Sphere: sample()/pdf() muestrea el cono de ángulo sólido", "[sampling]") {
    // Esfera de radio 1 en z=3 vista desde el origen. Ángulo sólido analítico:
    // Ω = 2π(1 − √(1 − r²/d²)). La pdf es constante dentro del cono = 1/Ω.
    auto mat = std::make_shared<core::DiffuseLight>(math::Spectrum(1, 1, 1));
    core::Sphere sph(math::Point3(0, 0, 3), 1.0f, mat);
    math::Point3 ref(0, 0, 0);
    math::Rng rng(4321);

    float d2 = 9.0f, r2 = 1.0f;
    double omega_analytic = 2.0 * math::Pi * (1.0 - std::sqrt(1.0 - r2 / d2));

    // (a) E[1/p_sa] sobre direcciones muestreadas == Ω; y cada muestra hace pdf>0.
    const int Ns = 60000;
    double omega_sampled = 0.0;
    for (int i = 0; i < Ns; ++i) {
        auto s = sph.sample(ref, rng);
        math::Vec3 wi = s.p - ref;
        float p_sa = sph.pdf(ref, wi);
        REQUIRE(p_sa > 0);
        omega_sampled += 1.0 / p_sa;
    }
    omega_sampled /= Ns;

    REQUIRE(omega_sampled == Approx(omega_analytic).epsilon(0.02));

    // (b) Fuerza bruta: fracción de la esfera de direcciones que impacta.
    const int Nb = 400000;
    int hits = 0;
    core::HitRecord rec;
    for (int i = 0; i < Nb; ++i) {
        math::Vec3 dir = math::random_unit_vector(rng);
        if (sph.hit(math::Ray(ref, dir), math::Interval(0.001f, math::Infinity), rec))
            ++hits;
    }
    double omega_brute = 4.0 * math::Pi * double(hits) / Nb;
    REQUIRE(omega_sampled == Approx(omega_brute).epsilon(0.05));
}

TEST_CASE("Sphere: radio negativo invierte la orientación (esfera hueca)", "[sphere]") {
    // Sin el clamp, un radio negativo invierte la normal geométrica: la misma
    // superficie se ve "del revés". La normal de sombreado (rec.normal) siempre
    // se orienta contra el rayo (set_face_normal), así que el efecto observable
    // es front_face, que es justo lo que usa el dieléctrico de la burbuja
    // interior de una esfera hueca de vidrio (truco RTOW, SPEC-E04).
    auto mat = std::make_shared<core::Lambertian>(math::Spectrum(0.5f, 0.5f, 0.5f));
    core::Sphere outer(math::Point3(0, 0, 0), 1.0f, mat);
    core::Sphere inner(math::Point3(0, 0, 0), -1.0f, mat);

    math::Ray r(math::Point3(0, 0, -3), math::Vec3(0, 0, 1)); // hacia +z
    core::HitRecord ro, ri;
    REQUIRE(outer.hit(r, math::Interval(0.001f, math::Infinity), ro));
    REQUIRE(inner.hit(r, math::Interval(0.001f, math::Infinity), ri));

    // Mismo punto de impacto (esfera de radio |r|) …
    REQUIRE(ro.p.z() == Approx(ri.p.z()).margin(1e-5f));
    // … pero orientación geométrica opuesta: la de radio negativo entra "por
    // detrás" (front_face invertido) mientras la de radio positivo no.
    REQUIRE(ro.front_face);
    REQUIRE_FALSE(ri.front_face);
}

TEST_CASE("White furnace: esfera Lambertiana en entorno constante", "[integrator]") {
    // Esfera convexa con albedo a en un entorno de radiancia L=1: la radiancia
    // saliente debe ser exactamente a·L (un rebote, sin auto-interreflexión).
    // Detecta la ausencia del término coseno (daría 2a) o pérdidas de energía.
    const float albedo = 0.5f;
    core::HittableList world;
    world.add(std::make_shared<core::Sphere>(
        math::Point3(0, 0, 0), 1.0f,
        std::make_shared<core::Lambertian>(math::Spectrum(albedo, albedo, albedo))));
    core::HittableList lights; // sin luces: solo entorno

    core::Camera cam(16, 1.0f);
    cam.samples_per_pixel = 64;
    cam.max_depth = 8;
    cam.vfov = 30;
    cam.lookfrom = math::Point3(0, 0, -4);
    cam.lookat = math::Point3(0, 0, 0);
    cam.focus_dist = 4;
    cam.background = math::Spectrum(1, 1, 1);

    core::Film film(16, cam.get_image_height());
    render_ref(cam, world, lights, film);

    // Píxel central: sobre la esfera ⇒ a·L = 0.5
    auto center = film.pixel(8, 8);
    REQUIRE(center.x() == Approx(albedo).margin(0.02));
    REQUIRE(center.y() == Approx(albedo).margin(0.02));

    // Píxel de esquina: no toca la esfera ⇒ entorno puro = 1.0
    auto corner = film.pixel(0, 0);
    REQUIRE(corner.x() == Approx(1.0f).margin(1e-4f));
}

namespace {
// Luminancia lineal media (Rec.709) del film — métrica escalar para comparar
// dos estimadores del mismo integrando.
double mean_luminance(const core::Film& film) {
    double sum = 0.0;
    for (int y = 0; y < film.height(); ++y)
        for (int x = 0; x < film.width(); ++x) {
            const auto& c = film.pixel(x, y);
            sum += 0.2126 * c.x() + 0.7152 * c.y() + 0.0722 * c.z();
        }
    return sum / (film.width() * film.height());
}

core::Camera minimal_light_scene(core::HittableList& world,
                                 std::shared_ptr<core::Hittable>& light_out) {
    // Suelo difuso grande + esfera emisiva encima.
    auto floor_mat = std::make_shared<core::Lambertian>(math::Spectrum(0.7f, 0.7f, 0.7f));
    auto light_mat = std::make_shared<core::DiffuseLight>(math::Spectrum(8, 8, 8));
    world.add(std::make_shared<core::Quad>(
        math::Point3(-10, 0, -10), math::Vec3(20, 0, 0), math::Vec3(0, 0, 20), floor_mat));
    auto light = std::make_shared<core::Sphere>(math::Point3(0, 3, 0), 0.8f, light_mat);
    world.add(light);
    light_out = light;

    core::Camera cam(48, 4.0f / 3.0f);
    cam.samples_per_pixel = 256;
    cam.max_depth = 6;
    cam.vfov = 45;
    cam.lookfrom = math::Point3(0, 3.0f, 6.0f);
    cam.lookat = math::Point3(0, 0.3f, 0);
    cam.focus_dist = 6;
    cam.background = math::Spectrum(0, 0, 0);
    return cam;
}
} // namespace

TEST_CASE("Esfera emisiva: NEE converge al mismo valor que sin NEE", "[integrator]") {
    // La esfera emisiva ahora entra al NEE (Sphere::sample/pdf). El estimador
    // con NEE (lights poblado) y sin NEE (BSDF puro, lights vacío) son ambos
    // insesgados: deben converger a la misma media, sin negro ni explosión.
    core::HittableList world_nee, world_bsdf;
    std::shared_ptr<core::Hittable> light_nee, light_bsdf;
    core::Camera cam_nee = minimal_light_scene(world_nee, light_nee);
    core::Camera cam_bsdf = minimal_light_scene(world_bsdf, light_bsdf);

    core::HittableList lights_on;
    lights_on.add(light_nee);
    core::HittableList lights_off; // sin luces muestreables

    core::Film film_nee(48, cam_nee.get_image_height());
    core::Film film_bsdf(48, cam_bsdf.get_image_height());
    render_ref(cam_nee, world_nee, lights_on, film_nee);
    render_ref(cam_bsdf, world_bsdf, lights_off, film_bsdf);

    double L_nee = mean_luminance(film_nee);
    double L_bsdf = mean_luminance(film_bsdf);

    // No negro (la escena está iluminada) y sin NaN/inf.
    REQUIRE(L_nee > 0.02);
    REQUIRE(std::isfinite(L_nee));
    REQUIRE(std::isfinite(L_bsdf));
    // Misma media dentro de la tolerancia de varianza de dos estimadores.
    REQUIRE(L_nee == Approx(L_bsdf).epsilon(0.08));
}
