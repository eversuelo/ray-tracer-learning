# SPEC-B02 — BVH + backend CPU formal (OfflineRenderer multihilo)

## Meta

- **ID**: SPEC-B02 · **Ola**: 3 · **Fase roadmap**: F4 (mitad estructural: BVH; las mallas OBJ quedan fuera)
- **Dependencias**: B01 (semillas — sin ellas no hay criterio de equivalencia) · **Bloquea**: B05
- **ADRs relevantes**: 0002 (backends), 0003 (compilación de escena), 0005 (hittable) · **ADR nuevo: SÍ** (estrategia BVH + threading)
- **Toca código**: SÍ (`core`, `backends/cpu`, `cli`) · **Rama sugerida**: `feat/b02-bvh-cpu` · **Tamaño**: grande (1–2 sesiones)
- Lee primero `specs/README.md`, `docs/02-arquitectura.md` (§Interfaces clave, §Flujo de datos) y CLAUDE.md invariantes 3–5.

## Objetivo

Dos movimientos que van juntos porque comparten el mismo criterio de aceptación (el benchmark E06):

1. **BVH**: aceleración de intersecciones en `core` (es dominio, no backend — el BVH con punteros
   es la representación que el backend CPU elige al *compilar* la escena, ADR-0003).
2. **Backend CPU formal**: extraer el bucle de render de `Camera`/`main` a `backends/cpu`
   implementando el puerto `OfflineRenderer` de `docs/02-arquitectura.md`, multihilo por tiles.

## Requisitos

### BVH

- Prerrequisito: `bounds() -> Aabb` en `Hittable` y sus derivados (`Sphere`, `Quad`,
  `HittableList`). Si `rt::math` no tiene `Aabb` con intersección rayo-caja robusta (slabs),
  añádela con tests (está prevista desde F0).
- Construcción: split por mediana sobre el eje mayor (SAH opcional — si lo haces, al ADR).
  Recorrido **iterativo** con pila explícita (sin recursión profunda).
- El BVH es un `Hittable` más (composite): el integrador no se entera de su existencia.
- Nota importante: los quads "infinitamente delgados" producen Aabb degenerados — engorda el
  slab con un épsilon (patrón RTNW `pad()`).

### Backend CPU formal

- Puerto exacto (de docs/02): `RenderResult render(const Scene&, const RenderSettings&, ProgressFn)`
  con `RenderSettings{width, height, spp, seed}`. El `cli` construye settings desde JSON+flags
  (B01e) y resuelve el backend por nombre en el registry (`"cpu"` default).
- Multihilo por tiles (p. ej. 32×32) con `std::thread`/`hardware_concurrency()`:
  - **Determinismo independiente del nº de hilos**: la semilla por píxel viene de
    `f(seed, x, y)` (B01a), y cada tile escribe en su región del Film sin compartir estado ⇒
    el resultado debe ser byte-idéntico con 1 o N hilos. Esto es criterio de aceptación, no
    aspiración.
- `Camera` queda como generador de rayos + parámetros; el bucle de píxeles/muestras vive en el
  backend. El integrador (lógica de `ray_color` según ADR-0016) se mueve a `core` como unidad
  invocable por el backend — NO dupliques su lógica.

## Restricciones

- Invariante 1: el BVH y el integrador viven en `core` sin I/O; el threading vive en `backends/cpu`.
- Invariante 4: este backend ES la referencia — trato de máxima corrección, nada de "fast math".
- No rompas el build manual: actualiza la línea g++ en CLAUDE.md/specs/README.md con los .cpp nuevos.

## Entregables

1. `src/core/` (Aabb si falta, BVH, integrador extraído) + `src/backends/cpu/` + registro en CLI.
2. Tests unitarios: Aabb (slabs, casos degenerados), BVH (misma lista de hits que HittableList
   lineal en 1 000 rayos aleatorios con semilla), determinismo multihilo.
3. ADR nuevo: BVH (mediana vs SAH, recorrido iterativo) + política de tiles/threading.
4. Reporte con la tabla de benchmark (abajo).

## Aceptación y verificación

1. **Equivalencia**: para cornell.json y E01 con `--seed 7 --spp 32`, la imagen del backend nuevo
   con 1 hilo es **byte-idéntica** a la del código pre-refactor con la misma semilla (si el orden
   de consumo del RNG cambió inevitablemente, byte-idéntica consigo misma 1-hilo vs N-hilos y
   luminancia media |Δ| ≤ 0.005 vs pre-refactor — justifica en el ADR).
2. **Benchmark E06** (el criterio estrella): `scenes/campo-esferas.json` (800×450 @ 100 spp,
   misma semilla) — tiempo con BVH + multihilo ≥ **10×** más rápido que el baseline registrado
   por SPEC-E06 en `renders/render-log.csv`. Reporta también BVH-con-1-hilo para separar ambas
   ganancias. Si no llegas a 10×, reporta el factor real y el perfil (dónde se va el tiempo).
3. Escenas chicas (three-spheres) no se degradan más de 1.2× (overhead de construcción aceptable).
4. `rayo info --backends` lista `cpu`; `--backend cpu` explícito funciona.
5. Tests de 2 en verde; suite completa previa en verde.

## Persistencia

- ADR obligatorio. Actualiza "Estado actual" de CLAUDE.md (fase F4 estructural iniciada).
- AITL: registra los números del benchmark (baseline vs BVH vs BVH+MT) — son datos de la tesis.
