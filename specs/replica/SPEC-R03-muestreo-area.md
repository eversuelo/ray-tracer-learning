# SPEC-R03 — Réplica P3: muestreo de la fuente por área

## Meta

- **ID**: SPEC-R03 · **Fase**: réplica ola R · **Depende de**: SPEC-R00, SPEC-R02 (referencia de luminancia)
- **ADRs relevantes**: 0020. · **Rama sugerida**: `feat/r03-area`
- **Fuente de datos**: constantes provistas por el investigador (P3 del curso IA7200-L).

## Objetivo

Replicar P3: iluminación directa muestreando la esfera emisora por ÁREA
(pdf_ω = d²/(A·cosθ_luz), A = 4πr²) sobre la misma escena base, y verificar que
converge al mismo valor que el mejor estimador direccional de R02.

## Requisitos

1. Render `renders/replica/r03-area.png`: `cornell-esferas.json` con
   `--integrator direct-area --spp 512`.

## Restricciones

- Solo render + medición (integrador de R00). No tocar código.

## Entregables

- `renders/replica/r03-area.png` + luminancias medias en el reporte.

## Aceptación y verificación

1. Luminancia media de `r03-area.png` dentro de ±2% de la de
   `r02-direct-cosine-2048.png` (misma escena; la media es robusta a la resolución).

## Persistencia

- `claim_task SPEC-R03` / `publish_event task_done`.
