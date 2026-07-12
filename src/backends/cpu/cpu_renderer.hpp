#pragma once
#include "core/scene.hpp"
#include "core/film.hpp"
#include "core/hittable.hpp"
#include "core/camera.hpp"
#include "core/integrator.hpp"
#include "core/paramset.hpp"
#include <cstdint>
#include <functional>
#include <string>

namespace rt {
namespace backends {
namespace cpu {

// Configuración de un render offline (puerto OfflineRenderer, docs/02).
// width/height se derivan de la escena; el resto puede venir de flags CLI.
struct RenderSettings {
    int width = 0;
    int height = 0;
    int spp = 16;
    int max_depth = 10;
    uint64_t seed = 7;
    int num_threads = 0; // 0 ⇒ std::thread::hardware_concurrency()

    // Integrador por nombre (IntegratorFactory, SPEC-R00) + sus parámetros.
    std::string integrator = "path-mis";
    core::ParamSet integrator_params;
};

// Callback de progreso opcional: recibe la fracción [0,1] de tiles terminados.
using ProgressFn = std::function<void(float)>;

// Backend CPU de referencia (SPEC-B02, invariante 4). Compila la Scene a un
// BVH con punteros (ADR-0003) y renderiza multihilo por tiles. El determinismo
// es INDEPENDIENTE del número de hilos: la semilla por píxel es f(seed,x,y) y
// cada tile escribe en su propia región del Film, sin estado mutable compartido.
class CpuRenderer {
public:
    // Puerto de alto nivel: compila world→BVH y renderiza `scene` en `film`.
    void render(const core::Scene& scene, const RenderSettings& settings,
                core::Film& film, ProgressFn progress = {}) const;

    // Entrada de bajo nivel (tests): world/lights ya construidos. `world` puede
    // ser Bvh o HittableList; la equivalencia se apoya en que ambos devuelven
    // el mismo hit más cercano. `cam` se copia y se prepara internamente.
    // `integrator == nullptr` ⇒ PathIntegrator (default histórico; los tests
    // pre-R00 no cambian).
    void render_tiles(core::Camera cam, const core::Hittable& world,
                      const core::Hittable& lights, core::Film& film,
                      int spp, int max_depth, uint64_t seed,
                      int num_threads, ProgressFn progress = {},
                      const core::Integrator* integrator = nullptr) const;
};

} // namespace cpu
} // namespace backends
} // namespace rt
