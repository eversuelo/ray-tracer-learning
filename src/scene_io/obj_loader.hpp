#pragma once
#include "core/triangle.hpp"
#include <memory>
#include <string>

namespace rt {
namespace scene_io {

// Transformación horneada en los vértices al cargar (SPEC-M01):
// orden scale → rotate_y (grados) → translate. Sin matriz en runtime.
struct MeshTransform {
    float scale = 1.0f;
    float rotate_y_deg = 0.0f;
    math::Vec3 translate{0.0f, 0.0f, 0.0f};
};

// Loader OBJ mínimo (v, vn, f con triangulación en abanico; ignora vt, .mtl,
// grupos). Si el OBJ no trae normales, las calcula promediando las normales
// de cara adyacentes ponderadas por área. Devuelve nullptr y explica el motivo
// en `err` ante archivo inexistente, malformado o sin triángulos.
std::shared_ptr<core::TriangleMesh> load_obj(const std::string& path,
                                             const MeshTransform& xf,
                                             std::shared_ptr<core::Material> mat,
                                             std::string& err);

// Registra en la ShapeFactory los tipos que requieren I/O de archivos ("mesh").
// Vive en scene_io y no en core::register_builtin_types porque el creator lee
// disco (invariante 1: core sin I/O). Idempotente.
void register_scene_io_types();

} // namespace scene_io
} // namespace rt
