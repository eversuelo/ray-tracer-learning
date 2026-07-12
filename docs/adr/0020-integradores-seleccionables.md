# 20. Integradores seleccionables vía factory + estimadores de la réplica "objective"

Date: 2026-07-12
Status: Propuesta

## Context

El `PathIntegrator` (ADR-0016) estaba cableado dentro de `CpuRenderer::render_tiles`:
no había forma de elegir otro estimador de radiancia sin recompilar. La réplica
didáctica de los Proyectos 1–5 del curso IA7200-L (specs `specs/replica/SPEC-R00..R05`)
necesita comparar varios estimadores de iluminación directa sobre la misma escena
(hemisferio uniforme, esfera uniforme, coseno-hemisférico, muestreo por área de la
fuente), además de dos AOVs (distancia y normales) y una luz puntual delta.

Restricción dura: el render por defecto debe permanecer **byte-idéntico** (corpus de
no-regresión `cornell-canonica --spp 8 --threads 1` ⇒ md5 `dc7ae85d8e4dd0bdd6d653572f564170`),
es decir, el refactor no puede alterar ni una operación ni el orden de consumo de RNG
del camino default.

## Decision

1. **Interfaz `Integrator`** (`core/integrator.hpp`): clase abstracta con
   `Li(ray, max_bounces, world, lights, background, rng) const`. `PathIntegrator` la
   implementa sin cambiar su cuerpo. Los integradores no tienen estado mutable
   (compartibles entre hilos).
2. **`IntegratorFactory`** (`core/factory.hpp`, invariante 2 — mismo patrón que
   Material/ShapeFactory). Registrados: `path-mis` (default; alias `path` para las
   escenas existentes), `direct-hemisphere`, `direct-sphere`, `direct-cosine`,
   `direct-area`, `aov-distance` (params `tmin`/`tmax`, defaults 144.676098/304.110891),
   `aov-normal`. Los estimadores directos y AOVs viven en `core/direct_integrators.hpp`.
3. **Selección**: JSON `render.integrator.type` + flag CLI `--integrator`
   (precedencia flag > JSON > default). `Scene` y `RenderSettings` transportan
   `integrator` (string) + `ParamSet` (extraído a `core/paramset.hpp` para no arrastrar
   las factories). `CpuRenderer::render` construye vía factory;
   `render_tiles` acepta `const Integrator*` (nullptr ⇒ PathIntegrator, los tests
   pre-R00 no cambian).
4. **Muestreo por área** (`direct-area`): nuevo virtual `Hittable::sample_area(ref, rng)`
   que devuelve un punto uniforme sobre la superficie con pdf YA convertida a ángulo
   sólido (`d²/(A·cosθ_luz)`); implementado en `Sphere` (A=4πr²), default pdf 0
   (no soportado). La mitad trasera devuelve pdf 0: la muestra se desperdicia — esa
   varianza extra ES el punto didáctico frente al muestreo de cono de `Sphere::sample`.
5. **Luz puntual delta** (`core/point_light.hpp`, shape `point_light`): `hit()` siempre
   falso (medida cero), `pdf()`=0; `sample()` devuelve `ShapeSample` con `is_delta=true`
   e `intensity` (I en W/sr, tomada del material emisivo). `ShapeSample` gana
   `is_delta`, `intensity` y `select_pdf` (prob. 1/N de elegir la luz en
   `HittableList`). En NEE la contribución delta es `f·cosθ·I/d² / select_pdf`,
   **sin MIS** (el muestreo del BSDF jamás golpea una luz de medida cero); el branch
   nuevo en `sample_direct_light` no altera flujo ni RNG de las luces de área.
6. **AOVs por el pipeline normal**: la salida de `aov-*` pasa por la escritura sRGB
   estándar (invariante 6), así que lleva gamma sqrt — el gradiente de distancia queda
   aclarado respecto al remapeo lineal del curso pero sigue monótono. Documentado en la
   spec en lugar de introducir un bypass de gamma.

## Consequences

- Añadir un integrador nuevo = una clase + un `register_type` (el parser y el backend
  no se tocan) — igual que figuras y materiales.
- Corpus verificado byte-idéntico tras el refactor (md5 intacto con `--threads 1`).
- Los estimadores directos solo iluminan materiales con BSDF evaluable
  (`Material::eval` > 0); espejos/vidrios delta salen negros con `direct-*` (limitación
  deliberada y documentada: son integradores didácticos).
- `direct-area` requiere que la luz implemente `sample_area`; luces quad caen al
  default pdf 0 (se puede extender cuando alguna réplica lo pida).
- La luz puntual no aparece en render directo (medida cero): solo contribuye vía NEE.
- `scenes/replica/cornell-esferas.json` es la escena base de la réplica: paredes como
  quads en lugar de las esferas r=1e5 de smallpt (el core es float; r=1e5 cancela
  catastróficamente — smallpt usa double). Desviación visualmente irrelevante (planos).
