# 4. Primitiva Esfera como Base Geométrica

Date: 2026-07-11
Status: Aceptada

## Context
Para validar la matemática de intersección inicial, necesitamos una figura que pueda ser resuelta analíticamente de forma rápida.

## Decision
Se implementó `Sphere` resolviendo la ecuación cuadrática de intersección rayo-esfera de manera analítica exacta, en lugar de utilizar mallas en la primera etapa.

## Consequences
- Permite renderizar escenas de prueba de concepto con altísimo rendimiento.
- Escalabilidad geométrica temporalmente limitada.
