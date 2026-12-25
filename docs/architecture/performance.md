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

```
cmake --build --preset windows-shipping --target Benchmark
```

Escribe `build/windows-shipping/Benchmark/Benchmark.md`, con las tablas, y `Benchmark.csv`, con cada frame. Tarda unos cuatro minutos. Dibuja a una textura de 3840×2160 aunque la pantalla sea menor. No forma parte de `ctest`.

**Escenario.** Un pueblo generado por `Projects/Sandbox/Generators/generate_village_assets.py`: casas, adoquines, árboles, setos y hierba con materiales Masked, farolas con sombra, gente que anda con faroles, un molino que gira y ventanas transparentes. Para verlo en Sandbox: `--cvar sys.Sandbox.Village=1`. La cámara y lo que se mueve dependen solo del número de frame.

**Pasadas.** El recorrido se hace tres veces por cada hora del día (tarde, Sol a 5° y noche):

1. Sin medir la GPU, como en un juego: de aquí salen el frame y los hilos. Medir cada pasada cuesta unos 2 ms de Render Thread.
2. Con los tiempos de cada pasada del grafo: de aquí salen los bloques.
3. Igual, sin sombras de luces locales. Esas sombras se leen dentro de la pasada de iluminación, así que su lectura es la diferencia con la anterior. En las transparencias no se separan: están en su bloque.

## Resultados de 9.5b

RX 7900 XTX, Shipping, perfil High, 2880 frames por pasada. Media / percentil 99, en ms. «Antes» es el motor de 9.5 con el mismo medidor.

| Bloque | Presupuesto | Tarde, antes | Tarde | Sol a 5°, antes | Sol a 5° | Noche, antes | Noche |
|---|---|---|---|---|---|---|---|
| **Frame** | 8,3 (techo 10) | 15,95 / 26,15 | **5,78 / 8,71** | 17,87 / 29,47 | **10,48 / 15,24** | 15,86 / 25,82 | **11,52 / 18,08** |
| GPU, total | 8,1 | 15,61 / 25,10 | 5,24 / 6,79 | 17,67 / 29,17 | 10,14 / 14,73 | 15,83 / 25,23 | 11,50 / 17,96 |
| Culling, geometría y G-buffer | 1,8 | 0,94 / 1,69 | 0,81 / 1,38 | 0,95 / 1,57 | 0,84 / 1,41 | 0,95 / 1,64 | 0,87 / 1,74 |
| Sombras del Sol o la luna | 1,2 | 2,17 / 3,69 | 1,64 / 2,82 | 3,97 / 6,39 | 3,87 / 6,15 | 2,19 / 3,72 | 1,71 / 2,96 |
| Sombras de luces locales | 0,8 | 10,55 / 17,73 | 1,74 / 2,38 | 10,59 / 18,03 | 3,96 / 6,09 | 10,66 / 17,80 | 7,09 / 12,24 |
| Iluminación | 1,2 | 0,68 / 0,86 | 0,68 / 0,86 | 0,70 / 0,88 | 0,69 / 0,89 | 0,68 / 0,86 | 0,67 / 0,85 |
| GI, AO y reflejos | 1,5 | no existe | no existe | no existe | no existe | no existe | no existe |
| Cielo, transparencias | 0,8 | 1,22 / 3,05 | 0,33 / 0,88 | 1,42 / 3,52 | 0,75 / 1,99 | 1,32 / 3,27 | 1,11 / 3,48 |
| TAA y post-procesado (solo tonemap) | 0,8 | 0,05 / 0,07 | 0,04 / 0,06 | 0,05 / 0,07 | 0,04 / 0,06 | 0,05 / 0,08 | 0,04 / 0,08 |
| Game Thread | 8 | 0,51 / 0,74 | 0,48 / 0,73 | 0,48 / 0,69 | 0,48 / 0,61 | 0,47 / 0,67 | 0,47 / 0,64 |
| Render Thread | 4 | 5,44 / 7,99 | 4,63 / 5,60 | 5,45 / 8,39 | 4,83 / 5,67 | 5,35 / 8,39 | 4,94 / 6,85 |

**Precisión.** El bloque de geometría, que 9.5b no toca, baja hasta un 14 % entre las dos medidas. Las diferencias menores que eso, como la del Sol a 5°, no son una mejora demostrada.

**Lectura.** De tarde, el frame cumple los 120 fps de media y los 100 en el percentil 99. Con el Sol a 5° y de noche no llega al techo de 100 fps ni de media: 95 y 87 fps. Y aún faltan GI, AO, reflejos, niebla, TAA y el resto del post-procesado, con unos 2,3 ms reservados.

Los cambios están en [shadows.md](shadows.md), «Mapa de techos» y «Ahorros de 9.5b». La imagen es la misma: en doce frames del recorrido, cuatro por hora, la diferencia media con la anterior es de 0,003 a 0,035 sobre 255, y como mucho 34 píxeles de 8,3 millones se apartan más de 8. Entre dos ejecuciones del mismo programa ya se apartan hasta 6. En la CPU, el Render Thread busca los conjuntos de recursos en una tabla hash y ya no recorre todos los recursos del grafo en cada pasada.

## Lo que no cumple

| Bloque | Causa | Propuesta |
|---|---|---|
| Sombras del Sol a 5° | La máscara son 3,5 ms. La luz cruza las copas de los árboles y casi toda la imagen es penumbra real, así que los techos no pueden decidir. Aproximadamente: capa lejana 1,9; búsqueda cercana 1,0; techos y base 0,6; transición entre cascadas 0,5; filtro cercano 0,35 | Clasificar losetas en compute y filtrar cada clase con su shader; una capa lejana ya filtrada en el mapa |
| Sombras del Sol, tarde y noche | Lo mismo en menos píxeles: 1,35–1,4 de máscara y 0,3 de mapas | La misma |
| Lectura de luces locales de noche (5,5 ms) | Unas 4,4 caras de mapa por píxel. La jaula de cada farola rodea la bombilla y da penumbras anchas en todo su alcance: casi todo es buscar oclusores (3,0) y filtrar (1,9) | Que una farola no proyecte la sombra de su propia jaula, como es habitual en juegos, y alcances que se solapen menos: es decisión de contenido. En el motor, buscar en un mapa reducido de mínimos y máximos |
| Mapas de luces locales (1,4–1,5 ms) y Render Thread | Seis faroles que se mueven son 36 caras por frame, y cada una tiene unas diez pasadas de culling y dibujo. La GPU pasa más tiempo en el culling que dibujando | Un solo culling para todas las caras del frame. Es lo que más baja los dos bloques a la vez |
| Render Thread, el resto | `GpuScene::Update` 0,7; colocar recursos transitorios 0,7, cuadrático con su número; barreras 0,6 | Mejora con menos pasadas; después, actualizar solo lo que cambia |
| Transparencias de noche y percentil 99 | Cada capa evalúa el PCSS del Sol y de las luces locales | Menos muestras por capa según su opacidad, si se demuestra que no se nota |

Las sombras con ray tracing (10.3) no cuentan: el objetivo es sin él.
