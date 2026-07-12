# CLAUDE.md — Proyecto "Rayo": Ray Tracer PBR extensible (CPU + GPU/Vulkan)

> Este archivo es el contexto persistente para Claude Code. Léelo completo antes de tocar código.
> Las decisiones de fondo viven en `docs/adr/`. La arquitectura detallada en `docs/02-arquitectura.md`.

## Qué es este proyecto

Ray tracer basado en **Physically Based Rendering** con tres backends sobre un mismo núcleo de dominio:

1. **Offline CPU** ("foto"): path tracer multihilo de referencia. Es la **fuente de verdad**.
2. **Offline GPU** ("foto"): path tracer en compute shaders (Vulkan 1.3).
3. **Tiempo real GPU** (interactivo): Vulkan con ray queries sobre BLAS/TLAS, ventana con acumulación progresiva.

Frontend: una **CLI** (`rayo`) que carga escenas declarativas (JSON validado por schema) y decide entre
producir una imagen (`rayo render`) o abrir una sesión interactiva (`rayo view`).

Es un proyecto **educativo de nivel licenciatura** con arquitectura seria: se prioriza corrección física,
claridad y extensibilidad sobre rendimiento extremo. Referencia teórica principal: https://www.pbr-book.org/ (PBRT 4ª ed.).

## No-objetivos (por ahora)

- No es motor de juego, ni editor con GUI, ni herramienta de producción.
- Sin animación esquelética, sin física de cuerpos rígidos, sin audio, sin render distribuido/multi-GPU.
- Render espectral, volúmenes y denoising avanzado (SVGF/OIDN): fuera de alcance inicial (candidatos a ADR futuro).

## Stack

- **C++20**, CMake ≥ 3.26 + presets, Ninja. Dependencias vía `FetchContent`.
- Tests: **Catch2 v3**. Sanitizers (ASan/UBSan) activos en preset `debug`.
- GPU: **Vulkan 1.3** + volk + VMA + vk-bootstrap + GLFW + Dear ImGui. Shaders GLSL → SPIR-V (`glslc`).
- Imágenes: HDR interno `float` RGB lineal; salida PNG con `stb_image_write` (sRGB al final).
- Mallas: tinyobjloader (OBJ) en F4; cgltf (glTF) después.
- CLI: CLI11. Comparación de imágenes: FLIP (NVIDIA) o SSIM propio.

## Mapa del repo (objetivo)

```
rayo/
├── CLAUDE.md
├── CMakeLists.txt / CMakePresets.json
├── docs/
│   ├── adr/                      # ADR-0000..0012 (decisiones vigentes)
│   ├── 01-learning-path.md
│   ├── 02-arquitectura.md
│   ├── 03-instrucciones-proyecto.md
│   └── 04-bibliografia.md
├── schemas/scene.schema.json     # versionado (ADR-0005)
├── scenes/                       # three-spheres.json, cornell.json, car-cam.json...
├── shaders/                      # GLSL → SPIR-V (compilados a build/)
├── src/
│   ├── math/                     # rt::math header-only (ADR-0009)
│   ├── core/                     # dominio: scene, shapes, materials, integrators,
│   │                             # samplers, cameras, film, lights (sin I/O, sin GPU)
│   ├── scene_io/                 # parser JSON + validación + loaders de mallas
│   ├── backends/
│   │   ├── cpu/                  # offline CPU (referencia)
│   │   ├── vk_common/            # contexto Vulkan compartido (device, VMA, upload)
│   │   ├── vk_compute/           # offline GPU (megakernel compute)
│   │   └── vk_rt/                # tiempo real (ray query + swapchain + ImGui)
│   ├── physics/                  # capa opt-in: cámara física, exposición, motion, rigs (ADR-0010)
│   └── cli/                      # binario `rayo`
├── tests/
│   ├── unit/                     # math, intersecciones, samplers, parsing, BSDF
│   ├── golden/                   # imágenes de referencia + comparador
│   └── parity/                   # CPU vs GPU (misma escena, tolerancia FLIP)
└── tools/                        # scripts: regenerar goldens, bench
```

