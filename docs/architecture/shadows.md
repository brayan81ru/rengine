# Sombras del Sol

Contrato de los Tickets 9.4 (cascadas) y 9.6 (filtros PCF y PCSS). Los detalles de cada tipo están en sus headers, en `Source/RealityRenderer/Private/Shadows`; aquí se explica cómo encajan, por qué son así y en qué orden se implementan.

**Estado.** Implementado: en 9.4, cascadas, caché, filtro Hard, máscara, vistas y escena de Sandbox; en 9.6, PCF, PCSS (el filtro por defecto), la capa lejana, el mapa de techos y la copia parcial.

## Resumen de decisiones

| Exigencia | Cómo se cumple |
|---|---|
| Girar la cámara no cambia nada | Las cascadas son esferas centradas en la cámara, y cada punto elige la suya por su distancia. Ni los mapas ni la elección dependen de hacia dónde se mira |
| Mover la cámara no hace reptar los bordes | Texels de tamaño fijo en una rejilla anclada al mundo, en `double`; el mapa se mueve un número entero de texels |
| Sin ruido ni TAA | Un único patrón de muestras, igual en todos los píxeles y frames. La sombra es una función solo del punto del mundo |
| El nivel de detalle no hace saltar la sombra | El LOD de los mapas sale del tamaño del texel, no de la distancia a la cámara |
| Penumbra física | Disco uniforme de radio `distancia al oclusor * tan(radio angular)`. Para un borde recto es la solución exacta |
| Penumbras anchas de oclusores lejanos | Una segunda capa las lee de una cascada más gruesa, que también cubre ese punto |
| Sin acné ni peter-panning | Cada texel se compara con el plano de la superficie en su centro; el bias que queda es de fracciones de texel |
| Sin fugas de luz | Se dibujan las dos caras de todo lo que proyecta |
| Óptimas | Culling en GPU por cascada, caché de lo que no se mueve, y copia y redibujado solo donde hay algo móvil |

No hay sombras de contacto en espacio de pantalla (decisión del autor). El detalle de contacto lo dan la primera cascada, el mínimo de bias y la capa cercana de PCSS.

## El frame

```
Culling, prepass, HZB, G-buffer                                  (como ahora)
Por cada cascada, si su caché está caducada:
    culling de lo estático      -> limpiar la capa estática -> dibujar
Por cada cascada, si algo móvil puede estar en ella:
    culling de lo móvil         -> copiar la capa estática a la compuesta -> dibujar encima
Con PCSS, los techos de lo que ha cambiado (ShadowCeilingPass)
ShadowMaskPass                  -> visibilidad del Sol por píxel (R16_FLOAT)
Lighting                        -> multiplica la luz del Sol por la máscara
Sky
Forward+                        -> los translúcidos leen las cascadas con las mismas funciones
```

`SceneRenderer` declara las sombras después del G-buffer. Las pasadas de cada cascada van seguidas para que el grafo reutilice la memoria de las listas de culling.

| Tipo | Responsabilidad |
|---|---|
| `CascadeSettings`, `ShadowFilterSettings`, `ShadowBiasSettings` | Las CVars, ya limitadas. Las dos últimas valen para todas las luces |
| `LightBasis`, `CascadeShape`, `CascadePlacement`, `CascadeLayout` | Geometría. Funciones puras |
| `CascadeCache`, `CascadeWork`, `StaticCasterChanges` | Qué se dibuja en cada frame. Solo CPU |
| `ShadowMaps` | La textura persistente |
| `ShadowDepthPass`, `ShadowDepthTarget` | Dibujar profundidad desde una luz. No sabe de cascadas |
| `ShadowCeilingPass` | El oclusor más cercano a la luz de cada zona de 64x64 texels, para PCSS |
| `CascadedShadows` | Une lo anterior y da un `ShadowView` |
| `ShadowSampleDisk`, `ShadowConstants`, `ShadowCascadeData` | Lo que leen los shaders |
| `ShadowMaskPass`, `ShadowDebugPass` | Consumidores |

## Cascadas

### Esferas alrededor de la cámara

La forma habitual (Valient) encierra cada tramo del frustum en una esfera. Su tamaño es fijo, pero su centro está delante de la cámara: al girar, el mapa se desplaza y los puntos cambian de cascada. Aquí la esfera encierra lo que la cámara puede ver hasta una distancia **en cualquier dirección**, así que el centro es la cámara.

El coste es pequeño. Con la cámara por defecto (28 mm, 16:9) la tangente de la semidiagonal es 0,874, y la esfera de un tramo que empieza en la cámara y llega a la profundidad `f` tiene radio `0,88 f`; la nuestra, `1 f`: texels un 13 % mayores. A cambio, girar no redibuja nada y toda la caché sigue sirviendo. Con un campo de visión muy estrecho la diferencia tiende a un factor de 2.

Se descartan los cortes según la profundidad de la escena (SDSM, Lauritzen et al.): ajustan mejor, pero cambian el tamaño del texel en cada frame.

### Tamaños

Radios en progresión geométrica desde `FirstDistance` hasta `Distance`, que reparte por igual el error de perspectiva (Zhang et al.). Con los valores por defecto (8 a 200 m, guarda de 0,125 y borde de 28 texels):

