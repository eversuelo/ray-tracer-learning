# 3. Librería Matemática Vectorial In-house

Date: 2026-07-11
Status: Aceptada

## Context
Un path tracer realiza millones de operaciones vectoriales por segundo. Depender de librerías externas genéricas puede dificultar la portabilidad a GPU (GLSL/HLSL) o añadir bloatware.

## Decision
Se construyó una librería matemática mínima en `src/math` que incluye la clase principal `Vec3` (y sus alias `Point3`, `Spectrum`) y funciones estáticas utilitarias en línea para control total sobre el rendimiento y RNG.

## Consequences
- Código 100% controlable y adaptable a la semántica de shaders.
- Requiere mantenimiento manual de operaciones matemáticas fundamentales.
