#pragma once
#include "core/hittable.hpp"
#include "math/math.hpp"
#include <vector>
#include <memory>
#include <algorithm>

namespace rt {
namespace core {

// Bounding Volume Hierarchy (ADR-0018). Es un `Hittable` composite: el
// integrador lo usa como cualquier otra figura (invariante 3 — es la
// representación que el backend CPU elige al compilar la Scene).
//
// Construcción: split por la mediana posicional sobre el eje más largo de la
// caja del nodo (no SAH — ver ADR-0018). El array de nodos es plano y el
// recorrido es ITERATIVO con pila explícita (sin recursión profunda; la
// construcción sí recurre pero la mediana garantiza profundidad O(log n)).
//
// El BVH no consume RNG ni altera el HitRecord respecto al barrido lineal:
// devuelve el mismo hit más cercano que `HittableList`, por lo que el render
// es byte-idéntico (criterio de equivalencia de SPEC-B02).
class Bvh : public Hittable {
public:
    Bvh() { nodes_.push_back(Node{}); } // BVH vacío: un nodo hoja sin primitivas

    explicit Bvh(std::vector<std::shared_ptr<Hittable>> objects)
        : prims_(std::move(objects)) {
        const int n = static_cast<int>(prims_.size());
        if (n == 0) { nodes_.push_back(Node{}); return; }

        prim_bounds_.reserve(n);
        for (const auto& p : prims_) prim_bounds_.push_back(p->bounds());

        ordered_.resize(n);
        for (int i = 0; i < n; ++i) ordered_[i] = i;

        nodes_.reserve(2 * n);
        build(0, n);
    }

    bool hit(const math::Ray& r, math::Interval ray_t, HitRecord& rec) const override {
        if (prims_.empty()) return false;

        // Pila explícita de índices de nodo. La profundidad de un árbol por
        // mediana es ~ceil(log2(n)); 64 cubre >10^18 primitivas.
        int stack[64];
        int sp = 0;
        stack[sp++] = 0; // raíz

        HitRecord temp_rec;
        bool hit_anything = false;
        float closest = ray_t.max;

        while (sp > 0) {
            const Node& node = nodes_[stack[--sp]];
            if (!node.box.hit(r, math::Interval(ray_t.min, closest)))
                continue;

            if (node.left < 0) { // hoja: [first, first+count)
                for (int k = 0; k < node.count; ++k) {
                    const auto& prim = prims_[ordered_[node.first + k]];
                    if (prim->hit(r, math::Interval(ray_t.min, closest), temp_rec)) {
                        hit_anything = true;
                        closest = temp_rec.t;
                        rec = temp_rec;
                    }
                }
            } else { // interior: apila ambos hijos
                stack[sp++] = node.left;
                stack[sp++] = node.right;
            }
        }
        return hit_anything;
    }

    math::Aabb bounds() const override { return nodes_.empty() ? math::Aabb{} : nodes_[0].box; }

    int node_count() const { return static_cast<int>(nodes_.size()); }

private:
    // left < 0 marca hoja; entonces (first, count) indexan `ordered_`.
    // En un interior, (left, right) son índices en `nodes_` y count = 0.
    struct Node {
        math::Aabb box{};
        int left = -1;
        int right = -1;
        int first = 0;
        int count = 0;
    };

    static constexpr int kMaxLeafPrims = 2;

    // Construye el subárbol para ordered_[begin, end) y devuelve su índice.
    int build(int begin, int end) {
        const int node_index = static_cast<int>(nodes_.size());
        nodes_.push_back(Node{}); // reserva el hueco (los push_back hijos lo moverían)

        math::Aabb bbox;
        for (int i = begin; i < end; ++i)
            bbox = math::Aabb(bbox, prim_bounds_[ordered_[i]]);

        const int count = end - begin;
        if (count <= kMaxLeafPrims) {
            Node leaf;
            leaf.box = bbox;
            leaf.left = -1;
            leaf.first = begin;
            leaf.count = count;
            nodes_[node_index] = leaf;
            return node_index;
        }

        const int axis = bbox.longest_axis();
        const int mid = begin + count / 2;
        // Partición posicional por la mediana del centroide en el eje mayor.
        // nth_element parte siempre en `mid` (independiente de los valores) ⇒
        // progreso garantizado aun con centroides coincidentes (sin bucle infinito).
        std::nth_element(
            ordered_.begin() + begin, ordered_.begin() + mid, ordered_.begin() + end,
            [&](int a, int b) {
                return prim_bounds_[a].centroid()[axis] < prim_bounds_[b].centroid()[axis];
            });

        const int left_idx = build(begin, mid);
        const int right_idx = build(mid, end);

        // Reescribe el nodo (el vector pudo reubicarse por los push_back hijos).
        Node& self = nodes_[node_index];
        self.box = bbox;
        self.left = left_idx;
        self.right = right_idx;
        self.count = 0;
        return node_index;
    }

    std::vector<std::shared_ptr<Hittable>> prims_;
    std::vector<math::Aabb> prim_bounds_;
    std::vector<int> ordered_;
    std::vector<Node> nodes_;
};

} // namespace core
} // namespace rt