| Cascada | Radio | Texel a 1024 | a 2048 | a 4096 | a 8192 | Un píxel a 1080p en su borde |
|---|---|---|---|---|---|---|
| 0 | 8 m | 18,6 mm | 9,0 mm | 4,5 mm | 2,2 mm | 6,3 mm |
| 1 | 23,4 m | 54 mm | 26 mm | 13 mm | 6,5 mm | 18,6 mm |
| 2 | 68,4 m | 159 mm | 77 mm | 38 mm | 19 mm | 54 mm |
| 3 | 200 m | 465 mm | 226 mm | 111 mm | 55 mm | 159 mm |
| Memoria (4 cascadas, 2 capas) | | 32 MiB | 128 MiB | 512 MiB | 2048 MiB | |

2048 es el valor por defecto y 4096 el recomendado para el perfil Epic.

### Estabilidad

1. **Base de la luz** solo a partir de su dirección, en ejes de mundo y en `double`.
2. **Texel constante**: depende de las CVars, no de la cámara.
3. **Posición en pasos de 16 texels**, guardada en enteros. Un texel ve siempre el mismo trozo de mundo, y `SV_Position % 16` también: es lo que necesitará el patrón de Dithered Alpha (8.4) en los mapas.
4. **Resta en `double`** del origen de la cámara. El único error que queda es el `float` de las posiciones relativas: a 128 m, menos de 0,01 mm, inferior a 1/256 de texel de la primera cascada.
5. **La cascada de un punto** es la primera cuyo radio supera su distancia a la cámara. En el último 15 % del radio se evalúan las dos y se mezclan de verdad, con `smoothstep`, nunca con un patrón de ruido. La última se mezcla con «sin sombra».

Si la **luz** se mueve, los texels giran sobre la escena y ningún mapa de sombras lo evita. Lo que sí se evita es que giren alrededor del origen del mundo: a kilómetros de él, 0,01° desplazan la rejilla muchos texels y cada borde se dibuja de otra forma en cada frame. Cada cascada guarda un **ancla** (`CascadePlacement::anchor`), el punto del mundo por el que pasa su rejilla; con luz nueva se vuelve a anclar en la cámara, y con la luz quieta no cambia nunca.

### Alcance hacia la luz

La proyección llega a `CasterDistance` (500 m) hacia la luz. No se usa pancaking (aplastar contra el plano cercano lo que queda fuera):

- PCSS necesita la distancia real al oclusor.
- `PipelineBuilder` rechaza `depthClipEnable = false` con mesh shaders, y MoltenVK no lo tiene.
- No hace falta: con `D32` y 750 m de rango, el error es de 0,05 mm.

Profundidad invertida, como en el resto del motor: 1 junto a la luz y 0 lejos.

## Qué proyecta sombra

| Material | Proyecta | Cómo |
|---|---|---|
| Opaque | Sí | Sin pixel shader |
| Masked | Sí | `maskedPS`, el mismo recorte que el prepass |
| Dithered (8.4) | Sí | `maskedPS`, con el patrón fijado al texel del mapa |
| Blend | **No** | Recibe sombra, con el mismo filtro que los opacos |

**Por qué Blend no proyecta.** Un mapa de profundidad solo sabe si la luz pasa o no: un cristal daría la sombra de una chapa, que es peor que ninguna. Lo correcto es un mapa de transmitancia de color por cascada, donde cada superficie multiplica lo que deja pasar. No depende del orden y encaja con esta estructura (otra textura con las mismas cascadas), pero necesita que los materiales definan su transmitancia, que llega con la refracción (13.7). Hasta entonces, el follaje, las rejas y el pelo usan Masked o Dithered.

**Dos caras siempre.** Una pared de una sola cara no deja entrar la luz por detrás. En una malla cerrada el mapa es idéntico, porque la cara frontal siempre está más cerca de la luz. Cuesta más triángulos, casi todos en la parte cacheada. Obliga a desactivar el culling por conos en estas vistas, que además no serviría: está hecho para una cámara en el origen.

**Nivel de detalle.** El error admitido es `MaxErrorTexels` (0,5) texels de la cascada. Se consigue sin tocar ningún shader: `CullingView::ForShadowMap` da la misma distancia para todo. Así la caché no caduca al acercarse. La malla que recibe puede tener otro nivel de detalle que la que proyecta; la diferencia, hasta un píxel más medio texel, es lo que cubre el bias.

**Una sola luz** tiene cascadas: la direccional más brillante con `CastShadows`. Las demás no proyectan.

## Caché

Cada cascada tiene dos capas de la misma textura:

- **Estática**: todo lo que no es `Mobility::Movable`. Vive entre frames.
- **Compuesta**: copia de la estática más lo móvil. Solo se copia el rectángulo que ocupaba lo móvil en el frame anterior: el resto ya es igual que la estática (toda la capa, si la estática ha cambiado). Solo se usa si la CPU ve que el volumen de algún objeto móvil toca la cascada; si no, se lee la estática directamente y esa cascada no cuesta nada.

La capa estática se redibuja entera cuando cambia la luz o una CVar, cuando cambia algo estático dentro de ella, o cuando la cámara agota su **guarda**. Con la guarda de 0,125 la primera cascada aguanta 1 m y la última 25 m. A partir de la mitad de la guarda se adelanta la que más ha usado, una por frame, para que no coincidan.

La guarda no cambia la imagen: el mapa nuevo tiene los mismos texels en los mismos sitios.

Dos consecuencias que el juego debe conocer:

