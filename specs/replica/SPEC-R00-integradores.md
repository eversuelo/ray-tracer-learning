# SPEC-R00 — Integradores seleccionables + escena base de la réplica + luz puntual

## Meta

- **ID**: SPEC-R00
- **Fase**: F4+ (réplica didáctica "objective", ola R)
- **Depende de**: B01, B02 (aterrizadas)
- **ADRs relevantes**: 0006/0007/0008 (factories), 0016 (integrador MIS), 0017 (reproducibilidad), 0018 (BVH/backend CPU). Produce **ADR-0020**.
- **Rama sugerida**: `feat/r00-integradores`
- **Fuente de datos**: constantes de escena y fórmulas provistas por el investigador
  (réplica de los Proyectos 1–5 del curso IA7200-L). Los agentes de este repo NO leen
  `metricas/raytracer/objective/**`.

## Objetivo

Hacer seleccionable el integrador (hoy `PathIntegrator` está cableado en `CpuRenderer`),
registrar en factory seis estimadores nuevos, crear la escena base de la réplica
(Cornell smallpt con paredes como quads) y una luz puntual delta mínima para R04.

## No-objetivos

- No tocar el muestreo/orden de RNG de `PathIntegrator` (corpus byte-idéntico).
- No implementar MIS entre técnicas dentro de los estimadores directos (son didácticos, 1 rebote).
- No GGX/VNDF (eso es SPEC-M02); el conductor de la réplica es SPEC-R04.

## Requisitos

1. **Interfaz `Integrator`** en `core/integrator.hpp` con
   `virtual Spectrum Li(ray, max_bounces, world, lights, background, rng) const = 0;`
   `PathIntegrator` la implementa sin cambiar una sola operación de su cuerpo.
2. **`IntegratorFactory`** en `core/factory.hpp` (invariante 2, mismo patrón que
   Material/ShapeFactory). Tipos registrados:
   | Nombre | Estimador |
   |---|---|
   | `path-mis` (default; alias `path`) | PathIntegrator actual (NEE+MIS) |
   | `direct-hemisphere` | 1 rebote, hemisferio uniforme, pdf 1/2π |
   | `direct-sphere` | 1 rebote, esfera uniforme, pdf 1/4π |
   | `direct-cosine` | 1 rebote, coseno-hemisférico, pdf cosθ/π |
   | `direct-area` | 1 rebote, muestreo por área de la esfera emisora; pdf_ω = d²/(A·cosθ_luz), A = 4πr² |
   | `aov-distance` | t·|dir| del primer hit remapeado con `tmin`/`tmax` (defaults 144.676098 / 304.110891); miss ⇒ 1.0 |
   | `aov-normal` | n·0.5+0.5 del primer hit; miss ⇒ 0 |

   Estimadores directos: `radiancia = emisión_vista_directamente + f·Le·cosθ/pdf`
   con un solo rayo de sombra/secundario. `direct-area` requiere `Hittable::sample_area`
   (nuevo virtual; implementado en `Sphere`, default pdf 0 = no soportado).
3. **Selección**: JSON `render.integrator.type` (+ params extra como `tmin`/`tmax`) y
   flag CLI `--integrator`; precedencia flag > JSON > default `path-mis`.
   `RenderSettings` transporta `integrator` + `ParamSet`; `CpuRenderer::render`
   construye vía factory (ya no instancia `PathIntegrator` a pelo).
4. **Escena base** `scenes/replica/cornell-esferas.json` (réplica de la Cornell smallpt del curso):
   - Resolución 1024×768; cámara `position (0, 11.2, 214)`, dirección (0,−0.042612,−1)
     normalizada ⇒ `look_at (0, 6.9388, 114)` (k=100); `fov_y = 2·atan(0.5095/2) ≈ 28.5893°`.
   - **Desviación documentada**: paredes/suelo/techo como **quads** orientados hacia adentro
     (el core es `float`; las esferas r=1e5 de smallpt cancelan catastróficamente — smallpt usa `double`).
     Caja: x=±49, y=±40.8, fondo z=−81.6; cara frontal abierta (smallpt no la ve).
     Colores: izq (.75,.25,.25), der (.25,.25,.75), fondo (.25,.75,.25), suelo (.25,.75,.75), techo (.75,.75,.25).
   - Esferas: r=16.5 en (−23,−24.3,−34.6) color (.2,.3,.4); r=16.5 en (23,−24.3,−3.6) color (.4,.3,.2);
     emisora r=10.5 en (0,24.3,0) blanca, emit (10,10,10).
5. **Luz puntual**: shape `point_light` (`center`; el material emisivo da la intensidad I en W/sr).
   `hit()` siempre falso (medida cero); muestreable en NEE con pdf delta:
   contribución = f·cosθ·I/d², **sin MIS** contra el BSDF. No debe romper el integrador
   (pdfs 0 en `HittableList::pdf`). Registrada en ShapeFactory. Solo lo mínimo para R04.
6. **ADR-0020** (refactor de integradores + luz puntual) y actualización de
   `CLAUDE.md → Estado actual`.

## Restricciones

- Invariante 1 (core sin I/O/JSON), 2 (factories, parser sin if/else por tipo),
  5 (RNG con semilla explícita), 6 (sRGB solo al escribir — los AOV pasan por el
  pipeline normal: la salida lleva gamma sqrt; se documenta el efecto), 8 (ADR nuevo).
- **CRÍTICO**: el render default debe ser byte-idéntico tras el refactor:
  `./build/rayo render scenes/cornell-canonica.json --spp 8 --threads 1 -o X.ppm`
  ⇒ md5 `dc7ae85d8e4dd0bdd6d653572f564170`.

## Entregables

- `src/core/integrator.hpp` (interfaz + PathIntegrator), `src/core/direct_integrators.hpp`,
  `src/core/point_light.hpp`, `src/core/paramset.hpp` (ParamSet extraído),
  `src/core/factory.hpp` (IntegratorFactory + registro), `src/core/sampling.hpp`
  (ShapeSample con `is_delta`/`intensity`/`select_pdf`), `src/core/hittable.hpp`
  (`sample_area`), `src/core/sphere.hpp` (`sample_area`), `src/core/hittable_list.hpp`,
  `src/core/scene.hpp`, `src/scene_io/parser.cpp`, `src/backends/cpu/cpu_renderer.{hpp,cpp}`,
  `src/cli/main.cpp` (`--integrator`).
- `scenes/replica/cornell-esferas.json`.
- Tests: `tests/unit/test_direct_integrators.cpp` (furnace de cada estimador contra
  valor analítico; AOVs; luz puntual delta).
- `docs/adr/0020-integradores-seleccionables.md`; CLAUDE.md actualizado.

## Aceptación y verificación

1. Build manual (línea g++ de CLAUDE.md) sin errores.
2. Corpus: md5 del render cornell-canonica --spp 8 --threads 1 == `dc7ae85d8e4dd0bdd6d653572f564170`.
3. `./build/rayo render scenes/replica/cornell-esferas.json --integrator aov-normal --spp 1`
   produce imagen con normales coherentes (paredes de color plano).
4. Tests unitarios en verde (Catch2 amalgamado): furnace direct-cosine == albedo
   (varianza 0 analítica), direct-hemisphere/sphere == albedo ± tolerancia MC,
   direct-area contra valor analítico de esfera emisora, punto luz = f·cos·I/d².
5. `--integrator no-existe` falla con lista de integradores disponibles.

## Persistencia

- `claim_task SPEC-R00` antes de empezar; `publish_event task_done` al cerrar.
- Memoria AITL con hallazgos del refactor (write_memory al final de la ola).
