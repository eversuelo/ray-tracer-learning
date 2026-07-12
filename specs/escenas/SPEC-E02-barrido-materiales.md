# SPEC-E02 — Barrido de materiales (rejilla diagnóstica 3×5)

## Meta

- **ID**: SPEC-E02 · **Ola**: 1 · **Fase roadmap**: F3
- **Dependencias**: ninguna · **ADRs relevantes**: 0007 (materiales), 0014 (NEE+MIS), 0016 (integrador)
- **Toca código**: NO — solo JSON
- **Rama sugerida**: `feat/e02-barrido-materiales` · **Tamaño**: pequeño (≤ 1 h)
- Lee primero `specs/README.md`. Referencia visual del resultado esperado (draft verificado):
  `specs/escenas/ref/e02-barrido-draft.png`.

## Objetivo

Crear `scenes/barrido-materiales.json`: una rejilla flotante de 15 esferas (3 filas × 5 columnas)
que barre los parámetros de los tres materiales no emisivos. Es la **escena de diagnóstico del
integrador**: tras la auditoría 2026-07-11 (ADR-0016: coseno faltante, emisión bidireccional,
mixture 50/50, RR), esta imagen visualiza regresiones de un vistazo — el sesgo del coseno aclara
los difusos, y los fireflies reaparecen primero en los metales rugosos y dieléctricos.

**No-objetivos**: no arreglar la deuda "Metal fuzz>0 tratado como delta" (ver Notas), no tocar código.

## Requisitos

Geometría exacta (verificada con render):

| Elemento | Datos |
|---|---|
| Fila superior (y=3.5) | metal, `albedo [0.9,0.9,0.9]`, `fuzz` = 0, 0.25, 0.5, 0.75, 1.0 (izq→der) |
| Fila media (y=2.1) | dielectric, `ior` = 1.1, 1.33, 1.5, 1.7, 2.4 (izq→der) |
| Fila inferior (y=0.7) | lambertian, `albedo` = [0.8,0.1,0.1], [0.8,0.5,0.1], [0.2,0.7,0.2], [0.1,0.4,0.8], [0.6,0.2,0.7] |
| Columnas | x = −2.8, −1.4, 0, 1.4, 2.8 · todas las esferas `radius 0.5`, z = 0 |
| Suelo | quad `Q [-10,0,-4]`, `u [20,0,0]`, `v [0,0,14]`, lambertian 0.5 |
| Fondo (backdrop) | quad `Q [-10,0,-2]`, `u [20,0,0]`, `v [0,8,0]`, lambertian 0.6 |
| Luz | quad `Q [-3,6,-1]`, `u [6,0,0]`, `v [0,0,3]`, `diffuse_light emit [6,6,6]` (normal −Y, hacia abajo — NO inviertas u/v: la emisión es unidireccional, ADR-0016) |
| `background` | `[0,0,0]` explícito |
| Cámara | `position [0,2.1,9]`, `look_at [0,2.1,0]`, `fov_y 35`, `defocus_angle 0`, `focus_dist 9` |
| Render final | `resolution [800,450]`, `spp 256`, `max_depth 32` |

Estructura del JSON: idéntica a `scenes/cornell.json` (un objeto por entrada de `objects` con
`shape` + `material`). Ordena: suelo, backdrop, luz, luego las 15 esferas fila por fila.

## Restricciones

- La única luz debe ser el quad (invariante de la suite: solo `Quad` es muestreable por NEE).
- No toques `src/` ni `schemas/`.

## Entregables

1. `scenes/barrido-materiales.json`.
2. `renders/barrido-materiales.png` — 800×450 @ 256 spp.
3. Reporte con: tiempo de render, conteo aproximado de fireflies (ver abajo) y observaciones por fila.

## Aceptación y verificación

1. `./build/rayo validate` OK.
2. **Draft**: `resolution [400,225]`, `spp 32` (≈ 2 s al escribir esta spec). Compara contra
   `ref/e02-barrido-draft.png`: mismas 15 esferas encuadradas, sombras suaves bajo cada una.
3. Criterios físicos sobre el render final (inspección visual):
   - **Fila metal**: gradiente monótono espejo→mate de izquierda a derecha; el reflejo de la
     escena se degrada progresivamente. Sin saltos bruscos entre fuzz 0.75 y 1.0.
   - **Fila dielectric**: la distorsión de la refracción crece con el ior (la de 2.4 "encoge" el
     fondo visiblemente más que la de 1.1); reflejo de Fresnel más notorio en los bordes a mayor ior.
   - **Fila lambertian**: colores planos y limpios, sin tinte anómalo (un aclarado general
     respecto a la referencia = posible regresión del coseno en el estimador MIS).
   - **Fireflies**: contar píxeles con luminancia ≥ 0.98 fuera del quad de luz (extiende el script
     de luminancia del README). Con el integrador reparado deben ser < 0.05 % del total; una
     población grande alrededor de metales rugosos/vidrios = regresión (bug de luz bidireccional
     o RR agresiva).
4. Nada de negro absoluto fuera de la parte superior (la luz ilumina todo el set).

## Notas (deuda conocida que esta escena expone)

- `Metal fuzz>0` se trata como BSDF delta (sin pdf) en el MIS actual: los metales rugosos
  convergen más lento de lo que deberían y NO se benefician de NEE. Es deuda documentada en
  `CLAUDE.md` — repórtala si su efecto es severo (ruido desproporcionado en fuzz ≥ 0.5), no la
  arregles aquí.

## Persistencia

- Sin ADR. `aitl capture-session --project ray-tracer-learning` al cerrar; si observaste el efecto
  de la deuda de Metal, déjalo en la memoria (es insumo para un futuro ADR de BSDF rugosa).
