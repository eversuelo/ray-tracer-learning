# 14. Next Event Estimation (NEE) con Multiple Importance Sampling (MIS)

Date: 2026-07-11
Status: Superseded (implementación reemplazada por ADR-0016; la motivación NEE+MIS sigue vigente)

## Context

El path tracing clásico ("ciego") depende del azar para que un rayo golpee una fuente de luz (Tema 3, Iluminación Directa). Esto genera un alto grado de ruido ("luciérnagas") en espacios cerrados o con luces pequeñas, como comprobamos en la caja de Cornell.
Requerimos implementar muestreo explícito de luces (Next Event Estimation, Tema 6) para calcular la iluminación directa sin depender de la suerte.

Requisitos teóricos clave:
1. Las luces de área (`Quad`) deben poder ser muestreadas (elegir un punto aleatorio sobre su superficie) y proveer su función de densidad de probabilidad (PDF).
2. Los materiales difusos (`Lambertian`) deben evaluar la luz recibida (BSDF evaluation) y emitir su propia PDF direccional.
3. Para evitar que los materiales especulares (espejos, cristal) se corrompan (ya que no tienen PDF válida para una dirección forzada), y para reducir la varianza en materiales rugosos, debemos combinarlos de forma robusta.

## Decision

1. **Abstracción de Muestreo**: Introdujimos las estructuras `ShapeSample` y `BsdfSample` (según `docs/02-arquitectura.md`), y añadimos los métodos virtuales `sample()` y `pdf()` a `Hittable`, `HittableList` y `Quad`.
2. **Material PDF & Eval**: Ampliamos la clase `Material` con `pdf()` y `eval()`. En `Lambertian` implementamos un muestreo por coseno del hemisferio.
3. **MIS en Integrador**: Modificamos `Camera::ray_color` para emplear Multiple Importance Sampling (MIS).
   - Mezclamos dos estrategias al 50%: muestrear la luz (`p_light`) y muestrear el BSDF (`p_bsdf`).
   - El integrador divide la evaluación en dos: calcula el factor MIS de forma unificada si la superficie es difusa, y realiza un *fallback* a path tracing clásico para materiales con PDF=0 (especulares).

## Consequences

- **Positivas**: El ruido en las sombras suaves se reduce varios órdenes de magnitud con la misma cantidad de muestras (SPP), ya que cada rayo evalúa su conexión a la luz matemáticamente en lugar de probabilísticamente.
- **Negativas**: El costo por cada rayo aumenta ligeramente (se calcula una intersección extra de sombra y se evalúa el MIS), pero el *speedup* perceptual lo compensa abrumadoramente.
- **Arquitectura**: Los materiales especulares siguen funcionando correctamente al omitir el paso NEE directo de forma natural cuando su PDF reporta 0.
