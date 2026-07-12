#include <catch2/catch_all.hpp>
#include "math/math.hpp"
#include "core/camera.hpp"
#include "core/film.hpp"
#include "core/sphere.hpp"
#include "core/quad.hpp"
#include "core/hittable_list.hpp"
#include "core/material.hpp"
#include "backends/cpu/cpu_renderer.hpp"

using namespace rt;

// Helper: render de referencia single-thread vía el backend CPU (SPEC-B02).
static void render_ref(core::Camera& cam, const core::Hittable& world,
                       const core::Hittable& lights, core::Film& film, int threads = 1) {
    backends::cpu::CpuRenderer{}.render_tiles(
        cam, world, lights, film,
        cam.samples_per_pixel, cam.max_depth, cam.seed, threads);
}

TEST_CASE("Rng: misma (semilla,seq) reproduce la secuencia; distinta la decorrela", "[rng]") {
    // Reproducibilidad exacta: misma semilla ⇒ misma secuencia de bits.
    math::Rng a(42), b(42);
    for (int i = 0; i < 1000; ++i) {
        float fa = a.next_float();
        float fb = b.next_float();
        REQUIRE(fa == fb);
        REQUIRE(fa >= 0.0f);
        REQUIRE(fa < 1.0f);
    }

    // Semilla distinta ⇒ secuencia distinta con probabilidad ~1.
    math::Rng c(42), d(43);
    int diff = 0;
    for (int i = 0; i < 200; ++i)
        if (c.next_float() != d.next_float()) ++diff;
    REQUIRE(diff > 190);

    // Misma semilla, stream distinto ⇒ flujos independientes (seeding por píxel).
    math::Rng s0(7, 0), s1(7, 1);
    int diff2 = 0;
    for (int i = 0; i < 200; ++i)
        if (s0.next_float() != s1.next_float()) ++diff2;
    REQUIRE(diff2 > 190);
}

namespace {
// Escena mínima determinista: Cornell reducido (quad emisivo + paredes difusas).
core::Camera tiny_scene(core::HittableList& world, core::HittableList& lights) {
    auto white = std::make_shared<core::Lambertian>(math::Spectrum(0.73f, 0.73f, 0.73f));
    auto light_mat = std::make_shared<core::DiffuseLight>(math::Spectrum(10, 10, 10));
    // suelo
    world.add(std::make_shared<core::Quad>(
        math::Point3(-1, 0, -1), math::Vec3(2, 0, 0), math::Vec3(0, 0, 2), white));
    // esfera difusa
    world.add(std::make_shared<core::Sphere>(math::Point3(0, 0.4f, 0), 0.4f, white));
    // luz cuadrada mirando hacia abajo (normal −Y): u×v = (−2,0,0)×? -> orientar
    auto light = std::make_shared<core::Quad>(
        math::Point3(-0.4f, 1.5f, -0.4f), math::Vec3(0.8f, 0, 0), math::Vec3(0, 0, 0.8f), light_mat);
    world.add(light);
    lights.add(light);

    core::Camera cam(24, 1.0f);
    cam.samples_per_pixel = 12;
    cam.max_depth = 6;
    cam.vfov = 50;
    cam.lookfrom = math::Point3(0, 0.8f, 3.0f);
    cam.lookat = math::Point3(0, 0.4f, 0);
    cam.focus_dist = 3;
    return cam;
}

bool identical(const core::Film& a, const core::Film& b) {
    if (a.width() != b.width() || a.height() != b.height()) return false;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x) {
            const auto& pa = a.pixel(x, y);
            const auto& pb = b.pixel(x, y);
            if (pa.x() != pb.x() || pa.y() != pb.y() || pa.z() != pb.z()) return false;
        }
    return true;
}
} // namespace

TEST_CASE("Render determinista: mismo (escena,seed,spp) ⇒ mismo film bit a bit", "[rng]") {
    core::HittableList w1, l1, w2, l2, w3, l3;
    core::Camera c1 = tiny_scene(w1, l1);
    core::Camera c2 = tiny_scene(w2, l2);
    core::Camera c3 = tiny_scene(w3, l3);
    c1.seed = 42; c2.seed = 42; c3.seed = 43;

    core::Film f1(24, c1.get_image_height());
    core::Film f2(24, c2.get_image_height());
    core::Film f3(24, c3.get_image_height());
    render_ref(c1, w1, l1, f1);
    render_ref(c2, w2, l2, f2);
    render_ref(c3, w3, l3, f3);

    // Misma semilla ⇒ pixeles idénticos (bit a bit).
    REQUIRE(identical(f1, f2));
    // Semilla distinta ⇒ al menos un pixel difiere.
    REQUIRE_FALSE(identical(f1, f3));
}

TEST_CASE("Determinismo multihilo: 1 hilo == N hilos byte a byte", "[rng][mt]") {
    // Criterio de aceptación B02: el reparto por tiles NO altera el resultado.
    // Cada píxel tiene su propio stream Rng(seed, y·w+x) y escribe en su celda.
    core::HittableList w1, l1, w8, l8;
    core::Camera c1 = tiny_scene(w1, l1);
    core::Camera c8 = tiny_scene(w8, l8);
    c1.seed = 123; c8.seed = 123;

    core::Film f1(24, c1.get_image_height());
    core::Film f8(24, c8.get_image_height());
    render_ref(c1, w1, l1, f1, 1);
    render_ref(c8, w8, l8, f8, 8);

    REQUIRE(identical(f1, f8));
}
