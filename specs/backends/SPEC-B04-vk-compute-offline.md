# SPEC-B04 — Backend vk-compute: path tracer offline en GPU

## Meta

- **ID**: SPEC-B04 · **Ola**: 3 · **Fase roadmap**: F5
- **Dependencias**: B01 (semillas/settings), B03 (vk_common) · deseable B02 (BVH para aplanar) · **Bloquea**: B05
- **ADRs relevantes**: 0002, 0003 (compilación de escena), 0016 (integrador de referencia) · **ADR nuevo: SÍ** (layout GPU + RNG GPU)
- **Toca código**: SÍ (`src/backends/vk_compute/`, `shaders/`, `cli`) · **Rama sugerida**: `feat/b04-vk-compute` · **Tamaño**: muy grande (2–3 sesiones)
- Hereda el **gate de entorno de B03**. Lee `docs/02-arquitectura.md` §"Paridad CPU/GPU y duplicación controlada" — es la sección que gobierna esta spec.

## Objetivo

Implementar el segundo backend "foto": `rayo render escena.json --backend vk-compute` produce la
misma imagen (estadísticamente) que el backend CPU, trazando en un compute shader (megakernel).
El CPU sigue siendo la fuente de verdad (invariante 4); este backend existe para velocidad y
para la comparativa CPU/GPU de la tesis.

## Requisitos

### Compilación de escena (ADR-0003)

`vk_compute::compile(Scene)` → representación plana en SSBOs:

- Arrays de esferas (`centro, radio, mat_id`), quads (`Q, u, v, w, normal, D, area, mat_id`),
  materiales (struct etiquetada: tipo + albedo/fuzz/ior/emit), índices de luces.
- BVH lineal (aplanado del BVH de B02: nodos en array con offsets, recorrido con pila en el
  shader). Si B02 no aterrizó aún, intersección lineal con nota explícita en el reporte (la
  paridad no depende de la aceleración).
- Alineación std430: valida los offsets con `static_assert`/tests host-side (clásica fuente de
  imágenes corruptas).

### Megakernel (GLSL compute, `shaders/pathtrace.comp`)

- **Espejo del integrador CPU** (ADR-0016): bucle iterativo con throughput, NEE con MIS de dos
  muestras (power heuristic), emisión unidireccional, ruleta rusa sobre throughput. Misma
  estructura y **mismos nombres de funciones y constantes** que el C++ (política de duplicación
  controlada de docs/02: cambiar una BSDF = tocar ambos lados en el mismo PR).
- RNG GPU: PCG/xorshift por píxel con `semilla = f(seed_global, x, y)` — misma función de hash
  que B01a si es razonable; los streams no serán idénticos a los del CPU (documentarlo en el
  ADR: la paridad es estadística, no de bits).
- **Dispatch por lotes**: `spp` en tandas (push constant `sample_offset`) acumulando en un buffer
  float RGBA — evita timeouts del driver (TDR) en escenas pesadas y habilita progreso.
- Readback al `Film` de core y escritura por la ruta existente (PNG/PPM): el tonemap/sRGB ocurre
  UNA vez, en el mismo lugar que el CPU (invariante 6; no hagas sRGB en el shader).

### CLI

- Registro `"vk-compute"` en el registry (B02); `rayo info --backends` lo lista según
  `vk_available()`; error legible si se pide sin soporte.

## Restricciones

- Invariante 1 (core sin Vulkan), 3 (Scene agnóstica: TODO lo GPU vive en el compile), 4, 5, 6.
- Sin ray tracing pipeline ni ray queries aquí — esto es compute puro (eso es B06).

## Entregables

1. `src/backends/vk_compute/` + `shaders/pathtrace.comp` (+ includes GLSL compartidos).
2. Tests host-side de layout (offsets std430) y de compile (una escena con N objetos produce
   buffers del tamaño esperado).
3. ADR nuevo: layout de escena en GPU, RNG GPU, estrategia de lotes/TDR.
4. Reporte con la primera comparativa CPU vs GPU (tiempos + luminancia media, corpus abajo).

## Aceptación y verificación

1. Compila limpio; validation layers en silencio durante un render completo.
2. **Sanidad visual**: cornell.json y E01 a 600×600 @ 200 spp GPU — inspección contra el render
   CPU: misma iluminación, sombras y colores (el ruido difiere). Nada de imagen espejada
   (Y-flip mal absorbido), colores lavados (doble sRGB) ni negro (layout roto) — los tres bugs
   típicos. Guarda ambos PNG en `renders/` con sufijos `-cpu`/`-gpu`.
3. **Métrica gruesa** (la fina llega en B05): |luminancia_media_GPU − CPU| ≤ 0.01 en cornell,
   E01, E02 y E03 a 200 spp.
4. **White furnace GPU**: la escena furnace de `tests/unit/test_integrator.cpp` portada a un
   render GPU 64×64 — media dentro de ±1 % del albedo (mismo criterio que el test CPU).
5. Speedup documentado (no es criterio pasa/falla, es dato): tiempo GPU vs CPU multihilo en E06.

## Persistencia

- ADR obligatorio. AITL: GPU/driver + números de la comparativa (insumo directo de la tesis).
- Actualiza CLAUDE.md ("Estado actual": F5 en curso/completa, comandos con `--backend vk-compute`).