- Por defecto los objetos son `Movable`. El decorado tiene que marcarse como `Static` para aprovechar la caché.
- Un Sol que se mueve en cada frame redibuja todas las cascadas en cada frame.

Se deja fuera el desplazamiento parcial de Insomniac (Acton): dibujar solo las franjas nuevas exige culling y recorte por franja. Cabe en `CascadeCache` sin cambiar los contratos si las medidas lo piden.

## Filtro

`Shaders/Shadows/ShadowFilter.hlsli` no sabe de cascadas: recibe un mapa, el punto en texels, el plano de la superficie y un radio. Lo reutilizará 9.5.

### Comparación con el plano

Cada muestra lee 2x2 texels con `Gather` y compara cada uno con la profundidad que tiene el **plano de la superficie en el centro de ese texel**, no en el punto sombreado (Isidoro). Después pondera con los pesos bilineales, así que el resultado es continuo.

Con la normal geométrica en ejes de la luz `n` y un desplazamiento `d` en el plano perpendicular:

```
z(d) = z0 - dot(d, n.xy) / n.z          pendiente limitada a MaxSlope
```

En una superficie plana el error es cero para cualquier radio, sin bias. Por eso el bias puede ser pequeño. Lo que cubre es lo que no es plano: superficies curvas, niveles de detalle distintos y precisión. En metros, con `t` el texel y `a` el ángulo entre la normal y la luz:

```
punto  += normal * (Normal * t * sin(a))          (Holbert)
z0     += (Depth + Slope * tan(a)) * t + receiverError * radio * sqrt(1 + tan(a)^2)
```

El último término sube el plano, a lo largo de su normal, lo que el nivel de detalle de la imagen puede apartarse de la superficie real: `receiverError` es lo que mide un píxel a un metro, por `r.Mesh.MaxErrorPixels`. Usa el radio de la cascada y no la distancia del punto: con la distancia, el bias cambiaba al andar y los texels del borde saltaban.

Valores que han fijado los tests: `Depth` 0,5, `Slope` 0, `Normal` 0,5, `MaxSlope` 20 y `GrazingCosine` 0,05. Con `MaxSlope` 8 había acné en planos a más de 83°; `Slope` solo añadía fugas.

Detrás del terminador geométrico (`n.z <= 0`) la sombra es completa sin leer el mapa; entre 0 y `GrazingCosine` se funde.

Excepción: donde el triángulo está de canto o de espaldas a la luz (`n.z < GrazingCosine`) y la normal de sombreado mira más hacia ella, se usa esta. Sin ello, las mallas curvas enseñan sus triángulos en el borde de la luz (Hanika). El mapa sigue diciendo qué está tapado.

La normal tiene que ser la **geométrica**: con la del normal map el bias tendría su relieve. El diferido la saca de la profundidad, con el vecino más próximo en cada eje para no cruzar bordes; Forward+, de las derivadas de la posición. Si el test de imagen encuentra parpadeo en bordes finos, la alternativa es guardarla en el G-buffer (4 bytes por píxel): decisión de ese momento, con datos.

Por qué el bias va en el receptor y no en `RasterState`: el mapa guarda la profundidad real, que PCSS necesita; cambiar una CVar no redibuja ni crea pipelines; y NVRHI ignora `slopeScaledDepthBias` si `depthBias` es 0 (`vulkan-graphics.cpp`).

No se usa un sampler de comparación: solo admite una profundidad para los cuatro texels.

### Muestras

Espiral de Vogel sobre un disco, calculada en CPU y recentrada para que su media sea exactamente cero. Es la misma para todos los píxeles. Girarla por píxel cambiaría bandas por ruido, y el ruido pide TAA.

Los primeros `N` puntos de la espiral cubren un disco entero para cualquier `N`, y la última muestra puede pesar una fracción: así el número de muestras crece con el radio (`SamplesPerTexel`, de 8 a `FilterSamples`) sin saltos. Una penumbra estrecha queda igual de suave con pocas.

Sin rotación no hay bandas visibles mientras los pasos sean menores que el suavizado bilineal: con 64 muestras y el radio máximo de 24 texels, un paso es un 1,6 % de intensidad.

### PCSS

Para una luz infinitamente lejana con forma de disco, un oclusor a distancia `h` a lo largo de la luz tapa una parte del disco de radio `h * tan(radio angular)`. Con todos los oclusores a la misma `h`, la fracción de ese disco que está tapada **es** la fracción del Sol que no se ve. De ahí el disco uniforme, y no un núcleo gaussiano o en tienda.

1. **Búsqueda.** Tres grupos de muestras:
   - los 4x4 texels del punto, siempre: nada que toque la superficie se pierde, por fino que sea;
   - un octógono alrededor del disco: toda recta que toca el disco deja al menos una muestra detrás, así que la penumbra de algo grande empieza donde debe y sin escalón;
   - el resto, de 2 texels a `MaxRadius`, cada vez menos densas.

   Cada oclusor pesa según esté dentro del cono de la luz: su desplazamiento no supera `h * tan(radio)` más un texel. Fuera, el peso cae con la cuarta potencia. Sin ello, un edificio lejano que no tapa el Sol ensancharía la sombra. La idea de comprobar cada texel contra la fuente viene de la retroproyección de Guennebaud et al.
