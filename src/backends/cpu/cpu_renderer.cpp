#include "backends/cpu/cpu_renderer.hpp"
#include "core/bvh.hpp"
#include "core/integrator.hpp"
#include "core/factory.hpp"
#include "math/math.hpp"

#include <thread>
#include <atomic>
#include <vector>
#include <algorithm>

namespace rt {
namespace backends {
namespace cpu {

namespace {
constexpr int kTile = 16; // lado del tile en píxeles (unidad de reparto de trabajo)
} // namespace

void CpuRenderer::render(const core::Scene& scene, const RenderSettings& settings,
                         core::Film& film, ProgressFn progress) const {
    // Compila la escena a su representación de backend: BVH con punteros sobre
    // las figuras de `world` (ADR-0003). Es un Hittable más: el integrador no
    // se entera de su existencia (invariante 3).
    core::Bvh world_bvh(scene.world.objects);

    // Integrador vía factory (SPEC-R00, invariante 2). El CLI valida el nombre
    // antes de llegar aquí; un nombre no registrado cae al default path-mis.
    core::register_builtin_types();
    auto integrator = core::IntegratorFactory::instance().create(
        settings.integrator, settings.integrator_params);
    if (!integrator) integrator = std::make_shared<core::PathIntegrator>();

    render_tiles(scene.camera, world_bvh, scene.lights, film,
                 settings.spp, settings.max_depth, settings.seed,
                 settings.num_threads, std::move(progress), integrator.get());
}

void CpuRenderer::render_tiles(core::Camera cam, const core::Hittable& world,
                               const core::Hittable& lights, core::Film& film,
                               int spp, int max_depth, uint64_t seed,
                               int num_threads, ProgressFn progress,
                               const core::Integrator* integrator) const {
    cam.prepare(); // precomputa la base; tras esto get_ray() es const/thread-safe

    const int width = film.width();
    const int height = film.height();
    const math::Spectrum background = cam.background;

    // Lista de tiles (tx,ty) en un orden fijo — el reparto entre hilos NO afecta
    // el resultado (cada píxel tiene su propio stream de RNG).
    const int tiles_x = (width + kTile - 1) / kTile;
    const int tiles_y = (height + kTile - 1) / kTile;
    const int total_tiles = tiles_x * tiles_y;

    int nthreads = num_threads;
    if (nthreads <= 0) {
        nthreads = static_cast<int>(std::thread::hardware_concurrency());
        if (nthreads <= 0) nthreads = 1;
    }
    nthreads = std::min(nthreads, std::max(1, total_tiles));

    std::atomic<int> next_tile{0};
    std::atomic<int> done_tiles{0};

    // Sin estado mutable: compartible entre hilos. nullptr ⇒ default histórico.
    const core::PathIntegrator default_integrator;
    const core::Integrator& integ = integrator ? *integrator : default_integrator;

    auto worker = [&]() {
        for (;;) {
            const int t = next_tile.fetch_add(1, std::memory_order_relaxed);
            if (t >= total_tiles) break;

            const int tx = t % tiles_x;
            const int ty = t / tiles_x;
            const int x0 = tx * kTile;
            const int y0 = ty * kTile;
            const int x1 = std::min(x0 + kTile, width);
            const int y1 = std::min(y0 + kTile, height);

            for (int j = y0; j < y1; ++j) {
                for (int i = x0; i < x1; ++i) {
                    // Semilla por píxel = f(seed, x, y). MISMA fórmula que el
                    // pre-refactor (pixel_index = y·width + x) ⇒ render idéntico
                    // byte-a-byte con 1 o N hilos y frente al código antiguo.
                    const uint64_t pixel_index =
                        static_cast<uint64_t>(j) * static_cast<uint64_t>(width) + i;
                    math::Rng rng(seed, pixel_index);

                    math::Spectrum pixel_color(0, 0, 0);
                    for (int s = 0; s < spp; ++s) {
                        math::Ray r = cam.get_ray(i, j, rng);
                        pixel_color += integ.Li(r, max_depth, world, lights, background, rng);
                    }
                    film.add_sample(i, j, pixel_color / static_cast<float>(spp));
                }
            }

            if (progress) {
                const int d = done_tiles.fetch_add(1, std::memory_order_relaxed) + 1;
                progress(static_cast<float>(d) / static_cast<float>(total_tiles));
            }
        }
    };

    if (nthreads == 1) {
        worker(); // ruta single-thread (sin overhead de creación de hilos)
        return;
    }

    std::vector<std::thread> pool;
    pool.reserve(nthreads);
    for (int k = 0; k < nthreads; ++k) pool.emplace_back(worker);
    for (auto& th : pool) th.join();
}

} // namespace cpu
} // namespace backends
} // namespace rt
