# 02 — Arquitectura extensible

Diseño en una frase: **un dominio PBR puro con backends que compilan la escena a su propia
representación**, una CLI declarativa encima y una capa física opt-in. Es puertos-y-adaptadores
aplicado a render: el "core" es tu dominio, los backends son adapters de salida, la CLI y el parser
son adapters de entrada.

## Vista de módulos

```mermaid
flowchart LR
    CLI[cli · binario rayo] --> IO[scene_io · parser + validación + loaders]
    IO --> CORE[core · Scene, Shapes, Materials,\nIntegrators, Cameras, Samplers, Film]
    CLI --> REG[backend registry]
    REG --> CPU[backends/cpu\nOfflineRenderer]
    REG --> VKC[backends/vk_compute\nOfflineRenderer]
    REG --> VKR[backends/vk_rt\nInteractiveRenderer]
    CPU --> CORE
    VKC --> VKCOM[backends/vk_common]
    VKR --> VKCOM
    VKC -. compila escena .-> CORE
    VKR -. compila escena .-> CORE
    PHY[physics · cámara física,\nexposición, motion, rigs] --> CORE
    CORE --> MATH[math · header-only]
```

## Regla de dependencias (la única regla sagrada)

```
math  ←  core  ←  { scene_io, physics, backends/* }  ←  cli
```

- `core` solo conoce `math` y std. **Nada** de Vulkan, GLFW, JSON, stb dentro de `core`.
- Los backends conocen `core`; `core` no conoce ningún backend.
- `cli` es el único que conoce a todos (composición/wiring, como un `main` de Clean Architecture).
- `physics` traduce parámetros físicos → parámetros de render de `core`; es opcional en runtime.

## Responsabilidades por módulo

| Módulo | Responsabilidad | No hace |
|---|---|---|
| `math` | Vec/Point/Normal, Mat4, Ray, Aabb, Interval, sampling geométrico básico | I/O, alocación dinámica |
| `core` | Modelo de dominio: `Scene`, `Shape`, `Material/BSDF`, `Light`, `Integrator`, `Camera`, `Sampler`, `Film`; factories | Parsear archivos, hablar con GPU, abrir ventanas |
| `scene_io` | JSON → `Scene` validada; carga de mallas (OBJ/glTF) | Lógica de render |
| `backends/cpu` | `OfflineRenderer` multihilo; BVH con punteros; referencia de corrección | UI |
| `backends/vk_common` | Device, VMA, colas, upload helpers, compilación SPIR-V en build | Lógica de escena |
| `backends/vk_compute` | Compila `Scene` → buffers planos (SSBO) + BVH lineal; megakernel de path tracing; readback | Presentación |
| `backends/vk_rt` | Compila `Scene` → BLAS/TLAS; loop interactivo, swapchain, input, ImGui, acumulación | Escritura de archivos de imagen (delega en `core::Film`) |
| `physics` | Cámara física, exposición/EV, motion blur (tiempo), rigs (VehicleRig) | Duplicar el modelo de escena |
| `cli` | Subcomandos, wiring de factories, precedencia de configuración | Lógica de dominio |

## Interfaces clave (contratos estables)

```cpp
// core/shape.hpp — toda geometría implementa esto (ADR-0006)
struct HitRecord {
    float     t;
    Point3    p;
    Normal3   n;            // geométrica; shading normal aparte cuando haya mallas suaves
    Vec2      uv;
    bool      front_face;
    const Material* material;
};

class Shape {
public:
    virtual ~Shape() = default;
    virtual bool intersect(const Ray& r, Interval t_range, HitRecord& out) const = 0;
    virtual bool intersect_p(const Ray& r, Interval t_range) const;   // shadow rays (default: intersect)
    virtual Aabb bounds() const = 0;
    // Desde M2 (NEE): muestreo de área para luces
    virtual ShapeSample sample(const Point3& ref, Sampler& s) const;
    virtual float pdf(const Point3& ref, const Vec3& wi) const;
};
```

```cpp
// core/material.hpp — descriptor + evaluación (ADR-0007)
class Material {
public:
    virtual ~Material() = default;
    virtual BsdfSample sample (const HitRecord&, const Vec3& wo, Sampler&) const = 0; // dir + f + pdf
    virtual Spectrum   eval   (const HitRecord&, const Vec3& wo, const Vec3& wi) const = 0;
    virtual float      pdf    (const HitRecord&, const Vec3& wo, const Vec3& wi) const = 0;
    virtual Spectrum   emitted(const HitRecord&) const { return {}; }
};
// Spectrum == RGB float lineal por ahora (espectral = ADR futuro).
```

```cpp
// core/integrator.hpp (ADR-0008)
class Integrator {
public:
    virtual ~Integrator() = default;
    virtual Spectrum Li(Ray ray, const Scene&, Sampler&) const = 0;  // iterativo por dentro
};
```

