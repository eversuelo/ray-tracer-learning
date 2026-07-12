#include "scene_io/parser.hpp"
#include "scene_io/json.hpp"
#include "scene_io/obj_loader.hpp"
#include "core/factory.hpp"
#include <fstream>
#include <iostream>
#include <vector>

using json = nlohmann::json;

namespace rt {
namespace scene_io {

namespace {

// Traduce un objeto JSON a un ParamSet agnóstico (invariante 1: core no ve JSON).
// Copia genéricamente todo par clave→valor numérico o array de números, saltando
// "type". Así el parser no conoce los campos concretos de cada figura/material.
core::ParamSet params_from_json(const json& obj) {
    core::ParamSet ps;
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        if (it.key() == "type") continue;
        const json& v = it.value();
        if (v.is_number()) {
            ps.set(it.key(), {v.get<float>()});
        } else if (v.is_string()) {
            ps.set_string(it.key(), v.get<std::string>());
        } else if (v.is_array()) {
            std::vector<float> vals;
            bool ok = true;
            for (const auto& e : v) {
                if (e.is_number()) vals.push_back(e.get<float>());
                else { ok = false; break; }
            }
            if (ok && !vals.empty()) ps.set(it.key(), std::move(vals));
        }
    }
    return ps;
}

} // namespace

bool Parser::load_json(const std::string& filename, core::Scene& out_scene) {
    core::register_builtin_types(); // idempotente
    register_scene_io_types();      // tipos con I/O de archivos ("mesh")

    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "No se pudo abrir el archivo de escena: " << filename << "\n";
        return false;
    }

    json j;
    try {
        file >> j;
    } catch (const json::parse_error& e) {
        std::cerr << "Error parseando JSON: " << e.what() << "\n";
        return false;
    }

    // Parse Camera
    if (j.contains("camera")) {
        auto jcam = j["camera"];
        if (j.contains("render")) {
            auto jrender = j["render"];
            if (jrender.contains("resolution")) {
                int w = jrender["resolution"][0];
                int h = jrender["resolution"][1];
                out_scene.camera = core::Camera(w, float(w) / h);
                if (jrender.contains("spp")) {
                    out_scene.camera.samples_per_pixel = jrender["spp"];
                }
                if (jrender.contains("integrator")) {
                    const auto& jint = jrender["integrator"];
                    if (jint.contains("max_depth")) {
                        out_scene.camera.max_depth = jint["max_depth"];
                    }
                    // Integrador seleccionable (SPEC-R00): tipo + params extra
                    // (tmin/tmax de aov-distance, etc.) van al ParamSet genérico.
                    if (jint.contains("type")) {
                        out_scene.integrator_type = jint["type"].get<std::string>();
                    }
                    out_scene.integrator_params = params_from_json(jint);
                }
                // Semilla opcional en el JSON (precedencia: flag CLI > JSON > default).
                if (jrender.contains("seed")) {
                    out_scene.camera.seed = jrender["seed"].get<uint64_t>();
                }
            }
        }

        if (jcam.contains("fov_y")) out_scene.camera.vfov = jcam["fov_y"];
        if (jcam.contains("position")) {
            auto p = jcam["position"];
            out_scene.camera.lookfrom = math::Point3(p[0], p[1], p[2]);
        }
        if (jcam.contains("look_at")) {
            auto p = jcam["look_at"];
            out_scene.camera.lookat = math::Point3(p[0], p[1], p[2]);
        }
        if (jcam.contains("defocus_angle")) out_scene.camera.defocus_angle = jcam["defocus_angle"];
        if (jcam.contains("focus_dist")) out_scene.camera.focus_dist = jcam["focus_dist"];
    }

    // Radiancia de entorno opcional (escenas sin luces explícitas)
    if (j.contains("background")) {
        auto b = j["background"];
        out_scene.camera.background = math::Spectrum(b[0], b[1], b[2]);
    }

    // Parse Objects — vía factories, sin ramificar por tipo concreto (invariante 2).
    if (j.contains("objects")) {
        for (const auto& jobj : j["objects"]) {
            std::shared_ptr<core::Material> mat;

            if (jobj.contains("material")) {
                auto jmat = jobj["material"];
                std::string type = jmat.value("type", "lambertian");
                core::ParamSet ps = params_from_json(jmat);
                mat = core::MaterialFactory::instance().create(type, ps);
                if (!mat) {
                    std::cerr << "Material desconocido: '" << type << "' en " << filename << "\n";
                    return false;
                }
            } else {
                core::ParamSet empty;
                mat = core::MaterialFactory::instance().create("lambertian", empty);
            }

            if (jobj.contains("shape")) {
                auto jshape = jobj["shape"];
                std::string shape_type = jshape.value("type", "");
                core::ParamSet ps = params_from_json(jshape);
                auto shape = core::ShapeFactory::instance().create(shape_type, ps, mat);
                if (!shape) {
                    // Tipo registrado que falló en construir (p. ej. OBJ inexistente)
                    // ya reportó su motivo a stderr; distinguirlo del tipo desconocido.
                    if (core::ShapeFactory::instance().has(shape_type))
                        std::cerr << "No se pudo construir la figura '" << shape_type
                                  << "' en " << filename << " (detalle arriba)\n";
                    else
                        std::cerr << "Figura desconocida: '" << shape_type << "' en " << filename << "\n";
                    return false;
                }
                out_scene.world.add(shape);
                // Toda superficie con material emisivo entra al NEE (incluye esferas
                // emisivas ahora que Sphere implementa sample()/pdf()).
                if (mat->is_emissive()) {
                    out_scene.lights.add(shape);
                }
            }
        }
    }

    return true;
}

} // namespace scene_io
} // namespace rt
