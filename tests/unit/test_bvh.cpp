#include <catch2/catch_all.hpp>
#include "math/math.hpp"
#include "core/sphere.hpp"
#include "core/quad.hpp"
#include "core/hittable_list.hpp"
#include "core/bvh.hpp"
#include "core/material.hpp"

using namespace rt;
using Catch::Approx;

// ---------------------------------------------------------------------------
// Aabb: intersección por slabs (robusta ante casos degenerados y ejes paralelos)
// ---------------------------------------------------------------------------
TEST_CASE("Aabb: slab test acierta y falla según geometría", "[aabb]") {
    math::Aabb box(math::Point3(-1, -1, -1), math::Point3(1, 1, 1));

    // Rayo frontal que atraviesa la caja.
    REQUIRE(box.hit(math::Ray(math::Point3(0, 0, -5), math::Vec3(0, 0, 1)),
                    math::Interval(0.001f, math::Infinity)));
    // Rayo paralelo pero desplazado fuera del slab XY: falla.
    REQUIRE_FALSE(box.hit(math::Ray(math::Point3(5, 5, -5), math::Vec3(0, 0, 1)),
                          math::Interval(0.001f, math::Infinity)));
    // Rayo que se aleja de la caja (intervalo por delante): falla.
    REQUIRE_FALSE(box.hit(math::Ray(math::Point3(0, 0, -5), math::Vec3(0, 0, -1)),
                          math::Interval(0.001f, math::Infinity)));
}

TEST_CASE("Aabb: ray paralelo a un eje dentro del slab acierta", "[aabb]") {
    math::Aabb box(math::Point3(-1, -1, -1), math::Point3(1, 1, 1));
    // Dirección +X, origen dentro de los slabs Y/Z: debe entrar por la cara -X.
    REQUIRE(box.hit(math::Ray(math::Point3(-5, 0.5f, -0.5f), math::Vec3(1, 0, 0)),
                    math::Interval(0.001f, math::Infinity)));
    // Mismo eje pero fuera del slab Z: falla.
    REQUIRE_FALSE(box.hit(math::Ray(math::Point3(-5, 0.5f, 9.0f), math::Vec3(1, 0, 0)),
                          math::Interval(0.001f, math::Infinity)));
}

TEST_CASE("Aabb: caja degenerada (quad plano) se engorda con pad", "[aabb]") {
    // Slab z de grosor 0: Aabb::pad debe darle un grosor mínimo > 0.
    math::Aabb flat(math::Point3(-1, -1, 3), math::Point3(1, 1, 3));
    REQUIRE(flat.z.size() > 0.0f);
    // Un rayo hacia el plano lo intersecta pese al grosor original nulo.
    REQUIRE(flat.hit(math::Ray(math::Point3(0, 0, 0), math::Vec3(0, 0, 1)),
                     math::Interval(0.001f, math::Infinity)));
}

TEST_CASE("bounds(): Sphere y Quad acotan correctamente", "[aabb][bounds]") {
    auto mat = std::make_shared<core::Lambertian>(math::Spectrum(0.5f, 0.5f, 0.5f));

    core::Sphere sph(math::Point3(1, 2, 3), 2.0f, mat);
    math::Aabb sb = sph.bounds();
    REQUIRE(sb.x.min == Approx(-1.0f));
    REQUIRE(sb.x.max == Approx(3.0f));
    REQUIRE(sb.y.min == Approx(0.0f));
    REQUIRE(sb.z.max == Approx(5.0f));

    // Radio negativo (esfera hueca RTOW) ocupa el mismo volumen.
    core::Sphere hollow(math::Point3(0, 0, 0), -1.5f, mat);
    REQUIRE(hollow.bounds().x.min == Approx(-1.5f));
    REQUIRE(hollow.bounds().x.max == Approx(1.5f));

    // Quad plano en z=0: el eje z queda degenerado y se engorda.
    core::Quad q(math::Point3(0, 0, 0), math::Vec3(2, 0, 0), math::Vec3(0, 3, 0), mat);
    REQUIRE(q.bounds().z.size() > 0.0f);
    REQUIRE(q.bounds().x.max == Approx(2.0f));
    REQUIRE(q.bounds().y.max == Approx(3.0f));
}

