# SPEC-M05 — Mallas externas robustas + render clay de estudio

## Meta

- **ID**: SPEC-M05 · **Ola**: 6 · **Fase roadmap**: F4 (mallas, segunda entrega)
- **Dependencias**: M01 (primitiva Triangle + loader OBJ base + ciclorama), B02 (BVH). M03 deseable
  (mejora el look), no bloqueante.
- **Referencia teórica**: pbr-book 4ed §6.5–6.6; **referencias visuales** (en `specs/estudio/ref/`):
  `ref-clay-dragon.png` (escultura alto-poly, clay de estudio), `ref-book-lowpoly.jpg`
  (libro low-poly sombreado suave).
- **Toca código**: SÍ — `src/scene_io` (loader), `tools/`; `src/core` solo si el BVH necesita ajuste
- **Rama sugerida**: `feat/m05-mallas-externas` · **Tamaño**: medio-grande (1 sesión)
- Lee primero `specs/README.md`.

## Objetivo

Que CUALQUIER OBJ de stock (cgtrader/turbosquid/sketchfab) caiga en `scenes/assets/external/` y
renderice sin cirugía manual: el loader de M01 se endurece para el mundo real (quads, índices
negativos, grupos, normales ausentes o rotas, 100k–1M triángulos) y se define el **render clay
de estudio** — el look de las referencias — como escena reutilizable de presentación de modelos.

**No-objetivos**: texturas UV/mapas (siguiente entrega — `vt` se PARSEA y se guarda, pero no se
usa), .mtl, FBX/STL/glTF, decimación/subdivisión, instancing con memoria compartida.

## Requisitos

1. **Endurecer el loader OBJ** (sobre el de M01):
   - Caras de N vértices → triangulación en abanico (no solo quads).
   - **Índices negativos** (relativos al final, los usa Blender al exportar selecciones) e
     índices `v/vt/vn` con cualquier combinación (`v`, `v/vt`, `v//vn`, `v/vt/vn`).
   - `o`/`g`: registra los grupos y expón `"group": "<nombre>"` opcional en el shape JSON para
     cargar solo una parte del archivo (default: todo).
   - Normales: si faltan o hay índices `vn` inconsistentes, recomputa por promedio de caras
     ponderado por área (M01). **Umbral de arista dura**: si el ángulo diedro entre caras
     supera `hard_edge_deg` (default 40°), NO promedies a través de esa arista — el libro
     low-poly de referencia se arruina con normales promediadas en los cantos.
   - Malla degenerada (triángulos de área 0, vértices duplicados): descártalos con WARN contado,
     nunca crash.
   - Presupuesto: cargar 500k tris < 5 s; el render es problema del BVH (B02).
2. **Normalización de colocación** (opcional por shape, default off):

```json
{ "shape": { "type": "mesh", "path": "scenes/assets/external/dragon.obj",
             "group": null, "normalize": { "height": 1.2, "floor": true, "center_xz": true },
             "translate": [0,0,0], "scale": 1.0, "rotate_y": 0, "hard_edge_deg": 40 } }
```

   `normalize` escala el modelo a `height` metros, apoya su AABB en y=0 (`floor`) y centra en XZ
   — los OBJ de stock traen unidades arbitrarias (mm, pulgadas) y esto evita el ciclo
   render-a-ciegas → reescala.
3. **Generador de prueba** `tools/gen-book.py`: libro low-poly como el de la referencia
   (caja redondeada, lomo curvo, bloque de páginas cóncavo con estrías — ~2-5k tris, normales
   con aristas duras en los cantos) → `scenes/assets/book.obj`. Garantiza aceptación SIN depender
   de descargas externas.
4. **Escena clay** `scenes/clay-studio.json` (reutiliza el set de M03 si aterrizó; si no,
   ciclorama de M01 + key/fill/rim de quads):
   - Material clay: lambertian `[0.82, 0.78, 0.72]` (arcilla cálida de las referencias).
   - Dos variantes en la misma escena o dos JSON: (a) `book.obj` normalizado a 0.35 m,
     (b) el modelo externo que haya en `scenes/assets/external/` (si el directorio está vacío,
     usa el shaderball de M01 como sustituto y repórtalo).

## Restricciones

- Invariante 1: todo el parsing en `scene_io`; core solo ve buffers ya saneados.
- Los WARN del loader van a stderr con conteo agregado (no uno por triángulo degenerado).
- No commitees OBJ externos con licencia dudosa: `scenes/assets/external/` entra al `.gitignore`
  (los generados por tools/ SÍ se commitean).

## Entregables

1. Loader endurecido + tests (`tests/unit/test_obj_loader.cpp`): fixture OBJ inline con quads,
   índices negativos, `v//vn`, grupos, caras degeneradas; test del umbral de arista dura
   (cubo: 12 tris, normales de cara, NO esfera de normales promediadas).
2. `tools/gen-book.py` + `scenes/assets/book.obj`.
3. `scenes/clay-studio.json` + `renders/clay-book.png` (1280×720, ≥512 spp) y, si hay modelo
   externo disponible, `renders/clay-external.png`.
4. `.gitignore` actualizado (`scenes/assets/external/`).

## Aceptación y verificación

1. Tests del loader en verde (incluye el fixture con TODAS las variantes de índice).
2. `renders/clay-book.png`: el libro se lee como la referencia — cantos NÍTIDOS (aristas duras),
   caras planas sin banding, sombra suave de contacto, fondo degradado del ciclorama.
3. Un OBJ de stock real (o el shaderball como sustituto) renderiza con `normalize` sin ajuste
   manual de escala: altura final = la pedida ±1%.
4. 500k tris cargan <5 s y renderizan sin explosión de memoria (reporta pico RSS aproximado).

## Persistencia

capture-session + memorias vía MCP (project `ray-tracer-learning`): variantes de OBJ reales que
rompieron el loader (guarda el fragmento mínimo reproducible), el umbral de arista dura elegido y
por qué, y tiempos de carga/render por tamaño de malla. `claim_task`/`publish_event` como dicta
el README de specs.
