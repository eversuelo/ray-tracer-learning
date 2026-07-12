# 12. Parsing Declarativo de Escenas JSON

Date: 2026-07-11
Status: Aceptada

## Context
El "hardcodeo" de objetos en C++ para crear escenas es anti-patrón y no escalable. Requerimos inyección declarativa de configuraciones y mallas.

## Decision
Se integró la biblioteca `nlohmann/json`. Se implementó el módulo `scene_io::Parser` encargado de leer un esquema JSON, instanciar los objetos matemáticos, materiales PBR y configurar las opciones de cámara y render (`spp`, `max_depth`).

## Consequences
- Las escenas (e.g. `cornell.json`) son independientes del binario; no se necesita recompilar para alterar la geometría o materiales.
- Requiere control de validación rigurosa de JSON.