2. Sin oclusores: iluminado, y se acaba. Con muy poco encontrado (menos de un cuarto de texel) la sombra se atenúa, para que algo fino no aparezca de golpe.
3. **Radio** = media de `h` por `tan(radio)`, en texels, limitado a [`MinRadius`, `MaxRadius`].
4. **Filtro** con las muestras de ese radio.

Un texel no pasa de «no tapa» a «tapa» en un escalón, sino en un cuarto de texel de altura sobre el plano (`GetHidden`). Donde algo toca el suelo hay texels casi a la altura del plano, y el redondeo los encendería y apagaría.

Con el Sol real (radio 0,2666°, tangente 0,00465) la penumbra mide 9,3 mm de ancho por cada metro hasta el oclusor. Por debajo de `MinRadius` la limita la resolución: es la única desviación deliberada, y se ve en la vista de penumbra. El radio por defecto de `DirectionalLightComponent` es de 0,545°, el doble del real: decisión pendiente del autor.

### Mapa de techos

En casi toda la imagen no hay nada alto cerca, y buscar una penumbra ancha es lo que más cuesta. `ShadowCeilingPass` guarda, por cada zona de 64x64 texels, su oclusor más cercano a la luz (la idea es la del mapa jerárquico de Guennebaud et al., con un solo nivel). Una lectura da las cuatro zonas que rodean al punto, que contienen todo lo que hay a 32 texels o menos. Con eso se sabe:

- si algún oclusor puede dar una penumbra de más de 4 texels. Si no, bastan los 4x4 texels y un octógono pequeño: 12 lecturas en lugar de 28;
- si hay oclusores para la capa lejana. Si no, no se busca.

La respuesta es conservadora: puede decir que sí sin haberlos, nunca lo contrario. Por eso `MaxRadius` se limita a 28. En Sandbox baja la máscara de 1,00 a 0,33 ms y, frente a buscar siempre, cambia más de 8/255 en 48 píxeles de dos millones como mucho (luz a 15°).

Se probó además a saltarse el filtro donde toda la búsqueda está tapada: ahorraba de un 2 a un 6 % y podía dar saltos junto a huecos finos. Descartado.

### Capa lejana

`MaxRadius` equivale a una distancia: `H = MaxRadius * texel / tan(radio)`. En la primera cascada a 2048 son 47 m con el Sol real. La sombra de un edificio más alto, vista de cerca, tendría la penumbra demasiado nítida.

Como cada cascada cubre todo lo que cubren las anteriores, esos oclusores se leen en las siguientes:

- Los oclusores se reparten por distancia: peso 1 a la capa cercana hasta `H / 2`, y paso suave a la lejana en `H`. Los pesos suman 1.
- Cada capa hace su búsqueda y su filtro contando solo sus oclusores, y las oclusiones se suman, limitadas a 1. No se duplican: en cada texel hay un solo oclusor, el más cercano a la luz.
- La lejana busca en `min(cascada + 2, última)` y filtra en `cascada + 1`, más fina, mientras la penumbra quepa en ella. Desde el 65 % de `MaxRadius` se mezcla con la de la búsqueda.
- La capa lejana no puede dar acné: ignora todo lo que está a menos de `H / 2`.

Así, la sombra nítida de una silla se conserva dentro de la penumbra ancha de un edificio, que es donde PCSS suele fallar. Si la cascada ya es la última no hay capa lejana.

**Límites conocidos.**

- Oclusores a distancias muy distintas dentro de la misma capa se promedian. Los rayos (10.3) no tienen este límite.
- Un oclusor más fino que la separación entre muestras puede perderse en una penumbra ancha, donde aporta unos pocos puntos por ciento.
- Lo que es más fino que un texel sale a manchas con cualquier filtro, porque el propio mapa lo muestrea mal. Se ve en la valla de Sandbox a partir de la segunda cascada (texel de 26 mm).
- La penumbra más ancha es de `MaxRadius` texels de la cascada `+2`. Con 0,545° y 2048 se alcanza con oclusores a unos 194 m.

### Hard y PCF

Son el mismo código sin búsqueda: una muestra con radio 0, o `PCF.Samples` con `PCF.Radius` texels.

## CVars

Los valores, límites y significado están en los headers de los tres `*Settings`. `Config/Scalability.ini` aún no lista ninguna.

| Prefijo | CVars |
|---|---|
| `r.Shadows.` | `Enabled`, `Filter` (0 Hard, 1 PCF, 2 PCSS) |
| `r.Shadows.CSM.` | `Count`, `Resolution`, `Distance`, `FirstDistance`, `CasterDistance`, `Transition`, `MaxErrorTexels` |
| `r.Shadows.Cache.` | `Enabled`, `Guard`, `RefreshFraction`, `UpdatesPerFrame` |
| `r.Shadows.Bias.` | `Depth`, `Slope`, `Normal`, `MaxSlope`, `GrazingCosine` |
| `r.Shadows.PCF.` | `Radius`, `Samples` |
| `r.Shadows.PCSS.` | `SearchSamples`, `FilterSamples`, `SamplesPerTexel`, `MinRadius`, `MaxRadius`, `FarLayer` |

## Vistas de depuración

Valores nuevos de `r.Debug.View`, a continuación de `Depth`:

