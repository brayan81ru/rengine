# Sombras

Contrato de los Tickets 9.4 (cascadas del Sol), 9.6 (filtros PCF y PCSS) y 9.5 (luces point y spot). Los detalles de cada tipo están en sus headers, en `Source/RealityRenderer/Private/Shadows`; aquí se explica cómo encajan, por qué son así y en qué orden se implementan.

**Estado.** Implementado: en 9.4, cascadas, caché, filtro Hard, máscara, vistas y escena de Sandbox; en 9.6, PCF, PCSS (el filtro por defecto), la capa lejana, el mapa de techos y la copia parcial; en 9.5, las sombras de las luces point y spot, en [su sección](#sombras-de-luces-point-y-spot-95). Todo lo anterior a ella trata del Sol, salvo el filtro y el bias, que son comunes.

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

2048 es el valor por defecto y 4096 el recomendado para el perfil Epic. 8192 con cuatro cascadas ocupa 2 GiB y ningún perfil lo usa: ver [Memoria](#memoria-y-el-límite-por-asignación).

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

`Shaders/Shadows/ShadowFilter.hlsli` no sabe de cascadas: recibe un mapa, el punto en texels, el plano de la superficie y un radio. 9.5 lo reutiliza.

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

En casi toda la imagen un punto ve todo el Sol o nada, y saberlo buscando y filtrando es lo que más cuesta. `ShadowCeilingPass` guarda, por cada zona del mapa, el **plano** que mejor se ajusta a sus texels y entre qué alturas sobre él están todos. Hay cuatro niveles, mips de una textura: zonas de 8, 16, 32 y 64 texels. La idea es la del mapa jerárquico de Guennebaud et al.; el plano es lo que añade 9.5b. Con una profundidad constante por zona, una superficie que la luz roza parecía taparse a sí misma, y con el Sol bajo la respuesta era casi siempre «quizá».

`GetCasterBounds` lee las zonas que rodean al punto, de la mayor a la menor. Lo más alto que hay dice hasta dónde puede llegar su penumbra, y con ese radio se lee el siguiente nivel, más ajustado. Con eso se sabe:

- si no hay nada sobre el plano: visibilidad 1, sin leer el mapa;
- si todos los texels tapan: visibilidad 0. Cuando los oclusores se reparten entre las dos capas, solo si no hay huecos en ninguno de los dos mapas;
- si algún oclusor puede dar una penumbra de más de 4 texels. Si no, bastan los 4x4 texels y un octógono pequeño: 12 lecturas en lugar de 28;
- si hay oclusores para la capa lejana. Si no, no se busca.

La respuesta es conservadora: puede decir «quizá» sin necesidad, nunca lo contrario, así que ahorra lecturas sin cambiar el resultado del filtro. Por eso `MaxRadius` se limita a 28. Los techos ocupan 1/12 de lo que ocupan los mapas.

Se probó además a saltarse el filtro donde toda la búsqueda está tapada: ahorraba de un 2 a un 6 % y podía dar saltos junto a huecos finos. Descartado.

### Ahorros de 9.5b

Medidos en el escenario de referencia; las cifras están en [performance.md](performance.md).

- **Luces que no se notan.** `r.Shadows.Local.MinContribution` (1/128): si lo que añade una luz a un píxel es menos de la mitad de esa fracción de la luz que ya tiene, su sombra no se lee; hasta la fracción entera, se funde. El error por luz no pasa de 1/256 de la luz del píxel, menos de medio paso de una imagen de 8 bits. De día es casi todo el coste de las farolas. Con 0 se leen todas.
- **Mapas mezclados.** Donde se funden dos cascadas, o los dos mapas de la capa lejana, cada uno usa la parte de las muestras que le toca, con un mínimo de la mitad: el resultado tiene los mismos pasos que con uno solo.
- **De espaldas al Sol.** La máscara no lee nada donde la normal de sombreado no mira hacia él: la iluminación ya es 0.
- **Cuentas fuera del bucle.** `ShadowReader` tiene lo que no cambia de una muestra a otra, y el reparto entre capas solo se calcula si los techos dicen que hay oclusores a los dos lados.

Se probó y se descartó, porque daba peor sombra o no ahorraba:

| Idea | Resultado |
|---|---|
| `SamplesPerTexel` de 8 a 4 | Ahorra hasta 0,3 ms, pero el escalón en la arista del cubo sube de 0,0098 a 0,0126 y falla su test |
| Una de cada dos muestras de búsqueda en las losetas de 128 | Ahorra 0,6 ms de noche, pero un barrote de 15 mm tiene escalones de 0,042 en lugar de 0,005 |
| Saltarse, muestra a muestra, las zonas que se sabe que están vacías o llenas | Cuesta un 30 % más: la comprobación es más cara que la lectura |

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

Los valores, límites y significado están en los headers de los `*Settings`. `Config/Scalability.ini` lista en los cinco perfiles las que cambian calidad por tiempo o memoria; High tiene los valores por defecto. No lista las de bias, bordes ni caché: de ellas depende que la sombra sea correcta, y no cuánto cuesta. Las de `r.Shadows.Local.` ya están en el archivo: el registro guarda los nombres que aún no existen hasta que alguien los registra.

| Prefijo | CVars |
|---|---|
| `r.Shadows.` | `Enabled`, `Filter` (0 Hard, 1 PCF, 2 PCSS) |
| `r.Shadows.CSM.` | `Count`, `Resolution`, `Distance`, `FirstDistance`, `CasterDistance`, `Transition`, `MaxErrorTexels` |
| `r.Shadows.Cache.` | `Enabled`, `Guard`, `RefreshFraction`, `UpdatesPerFrame` |
| `r.Shadows.Bias.` | `Depth`, `Slope`, `Normal`, `MaxSlope`, `GrazingCosine` |
| `r.Shadows.PCF.` | `Radius`, `Samples` |
| `r.Shadows.PCSS.` | `SearchSamples`, `FilterSamples`, `SamplesPerTexel`, `MinRadius`, `MaxRadius`, `FarLayer` |
| `r.Shadows.Local.` (9.5) | `Enabled`, `MaxLights`, `AtlasSize`, `AtlasPages`, `MaxResolution`, `ResolutionScale`, `Hysteresis`, `BlendFrames`, `MinPixels`, `FacesPerFrame`, `AheadFacesPerFrame`, `FaceBlend`, `NearPlane`, `MaxErrorTexels`, `FilterSamples`, `SearchSamples`, `MinContribution` (9.5b), `MaxDistance` |
| `r.Lights.` (9.5) | `MaxDistance`, `DistanceFade` |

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
| Un objeto móvil pasa por la escena | No cambia ningún punto iluminado fuera de su sombra; donde ya había penumbra, como mucho 0,01 |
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

## Sombras de luces point y spot (9.5)

Implementado y medido en Windows. Los detalles están en los headers `LocalShadow*`, `ShadowAtlas*`, `ShadowTile`, `ShadowTextureFactory` y `PunctualLightDistance`; lo que cambió respecto al diseño, en [su tabla](#cambios-de-los-contratos-en-95).

### Decisiones

| Exigencia | Cómo se cumple |
|---|---|
| El sitio es para lo que se ve | Prioridad, atlas y caras van primero a las luces cuyo volumen toca el frustum, también las de detrás que iluminan algo visible. Las demás guardan su mapa solo si queda sitio |
| Girar la cámara no cambia nada a la vista | La importancia no depende de hacia dónde se mira; al girar, una luz visible conserva su lado, y una que entra no ilumina hasta tener mapa y luego se funde |
| Alcance por luz | `MaxDistance` y `MaxShadowDistance`, con un fundido por distancia |
| Los bordes no reptan | El mapa solo depende de la luz. Mover la cámara no lo toca |
| Cambiar de resolución no se ve | Histéresis, y los dos mapas mezclados durante 16 frames |
| Demasiadas luces, sin saltos | Primero menos texels a las menos importantes; después, la sombra de la última se funde hasta 0 antes de perder su sitio |
| Las luces quietas no redibujan | Caché por cara, con las dos capas de las cascadas |
| Penumbra física | `radio * (1/b - 1/z)`, lineal en la profundidad guardada. El filtro del Sol sirve tal cual |
| Sin costuras entre caras | Cada cara lleva un borde con todo lo que lee el filtro, y junto a la arista se mezclan las dos |
| Sin acné ni peter-panning | La comparación con el plano también es exacta en perspectiva |
| Sin error de validación | Ninguna textura supera el límite por asignación del dispositivo |

### El frame

```
G-buffer
Sol: cascadas y máscara                                           (como ahora)
LocalShadowPlanner                 qué luces y con cuántos texels          CPU
LocalShadowCache                   qué losetas y qué caras se dibujan      CPU
Estáticas:         por cara, culling -> limpiar la loseta -> dibujar
Copias:            capa estática -> compuesta, una pasada por página
Móviles, directas: por cara, culling -> dibujar encima
Con PCSS, los techos de lo que ha cambiado
LightGrid                          PunctualLightData::shadow, el índice de su sombra
Lighting y Forward+                leen el atlas en el bucle de luces
```

Este orden agrupa los cambios de estado de cada capa del atlas: alternar dibujar y copiar por cara obligaría a descomprimir la profundidad en cada una.

| Tipo | Responsabilidad |
|---|---|
| `LocalShadowSettings` | Las CVars |
| `LocalShadowShape`, `LocalShadowLayout` | Geometría de cada cara. Funciones puras |
| `LocalShadowRequest`, `LocalShadowPlanner` | Importancia, resolución y presupuesto |
| `ShadowTile`, `ShadowAtlasAllocator` | Qué trozo del atlas tiene cada uno |
| `LocalShadowMap`, `LocalShadowEntry`, `LocalShadowWork`, `LocalShadowCache` | Qué se guarda y qué se dibuja |
| `ShadowAtlas`, `ShadowTextureFactory` | Las texturas y su límite |
| `LocalShadowsInputs`, `LocalShadows`, `LocalShadowView` | Une lo anterior y lo da a quien ilumina |
| `LocalShadowData`, `LocalShadowFaceData` | Lo que leen los shaders |

### Proyecciones

**Point: seis caras de un cubo.** Las alternativas:

- *Doble paraboloide y octaedro:* proyecciones curvas. El rasterizador une los vértices con rectas y los triángulos grandes salen torcidos: fugas y acné.
- *Tetraedro:* cuatro vistas, pero más anchas, con peor reparto de texels, y aristas que no siguen los ejes.
- *Cubemap de hardware:* todas las luces con el mismo tamaño, y el filtro no controla qué lee al cruzar una arista. PCSS necesita la profundidad de cada texel en un plano conocido.

**Spot: una vista** hasta 60° de semiángulo. Más allá, un plano se deforma demasiado (a 90° es imposible) y se usan las cinco caras de un cubo que miran hacia delante. La farola de los presets (70°) cae ahí.

El cubo de una luz point sigue los ejes del mundo, así que girar su entidad no redibuja nada.

**Profundidad invertida, `a/z + b`.** El plano cercano es el mayor de `NearPlane` y el radio de la fuente: nada de dentro de la bombilla tapa su luz. El lejano, el alcance.

**D32.** Con 16 bits y un plano cercano de 1 cm, un paso a 5 m serían unos 38 mm, más que un texel; con 5 cm, unos 8 mm, casi todo el bias.

**Nivel de detalle.** Sale de la distancia a la **luz** (`CullingView::ForPunctualShadow`), para que el error sea siempre `MaxErrorTexels`. Es el mismo en todas las caras, así que no hay grietas entre ellas, y la caché no caduca al mover la cámara.

### Filtro

Con el receptor a una profundidad `z` y el oclusor a `b`, por triángulos semejantes, el disco de la luz proyectado en el mapa mide:

```
radio en texels = radio de la fuente * (1/b - 1/z) * focal
```

`1/b - 1/z` es la diferencia de profundidades guardadas entre `a`. Es la misma cuenta que en el Sol con otras unidades:

| `ShadowFilter.hlsli` | Sol | Point y spot |
|---|---|---|
| Altura sobre el plano | metros | 1 / metros |
| `metersPerDepth` | `1 / depthScale` | `1 / depthScale` |
| `texelsPerMeter` | `tan(radio) / texel` | `sourceRadius * focal` |
| `hiddenPerMeter` (un cuarto de texel) | `4 / texel` | `4 * focal * z` |
| Pendiente del plano | constante | constante: `1/z` de un plano es lineal en la pantalla |

Con `N` la normal geométrica y `d` el punto, ambos en ejes de la cara: `1/z(u, v) = (N.x u + N.y v + N.z) / dot(N, d)`. `MaxSlope` limita `|dot(N, d)|` por abajo a `|d| / sqrt(1 + MaxSlope²)`.

**Elipse.** Lejos del eje, la fuente se ve en el plano del mapa como una elipse, alargada `|d| / z` hacia fuera (1,41 en el centro de una arista y 1,73 en la esquina). Sin ello la penumbra sería un 29 % más estrecha en la arista y un 42 % en la esquina. `ShadowPlane` gana una matriz 2x2, la identidad para el Sol, que multiplica las muestras del filtro; la prueba del cono en la búsqueda usa su inversa. El eje largo se limita a `MaxRadius`.

**Bias.** Los mismos parámetros, con el texel a la distancia del punto, `z / focal`. Se desplaza el punto en el mundo y luego se proyecta. `receiverError` es fijo para cada resolución y sale de la loseta que la luz **necesita** (`neededSide`), no de la que le toca si el atlas está lleno: con la que le toca, una loseta pequeña daba un error enorme y la luz atravesaba las paredes.

**Selector.** `r.Shadows.Filter` vale para todas. `Local.FilterSamples` limita las muestras aparte, porque un píxel puede tener varias luces. Los primeros `N` puntos de la espiral ya son un disco para cualquier `N`.

**Búsqueda.** Las luces locales tienen su propia lista, `Local.SearchSamples` (48). Un barrote junto a una bombilla da una penumbra ancha con pocos texels de oclusor: con las 24 muestras del Sol, la búsqueda no lo encontraba en parte de la penumbra y quedaba un escalón de 0,135; con 48 es de 0,034. El Sol sigue con las suyas y no paga.

**Mezclas exactas.** El shader acumula oclusión, no visibilidad: un punto del todo iluminado o del todo tapado da 1 o 0 exactos, sean cuales sean los pesos de caras, capas y mapas.

**Sin costuras.** Alrededor de los 90° de cada cara hay un borde de `alcance del filtro + 4 + FaceBlend` texels, así que ninguna muestra sale de su loseta. A menos de `FaceBlend` texels de una arista se evalúan las dos caras (tres en una esquina) con pesos que valen lo mismo en ella: la sombra es continua aunque los texels sean otros. Con losetas de 512 son un 4 % de los puntos.

**Loseta ancha.** `MaxRadius` son 24 texels, y un oclusor pegado a la bombilla da más. Con una bombilla de 3 cm y losetas de 1024 (`focal` 478) ocurre a menos de unos 60 cm de ella: una pantalla de lámpara, una mano. Cada cara de 512 o más tiene por ello una segunda loseta de 256 con menos resolución, que hace de la capa lejana del Sol, con el mismo reparto por altura y la misma CVar (`PCSS.FarLayer`). Se dibuja con las listas del mismo culling. Llega a una tangente de 0,25; más allá se limita y se ve en blanco en la vista de penumbra.

**Techos.** El mismo `ShadowCeilingPass`: las losetas son múltiplos de 64 texels, los de la zona más grande. Los vecinos de otra loseta solo pueden dar un falso «sí».

### Resolución y presupuesto

`LocalShadowPlanner`. La importancia es el radio del alcance de la luz en píxeles, `alcance * focal de la cámara / distancia`. No cuenta el brillo: una lámpara que parpadea o la exposición automática cambiarían los mapas.

Un texel a media distancia del alcance mide lo que un píxel (por `ResolutionScale`). Con la cámara por defecto a 1080p (focal de unos 1260 píxeles), una bombilla de 10 m de alcance:

| Distancia | Texels que hacen falta | Loseta con High |
|---|---|---|
| 10 m | 1328 | 1024, el máximo |
| 20 m | 698 | 1024 |
| 40 m | 383 | 512 |
| 80 m | 225 | 256 |

**Lo que cabe** en una página de 4096 por capa, con las losetas anchas, usando 7/8:

| Losetas | Point | Spot |
|---|---|---|
| 1024 | 2 | 13 |
| 512 | 7 | 44 |
| 256 | 37 | 224 |
| 128 | 149 | 896 |

Al faltar sitio se reduce a la mitad la loseta de la menos importante, y se repite. No vuelve a crecer hasta que todo quepa en 3/4: ese margen evita que oscile.

**Luces fuera de la vista.** El planificador ordena primero las luces cuyo volumen (esfera o cono) toca el frustum, y solo entre ellas reparte texels y `MaxLights`. Las demás van detrás: conservan o preparan su mapa si queda sitio, y son las primeras en perderlo.

Al girar sin avanzar:

- Una luz que sigue a la vista conserva su lado.
- Una que vuelve a entrar y tiene mapa conserva el que tenía.
- Una nueva toma lo que queda hasta 3/4 del atlas, para que también quepan las siguientes.
- Solo si ni así cabe todo en 7/8 se reducen las otras, mezcladas como cualquier cambio de lado.

**Una luz que entra sin mapa** no ilumina hasta tenerlo (`readiness` 0) y luego sube hasta su valor en `BlendFrames`. No atraviesa las paredes ni aparece de golpe. Casi nunca se ve: las luces de fuera preparan su mapa con las caras que sobran.

**Más luces a la vista que `MaxLights`.** La primera que se queda fuera fija un corte, y la intensidad de la sombra de las demás es `smoothstep(corte, 1,3 corte, importancia)`. Va hacia ese valor en `BlendFrames`, porque al girar el corte puede cambiar de golpe. `MinPixels` funciona igual para las luces lejanas, sin tiempo.

**Distancias.** `MaxDistance` apaga la luz y `MaxShadowDistance` solo su sombra, las dos según la distancia de la cámara al centro de la luz. Se funden en la última parte (`r.Lights.DistanceFade`, 0,2). `r.Lights.MaxDistance` y `r.Shadows.Local.MaxDistance` ponen un límite para todas; cuenta el menor, y 0 es sin límite. Una luz apagada por distancia no pide mapa.

Dos consecuencias que hay que conocer:

- **Una sombra que se funde deja pasar luz por las paredes**, por `MaxLights`, por `MinPixels` o por `MaxShadowDistance`. Es inevitable sin apagar la luz. `MaxLights` debe bastar para la escena; el contador de luces lo enseña.
- Crear o borrar una luz es un cambio de la escena y puede reducir a otras.

**Caras por frame.** Como mucho `FacesPerFrame` (36, seis luces point), por este orden: visibles sin mapa, móviles, estáticas que han cambiado, cambios de resolución y luces que no se ven, estas con un máximo de `AheadFacesPerFrame` (6). Una luz visible que lleva 8 frames esperando pasa delante. Con lo que no entra:

- Sin mapa todavía: la luz no ilumina.
- Con mapa: se usa el último, con la posición de luz con que se dibujó. La sombra llega tarde, pero encaja.

### Caché

| Luz | Escena | Qué se dibuja |
|---|---|---|
| Quieta | Quieta | **Nada** |
| Quieta | Algo móvil se mueve en una cara | Esa cara: copiar su rectángulo y lo móvil |
| Quieta | Lo móvil está quieto | **Nada**: la caché sabe qué objetos hay en cada cara y si se han movido |
| Quieta | Algo estático cambia en una cara | Esa cara, entera |
| Se mueve | Cualquiera | Todas sus caras, con un solo culling para lo estático y lo móvil |

La caché compara la forma de la luz, no confía en `isMovable`: una lámpara `Movable` que lleva 8 frames quieta cuesta lo mismo que una `Static`. Cambiar color, intensidad o radio de la fuente no redibuja nada.

Las caras en las que la CPU no ve ningún objeto se limpian sin culling.

Una loseta ocupa el mismo sitio en la capa estática y en la compuesta. Desperdicia la mitad con una luz en movimiento, pero copiar es trivial y hay un solo asignador.

### Deferred y Forward+

`ShadeSurface` hace la misma llamada en las dos rutas, dentro del bucle de luces y solo si la atenuación y `dot(n, l)` son mayores que 0:

```
const float visibility = GetPunctualVisibility(luz, posición, normal geométrica, normal de sombreado);
```

- **Deferred:** reconstruye la normal geométrica con `GeometricNormal.hlsli`, una vez por píxel y solo si alguna luz de su celda tiene sombra.
- **Forward+:** la de las derivadas, como ya hace con el Sol. Los translúcidos reciben sombra y no la proyectan.
- **Sin máscara por luz:** serían una textura y una pasada por cada una.
- Sin samplers nuevos en Forward+: siguen siendo 12 de los 16 de MoltenVK.

### Memoria y el límite por asignación

| | Low | Medium | High | Epic | Cinematic |
|---|---|---|---|---|---|
| Cascadas | 24 MiB | 128 | 128 | 512 | 512 |
| Atlas | 32 MiB | 128 | 128 | 256 | 512 |

**El error de 8192 con cuatro cascadas.** `ShadowMaps` pide una sola textura de 8 capas: 2 GiB justos más los metadatos. NVRHI da a cada textura su propia asignación (`vulkan-texture.cpp`), y Vulkan limita cada una a `maxMemoryAllocationSize`, que en muchos drivers son 2 GiB. No falta memoria: es demasiada de una vez.

La corrección, en dos partes:

1. **Dos texturas en `ShadowMaps`**, la estática y la compuesta, de `count` capas y 1 GiB cada una. Así 8192 con cuatro cascadas (R7.8) funciona donde el límite es de 2 GiB. `GatherShadow` recibe un `struct ShadowMapPair { Texture2DArray<float> fixedMaps; Texture2DArray<float> composedMaps; }` y elige con `slice >= cascadeCount`; los índices de capa y los techos no cambian.
2. **`ShadowTextureFactory` para todas**, también el atlas: pregunta al driver el tamaño real con una textura virtual, que no reserva memoria, y divide el lado entre dos hasta que quepa, con un aviso. `ShadowMaps` da entonces la resolución que tiene (`GetResolution`), y `CascadedShadows` la pone en sus `CascadeSettings` antes de calcular nada.

Vulkan solo garantiza 1 GiB: ahí 8192 baja a 4096. Ningún perfil usa 8192.

### Vistas de depuración

Valores nuevos de `r.Debug.View`. Los tres primeros muestran, en cada píxel, la luz con sombra que más ilumina ahí:

| Valor | Vista | Qué muestra |
|---|---|---|
| 13 | `LocalShadowTexels` | Ajedrez de texels, con un color por cara. Fijo al mundo |
| 14 | `LocalShadowPenumbra` | Como `ShadowPenumbra` |
| 15 | `LocalShadowVisibility` | De 0 a 1 |
| 16 | `LocalShadowCount` | Cuántas sombras se evalúan: de azul (1) a rojo (8 o más) |
| 17 | `ShadowAtlas` | La primera página. Un marco verde: guardada; amarillo: con algo móvil; rojo: redibujada en este frame |

`StatsOverlay` enseña los contadores de `SceneRendererStats`: luces con sombra, caras dibujadas, luces en espera y ocupación.

### Rendimiento

`LocalShadowTimeGpuTest`, a 1920x1080 en una AMD Radeon RX 7900 XTX (driver 26.12.1), compilación Release y sin capas de validación, con 10000 esferas estáticas. Medias de 60 frames, en ms. «Leer» es lo que sube la iluminación respecto a las mismas luces sin sombra; «CPU», lo que suben declarar, compilar y grabar el frame entero.

| Caso, con PCSS y High | Leer | Dibujar | Culling | Copiar | Techos | CPU |
|---|---|---|---|---|---|---|
| 8 luces, todo quieto | 0,77 | 0 | 0 | 0 | 0 | 0,1 |
| Una bola se mueve entre ellas (10 caras) | 0,78 | 0,07 | 0,08 | 0,04 | 0,00 | 0,6 |
| Una luz point se mueve (6 caras) | 0,78 | 0,17 | 0,10 | 0 | 0,02 | 0,5 |
| Y además una linterna en la cámara | 0,91 | 0,08 | 0,02 | 0 | 0,01 | 0,2 |
| 64 luces, todo quieto | 0,90 | 0 | 0 | 0 | 0 | 0,3 |
| 64 luces, la cámara avanza a 4,8 m/s | 1,33 | 0,03 | 0,02 | 0,00 | 0,00 | 0,4 |
| 64 luces, 6 se mueven (30 caras) | 1,21 | 0,53 | 0,46 | 0 | 0,00 | 1,6 |

Con las mismas 8 luces quietas, leer cuesta 0,17 con Hard, 0,45 con PCF y 0,72 con PCSS sin losetas anchas.

Contra los objetivos, que eran para una GPU de gama media:

| Parte | Objetivo | Aquí | En una 3 a 4 veces más lenta (estimación) |
|---|---|---|---|
| Leer (PCSS, High) | 2,0 | 0,77 | 2,3 a 3,1: **no se cumpliría** |
| Un objeto móvil | 0,3 | 0,19 | 0,6 a 0,8: **no se cumpliría** |
| Una luz point en movimiento | 0,6 | 0,29 | 0,9 a 1,2: **no se cumpliría** |
| Una linterna | 0,25 | 0,11 | 0,3 a 0,4: **no se cumpliría** |
| CPU con 64 luces y 10000 objetos | 0,2 | 0,3 | |

**Sin medir: una GPU de gama media.** Si hace falta bajar la lectura, en este orden: el perfil Medium (32 y 32 muestras, sin losetas anchas), `Local.FilterSamples`, y PCF para las luces con penumbra menor que `MinRadius`. No, ruido ni media resolución. El culling es la mitad de lo que cuesta dibujar: son varias pasadas por cara, y la salida es un culling que procese varias a la vez.

**El Sol no paga.** Contra la versión anterior, medidas alternas: la máscara PCSS cuesta 0,187 ms (antes 0,193) y la imagen es la misma: en 320 imágenes de 1024x1024, con los tres filtros, quieta y en movimiento, 4 píxeles difieren en 1/255. La iluminación de una escena sin luces locales sube 0,02 ms.

### Resultados

Con las capas de validación de sincronización, sin mensajes:

| Prueba | Resultado |
|---|---|
| 300 frames con todo quieto | 0 caras |
| Girar con 36 y con 6 caras por frame | 0 fugas, 0 saltos, 0 cambios de lado a la vista |
| Avanzar sin cambiar de resolución, tres filtros | Como mucho 0,0004; a 100 km, 0,0002 |
| Cambiar de resolución | 0,059 por frame; sin mezcla, 1 |
| Arista del cubo, por paso | 0,0098 (0,0083 en el centro de una cara); sin `FaceBlend`, 0,0285 |
| Habitación con la luz dentro, 40000 puntos, también a 100 km | 0 oscuros dentro y 0 iluminados fuera |
| Borde recto, fuentes de 1, 3 y 10 cm | Error máximo de 0,045 |
| Caja, poste y oclusor a 20 cm de la bombilla | Error medio de 0,0015 a 0,016 |
| Barrotes de 6, 15 y 30 mm | Escalón máximo de 0,034; error máximo de 0,095 |
| Caja apoyada en el suelo | 0 mm de separación |
| Spots de 15, 60, 70 y 90° | 0 puntos mal |
| 8192 con cuatro cascadas y el atlas al máximo | Sin mensajes. El atlas de 8192 con 4 páginas baja a 4096 |

En la caja y el poste, algunos puntos junto al borde fallan del todo: allí la penumbra real es más estrecha que un texel.

### Tests

**CPU, también en CI:**

- `LocalShadowLayout`: `MakeViewProjection` y los datos de los shaders coinciden, también a 100 km del origen; todo punto dentro del alcance cae en alguna cara, a más del alcance del filtro del borde de su loseta; en una arista, las dos caras dan la misma `z`; semiángulos de 1, 60, 61 y 90°.
- `ShadowAtlasAllocator`: sin solapes, liberar todo deja las páginas enteras, y 100000 operaciones al azar con semilla fija.
- `LocalShadowPlanner`: las luces a la vista van primero; girar no cambia el lado de ninguna que se vea; ir y volver por un límite no cambia la resolución dos veces; al recorrer 200 luces con `MaxLights` 16, la intensidad no varía entre frames más de lo que da la velocidad, y quien pierde su sitio valía 0.
- `LocalShadowCache`: la tabla de arriba, cada orden de prioridad, lo que no entra en el límite y el atlas lleno.
- `PunctualVisibilityReference`: `Trace` contra el semiplano.
- `Config/Scalability.ini`: todas sus CVars existen, los cinco perfiles listan las mismas y High es igual a los valores por defecto.

**Estabilidad en GPU**, por puntos del mundo como en 9.4 y con los tres filtros:

| Secuencia | Qué se exige |
|---|---|
| Girar 360° con más luces de las que caben, con 36 y con 6 caras por frame | Ninguna luz que entra atraviesa una pared, aparece de golpe ni cambia de lado a la vista |
| Un barrote junto a la bombilla | Su penumbra no tiene escalones de más de 0,05 |
| Avanzar 200 frames sin cambiar de resolución | Variación máxima de 1/255 |
| Lo mismo a 100 km del origen | Lo mismo |
| Acercarse de 80 a 5 m | Continua en cada cambio: por frame, no más que la diferencia entre los dos mapas entre `BlendFrames` |
| Cruzar una arista del cubo en pasos de 1/8 de texel | Continua: no más que en el centro de una cara |
| Un objeto móvil pasa por la escena | No cambia ningún punto fuera de su sombra |
| 300 frames con luces `Static` y todo quieto | `staticShadowFaces` y `movableShadowFaces` valen 0 desde que hay mapa. **Es la aceptación del ticket** |
| Con y sin caché | La misma imagen |

**Controles negativos**, que tienen que fallar: sin `FaceBlend`, el de la arista; con `BlendFrames` 0, el de acercarse.

**Corrección en GPU**, con las tolerancias del Sol:

| Caso | Referencia |
|---|---|
| Borde recto a varias distancias, con fuentes de 1, 3 y 10 cm, en el centro, junto a una arista y en una esquina | Semiplano, con `GetPenumbraRadius` |
| Caja, poste y oclusor a 20 cm de la bombilla | `Trace` |
| Habitación con la luz dentro: suelo, paredes y techo sin oclusores | Visibilidad 1. Exacta |
| La misma, vista desde fuera, paredes de 10 cm | Visibilidad 0. Exacta a más de 4 texels de las aristas |
| Caja apoyada en el suelo | Separación menor que 2 texels |
| Spots de 15, 60, 70 y 90° | Sin luz fuera del cono ni corte dentro |

**Memoria:** 8192 con cuatro cascadas y el atlas al máximo, sin mensajes de validación. Con un `maxMemoryAllocationSize` falso de 1 GiB, bajan de resolución.

### Cambios en el código existente

| Dónde | Qué |
|---|---|
| `GpuProfile.cpp`, `DeviceConfig.cpp` | Leer `VkPhysicalDeviceVulkan11Properties::maxMemoryAllocationSize` y copiarlo |
| `ShadowMaps`, `ShadowView` | Las dos texturas y `GetResolution`. `ShadowView::composedMaps` |
| `CullingConstants` y `Culling.hlsli` | `viewpoint` (vec3 y un hueco: de 256 a 272 bytes). `InstanceCulling.hlsl`, `ClusterTests.hlsli` y `CpuCulling` lo restan antes de medir la distancia. Con la cámara es 0 y nada cambia |
| `GpuInstanceData` | `kFlagCaster` (1 << 5), en todo lo que proyecta: el culling de una luz en movimiento |
| `InstanceCulling`, `ClusterCulling` | `kMaxViewsPerFrame` de 16 a 80: 8 del Sol, 64 caras y las demás |
| `ShadowDepthPass` | `kMaxPassesPerFrame` de 16 a 144 (dos losetas por cara); el rectángulo, y el triángulo que lo limpia |
| `IndirectMeshPass::Draw` | Un `TexelRect` opcional para viewport y scissor. `ViewConstants::extent` es el de la loseta |
| `DeviceImpl` | Más de 1024 timer queries, solo si se agotan al medir |
| `ShadowConstants` | `reserved0` pasa a ser `localFilterSampleCount`, y se añade `localSearchSamples` (de 1776 a 2560 bytes). `CascadedShadows` rellena el filtro y el bias **también sin Sol** |
| `ShadowFilter.hlsli` | `ShadowPlane` gana `resolution` (la de `ShadowConstants` es la del Sol), la elipse y la escala de la búsqueda, `maxRadius` de la loseta entre el global |
| `Shaders/Shadows/LocalShadows.hlsli` | Nuevo: elegir cara, `MakePunctualPlane`, `GetPunctualVisibility` |
| `PunctualLightData` | `reserved0` pasa a ser `uint shadow`: mismo tamaño |
| `PunctualLightList`, `LightGrid` | Reciben `LocalShadowView::shadowOfLight` |
| `LightingInputs`, `LightingBindings` | `LocalShadowView`, y seis bindings más: constantes, atlas, techos, luces, caras y el sampler de punto. Forward+ deja de declarar aparte las constantes y el sampler |
| `SceneRenderer` | Crear `LocalShadows` y llamarlo entre las sombras del Sol y `LightGrid`; `Invalidate` con las mismas reglas |
| `SceneDebugView`, `DebugViewControl`, `ShadowDebugPass` | Las cinco vistas |
| `PunctualLightProxy`, los dos componentes, `SceneExtractor` y `rscene.md` | `maxDistance` y `maxShadowDistance` |
| `GpuScene` | `GetMovedProxies`: qué se ha movido en el frame |
| `DynamicBuffer` | `Import`: enlazarlo sin subir nada, en las escenas sin luces con sombra |

### Cambios de los contratos en 9.5

| Contrato | Cambio y motivo |
|---|---|
| `LocalShadowPlanner::Update` | Recibe la cámara, la focal, el filtro y las distancias. Primero, las luces a la vista |
| `LocalShadowRequest`, `LocalShadowMap` | `neededSide`: el error del receptor sale de él. `isReady` sobra |
| `LocalShadowEntry`, `LocalShadowData` | `readiness`: la luz que entra se funde. `LocalShadowData` mide 96 bytes |
| `LocalShadowFaceData` | `debugState`, para la vista del atlas |
| `LocalShadowLayout::MakeFaceData` | Recibe `neededSide` |
| `LocalShadowWork` | `hasCasters` sobra: limpiar lo hace la pasada de dibujo |
| `LocalShadowCache` | Recibe `LocalShadowMover`: una cara con algo móvil quieto no se redibuja. `GetWaitingCount` |
| `LocalShadowSettings` | `FacesPerFrame` mínimo 6. `SearchSamples`, nueva |
| `LocalShadowsInputs` | `focalPixels` |
| `ShadowTextureFactory` | `CreateSquare` acepta un límite, para el test del dispositivo de 1 GiB |
| `PunctualLightDistance` | Nuevo: los fundidos por distancia y sus tres CVars |
| `SceneExtractor` | El `objectId` de un spot es el complemento del de su entidad: una entidad puede tener las dos luces |

### Cambios de los contratos en 9.5b

| Contrato | Cambio y motivo |
|---|---|
| `ShadowCeilingPass`, `ShadowView::ceilings`, `LocalShadowView::ceilings` | De `R32_FLOAT` con un nivel a `RGBA32_FLOAT` con cuatro: el plano y las dos alturas de cada zona |
| `ShadowConstants` | `reserved0` pasa a ser `localMinContribution`: mismo tamaño |
| `LocalShadowSettings` | `minContribution` y su CVar, en los cinco perfiles de `Scalability.ini` |
| `ShadowFilter.hlsli` | `HasCastersOver` pasa a ser `GetCasterBounds`. `GetOcclusion` y `FindCasters` reciben un `ShadowReader` |
| `RdgGpuTimer` | `GetGraphNumber` y `GetTimedGraphNumber`: de qué frame son los tiempos |

### Escena de Sandbox

Está detrás de la cámara inicial: hay que girar (o abrir con `--cvar sys.Sandbox.Camera.Yaw=180`) y pulsar N para que sea de noche. F enciende la linterna (`sys.Sandbox.Flashlight`), F2 cambia de vista, F3 enseña los contadores y F4 cambia de filtro. Las lámparas de los presets que ya puso 9.1 siguen, y se añade:

- **Penumbra:** una lámpara con pantalla sobre una mesa, y tres postes iguales con fuentes de 1, 5 y 20 cm.
- **Costuras:** una bombilla en el centro de una habitación con rejas alrededor, de forma que las sombras de los barrotes crucen las aristas y las esquinas del cubo. Con paredes de 10 cm, para ver las fugas desde fuera.
- **Movimiento:** una bombilla que se balancea y una linterna en la cámara.
- **Muchas:** un pasillo de 48 lámparas `Static`, para ver los cambios de resolución y los contadores a 0. `sys.Sandbox.Lights.Shadows` pone sombra a las luces que giran, para pasar el límite a propósito.

Qué mirar: con F2 en la vista de texels, el ajedrez no se mueve al volar ni al girar. Quieto, las caras dibujadas son 0. En la habitación no se adivina el cubo. Por el pasillo no se ve cambiar ninguna sombra.

### Límites conocidos

- La fuente es una esfera. Un tubo o un panel son de 9.2.
- Una penumbra más estrecha que `MinRadius` la limita la resolución. Con una bombilla de 3 cm y losetas de 512 es lo habitual en los contactos.
- La penumbra de un barrote de pocos milímetros pegado a la bombilla tiene escalones de hasta 0,034.
- Un oclusor más fino que el error del receptor (`receiverError`) puede perder su sombra: algo delgado, pegado a la superficie y lejos de la luz.
- Con el atlas lleno del todo, una luz tarda en crecer: lo reintenta cada 30 frames.
- Los de PCSS: oclusores a distancias muy distintas en la misma capa se promedian.

## Lo que viene después

- **10.3 (rayos).** Escribe la textura de `ShadowMaskPass` con el mismo significado. Los translúcidos siguen con las cascadas, y sin soporte de RT todo sigue como aquí. `SunVisibilityReference` sirve de referencia para los dos.
- **9.2 (luz rectangular).** Usa el cubo de cinco caras y este atlas. Cambia la forma del disco de muestras por un rectángulo.
- **11.8 (niebla).** Lee `ShadowView` y `LocalShadowView` con el filtro Hard.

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
- Olsson, Sintorn, Kämpe, Billeter y Assarsson, «Efficient Virtual Shadow Maps for Many Lights», I3D 2014.
- Sousa y Geffroy, «The Devil is in the Details: idTech 666», SIGGRAPH 2016: atlas con lo estático guardado y lo móvil encima.
- Knowlton, «A Fast Storage Allocator», CACM 8(10), 1965.
- Khronos, [`VkPhysicalDeviceMaintenance3Properties`](https://docs.vulkan.org/refpages/latest/refpages/source/VkPhysicalDeviceMaintenance3Properties.html): `maxMemoryAllocationSize`.
- Holbert, «Saying Goodbye to Shadow Acne», GDC 2011.
- Vogel, «A Better Way to Construct the Sunflower Head», Mathematical Biosciences 44, 1979.
- Frisvad, «Building an Orthonormal Basis from a 3D Unit Vector Without Normalization», JGT 16(3), 2012.
- Duff et al., «Building an Orthonormal Basis, Revisited», JCGT 6(1), 2017. Descartada.
- Hanika, «Hacking the Shadow Terminator», Ray Tracing Gems II, 2021.
- Microsoft, [«Common Techniques to Improve Shadow Depth Maps»](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps).
- NASA, [Sun Fact Sheet](https://nssdc.gsfc.nasa.gov/planetary/factsheet/sunfact.html): el Sol mide 1919 segundos de arco de diámetro a 1 UA, es decir, 0,5331°, o 0,2666° de radio.
- Filament v1.82.0, [`LightManager.h`](https://github.com/google/filament/blob/v1.82.0/filament/include/filament/LightManager.h).
