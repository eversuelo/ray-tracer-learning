# 18. BVH (split por mediana, recorrido iterativo) y backend CPU multihilo por tiles

Date: 2026-07-11
Status: Propuesta

## Context

SPEC-B02 (Ola 3, fase F4 estructural) pide dos movimientos acoplados por un mismo criterio de
aceptación (el benchmark E06):

1. **Aceleración de intersecciones**. El intersector era `HittableList`, un barrido lineal O(n)
   sobre todas las figuras por rayo. El benchmark oficial `scenes/campo-esferas.json` (≈468 esferas,
   800×450 @ 100 spp) tardaba **142.99 s** single-thread en esta máquina (registrado en
   `renders/render-log.csv` por SPEC-E06). Con path tracing (rayos primarios + NEE + rebotes) el
   coste es dominado por las intersecciones, así que O(n) por rayo no escala.
2. **Backend CPU formal**. El bucle de píxeles/muestras vivía dentro de `core::Camera::render`, que
   además invocaba el integrador (`ray_color`). Esto mezclaba tres responsabilidades (generar rayos,
   iterar el film, integrar radiancia) en `core`, e impedía tener el puerto `OfflineRenderer` de
   `docs/02-arquitectura.md` y el multihilo que exige el criterio de escala.

Invariantes en juego: 1 (core sin I/O ni backend), 3 (cada backend compila la Scene a su
representación), 4 (el CPU es la referencia de corrección), 5 (reproducibilidad con semilla explícita).

## Decision

### (a) `math::Aabb` — caja alineada a ejes con intersección por slabs

Se añade `Aabb` a `rt::math` (header-only), representada como tres `Interval` (un slab por eje).
La intersección rayo-caja usa el método de los slabs, **robusto ante rayos paralelos a un eje**
(`dir[a]==0 ⇒ t0/t1 = ±inf`, y las comparaciones con el intervalo lo resuelven; patrón RTNW/PBRT
§3.1.2). Constructores: por dos puntos (esquinas), por unión de dos cajas (nodos internos) y por tres
intervalos. `Interval` gana `size()` y `expand(delta)`.

**Pad de cajas degeneradas**: los quads son infinitamente delgados y producen un slab de grosor 0.
`Aabb` engorda todo eje más fino que `1e-4` (patrón `pad()` de RTNW) para que el slab test no
degenere. Esto también aplica a esferas de radio 0.

### (b) `bounds()` en `Hittable` y derivados

`Hittable::bounds() -> Aabb` pasa a ser **virtual pura**: toda figura debe saber acotarse (es
prerrequisito del BVH). La implementan `Sphere` (centro ± |radio| — una esfera de radio negativo,
truco RTOW de la esfera hueca, ocupa el mismo volumen), `Quad` (envolvente de las cuatro esquinas,
con el eje plano engordado por el pad) y `HittableList` (unión, con la `Aabb` vacía como identidad).

### (c) BVH en `core` (no en el backend)

El BVH es **dominio**, no backend: es la representación que el backend CPU elige al *compilar* la
Scene (invariante 3, ADR-0003). Es un `Hittable` composite — el integrador lo usa como cualquier otra
figura y no se entera de su existencia.

- **Construcción**: split por la **mediana posicional** sobre el **eje más largo** de la caja del
  nodo. Se usa `std::nth_element` sobre índices de primitiva ordenados por el centroide en ese eje;
  la partición es **posicional** (siempre en `begin + count/2`, independiente de los valores), lo que
  garantiza progreso aun con centroides coincidentes (sin bucle infinito) y una profundidad
  balanceada O(log n). La construcción recurre, pero con profundidad ~log₂(n) es segura.
- **SAH descartado por ahora**: la Surface Area Heuristic daría mejores árboles, pero añade
  complejidad (buckets, coste estimado) que no aporta al objetivo educativo de esta fase; el split
  por mediana ya cumple el criterio de 10×. SAH queda como candidato a ADR futuro si un benchmark lo
  justifica.
- **Layout plano + recorrido iterativo**: los nodos viven en un `std::vector` contiguo (no punteros
  por nodo). El recorrido es **iterativo con pila explícita** de índices (tamaño 64; cubre >10¹⁸
  primitivas con árbol balanceado), sin recursión en el camino caliente. Hoja: `left < 0` y
  `(first, count)` indexan un array de índices reordenado; leaf size = 2.
