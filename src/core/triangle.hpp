#pragma once
#include "core/hittable.hpp"
#include "math/math.hpp"
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace rt {
namespace core {

// Malla triangulada (SPEC-M01, patrón pbrt §6.5): la malla posee los buffers
// positions/normals/indices; cada Triangle referencia tres índices y NO copia
// vértices. Las transformaciones llegan ya horneadas en los vértices (las
// aplica el loader de scene_io al cargar; core no hace I/O — invariante 1).
//
// Una malla NO es muestreable por NEE: Triangle hereda pdf()==0 de Hittable,
// por lo que el parser prohíbe materiales emisivos sobre "mesh" hasta que
// exista muestreo de área de triángulos (fuera de alcance de M01).
struct TriangleMesh {
    std::vector<math::Point3> positions;
    std::vector<math::Normal3> normals; // por vértice (paralelo a positions) o vacío
    std::vector<math::Vec2> uvs;        // por vértice (paralelo a positions) o vacío
    std::vector<int> indices;           // 3 por triángulo
    std::shared_ptr<Material> mat;

    int triangle_count() const { return static_cast<int>(indices.size() / 3); }
};

class Triangle : public Hittable {
public:
    Triangle(std::shared_ptr<const TriangleMesh> mesh, int tri_index)
        : mesh_(std::move(mesh)), base_(3 * tri_index) {}

    // Intersección Möller–Trumbore. El test de paralelismo usa el mismo umbral
    // que el denominador de Quad (1e-8): el épsilon 1e-4 del core gobierna los
    // offsets de rayo (t_min) y el pad de Aabb, no el determinante — un umbral
    // 1e-4 aquí agujerearía mallas con triángulos de aristas < ~1 cm.
    bool hit(const math::Ray& r, math::Interval ray_t, HitRecord& rec) const override {
        const TriangleMesh& m = *mesh_;
        const math::Point3& p0 = m.positions[m.indices[base_ + 0]];
        const math::Point3& p1 = m.positions[m.indices[base_ + 1]];
        const math::Point3& p2 = m.positions[m.indices[base_ + 2]];

        const math::Vec3 e1 = p1 - p0;
        const math::Vec3 e2 = p2 - p0;
        const math::Vec3 pvec = math::cross(r.direction_ref(), e2);
        const float det = math::dot(e1, pvec);
        if (std::fabs(det) < 1e-8f)
            return false; // rayo paralelo al plano del triángulo

        const float inv_det = 1.0f / det;
        const math::Vec3 tvec = r.origin_ref() - p0;
        const float u = math::dot(tvec, pvec) * inv_det;
        if (u < 0.0f || u > 1.0f)
            return false;

        const math::Vec3 qvec = math::cross(tvec, e1);
        const float v = math::dot(r.direction_ref(), qvec) * inv_det;
        if (v < 0.0f || u + v > 1.0f)
            return false;

        const float t = math::dot(e2, qvec) * inv_det;
        if (!ray_t.surrounds(t))
            return false;

        rec.t = t;
        rec.p = r.at(t);
        rec.mat = m.mat;
        // uv: coordenadas de textura interpoladas si la malla las trae;
        // si no, las baricéntricas crudas (útiles para depurar).
        if (!m.uvs.empty()) {
            const math::Vec2& t0 = m.uvs[m.indices[base_ + 0]];
            const math::Vec2& t1 = m.uvs[m.indices[base_ + 1]];
            const math::Vec2& t2 = m.uvs[m.indices[base_ + 2]];
            const float w0 = 1.0f - u - v;
            rec.uv = math::Vec2(w0 * t0.x() + u * t1.x() + v * t2.x(),
                                w0 * t0.y() + u * t1.y() + v * t2.y());
        } else {
            rec.uv = math::Vec2(u, v);
        }

        // La normal geométrica decide front_face (y con él la orientación).
        const math::Normal3 ng = math::unit_vector(math::cross(e1, e2));
        rec.set_face_normal(r, ng);

        // Normal de shading: interpolación baricéntrica de las normales de
        // vértice, orientada al mismo hemisferio que la geométrica ya volteada.
        // Solo ilumina; el offset del rayo lo da el t_min del integrador.
        if (!m.normals.empty()) {
            const math::Normal3& n0 = m.normals[m.indices[base_ + 0]];
            const math::Normal3& n1 = m.normals[m.indices[base_ + 1]];
            const math::Normal3& n2 = m.normals[m.indices[base_ + 2]];
            math::Normal3 ns = (1.0f - u - v) * n0 + u * n1 + v * n2;
            const float len2 = ns.length_squared();
            if (len2 > 1e-12f) {
                ns = ns / std::sqrt(len2);
                rec.normal = math::dot(ns, rec.normal) < 0.0f ? -ns : ns;
            }
        }
        return true;
    }

    math::Aabb bounds() const override {
        const TriangleMesh& m = *mesh_;
        const math::Point3& p0 = m.positions[m.indices[base_ + 0]];
        const math::Point3& p1 = m.positions[m.indices[base_ + 1]];
        const math::Point3& p2 = m.positions[m.indices[base_ + 2]];
        // Aabb::pad_to_minimums engorda los ejes degenerados (triángulo plano).
        return math::Aabb(math::Aabb(p0, p1), math::Aabb(p2, p2));
    }

private:
    std::shared_ptr<const TriangleMesh> mesh_;
    int base_; // offset del primer índice del triángulo en mesh_->indices
};

// Expande la malla en sus triángulos individuales, listos para entrar a un Bvh.
inline std::vector<std::shared_ptr<Hittable>>
mesh_triangles(const std::shared_ptr<const TriangleMesh>& mesh) {
    std::vector<std::shared_ptr<Hittable>> tris;
    tris.reserve(static_cast<size_t>(mesh->triangle_count()));
    for (int i = 0; i < mesh->triangle_count(); ++i)
        tris.push_back(std::make_shared<Triangle>(mesh, i));
    return tris;
}

} // namespace core
} // namespace rt
