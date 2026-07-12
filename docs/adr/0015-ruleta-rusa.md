# 15. Terminación de Caminos (Ruleta Rusa)

Date: 2026-07-11
Status: Superseded (mecanismo reemplazado por ADR-0016: RR sobre throughput acumulado, estilo PBRT)

## Context

Con la implementación de NEE y MIS, logramos limpiar el ruido de iluminación directa, pero aún estamos siguiendo caminos estocásticos de hasta `max_depth` (ej. 50) rebotes. Como se explica en la literatura (Tema 6, Diapositivas 32-35), seguir todos los caminos hasta una profundidad máxima alta desperdicia recursos computacionales en rayos que ya no transportan casi energía. Acortar el `max_depth` rígidamente introduce un sesgo (bias) oscureciendo la imagen final.

Requisitos teóricos clave:
1. Necesitamos terminar probabilísticamente los caminos débiles sin introducir sesgo al estimador Monte Carlo.
2. Si un camino sobrevive a la "ruleta", su contribución debe dividirse por la probabilidad de supervivencia para mantener la esperanza matemática de la integral intacta.

## Decision

1. **Implementación de Ruleta Rusa**: En `Camera::ray_color`, después de los primeros rebotes iniciales (para no afectar la iluminación principal de forma extrema, e.g. `depth < max_depth - 3`), calculamos la probabilidad de supervivencia de un rayo basada en su propia reflectancia (la luminancia máxima del BSDF).
2. **Cálculo Imparcial**: Si el número aleatorio es mayor que la probabilidad `continue_prob`, el rayo muere en ese instante retornando sólo la emisión acumulada hasta el punto de choque (no aportará luz dispersa futura).
3. **Mantenimiento del Equilibrio Monte Carlo**: Si el rayo sobrevive, su resultado final disperso (`scattered_color`) se divide por `continue_prob`, "amplificando" a los sobrevivientes para compensar a los compañeros estadísticos que fueron descartados temprano.

## Consequences

- **Positivas**: Reducción muy agresiva del tiempo de renderizado por cada muestra (SPP), ya que la profundidad promedio por rayo desciende radicalmente en áreas oscuras o materiales poco reflectantes sin oscurecer artificialmente la imagen global.
- **Negativas**: El componente estocástico de la ruleta rusa introduce una pequeña varianza en zonas donde muchos rayos mueren temprano, compensable sobradamente al poder realizar más SPP en el mismo tiempo.
