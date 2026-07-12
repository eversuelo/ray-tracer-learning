#include "scene_io/parser.hpp"
#include "scene_io/json.hpp"
#include "core/sphere.hpp"
#include "core/quad.hpp"
#include "core/material.hpp"
#include <fstream>
#include <iostream>

using json = nlohmann::json;

namespace rt {
namespace scene_io {

bool Parser::load_json(const std::string& filename, core::Scene& out_scene) {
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
                if (jrender.contains("integrator") && jrender["integrator"].contains("max_depth")) {
                    out_scene.camera.max_depth = jrender["integrator"]["max_depth"];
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

    // Parse Objects
    if (j.contains("objects")) {
        for (const auto& jobj : j["objects"]) {
            std::shared_ptr<core::Material> mat;
            bool is_emissive = false;

            if (jobj.contains("material")) {
                auto jmat = jobj["material"];
                std::string type = jmat.value("type", "lambertian");
                if (type == "lambertian" || type == "principled") {
                    math::Spectrum albedo(0.5,0.5,0.5);
                    if (jmat.contains("albedo")) albedo = math::Spectrum(jmat["albedo"][0], jmat["albedo"][1], jmat["albedo"][2]);
                    if (jmat.contains("base_color")) albedo = math::Spectrum(jmat["base_color"][0], jmat["base_color"][1], jmat["base_color"][2]);
                    mat = std::make_shared<core::Lambertian>(albedo);
                } else if (type == "metal") {
                    math::Spectrum albedo(1,1,1);
                    float fuzz = 0;
                    if (jmat.contains("albedo")) albedo = math::Spectrum(jmat["albedo"][0], jmat["albedo"][1], jmat["albedo"][2]);
                    if (jmat.contains("fuzz")) fuzz = jmat["fuzz"];
                    mat = std::make_shared<core::Metal>(albedo, fuzz);
                } else if (type == "dielectric") {
                    float ir = jmat.value("ior", 1.5f);
                    mat = std::make_shared<core::Dielectric>(ir);
                } else if (type == "diffuse_light" || type == "emissive") {
                    math::Spectrum emit(1,1,1);
                    if (jmat.contains("emit")) emit = math::Spectrum(jmat["emit"][0], jmat["emit"][1], jmat["emit"][2]);
                    if (jmat.contains("radiance")) emit = math::Spectrum(jmat["radiance"][0], jmat["radiance"][1], jmat["radiance"][2]);
                    mat = std::make_shared<core::DiffuseLight>(emit);
                    is_emissive = true;
                }
            } else {
                mat = std::make_shared<core::Lambertian>(math::Spectrum(0.5,0.5,0.5));
            }

            if (jobj.contains("shape")) {
                auto jshape = jobj["shape"];
                std::string shape_type = jshape.value("type", "");
                std::shared_ptr<core::Hittable> shape;

                if (shape_type == "sphere") {
                    auto c = jshape["center"];
                    math::Point3 center(c[0], c[1], c[2]);
                    float radius = jshape.value("radius", 1.0f);
                    shape = std::make_shared<core::Sphere>(center, radius, mat);
                } else if (shape_type == "quad") {
                    auto q = jshape["Q"];
                    auto u = jshape["u"];
                    auto v = jshape["v"];
                    math::Point3 Q(q[0], q[1], q[2]);
                    math::Vec3 U(u[0], u[1], u[2]);
                    math::Vec3 V(v[0], v[1], v[2]);
                    shape = std::make_shared<core::Quad>(Q, U, V, mat);
                }

                if (shape) {
                    out_scene.world.add(shape);
                    if (is_emissive) {
                        out_scene.lights.add(shape);
                    }
                }
            }
        }
    }

    return true;
}

} // namespace scene_io
} // namespace rt
