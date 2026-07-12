#include <catch2/catch_all.hpp>
#include "math/math.hpp"
#include "core/torus.hpp"
#include "core/material.hpp"
#include "core/hittable_list.hpp"
#include "core/integrator.hpp"
#include <vector>
#include <memory>

using namespace rt;
using Catch::Approx;

namespace {

std::shared_ptr<core::Material> gray() {
    return std::make_shared<core::Lambertian>(math::Spectrum(0.5f, 0.5f, 0.5f));
}

// Todas las t de impacto a lo largo de un rayo, en orden creciente. Avanza el
// tmin justo detrás de cada raíz para enumerar las hasta 4 intersecciones.
std::vector<float> all_hits(const core::Torus& tor, const math::Ray& r, float tmax) {
    std::vector<float> ts;
    float tmin = 0.001f;
    for (int i = 0; i < 8; ++i) {
        core::HitRecord rec;
        if (!tor.hit(r, math::Interval(tmin, tmax), rec)) break;
        ts.push_back(rec.t);
        tmin = rec.t + 1e-4f;
    }
    return ts;
}

// Base ortonormal (u,v) del plano perpendicular a `axis`.
void basis(const math::Vec3& axis, math::Vec3& u, math::Vec3& v) {
    math::Vec3 a = (std::fabs(axis.x()) > 0.9f) ? math::Vec3(0, 1, 0) : math::Vec3(1, 0, 0);
    u = math::unit_vector(math::cross(axis, a));
    v = math::cross(axis, u);
}

// Punto paramétrico de la superficie del toro.
math::Point3 surf_point(const math::Point3& C, const math::Vec3& A, float R, float r,
                        float theta, float phi) {
    math::Vec3 u, v;
    basis(A, u, v);
    math::Vec3 ring = std::cos(theta) * u + std::sin(theta) * v;
    return C + (R + r * std::cos(phi)) * ring + (r * std::sin(phi)) * A;
}

} // namespace

// ---------------------------------------------------------------------------
// Geometría: el agujero central existe (R > r).
// ---------------------------------------------------------------------------
TEST_CASE("Torus: rayo por el eje atraviesa el agujero y no interseca", "[torus][geom]") {
    core::Torus tor(math::Point3(0, 0, 0), math::Vec3(0, 1, 0), 1.0f, 0.3f, gray());

    // Rayo que sube por el eje +Y: distancia al eje = 0 en todo punto, nunca
    // alcanza el tubo porque R(1) > r(0.3). Prueba directa de que hay agujero.
    math::Ray up(math::Point3(0, -5, 0), math::Vec3(0, 1, 0));
    core::HitRecord rec;
    REQUIRE_FALSE(tor.hit(up, math::Interval(0.001f, math::Infinity), rec));

    // Rayo bajando por el mismo eje: idem.
    math::Ray down(math::Point3(0, 5, 0), math::Vec3(0, -1, 0));
    REQUIRE_FALSE(tor.hit(down, math::Interval(0.001f, math::Infinity), rec));
}

// ---------------------------------------------------------------------------
// Rayo ecuatorial: corta el tubo en 4 puntos; verificamos t y normal exterior.
// ---------------------------------------------------------------------------
TEST_CASE("Torus: rayo ecuatorial corta el tubo en 4 puntos", "[torus][geom]") {
    core::Torus tor(math::Point3(0, 0, 0), math::Vec3(0, 1, 0), 1.0f, 0.3f, gray());

    // Rayo en el plano del anillo (y=0,z=0) hacia +X desde x=-5. La superficie
    // en y=z=0 vive en x = ±(R±r) = {-1.3,-0.7,0.7,1.3}.
    math::Ray r(math::Point3(-5, 0, 0), math::Vec3(1, 0, 0));
    auto ts = all_hits(tor, r, math::Infinity);
    REQUIRE(ts.size() == 4);
    // t = x + 5.
    REQUIRE(ts[0] == Approx(3.7f).margin(1e-3));  // x = -1.3 (superficie exterior)
    REQUIRE(ts[1] == Approx(4.3f).margin(1e-3));  // x = -0.7 (borde del agujero)
    REQUIRE(ts[2] == Approx(5.7f).margin(1e-3));  // x =  0.7
    REQUIRE(ts[3] == Approx(6.3f).margin(1e-3));  // x =  1.3

    // Primer impacto: cara exterior en (-1.3,0,0) con normal exterior (-1,0,0).
    core::HitRecord rec;
    REQUIRE(tor.hit(r, math::Interval(0.001f, math::Infinity), rec));
    REQUIRE(rec.t == Approx(3.7f).margin(1e-3));
    REQUIRE(rec.p.x() == Approx(-1.3f).margin(1e-3));
    REQUIRE(rec.normal.x() == Approx(-1.0f).margin(1e-3));
    REQUIRE(rec.normal.y() == Approx(0.0f).margin(1e-3));
    REQUIRE(rec.normal.z() == Approx(0.0f).margin(1e-3));
    REQUIRE(rec.front_face); // el rayo entra por fuera
    REQUIRE(rec.normal.length() == Approx(1.0f).margin(1e-4)); // unitaria
}

