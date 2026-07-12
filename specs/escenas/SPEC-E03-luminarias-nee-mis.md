# SPEC-E03 — Luminarias de igual potencia (estrés de NEE + MIS)

## Meta

- **ID**: SPEC-E03 · **Ola**: 1 · **Fase roadmap**: F3
- **Dependencias**: ninguna · **ADRs relevantes**: 0013 (luces de área), 0014 (NEE+MIS), 0016
- **Toca código**: NO — solo JSON
- **Rama sugerida**: `feat/e03-luminarias-mis` · **Tamaño**: pequeño-medio (≤ 2 h con renders)
- Lee primero `specs/README.md`. Referencia visual (draft 16 spp verificado):
  `specs/escenas/ref/e03-luminarias-draft.png`.

## Objetivo

Crear `scenes/luminarias-mis.json`: una habitación gris neutra con **tres luces quad de igual
potencia pero tamaño/radiancia muy distintos**, y una esfera central que proyecta tres sombras.
Con el MIS de dos muestras (power heuristic) bien implementado, las tres zonas iluminadas deben
converger con ruido comparable a spp bajo: la luz chica y brillante se resuelve por NEE, la grande
y tenue por muestreo de BSDF, y la heurística reparte. Si el MIS regresa (p. ej. a mixture 50/50),
la zona de la luz pequeña se llena de ruido/fireflies — esta escena lo delata.

**No-objetivos**: no medir convergencia formal (varianza vs spp) — eso llega con B01 (semillas)
y B05 (comparadores); aquí basta el contraste 16 spp vs 512 spp.

## Requisitos

Habitación: las 5 paredes de `scenes/cornell.json` (mismos Q/u/v) pero **todas** con
`lambertian albedo [0.73,0.73,0.73]` (sin paredes de color: contaminarían la comparación de ruido).
Cámara y render idénticos a cornell.json (`position [278,278,-800]`, `look_at [278,278,0]`,
`fov_y 40`, `resolution [600,600]`, `max_depth 50`). `spp` final: 512.

Las tres luces (techo, y=554, normal hacia abajo — con `u` en +X y `v` en +Z el `cross(u,v)`
apunta a −Y, correcto; no los intercambies):

| Luz | Q | u | v | emit | Potencia (área×radiancia) |
|---|---|---|---|---|---|
| L1 grande-tenue | [30, 554, 178] | [200,0,0] | [0,0,200] | [4, 4, 4] | 160 000 |
| L2 media | [248, 554, 248] | [60,0,0] | [0,0,60] | [44.4, 44.4, 44.4] | 159 840 |
| L3 chica-brillante | [420, 554, 270] | [15,0,0] | [0,0,15] | [711, 711, 711] | 159 975 |

Objeto de sombra: esfera `center [278, 80, 280]`, `radius 80`, lambertian 0.73.

## Restricciones

- Solo quads como luces. No toques `src/` ni `schemas/`.
- No "normalices" las radiancias: los valores extremos (711) son deliberados.

## Entregables

1. `scenes/luminarias-mis.json` (con `spp 512` como valor final).
2. `renders/luminarias-mis-016spp.png` y `renders/luminarias-mis-512spp.png` (edita `spp`
   temporalmente para el de 16; restaura a 512 al entregar).
3. Reporte con la tabla de métricas por banda (ver abajo) y tiempos.

## Aceptación y verificación

1. `./build/rayo validate` OK. Draft 16 spp ≈ 5 s; 512 spp ≈ 2.5–3 min (medidos al escribir esta spec).
2. **Métrica por bandas**: renderiza ambos spp a `.ppm` y calcula media y desviación estándar de
   la luminancia en tres bandas verticales de la mitad inferior de la imagen (filas h/2..h;
   columnas [0,200), [200,400), [400,600) — corresponden a los tercios del piso bajo L3/L2/L1;
   nota: el eje X del mundo se ve espejado en imagen). Extiende el script de luminancia del README.
   - **Convergencia**: |media₁₆ − media₅₁₂| / media₅₁₂ ≤ 0.12 en cada banda.
   - **Equilibrio MIS**: en el render de 16 spp, la σ de cada banda ≤ 2.5× la σ mínima de las
     tres. (Sin MIS, la banda de L3 tendría σ varias veces mayor.)
3. **Visual (512 spp)**: tres sombras de la esfera con dureza creciente — L1 produce penumbra
   ancha y suave; L3, una sombra pequeña y dura. Sin fireflies masivos alrededor de L3.
4. Las tres luces se ven en el techo con su tamaño relativo correcto (L1 domina visualmente el
   techo aunque las tres emiten la misma potencia).

## Persistencia

- Sin ADR. Captura AITL al cerrar; si el criterio de equilibrio MIS falla, NO entregues la escena
  como "mala": el hallazgo es una regresión del integrador — repórtalo con las σ medidas (es
  exactamente el propósito de esta escena).
