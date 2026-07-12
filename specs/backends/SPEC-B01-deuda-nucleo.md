# SPEC-B01 — Pagar la deuda del núcleo (semilla, factories, clamp, CLI)

## Meta

- **ID**: SPEC-B01 · **Ola**: 2 · **Fase roadmap**: F3 (cierra los pendientes de F3 listados en CLAUDE.md → "Deuda conocida")
- **Dependencias**: E01–E06 aterrizadas (son el corpus de no-regresión) · **Bloquea**: B02, B04, B05
- **ADRs relevantes**: 0005 (schema), 0006/0007 (factories), 0012 (parser), 0016 (integrador) · **ADR nuevo: SÍ** (reproducibilidad)
- **Toca código**: SÍ (core, scene_io, cli, schemas) · **Rama sugerida**: `feat/b01-deuda-nucleo` · **Tamaño**: grande (1–2 sesiones)
- Lee primero `specs/README.md` y los invariantes 1–8 de `CLAUDE.md`.

## Objetivo

Eliminar la deuda que bloquea los backends GPU y la medición reproducible. Seis ítems, en este
orden (cada uno deja la suite en verde antes del siguiente):

## Requisitos

### (a) RNG con semilla explícita (invariante 5) — el ítem central

- Contrato a cumplir: **mismo `(escena, semilla, spp)` ⇒ mismo archivo PPM byte a byte** en CPU
  single-thread. Diseño de referencia en `docs/02-arquitectura.md` §"Errores, logging y hilos":
  un stream de RNG por píxel con `semilla_pixel = f(seed_global, x, y)` (hash tipo PCG/xorshift;
  documenta la elección en el ADR).
- Auditar TODOS los usos de aleatoriedad (`grep -rn "random_float\|random_" src/`): hoy hay un
  RNG global sin semilla usado por materiales, sampling y `Quad::sample` (`src/core/quad.hpp:69`).
  Todo debe recibir el generador por parámetro o vía un `Sampler` — cero estado global mutable.
- La semilla llega por CLI (ítem e) con default fijo documentado (p. ej. 7), NO `time(0)`.

### (b) Factories en el parser (invariante 2)

- `src/scene_io/parser.cpp` hace `if/else` por tipo concreto (líneas 75–118). Sustituir por
  registro: `ShapeFactory`/`MaterialFactory` en `core` (mapa nombre → constructor desde
  parámetros ya parseados), de modo que añadir una figura nueva NO toque el parser genérico.
  El diseño de registro es decisión tuya; documenta en el ADR si introduces una interfaz pública.

### (c) stb fuera de core (invariante 1)

- `src/core/stb_image_write.h` + su uso en `film` violan "core sin I/O". Mover la escritura
  PNG/PPM a un módulo fuera de `core` (p. ej. `src/scene_io/` o un `src/io/`), dejando en core
  solo el framebuffer HDR. `src/CLI/CLI.hpp` y `src/scene_io/json.hpp` son vendorados: NO tocarlos.

### (d) Radio negativo + muestreo de esferas

- Quitar el clamp `std::fmax(0.0f, radius)` (`src/core/sphere.hpp:11`); la normal
  `(p−centro)/radio` invierte correctamente con radio negativo (truco RTOW, hoy muerto —
  contexto en SPEC-E04).
- Implementar `Sphere::sample(ref)`/`Sphere::pdf(ref, wi)` (muestreo del cono de ángulo sólido,
  RTiOW cap. "Sampling Lights Directionally" / PBRT 6.2): desbloquea esferas emisivas en NEE.
  Tests unitarios: pdf integra ~1 sobre el cono (Monte Carlo), y una esfera emisiva en una escena
  mínima converge al mismo valor con NEE que sin él.

### (e) Flags de CLI

- `rayo render`: añadir `--spp N`, `--seed N`, `--depth N` (precedencia: flag > JSON > default)
  y `--backend NAME` (por ahora solo `cpu`; validar contra los registrados). CLI11 ya está vendorado.

### (f) Sincronizar `schemas/scene.schema.json`

- Reflejar el contrato real del parser: shape `quad` (`Q`,`u`,`v`), materiales
  `diffuse_light`/`emissive` (`emit`/`radiance`), `background` top-level, `render.integrator`.
  El binario seguirá sin validar contra el schema (eso sería otra dependencia); el schema vuelve
  a ser documentación fiel. Anota esta limitación en el ADR.

## Restricciones

- Invariantes 1–8 completos; en especial: `core` no gana dependencias nuevas.
- Las 8 escenas de `scenes/` deben seguir parseando sin cambios (formato retro-compatible).
- Build manual del README de specs debe seguir funcionando (ajusta la línea de g++ en
  `CLAUDE.md` y `specs/README.md` si añades .cpp nuevos — documéntalo en el reporte).

## Entregables

1. Código + tests unitarios nuevos (RNG determinista, factories, Sphere::sample/pdf).
2. ADR nuevo (siguiente número libre del ledger, hoy 0017): "Reproducibilidad y semillas" —
   puede absorber las decisiones (a), (b) y (f) o dividirse en dos ADRs si el trade-off lo amerita.
3. `CLAUDE.md` actualizado: sección "Estado actual" (deuda pagada) y comandos (flags nuevos).
4. Reporte con la tabla de no-regresión (abajo).

## Aceptación y verificación

1. **Determinismo**: `rayo render scenes/cornell.json --spp 8 --seed 42 -o a.ppm` dos veces →
   `cmp a.ppm b.ppm` idénticos. Con `--seed 43` → distintos.
2. **No-regresión del corpus**: renderiza las escenas E01–E06 + cornell.json antes y después
   (mismo spp bajo, p. ej. 32) y compara luminancia media (script del README): |Δ| ≤ 0.01
   absoluto por escena. El ruido cambia (RNG nuevo); la señal no debe.
3. **Furnace/tests existentes**: `tests/unit/test_integrator.cpp` y demás siguen en verde
   (compílalos manualmente si no hay ctest: `g++ ... tests/unit/*.cpp` según README).
4. Esfera emisiva: escena mínima (esfera emisiva + suelo) renderiza con NEE sin negro ni
   explosión de varianza; test unitario de pdf en verde.
5. `rayo validate` sigue OK para todas las escenas; un JSON con shape desconocido produce error
   con nombre del tipo (mensaje de la factory, no crash).

## Persistencia

- ADR obligatorio (ítem 2). Actualiza memoria AITL: la clave `session-*` que uses + hallazgos.
- Este spec CIERRA las 4 líneas de "Deuda conocida" de CLAUDE.md — bórralas de esa sección al terminar.