| Valor | Vista | Qué muestra |
|---|---|---|
| 9 | `ShadowCascades` | Rojo, verde, azul y amarillo por cascada, mezclados en las transiciones. Gris: sin sombras |
| 10 | `ShadowTexels` | Ajedrez de texels anclado al mundo. No puede moverse al mover la cámara: es la comprobación visual de la estabilidad |
| 11 | `ShadowPenumbra` | Radio en texels, de azul a rojo. Blanco: limitado por `MaxRadius`. Negro: por `MinRadius`. Sin oclusores: el color base oscurecido |
| 12 | `ShadowVisibility` | La máscara, de 0 a 1 |

## Tests

### CPU, también en CI

- `CascadeLayout`: rotar la cámara no cambia nada; al moverla en pasos de fracciones de texel, los centros solo cambian en múltiplos de 16 texels; la esfera cabe siempre en el mapa con su borde; `MakeViewProjection` y `MakeData` coinciden; todo ello también a 100 km del origen.
- `CascadeCache`: tabla de casos (primer frame, quieta, guarda a medias y agotada, luz nueva, objeto estático que cambia dentro y fuera, objeto móvil que entra y sale, CVars), el rectángulo que se copia y el ancla con la luz girando lejos del origen.
- `ShadowSampleDisk`: media cero, dentro del disco, fracción de área de un semiplano con error menor que 1/N para cualquier ángulo.
- `CullingView::ForShadowMap`: con `CpuCulling`, el mismo LOD con la cámara a cualquier distancia.
- `SunVisibilityReference`: `Trace` contra `GetHalfPlane`.

### Estabilidad en GPU

`Shaders/Test/ShadowTest.hlsl` evalúa la visibilidad en una lista fija de **puntos del mundo** con las funciones del motor. Es la clave: comparar imágenes confundiría el movimiento de los píxeles con el de la sombra. Escena con bordes en varios ángulos, postes finos, una reja Masked y mallas con LOD.

Las cuatro primeras se repiten con los tres filtros.

| Secuencia | Qué se exige |
|---|---|
| Girar 360° en pasos de 0,7° | La misma visibilidad bit a bit en todos los puntos |
| Avanzar 200 frames en pasos de 1/7 de texel, puntos lejos de transiciones | Variación máxima de 1/255 por punto, con la caché activada y desactivada. Uno de los 4000 de cada caso puede llegar a 4/255 |
| Lo mismo a 100 km del origen | Lo mismo |
| Cruzar todas las cascadas | Continua: el cambio entre frames no supera el que da la banda de transición |
| Un objeto móvil pasa por la escena | No cambia ningún punto fuera de su sombra |
| La luz gira 0,01° por frame | Con PCF y PCSS, sin retrocesos mayores de 2/255 en los bordes a 3 y 12 m. En los de 0,4 m, menores de 0,5 y solo al cambiar de texel |

**Control negativo:** el mismo test con el paso entero anulado (un desplazamiento de medio texel añadido a la colocación) tiene que fallar. Si no falla, el test no mide nada.

Además, un test de imagen completa: la máscara de una secuencia, reproyectada al frame anterior con la profundidad, sin píxeles que alternen de un lado a otro lejos de siluetas. Cubre la normal geométrica, que el test por puntos recibe exacta.

La excepción de un punto: cuando un mapa se recoloca, el rasterizador vuelve a redondear los vértices a 1/256 de texel. Si la arista de un triángulo pasa justo por el centro de un texel, ese texel puede cambiar, una vez por recolocación y con su peso en el filtro. No es un parpadeo.

Resultados, 2048:

| Secuencia | Hard | PCF | PCSS |
|---|---|---|---|
| Girar 360° | 0 bits distintos | 0 | 0 |
| Pasos de 1/7 de texel, con y sin caché, a 0 y a 100 km | 0,0040 en un punto | 0,0116 en un punto; el resto, 0,0036 | 0,0038 |
| Cruzar cascadas, por frame | 0,046 | 0,046 | 0,046 |
| Imagen reproyectada, 60 frames, 7,7 millones de píxeles | 0 | 0 | 0 |
| Luz a 0,01° por frame, bordes a 3 y 12 m: retroceso | 0 | 0 | 0,0019 |
| Lo mismo, bordes a 0,4 m | 0,91 | 0,41 | 0,46 |

Cambiar de filtro con el motor en marcha da la misma imagen que arrancar con él.

El control negativo da cambios de 0,27 a 0,40 con PCSS: el test detecta el fallo. Un objeto móvil no cambia nada fuera de su sombra.

La sombra de algo muy bajo avanza menos de lo que giran los texels, y su borde se dibuja hasta medio texel fuera de su sitio. Por eso retrocede al cambiar de texel, de 1 a 3 veces por punto en 150 frames. Es propio de un mapa de sombras; los rayos (10.3) no lo tienen. El Sol real va 36 veces más despacio que el test.

El test de imagen excluye las siluetas, el suelo donde un píxel mide más de 0,5 m y la franja de las esferas entre el borde de la luz y 21° por detrás de él, donde el sombreado ya no recibe Sol.

### Corrección en GPU

| Caso | Referencia | Tolerancia inicial |
|---|---|---|
| Borde recto a 1, 5, 20, 60 y 200 m, con radios de 0,2666°, 0,545° y 2° | `GetHalfPlane` | Error absoluto máximo 0,05; ancho del 10 al 90 % dentro del 10 %, o de 2 texels si es mayor |
| Caja, poste y dos oclusores a distinta distancia | `Trace` con 4096 rayos | Error medio 0,03 |
| Plano sin oclusores, de 0 a 87° con la luz, en cada cascada y filtro | Visibilidad 1 | Exacta: ningún píxel de acné |
| Esfera de baja y de alta resolución | Sin acné en `n.z > GrazingCosine` | Exacta |
| Caja apoyada en el suelo | El borde empieza en el contacto | Separación menor que 2 texels |
| Habitación cerrada con paredes de una sola cara | Visibilidad 0 en el interior | Exacta con paredes de 10 cm hasta 75°. Ver los límites |

