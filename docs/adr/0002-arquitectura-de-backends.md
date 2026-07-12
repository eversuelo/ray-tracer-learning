# 2. Arquitectura de Puertos y Adaptadores para Backends

Date: 2026-07-11
Status: Aceptada

## Context
El proyecto debe soportar tres modos de ejecución: CPU offline, GPU offline (Compute) y GPU Real-time (Vulkan Ray Queries). El código base no puede ser un monolito.

## Decision
Se adoptó una arquitectura de "Puertos y Adaptadores". El dominio principal reside en `core` independiente de los backends. La interfaz `Integrator` funcionará como el puerto principal para evaluar el transporte de luz.

## Consequences
- Desacoplamiento estricto entre el motor físico y la plataforma de hardware.
- Mayor cantidad de interfaces virtuales.