## Invariantes de arquitectura — NO romper

1. `src/core` no incluye headers de Vulkan, GLFW, stb, JSON ni de ningún backend. Solo `src/math` y std.
2. Toda figura, material, integrador, cámara y backend se registra en su **factory**. El parser de escenas
   nunca hace `if/else` por tipo concreto (ADR-0006, 0007, 0008).
3. La `Scene` de dominio es agnóstica al backend; cada backend la **compila** a su representación
   (punteros+BVH en CPU, buffers planos en vk_compute, BLAS/TLAS en vk_rt) (ADR-0003).
4. El backend **CPU es la referencia**: todo backend GPU debe pasar `tests/parity` (FLIP medio bajo umbral).
5. Todo RNG recibe **semilla explícita**. Mismo `(escena, semilla, spp)` ⇒ imagen reproducible en CPU.
6. Unidades: **metros, radianes, radiancia lineal**. Nada de gamma dentro del pipeline; sRGB solo al
   escribir PNG o presentar al swapchain.
7. Convenciones: sistema **mano derecha, +Y arriba, cámara mira −Z**, matrices column-major.
   El backend Vulkan absorbe las diferencias (Y-flip, depth [0,1]) — nunca el core (ADR-0009).
8. Cambiar una decisión de `docs/adr/` requiere un ADR nuevo que la reemplace (estado *Superseded*).

## Flujo de trabajo esperado (para Claude)

- Antes de implementar algo que toque interfaces públicas: leer ADRs relevantes y `docs/02-arquitectura.md`.
- **TDD donde rinde**: math, intersecciones, samplers, parsing y BSDFs (tests de reciprocidad y
  *white furnace*, ver ADR-0012) se escriben con test primero.
- Checklist al añadir figura/material/integrador nuevo:
  implementación + registro en factory + entrada en `scene.schema.json` + tests unitarios +
  escena de ejemplo + golden image + (desde F5) intersector/BSDF espejo en GLSL con test de paridad.
- Si una decisión afecta a >1 módulo, es difícil de revertir o implica un trade-off no obvio y no está
  cubierta por un ADR: **proponer ADR** con la plantilla `docs/adr/0000` antes de codificar.
- No optimizar sin medir. Perf va después de corrección (goldens primero, luego bench).
- Preguntar al usuario solo ante ambigüedad de producto (alcance, UX de CLI). Lo técnico se decide con
  criterio y se documenta.

## Estado actual / fase

> Actualizar esta sección conforme avance el proyecto.

- **Réplica "objective" (SPEC-R00..R05, ADR-0020)**: integradores seleccionables vía
  `IntegratorFactory` (`--integrator` / JSON `render.integrator.type`; precedencia
  flag > JSON > default `path-mis`; alias `path`). Registrados: `path-mis`,
  `direct-hemisphere|sphere|cosine` (1 rebote, didácticos), `direct-area`
  (`Hittable::sample_area`, pdf_ω = d²/(A·cosθ_luz), solo Sphere), `aov-distance`
  (tmin/tmax en JSON; salida con gamma sRGB del pipeline normal), `aov-normal`.
  Luz puntual delta `point_light` (`core/point_light.hpp`): NEE sin MIS,
  f·cosθ·I/d²; `ShapeSample` con `is_delta`/`intensity`/`select_pdf`. `ParamSet`
  extraído a `core/paramset.hpp`. Corpus byte-idéntico verificado tras el refactor
  (cornell-canonica --spp 8 --threads 1 ⇒ md5 dc7ae85d8e4dd0bdd6d653572f564170).
  Escenas réplica en `scenes/replica/`; renders en `renders/replica/`. Material
  `conductor_complex` (ADR-0021, `core/conductor_complex.hpp`): microfacetas
  Beckmann + Smith G1 racional + Fresnel conductor exacto η/κ por canal RGB,
  muestreo de importancia de D (params `eta`/`kappa`/`alpha`; defaults oro del
  curso, α=0.3) — distinto de SPEC-M02 (GGX/VNDF, pendiente). Tests en
  `tests/unit/test_direct_integrators.cpp` y `tests/unit/test_conductor.cpp`.