Todos pasan: acné 0 de 0 a 87°, contacto a 0 texels y, en la penumbra:

| Caso | Medido |
|---|---|
| Borde recto | Error máximo de 0,037 con el radio mínimo y de 0,022 con los demás. Ancho, entre 0,94 y 1,05 del exacto; hasta 1,16 con el radio mínimo |
| Poste de 6 m | Error medio de 0,0011 |
| Caja en el suelo | 0,0044 |
| Barra a 15 m | 0,0055 |
| Tejado de una torre de 60 m | 0,0032 |
| Silla dentro de la penumbra de una torre | 0,0109 |

Los errores medios son contra 1024 rayos por punto. En la caja, 51 puntos junto al contacto fallan más (0,52 de media): su penumbra real es más estrecha que un texel.

**Límites de las fugas.** Puntos con algo de luz donde debería haber 0:

| Habitación | Hard | PCF | PCSS |
|---|---|---|---|
| Paredes de 10 cm, luz hasta 75°, de 40000 | 0 | 3 (hasta 0,042) | 5 (hasta 0,058) |
| Paredes de 10 cm, luz a 86°, de 40000 | 206 (hasta 0,59) | 816 (hasta 0,47) | 861 (hasta 0,45) |
| Sin grosor, a más de 4 texels de las aristas | 0 | 0 | 0 |
| Sin grosor, a menos de 4 texels | 18–142 | 94–331 | 96–308 |

Los filtros no arreglan las fugas de las aristas, las ensanchan: leen texels al otro lado. Todas están pegadas a la arista. Una pared sin grosor no deja sitio al bias: las habitaciones deben tener grosor en sus esquinas.

Las tolerancias se ajustan solo con una explicación en el ticket. Los valores por defecto de bias son los menores que pasan toda la tabla.

### Rendimiento

Con `RdgGpuTimer`, a 1920x1080, 4 cascadas de 2048, en una AMD Radeon RX 7900 XTX (driver 26.12.1), compilación Debug. Medias en ms y pico entre paréntesis.

Escena de Sandbox, cámara quieta, 600 frames:

| Caso | Máscara | Techos | Copiar | Dibujar mapas | Frame completo |
|---|---|---|---|---|---|
| **PCSS** (por defecto) | 0,33 (0,40) | 0,016 | 0,047 | 0,064 | 1,65 |
| PCF | 0,19 (0,21) | 0 | 0,050 | 0,066 | 1,41 |
| Hard | 0,07 (0,12) | 0 | 0,044 | 0,063 | 1,25 |
| Sin sombras | 0,004 | 0 | 0 | 0 | 0,88 |
| PCSS, sin capa lejana | 0,32 | 0,014 | 0,040 | 0,062 | 1,58 |
| PCSS, sin caché | 0,37 | 0,38 | 0,17 | 0,46 | 3,09 |
| PCSS a 4096 | 0,36 | 0,030 | 0,11 | 0,070 | 1,74 |
| PCSS, la torre y su penumbra | 0,56 | 0,008 | 0,026 | 0,039 | 1,10 |
| PCSS, luz a 15° | 0,66 | 0,014 | 0,040 | 0,062 | 2,09 |
| PCSS, luz a 5° | 1,43 (1,46) | 0,014 | 0,040 | 0,062 | 3,05 |

El coste de PCSS depende de cuánta imagen tiene oclusores altos cerca: con el Sol en el horizonte es casi toda. La copia bajó de 0,28 ms (9.4, capa entera) a 0,05 al copiar solo lo que ocupa lo móvil.

Campo de 10201 esferas en 400 m (`ShadowMaskGpuTest`, 120 frames), máscara:

| Caso | Hard | PCF | PCSS |
|---|---|---|---|
| Quieta | 0,051 | 0,134 | 0,186 |
| 5 m/s a 60 Hz | 0,051 | 0,138 | 0,170 |
| Todo móvil | 0,068 | 0,269 | 0,185 |

Lo demás no depende del filtro: con todo móvil, unos 0,85 ms de dibujar y 0,2 de copiar, más 0,11 de techos con PCSS.

**Sin medir: una GPU de gama media.** El objetivo para ella era una máscara de 1,2 ms. Si una de gama media es de 3 a 4 veces más lenta que esta, la escena de Sandbox cumple (de 1,0 a 1,3 ms) y la luz rasante no (de 4 a 6 ms). Es una estimación. Si hace falta bajar, en este orden: `FarLayer`, `FilterSamples` y PCF. No, media resolución ni ruido.

## Cambios en el código existente

Ya hechos en los headers, con valores por defecto que no cambian nada: `MeshProxy`, `DirectionalLightProxy`, `GpuInstanceData` (dos flags), `CullingView::ForShadowMap`, `MeshPipelineDesc::isDrawingBothFaces`, `DirectionalLightComponent` y `MeshComponent`.

Hechos en 9.4, porque el header y el shader o el `.cpp` tenían que cambiar a la vez:

