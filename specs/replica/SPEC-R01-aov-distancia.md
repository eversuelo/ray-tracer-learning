# SPEC-R01 — Réplica P1: render de distancia (AOV)

## Meta

- **ID**: SPEC-R01 · **Fase**: réplica ola R · **Depende de**: SPEC-R00
- **ADRs relevantes**: 0020. · **Rama sugerida**: `feat/r01-aov-distancia`
- **Fuente de datos**: constantes provistas por el investigador (P1 del curso IA7200-L).

## Objetivo

Replicar el Proyecto 1 del curso: imagen de distancia (t del primer hit remapeado con
tmin=144.676098, tmax=304.110891) de la Cornell smallpt con TODO en blanco.

## No-objetivos

- Igualar el gamma del original (nuestra salida pasa por sRGB — desviación documentada en R00).
- Comparación RMS contra la imagen del curso (criterio visual).

## Requisitos

1. Escena `scenes/replica/r01-distancia.json`: geometría de `cornell-esferas.json`
   (misma cámara/resolución/quads) pero **todos los materiales lambertian blancos (1,1,1)**
   y la esfera r=10.5 en (0,24.3,0) **sin emisión**. 8 superficies: 5 quads + 3 esferas.
   `render.integrator = { "type": "aov-distance", "tmin": 144.676098, "tmax": 304.110891 }`,
   spp 1 (el AOV es determinista módulo jitter del píxel).
2. Render `renders/replica/r01-distance.png` 1024×768 con 1 spp.

## Restricciones

- Solo JSON + render (el integrador viene de R00). No tocar código.

## Entregables

- `scenes/replica/r01-distancia.json`, `renders/replica/r01-distance.png`.

## Aceptación y verificación

1. `./build/rayo render scenes/replica/r01-distancia.json -o renders/replica/r01-distance.png`
2. Criterio: gradiente de gris por distancia — cerca oscuro, lejos claro; las esferas se
   leen como domos más oscuros que la pared del fondo; sin color.

## Persistencia

- `claim_task SPEC-R01` / `publish_event task_done`.
