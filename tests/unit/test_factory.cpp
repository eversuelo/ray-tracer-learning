#include <catch2/catch_all.hpp>
#include "core/factory.hpp"

using namespace rt;

TEST_CASE("Factory: tipos integrados registrados; desconocido ⇒ nullptr", "[factory]") {
    core::register_builtin_types();
    auto& mf = core::MaterialFactory::instance();
    auto& sf = core::ShapeFactory::instance();

    // Materiales integrados presentes.
    REQUIRE(mf.has("lambertian"));
    REQUIRE(mf.has("principled"));
    REQUIRE(mf.has("metal"));
    REQUIRE(mf.has("dielectric"));
    REQUIRE(mf.has("diffuse_light"));
    REQUIRE(mf.has("emissive"));
    REQUIRE_FALSE(mf.has("velvet"));

    // Figuras integradas.
    REQUIRE(sf.has("sphere"));
    REQUIRE(sf.has("quad"));
    REQUIRE(sf.has("torus"));       // registrada como figura implícita cuártica
    REQUIRE_FALSE(sf.has("prism")); // tipo inexistente ⇒ no registrado
}

TEST_CASE("Factory: construcción desde ParamSet e is_emissive()", "[factory]") {
    core::register_builtin_types();
    auto& mf = core::MaterialFactory::instance();
    auto& sf = core::ShapeFactory::instance();

    core::ParamSet lam_params;
    lam_params.set("albedo", {0.2f, 0.4f, 0.6f});
    auto lam = mf.create("lambertian", lam_params);
    REQUIRE(lam != nullptr);
    REQUIRE_FALSE(lam->is_emissive());

    core::ParamSet light_params;
    light_params.set("radiance", {5.0f, 5.0f, 5.0f});
    auto light = mf.create("diffuse_light", light_params);
    REQUIRE(light != nullptr);
    REQUIRE(light->is_emissive()); // habilita el poblado automático de luces

    // Tipo desconocido: nullptr (el parser reporta el error, sin crash).
    REQUIRE(mf.create("velvet", lam_params) == nullptr);

    core::ParamSet sph_params;
    sph_params.set("center", {0.0f, 0.0f, -2.0f});
    sph_params.set("radius", {1.5f});
    auto sph = sf.create("sphere", sph_params, lam);
    REQUIRE(sph != nullptr);

    core::ParamSet quad_params;
    quad_params.set("Q", {-1.0f, -1.0f, 0.0f});
    quad_params.set("u", {2.0f, 0.0f, 0.0f});
    quad_params.set("v", {0.0f, 2.0f, 0.0f});
    auto quad = sf.create("quad", quad_params, lam);
    REQUIRE(quad != nullptr);

    // Torus desde ParamSet (center, axis, major_radius, minor_radius).
    core::ParamSet torus_params;
    torus_params.set("center", {0.0f, 0.0f, 0.0f});
    torus_params.set("axis", {0.0f, 1.0f, 0.0f});
    torus_params.set("major_radius", {1.0f});
    torus_params.set("minor_radius", {0.3f});
    auto torus = sf.create("torus", torus_params, lam);
    REQUIRE(torus != nullptr);

    // Figura desconocida: nullptr (el parser reporta el error, sin crash).
    REQUIRE(sf.create("prism", sph_params, lam) == nullptr);
}
