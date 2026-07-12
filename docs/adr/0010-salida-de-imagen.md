# 10. Clase Film y Salida de Imagen

Date: 2026-07-11
Status: Aceptada

## Context
Los datos crudos de radiancia (`Spectrum`) recolectados en punto flotante necesitan ser convertidos a un archivo visible (espacio de color sRGB).

## Decision
Se desarrolló la clase `Film` con soporte para acumulación de muestras. Maneja la corrección gamma y escribe la imagen directamente en formato PPM o PNG.

## Consequences
- Total autonomía del motor de render sin delegar a UI complejas para visualizar el resultado.
- Integración nativa con pipelines desatendidos.
