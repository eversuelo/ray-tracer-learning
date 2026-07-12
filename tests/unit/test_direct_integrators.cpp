#include <catch2/catch_all.hpp>
#include "core/factory.hpp"
#include "core/direct_integrators.hpp"
#include "core/point_light.hpp"
#include "core/integrator.hpp"
#include "core/hittable_list.hpp"
#include "core/quad.hpp"
#include "core/sphere.hpp"
#include "core/material.hpp"

// Tests de SPEC-R00: estimadores directos (P2/P3 de la réplica), AOVs y luz
// puntual delta. Estrategia furnace: un plano Lambertiano bajo un entorno
// constante Le=1 refleja EXACTAMENTE su albedo (∫ f·cosθ dω = albedo), sea cual
// sea la técnica de muestreo — solo cambia la varianza.
using namespace rt;
using Catch::Approx;

namespace {

// Plano Lambertiano en y=0 (quad grande) y un rayo que lo golpea en el origen.
struct FurnaceRig {
    core::HittableList world;
    core::HittableList lights; // vacía: la "luz" es el background
    math::Ray ray{math::Point3(0.3f, 5, 0.3f), math::Vec3(0, -1, 0)};
    math::Spectrum albedo{0.65f, 0.4f, 0.2f};

    FurnaceRig() {
        auto mat = std::make_shared<core::Lambertian>(albedo);
        world.add(std::make_shared<core::Quad>(
            math::Point3(-50, 0, -50), math::Vec3(100, 0, 0), math::Vec3(0, 0, 100), mat));
    }
};

double mean_channel(const math::Spectrum& s) {
    return (s.x() + s.y() + s.z()) / 3.0;
}

math::Spectrum average_li(const core::Integrator& integ, const FurnaceRig& rig,
                          const math::Spectrum& background, int n, math::Rng& rng) {
    math::Spectrum sum(0, 0, 0);
    for (int i = 0; i < n; ++i)
        sum += integ.Li(rig.ray, 10, rig.world, rig.lights, background, rng);
    return sum / float(n);
}

} // namespace

TEST_CASE("Furnace direct-cosine: cada muestra vale exactamente el albedo", "[replica][direct]") {
    FurnaceRig rig;
    core::DirectDirectionalIntegrator integ(core::DirectDirectionalIntegrator::Strategy::Cosine);
    math::Rng rng(7);
    // f·cos/pdf = (a/π)·cos·π/cos = a ⇒ varianza CERO por muestra.
    for (int i = 0; i < 16; ++i) {
        auto L = integ.Li(rig.ray, 10, rig.world, rig.lights, math::Spectrum(1, 1, 1), rng);
        REQUIRE(L.x() == Approx(rig.albedo.x()).margin(1e-5f));
        REQUIRE(L.y() == Approx(rig.albedo.y()).margin(1e-5f));
        REQUIRE(L.z() == Approx(rig.albedo.z()).margin(1e-5f));
    }
}

TEST_CASE("Furnace direct-hemisphere y direct-sphere: convergen al albedo", "[replica][direct]") {
    FurnaceRig rig;
    math::Rng rng(2026);
    const int N = 100000;

    core::DirectDirectionalIntegrator hemi(core::DirectDirectionalIntegrator::Strategy::Hemisphere);
    auto Lh = average_li(hemi, rig, math::Spectrum(1, 1, 1), N, rng);
    REQUIRE(Lh.x() == Approx(rig.albedo.x()).margin(0.01));
    REQUIRE(Lh.z() == Approx(rig.albedo.z()).margin(0.01));

    core::DirectDirectionalIntegrator sph(core::DirectDirectionalIntegrator::Strategy::Sphere);
    auto Ls = average_li(sph, rig, math::Spectrum(1, 1, 1), N, rng);
    REQUIRE(Ls.x() == Approx(rig.albedo.x()).margin(0.015));
    REQUIRE(Ls.z() == Approx(rig.albedo.z()).margin(0.015));
}

TEST_CASE("Varianza: coseno < hemisferio a igual nº de muestras", "[replica][direct]") {
    FurnaceRig rig;
    math::Rng rng(11);
    const int N = 20000;
    core::DirectDirectionalIntegrator hemi(core::DirectDirectionalIntegrator::Strategy::Hemisphere);
    core::DirectDirectionalIntegrator cos(core::DirectDirectionalIntegrator::Strategy::Cosine);

    auto var_of = [&](const core::Integrator& integ) {
        double sum = 0, sum2 = 0;
        for (int i = 0; i < N; ++i) {
            double v = mean_channel(integ.Li(rig.ray, 10, rig.world, rig.lights,
                                             math::Spectrum(1, 1, 1), rng));
            sum += v; sum2 += v * v;
        }
        double m = sum / N;
        return sum2 / N - m * m;
    };

    double var_hemi = var_of(hemi);
    double var_cos = var_of(cos);
    REQUIRE(var_cos < var_hemi); // de hecho var_cos ≈ 0 en el furnace
}