| Dónde | Qué |
|---|---|
| `LightingConstants` y `Lighting.hlsli` | `shadowedDirectionalLight`: índice de la luz que usa la máscara, o `0xFFFFFFFF`. `LightingPass::MakeConstants` las ordena por brillo, así que recibe cuál es |
| `LightingInputs` | `RdgTextureId sunVisibility` y `ShadowView shadows` |
| `ShadeSurface` en `SurfaceLighting.hlsli` | Parámetro `float sunVisibility`. El diferido lo lee de la máscara; `Core_PBR/ShaderBase.hlsli`, de las cascadas |
| `ForwardPass` | Bindings del buffer de constantes, los mapas y un sampler. Pasa de 11 a 12 samplers, por debajo de los 16 de MoltenVK |
| `InstanceCulling`, `ClusterCulling` | `kMaxViewsPerFrame` de 8 a 16: con las sombras pueden ser 11 |
| `IndirectMeshPass::RequestPipelines` | Obedecer `isDrawingBothFaces` |
| `GpuScene` | Escribir los dos flags, también cuando solo cambian ellos, y `GetStaticCasterChanges` |
| `MaterialPrograms` | Avisar cuando un programa deja de usar el de respaldo, para invalidar la caché |
| `MaterialLibrary` | Un parámetro que cambia en un material Masked invalida la caché |
| `SceneDebugView`, `DebugViewControl` | Las cuatro vistas |
| `SceneRendererStats`, `StatsOverlay` | `CascadedShadows::Stats` |

### Cambios de los contratos en 9.4

| Contrato | Cambio y motivo |
|---|---|
| `LightBasis` | Base de Frisvad en `double`, no la de Duff et al.: el signo de esta pone la discontinuidad en el horizonte, por donde pasa el Sol |
| `CascadeLayout` | `GetCenter`, que usan la caché y los tests |
| `CascadeCache` | Las actualizaciones adelantadas comparten `UpdatesPerFrame` con las obligatorias. Sin caché, las mismas colocaciones |
| `ShadowFilterSettings` | Solo Hard, y sin registrar las CVars, hasta 9.6. `MaxRadius` 24 ya fija el borde |
| `ShadowBiasSettings` | Los valores por defecto de arriba |
| `ShadowConstants`, `CascadedShadowsInputs` | `receiverError` |
| `ShadowView`, `GBuffer` | `hasShadows`; `extent` |
| `ShadowDebugPass` | Sin mapas ni sampler hasta 9.6 |
| `GetSunVisibility` | Recibe también la normal de sombreado |
| `GpuInstanceData` | Los flags solo se ponen si algún submesh no es Blend |
| `MaterialPrograms`, `MaterialLibrary` | `GetReadyCount` y `GetMaskVersion`, para invalidar la caché |
| `MeshPipelineVariant` | `FromIndex` |
| `DeviceImpl` | 1024 timer queries, no 256: con las pasadas de sombra se agotaban al medir |

### Cambios de los contratos en 9.6

| Contrato | Cambio y motivo |
|---|---|
| `ShadowFilterSettings` | CVars registradas. `SamplesPerTexel`, nueva. Por defecto, `SearchSamples` 24 (mínimo 20) y `FilterSamples` 64. `MaxRadius` hasta 28, no 32, por los techos. `GetReach()` es el borde de los mapas |
| `ShadowConstants` | `samplesPerTexel`, en un hueco reservado: mismo tamaño |
| `ShadowSampleDisk` | `MakeSpiral` guarda sumas de prefijo; `MakeSearch` recibe tres radios y pone dos octógonos |
| `ShadowView` | `ceilings`. Quien lee `maps` tiene que declararlo y enlazarlo: máscara, vistas y Forward+ (binding 28) |
| `GetSunVisibility` y las demás de `CascadedShadows.hlsli` | Reciben los techos. `GetSunShadow` da también la penumbra |
| `CascadePlacement`, `CascadeLayout` | `anchor`. `Place` y `GetCenter` lo reciben |
| `CascadeWork` | `restored` y `drawn`, de tipo `TexelRect`: lo que se copia y lo que ocupa lo móvil |
| `ShadowDebugPass` | Lee la normal, los mapas y los techos, para la vista de penumbra |

## Plan de implementación

Cada paso deja el motor compilando y con los tests en verde.

### Ticket 9.4 — `graphics-shader-eng`

1. **Geometría.** `LightBasis`, `CascadeLayout`, `CascadeSettings` y sus tests de CPU.
2. **Un mapa.** `ShadowMaps`, `ShadowDepthPass`, `CullingView::ForShadowMap`, sin caché ni objetos móviles aparte. Test: la profundidad de un texel es la analítica, con LODs y con las dos rutas de meshlets, y Masked deja pasar la luz.
3. **Leerlo.** `ShadowConstants`, `ShadowFilter.hlsli` con la comparación por plano, `CascadedShadows.hlsli` con la elección y la transición, `ShadowMaskPass`, iluminación y Forward+. Filtro Hard. Tests de acné, contacto y fugas.
4. **Vistas de depuración** y test de estabilidad, con su control negativo.
5. **Caché.** `StaticCasterChanges`, `CascadeCache` y la capa compuesta. Con y sin caché, la misma imagen con la cámara quieta y la tolerancia de estabilidad en movimiento.
6. **Medidas** y escena de Sandbox.

Antes del paso 5, `engine-ecs-anim-eng` rellena `isMovable` e `isCastingShadows` en `SceneExtractor` y registra `CastShadows` en `EngineTypes`, con su test y `docs/formats/rscene.md`.

