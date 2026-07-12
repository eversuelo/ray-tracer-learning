# 19. Mallas trianguladas (TriangleMesh compartida) y loader OBJ en scene_io

Date: 2026-07-12
Status: Propuesta

## Context

SPEC-M01 (Ola 6, fase F4 segunda mitad) pide que el motor renderice mallas trianguladas cargadas
desde OBJ, con normales suaves interpoladas, aceleradas por el BVH de ADR-0018 — la base geométrica
del estudio de materiales (M03/M04) y de las mallas externas (M05).

Restricciones que condicionan el diseño:

- Invariante 1: `core` no hace I/O; el parsing de OBJ no puede vivir ahí.
- Invariante 2: el parser no ramifica por tipo concreto; toda figura se registra en `ShapeFactory`.
  Pero el creator de una malla necesita leer disco — no puede registrarse desde `core`.
- Una malla de ~20k triángulos es inrenderizable con barrido lineal: debe entrar al BVH siempre.
- `ParamSet` (ADR-0017) solo transportaba números; una malla necesita un parámetro de texto (`path`).
- Sin dependencias nuevas (tinyobjloader queda como mejora futura).

## Decision

1. **`src/core/triangle.hpp`** (patrón pbrt §6.5): `TriangleMesh` posee los buffers
   `positions/normals/indices`; cada `Triangle : Hittable` referencia la malla
   (`shared_ptr<const TriangleMesh>`) y tres índices — no copia vértices. Intersección
   Möller–Trumbore; el test de paralelismo usa el mismo umbral que el denominador de `Quad` (1e-8):
   el épsilon 1e-4 del core gobierna offsets de rayo y pad de Aabb, no el determinante.
2. **Normales**: la geométrica (`cross(e1,e2)`) fija `front_face` y la orientación; si la malla trae
   normales de vértice, la de shading es su interpolación baricéntrica, orientada al hemisferio de la
   geométrica ya volteada. Si el OBJ no trae `vn`, el loader las computa promediando normales de cara
   ponderadas por área (acumulando el `cross` sin normalizar, cuya longitud es 2·área).
3. **La malla se compila a su propio `Bvh`**: el creator devuelve `Bvh(mesh_triangles(mesh))`. Como
   `Bvh` es un `Hittable` composite (ADR-0018), el BVH del mundo la acota como una primitiva y el
   recorrido desciende a sus triángulos — no existe camino de código sin BVH.
4. **Loader OBJ propio y mínimo** en `src/scene_io/obj_loader.{hpp,cpp}`: `v`, `vn`, `f` (tokens
   `v`, `v/vt`, `v//vn`, `v/vt/vn`; triangulación en abanico). `vt`/`.mtl`/grupos/índices negativos
   quedan para SPEC-M05. Transformación `scale → rotate_y → translate` horneada en los vértices al
   cargar (sin matriz en runtime); las normales solo rotan.
5. **Registro desde scene_io**: `register_scene_io_types()` (llamada por el parser junto a
   `register_builtin_types`) registra `"mesh"` en la `ShapeFactory` — el creator con I/O vive en la
   capa que ya puede hacer I/O, y el parser sigue sin ramificar por tipo. `ParamSet` gana parámetros
   de texto (`set_string`/`string`).
6. **Prohibido material emisivo en `mesh`** (error claro del creator): `Triangle` hereda `pdf()==0`
   de `Hittable`; una malla emisiva entraría al NEE con densidad nula y sesgaría el estimador.
   Se levantará cuando exista muestreo de área de triángulos (fuera de alcance).
7. **Assets procedurales committeados**: `tools/gen-shaderball.py` (sólido de revolución: esfera
   r=0.5 en (0,0.95,0), cinturón ecuatorial 88°–108°, recorte a 145° con tallo cónico, peana de dos
   discos 0.42/0.34; ~21k triángulos, normales analíticas suaves y duras por duplicación de
   vértices) y `tools/gen-cyclorama.py` (perfil suelo 12×8 m → curva r=1.5 m/24 seg → pared 5 m,
   extruido en X, normales analíticas). Python 3 puro; los OBJ generados van a `scenes/assets/`.

## Consequences

- `rayo` renderiza el contrato JSON `{"shape": {"type": "mesh", "path": ..., "translate": ...,
  "scale": ..., "rotate_y": ...}}` (schema sincronizado). Escena smoke:
  `scenes/m01-shaderball-smoke.json` → `renders/m01-shaderball-smoke.png`.
- Rendimiento verificado: la escena con la malla de 21k triángulos (800×450 @ 128 spp) renderiza en
  13.6 s frente a 21.7 s de `cornell-canonica` a igual spp y nº de píxeles — el BVH anidado funciona
  (criterio de aceptación ≤10× superado con margen).
- La banda del cinturón y la peana introducen vértices duplicados intencionales (aristas duras);
  M05 añadirá el umbral de arista dura para mallas externas que no vengan preparadas.
- El loader rechaza OBJ malformados con error de línea (`path:línea: motivo`), sin crash.
- Deuda asumida: el promedio de normales del loader mezcla `vn` del archivo con normales de cara
  cuando un token no trae índice de normal; suficiente para los assets propios, se endurece en M05.