```cpp
// core/camera.hpp — la cámara solo genera rayos
struct CameraSample { Vec2 film_uv; Vec2 lens_uv; float time; };  // time habilita motion blur (M7)
class Camera {
public:
    virtual ~Camera() = default;
    virtual Ray generate_ray(const CameraSample&) const = 0;
};
```

```cpp
// core/render_ports.hpp — los DOS puertos de salida (ADR-0003)
struct RenderSettings { int width, height, spp; uint64_t seed; /* overrides */ };

class OfflineRenderer {          // "foto"
public:
    virtual ~OfflineRenderer() = default;
    virtual RenderResult render(const Scene&, const RenderSettings&, ProgressFn = {}) = 0;
};

class InteractiveRenderer {      // "sesión": el backend posee el loop
public:
    virtual ~InteractiveRenderer() = default;
    virtual int run(const Scene&, const ViewSettings&) = 0;
};
```

Cada backend se registra: `BackendRegistry::add("cpu", …)`, `"vk-compute"`, `"vk-rt"`. La CLI resuelve
por nombre; `rayo info --backends` lista lo disponible en la máquina (consultando soporte real de Vulkan/RT).

## Flujo de datos

```
scene.json ──validate(schema)──▶ scene_io ──▶ Scene (dominio, agnóstica)
                                                │
                              ┌─────────────────┼──────────────────────┐
                              ▼                 ▼                      ▼
                        cpu::compile      vkc::compile           vkrt::compile
                        (BVH punteros)    (SSBOs + BVH lineal)   (BLAS/TLAS + instancias)
                              │                 │                      │
                        integrate CPU     dispatch compute        loop: trace + present
                              │                 │                      │
                              ▼                 ▼                      ▼
                          Film HDR  ──tonemap+sRGB──▶  PNG        swapchain (+ImGui)
```

El paso **compile** es la clave de la extensibilidad multi-backend: la escena se define una vez;
cada backend decide cómo materializarla. Añadir un backend nuevo (p. ej. CUDA/OptiX algún día) no
toca `core` ni `scene_io`.

## Puntos de extensión

| Quiero añadir… | Toco | No toco |
|---|---|---|
| **Figura** (ej. triángulo, disco, toro) | `core/shapes/x.cpp` + registro en factory + `scene.schema.json` + tests + golden + (F5+) intersector GLSL espejo + test de paridad | parser genérico, CLI, otros shapes |
| **Material/BSDF** | `core/materials/` + factory + schema + tests (reciprocidad, white furnace) + golden + (F5+) eval/sample GLSL | integradores |
| **Integrador** | `core/integrators/` + factory + schema (`render.integrator.type`) | shapes, materiales |
| **Cámara** | `core/cameras/` + factory + schema | backends |
| **Backend** | `backends/nuevo/` implementando un puerto + registro | `core`, `scene_io` |
| **Parámetro físico** | `physics/` (mapeo físico→render) + schema bloque `physics` | `core` (recibe valores ya en unidades de render) |

## Formato de escena (resumen; detalle en ADR-0005)

```json
{
  "version": 1,
  "camera": { "type": "pinhole", "position": [0,1,3], "look_at": [0,0.5,0], "fov_y": 45 },
  "objects": [
    { "shape": { "type": "sphere", "center": [0,0.5,0], "radius": 0.5 },
      "material": { "type": "principled", "base_color": [0.7,0.3,0.3], "roughness": 0.4, "metallic": 0.0 } },
    { "shape": { "type": "plane", "point": [0,0,0], "normal": [0,1,0] },
      "material": { "type": "lambertian", "albedo": [0.5,0.5,0.5] } }
  ],
  "lights": [ { "type": "quad_emitter", "corner": [-0.5,1.99,-0.5], "u": [1,0,0], "v": [0,0,1],
                "radiance": [15,15,15] } ],
  "render": { "integrator": { "type": "path", "max_depth": 8 }, "spp": 64, "resolution": [800,450] },
  "physics": { "enabled": false }
}
```

## Paridad CPU/GPU y duplicación controlada

Hasta que exista un lenguaje único (Slang, candidato a ADR futuro), la lógica de intersección y BSDF
existe **dos veces**: C++ y GLSL. Mitigación deliberada:

1. Mismos nombres de funciones y constantes; constantes compartidas por header generado en build.
2. El CPU es la referencia (invariante 4): `tests/parity` renderiza escenas golden en ambos y exige
   FLIP medio bajo umbral (ADR-0012).
3. Cambios a una BSDF exigen tocar ambos lados en el mismo PR o el test de paridad falla.

## Errores, logging y hilos

- Parsing/entrada de usuario: errores como valores (`Result<T>`-style) con ruta JSON y sugerencia.
- Bugs internos: `assert`/abort con contexto en debug; nunca "continuar corrupto".
- Logging: niveles `info/warn/error` + `--verbose`; los backends GPU vuelcan validation layers al log.
- Concurrencia CPU: render por tiles, un `Sampler` con stream propio por píxel (semilla = f(seed, x, y)),
  cero estado mutable compartido durante el trazado; el `Film` acumula por tile.
