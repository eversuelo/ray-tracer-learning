# SPEC-R02 — Réplica P2: barrido de estimadores directos × spp

## Meta

- **ID**: SPEC-R02 · **Fase**: réplica ola R · **Depende de**: SPEC-R00
- **ADRs relevantes**: 0020. · **Rama sugerida**: `feat/r02-directos`
- **Fuente de datos**: constantes provistas por el investigador (P2 del curso IA7200-L).

## Objetivo

Replicar el barrido didáctico de P2: iluminación directa a 1 rebote con tres técnicas
de muestreo direccional sobre `cornell-esferas.json`, a 32/512/2048 spp, y evidenciar
la relación varianza↔técnica.

## Requisitos

1. 9 renders de `scenes/replica/cornell-esferas.json`:
   {`direct-hemisphere`, `direct-sphere`, `direct-cosine`} × spp {32, 512, 2048}
   → `renders/replica/r02-<estimador>-<spp>.png`.
2. Si un render de 2048 spp excede ~3 min, usar resolución 512×384 para los de
   2048 (documentarlo en el reporte).
3. Métrica: varianza de luminancia en un crop del suelo (zona plana, sin bordes)
   por estimador a igual spp; reportarla.

## Restricciones

- Solo renders + medición (integradores de R00). No tocar código.
- Semilla default 7 en todos (reproducible).

## Entregables

- 9 PNG en `renders/replica/` + tabla de varianzas en el reporte.

## Aceptación y verificación

1. A igual spp: var(direct-cosine) < var(direct-hemisphere) en el crop del suelo.
2. `direct-sphere` es el peor (≈2× la varianza del hemisferio: la mitad de las
   muestras caen bajo el horizonte).
3. Las imágenes de 2048 spp se ven estables (ruido de sal y pimienta residual bajo).

## Persistencia

- `claim_task SPEC-R02` / `publish_event task_done`.
