#pragma once
#include "core/hittable.hpp"
#include "math/math.hpp"
#include <memory>
#include <cmath>
#include <array>

// Torus — figura implícita de 4º grado (SPEC directa "toroide de cristal").
//
// Geometría: circunferencia de radio mayor R (del centro al centro del tubo)
// contenida en el plano perpendicular al eje `axis`, engordada por un tubo de
// radio menor r. Con el eje +Y por defecto el tubo gira en el plano XZ.
//
// Ecuación implícita (p = punto − centro, A = eje unitario, K = R²−r²):
//
//     F(p) = (‖p‖² + K)²  −  4R²·(‖p‖² − (p·A)²)  =  0
//
// El término (‖p‖² − (p·A)²) es la distancia (al cuadrado) de p al eje, es
// decir ρ². Sustituyendo el rayo p(t)=e+t·D (D NO necesariamente unitario, tal
// como lo entrega la cámara) se obtiene una cuártica MÓNICA-en-forma  en t:
//
//     c4·t⁴ + c3·t³ + c2·t² + c1·t + c0 = 0
//
// que resolvemos analíticamente (Ferrari + cúbica resolvente de Cardano, código
// clásico de Graphics Gems / J. Schwarze) en doble precisión, y pulimos cada
// raíz real con un paso de Newton sobre F. Se elige la menor raíz dentro del
// Interval del rayo. La normal es el gradiente ∇F (analítico) normalizado.
//
// No es muestreable como luz (dielectric no emite): usa el sample()/pdf() por
// defecto de Hittable. Referencia: PBRT §"Quadrics"/tori, GraphicsGems (1990).
namespace rt {
namespace core {

namespace torus_detail {

constexpr double kEps = 1e-9;

inline bool is_zero(double x) { return x > -kEps && x < kEps; }

// Cardano: resuelve c[0] + c[1]x + c[2]x² + c[3]x³ = 0. Devuelve nº de raíces
// reales en s[]. (Graphics Gems, "Roots3And4.c", J. Schwarze, adaptado a double.)
inline int solve_quadric(const std::array<double,3>& c, double* s) {
    // c[2]x² + c[1]x + c[0] = 0  ⇒  x² + 2px + q = 0
    double p = c[1] / (2.0 * c[2]);
    double q = c[0] / c[2];
    double D = p * p - q;
    if (is_zero(D)) { s[0] = -p; return 1; }
    if (D < 0.0) return 0;
    double sd = std::sqrt(D);
    s[0] = sd - p;
    s[1] = -sd - p;
    return 2;
}

inline int solve_cubic(const std::array<double,4>& c, double* s) {
    // Forma normal: x³ + Ax² + Bx + C = 0
    double A = c[2] / c[3];
    double B = c[1] / c[3];
    double C = c[0] / c[3];
    // x = y − A/3  ⇒  y³ + py + q = 0
    double sq_A = A * A;
    double p = (1.0 / 3.0) * (-(1.0 / 3.0) * sq_A + B);
    double q = 0.5 * ((2.0 / 27.0) * A * sq_A - (1.0 / 3.0) * A * B + C);
    double cb_p = p * p * p;
    double D = q * q + cb_p;
    int num;
    if (is_zero(D)) {
        if (is_zero(q)) { s[0] = 0.0; num = 1; }
        else { double u = std::cbrt(-q); s[0] = 2.0 * u; s[1] = -u; num = 2; }
    } else if (D < 0.0) {
        double phi = (1.0 / 3.0) * std::acos(-q / std::sqrt(-cb_p));
        double t = 2.0 * std::sqrt(-p);
        s[0] = t * std::cos(phi);
        s[1] = -t * std::cos(phi + math::Pi / 3.0);
        s[2] = -t * std::cos(phi - math::Pi / 3.0);
        num = 3;
    } else {
        double sd = std::sqrt(D);
        double u = std::cbrt(sd - q);
        double v = -std::cbrt(sd + q);
        s[0] = u + v;
        num = 1;
    }
    double sub = (1.0 / 3.0) * A;
    for (int i = 0; i < num; ++i) s[i] -= sub;
    return num;
}

inline int solve_quartic(const std::array<double,5>& c, double* s) {
    // Forma normal: x⁴ + Ax³ + Bx² + Cx + D = 0
    double A = c[3] / c[4];
    double B = c[2] / c[4];
    double C = c[1] / c[4];
    double D = c[0] / c[4];
    // x = y − A/4  ⇒  y⁴ + py² + qy + r = 0
    double sq_A = A * A;
    double p = -0.375 * sq_A + B;
    double q = 0.125 * sq_A * A - 0.5 * A * B + C;
    double r = -(3.0 / 256.0) * sq_A * sq_A + (1.0 / 16.0) * sq_A * B - 0.25 * A * C + D;

    int num;
    std::array<double,4> coeffs;
    if (is_zero(r)) {
        // Sin término independiente: y(y³ + py + q) = 0
        coeffs[0] = q; coeffs[1] = p; coeffs[2] = 0.0; coeffs[3] = 1.0;
        num = solve_cubic(coeffs, s);
        s[num++] = 0.0;
    } else {
        // Cúbica resolvente.
        coeffs[0] = 0.5 * r * p - 0.125 * q * q;
        coeffs[1] = -r;
        coeffs[2] = -0.5 * p;
        coeffs[3] = 1.0;
        solve_cubic(coeffs, s);
        double z = s[0];
        double u = z * z - r;
        double v = 2.0 * z - p;
        if (is_zero(u)) u = 0.0; else if (u > 0.0) u = std::sqrt(u); else return 0;
        if (is_zero(v)) v = 0.0; else if (v > 0.0) v = std::sqrt(v); else return 0;
        std::array<double,3> quad;
        quad[0] = z - u;
        quad[1] = q < 0.0 ? -v : v;
        quad[2] = 1.0;
        num = solve_quadric(quad, s);
        quad[0] = z + u;
        quad[1] = q < 0.0 ? v : -v;
        quad[2] = 1.0;
        num += solve_quadric(quad, s + num);
    }
    double sub = 0.25 * A;
    for (int i = 0; i < num; ++i) s[i] -= sub;
    return num;
}

} // namespace torus_detail

class Torus : public Hittable {
public:
    // center: centro del toro. axis: normal del plano del anillo (se normaliza;
    // se cae a +Y si el vector es degenerado). R: radio mayor, r: radio menor.
    Torus(const math::Point3& center, const math::Vec3& axis,
          float major_radius, float minor_radius, std::shared_ptr<Material> m)
        : center_(center), R_(major_radius), r_(minor_radius), mat_(std::move(m)) {
        float len = axis.length();
        axis_ = (len > 1e-8f) ? (axis / len) : math::Vec3(0, 1, 0);
    }

