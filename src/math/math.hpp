#pragma once

#include <cmath>
#include <limits>
#include <algorithm>
#include <random>

namespace rt {
namespace math {

const float Infinity = std::numeric_limits<float>::infinity();
const float Pi = 3.1415926535897932385f;

inline float degrees_to_radians(float degrees) {
    return degrees * Pi / 180.0f;
}

inline float random_float() {
    static std::uniform_real_distribution<float> distribution(0.0, 1.0);
    static std::mt19937 generator;
    return distribution(generator);
}

inline float random_float(float min, float max) {
    return min + (max - min) * random_float();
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

    static Vec3 random() {
        return Vec3(random_float(), random_float(), random_float());
    }

    static Vec3 random(float min, float max) {
        return Vec3(random_float(min,max), random_float(min,max), random_float(min,max));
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

inline Vec3 random_in_unit_sphere() {
    while (true) {
        auto p = Vec3::random(-1,1);
        if (p.length_squared() < 1)
            return p;
    }
}

inline Vec3 random_unit_vector() {
    return unit_vector(random_in_unit_sphere());
}

inline Vec3 random_on_hemisphere(const Vec3& normal) {
    Vec3 on_unit_sphere = random_unit_vector();
    if (dot(on_unit_sphere, normal) > 0.0) // In the same hemisphere as the normal
        return on_unit_sphere;
    else
        return -on_unit_sphere;
}

inline Vec3 random_in_unit_disk() {
    while (true) {
        auto p = Vec3(random_float(-1,1), random_float(-1,1), 0);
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

    float clamp(float x) const {
        if (x < min) return min;
        if (x > max) return max;
        return x;
    }

    static const Interval empty, universe;
};

inline const Interval Interval::empty = Interval(+Infinity, -Infinity);
inline const Interval Interval::universe = Interval(-Infinity, +Infinity);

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
