#pragma once

#include <cmath>
#include <limits>
#include <algorithm>
#include <cstdint>

namespace rt {
namespace math {

const float Infinity = std::numeric_limits<float>::infinity();
const float Pi = 3.1415926535897932385f;

inline float degrees_to_radians(float degrees) {
    return degrees * Pi / 180.0f;
}

// ---------------------------------------------------------
// Rng — generador determinista PCG32 (O'Neill 2014).
//   Estado explícito, sin variables globales mutables (invariante 5).
//   El parámetro `seq` selecciona una secuencia ("stream") independiente:
//   misma semilla + seq distinto ⇒ flujos decorrelacionados, lo que permite
//   una Rng por píxel a partir de una única semilla global. Reproducibilidad:
//   misma (semilla, seq) ⇒ misma secuencia de bits, en cualquier plataforma.
// ---------------------------------------------------------
class Rng {
public:
    Rng() : state_(0x853c49e6748fea9bULL), inc_(0xda3e39cb94b95bdbULL) {}
    explicit Rng(uint64_t seed, uint64_t seq = 1u) { init(seed, seq); }

    void init(uint64_t seed, uint64_t seq) {
        state_ = 0u;
        inc_ = (seq << 1u) | 1u;
        next_u32();
        state_ += seed;
        next_u32();
    }

    uint32_t next_u32() {
        uint64_t old = state_;
        state_ = old * 6364136223846793005ULL + inc_;
        uint32_t xorshifted = static_cast<uint32_t>(((old >> 18u) ^ old) >> 27u);
        uint32_t rot = static_cast<uint32_t>(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((32u - rot) & 31u));
    }

    // Float en [0,1) con 24 bits de mantisa (nunca alcanza 1.0).
    float next_float() {
        return (next_u32() >> 8) * (1.0f / 16777216.0f);
    }

private:
    uint64_t state_;
    uint64_t inc_;
};

inline float random_float(Rng& rng) { return rng.next_float(); }

inline float random_float(Rng& rng, float min, float max) {
    return min + (max - min) * rng.next_float();
}

// ---------------------------------------------------------
// Vec3
// ---------------------------------------------------------
class Vec3 {
public:
    float e[3];

    Vec3() : e{0,0,0} {}
    Vec3(float e0, float e1, float e2) : e{e0, e1, e2} {}

    float x() const { return e[0]; }
    float y() const { return e[1]; }
    float z() const { return e[2]; }

    Vec3 operator-() const { return Vec3(-e[0], -e[1], -e[2]); }
    float operator[](int i) const { return e[i]; }
    float& operator[](int i) { return e[i]; }

    Vec3& operator+=(const Vec3& v) {
        e[0] += v.e[0]; e[1] += v.e[1]; e[2] += v.e[2];
        return *this;
    }

    Vec3& operator*=(float t) {
        e[0] *= t; e[1] *= t; e[2] *= t;
        return *this;
    }

    Vec3& operator/=(float t) { return *this *= 1/t; }

    float length_squared() const { return e[0]*e[0] + e[1]*e[1] + e[2]*e[2]; }
    float length() const { return std::sqrt(length_squared()); }

    static Vec3 random(Rng& rng) {
        return Vec3(random_float(rng), random_float(rng), random_float(rng));
    }

    static Vec3 random(Rng& rng, float min, float max) {
        return Vec3(random_float(rng,min,max), random_float(rng,min,max), random_float(rng,min,max));
    }
};

class Vec2 {
public:
    float e[2];

    Vec2() : e{0,0} {}
    Vec2(float e0, float e1) : e{e0, e1} {}

    float x() const { return e[0]; }
    float y() const { return e[1]; }

