# SPEC-I02 — Escenas interactivas (diseñadas para rayo view)

## Meta

- **ID**: SPEC-I02 · **Ola**: 5 · **Fase roadmap**: F6
- **Dependencias**: B06 (viewer); I01 deseable (presets de cámara los consume I01)
- **ADRs relevantes**: 0005 (schema/versionado) · **ADR nuevo: NO** (la extensión de schema es aditiva y opcional; si el formato de presets genera debate, ADR corto)
- **Toca código**: JSON + `tools/` (variante del generador de E06); `src/` solo si el parser
  necesita tolerar la clave nueva (hoy ya ignora claves desconocidas — verificado)
- **Rama sugerida**: `feat/i02-escenas-interactivas` · **Tamaño**: pequeño-medio (1 sesión)
- Hereda el gate de entorno de B06 para VERIFICAR (las escenas en sí se pueden escribir sin GPU).

## Objetivo

Tres escenas pensadas para sesión interactiva — recorrerlas, no fotografiarlas — más la
convención `camera_presets` que I01 muestra en su panel. Las escenas offline (E01–E06) se juzgan
por una imagen; estas se juzgan por cómo se sienten al navegarlas y qué demuestran en movimiento
(reflejos que cambian con el punto de vista, paralaje del DoF... lo que una foto no enseña).

## Requisitos

### Convención `camera_presets` (extensión aditiva del formato de escena)

Clave top-level opcional, ignorada por el parser offline (verificado: el parser actual descarta
claves desconocidas sin error — no rompe `validate`):

```json
"camera_presets": [
  { "name": "entrada", "position": [278, 278, -800], "look_at": [278, 278, 0] },
  { "name": "detalle-caja", "position": [150, 200, 100], "look_at": [350, 165, 300] }
]
```

Documéntala en `schemas/scene.schema.json` (propiedad opcional) y en un párrafo de
`docs/02-arquitectura.md` §Formato de escena o donde el repo documente el formato.

### Escena 1: `scenes/cornell-interactiva.json`

- Base: la Cornell canónica de E01 (12 quads de cajas incluidos, copiar de ahí) con **tres
  cambios para movimiento**: caja alta con `metal fuzz 0.1` (los reflejos al orbitar son el
  atractivo), esfera de vidrio `r 60` sobre la caja baja (`center [212, 225, 147]`), y 3–4
  `camera_presets` (entrada, detalle del metal, detrás de la luz, cenital).

### Escena 2: `scenes/museo-materiales.json`

- El barrido de E02 a **escala humana y en pasillo**: las 15 esferas de E02 (mismos materiales
  exactos) sobre pedestales-quad a lo largo de un corredor de 12 m (esferas r 0.5 a y=1.5, una
  cada 1.5 m alternando lados), piso/paredes/techo lambertian neutro, **luz quad cenital sobre
  cada pedestal** (15 luces chicas `emit [8,8,8]` de 0.6×0.6 — además estresa NEE con muchas
  luces, dato para el reporte). Presets: "entrada del pasillo", "fila metal", "fila vidrio".

### Escena 3: `scenes/campo-esferas-noche.json`

- Variante del generador de E06: añade flag `--noche` a `tools/gen-esferas.py` que (a) cambia
  `background` a `[0.02, 0.02, 0.05]`, (b) añade 6 "farolas": quads emisivos `0.8×0.8`
  horizontales a y=2.5 (`emit [12, 10, 6]`, mirando hacia abajo) en posiciones fijas
  documentadas en el script, p. ej. anillo de radio 6 alrededor del origen cada 60°, (c) sube
  `defocus_angle` a 0 (en interactivo el DoF marea). Regenerar determinista (misma semilla 7).
- **Solo quads como farolas** — las esferas emisivas siguen vetadas (no muestreables por NEE
  hasta B01d; y aun con B01, verifica antes de usarlas).

## Restricciones

- Las tres escenas deben seguir siendo renderizables OFFLINE (`rayo render`) — el formato es uno
  solo; `validate` OK es criterio duro. Sin claves nuevas aparte de `camera_presets`.
- No modifiques las escenas E01/E02/E06 originales: estas son archivos nuevos (y la variante
  nocturna sale del generador, no de editar el JSON generado a mano).

## Entregables

1. Las 3 escenas + `tools/gen-esferas.py` con `--noche`.
2. `schemas/scene.schema.json` + doc del formato con `camera_presets`.
3. Renders offline de cortesía de las 3 (spp 64, para el catálogo `renders/`).
4. Reporte: FPS de cada escena en el viewer, qué preset luce mejor, y comportamiento del NEE
   con 15 luces (museo) — ¿converge razonable o pide mejor muestreo de luces? (dato para ADR futuro).

## Aceptación y verificación

1. `./build/rayo validate` OK en las tres (con `camera_presets` presente).
2. `rayo render` offline de las tres produce imágenes coherentes (sin negro, sin fireflies
   masivos) — los renders de cortesía lo evidencian.
3. En el viewer: cornell-interactiva ≥ 30 FPS 720p; museo navegable de punta a punta sin
   validation errors; campo nocturno con pozas de luz visibles bajo cada farola.
4. Presets: seleccionarlos en el panel (I01) salta a la pose y re-converge; con I01 ausente,
   la clave simplemente no rompe nada.
5. `gen-esferas.py --noche` es determinista (dos corridas → `diff` limpio) y NO cambia la salida
   sin `--noche` (byte-idéntica a la de E06).

## Persistencia

- AITL: FPS por escena y el hallazgo de NEE con 15 luces. Si `camera_presets` requirió debate de
  formato, ADR corto; si no, con la doc del schema basta.
