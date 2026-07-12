# 16. Integrador iterativo con MIS de dos muestras, emisión unidireccional y RR sobre throughput

Date: 2026-07-11
Status: Aceptada (supersede la implementación de 0014 y 0015)

## Context

Una auditoría del integrador (Cornell Box a 800 spp con ruido inaceptable) encontró:

1. **Coseno faltante**: el estimador usaba `f·L/p` en vez de `f·cosθ·L/p` ⇒ sesgo de 2× por
   rebote difuso (white furnace daba `2a`; luminancia media 0.478 vs 0.254 del PT de referencia)
   y fireflies en direcciones rasantes.
2. **Emisión bidireccional**: `DiffuseLight::emitted()` ignoraba `front_face`; el NEE contra la
   cara trasera de la lámpara (a 1 unidad del techo) diverge como 1/d² ⇒ speckle en toda la imagen.
3. **Estimador one-sample (mixture 50/50)** de 0014: más varianza que NEE explícito y sesgo 2×
   con lista de luces vacía (denominador `0.5·p_bsdf` sobre dirección BSDF pura).
4. **Ruleta Rusa de 0015**: probabilidad basada en el albedo local (mata 55% de caminos por
   rebote en paredes oscuras) en vez del throughput acumulado del camino.
5. La formulación recursiva impedía RR correcta y no se traduce a GPU (F5/F6).

## Decision

Reescribir `Camera::ray_color` como **bucle iterativo con throughput explícito** (`β = Π f·cosθ/pdf`):

1. El integrador aplica siempre `|cosθ|`; `Material::eval()` devuelve solo la BSDF `f`.
2. **MIS de dos muestras**: NEE con shadow ray de visibilidad en cada rebote difuso
   (`f·cosθ·Le·w/p_light`, con `p_light` en ángulo sólido vía el Jacobiano `d²/(cosθ_l·A)`)
   + rebote BSDF cuya emisión al impactar una luz se pondera con **power heuristic** (β=2).
   Tras rebotes delta (especulares) el peso de la emisión es 1.
3. **Emisión unidireccional**: `Material::emitted(const HitRecord&)` (cambio de firma) y
   `DiffuseLight` retorna 0 en la cara trasera.
4. **Ruleta Rusa estilo PBRT**: desde el rebote 4, solo si `max(β) < 1`, con probabilidad de
   supervivencia `max(0.05, max(β))`; la terminación de caminos brillantes queda en `max_depth`.
5. `background` es configurable (miembro público de `Camera`, clave `background` en el JSON);
   la salida por defecto de la CLI vuelve a **PPM** (`.png` disponible vía `-o`).

Tests nuevos (`tests/unit/test_integrator.cpp`): white furnace (esfera lambertiana en entorno
constante ⇒ exactamente `a·L`), reciprocidad de Helmholtz, `∫pdf dω = 1`, `f·cos/pdf == albedo`,
consistencia `sample()/pdf()` del Quad contra fuerza bruta, y partición de la unidad del
power heuristic.

## Consequences

- Estimador insesgado y consistente con la ecuación de renderizado. En Cornell 800 spp:
  fireflies 11.6% → 0.02% de píxeles; σ en penumbra 0.124 → 0.035; σ en pared 0.109 → 0.011.
- Las imágenes golden previas quedan invalidadas (eran ~2× más brillantes por el sesgo).
- El bucle iterativo es el prerrequisito directo del backend GPU y de extraer `Integrator`.
- Cambio de interfaz: `emitted(float,float,Point3)` → `emitted(const HitRecord&)`.
- Deuda registrada: `Metal` con `fuzz>0` sigue tratándose como delta (pdf 0 heredada);
  RNG sin semilla (invariante 5) pendiente para el `Sampler` de F4.
- Las cáusticas siguen ruidosas por diseño (limitación del PT unidireccional); se decidió NO
  adoptar BDPT/MLT (fuera de alcance) y diferir denoising a un ADR futuro.