- **Fase actual: F4 (mallas) — mallas trianguladas + loader OBJ (ADR-0019, SPEC-M01).**
  `core/triangle.hpp` (`TriangleMesh` con buffers compartidos + `Triangle` Möller–Trumbore,
  normal de shading baricéntrica); loader OBJ propio en `scene_io/obj_loader.{hpp,cpp}` (v/vn/f,
  abanico, normales por área si faltan; transform `scale→rotate_y→translate` horneada). Shape
  `"mesh"` registrada desde scene_io (`register_scene_io_types`); `ParamSet` acepta strings
  (`path`). Material emisivo en mesh = error (sin muestreo de área de triángulos). Cada malla se
  compila a su propio `Bvh` anidado en el BVH del mundo. Assets: `tools/gen-shaderball.py` (~21k
  tris) y `tools/gen-cyclorama.py` → `scenes/assets/`; escena `m01-shaderball-smoke.json` (13.6 s
  @ 800×450/128spp vs 21.7 s de cornell-canonica a igual spp/píxeles). Tests en
  `tests/unit/test_triangle.cpp`.
- **F4 (estructural) — BVH + backend CPU multihilo (ADR-0018, SPEC-B02).**
  Path tracer iterativo con NEE + MIS de dos muestras (power heuristic), emisión unidireccional y RR
  sobre throughput; tests de furnace/reciprocidad/Jacobiano en `tests/unit/test_integrator.cpp`.
  Deuda de núcleo pagada antes en ADR-0017/SPEC-B01. (Las mallas OBJ de F4 quedan para SPEC-M01.)
- **Aceleración + backend (ADR-0018)**: BVH en `core/bvh.hpp` (split por mediana, recorrido
  iterativo, `Hittable` composite) sobre `math::Aabb` (slabs + pad). El integrador se extrajo a
  `core/integrator.hpp` (`PathIntegrator`); `Camera` solo genera rayos. Backend CPU formal en
  `src/backends/cpu/` (`OfflineRenderer` multihilo por tiles). CLI: `--threads N` (0=auto).
  **Benchmark E06** (`campo-esferas`, 800×450 @ 100 spp): baseline lineal 142.99 s → BVH 1-hilo
  14.04 s (10.2×) → BVH+MT 20 hilos ~4.3 s (~33×). Tests de BVH/Aabb en `tests/unit/test_bvh.cpp`.
- **Reproducibilidad**: RNG determinista `math::Rng` (PCG32), una semilla por píxel
  (`seed, pixel_index`); mismo `(escena, seed, spp)` ⇒ PPM idéntico **e independiente del nº de
  hilos** (1 hilo == N hilos byte a byte; verificado en cornell/E01/E06). Semilla por CLI `--seed`
  (default 7) > JSON `render.seed` > default. Factories del parser (`core/factory.hpp`, sin
  `if/else`). Escritura de imágenes en `src/io/` (stb fuera de core). Esferas emisivas muestreables
  en NEE (`Sphere::sample/pdf`); radio negativo permitido.
- **Ad-hoc (2026-07-12)**: conversor `tools/gltf2obj.py` (glTF 2.0/GLB → OBJ, Python puro; los GLB
  con Draco requieren descomprimir antes con `npx @gltf-transform/cli copy in.glb out.glb`);
  escena `scenes/carrito-studio.json` (malla externa 141k tris sobre ciclorama, 2 luces quad) →
  `renders/carrito-studio.png`. `scenes/assets/external/` está en .gitignore (assets derivados).
  CLI: `rayo scenes` (lista escenas), `-o` default `renders/<escena>.png`, progreso %/ETA en stderr.
