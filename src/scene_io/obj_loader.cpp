#include "scene_io/obj_loader.hpp"
#include "core/bvh.hpp"
#include "core/factory.hpp"
#include "core/material.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace rt {
namespace scene_io {

namespace {

// Índice de posición de un token de cara ("7", "7/2", "7//3", "7/2/3"):
// la parte antes de la primera '/'. OBJ indexa desde 1. Índices negativos
// (relativos al final) quedan para SPEC-M05.
// Devuelve -1 si el token no empieza con un entero válido.
int face_position_index(const std::string& token) {
    size_t slash = token.find('/');
    std::string head = (slash == std::string::npos) ? token : token.substr(0, slash);
    if (head.empty()) return -1;
    char* end = nullptr;
    long v = std::strtol(head.c_str(), &end, 10);
    if (end == head.c_str() || v <= 0) return -1;
    return static_cast<int>(v) - 1;
}

// Índice de normal del token ("7//3" o "7/2/3" → 3). -1 si no hay.
int face_normal_index(const std::string& token) {
    size_t s1 = token.find('/');
    if (s1 == std::string::npos) return -1;
    size_t s2 = token.find('/', s1 + 1);
    if (s2 == std::string::npos) return -1;
    std::string tail = token.substr(s2 + 1);
    if (tail.empty()) return -1;
    char* end = nullptr;
    long v = std::strtol(tail.c_str(), &end, 10);
    if (end == tail.c_str() || v <= 0) return -1;
    return static_cast<int>(v) - 1;
}

// Índice de coordenada de textura ("7/2" o "7/2/3" → 2). -1 si no hay.
int face_uv_index(const std::string& token) {
    size_t s1 = token.find('/');
    if (s1 == std::string::npos) return -1;
    size_t s2 = token.find('/', s1 + 1);
    std::string mid = (s2 == std::string::npos) ? token.substr(s1 + 1)
                                                : token.substr(s1 + 1, s2 - s1 - 1);
    if (mid.empty()) return -1;
    char* end = nullptr;
    long v = std::strtol(mid.c_str(), &end, 10);
    if (end == mid.c_str() || v <= 0) return -1;
    return static_cast<int>(v) - 1;
}

} // namespace

std::shared_ptr<core::TriangleMesh> load_obj(const std::string& path,
                                             const MeshTransform& xf,
                                             std::shared_ptr<core::Material> mat,
                                             std::string& err) {
    std::ifstream file(path);
    if (!file.is_open()) {
        err = "no se pudo abrir el OBJ: " + path;
        return nullptr;
    }

    std::vector<math::Point3> positions;
    std::vector<math::Normal3> file_normals;
    std::vector<math::Vec2> file_uvs;
    std::vector<int> indices;        // 3 por triángulo, sobre positions
    std::vector<int> normal_indices; // paralelo a indices; -1 = sin normal en el OBJ
    std::vector<int> uv_indices;     // paralelo a indices; -1 = sin vt

    std::string line;
    int line_no = 0;
    while (std::getline(file, line)) {
        ++line_no;
        std::istringstream ss(line);
        std::string tag;
        if (!(ss >> tag) || tag.empty() || tag[0] == '#') continue;

        if (tag == "v") {
            float x, y, z;
            if (!(ss >> x >> y >> z)) {
                err = path + ":" + std::to_string(line_no) + ": vértice 'v' malformado";
                return nullptr;
            }
            positions.emplace_back(x, y, z);
        } else if (tag == "vn") {
            float x, y, z;
            if (!(ss >> x >> y >> z)) {
                err = path + ":" + std::to_string(line_no) + ": normal 'vn' malformada";
                return nullptr;
            }
            file_normals.emplace_back(x, y, z);
        } else if (tag == "vt") {
            float u, v;
            if (!(ss >> u >> v)) {
                err = path + ":" + std::to_string(line_no) + ": coordenada 'vt' malformada";
                return nullptr;
            }
            file_uvs.emplace_back(u, v);
        } else if (tag == "f") {
            std::vector<int> face_pos, face_nrm, face_uv;
            std::string token;
            while (ss >> token) {
                int pi = face_position_index(token);
                if (pi < 0 || pi >= static_cast<int>(positions.size())) {
                    err = path + ":" + std::to_string(line_no) + ": índice de cara inválido '" + token + "'";
                    return nullptr;
                }
                int ni = face_normal_index(token);
                if (ni >= static_cast<int>(file_normals.size())) ni = -1;
                int ti = face_uv_index(token);
                if (ti >= static_cast<int>(file_uvs.size())) ti = -1;
                face_pos.push_back(pi);
                face_nrm.push_back(ni);
                face_uv.push_back(ti);
            }
            if (face_pos.size() < 3) {
                err = path + ":" + std::to_string(line_no) + ": cara con menos de 3 vértices";
                return nullptr;
            }
            // Triangulación en abanico del polígono (convexo por convenio OBJ).
            for (size_t k = 1; k + 1 < face_pos.size(); ++k) {
                indices.push_back(face_pos[0]);
                indices.push_back(face_pos[k]);
                indices.push_back(face_pos[k + 1]);
                normal_indices.push_back(face_nrm[0]);
                normal_indices.push_back(face_nrm[k]);
                normal_indices.push_back(face_nrm[k + 1]);
                uv_indices.push_back(face_uv[0]);
                uv_indices.push_back(face_uv[k]);
                uv_indices.push_back(face_uv[k + 1]);
            }
        }
        // vt / usemtl / mtllib / o / g / s: ignorados en M01 (M05 endurece).
    }

    if (indices.empty()) {
        err = "el OBJ no contiene caras: " + path;
        return nullptr;
    }

    // Normales por vértice de posición: acumula la del OBJ si el token la trae;
    // si no, la normal geométrica de la cara SIN normalizar (su longitud es
    // 2·área ⇒ el promedio queda ponderado por área, como pide la spec).
    std::vector<math::Normal3> normals(positions.size(), math::Normal3(0, 0, 0));
    for (size_t t = 0; t + 2 < indices.size(); t += 3) {
        const math::Vec3 e1 = positions[indices[t + 1]] - positions[indices[t]];
        const math::Vec3 e2 = positions[indices[t + 2]] - positions[indices[t]];
        const math::Vec3 face_n = math::cross(e1, e2);
        for (int k = 0; k < 3; ++k) {
            const int ni = normal_indices[t + k];
            normals[indices[t + k]] += (ni >= 0) ? file_normals[ni] : face_n;
        }
    }
    for (auto& n : normals) {
        const float len2 = n.length_squared();
        n = (len2 > 1e-12f) ? n / std::sqrt(len2) : math::Normal3(0, 1, 0);
    }

    // Bake de la transformación: scale → rotate_y → translate (SPEC-M01).
    const float rad = math::degrees_to_radians(xf.rotate_y_deg);
    const float c = std::cos(rad), s = std::sin(rad);
    auto rotate_y = [c, s](const math::Vec3& v) {
        return math::Vec3(c * v.x() + s * v.z(), v.y(), -s * v.x() + c * v.z());
    };
    for (auto& p : positions)
        p = rotate_y(xf.scale * p) + xf.translate;
    for (auto& n : normals)
        n = rotate_y(n); // escala uniforme y traslación no afectan direcciones

    // UVs: los atlas de fotogrametría tienen seams (misma posición, UV distinto
    // por cara). Se separan vértices por par (posición, uv) — el suavizado de
    // normales se conserva porque `normals` ya se acumuló POR POSICIÓN.
    std::vector<math::Vec2> uvs;
    if (!file_uvs.empty()) {
        std::vector<math::Point3> split_pos;
        std::vector<math::Normal3> split_nrm;
        std::vector<math::Vec2> split_uv;
        std::vector<int> split_idx(indices.size());
        std::unordered_map<uint64_t, int> remap;
        split_pos.reserve(positions.size());
        for (size_t t = 0; t < indices.size(); ++t) {
            const int pi = indices[t];
            const int ti = uv_indices[t] < 0 ? 0x3FFFFFFF : uv_indices[t];
            const uint64_t key = (static_cast<uint64_t>(pi) << 32) | static_cast<uint32_t>(ti);
            auto it = remap.find(key);
            if (it == remap.end()) {
                it = remap.emplace(key, static_cast<int>(split_pos.size())).first;
                split_pos.push_back(positions[pi]);
                split_nrm.push_back(normals[pi]);
                split_uv.push_back(uv_indices[t] < 0 ? math::Vec2(0, 0)
                                                     : file_uvs[uv_indices[t]]);
            }
            split_idx[t] = it->second;
        }
        positions = std::move(split_pos);
        normals = std::move(split_nrm);
        uvs = std::move(split_uv);
        indices = std::move(split_idx);
    }

    auto mesh = std::make_shared<core::TriangleMesh>();
    mesh->positions = std::move(positions);
    mesh->normals = std::move(normals);
    mesh->uvs = std::move(uvs);
    mesh->indices = std::move(indices);
    mesh->mat = std::move(mat);
    return mesh;
}

namespace {

// Lector PPM P6 propio (sin dependencias): 8 bits por canal. Convierte
// cualquier imagen con ffmpeg/PIL: `ffmpeg -i tex.png tex.ppm`.
std::shared_ptr<core::ImageTexture> load_ppm_texture(const std::string& path,
                                                     const math::Spectrum& tint,
                                                     std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) {
        err = "no se pudo abrir la textura: " + path;
        return nullptr;
    }
    std::string magic;
    f >> magic;
    if (magic != "P6") {
        err = "textura no es PPM P6 (convierte con `ffmpeg -i in.png out.ppm`): " + path;
        return nullptr;
    }
    // Cabecera con posibles comentarios '#'.
    auto next_int = [&f]() {
        int v = -1;
        while (f >> std::ws) {
            if (f.peek() == '#') { std::string skip; std::getline(f, skip); continue; }
            f >> v;
            break;
        }
        return v;
    };
    int w = next_int(), h = next_int(), maxval = next_int();
    if (w <= 0 || h <= 0 || maxval != 255) {
        err = "cabecera PPM inválida (se espera maxval 255): " + path;
        return nullptr;
    }
    f.get(); // el whitespace único tras maxval
    std::vector<uint8_t> data(3u * static_cast<size_t>(w) * h);
    f.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (f.gcount() != static_cast<std::streamsize>(data.size())) {
        err = "PPM truncado: " + path;
        return nullptr;
    }
    return std::make_shared<core::ImageTexture>(w, h, std::move(data), tint);
}

} // namespace

