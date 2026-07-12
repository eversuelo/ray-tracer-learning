# SPEC-M01 — Mallas trianguladas + loader OBJ + shader ball procedural

## Meta

- **ID**: SPEC-M01 · **Ola**: 6 · **Fase roadmap**: F4 (segunda mitad: mallas; la primera mitad estructural es B02)
- **Dependencias**: B01 (semilla/factories/clamp), B02 (BVH — sin él una malla de 20k tris es inrenderizable)
- **ADRs relevantes**: 0002 (backends), 0005 (Hittable), 0016 (integrador) · **Referencia teórica**: pbr-book 4ed §6.5 *Triangle Meshes*, §7 *Primitives and Intersection Acceleration*
- **Toca código**: SÍ — `src/core`, `src/scene_io`, `tools/`
- **Rama sugerida**: `feat/m01-mallas-obj` · **Tamaño**: grande (1 sesión)
- Lee primero `specs/README.md`. Imagen objetivo de la ola: `specs/estudio/ref/target-material-study.png`.

## Objetivo

Que el motor renderice **mallas trianguladas** cargadas desde OBJ, con normales suaves
interpoladas, aceleradas por el BVH de B02 — y generar proceduralmente el **shader ball**
(bola de estudio de materiales) y el **ciclorama** que usan las specs M03/M04.

**No-objetivos**: glTF (después), texturas UV (la ola no las necesita: materiales uniformes),
instancing con transformaciones compartidas (cada instancia puede duplicar triángulos), subdivisión.

## Requisitos

1. **Primitiva `Triangle`/`TriangleMesh`** en `src/core` (patrón pbrt §6.5: la malla posee los
   buffers `positions/normals/indices`; cada triángulo referencia índices, no copia vértices).
   - Intersección Möller–Trumbore con épsilon consistente con el resto del core (1e-4).
   - **Normal de shading** = interpolación baricéntrica de normales de vértice si existen;
     si el OBJ no trae normales, calcula normales de vértice promediando caras adyacentes
     (ponderadas por área). Normal geométrica para offset del rayo; la de shading solo ilumina.
2. **Loader OBJ** en `src/scene_io` (parser propio mínimo: `v`, `vn`, `f` con triangulación en
   abanico de polígonos; ignora `vt`, materiales `.mtl`, grupos). NADA de dependencias nuevas:
   esta máquina no tiene red para FetchContent (tinyobjloader queda como mejora futura).
3. **Contrato JSON** (extiende el parser; registra en factory conforme invariante 2 si B01 aterrizó):

```json
{ "shape": { "type": "mesh", "path": "scenes/assets/shaderball.obj",
             "translate": [0, 0, 0], "scale": 1.0, "rotate_y": 0.0 },
  "material": { "...": "cualquier material existente" } }
```

   - Orden de transformación: `scale` → `rotate_y` (grados) → `translate`. Se aplica al cargar
     (bake en los vértices); no hace falta matriz en runtime.
   - `path` relativo al cwd (igual que el resto de la CLI).
4. **Generadores procedurales** (Python 3 puro, sin numpy — no hay en esta máquina) en `tools/`:
   - `tools/gen-shaderball.py [--segments 96] [--out scenes/assets/shaderball.obj]`:
     shader ball clásico simplificado, altura total ≈ 1.55, apoyado en y=0:
     esfera principal `r=0.5` centrada en `(0, 0.95, 0)`; **casquete ecuatorial** inferior
     recortado y sustituido por una banda biselada (el "cinturón" característico); **peana** =
     dos discos apilados (cilindros cortos `r=0.42/h=0.06` y `r=0.34/h=0.06`) bajo la esfera.
     Normales suaves en esfera/banda, duras en la peana. Objetivo ~15k–40k triángulos.
     Si la banda biselada resulta demasiado compleja, el **mínimo aceptable** es esfera + peana
     (repórtalo como desviación) — la silueta debe leerse como "bola de estudio de materiales".
   - `tools/gen-cyclorama.py [--out scenes/assets/cyclorama.obj]`: ciclorama infinito de estudio:
     suelo plano 12×8 m que curva (radio 1.5 m, 24 segmentos) hacia pared vertical de 5 m de
     alto. Normales suaves en la curva. Es la pieza que da el **degradado de fondo** del target.
5. Los `.obj` generados se commitean en `scenes/assets/` (son texto; regenerables).

## Restricciones

- Invariante 1: el loader OBJ vive en `scene_io`, NUNCA en `core`. `core` solo ve buffers.
- Invariante 5: nada aquí introduce RNG.
- La malla entra al BVH de B02 como cualquier `Hittable`; ningún camino de código "sin BVH".
- Una malla NO es muestreable por NEE (como las esferas emisivas): prohibido material emisivo
  en `mesh` hasta que exista muestreo de área de triángulos (fuera de alcance).

## Entregables

1. `src/core/triangle.hpp` (+ `.cpp` si aplica), loader en `src/scene_io/`, registro en parser/factory.
2. `tools/gen-shaderball.py`, `tools/gen-cyclorama.py`, y los dos OBJ en `scenes/assets/`.
3. Tests unitarios (`tests/unit/test_triangle.cpp`): Möller–Trumbore contra casos analíticos
   (golpe/fallo/arista), interpolación de normales, carga OBJ de un tetraedro inline.
4. `scenes/m01-shaderball-smoke.json`: shader ball lambertian 0.73 sobre ciclorama, luz quad
   cenital — y su render `renders/m01-shaderball-smoke.png` (800×450, 128 spp).

## Aceptación y verificación

1. `ctest` (o el runner manual documentado en README) en verde, incluidos los tests nuevos.
2. El render smoke muestra la bola con **sombreado suave sin facetas** (normales interpoladas)
   y el ciclorama SIN arista visible entre suelo y pared (degradado continuo).
3. Tiempo de render del smoke con BVH ≤ 10× el de `cornell-canonica.json` a igual spp/resolución
   (la malla no puede costar dos órdenes de magnitud — eso delataría BVH roto o ausente).
4. `./build/rayo validate scenes/m01-shaderball-smoke.json` OK; un `path` inexistente produce
   error claro (no crash).

## Persistencia

Al cerrar: `aitl capture-session --project ray-tracer-learning` + una memoria por hallazgo técnico
(`write_memory`, project `ray-tracer-learning`) — p. ej. la decisión de épsilon del offset con
normales de shading (shadow terminator), o el costo real del BVH sobre la malla. Si tu spec
cambió capacidades visibles, actualiza `CLAUDE.md → Estado actual` y propone ADR (siguiente
número libre REAL del ledger `docs/adr/`).
