#include <CLI/CLI.hpp>
#include <iostream>
#include <memory>
#include "core/film.hpp"
#include "math/math.hpp"
#include "core/sphere.hpp"
#include "core/hittable_list.hpp"
#include "core/camera.hpp"
#include "core/scene.hpp"
#include "scene_io/parser.hpp"

using namespace rt;

int main(int argc, char** argv) {
    CLI::App app{"Rayo — Ray Tracer PBR extensible"};

    bool demo = false;
    std::string output = "out.ppm";
    std::string scene_file = "";

    auto* render_cmd = app.add_subcommand("render", "Producir una imagen (offline)");
    render_cmd->add_flag("--demo", demo, "Renderizar escena de demostración (esferas)");
    render_cmd->add_option("-o,--output", output, "Archivo de salida (PPM por defecto; .png opcional)")->default_val("out.ppm");
    render_cmd->add_option("scene_file", scene_file, "Archivo de escena (JSON)");

    auto* validate_cmd = app.add_subcommand("validate", "Validar una escena JSON");
    validate_cmd->add_option("scene_file", scene_file, "Archivo de escena (JSON)")->required();

    auto* info_cmd = app.add_subcommand("info", "Información del sistema");
    bool backends = false;
    info_cmd->add_flag("--backends", backends, "Listar backends disponibles");

    app.require_subcommand(1);
    CLI11_PARSE(app, argc, argv);

    if (info_cmd->parsed()) {
        if (backends) {
            std::cout << "Backends disponibles:\n- cpu (offline)\n";
        }
        return 0;
    }

    if (validate_cmd->parsed()) {
        core::Scene scene;
        if (scene_io::Parser::load_json(scene_file, scene)) {
            std::cout << "Escena válida: " << scene_file << "\n";
            return 0;
        } else {
            return 1;
        }
    }

    if (render_cmd->parsed()) {
        core::Scene scene;
        
        if (demo) {
            auto ground_material = std::make_shared<core::Lambertian>(math::Spectrum(0.5, 0.5, 0.5));
            scene.world.add(std::make_shared<core::Sphere>(math::Point3(0,-1000,0), 1000, ground_material));

            for (int a = -5; a < 5; a++) {
                for (int b = -5; b < 5; b++) {
                    auto choose_mat = math::random_float();
                    math::Point3 center(a + 0.9 * math::random_float(), 0.2, b + 0.9 * math::random_float());

                    if ((center - math::Point3(4, 0.2, 0)).length() > 0.9) {
                        std::shared_ptr<core::Material> sphere_material;
                        if (choose_mat < 0.8) {
                            auto albedo = math::Spectrum::random() * math::Spectrum::random();
                            sphere_material = std::make_shared<core::Lambertian>(albedo);
                            scene.world.add(std::make_shared<core::Sphere>(center, 0.2, sphere_material));
                        } else if (choose_mat < 0.95) {
                            auto albedo = math::Spectrum::random(0.5, 1);
                            auto fuzz = math::random_float(0, 0.5);
                            sphere_material = std::make_shared<core::Metal>(albedo, fuzz);
                            scene.world.add(std::make_shared<core::Sphere>(center, 0.2, sphere_material));
                        } else {
                            sphere_material = std::make_shared<core::Dielectric>(1.5);
                            scene.world.add(std::make_shared<core::Sphere>(center, 0.2, sphere_material));
                        }
                    }
                }
            }

            auto material1 = std::make_shared<core::Dielectric>(1.5);
            scene.world.add(std::make_shared<core::Sphere>(math::Point3(0, 1, 0), 1.0, material1));
            auto material2 = std::make_shared<core::Lambertian>(math::Spectrum(0.4, 0.2, 0.1));
            scene.world.add(std::make_shared<core::Sphere>(math::Point3(-4, 1, 0), 1.0, material2));
            auto material3 = std::make_shared<core::Metal>(math::Spectrum(0.7, 0.6, 0.5), 0.0);
            scene.world.add(std::make_shared<core::Sphere>(math::Point3(4, 1, 0), 1.0, material3));

            scene.camera = core::Camera(600, 16.0f / 9.0f);
            scene.camera.samples_per_pixel = 50; 
            scene.camera.max_depth = 20;
            scene.camera.vfov = 20;
            scene.camera.lookfrom = math::Point3(13, 2, 3);
            scene.camera.lookat = math::Point3(0, 0, 0);
            scene.camera.vup = math::Vec3(0, 1, 0);
            scene.camera.defocus_angle = 0.6;
            scene.camera.focus_dist = 10.0;
        } else if (!scene_file.empty()) {
            if (!scene_io::Parser::load_json(scene_file, scene)) {
                return 1;
            }
        } else {
            std::cerr << "Debes proveer una escena JSON o usar --demo.\n";
            return 1;
        }

        int height = scene.camera.get_image_height();
        core::Film film(scene.camera.image_width, height);

        std::cout << "Renderizando escena (" << scene.camera.image_width << "x" << height << ")...\n";
        scene.camera.render(scene.world, scene.lights, film);

        if (output.ends_with(".png")) {
            film.write_png(output);
        } else {
            film.write_ppm(output);
        }
        std::cout << "Guardado: " << output << "\n";
    }

    return 0;
}