void register_scene_io_types() {
    static bool done = false;
    if (done) return;
    done = true;

    // Material "textured": lambertian con albedo desde imagen PPM.
    // Contrato: { "type": "textured", "texture": "ruta.ppm", "tint": [r,g,b]? }
    core::MaterialFactory::instance().register_type(
        "textured",
        [](const core::ParamSet& p) -> std::shared_ptr<core::Material> {
            const std::string path = p.string("texture", "");
            if (path.empty()) {
                std::cerr << "textured: falta el campo obligatorio 'texture'\n";
                return nullptr;
            }
            math::Spectrum tint = p.vec3("tint", math::Spectrum(1, 1, 1));
            std::string err;
            auto tex = load_ppm_texture(path, tint, err);
            if (!tex) {
                std::cerr << "textured: " << err << "\n";
                return nullptr;
            }
            return std::make_shared<core::Lambertian>(tex);
        });

    core::ShapeFactory::instance().register_type(
        "mesh",
        [](const core::ParamSet& p, std::shared_ptr<core::Material> m) -> std::shared_ptr<core::Hittable> {
            const std::string path = p.string("path", "");
            if (path.empty()) {
                std::cerr << "mesh: falta el campo obligatorio 'path'\n";
                return nullptr;
            }
            if (m && m->is_emissive()) {
                // Sin muestreo de área de triángulos, una malla emisiva rompería
                // el NEE (pdf 0). Prohibido hasta que exista (SPEC-M01).
                std::cerr << "mesh: material emisivo no soportado en mallas (" << path << ")\n";
                return nullptr;
            }
            MeshTransform xf;
            xf.scale = p.number("scale", 1.0f);
            xf.rotate_y_deg = p.number("rotate_y", 0.0f);
            xf.translate = p.vec3("translate", math::Vec3(0, 0, 0));

            std::string err;
            auto mesh = load_obj(path, xf, std::move(m), err);
            if (!mesh) {
                std::cerr << "mesh: " << err << "\n";
                return nullptr;
            }
            // La malla entra a la escena como su propio BVH (Hittable composite,
            // ADR-0018): el BVH del mundo la acota como una primitiva y el
            // recorrido desciende a sus triángulos — nunca hay barrido lineal.
            return std::make_shared<core::Bvh>(core::mesh_triangles(mesh));
        });
}

} // namespace scene_io
} // namespace rt
