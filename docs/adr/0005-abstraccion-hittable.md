# 5. Abstracción Hittable y Listas de Colisión

Date: 2026-07-11
Status: Aceptada

## Context
El motor debe ser capaz de procesar múltiples objetos de distintos tipos sin que la cámara sepa cuáles son.

## Decision
Se creó la interfaz `Hittable` y el contenedor `HittableList`. Cualquier objeto que pueda colisionar con un rayo hereda de `Hittable`. `HittableList` encapsula la iteración determinando la colisión más cercana (Depth testing lógico).

## Consequences
- Agregación trivial de nuevos objetos mediante polimorfismo.
- Penalización de caché en CPU al usar punteros `std::shared_ptr`.