- **Texturas de imagen (ad-hoc 2026-07-12)**: `core/texture.hpp` (`Texture`/`SolidColor`/
  `ImageTexture` RGB8 sRGB→lineal con LUT, bilineal, wrap repeat, flip v OBJ); `Material::eval`
  ahora recibe `HitRecord` (materiales texturizados evalúan en `rec.uv`; corpus verificado
  byte-idéntico tras el cambio); `TriangleMesh.uvs` + interpolación baricéntrica en `Triangle`;
  loader OBJ parsea `vt`/`v/vt/vn` y separa vértices por par (posición, uv) en los seams del
  atlas conservando el suavizado por posición; material
  `"textured"` (`texture` = ruta PPM P6, `tint` opcional) registrado desde scene_io con lector
  PPM propio (sin stb_image; convertir texturas con ffmpeg/PIL). Escenas: `carrito-church.json`
  (escaneo fotogramétrico 2.47M tris con textura 8192², carro sobre el terreno),
  `qilin-studio.json`, `carrito-showroom.json` (split geométrico vidrio/ruedas/carrocería vía
  `tools/obj-split-components.py` y clasificador de canopy; `tools/gltf-bake-split.py` para
  clusters de color por textura).
- Salida por defecto: `renders/<escena>.png` si no se pasa `-o` (PPM si `-o` termina en `.ppm`). Temas de repaso: `docs/05-temas-de-estudio.md`.
- Deuda conocida: `Metal fuzz>0` tratado como delta (pdf 0 heredada); el binario no valida contra
  `schemas/scene.schema.json` (schema = documentación fiel, sincronizado en ADR-0017); BVH sin SAH
  ni `intersect_p` dedicado para shadow rays (ADR-0018).
- **Nota de entorno**: si no hay cmake/ninja (p. ej. esta máquina), build manual:
  `g++ -std=c++20 -O3 -DNDEBUG -Isrc -pthread -o build/rayo src/cli/main.cpp src/scene_io/parser.cpp src/scene_io/obj_loader.cpp src/core/film.cpp src/io/image_writer.cpp src/backends/cpu/cpu_renderer.cpp`
  (por eso `src/CLI/CLI.hpp` y `src/scene_io/json.hpp` están vendorados — no borrarlos).
- Roadmap F0→F7 y su mapeo al learning path: ver `docs/03-instrucciones-proyecto.md`.

## Comandos

```bash
cmake --preset debug && cmake --build --preset debug
ctest --preset debug --output-on-failure

# Foto (offline)
./build/debug/rayo render scenes/three-spheres.json -o out.png --backend cpu --spp 64 --seed 7

# Interactivo (tiempo real)
./build/debug/rayo view scenes/cornell.json --backend vk-rt

# Utilidades
./build/debug/rayo validate scenes/cornell.json
./build/debug/rayo info --backends
```

## Definition of Done (cada feature/PR)

- [ ] Compila sin warnings nuevos (`-Wall -Wextra -Wpedantic`) y pasa clang-format.
- [ ] Tests nuevos/actualizados en verde; goldens regenerados **solo** con justificación escrita en el commit.
- [ ] No viola invariantes 1–8 (en especial dependencias de `core`).
- [ ] Docs/ADR actualizados si cambió una interfaz pública o una decisión.
- [ ] Escena de ejemplo actualizada si se añadió capacidad visible al usuario.

## Primer encargo sugerido (F0)

1. Esqueleto CMake con presets `debug`/`release`, Catch2 vía FetchContent, clang-format.
2. `src/math`: `Vec2/Vec3/Point3/Normal3`, `Mat4` (+inversa), `Ray`, `Aabb`, `Interval`, `reflect/refract`,
   utilidades de conversión lineal↔sRGB. Tests unitarios exhaustivos.
3. `src/core/film`: framebuffer HDR + escritura PPM y PNG.
4. CLI mínima: `rayo render --demo -o gradient.png` que escribe un degradado (valida pipeline de salida).
5. CI local: script `tools/check.sh` (build + tests + format).

## AITL

Este repo usa el harness AITL como memoria durable (proyecto `ray-tracer-learning`, MCP `aitl-js`).
Consulta la memoria ANTES de decidir y persiste lo aprendido DESPUÉS.

- Contexto por prompt: `aitl hydrate --project ray-tracer-learning --no-vector`
- Captura de sesión:   `aitl capture-session --project ray-tracer-learning`
- Búsqueda semántica:  `aitl search "<query>" --project ray-tracer-learning`
- Espejo markdown:     `aitl sync --project ray-tracer-learning`
