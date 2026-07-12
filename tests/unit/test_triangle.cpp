#include <catch2/catch_all.hpp>
#include "math/math.hpp"
#include "core/triangle.hpp"
#include "core/material.hpp"
#include "scene_io/obj_loader.hpp"

#include <cstdio>
#include <fstream>
#include <memory>
#include <string>

using namespace rt;
using Catch::Approx;

namespace {

std::shared_ptr<core::Material> gray() {
    return std::make_shared<core::Lambertian>(math::Spectrum(0.5f, 0.5f, 0.5f));
}

// Malla de un solo triángulo en el plano z=0: (0,0,0), (1,0,0), (0,1,0).
// Normal geométrica +Z (CCW visto desde +Z).
std::shared_ptr<core::TriangleMesh> unit_triangle(std::vector<math::Normal3> normals = {}) {
    auto mesh = std::make_shared<core::TriangleMesh>();
    mesh->positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    mesh->normals = std::move(normals);
    mesh->indices = {0, 1, 2};
    mesh->mat = gray();
    return mesh;
}

} // namespace

TEST_CASE("Triangle: Möller–Trumbore contra casos analíticos", "[triangle]") {
    core::Triangle tri(unit_triangle(), 0);
    core::HitRecord rec;

    SECTION("golpe en el baricentro") {
        // Baricentro (1/3, 1/3, 0); rayo desde z=+1 hacia -Z.
        math::Ray r(math::Point3(1.0f / 3, 1.0f / 3, 1), math::Vec3(0, 0, -1));
        REQUIRE(tri.hit(r, math::Interval(0.001f, math::Infinity), rec));
        CHECK(rec.t == Approx(1.0f));
        CHECK(rec.p.z() == Approx(0.0f).margin(1e-6));
        // Coordenadas baricéntricas (u,v) = (1/3, 1/3) en rec.uv.
        CHECK(rec.uv.x() == Approx(1.0f / 3).epsilon(1e-4));
        CHECK(rec.uv.y() == Approx(1.0f / 3).epsilon(1e-4));
        // front_face con la geométrica: el rayo viene de +Z, la normal es +Z.
        CHECK(rec.front_face);
        CHECK(rec.normal.z() == Approx(1.0f));
    }

    SECTION("fallo fuera del triángulo") {
        math::Ray r(math::Point3(0.8f, 0.8f, 1), math::Vec3(0, 0, -1)); // u+v>1
        CHECK_FALSE(tri.hit(r, math::Interval(0.001f, math::Infinity), rec));
        math::Ray r2(math::Point3(-0.1f, 0.5f, 1), math::Vec3(0, 0, -1)); // u<0
        CHECK_FALSE(tri.hit(r2, math::Interval(0.001f, math::Infinity), rec));
    }

    SECTION("golpe justo en la arista u+v=1") {
        math::Ray r(math::Point3(0.5f, 0.5f, 1), math::Vec3(0, 0, -1));
        CHECK(tri.hit(r, math::Interval(0.001f, math::Infinity), rec));
    }

    SECTION("rayo paralelo al plano: no interseca") {
        math::Ray r(math::Point3(0.2f, 0.2f, 1), math::Vec3(1, 0, 0));
        CHECK_FALSE(tri.hit(r, math::Interval(0.001f, math::Infinity), rec));
    }

    SECTION("impacto por la cara trasera voltea la normal") {
        math::Ray r(math::Point3(1.0f / 3, 1.0f / 3, -1), math::Vec3(0, 0, 1));
        REQUIRE(tri.hit(r, math::Interval(0.001f, math::Infinity), rec));
        CHECK_FALSE(rec.front_face);
        CHECK(rec.normal.z() == Approx(-1.0f));
    }

    SECTION("bounds contiene los tres vértices con pad") {
        auto box = tri.bounds();
        CHECK(box.x.min <= 0.0f);
        CHECK(box.x.max >= 1.0f);
        CHECK(box.y.max >= 1.0f);
        CHECK(box.z.size() >= 1e-4f); // eje degenerado engordado
    }
}