// ---------------------------------------------------------------------------
// BVH: mismo hit más cercano que el barrido lineal (criterio de equivalencia)
// ---------------------------------------------------------------------------
TEST_CASE("BVH: mismos hits que HittableList en 1000 rayos aleatorios", "[bvh]") {
    auto mat = std::make_shared<core::Lambertian>(math::Spectrum(0.5f, 0.5f, 0.5f));

    // Nube determinista de esferas.
    std::vector<std::shared_ptr<core::Hittable>> shapes;
    math::Rng scene_rng(2718);
    for (int i = 0; i < 120; ++i) {
        math::Point3 c(math::random_float(scene_rng, -5, 5),
                       math::random_float(scene_rng, -5, 5),
                       math::random_float(scene_rng, -5, 5));
        float r = math::random_float(scene_rng, 0.1f, 0.8f);
        shapes.push_back(std::make_shared<core::Sphere>(c, r, mat));
    }
    // Un par de quads (Aabb degenerados) para ejercitar el pad en el BVH.
    shapes.push_back(std::make_shared<core::Quad>(
        math::Point3(-6, -6, 0), math::Vec3(12, 0, 0), math::Vec3(0, 12, 0), mat));

    core::HittableList list;
    for (const auto& s : shapes) list.add(s);
    core::Bvh bvh(shapes);

    math::Rng rng(31337);
    int compared = 0;
    for (int k = 0; k < 1000; ++k) {
        math::Point3 o(math::random_float(rng, -8, 8),
                       math::random_float(rng, -8, 8),
                       math::random_float(rng, -8, 8));
        math::Vec3 d = math::random_unit_vector(rng);
        math::Ray ray(o, d);
        math::Interval range(0.001f, math::Infinity);

        core::HitRecord rl, rb;
        bool hl = list.hit(ray, range, rl);
        bool hb = bvh.hit(ray, range, rb);

        REQUIRE(hl == hb); // mismo veredicto de impacto
        if (hl && hb) {
            // Mismo hit más cercano: t byte-idéntico (misma primitiva/geometría).
            REQUIRE(rl.t == rb.t);
            REQUIRE(rl.p.x() == rb.p.x());
            REQUIRE(rl.p.y() == rb.p.y());
            REQUIRE(rl.p.z() == rb.p.z());
            ++compared;
        }
    }
    REQUIRE(compared > 100); // hubo suficientes impactos reales que comparar
}

TEST_CASE("BVH: caja envolvente igual a la de la lista", "[bvh][bounds]") {
    auto mat = std::make_shared<core::Lambertian>(math::Spectrum(0.5f, 0.5f, 0.5f));
    std::vector<std::shared_ptr<core::Hittable>> shapes = {
        std::make_shared<core::Sphere>(math::Point3(-2, 0, 0), 1.0f, mat),
        std::make_shared<core::Sphere>(math::Point3(3, 1, -1), 0.5f, mat),
        std::make_shared<core::Sphere>(math::Point3(0, -2, 2), 0.7f, mat),
    };
    core::HittableList list;
    for (const auto& s : shapes) list.add(s);
    core::Bvh bvh(shapes);

    math::Aabb bl = list.bounds();
    math::Aabb bb = bvh.bounds();
    REQUIRE(bb.x.min == Approx(bl.x.min));
    REQUIRE(bb.x.max == Approx(bl.x.max));
    REQUIRE(bb.y.min == Approx(bl.y.min));
    REQUIRE(bb.y.max == Approx(bl.y.max));
    REQUIRE(bb.z.min == Approx(bl.z.min));
    REQUIRE(bb.z.max == Approx(bl.z.max));
}

TEST_CASE("BVH: vacío no crashea y no intersecta", "[bvh]") {
    core::Bvh empty{};
    core::HitRecord rec;
    REQUIRE_FALSE(empty.hit(math::Ray(math::Point3(0, 0, 0), math::Vec3(0, 0, 1)),
                            math::Interval(0.001f, math::Infinity), rec));
}
