# 7. Materiales PBR Básicos (Lambert, Metal, Vidrio)

Date: 2026-07-11
Status: Aceptada

## Context
Para simular transporte de luz físicamente plausible requerimos BRDFs fundamentales.

## Decision
Se implementaron `Lambertian` (difusión por reflexión aleatoria), `Metal` (reflexión especular con rugosidad controlada o fuzz), y `Dielectric` (refracción completa basada en la Ley de Snell y aproximación de Schlick).

## Consequences
- Los renders producen imágenes estéticamente creíbles.
- El ruido de convergencia varía fuertemente dependiendo de si predomina la difusión o la refracción.