### Ticket 9.6 — `graphics-shader-eng`

1. `SunVisibilityReference` y `ShadowSampleDisk`, con sus tests.
2. PCF y su CVar.
3. PCSS con una capa, contra la referencia.
4. Capa lejana, con los casos de 60 y 200 m y el de dos oclusores.
5. Ajuste final del bias, medidas y repaso visual en Sandbox.

## Sandbox

Una escena de sombras, de día, que sea lo que se ve al abrir. Todo el decorado `Static`. Suelo de 400 m y, de cerca a lejos:

- **Contacto:** cajas y bolas apoyadas, una silla o mesa de patas finas, y una moneda o placa de 5 mm.
- **Penumbra:** un poste de 6 m cuya sombra se va abriendo a lo largo del suelo, y una torre de 60 m con objetos pequeños dentro de su penumbra.
- **Recortes:** una reja y un árbol Masked. Un cristal, que recibe sombra y no la proyecta.
- **Ángulos rasantes:** una rampa, una esfera grande y una pared casi paralela al Sol.
- **Fugas:** una habitación con paredes de una sola cara y una puerta.
- **Movimiento:** un objeto que gira y otro que cruza la escena.
- **Distancia:** filas de postes hasta 200 m, para ver las transiciones y el final.

Controles: las flechas mueven el Sol (`sys.Sandbox.Sun.Elevation`, `.Azimuth`), F2 cambia de vista y F3 enseña las cascadas redibujadas y, con `r.RDG.GpuTimings`, el tiempo de GPU. `sys.Sandbox.Motion.Speed` a 0 para lo que se mueve. F4 cambia de filtro (`r.Shadows.Filter`). El techo de la habitación tiene grosor para que se vea desde arriba.

Para la penumbra: el poste de 6 m, la torre y sus objetos pequeños, y F2 hasta la vista de penumbra. F4 compara los tres filtros en el mismo sitio.

Qué mirar: con la vista de texels, el ajedrez queda clavado al suelo al volar. Sin ella, ningún borde repta al avanzar despacio ni cambia al girar, y no se ve dónde acaba cada cascada.

## Lo que viene después

- **9.1 y 9.5 (point y spot).** `ShadowDepthPass`, los `*Settings` de filtro y bias, `ShadowFilter.hlsli` y los flags de movilidad valen tal cual. Cambia cómo se obtiene el radio: `radio de la fuente * (receptor - oclusor) / oclusor`. Necesitan un atlas (`ShadowDepthTarget` gana un rectángulo e `IndirectMeshPass::Draw` un viewport), más vistas de culling por frame, y el tamaño de fuente. `PunctualLightProxy` ya lo da (9.1): `sourceRadius`, `isCastingShadows`, `isMovable` y `objectId`, estable entre frames, para la caché. No usan la máscara: son muchas, y se evalúan en el bucle de luces.
- **10.3 (rayos).** Escribe la textura de `ShadowMaskPass` con el mismo significado. Los translúcidos siguen con las cascadas, y sin soporte de RT todo sigue como aquí. `SunVisibilityReference` sirve de referencia para los dos.
- **11.8 (niebla).** Lee `ShadowView` con el filtro Hard.

## Fuentes

- Reeves, Salesin y Cook, «Rendering Antialiased Shadows with Depth Maps», SIGGRAPH 1987.
- Engel, «Cascaded Shadow Maps», ShaderX5, 2006.
- Valient, «Stable Rendering of Cascaded Shadow Maps», ShaderX6, 2008.
- Zhang et al., «Parallel-Split Shadow Maps for Large-scale Virtual Environments», VRCIA 2006.
- Lauritzen, Salvi y Lefohn, «Sample Distribution Shadow Maps», I3D 2011. Descartada.
- Acton, [«CSM Scrolling»](https://advances.realtimerendering.com/s2012/insomniac/Acton-CSM_Scrolling(Siggraph2012).pdf), SIGGRAPH 2012, Insomniac Games.
- Fernando, «Percentage-Closer Soft Shadows», SIGGRAPH 2005 Sketches.
- Guennebaud, Barthe y Paulin, «Real-time Soft Shadow Mapping by Backprojection», EGSR 2006.
- Isidoro, «Shadow Mapping: GPU-based Tips and Techniques», GDC 2006.
- Holbert, «Saying Goodbye to Shadow Acne», GDC 2011.
- Vogel, «A Better Way to Construct the Sunflower Head», Mathematical Biosciences 44, 1979.
- Frisvad, «Building an Orthonormal Basis from a 3D Unit Vector Without Normalization», JGT 16(3), 2012.
- Duff et al., «Building an Orthonormal Basis, Revisited», JCGT 6(1), 2017. Descartada.
- Hanika, «Hacking the Shadow Terminator», Ray Tracing Gems II, 2021.
- Microsoft, [«Common Techniques to Improve Shadow Depth Maps»](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps).
- NASA, [Sun Fact Sheet](https://nssdc.gsfc.nasa.gov/planetary/factsheet/sunfact.html): el Sol mide 1919 segundos de arco de diámetro a 1 UA, es decir, 0,5331°, o 0,2666° de radio.
- Filament v1.82.0, [`LightManager.h`](https://github.com/google/filament/blob/v1.82.0/filament/include/filament/LightManager.h).
