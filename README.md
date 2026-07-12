# Rayo — Ray Tracer PBR educativo (CPU + GPU/Vulkan)

Ray tracer basado en **Physically Based Rendering** (referencia teórica: [pbr-book.org](https://www.pbr-book.org/)),
escrito en **C++20** con arquitectura de puertos-y-adaptadores. Un núcleo de dominio agnóstico al backend
alimenta tres backends sobre la misma escena: **CPU offline** (path tracer multihilo de referencia, la fuente
de verdad), **GPU offline** (compute shaders, Vulkan 1.3) y **GPU en tiempo real** (ray queries + swapchain).
Todo se gobierna desde una **CLI declarativa** (`rayo`) que carga escenas JSON y decide entre producir una
imagen (`rayo render`) o abrir una sesión interactiva (`rayo view`).

> **El contexto persistente completo vive en [`CLAUDE.md`](CLAUDE.md)**: los invariantes de arquitectura 1–8
> (que NO se rompen), el stack, las convenciones (metros/radianes/radiancia lineal, mano derecha +Y arriba,
> cámara mira −Z) y el flujo de trabajo. Léelo antes de tocar código.

---

## Documentación

Todo el diseño está documentado. Empieza por `CLAUDE.md` y navega desde este índice según lo que necesites.

### Contexto y arquitectura

| Documento | Qué contiene |
|---|---|
| [`CLAUDE.md`](CLAUDE.md) | Contexto persistente: qué es el proyecto, no-objetivos, stack, mapa del repo, **invariantes 1–8**, flujo de trabajo, Definition of Done, estado actual. |
| [`docs/01-learning-path.md`](docs/01-learning-path.md) | Ruta de aprendizaje en módulos M0–M7 (mapean 1:1 con las fases F0–F7): temas, entregables y checkpoints para llegar de cero al ray tracer. |
| [`docs/02-arquitectura.md`](docs/02-arquitectura.md) | Arquitectura extensible: vista de módulos, puertos `OfflineRenderer`/`InteractiveRenderer`, regla de dependencias `math ← core ← {scene_io, backends} ← cli`, puntos de extensión. |
| [`docs/03-instrucciones-proyecto.md`](docs/03-instrucciones-proyecto.md) | Manual operativo: roadmap de fases F0–F7 con sus milestones, cómo consultar, cuándo escribir un ADR, cómo se ve "terminado". |
| [`docs/04-bibliografia.md`](docs/04-bibliografia.md) | Bibliografía consolidada (PBRT, *Ray Tracing in One Weekend*, Veach…), mapeada implementación → fuentes; marca lo gratuito. |
| [`docs/05-temas-de-estudio.md`](docs/05-temas-de-estudio.md) | Ruta de repaso teórica del estado actual (F2/F3): qué dominar, dónde nos mordió en este repo (bugs reales) y referencias. |
| [`docs/06-pbr-book-implementado.md`](docs/06-pbr-book-implementado.md) | Mapa teoría → código: qué secciones del PBR Book (4ª ed.) están implementadas, en qué archivo/ADR, y qué falta. |
| [`docs/07-historia-evolucion.md`](docs/07-historia-evolucion.md) | Historia del proyecto: cómo comenzó y su evolución, reconstruida desde el ledger de ADRs y las memorias AITL de cada sesión. |

### Decisiones de arquitectura (ADRs)

Un **ADR** (Architecture Decision Record) documenta una decisión de diseño no trivial: contexto,
alternativas evaluadas con pros/contras, la decisión tomada y sus consecuencias. Una decisión vigente
solo se cambia con un ADR nuevo que la reemplace (el anterior queda *Superseded*).

Viven en [`docs/adr/`](docs/adr/). Ledger actual: **`0000`–`0016`**, donde `0000-plantilla.md` es la
plantilla y `0001`–`0016` son decisiones reales (lenguaje y estándar, arquitectura de backends, librería
matemática, primitivas, materiales PBR, cámara y DoF, salida de imagen, CLI, parsing JSON, iluminación
directa y area lights, NEE + MIS, ruleta rusa, integrador iterativo). El **siguiente número libre es
`0017`** — verifícalo con `ls docs/adr/` antes de crear uno, por si otro agente lo tomó.

### Specs de implementación

[`specs/README.md`](specs/README.md) es la suite de especificaciones para agentes implementadores: 14 specs
autocontenidas (`SPEC-E0x` de escenas, `SPEC-B0x` de backends, `SPEC-I0x` de interactivas) organizadas en
**5 olas de ejecución** con sus dependencias explícitas (las specs de una misma ola son paralelizables).
Ese README concentra las convenciones comunes, el contrato real del formato de escena y las reglas del
agente implementador. Léelo completo antes de abrir cualquier spec.

### Esquema de escena

[`schemas/scene.schema.json`](schemas/scene.schema.json) es un JSON Schema del formato de escena, pero
**está desactualizado y el binario no lo usa** (su sincronización es tarea de la spec B01). El **contrato
efectivo** de qué entiende el parser es el propio código: [`src/scene_io/parser.cpp`](src/scene_io/parser.cpp)
(la tabla "Contrato real del formato de escena" de `specs/README.md` lo resume).

---

## Cómo correr el proyecto

Hay dos caminos según el toolchain disponible. **En esta máquina hoy aplica el camino A** (no hay
cmake/ninja instalados); el camino B es el objetivo cuando exista el toolchain completo.

### A. Build manual con g++ (esta máquina, sin cmake/ninja)

Los headers `src/CLI/CLI.hpp` y `src/scene_io/json.hpp` están vendorados justamente para permitir este
build de una sola línea — **no los borres**. Compilado y verificado limpio (sin salida = sin warnings):

```bash
g++ -std=c++20 -O3 -DNDEBUG -Isrc -o build/rayo \
    src/cli/main.cpp src/scene_io/parser.cpp src/core/film.cpp
```

Con el binario en `build/rayo`, los comandos disponibles hoy (backend `cpu`):

```bash
# Info del sistema y backends compilados
./build/rayo info --backends
#   Backends disponibles:
#   - cpu (offline)

# Validar que una escena parsea correctamente (no renderiza)
./build/rayo validate scenes/three-spheres.json
#   Escena válida: scenes/three-spheres.json

# Renderizar. La extensión de -o decide el formato: .png → PNG, cualquier otra → PPM.
# Sin -o, escribe out.ppm (la salida por defecto es PPM).
./build/rayo render scenes/three-spheres.json -o out.png
#   Renderizando escena (400x225)...
#   Guardado: out.png
```

**Importante (estado F3):** la resolución, el `spp` y el `max_depth` se leen **solo del JSON** de la escena.
Los flags `--spp`, `--seed`, `--backend` y `--width` todavía no existen (llegan con la spec B01). Para iterar
rápido, baja temporalmente `render.resolution`/`render.spp` en el JSON y restaura los valores finales antes
de entregar.

### B. Camino ideal con CMake (cuando exista el toolchain)

Requiere CMake ≥ 3.26, Ninja y (para GPU) el SDK de Vulkan 1.3. Las dependencias se traen vía `FetchContent`.
Los presets viven en [`CMakePresets.json`](CMakePresets.json) (`debug` con sanitizers ASan/UBSan, `release`):

```bash
# Configurar + compilar
cmake --preset debug   && cmake --build --preset debug
cmake --preset release && cmake --build --preset release

# Tests (Catch2 v3): unitarios, golden y paridad CPU↔GPU
ctest --preset debug --output-on-failure

# Los binarios quedan en build/debug/rayo y build/release/rayo, con más flags/backends:
./build/debug/rayo render scenes/three-spheres.json -o out.png --backend cpu --spp 64 --seed 7
./build/debug/rayo view   scenes/cornell.json --backend vk-rt
```

---

## Estado actual

El proyecto está en la **fase F3 — Integrador verificado**: path tracer iterativo con Next Event Estimation
+ MIS de dos muestras (power heuristic), emisión unidireccional y ruleta rusa. La descripción viva y la deuda
técnica conocida están en la sección **"Estado actual / fase"** de [`CLAUDE.md`](CLAUDE.md), que es la fuente
canónica — no dupliques ese detalle aquí.

## Escenas y renders

- **Escenas de ejemplo**: [`scenes/`](scenes/) — JSON declarativos listos para `render`/`validate`
  (lístalas con `rayo scenes`): las clásicas (`three-spheres`, `cornell`, `cornell-canonica`,
  `barrido-materiales`, `campo-esferas`, `esfera-hueca`, `luminarias-mis`, `showcase`,
  `toroide-vidrio`), las de mallas (`m01-shaderball-smoke`, `carrito-studio`, `carrito-showroom`,
  `qilin-studio`, `villa`) y la réplica del curso en [`scenes/replica/`](scenes/replica/).
- **Renders de referencia**: `renders/` — imágenes entregables (PNG) más `render-log.csv`. Son artefactos
  regenerables (se producen con [`tools/render-all.sh`](tools/render-all.sh)), no fuente; `build/`, `out.ppm`
  y `out.png` sí están en [`.gitignore`](.gitignore).

## Galería

Muestras del backend CPU (fuente de verdad), generadas a partir de las escenas en `scenes/`.

![Cornell Box canónica](renders/cornell-canonica.png)
`scenes/cornell-canonica.json` → Cornell Box canónica (cajas rotadas).

![Barrido de materiales](renders/barrido-materiales.png)
`scenes/barrido-materiales.json` → barrido de metal/dielectric/lambertian.

![Luminarias MIS, 16 spp](renders/luminarias-mis-016spp.png)
![Luminarias MIS, 512 spp](renders/luminarias-mis-512spp.png)
`scenes/luminarias-mis.json` → par comparativo de convergencia MIS (16 vs 512 spp) de tres luces de igual potencia.

![Esfera hueca de vidrio](renders/esfera-hueca.png)
`scenes/esfera-hueca.json` → esfera hueca de vidrio con ior invertido.

![Three spheres](renders/three-spheres.png)
`scenes/three-spheres.json` → escena legacy reparada (fondo + burbuja funcional).

![Showcase](renders/showcase.png)
`scenes/showcase.json` → composición de portada con profundidad de campo.

![Campo de esferas](renders/campo-esferas.png)
`scenes/campo-esferas.json` → benchmark del intersector (~468 esferas).

![Toroide de vidrio](renders/toroide-vidrio.png)
`scenes/toroide-vidrio.json` → toro analítico (cuártica) con material dieléctrico.

### Mallas trianguladas y assets externos (SPEC-M01 + texturas)

![Shader ball](renders/m01-shaderball-smoke.png)
`scenes/m01-shaderball-smoke.json` → shader ball procedural (~21k triángulos, `tools/gen-shaderball.py`)
sobre ciclorama; normales suaves interpoladas, BVH anidado (ADR-0019).

![Carrito clay](renders/carrito-studio.png)
`scenes/carrito-studio.json` → malla externa glTF (141k triángulos, convertida con
`tools/gltf2obj.py`; los GLB con Draco se descomprimen antes con gltf-transform) en render clay.

![Showroom](renders/carrito-showroom.png)
`scenes/carrito-showroom.json` → split geométrico de la malla en carrocería (metal), vidrios
(dieléctrico) y rines; guardián qilin (escaneo de 677k triángulos) con su textura fotográfica.

![Qilin studio](renders/qilin-studio.png)
`scenes/qilin-studio.json` → escaneo fotogramétrico texturizado (material `textured`, lector PPM
propio, UVs con separación de vértices en seams).

![Villa costera](renders/villa.png)
`scenes/villa.json` → escena glTF completa (948k triángulos, 63 materiales) convertida con
`tools/gltf2scene.py`: un OBJ por material, texturas horneadas a PPM, vidrios/agua como dieléctrico.

### Réplica objective (SPEC-R00–R05, ADR-0020/0021)

Recreación de los renders de referencia del curso (Proyectos 1–5) con integradores seleccionables
(`--integrator`). Detalle en `specs/replica/`.

![AOV distancia](renders/replica/r01-distance.png)
`scenes/replica/r01-distancia.json` + `--integrator aov-distance` → render de distancia (P1).

![Estimadores directos](renders/replica/r02-direct-cosine-2048.png)
`scenes/replica/cornell-esferas.json` → iluminación directa; el barrido completo
(hemisferio/esfera/coseno × 32/512/2048 spp) cuantifica la convergencia (P2, en `renders/replica/`).

![Conductores con luz puntual](renders/replica/r04-conductores.png)
`scenes/replica/r04-conductores.json` → conductores Beckmann α=0.3 con Fresnel complejo η/κ y
luz puntual delta (P4).

![Path tracing con MIS](renders/replica/r05-match-objective-32spp.png)
`scenes/replica/r05-path-mis.json` a 32 spp / 10 rebotes → recreación 1:1 del render de
referencia del curso (RMS ≈ 5.2% contra el original; la diferencia restante es el tone mapping
gamma 2.0 vs 2.2 y el ruido MC de ambas).

### Interactivo (Vulkan)

Las escenas `carrito-showroom`, `carrito-studio`, `qilin-studio`, `villa` y `m01-shaderball-smoke`
traen un bloque `view` (órbita con límites de yaw/pitch/zoom) que consume el visor
`rayo-vk view` del repo hermano [`../rayo-vk`](../rayo-vk) (ray queries + acumulación progresiva;
requiere el toolchain Vulkan — ver su README).
