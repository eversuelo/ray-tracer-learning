# SPEC-R05 — Réplica P5: path tracing con MIS, conductores y luz de área

## Meta

- **ID**: SPEC-R05 · **Fase**: réplica ola R · **Depende de**: SPEC-R00, SPEC-R04
- **ADRs relevantes**: 0016 (path-mis existente), 0020, 0021. · **Rama sugerida**: `feat/r05-path-mis`
- **Fuente de datos**: constantes provistas por el investigador (P5 del curso IA7200-L).

## Objetivo

Replicar P5: la escena de conductores de R04 pero con luz de ÁREA (esfera emisora) y el
path tracer completo con NEE+MIS power β=2 (el integrador default, ya existente).

## Requisitos

1. Escena `scenes/replica/r05-path-mis.json`: igual que `r04-conductores.json` pero la
   luz es la esfera emisora r=10.5 en (0,24.3,0) con emit (10,10,10) (sin point_light);
   integrador default `path-mis`, max_depth 10.
2. Render `renders/replica/r05-path-mis.png` a 512 spp.

## Restricciones

- Solo JSON + render (integrador y material ya existen). No tocar código.

## Entregables

- `scenes/replica/r05-path-mis.json`, `renders/replica/r05-path-mis.png`.

## Aceptación y verificación

1. Sin fireflies excesivos (el MIS de dos muestras controla la varianza del highlight).
2. Los conductores muestran highlight rugoso α=0.3 coherente con R04 (mismo lóbulo,
   ahora con penumbra suave por el área de la luz e iluminación global completa).

## Persistencia

- `claim_task SPEC-R05` / `publish_event task_done`.