TEST_CASE("Triangle: interpolación baricéntrica de normales de vértice", "[triangle]") {
    // Normales de vértice inclinadas: v0→+Z, v1→(1,0,1)/√2, v2→(0,1,1)/√2.
    std::vector<math::Normal3> ns = {
        math::Normal3(0, 0, 1),
        math::unit_vector(math::Normal3(1, 0, 1)),
        math::unit_vector(math::Normal3(0, 1, 1)),
    };
    core::Triangle tri(unit_triangle(ns), 0);
    core::HitRecord rec;

    SECTION("en el vértice v1 domina su normal") {
        math::Ray r(math::Point3(0.999f, 0.0005f, 1), math::Vec3(0, 0, -1));
        REQUIRE(tri.hit(r, math::Interval(0.001f, math::Infinity), rec));
        CHECK(rec.normal.x() == Approx(ns[1].x()).epsilon(0.01));
        CHECK(rec.normal.z() == Approx(ns[1].z()).epsilon(0.01));
    }

    SECTION("en el baricentro la normal es el promedio normalizado") {
        math::Ray r(math::Point3(1.0f / 3, 1.0f / 3, 1), math::Vec3(0, 0, -1));
        REQUIRE(tri.hit(r, math::Interval(0.001f, math::Infinity), rec));
        math::Normal3 expect = math::unit_vector(ns[0] + ns[1] + ns[2]);
        CHECK(rec.normal.x() == Approx(expect.x()).margin(1e-4));
        CHECK(rec.normal.y() == Approx(expect.y()).margin(1e-4));
        CHECK(rec.normal.z() == Approx(expect.z()).margin(1e-4));
        // La normal de shading queda unitaria.
        CHECK(rec.normal.length() == Approx(1.0f).epsilon(1e-4));
    }
}

TEST_CASE("Loader OBJ: tetraedro inline", "[obj]") {
    // Tetraedro: base en y=0 y ápice en +Y. Caras CCW vistas desde fuera.
    const std::string obj =
        "# tetraedro de prueba\n"
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 0 1\n"
        "v 0 1 0\n"
        "f 1 3 2\n"  // base (normal -Y)
        "f 1 2 4\n"
        "f 2 3 4\n"
        "f 3 1 4\n";
    const std::string path = "test_tetra_tmp.obj";
    { std::ofstream f(path); f << obj; }

    std::string err;
    scene_io::MeshTransform xf;
    auto mesh = scene_io::load_obj(path, xf, gray(), err);
    std::remove(path.c_str());

    REQUIRE(mesh != nullptr);
    CHECK(mesh->triangle_count() == 4);
    CHECK(mesh->positions.size() == 4);
    // Sin vn en el archivo: normales calculadas (por vértice, unitarias).
    REQUIRE(mesh->normals.size() == 4);
    for (const auto& n : mesh->normals)
        CHECK(n.length() == Approx(1.0f).epsilon(1e-4));

    // Un rayo desde arriba golpea alguna cara del tetraedro vía sus triángulos.
    auto tris = core::mesh_triangles(mesh);
    REQUIRE(tris.size() == 4);
    core::HitRecord rec;
    bool hit_any = false;
    math::Ray r(math::Point3(0.2f, 2, 0.2f), math::Vec3(0, -1, 0));
    for (const auto& t : tris)
        hit_any = t->hit(r, math::Interval(0.001f, math::Infinity), rec) || hit_any;
    CHECK(hit_any);
}

TEST_CASE("Loader OBJ: transformación bake scale→rotate_y→translate", "[obj]") {
    const std::string obj = "v 1 0 0\nv 0 1 0\nv 0 0 1\nf 1 2 3\n";
    const std::string path = "test_xform_tmp.obj";
    { std::ofstream f(path); f << obj; }

    std::string err;
    scene_io::MeshTransform xf;
    xf.scale = 2.0f;
    xf.rotate_y_deg = 90.0f;
    xf.translate = math::Vec3(10, 0, 0);
    auto mesh = scene_io::load_obj(path, xf, gray(), err);
    std::remove(path.c_str());

    REQUIRE(mesh != nullptr);
    // v0=(1,0,0): escala→(2,0,0); rot y 90° (x→−z en mano derecha: (x,z)→(z·s… ))
    // con la convención x' = c·x + s·z, z' = −s·x + c·z: (2,0,0)→(0,0,−2); +T→(10,0,−2).
    CHECK(mesh->positions[0].x() == Approx(10.0f).margin(1e-4));
    CHECK(mesh->positions[0].z() == Approx(-2.0f).margin(1e-4));
    // v2=(0,0,1): escala→(0,0,2); rot→(2,0,0); +T→(12,0,0).
    CHECK(mesh->positions[2].x() == Approx(12.0f).margin(1e-4));
    CHECK(mesh->positions[2].z() == Approx(0.0f).margin(1e-4));
}

TEST_CASE("Loader OBJ: errores claros, sin crash", "[obj]") {
    std::string err;
    scene_io::MeshTransform xf;

    SECTION("archivo inexistente") {
        auto mesh = scene_io::load_obj("no-existe-en-absoluto.obj", xf, gray(), err);
        CHECK(mesh == nullptr);
        CHECK_FALSE(err.empty());
    }

    SECTION("OBJ sin caras") {
        const std::string path = "test_empty_tmp.obj";
        { std::ofstream f(path); f << "v 0 0 0\nv 1 0 0\nv 0 1 0\n"; }
        auto mesh = scene_io::load_obj(path, xf, gray(), err);
        std::remove(path.c_str());
        CHECK(mesh == nullptr);
        CHECK_FALSE(err.empty());
    }
}
