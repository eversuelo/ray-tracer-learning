# 1. Selección de Lenguaje y Estándar (C++20)

Date: 2026-07-11
Status: Aceptada

## Context
Para el desarrollo de un motor de renderizado tipo Path Tracer enfocado en rendimiento y paralelización futura, se requiere un lenguaje de sistemas eficiente.

## Decision
Se seleccionó C++ compilado bajo el estándar C++20 para aprovechar características modernas de tipos, modularidad estructural (en el futuro) y optimización máxima de hardware.

## Consequences
- Alto rendimiento en renderizado offline (CPU).
- Curva de aprendizaje más alta respecto a otros lenguajes manejados.
