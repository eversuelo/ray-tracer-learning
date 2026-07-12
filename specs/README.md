# specs/ — Suite de especificaciones para agentes implementadores

Cada archivo `SPEC-*.md` es una tarea **autocontenida**: un agente que lea este README + una spec
debe poder implementarla sin más contexto. Este README concentra las convenciones comunes para no
repetirlas en cada spec. **Léelo completo antes de tu spec.**

## Índice y olas de ejecución

Las specs de una misma ola son independientes entre sí (paralelizables). No empieces una spec si
sus dependencias no están aterrizadas.

| Ola | Spec | Título | Depende de | ¿Toca código? |
|---|---|---|---|---|
| 1 | [E01](escenas/SPEC-E01-cornell-canonica.md) | Cornell canónica (cajas rotadas) | — | No (solo JSON) |
| 1 | [E02](escenas/SPEC-E02-barrido-materiales.md) | Barrido de materiales | — | No |
| 1 | [E03](escenas/SPEC-E03-luminarias-nee-mis.md) | Luminarias de igual potencia (NEE+MIS) | — | No |
| 1 | [E04](escenas/SPEC-E04-esfera-hueca-vidrio.md) | Esfera hueca de vidrio | — | No |
| 1 | [E05](escenas/SPEC-E05-showcase-dof.md) | Escena showcase con DoF | — | No |
| 1 | [E06](escenas/SPEC-E06-campo-de-esferas.md) | Campo de esferas (benchmark) | — | Solo `tools/` |
| 2 | [B01](backends/SPEC-B01-deuda-nucleo.md) | Deuda del núcleo (semilla, factories, clamp) | E01–E06 aterrizadas* | Sí |
| 2 | [B03](backends/SPEC-B03-vk-common.md) | Contexto Vulkan compartido | — (gate de entorno) | Sí |
| 3 | [B02](backends/SPEC-B02-bvh-backend-cpu.md) | BVH + backend CPU formal | B01 | Sí |
| 3 | [B04](backends/SPEC-B04-vk-compute-offline.md) | Backend vk-compute offline | B01, B03 | Sí |
| 4 | [B05](backends/SPEC-B05-paridad-cpu-gpu.md) | Paridad CPU↔GPU | B02, B04 | Sí |
| 4 | [B06](backends/SPEC-B06-vk-rt-tiempo-real.md) | Backend vk-rt tiempo real | B03 (y B01) | Sí |
| 5 | [I01](interactivas/SPEC-I01-sesion-interactiva-ux.md) | UX de sesión interactiva | B06 | Sí |
| 5 | [I02](interactivas/SPEC-I02-escenas-interactivas.md) | Escenas interactivas | B06 (I01 deseable) | JSON + `tools/` |
| 6 | [M01](estudio/SPEC-M01-mallas-obj-shaderball.md) | Mallas + OBJ + shader ball procedural | B01, B02 | Sí |
| 6 | [M02](estudio/SPEC-M02-brdf-conductor-ggx.md) | BRDF conductor GGX (iso + anisotrópico) | B01 | Sí |
| 6 | [M03](estudio/SPEC-M03-set-estudio-tonemap.md) | Set de estudio + tone mapping ACES | M01, B01 | Sí |
| 6 | [M04](estudio/SPEC-M04-material-study-final.md) | Render final "Aluminium material study" | M01–M03 | No (solo JSON) |
| 6 | [M05](estudio/SPEC-M05-mallas-externas-clay.md) | Mallas externas robustas + render clay | M01, B02 | Sí |

\* B01 no depende técnicamente de las escenas, pero su criterio de aceptación las usa como corpus
de no-regresión; conviene que existan primero.