    float operator[](int i) const { return e[i]; }
    float& operator[](int i) { return e[i]; }
};

using Point3 = Vec3;
using Normal3 = Vec3;
using Spectrum = Vec3; // linear RGB

inline Vec3 operator+(const Vec3& u, const Vec3& v) { return Vec3(u.e[0]+v.e[0], u.e[1]+v.e[1], u.e[2]+v.e[2]); }
inline Vec3 operator-(const Vec3& u, const Vec3& v) { return Vec3(u.e[0]-v.e[0], u.e[1]-v.e[1], u.e[2]-v.e[2]); }
inline Vec3 operator*(const Vec3& u, const Vec3& v) { return Vec3(u.e[0]*v.e[0], u.e[1]*v.e[1], u.e[2]*v.e[2]); }
inline Vec3 operator*(float t, const Vec3& v) { return Vec3(t*v.e[0], t*v.e[1], t*v.e[2]); }
inline Vec3 operator*(const Vec3& v, float t) { return t * v; }
inline Vec3 operator/(const Vec3& v, float t) { return (1/t) * v; }

inline float dot(const Vec3& u, const Vec3& v) {
    return u.e[0]*v.e[0] + u.e[1]*v.e[1] + u.e[2]*v.e[2];
}

inline Vec3 cross(const Vec3& u, const Vec3& v) {
    return Vec3(u.e[1]*v.e[2] - u.e[2]*v.e[1],
                u.e[2]*v.e[0] - u.e[0]*v.e[2],
                u.e[0]*v.e[1] - u.e[1]*v.e[0]);
}

inline Vec3 unit_vector(const Vec3& v) {
    return v / v.length();
}

inline float max_component(const Vec3& v) {
    return std::fmax(v.e[0], std::fmax(v.e[1], v.e[2]));
}

inline Vec3 random_in_unit_sphere(Rng& rng) {
    while (true) {
        auto p = Vec3::random(rng, -1, 1);
        if (p.length_squared() < 1)
            return p;
    }
}

inline Vec3 random_unit_vector(Rng& rng) {
    return unit_vector(random_in_unit_sphere(rng));
}

inline Vec3 random_on_hemisphere(const Vec3& normal, Rng& rng) {
    Vec3 on_unit_sphere = random_unit_vector(rng);
    if (dot(on_unit_sphere, normal) > 0.0) // In the same hemisphere as the normal
        return on_unit_sphere;
    else
        return -on_unit_sphere;
}

inline Vec3 random_in_unit_disk(Rng& rng) {
    while (true) {
        auto p = Vec3(random_float(rng, -1, 1), random_float(rng, -1, 1), 0);
        if (p.length_squared() < 1)
            return p;
    }
}

inline Vec3 reflect(const Vec3& v, const Vec3& n) {
    return v - 2 * dot(v, n) * n;
}

inline Vec3 refract(const Vec3& uv, const Vec3& n, float etai_over_etat) {
    float cos_theta = std::fmin(dot(-uv, n), 1.0f);
    Vec3 r_out_perp = etai_over_etat * (uv + cos_theta * n);
    Vec3 r_out_parallel = -std::sqrt(std::fabs(1.0f - r_out_perp.length_squared())) * n;
    return r_out_perp + r_out_parallel;
}

// ---------------------------------------------------------
// Ray
// ---------------------------------------------------------
class Ray {
public:
    Ray() {}
    Ray(const Point3& origin, const Vec3& direction) : orig(origin), dir(direction) {}

    Point3 origin() const { return orig; }
    Vec3 direction() const { return dir; }

    // Accesores por referencia (evitan copias en rutas calientes: Aabb::hit).
    const Point3& origin_ref() const { return orig; }
    const Vec3& direction_ref() const { return dir; }

    Point3 at(float t) const {
        return orig + t * dir;
    }

private:
    Point3 orig;
    Vec3 dir;
};

// ---------------------------------------------------------
// Interval
// ---------------------------------------------------------
class Interval {
public:
    float min, max;

    Interval() : min(+Infinity), max(-Infinity) {} // empty
    Interval(float _min, float _max) : min(_min), max(_max) {}

    bool contains(float x) const { return min <= x && x <= max; }
    bool surrounds(float x) const { return min < x && x < max; }

    float size() const { return max - min; }

    float clamp(float x) const {
        if (x < min) return min;
        if (x > max) return max;
        return x;
    }

    // Devuelve el intervalo engordado simétricamente en `delta` (patrón RTNW pad):
    // convierte cajas degeneradas (quads infinitamente delgados) en slabs finitos.
    Interval expand(float delta) const {
        float pad = delta / 2.0f;
        return Interval(min - pad, max + pad);
    }