TEST_CASE("direct-area: converge al valor analítico de una esfera emisora", "[replica][direct]") {
    // Plano Lambertiano + esfera emisora Le centrada en (0, d, 0), radio r.
    // Radiancia reflejada analítica en el punto bajo la esfera (normal hacia el
    // centro): L = (a/π)·E, E = π·Le·(r/d)² ⇒ L = a·Le·r²/d².
    const float r = 1.0f, d = 4.0f;
    const math::Spectrum Le(10, 10, 10);
    const math::Spectrum a(0.5f, 0.5f, 0.5f);

    core::HittableList world, lights;
    auto floor_mat = std::make_shared<core::Lambertian>(a);
    world.add(std::make_shared<core::Quad>(
        math::Point3(-50, 0, -50), math::Vec3(100, 0, 0), math::Vec3(0, 0, 100), floor_mat));
    auto light_mat = std::make_shared<core::DiffuseLight>(Le);
    auto light = std::make_shared<core::Sphere>(math::Point3(0, d, 0), r, light_mat);
    world.add(light);
    lights.add(light);

    core::DirectAreaIntegrator integ;
    math::Rng rng(99);
    // Golpea (0,0,0) en diagonal, sin atravesar la esfera de luz (dist línea-centro ≈ 2.83 > r).
    math::Ray ray(math::Point3(5, 5, 0), math::Vec3(-1, -1, 0));

    const int N = 200000;
    math::Spectrum sum(0, 0, 0);
    for (int i = 0; i < N; ++i)
        sum += integ.Li(ray, 10, world, lights, math::Spectrum(0, 0, 0), rng);
    float L = float(mean_channel(sum / float(N)));

    float expected = a.x() * Le.x() * (r * r) / (d * d); // 0.3125
    REQUIRE(L == Approx(expected).epsilon(0.02));
}

TEST_CASE("Sphere::sample_area: pdf = d²/(A·cosθ) y cara trasera pdf 0", "[replica][sampling]") {
    auto mat = std::make_shared<core::DiffuseLight>(math::Spectrum(1, 1, 1));
    core::Sphere s(math::Point3(0, 0, 0), 2.0f, mat);
    math::Point3 ref(0, -10, 0);
    math::Rng rng(5);

    int front = 0, back = 0;
    for (int i = 0; i < 2000; ++i) {
        auto smp = s.sample_area(ref, rng);
        if (smp.pdf <= 0) { ++back; continue; }
        ++front;
        // Reconstruir la pdf desde la geometría de la muestra.
        math::Vec3 to_p = smp.p - ref;
        float dist2 = to_p.length_squared();
        float cos_l = math::dot(smp.n, -math::unit_vector(to_p));
        float area = 4.0f * math::Pi * 2.0f * 2.0f;
        REQUIRE(smp.pdf == Approx(dist2 / (area * cos_l)).epsilon(1e-3f));
        // El punto está sobre la esfera.
        REQUIRE((smp.p - math::Point3(0, 0, 0)).length() == Approx(2.0f).margin(1e-3f));
    }
    // Muestreo uniforme por área: aproximadamente la mitad cae en la cara trasera.
    REQUIRE(front > 0);
    REQUIRE(back > 0);
}

