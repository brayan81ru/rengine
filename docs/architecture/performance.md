# Presupuestos de rendimiento

Objetivo fijado por el autor (2026-12-23): **100–120 fps estables en 4K nativo (3840×2160), sin reescaladores**, en un escenario de juego real.

- **Hardware objetivo:** GPU de clase Radeon RX 7900 XTX o GeForce RTX 4080.
- **Sin ray tracing** en este objetivo.
- **Gama media** (RTX 4060, RX 7600): no forma parte del objetivo en 4K nativo; su perfil de referencia es 1440p.
- Se diseña para **8,3 ms** por frame (120 fps). **10 ms** (100 fps) es el techo.

## GPU (4K nativo)

| Bloque | Presupuesto (ms) |
|---|---|
| Culling, geometría y G-buffer | 1,8 |
| Sombras del Sol | 1,2 |
| Sombras de luces locales | 0,8 |
| Iluminación | 1,2 |
| GI, oclusión ambiental y reflejos | 1,5 |
| Cielo, niebla, transparencias y partículas | 0,8 |
| TAA y post-procesado | 0,8 |
| **Total** | **8,1** |

El coste de cada bloque incluye el dibujo de sus mapas y su lectura. Son presupuestos de partida: se ajustan con medidas del escenario de referencia, y lo que se sube en un bloque se baja en otro.

## CPU

| Hilo | Presupuesto (ms) |
|---|---|
| Game Thread | 8 |
| Render Thread | 4 |

## Cómo se mide

- Build Shipping, 3840×2160, sin reescaladores ni sincronización vertical.
- Escenario de referencia (ticket 9.5b) con recorrido de cámara repetible.
- Se publican la media y el percentil 99 del frame y de cada bloque.
- Cada ticket de render declara su coste frente a su bloque. Si lo supera, el ticket no está terminado.