    bool hit(const math::Ray& ray, math::Interval ray_t, HitRecord& rec) const override {
        const math::Vec3 e = ray.origin() - center_;   // origen relativo al centro
        const math::Vec3 D = ray.direction();          // dirección (NO unitaria)
        const math::Vec3& A = axis_;

        const double dd = math::dot(D, D);
        const double ed = math::dot(e, D);
        const double ee = math::dot(e, e);
        const double da = math::dot(D, A);
        const double ea = math::dot(e, A);
        const double R2 = double(R_) * double(R_);
        const double K  = R2 - double(r_) * double(r_);  // R²−r²

        // sum_sq(t)=‖p‖² = dd t²+2 ed t+ee ;  M = sum_sq+K = a2 t²+a1 t+a0
        const double a0 = ee + K;   // = ‖e‖² + R² − r²

        // Coeficientes de la cuártica (derivación en el encabezado del archivo).
        std::array<double,5> c;
        c[4] = dd * dd;
        c[3] = 4.0 * dd * ed;
        c[2] = 4.0 * ed * ed + 2.0 * dd * a0 - 4.0 * R2 * dd + 4.0 * R2 * da * da;
        c[1] = 4.0 * ed * a0 - 8.0 * R2 * ed + 8.0 * R2 * da * ea;
        c[0] = a0 * a0 - 4.0 * R2 * ee + 4.0 * R2 * ea * ea;

        if (torus_detail::is_zero(c[4])) return false; // dirección nula (no debería ocurrir)

        double roots[4];
        int n = torus_detail::solve_quartic(c, roots);
        if (n == 0) return false;

        // Menor raíz real dentro del intervalo, pulida con un paso de Newton
        // sobre F(t) para recuperar la precisión perdida en la resolvente.
        bool found = false;
        double best_t = 0.0;
        for (int i = 0; i < n; ++i) {
            double t = polish(roots[i], c);
            if (t <= double(ray_t.min) || t >= double(ray_t.max)) continue;
            if (!found || t < best_t) { best_t = t; found = true; }
        }
        if (!found) return false;

        rec.t = float(best_t);
        rec.p = ray.at(rec.t);
        math::Normal3 outward = normal_at(rec.p);
        rec.set_face_normal(ray, outward);
        rec.uv = surface_uv(rec.p);
        rec.mat = mat_;
        return true;
    }

