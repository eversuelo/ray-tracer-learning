#include <catch2/catch_all.hpp>
#include "core/conductor_complex.hpp"
#include "core/factory.hpp"
#include "core/material.hpp"

// Tests de SPEC-R04: conductor Beckmann + Fresnel complejo η/κ.
using namespace rt;
using Catch::Approx;

namespace {

const math::Spectrum kGoldEta(1.66058f, 0.88143f, 0.521467f);
const math::Spectrum kGoldKappa(9.2282f, 6.27077f, 4.83803f);

// Dirección aleatoria en el hemisferio superior (+Y) estrictamente por encima
// del horizonte (evita cosθ≈0 numéricos).
math::Vec3 random_upper(math::Rng& rng) {
    for (;;) {
        math::Vec3 v = math::random_unit_vector(rng);
        if (v.y() > 0.05f) return v;
    }
}

} // namespace

TEST_CASE("ConductorComplex: F(0 grados) del oro == ((eta-1)^2+kappa^2)/((eta+1)^2+kappa^2)", "[replica][conductor]") {
    // En incidencia normal wi=wo=wh=n: D(0)=1/(π α²), G=1 (tanθ=0) ⇒
    // eval = F(0°)·D/4 ⇒ F(0°) = eval·4πα².
    const float alpha = 0.3f;
    core::ConductorComplex mat(kGoldEta, kGoldKappa, alpha);

    core::HitRecord rec;
    rec.normal = math::Normal3(0, 1, 0);
    math::Vec3 n(0, 1, 0);
    auto f = mat.eval(n, n, rec);

    for (int c = 0; c < 3; ++c) {
        float eta = kGoldEta[c], kappa = kGoldKappa[c];
        float expected = ((eta - 1) * (eta - 1) + kappa * kappa) /
                         ((eta + 1) * (eta + 1) + kappa * kappa);
        float measured = f[c] * 4.0f * math::Pi * alpha * alpha;
        INFO("canal " << c);
        REQUIRE(measured == Approx(expected).epsilon(1e-3f));
    }
    // El oro refleja mucho más en rojo que en azul en incidencia normal.
    REQUIRE(f.x() > f.z());
}

TEST_CASE("ConductorComplex: reciprocidad eval(wi,wo)==eval(wo,wi) en 1000 pares", "[replica][conductor]") {
    core::ConductorComplex mat(kGoldEta, kGoldKappa, 0.3f);
    core::HitRecord rec;
    rec.normal = math::Normal3(0, 1, 0);
    math::Rng rng(4242);

    for (int i = 0; i < 1000; ++i) {
        math::Vec3 wi = random_upper(rng);
        math::Vec3 wo = random_upper(rng);
        auto f1 = mat.eval(wi, wo, rec);
        auto f2 = mat.eval(wo, wi, rec);
        for (int c = 0; c < 3; ++c) {
            INFO("par " << i << " canal " << c);
            REQUIRE(f1[c] == Approx(f2[c]).epsilon(1e-4f).margin(1e-6f));
        }
    }
}

TEST_CASE("ConductorComplex: muestreo consistente con pdf (E[pdf_unif/pdf] cubre D)", "[replica][conductor]") {
    // Sanity del muestreo de importancia: cada wi muestreada debe tener pdf>0,
    // reflejarse sobre el horizonte y conservar energía (f·cos/pdf acotado por
    // F máx ≈ 1: un conductor no amplifica).
    core::ConductorComplex mat(kGoldEta, kGoldKappa, 0.3f);
    core::HitRecord rec;
    rec.normal = math::Normal3(0, 1, 0);
    rec.p = math::Point3(0, 0, 0);
    rec.front_face = true;
    math::Rng rng(7);

    math::Vec3 wo = math::unit_vector(math::Vec3(0.3f, 1.0f, 0.1f));
    math::Ray r_in(rec.p + wo, -wo); // rayo entrante que impacta rec.p con dirección -wo

    int accepted = 0;
    double weight_sum = 0.0;
    const int N = 20000;
    for (int i = 0; i < N; ++i) {
        math::Spectrum att;
        math::Ray scattered;
        if (!mat.scatter(r_in, rec, att, scattered, rng)) continue;
        ++accepted;
        math::Vec3 wi = math::unit_vector(scattered.direction());
        float pdf = mat.pdf(wi, wo, rec.normal);
        REQUIRE(pdf > 0.0f);
        float cos_i = math::dot(rec.normal, wi);
        auto f = mat.eval(wi, wo, rec);
        double w = f.x() * cos_i / pdf; // canal rojo (F más alto)
        REQUIRE(w < 1.5); // sin fireflies estructurales
        weight_sum += w;
    }
    REQUIRE(accepted > N / 2); // α=0.3 con wo casi normal: pocas muestras bajo el horizonte
    double albedo_dir = weight_sum / N;
    // Albedo direccional del oro en rojo: alto (>0.5) pero ≤1 (conservación).
    REQUIRE(albedo_dir > 0.5);
    REQUIRE(albedo_dir <= 1.0);
}

TEST_CASE("Factory: conductor_complex registrado con defaults de oro", "[replica][factory]") {
    core::register_builtin_types();
    core::ParamSet ps;
    auto mat = core::MaterialFactory::instance().create("conductor_complex", ps);
    REQUIRE(mat != nullptr);
    REQUIRE_FALSE(mat->is_emissive());

    core::ParamSet ps2;
    ps2.set("eta", {0.143245f, 0.377423f, 1.43919f});
    ps2.set("kappa", {3.98479f, 2.3847f, 1.60434f});
    ps2.set("alpha", {0.3f});
    REQUIRE(core::MaterialFactory::instance().create("conductor_complex", ps2) != nullptr);
}
