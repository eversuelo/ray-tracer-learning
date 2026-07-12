# 13. Iluminación Directa mediante Fuentes de Área y Cuadriláteros

Date: 2026-07-11
Status: Aceptada

## Context

Siguiendo la literatura clásica de Ray Tracing (Tema 3 y 4 de `state-of-art` sobre Iluminación Directa y Fuentes Luminosas), requerimos que nuestro path tracer deje de depender puramente del cielo ambiental y pase a soportar verdaderas fuentes de luz geométricas y materiales emisivos. Sin fuentes de iluminación directa, la luz que rebota nunca converge eficazmente, limitando drásticamente el realismo.

Requisitos teóricos clave:
1. Una luz en el mundo real es un objeto físico con área (no un punto matemático), lo que genera sombras suaves.
2. Necesitamos poder inyectar luz al entorno, interrumpiendo o culminando un rebote Monte Carlo cuando golpea un área emisiva.

## Decision

1. **Introducción del Material `DiffuseLight`**: Se introduce un material explícito que implementa el método `emitted()` y retorna cero en `scatter()` (puesto que actúa como emisor puro y fin del rayo).
2. **Introducción del Primitivo `Quad`**: La iluminación de área común suele requerir paneles. Implementamos la clase `Quad` evaluando la intersección del rayo contra un plano delimitado por vectores base $u$ y $v$.
3. **Escena Base para Pruebas (Cornell Box)**: Para testear rigurosamente esta implementación, construimos el "Cornell Box" oficial mediante `scene_io` y `json` en M3, que usa paredes de cuádruples y un panel superior de luz brillante.

## Consequences

- **Positivas**: Hemos dado el paso clave de Path Tracing pasivo a Path Tracing activo en fuentes luminosas. Ya no dependemos de cielos emisivos artificiales. 
- **Negativas**: Aún dependemos del azar puro (Monte Carlo ciego). Puesto que la luz es pequeña y remota en el techo, los rayos tardan en golpear el emisor y el render genera mucho "ruido" de luciérnagas (fireflies), exigiendo al menos 200 *samples per pixel* para atenuarse.
- **Siguiente Iteración**: El próximo paso indispensable es implementar *Next Event Estimation (NEE)* con Multiple Importance Sampling (Tema 6), para disparar rayos de sombra explícitamente hacia el `Quad` y suprimir el ruido geométricamente.
