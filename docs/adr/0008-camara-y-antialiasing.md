# 8. Modelo de Cámara y Antialiasing

Date: 2026-07-11
Status: Aceptada

## Context
Un render pixel-perfecto carece de realismo óptico; los rayos necesitan sobre-muestrear las áreas para suavizar bordes (Antialiasing).

## Decision
La clase `Camera` envía rayos estocásticamente desviados dentro del área de cada píxel (`Samples Per Pixel` o SPP) y promedia los resultados.

## Consequences
- Suavizado absoluto de bordes irregulares ("jaggies").
- Aumenta el tiempo de render linealmente proporcional a la cantidad de SPP.