La **Ola 6** persigue la imagen objetivo `estudio/ref/target-material-study.png` (estudio de
material tipo Behance: 5 shader balls de aluminio en set fotográfico). Referencia teórica de la
ola: https://www.pbr-book.org/4ed/contents (§6.5 mallas, §9 reflection models, §12.5 area lights).
**Coordinación multi-agente**: antes de tomar una spec, reclámala vía MCP aitl-js
(`claim_task {project: "ray-tracer-learning", task_key: "SPEC-XXX"}`) y publica `task_done` al
cerrar — hay más de un harness trabajando este repo.

## El repo en 60 segundos

- Ray tracer educativo C++20 (`CLAUDE.md` en la raíz: léelo, en especial los **invariantes 1–8**).
  Path tracer CPU con NEE + MIS de dos muestras (ADR-0016), emisión unidireccional, ruleta rusa.
- Arquitectura objetivo: `docs/02-arquitectura.md` (puertos `OfflineRenderer`/`InteractiveRenderer`,
  regla de dependencias `math ← core ← {scene_io, backends} ← cli`).
- ADRs en `docs/adr/` (ledger actual: 0000–0016; el **siguiente libre es 0017** — verifica el ledger
  al aterrizar, otro agente pudo haberlo tomado).

### Build y ejecución (esta máquina NO tiene cmake/ninja)

```bash
# build manual (los headers CLI11.hpp y json.hpp están vendorados — NO borrarlos)
g++ -std=c++20 -O3 -DNDEBUG -Isrc -pthread -o build/rayo \
    src/cli/main.cpp src/scene_io/parser.cpp src/core/film.cpp src/io/image_writer.cpp \
    src/backends/cpu/cpu_renderer.cpp

./build/rayo validate scenes/mi-escena.json      # solo comprueba parseo
./build/rayo render scenes/mi-escena.json -o out.png   # PNG si -o termina en .png; PPM si no
./build/rayo info --backends
```

Desde B01 (ADR-0017) `rayo render` acepta `--spp N`, `--seed N`, `--depth N`
(precedencia flag > JSON > default) y `--backend NAME` (por ahora solo `cpu`). Desde B02 (ADR-0018)
acepta `--threads N` (0 = auto/`hardware_concurrency`; 1 = single-thread determinista) y el render
usa BVH + multihilo por tiles. El flag `--width` no existe: la resolución se lee del JSON
(`render.resolution`). Para iterar en borrador, baja el spp con `--spp` o la resolución del JSON y
restaura los valores finales antes de entregar.

### Contrato real del formato de escena

El contrato efectivo es el parser (`src/scene_io/parser.cpp`), **no** `schemas/scene.schema.json`
(está desactualizado — B01 lo sincroniza — y el binario no lo usa). Lo que el parser entiende:

| Bloque | Campos |
|---|---|
| `camera` | `position [x,y,z]`, `look_at [x,y,z]`, `fov_y` (grados), `defocus_angle` (grados), `focus_dist` |
| `render` | `resolution [w,h]`, `spp`, `integrator.max_depth` |
| top-level | `background [r,g,b]` (radiancia de entorno; default negro), `version` |
| `shape` | `sphere` (`center`, `radius`) · `quad` (`Q`, `u`, `v` — esquina y dos aristas) |
| `material` | `lambertian`/`principled` (`albedo` o `base_color`) · `metal` (`albedo`, `fuzz`) · `dielectric` (`ior`) · `diffuse_light`/`emissive` (`emit` o `radiance`) |

Reglas duras que las escenas deben respetar:

1. **Toda luz muestreable debe ser `quad`**: solo `Quad` implementa `sample()`/`pdf()`
   (`src/core/quad.hpp:68-82`). Una esfera emisiva NO entra al NEE (pdf 0 heredado de
   `Hittable`) — prohibida hasta B01(d).
2. **Radio negativo = no-op**: el constructor de `Sphere` lo clampea a 0 (`src/core/sphere.hpp:11`).
   El truco RTOW de esfera hueca con radio negativo NO funciona (ver SPEC-E04).
