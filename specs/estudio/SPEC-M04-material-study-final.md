# SPEC-M04 — Render final: ALUMINIUM material study (imagen objetivo)

## Meta

- **ID**: SPEC-M04 · **Ola**: 6 · **Fase roadmap**: F4 (cierre del hito visual)
- **Dependencias**: M01 + M02 + M03 (todas aterrizadas). Deseable B04 (vk-compute) para iterar
  rápido, pero el entregable es del backend CPU (fuente de verdad).
- **Referencia visual**: `specs/estudio/ref/target-material-study.png` (estudio de material
  "Aluminium" — 5 shader balls: polished, directional, oxidized, sandblasted, anodized)
- **Toca código**: NO — solo JSON + renders (si algo falta, repórtalo; no improvises código)
- **Rama sugerida**: `feat/m04-material-study` · **Tamaño**: medio (½–1 sesión, dominada por tiempos de render)

## Objetivo

Componer `scenes/material-study.json` y producir el render final 1920×1080 que replica la
LECTURA de la imagen objetivo: cinco shader balls de aluminio en fila sobre ciclorama de estudio,
cada una con un acabado distinto, highlights de softbox, sombras suaves y fondo degradado.

**No-objetivos**: el texto/tipografía del cartel (título y fichas de parámetros se añaden fuera
del motor, o no se añaden); igualdad píxel a píxel con el target (es una referencia de dirección
de arte, no un golden).

## Requisitos

1. **Escena** (`scenes/material-study.json`, partiendo de `estudio-base.json` de M03):
   - 5 instancias del shader ball (`scenes/assets/shaderball.obj`, M01) en fila sobre el suelo
     del ciclorama: x = −3.0, −1.5, 0, 1.5, 3.0 · `rotate_y` ≈ 15° todas (mismo ángulo, como el
     target) · escala uniforme para que cada bola mida ≈1.1 m de alto.
   - Materiales (M02, tabla de partida — CALIBRA contra el target y documenta valores finales):
     izq→der `polished`, `directional` (anisotropy 0.8, rotation 90), `oxidized`, `sandblasted`,
     `anodized` (azul). Peana: puede compartir material de la bola (como el target) — si M01
     entregó la peana como sub-malla separada, mejor; si no, material único por instancia.
   - Cámara: a la altura de las bolas, ligeramente baja y frontal
     (sugerido: `position [0, 1.05, 6.2]`, `look_at [0, 0.95, 0]`, `fov_y 24` — teleobjetivo
     suave como el target), `defocus_angle 0.4`, `focus_dist 6.2` (DoF sutil).
   - `render`: 1920×1080, spp final ≥ 1024, `max_depth 24`, `film {exposure: ajustar, tonemap: "aces"}`.
2. **Proceso en dos calidades**:
   - **Draft** 960×540 @ 128 spp para iterar composición/calibración (a tu scratchpad).
   - **Final** 1920×1080 @ ≥1024 spp → `renders/material-study.png`. Reporta el tiempo de
     render y el comando exacto.
3. **Calibración dirigida** (compara con el target lado a lado):
   - El highlight del softbox debe leerse rectangular y alargado en polished/anodized.
   - directional estira el highlight PERPENDICULAR al cepillado — juega con `rotation` 0/90 y
     documenta cuál replica el target.
   - oxidized y sandblasted se distinguen: oxidized más oscuro (F0 menor), sandblasted más claro
     y granulado fino.
   - Fondo: degradado radial suave, más luminoso tras las bolas, viñeta en las esquinas.

## Restricciones

- Solo JSON/renders. Si el resultado delata un bug del motor (fireflies del conductor, terminador
  de sombra en la malla, aliasing del ciclorama), **repórtalo con crop de evidencia** y regístralo
  como memoria — NO lo parches tú.
- Respeta la regla de luces quad + emisión unidireccional.

## Entregables

1. `scenes/material-study.json` (con comentario-cabecera JSON `"_notes"` documentando la
   calibración final de materiales/exposición vs. la tabla de M02).
2. `renders/material-study.png` (final) + `renders/material-study-draft.png` (el último draft).
3. Actualización de la galería del `README.md` del repo con la imagen final.

## Aceptación y verificación

1. Lado a lado con `specs/estudio/ref/target-material-study.png`: un observador identifica SIN
   leyenda cuál bola es cuál acabado (los 5 se distinguen entre sí).
2. Sin fireflies visibles a 100% de zoom; sin NaN (luminancia media finita, en [0.30,0.55]).
3. El render final sale del backend CPU con semilla fija documentada (reproducible bit a bit
   si B01 aterrizó).
4. Tiempo de render y spp reportados; si >2 h en esta máquina, reporta y entrega 1280×720 con
   el mismo spp (la resolución es negociable, el ruido no).

## Persistencia

capture-session + memorias (project `ray-tracer-learning`): calibración final de los 5 materiales
(valores exactos), receta de cámara/luces, y cualquier bug del motor destapado. Publica
`publish_event {type: "task_done", task_key: "SPEC-M04"}` al cerrar: es el hito visual de la ola.