    // AABB exacta y ajustada para un eje ARBITRARIO. La semiextensión de un toro
    // sobre el eje de mundo e_i es  R·√(1−(A·e_i)²) + r : la proyección del
    // círculo director sobre e_i tiene amplitud R·|proj_⊥A(e_i)| = R·√(1−(A·e_i)²),
    // y el tubo añade r en cada dirección. Con eje +Y da (R+r, r, R+r) — correcto.
    math::Aabb bounds() const override {
        auto half = [&](int i) {
            float ai = axis_[i];
            float s = std::sqrt(std::fmax(0.0f, 1.0f - ai * ai));
            return R_ * s + r_;
        };
        math::Vec3 h(half(0), half(1), half(2));
        return math::Aabb(center_ - h, center_ + h);
    }

    // Normal exterior unitaria en p (gradiente implícito ∇F, ver encabezado):
    //   ∇F ∝ (‖q‖²+K)·q − 2R²·(q − (q·A)A),   q = p − centro.
    math::Normal3 normal_at(const math::Point3& p) const {
        math::Vec3 q = p - center_;
        float qq = math::dot(q, q);
        float qa = math::dot(q, axis_);
        float K = R_ * R_ - r_ * r_;
        math::Vec3 radial = q - qa * axis_;              // componente en el plano del anillo
        math::Vec3 grad = (qq + K) * q - 2.0f * R_ * R_ * radial;
        float len = grad.length();
        return len > 0.0f ? grad / len : math::Normal3(0, 1, 0);
    }

private:
    math::Point3 center_;
    math::Vec3   axis_;
    float        R_;   // radio mayor
    float        r_;   // radio menor
    std::shared_ptr<Material> mat_;

    // Evalúa F(t) y F'(t) en doble para el pulido de Newton.
    static double eval_F(double t, const std::array<double,5>& c) {
        return ((((c[4] * t + c[3]) * t + c[2]) * t + c[1]) * t + c[0]);
    }
    static double eval_dF(double t, const std::array<double,5>& c) {
        return (((4.0 * c[4] * t + 3.0 * c[3]) * t + 2.0 * c[2]) * t + c[1]);
    }
    static double polish(double t, const std::array<double,5>& c) {
        for (int it = 0; it < 2; ++it) {
            double f = eval_F(t, c);
            double df = eval_dF(t, c);
            if (std::fabs(df) < 1e-12) break;
            double step = f / df;
            t -= step;
            if (std::fabs(step) < 1e-9) break;
        }
        return t;
    }

    // Parametrización (u=ángulo alrededor del eje, v=ángulo en el tubo) para UVs.
    math::Vec2 surface_uv(const math::Point3& p) const {
        math::Vec3 q = p - center_;
        float qa = math::dot(q, axis_);
        math::Vec3 radial = q - qa * axis_;
        // Base ortonormal en el plano del anillo.
        math::Vec3 a = (std::fabs(axis_.x()) > 0.9f) ? math::Vec3(0, 1, 0) : math::Vec3(1, 0, 0);
        math::Vec3 ub = math::unit_vector(math::cross(axis_, a));
        math::Vec3 vb = math::cross(axis_, ub);
        float u = std::atan2(math::dot(radial, vb), math::dot(radial, ub)); // [-pi,pi]
        float rho = radial.length();
        float v = std::atan2(qa, rho - R_);                                 // [-pi,pi]
        return math::Vec2((u + math::Pi) / (2.0f * math::Pi),
                          (v + math::Pi) / (2.0f * math::Pi));
    }
};

} // namespace core
} // namespace rt