3. Unidades del core: metros, radianes, radiancia lineal; sRGB solo al escribir (invariante 6).
4. Sistema mano derecha, +Y arriba, cámara mira −Z (invariante 7). En los quads,
   `normal = normalize(cross(u,v))`; oriéntalos hacia afuera del volumen que delimitan.

### Reproducibilidad y métricas (hasta que aterrice B01)

El RNG **no tiene semilla** (deuda conocida, invariante 5): dos renders idénticos difieren en el
ruido. Por eso los criterios de aceptación de escenas usan métricas tolerantes (luminancia media,
inspección visual), nunca comparación pixel-exacta.

**Medidor estándar de luminancia** (Python puro, sin dependencias — esta máquina no tiene
numpy/PIL). Renderiza a `.ppm` y ejecuta:

```python
# uso: python3 lum.py imagen.ppm  →  imprime luminancia media (Y de sRGB, aprox.)
import re, sys
data = open(sys.argv[1], 'rb').read()
if data[:2] == b'P6':
    p = data.split(maxsplit=4); w, h, mx, px = int(p[1]), int(p[2]), int(p[3]), p[4]
    Y = sum((0.2126*px[3*i] + 0.7152*px[3*i+1] + 0.0722*px[3*i+2])/mx for i in range(w*h))
else:  # P3
    v = [int(x) for x in re.split(rb'\s+', data[2:].strip())]
    w, h, mx, px = v[0], v[1], v[2], v[3:]
    Y = sum((0.2126*px[3*i] + 0.7152*px[3*i+1] + 0.0722*px[3*i+2])/mx for i in range(w*h))
print(f"{w}x{h} mean_luminance={Y/(w*h):.4f}")
```

Guárdalo en el scratchpad de tu sesión (no en el repo; B05 formaliza los comparadores).

## Plantilla de spec

Cada spec sigue esta estructura: **Meta** (ID, fase del roadmap F0–F7, dependencias, ADRs
relevantes, rama sugerida) · **Objetivo / No-objetivos** · **Requisitos** (datos exactos, JSON
completo o tablas) · **Restricciones** (invariantes aplicables) · **Entregables** ·
**Aceptación y verificación** (pasos ejecutables) · **Persistencia**.

## Reglas para el agente implementador

1. **Una spec = una tarea.** No mezcles specs ni "aproveches el viaje" para tocar otra cosa.
2. **No commitees.** Deja el trabajo en el working tree y repórtalo; el dueño del repo decide
   los commits. Excepción: solo si el orquestador te lo pide explícitamente
   (convención `feat:/fix:/test:/docs:` + rama sugerida de la spec).
3. **ADR**: si tu spec lo exige, copia `docs/adr/0000-plantilla.md`, toma el siguiente número
   libre real del ledger, estado `Propuesta`. Nunca renumeres ni borres ADRs existentes.
4. **Actualiza `CLAUDE.md` → "Estado actual"** si tu spec cambia capacidades visibles o paga deuda
   listada ahí.
5. **AITL** (memoria durable, proyecto `ray-tracer-learning`): al iniciar,
   `aitl hydrate --project ray-tracer-learning --no-vector`; al cerrar,
   `aitl capture-session --project ray-tracer-learning`. Si el comando no existe en tu entorno,
   dilo en el reporte y sigue.
6. **Reporte final obligatorio** con: (a) qué se hizo vs. qué pedía la spec, (b) comandos
   ejecutados y su salida relevante (tiempos de render, métricas), (c) archivos creados/modificados,
   (d) desviaciones respecto a la spec y su justificación, (e) criterios de aceptación: cuáles
   pasaron y evidencia de cada uno.
7. Los renders de iteración van a tu scratchpad. Los renders entregables van a `renders/`
   (créala si no existe; está pensada para eso — ver `tools/render-all.sh`).
8. Si la spec resulta inejecutable (contrato del parser cambió, dependencia no aterrizada, gate de
   entorno), **detente y repórtalo**; no improvises un alcance distinto.
