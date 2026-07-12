#include <catch2/catch_all.hpp>
#include "core/camera.hpp"
#include "core/film.hpp"
#include "core/sphere.hpp"
#include "core/quad.hpp"
#include "core/hittable_list.hpp"
#include "core/material.hpp"
#include "core/sampling.hpp"

using namespace rt;
using Catch::Approx;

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

    // MC con direcciones uniformes en el hemisferio (pdf uniforme = 1/2π):
    // E[pdf_bsdf / pdf_unif] = ∫ pdf_bsdf dω = 1
    const int N = 200000;
    double sum = 0.0;
    for (int i = 0; i < N; ++i) {
        math::Vec3 wi = math::random_on_hemisphere(n);
        sum += mat.pdf(wi, wo, n) * 2.0 * math::Pi;
    }
    REQUIRE(sum / N == Approx(1.0).margin(0.02));
}

TEST_CASE("Lambertian: reciprocidad y f·cos/pdf == albedo", "[bsdf]") {
    math::Spectrum albedo(0.65f, 0.05f, 0.05f);
    core::Lambertian mat(albedo);
    math::Normal3 n(0, 1, 0);

    for (int i = 0; i < 1000; ++i) {
        math::Vec3 wi = math::random_on_hemisphere(n);
        math::Vec3 wo = math::random_on_hemisphere(n);

        // Reciprocidad de Helmholtz: f(wi,wo) == f(wo,wi)
        auto f_ab = mat.eval(wi, wo, n);
        auto f_ba = mat.eval(wo, wi, n);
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

    // (a) Ángulo sólido vía sample()+pdf(): E[1/p_sa(wi)] = Ω
    const int Ns = 50000;
    double omega_sampled = 0.0;
    for (int i = 0; i < Ns; ++i) {
        auto s = quad.sample(ref);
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
        math::Vec3 d = math::random_unit_vector();
        if (quad.hit(math::Ray(ref, d), math::Interval(0.001f, math::Infinity), rec))
            ++hits;
    }
    double omega_brute = 4.0 * math::Pi * double(hits) / Nb;

    REQUIRE(omega_sampled == Approx(omega_brute).epsilon(0.05));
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
    cam.render(world, lights, film);

    // Píxel central: sobre la esfera ⇒ a·L = 0.5
    auto center = film.pixel(8, 8);
    REQUIRE(center.x() == Approx(albedo).margin(0.02));
    REQUIRE(center.y() == Approx(albedo).margin(0.02));

    // Píxel de esquina: no toca la esfera ⇒ entorno puro = 1.0
    auto corner = film.pixel(0, 0);
    REQUIRE(corner.x() == Approx(1.0f).margin(1e-4f));
}