- El BVH **no** implementa `sample()/pdf()`: `world` no se muestrea (solo se interseca); las luces
  muestreables siguen en una `HittableList` (`scene.lights`), pequeña por diseño.

### (d) Integrador extraído a `core::PathIntegrator`

La lógica de `ray_color` + `sample_direct_light` (ADR-0016: NEE + MIS de dos muestras, emisión
unidireccional, Ruleta Rusa) se mueve **verbatim** de `Camera` a `core/integrator.hpp` como
`PathIntegrator::Li(...)`. Único cambio de firma: `background` pasa de miembro de `Camera` a
parámetro. `PathIntegrator` no tiene estado mutable ⇒ una instancia se comparte entre hilos.
`Camera` queda reducida a generar rayos (`get_ray`) + parámetros + `prepare()`.

### (e) Backend CPU formal (`backends/cpu`)

`CpuRenderer` implementa el puerto `OfflineRenderer`: `render(const Scene&, const RenderSettings&,
Film&, ProgressFn)`. Compila `scene.world` a un `Bvh` y ejecuta el bucle de píxeles/muestras
**multihilo por tiles de 16×16**:

- Un `std::atomic<int>` reparte tiles a `hardware_concurrency()` hilos (o `--threads N`).
- **Determinismo independiente del nº de hilos** (criterio de aceptación, no aspiración): la semilla
  por píxel es `f(seed, x, y)` con `pixel_index = y·width + x` — **la misma fórmula que el
  pre-refactor** — y cada tile escribe en su región disjunta del `Film` sin estado mutable
  compartido. Mismo `(escena, seed, spp)` ⇒ film byte-idéntico con 1 o N hilos.

### (f) CLI

`rayo render` gana `--threads N` (0 = auto; 1 = single-thread determinista, para separar la ganancia
de la estructura de la del paralelismo) y reporta el tiempo de render. El backend se resuelve por
nombre contra el registro (`cpu` por defecto).

## Consequences

**Equivalencia (criterio 1) — forma fuerte cumplida.** Con `--seed 7 --spp 32`, el render del backend
nuevo a 1 hilo es **byte-idéntico** (mismo md5) al del código pre-refactor para `cornell.json` y
`cornell-canonica.json` (E01). No hizo falta la tolerancia de luminancia: el orden de consumo del RNG
no cambió y el BVH devuelve el mismo hit más cercano que el barrido lineal (verificado en 1000 rayos
aleatorios, `tests/unit/test_bvh.cpp`).

**Benchmark E06 (criterio estrella) — superado.** 800×450 @ 100 spp, `--seed 7`, esta máquina
(i7-13700H, 20 hilos):

| Configuración | Tiempo | Speedup vs baseline |
|---|---|---|
| Lineal O(n), single-thread (baseline SPEC-E06) | 142.99 s | 1.0× |
| BVH, single-thread | 14.04 s | **10.18×** |
| BVH + multihilo (20 hilos) | ~4.29 s | **~33×** |

La estructura de datos sola ya cumple el 10×; el paralelismo añade ~3.3× más. El render de 1 hilo y
el de N hilos son byte-idénticos también en E06.

**Escenas chicas (criterio 3) — cumplido.** `three-spheres` (400×225 @ 50 spp, single-thread):
lineal 1.055 s vs BVH 1.216 s = **1.15×** de overhead (< 1.2×), con salida idéntica. El coste de
construir un BVH sobre pocas primitivas es despreciable frente al render.

**Deuda / limitaciones asumidas:**

- Split por mediana (no SAH): árboles subóptimos para distribuciones muy no uniformes.
- Leaf size fijo (2) y tile fijo (16×16): sin auto-tuning.
- No hay `intersect_p` dedicado para shadow rays; NEE usa el `hit` completo (rec descartado). Un
  `hit_p` que corte al primer impacto ahorraría trabajo en oclusión — candidato a optimización futura
  (invariante: perf después de corrección).
- La construcción del BVH es single-thread (irrelevante frente al tiempo de render en estas escalas).

## Referencias

- RTNW "Ray Tracing: The Next Week" — §Bounding Volume Hierarchies (Aabb, pad, BVH de punteros).
- PBRT 4ª ed. §3.1.2 (Aabb slab test) y §4.3 (BVH; SAH como mejora futura).
- ADR-0002 (backends), ADR-0003 (compilación de escena), ADR-0005 (Hittable), ADR-0016 (integrador).
