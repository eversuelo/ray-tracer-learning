# 17. Reproducibilidad (RNG con semilla explícita), factories del parser y saneamiento del núcleo

Date: 2026-07-12
Status: Propuesta

## Context

CLAUDE.md listaba cuatro líneas de "Deuda conocida" que violaban invariantes y bloqueaban los
backends GPU (SPEC-B01, cierre de F3):

1. **RNG sin semilla (invariante 5)**: `math::random_float()` usaba un `static std::mt19937`
   global default-construido. Consecuencias: (a) no había forma de fijar la semilla desde fuera;
   (b) estado global mutable ⇒ imposible de paralelizar de forma reproducible (cada píxel/hilo
   tiraría del mismo flujo compartido); (c) el contrato "mismo (escena, semilla, spp) ⇒ imagen
   idéntica" no era expresable. Usado por materiales, cámara, `Quad::sample` y `HittableList::sample`.
2. **Parser con `if/else` por tipo concreto (invariante 2)**: `parser.cpp` ramificaba a mano
   `lambertian/metal/dielectric/...` y `sphere/quad`; añadir una figura obligaba a tocar el parser
   genérico, contra ADR-0006/0007.
3. **stb dentro de `core` (invariante 1)**: `core/stb_image_write.h` y la escritura PNG/PPM en
   `core/film.cpp` metían I/O de disco en el dominio puro.
4. **Radio negativo muerto**: `Sphere` clampeaba `radius` a `≥0`, matando el truco RTOW de la
   esfera hueca (SPEC-E04); y las esferas emisivas no podían entrar al NEE (sin `sample()/pdf()`).

Además, `schemas/scene.schema.json` estaba desincronizado del contrato real del parser (sin `quad`,
sin `diffuse_light`, sin `background`), y la CLI no permitía fijar spp/seed/depth/backend.

## Decision

### (a) RNG determinista con estado explícito — `math::Rng` (PCG32)

Se introduce `math::Rng`, un generador **PCG32** (O'Neill 2014: LCG de 64 bits + permutación de
salida XSH-RR a 32 bits). Rationale de la elección: estadísticamente sólido, minúsculo (dos
`uint64_t` de estado), sin dependencias, y con **streams independientes** vía el parámetro de
secuencia (`inc`), que es justo lo que habilita un flujo por píxel a partir de una sola semilla.

- Se **elimina** todo estado global: `random_float()` y `Vec3::random()` pasan a recibir `Rng&`;
  `random_unit_vector`, `random_in_unit_disk`, `random_on_hemisphere` idem. Cero `static` mutable.
- **Seeding por píxel**: `Camera::render` crea una `Rng(seed, pixel_index)` por píxel
  (`pixel_index = y·width + x`). Misma semilla global + secuencia distinta ⇒ flujos decorrelacionados;
  el render es determinista e **independiente por píxel** (listo para paralelizar sin romper la
  reproducibilidad). Contrato cumplido: **mismo `(escena, seed, spp)` ⇒ mismo PPM byte a byte** en
  CPU single-thread.
- La semilla es un `uint64_t seed` público de `Camera` (default fijo **7**, nunca `time(0)`).
  Precedencia: **flag CLI `--seed` > `render.seed` del JSON > default 7**.

### (b) Factories en `core` — `ShapeFactory` / `MaterialFactory`

`core/factory.hpp` (header-only) define:
- `ParamSet`: contenedor agnóstico (mapa clave → `vector<float>`) que **no depende de JSON**
  (invariante 1). `scene_io` lo rellena copiando genéricamente todo par numérico/array del objeto
  JSON (saltando `type`).
- `MaterialFactory`/`ShapeFactory`: singletons con `register_type(nombre, creator)` y
  `create(nombre, params[, material]) → nullptr` si el tipo no está registrado.
- `register_builtin_types()` (idempotente) registra los tipos actuales.

El parser ya **no ramifica por tipo**: construye el `ParamSet` y delega. Un tipo desconocido produce
un error con el **nombre del tipo** (`"Figura desconocida: 'torus'"`), nunca un crash. Añadir una
figura/material nuevo = un `register_type()`, sin tocar `parser.cpp`.
Para poblar la lista de luces sin ramificar se añade `Material::is_emissive()` (virtual; `DiffuseLight`
retorna `true`).

### (c) Escritura de imágenes fuera de `core` — `src/io/`

`core/film.cpp` queda como framebuffer HDR puro (constructor + `add_sample`). La conversión a sRGB y
la escritura PPM/PNG (con `stb_image_write`, movido a `src/io/`) viven en `io::write_ppm/write_png`
(`src/io/image_writer.{hpp,cpp}`). `core` ya no incluye stb ni hace I/O.

### (d) Radio negativo + muestreo de esferas

- Se quita el clamp: `Sphere` acepta radio negativo (invierte la normal geométrica / `front_face`).
- `Sphere::sample(ref, Rng&)` / `Sphere::pdf(ref, wi)`: **muestreo uniforme del cono de ángulo
  sólido** subtendido por la esfera (RTiOW "Sampling Lights Directionally" / PBRT §6.2),
  `Ω = 2π(1 − √(1 − r²/d²))`, pdf constante `1/Ω` dentro del cono y `0` fuera. Esto habilita
  **esferas emisivas en el NEE**.

### (e) Flags de CLI

`rayo render` acepta `--spp N`, `--seed N`, `--depth N` (precedencia flag > JSON > default) y
`--backend NAME` (validado contra el registro de backends; hoy solo `cpu`).

### (f) Sincronización del schema

`schemas/scene.schema.json` se re-sincroniza con el contrato real (shape `quad` con `Q/u/v`,
materiales `diffuse_light/emissive` con `emit/radiance`, `background` top-level, `render.integrator`,
`render.seed`). **Limitación anotada**: el binario sigue **sin validar** contra el schema (sería otra
dependencia); el schema es documentación fiel mantenida a mano.

## Consequences

- Reproducibilidad real: `render … --seed 42` dos veces ⇒ PPM idéntico (`cmp`); `--seed 43` difiere.
  Verificado en `tests/unit/test_reproducibility.cpp` (secuencia y render bit a bit) y por CLI.
- No-regresión del corpus E01–E06 + cornell + three-spheres a spp=32: |Δ luminancia media| ≤ 0.0005
  por escena (ruido cambia, señal no).
- El seeding por píxel es la base directa de la paralelización (F4) y de la paridad GPU (B05): cada
  píxel es una `Rng` independiente y determinista.
- Cambios de interfaz pública (documentados aquí): `Material::scatter(...)` gana un `math::Rng&`;
  `Hittable::sample(ref)` → `sample(ref, math::Rng&)`; nace `Material::is_emissive()`;
  `Film` pierde `write_ppm/write_png` (ahora en `io`). Nuevos TUs en el build manual:
  `src/io/image_writer.cpp` (además, `CMakeLists.txt` gana los targets `io` y `scene_io`, que antes
  faltaban para `rayo`).
- Cierra las 4 líneas de "Deuda conocida" de CLAUDE.md (RNG sin semilla, parser sin factories, stb en
  core, radio negativo/esferas emisivas).
- Deuda que permanece (fuera de alcance de B01): `Metal` con `fuzz>0` se sigue tratando como delta
  (pdf 0 heredada); el parser aún no valida contra el schema.
- Alternativas descartadas: `std::mt19937` con semilla por hilo (estado más pesado, sin streams
  baratos); xorshift128+ (peor calidad estadística que PCG para el mismo tamaño).
