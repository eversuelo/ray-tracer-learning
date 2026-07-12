#include <CLI/CLI.hpp>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <chrono>
#include "core/film.hpp"
#include "math/math.hpp"
#include "core/sphere.hpp"
#include "core/material.hpp"
#include "core/hittable_list.hpp"
#include "core/camera.hpp"
#include "core/scene.hpp"
#include "scene_io/parser.hpp"
#include "io/image_writer.hpp"
#include "backends/cpu/cpu_renderer.hpp"

using namespace rt;

// Backends registrados. Por ahora solo el CPU de referencia; los flags de CLI
// validan contra esta lista (B03/B04 añaden los de Vulkan).
static const std::set<std::string> kBackends = {"cpu"};

int main(int argc, char** argv) {
    CLI::App app{"Rayo — Ray Tracer PBR extensible"};

    bool demo = false;
    std::string output = "out.ppm";
    std::string scene_file = "";

    int spp = 0;
    long long seed = 0;
    int depth = 0;
    int threads = 0; // 0 = auto (hardware_concurrency)
    std::string backend = "cpu";

    auto* render_cmd = app.add_subcommand("render", "Producir una imagen (offline)");
    render_cmd->add_flag("--demo", demo, "Renderizar escena de demostración (esferas)");
    render_cmd->add_option("-o,--output", output, "Archivo de salida (PPM por defecto; .png opcional)")->default_val("out.ppm");
    render_cmd->add_option("scene_file", scene_file, "Archivo de escena (JSON)");
    auto* opt_spp   = render_cmd->add_option("--spp", spp, "Muestras por píxel (precedencia: flag > JSON > default)");
    auto* opt_seed  = render_cmd->add_option("--seed", seed, "Semilla global de RNG (default 7; reproducible)");
    auto* opt_depth = render_cmd->add_option("--depth", depth, "Profundidad máxima de rebotes (flag > JSON > default)");
    render_cmd->add_option("--threads", threads, "Hilos del backend CPU (0 = auto; 1 = determinista single-thread)")->default_val(0);
    render_cmd->add_option("--backend", backend, "Backend de render (por ahora: cpu)")->default_val("cpu");

    auto* validate_cmd = app.add_subcommand("validate", "Validar una escena JSON");
    validate_cmd->add_option("scene_file", scene_file, "Archivo de escena (JSON)")->required();

    auto* info_cmd = app.add_subcommand("info", "Información del sistema");
    bool backends = false;
    info_cmd->add_flag("--backends", backends, "Listar backends disponibles");

    app.require_subcommand(1);
    CLI11_PARSE(app, argc, argv);

    if (info_cmd->parsed()) {
        if (backends) {
            std::cout << "Backends disponibles:\n";
            for (const auto& b : kBackends) std::cout << "- " << b << " (offline)\n";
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
        // Validar backend contra los registrados (invariante: nada de if/else mágico).
        if (kBackends.find(backend) == kBackends.end()) {
            std::cerr << "Backend desconocido: '" << backend << "'. Disponibles:";
            for (const auto& b : kBackends) std::cerr << " " << b;
            std::cerr << "\n";
            return 1;
        }

        core::Scene scene;

        if (demo) {
            // Semilla efectiva para construir la escena demo (flag > default 7).
            uint64_t demo_seed = (opt_seed->count() > 0) ? static_cast<uint64_t>(seed) : 7;
            math::Rng demo_rng(demo_seed);

            auto ground_material = std::make_shared<core::Lambertian>(math::Spectrum(0.5, 0.5, 0.5));
            scene.world.add(std::make_shared<core::Sphere>(math::Point3(0,-1000,0), 1000, ground_material));

            for (int a = -5; a < 5; a++) {
                for (int b = -5; b < 5; b++) {
                    auto choose_mat = math::random_float(demo_rng);
                    math::Point3 center(a + 0.9 * math::random_float(demo_rng), 0.2, b + 0.9 * math::random_float(demo_rng));

                    if ((center - math::Point3(4, 0.2, 0)).length() > 0.9) {
                        std::shared_ptr<core::Material> sphere_material;
                        if (choose_mat < 0.8) {
                            auto albedo = math::Spectrum::random(demo_rng) * math::Spectrum::random(demo_rng);
                            sphere_material = std::make_shared<core::Lambertian>(albedo);
                            scene.world.add(std::make_shared<core::Sphere>(center, 0.2, sphere_material));
                        } else if (choose_mat < 0.95) {
                            auto albedo = math::Spectrum::random(demo_rng, 0.5, 1);
                            auto fuzz = math::random_float(demo_rng, 0, 0.5);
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
            scene.camera.seed = demo_seed;
        } else if (!scene_file.empty()) {
            if (!scene_io::Parser::load_json(scene_file, scene)) {
                return 1;
            }
        } else {
            std::cerr << "Debes proveer una escena JSON o usar --demo.\n";
            return 1;
        }

        // Precedencia flag > JSON/demo > default: el flag solo pisa si se pasó.
        if (opt_spp->count() > 0)   scene.camera.samples_per_pixel = spp;
        if (opt_depth->count() > 0) scene.camera.max_depth = depth;
        if (opt_seed->count() > 0)  scene.camera.seed = static_cast<uint64_t>(seed);

        int height = scene.camera.get_image_height();
        core::Film film(scene.camera.image_width, height);

        std::cout << "Renderizando escena (" << scene.camera.image_width << "x" << height
                  << ", spp=" << scene.camera.samples_per_pixel
                  << ", depth=" << scene.camera.max_depth
                  << ", seed=" << scene.camera.seed
                  << ", backend=" << backend
                  << ", threads=" << (threads > 0 ? std::to_string(threads) : std::string("auto"))
                  << ")...\n";

        // El backend CPU compila la escena (BVH) y renderiza multihilo por tiles.
        backends::cpu::RenderSettings settings;
        settings.width = scene.camera.image_width;
        settings.height = height;
        settings.spp = scene.camera.samples_per_pixel;
        settings.max_depth = scene.camera.max_depth;
        settings.seed = scene.camera.seed;
        settings.num_threads = threads;

        auto t0 = std::chrono::steady_clock::now();
        backends::cpu::CpuRenderer{}.render(scene, settings, film);
        auto t1 = std::chrono::steady_clock::now();
        double secs = std::chrono::duration<double>(t1 - t0).count();
        std::cout << "Render: " << secs << " s\n";

        if (output.ends_with(".png")) {
            io::write_png(film, output);
        } else {
            io::write_ppm(film, output);
        }
        std::cout << "Guardado: " << output << "\n";
    }

    return 0;
}