    static const Interval empty, universe;
};

inline const Interval Interval::empty = Interval(+Infinity, -Infinity);
inline const Interval Interval::universe = Interval(-Infinity, +Infinity);

// ---------------------------------------------------------
// Aabb — caja alineada a ejes (axis-aligned bounding box).
//   Representada como tres slabs (Interval por eje). Intersección rayo-caja por
//   el método de los slabs, robusto ante rayos paralelos a un eje (dir[a]==0 ⇒
//   t0/t1 = ±inf, y las comparaciones con ray_t lo resuelven). Referencia:
//   RTNW "Ray Tracing: The Next Week" §Bounding Volume Hierarchies + PBRT §3.1.2.
// ---------------------------------------------------------
class Aabb {
public:
    Interval x, y, z; // Interval() por defecto = vacío (min=+inf, max=-inf)

    Aabb() {}
    Aabb(const Interval& ix, const Interval& iy, const Interval& iz)
        : x(ix), y(iy), z(iz) { pad_to_minimums(); }

    // Caja mínima que contiene ambos puntos (esquinas en cualquier orden).
    Aabb(const Point3& a, const Point3& b) {
        x = Interval(std::fmin(a.x(), b.x()), std::fmax(a.x(), b.x()));
        y = Interval(std::fmin(a.y(), b.y()), std::fmax(a.y(), b.y()));
        z = Interval(std::fmin(a.z(), b.z()), std::fmax(a.z(), b.z()));
        pad_to_minimums();
    }

    // Unión de dos cajas (para construir nodos internos del BVH).
    Aabb(const Aabb& b0, const Aabb& b1) {
        x = Interval(std::fmin(b0.x.min, b1.x.min), std::fmax(b0.x.max, b1.x.max));
        y = Interval(std::fmin(b0.y.min, b1.y.min), std::fmax(b0.y.max, b1.y.max));
        z = Interval(std::fmin(b0.z.min, b1.z.min), std::fmax(b0.z.max, b1.z.max));
    }

    const Interval& axis_interval(int n) const {
        if (n == 1) return y;
        if (n == 2) return z;
        return x;
    }

    // Slab test. NO modifica el ray_t del llamante (lo copia por valor).
    bool hit(const Ray& r, Interval ray_t) const {
        const Point3& orig = r.origin_ref();
        const Vec3& dir = r.direction_ref();

        for (int a = 0; a < 3; ++a) {
            const Interval& ax = axis_interval(a);
            float adinv = 1.0f / dir[a];

            float t0 = (ax.min - orig[a]) * adinv;
            float t1 = (ax.max - orig[a]) * adinv;

            if (t0 < t1) {
                if (t0 > ray_t.min) ray_t.min = t0;
                if (t1 < ray_t.max) ray_t.max = t1;
            } else {
                if (t1 > ray_t.min) ray_t.min = t1;
                if (t0 < ray_t.max) ray_t.max = t0;
            }
            if (ray_t.max <= ray_t.min) return false;
        }
        return true;
    }

    // Eje más largo — criterio de partición del BVH (split por el eje mayor).
    int longest_axis() const {
        float xs = x.size(), ys = y.size(), zs = z.size();
        if (xs > ys) return xs > zs ? 0 : 2;
        return ys > zs ? 1 : 2;
    }

    Point3 centroid() const {
        return Point3(0.5f * (x.min + x.max),
                      0.5f * (y.min + y.max),
                      0.5f * (z.min + z.max));
    }

private:
    // Ningún eje puede ser más delgado que `delta` (evita slabs degenerados).
    void pad_to_minimums() {
        float delta = 1e-4f;
        if (x.size() < delta) x = x.expand(delta);
        if (y.size() < delta) y = y.expand(delta);
        if (z.size() < delta) z = z.expand(delta);
    }
};

// ---------------------------------------------------------
// SRGB Conversion
// ---------------------------------------------------------
inline float linear_to_gamma(float linear_component) {
    if (linear_component > 0)
        return std::sqrt(linear_component);
    return 0;
}

} // namespace math
} // namespace rt
