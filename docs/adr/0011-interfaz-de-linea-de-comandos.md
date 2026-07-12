# 11. Interfaz CLI (CLI11)

Date: 2026-07-11
Status: Aceptada

## Context
El usuario requiere un FrontEnd para interactuar con el renderizador, pero una interfaz gráfica pesada ralentizaría las pruebas tempranas.

## Decision
Se integró la librería `CLI11` para generar subcomandos Unix estándar (`render`, `validate`, `info`), banderas como `--demo` y argumentos para manejar la ruta de la escena JSON.

## Consequences
- Facilidad extrema de prueba en pipelines y scripts (Ej: `rayo render scene.json -o out.png`).
- Arquitectura lista para inyección en sistemas de CI/CD.
