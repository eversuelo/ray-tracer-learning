# 6. Interfaz de Materiales Dispersores

Date: 2026-07-11
Status: Aceptada

## Context
Los objetos geométricos deben reaccionar a la luz de maneras distintas (reflexión, refracción, difusión).

## Decision
Se creó la clase abstracta `Material` referenciada estáticamente por cada `HitRecord`. El método polimórfico `scatter()` determina si la luz rebota, generando un rayo dispersado y un color de atenuación.

## Consequences
- Los objetos solo saben sobre su geometría; el comportamiento lumínico queda segregado.
- Facilita la creación de materiales PBR compuestos.