// ---------------------------------------------------------------------------
// Rayo paralelo al eje que cruza el cuerpo del tubo: entra y sale (2 puntos).
// ---------------------------------------------------------------------------
TEST_CASE("Torus: rayo paralelo al eje cruza el tubo dos veces", "[torus][geom]") {
    core::Torus tor(math::Point3(0, 0, 0), math::Vec3(0, 1, 0), 1.0f, 0.3f, gray());

    // A distancia 0.9 del eje (entre R-r=0.7 y R+r=1.3): el tubo está presente.
    // (0.9-1)² + y² = 0.3²  ⇒  y = ±√(0.09-0.01) = ±0.28284.
    math::Ray r(math::Point3(0.9f, -5, 0), math::Vec3(0, 1, 0));
    auto ts = all_hits(tor, r, math::Infinity);
    REQUIRE(ts.size() == 2);
    REQUIRE(ts[0] == Approx(5.0f - 0.282843f).margin(1e-3)); // y = -0.28284, t = y+5
    REQUIRE(ts[1] == Approx(5.0f + 0.282843f).margin(1e-3)); // y = +0.28284
}

// ---------------------------------------------------------------------------
// Frontera tangente en la cima del tubo (y = r): por encima falla, por debajo
// acierta. Bracketea la tangencia sin depender de detectar raíces dobles.
// ---------------------------------------------------------------------------
TEST_CASE("Torus: frontera tangente en la cima del tubo", "[torus][geom]") {
    core::Torus tor(math::Point3(0, 0, 0), math::Vec3(0, 1, 0), 1.0f, 0.3f, gray());

    // Cima del tubo en y = r = 0.3. Rayo horizontal por encima (y=0.35): no toca.
    math::Ray above(math::Point3(-5, 0.35f, 0), math::Vec3(1, 0, 0));
    core::HitRecord rec;
    REQUIRE_FALSE(tor.hit(above, math::Interval(0.001f, math::Infinity), rec));

    // Justo por debajo (y=0.25): corta el tubo en 4 puntos.
    math::Ray below(math::Point3(-5, 0.25f, 0), math::Vec3(1, 0, 0));
    auto ts = all_hits(tor, below, math::Infinity);
    REQUIRE(ts.size() == 4);
}

// ---------------------------------------------------------------------------
// bounds(): exacta para +Y, arbitraria, y contiene todo impacto de fuerza bruta.
// ---------------------------------------------------------------------------
TEST_CASE("Torus: bounds() eje +Y es exacta", "[torus][bounds]") {
    core::Torus tor(math::Point3(0, 0, 0), math::Vec3(0, 1, 0), 1.0f, 0.3f, gray());
    math::Aabb b = tor.bounds();
    REQUIRE(b.x.min == Approx(-1.3f).margin(1e-4)); // R+r
    REQUIRE(b.x.max == Approx(1.3f).margin(1e-4));
    REQUIRE(b.z.min == Approx(-1.3f).margin(1e-4));
    REQUIRE(b.z.max == Approx(1.3f).margin(1e-4));
    REQUIRE(b.y.min == Approx(-0.3f).margin(1e-4)); // ±r
    REQUIRE(b.y.max == Approx(0.3f).margin(1e-4));
}