TEST_CASE("PointLight: delta en NEE = f·cosθ·I/d², invisible e in-muestreable por BSDF", "[replica][point]") {
    const math::Spectrum I(2000, 2000, 2000);
    const math::Spectrum a(0.6f, 0.6f, 0.6f);
    const float h = 5.0f;

    auto lmat = std::make_shared<core::DiffuseLight>(I);
    auto pl = std::make_shared<core::PointLight>(math::Point3(0, h, 0), lmat);

    // hit() jamás acierta; pdf() es 0 (densidad delta).
    core::HitRecord rec;
    REQUIRE_FALSE(pl->hit(math::Ray(math::Point3(0, -1, 0), math::Vec3(0, 1, 0)),
                          math::Interval(0.001f, math::Infinity), rec));
    REQUIRE(pl->pdf(math::Point3(0, 0, 0), math::Vec3(0, 1, 0)) == 0.0f);

    auto smp_rng = math::Rng(3);
    auto smp = pl->sample(math::Point3(0, 0, 0), smp_rng);
    REQUIRE(smp.is_delta);
    REQUIRE(smp.intensity.x() == Approx(2000.0f));

    // PathIntegrator sobre un plano Lambertiano con SOLO la luz puntual:
    // Li = (a/π)·cos(0)·I/h² determinista + rebotes que mueren en el fondo negro.
    core::HittableList world, lights;
    auto floor_mat = std::make_shared<core::Lambertian>(a);
    world.add(std::make_shared<core::Quad>(
        math::Point3(-50, 0, -50), math::Vec3(100, 0, 0), math::Vec3(0, 0, 100), floor_mat));
    world.add(pl);
    lights.add(pl);

    core::PathIntegrator integ;
    math::Rng rng(42);
    math::Ray ray(math::Point3(0, 5, 0), math::Vec3(0, -1, 0)); // impacto en (0,0,0), cosθ=1

    const int N = 2000;
    math::Spectrum sum(0, 0, 0);
    for (int i = 0; i < N; ++i)
        sum += integ.Li(ray, 10, world, lights, math::Spectrum(0, 0, 0), rng);
    float L = (sum / float(N)).x();

    float expected = (a.x() / math::Pi) * 1.0f * I.x() / (h * h); // ≈ 15.28
    REQUIRE(L == Approx(expected).epsilon(0.01));
}

TEST_CASE("AOV distance: remapeo lineal con tmin/tmax y miss=1", "[replica][aov]") {
    core::HittableList world, lights;
    auto mat = std::make_shared<core::Lambertian>(math::Spectrum(1, 1, 1));
    world.add(std::make_shared<core::Quad>(
        math::Point3(-10, -10, 0), math::Vec3(20, 0, 0), math::Vec3(0, 20, 0), mat));

    core::AovDistanceIntegrator integ(5.0f, 15.0f);
    math::Rng rng(1);

    // Impacto a distancia 10 (dirección NO normalizada: t·|dir| debe dar 10).
    math::Ray hit_ray(math::Point3(0, 0, 10), math::Vec3(0, 0, -2));
    auto L = integ.Li(hit_ray, 10, world, lights, math::Spectrum(0, 0, 0), rng);
    REQUIRE(L.x() == Approx(0.5f).margin(1e-4f));
    REQUIRE(L.y() == Approx(L.x()));

    // Miss ⇒ 1 (infinitamente lejos); más cerca que tmin ⇒ 0 (clamp).
    math::Ray miss_ray(math::Point3(0, 0, 10), math::Vec3(0, 0, 1));
    REQUIRE(integ.Li(miss_ray, 10, world, lights, math::Spectrum(0, 0, 0), rng).x() == 1.0f);
    math::Ray near_ray(math::Point3(0, 0, 2), math::Vec3(0, 0, -1));
    REQUIRE(integ.Li(near_ray, 10, world, lights, math::Spectrum(0, 0, 0), rng).x() == 0.0f);
}

TEST_CASE("AOV normal: n·0.5+0.5; miss = negro", "[replica][aov]") {
    core::HittableList world, lights;
    auto mat = std::make_shared<core::Lambertian>(math::Spectrum(1, 1, 1));
    world.add(std::make_shared<core::Quad>(
        math::Point3(-10, -10, 0), math::Vec3(20, 0, 0), math::Vec3(0, 20, 0), mat)); // normal +z

    core::AovNormalIntegrator integ;
    math::Rng rng(1);
    auto L = integ.Li(math::Ray(math::Point3(0, 0, 5), math::Vec3(0, 0, -1)),
                      10, world, lights, math::Spectrum(0, 0, 0), rng);
    REQUIRE(L.x() == Approx(0.5f).margin(1e-5f));
    REQUIRE(L.y() == Approx(0.5f).margin(1e-5f));
    REQUIRE(L.z() == Approx(1.0f).margin(1e-5f));

    auto M = integ.Li(math::Ray(math::Point3(0, 0, 5), math::Vec3(0, 0, 1)),
                      10, world, lights, math::Spectrum(0, 0, 0), rng);
    REQUIRE(M.x() == 0.0f);
}

TEST_CASE("IntegratorFactory: tipos registrados; desconocido ⇒ nullptr", "[replica][factory]") {
    core::register_builtin_types();
    auto& f = core::IntegratorFactory::instance();
    for (const char* name : {"path-mis", "path", "direct-hemisphere", "direct-sphere",
                             "direct-cosine", "direct-area", "aov-distance", "aov-normal"}) {
        INFO(name);
        REQUIRE(f.has(name));
        REQUIRE(f.create(name, core::ParamSet{}) != nullptr);
    }
    REQUIRE_FALSE(f.has("no-existe"));
    REQUIRE(f.create("no-existe", core::ParamSet{}) == nullptr);
}
