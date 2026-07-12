# 9. Profundidad de Campo (Defocus Blur)

Date: 2026-07-11
Status: Aceptada

## Context
Las cámaras fotográficas reales poseen lentes con apertura física que desenfocan lo que no está a la distancia de enfoque perfecta.

## Decision
Se reemplazó el modelo "pinhole" estricto por un muestreo aleatorio en un disco virtual (`defocus_disk_sample`), simulando una apertura que emite rayos hacia el plano focal (`focus_dist`).

## Consequences
- Profundidad de campo hiper-realista intrínseca a la arquitectura.
- Requiere más SPP para resolver sin ruido las zonas altamente desenfocadas.