TEST_CASE("Torus: bounds() eje +Z es exacta", "[torus][bounds]") {
    core::Torus tor(math::Point3(1, 2, 3), math::Vec3(0, 0, 1), 2.0f, 0.5f, gray());
    math::Aabb b = tor.bounds();
    REQUIRE(b.x.min == Approx(1.0f - 2.5f).margin(1e-4)); // R+r en X
    REQUIRE(b.x.max == Approx(1.0f + 2.5f).margin(1e-4));
    REQUIRE(b.y.min == Approx(2.0f - 2.5f).margin(1e-4)); // R+r en Y
    REQUIRE(b.y.max == Approx(2.0f + 2.5f).margin(1e-4));
    REQUIRE(b.z.min == Approx(3.0f - 0.5f).margin(1e-4)); // ±r en Z (eje)
    REQUIRE(b.z.max == Approx(3.0f + 0.5f).margin(1e-4));
}

TEST_CASE("Torus: bounds() eje arbitrario contiene y ajusta la superficie", "[torus][bounds]") {
    math::Point3 C(0.5f, -0.3f, 1.0f);
    math::Vec3 A = math::unit_vector(math::Vec3(1, 2, 0.5f));
    float R = 1.4f, r = 0.4f;
    core::Torus tor(C, A, R, r, gray());
    math::Aabb b = tor.bounds();

    // Muestreo fino de la superficie paramétrica: los extremos deben caer dentro
    // de la caja y aproximarla (caja ni floja ni pequeña).
    float smin[3] = {math::Infinity, math::Infinity, math::Infinity};
    float smax[3] = {-math::Infinity, -math::Infinity, -math::Infinity};
    const int N = 240;
    for (int i = 0; i < N; ++i) {
        float theta = 2.0f * math::Pi * i / N;
        for (int j = 0; j < N; ++j) {
            float phi = 2.0f * math::Pi * j / N;
            math::Point3 p = surf_point(C, A, R, r, theta, phi);
            for (int k = 0; k < 3; ++k) {
                smin[k] = std::fmin(smin[k], p[k]);
                smax[k] = std::fmax(smax[k], p[k]);
            }
        }
    }
    for (int k = 0; k < 3; ++k) {
        const math::Interval& iv = b.axis_interval(k);
        REQUIRE(iv.min <= smin[k] + 1e-4f);           // contiene la superficie
        REQUIRE(iv.max >= smax[k] - 1e-4f);
        REQUIRE(iv.min >= smin[k] - 2e-2f);           // ajustada (no floja)
        REQUIRE(iv.max <= smax[k] + 2e-2f);
    }
}

TEST_CASE("Torus: todo impacto de fuerza bruta cae dentro de bounds()", "[torus][bounds]") {
    math::Point3 C(0, 0, 0);
    math::Vec3 A = math::unit_vector(math::Vec3(0.3f, 1, -0.2f));
    core::Torus tor(C, A, 1.0f, 0.35f, gray());
    math::Aabb b = tor.bounds();

    math::Rng rng(12345);
    int hits = 0;
    for (int k = 0; k < 5000; ++k) {
        math::Point3 o(math::random_float(rng, -4, 4),
                       math::random_float(rng, -4, 4),
                       math::random_float(rng, -4, 4));
        math::Vec3 d = math::random_unit_vector(rng);
        core::HitRecord rec;
        if (tor.hit(math::Ray(o, d), math::Interval(0.001f, math::Infinity), rec)) {
            ++hits;
            // El punto de impacto debe estar dentro de la caja (margen numérico).
            REQUIRE(b.x.contains(rec.p.x() + 1e-3f));
            REQUIRE(b.x.contains(rec.p.x() - 1e-3f));
            REQUIRE(b.y.contains(rec.p.y() + 1e-3f));
            REQUIRE(b.y.contains(rec.p.y() - 1e-3f));
            REQUIRE(b.z.contains(rec.p.z() + 1e-3f));
            REQUIRE(b.z.contains(rec.p.z() - 1e-3f));
        }
    }
    REQUIRE(hits > 100); // hubo impactos reales que verificar
}

