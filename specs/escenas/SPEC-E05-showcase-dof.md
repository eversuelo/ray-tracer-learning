# SPEC-E05 — Escena showcase con profundidad de campo (imagen hero)

## Meta

- **ID**: SPEC-E05 · **Ola**: 1 · **Fase roadmap**: F3
- **Dependencias**: ninguna · **ADRs relevantes**: 0009 (profundidad de campo), 0016
- **Toca código**: NO — solo JSON
- **Rama sugerida**: `feat/e05-showcase` · **Tamaño**: pequeño (≤ 1.5 h)
- Lee primero `specs/README.md`. Referencia visual verificada (48 spp):
  `specs/escenas/ref/e05-showcase-draft.png`.

## Objetivo

Crear `scenes/showcase.json`: la imagen de presentación del proyecto (portada de
tesis/README) — una composición de estudio con los cuatro materiales, iluminación de dos puntos
(key cálida + rim fría), fondo casi negro y **profundidad de campo real** (bokeh en primer plano,
cáustica bajo la esfera de vidrio). A diferencia de E01–E03 (diagnósticas), esta escena se juzga
por estética; los números de abajo ya fueron verificados con render — respétalos.

**No-objetivos**: texturas (no existen), tone mapping adicional, re-composición creativa (si
quieres proponer variaciones, hazlo en el reporte, no en el entregable).

## Requisitos

| Elemento | Datos exactos |
|---|---|
| `background` | `[0.01, 0.01, 0.02]` |
| Cámara | `position [0,1.6,7]`, `look_at [0,1,0]`, `fov_y 30`, **`defocus_angle 2.5`**, **`focus_dist 7.0`** (enfocada en la esfera de vidrio) |
| Render final | `resolution [960,540]`, `spp 512`, `max_depth 32` |
| Suelo | quad `Q [-20,0,-12]`, `u [40,0,0]`, `v [0,0,24]`, lambertian 0.5 |
| Key light (cenital cálida) | quad `Q [-1.5,5.5,-1.5]`, `u [3,0,0]`, `v [0,0,3]`, emit `[10,8,6]` |
| Rim light (lateral fría) | quad `Q [-6,0.5,-4]`, `u [0,3,0]`, `v [0,0,2.5]`, emit `[2,4,8]` (normal +X, hacia la escena) |
| Protagonista (EN FOCO) | esfera `[0,1,0] r 1`, dielectric `ior 1.5` |
| Metal | esfera `[-2.2,1,-1.5] r 1`, metal `[0.9,0.9,0.9]` fuzz 0.05 |
| Mate roja | esfera `[2.3,1,-2] r 1`, lambertian `[0.7,0.12,0.1]` |
| Bokeh 1 | esfera `[-1.6,0.25,3.2] r 0.25`, lambertian `[0.85,0.65,0.25]` |
| Bokeh 2 | esfera `[1.2,0.25,2.6] r 0.25`, metal `[0.85,0.7,0.4]` fuzz 0.15 |
| Bokeh 3 | esfera `[-0.5,0.25,4.2] r 0.25`, lambertian `[0.3,0.55,0.75]` |
| Bokeh 4 | esfera `[2.1,0.25,3.6] r 0.25`, dielectric `ior 1.5` |

Cuidado con las dos luces: la emisión es unidireccional (ADR-0016), el orden de `u`/`v` de la
tabla ya orienta las normales hacia la escena — no lo cambies.

## Restricciones

- Solo quads como luces. No toques `src/` ni `schemas/`.

## Entregables

1. `scenes/showcase.json`.
2. `renders/showcase.png` — 960×540 @ 512 spp (≈ 4–8 min estimados; el draft 480×270 @ 48 spp
   tomó 1.8 s al escribir esta spec).
3. Reporte con tiempo de render y autoevaluación contra los criterios.

## Aceptación y verificación

1. `./build/rayo validate` OK.
2. **Draft** 480×270 @ 48 spp comparable a `ref/e05-showcase-draft.png`: misma composición,
   protagonista de vidrio al centro EN FOCO, esferas pequeñas del primer plano claramente
   desenfocadas (bokeh), metal a la izquierda reflejando la escena, mate roja a la derecha.
3. Render final:
   - **Cáustica visible**: mancha brillante en el suelo bajo/detrás de la esfera de vidrio.
   - **DoF correcto**: nitidez máxima en el vidrio; bokeh en primer plano; la mate roja
     (más lejos del plano focal) ligeramente suavizada.
   - **Dos temperaturas de luz**: reflejo cálido arriba (key) y azulado lateral (rim) legibles
     en el metal y el vidrio.
   - Fondo oscuro sin banding ni fireflies dispersos (algunos píxeles calientes aislados a 512 spp
     son aceptables; constelaciones no).
4. La imagen debe poder sostenerse sola como portada: si algo se ve mal (luz quemada, horizonte
   cortando la esfera), repórtalo ANTES de entregar en vez de retocar números por tu cuenta.

## Persistencia

- Sin ADR. Captura AITL. Si el render final queda bien, propone en tu reporte usarlo como imagen
  del README del repo (no lo cambies tú).
