# Rayo — Kit de diseño: Ray Tracer PBR (CPU + GPU/Vulkan)

Paquete de diseño y documentación para construir un ray tracer basado en PBR con tres backends
(offline CPU, offline GPU, tiempo real GPU/Vulkan) sobre un núcleo común, gobernado por una CLI
que decide entre "foto" y "sesión interactiva".

## Contenido

| Archivo | Qué es | Corresponde a tu pedido |
|---|---|---|
| `CLAUDE.md` | Prompt/contexto persistente para Claude Code: diseño, invariantes, flujo de trabajo, primer encargo | Prompt inicial para claude.md |
| `docs/adr/0000..0012` | 12 Architecture Decision Records + plantilla, con alternativas, pros/contras y decisión | ADRs básicas |
| `docs/01-learning-path.md` | Ruta de aprendizaje en 8 módulos: temas desarrollados, bibliografía por capítulo, entregables y checkpoints | Learning path + tópicos + bibliografía por implementación |
| `docs/02-arquitectura.md` | Arquitectura extensible: capas, módulos, interfaces clave, flujo de datos, puntos de extensión (figuras, materiales, backends) | Arquitectura + mallas/figuras |
| `docs/03-instrucciones-proyecto.md` | Cómo trabajar el proyecto día a día, roadmap F0–F7, plantillas de consulta a Claude, proceso ADR, convenciones | Instrucciones para consultas |
| `docs/04-bibliografia.md` | Bibliografía consolidada con enlaces, mapeada implementación → fuentes | Bibliografía adecuada |

## Cómo usar este kit

1. Crea el repo `rayo/` (o el nombre que prefieras) y copia `CLAUDE.md` a la raíz y `docs/` completo.
2. Abre Claude Code en el repo y pide: *"Lee CLAUDE.md y ejecuta el primer encargo (F0)"*.
3. Estudia en paralelo con `docs/01-learning-path.md`: cada fase del roadmap corresponde a un módulo.
4. Ante cualquier decisión nueva de diseño: escribe un ADR con la plantilla `docs/adr/0000` antes de codificar.

## Diseño en una frase

Un dominio PBR puro (escena, figuras, BSDFs, integradores) sin dependencias de I/O ni GPU, con
backends intercambiables que *compilan* la escena a su representación, una CLI declarativa encima,
y una capa física opt-in (cámara real, exposición, motion blur, rig vehicular) que se activa por escena.