// ---------------------------------------------------------------------------
// Normal analítica ⟂ a las dos tangentes paramétricas de la superficie.
// ---------------------------------------------------------------------------
TEST_CASE("Torus: normal perpendicular a las tangentes de la superficie", "[torus][normal]") {
    math::Point3 C(0.2f, 0.1f, -0.4f);
    math::Vec3 A = math::unit_vector(math::Vec3(0.4f, 1.0f, -0.3f));
    float R = 1.1f, r = 0.3f;
    core::Torus tor(C, A, R, r, gray());

    math::Vec3 u, v;
    basis(A, u, v);

    for (int i = 0; i < 12; ++i) {
        float theta = 2.0f * math::Pi * i / 12.0f + 0.13f;
        for (int j = 0; j < 12; ++j) {
            float phi = 2.0f * math::Pi * j / 12.0f + 0.07f;

            math::Point3 p = surf_point(C, A, R, r, theta, phi);
            math::Normal3 n = tor.normal_at(p);

            REQUIRE(n.length() == Approx(1.0f).margin(1e-4)); // unitaria

            // Tangentes analíticas.
            math::Vec3 ring = std::cos(theta) * u + std::sin(theta) * v;
            math::Vec3 dP_dtheta = (R + r * std::cos(phi)) * (-std::sin(theta) * u + std::cos(theta) * v);
            math::Vec3 dP_dphi   = r * (-std::sin(phi)) * ring + (r * std::cos(phi)) * A;

            REQUIRE(math::dot(n, math::unit_vector(dP_dtheta)) == Approx(0.0f).margin(1e-3));
            REQUIRE(math::dot(n, math::unit_vector(dP_dphi))   == Approx(0.0f).margin(1e-3));

            // Además apunta hacia afuera: coincide con (p - punto_centro_tubo)/r.
            float qa = math::dot(p - C, A);
            math::Vec3 radial = (p - C) - qa * A;
            math::Vec3 tube_center = C + R * math::unit_vector(radial);
            math::Vec3 outward = math::unit_vector(p - tube_center);
            REQUIRE(math::dot(n, outward) > 0.99f);
        }
    }
}

// ---------------------------------------------------------------------------
// White furnace: toro lambertiano de albedo 1 en entorno uniforme de radiancia
// 1. Sin emisión ni pérdidas, cada rayo escapa con radiancia 1 (o agota rebotes
// aportando 0): la media es la fracción de escape ∈ [0,1], que debe rondar 1.
// Cota superior estricta = 1 ⇒ no hay creación de energía (bug de normal/hit
// se manifestaría como oscurecimiento o >1).
// ---------------------------------------------------------------------------
TEST_CASE("Torus: white furnace conserva energía (albedo 1, entorno 1)", "[torus][furnace]") {
    auto white = std::make_shared<core::Lambertian>(math::Spectrum(1, 1, 1));
    auto tor = std::make_shared<core::Torus>(math::Point3(0, 0, 0), math::Vec3(0, 1, 0),
                                             1.0f, 0.3f, white);
    core::HittableList world;
    world.add(tor);
    core::HittableList lights; // vacío
    core::PathIntegrator integrator;
    math::Spectrum bg(1, 1, 1);

    math::Rng rng(777);
    const int N = 6000;
    double sum = 0.0;
    int hit_count = 0;
    for (int k = 0; k < N; ++k) {
        // Origen alrededor del toro, dirección hacia la región central: muchos
        // rayos golpean el cuerpo y ejercitan varios rebotes.
        math::Point3 o = 3.0f * math::random_unit_vector(rng);
        math::Point3 target = 1.2f * math::Vec3(math::random_float(rng, -1, 1),
                                                math::random_float(rng, -1, 1),
                                                math::random_float(rng, -1, 1));
        math::Ray r(o, target - o);

        core::HitRecord probe;
        if (world.hit(r, math::Interval(0.001f, math::Infinity), probe)) ++hit_count;

        math::Spectrum L = integrator.Li(r, 60, world, lights, bg, rng);
        sum += (L.x() + L.y() + L.z()) / 3.0;
    }
    double mean = sum / N;
    REQUIRE(hit_count > N / 5);        // fracción sustancial golpea el toro
    REQUIRE(mean <= 1.0 + 1e-4);       // NO crea energía
    REQUIRE(mean > 0.95);              // conserva (casi todo escapa)
}
