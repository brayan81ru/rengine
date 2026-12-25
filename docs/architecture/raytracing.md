# Ray tracing

Tickets 10.1 y 10.2: las estructuras de aceleración de la escena, y lo que un shader necesita para trazar rayos y leer el material de un impacto. Los detalles están en los headers de `RealityRHI/RayTracing` y en `RealityRenderer/Private/RayTracing/RayTracingScene.h`; aquí se explica cómo encajan, lo que cuestan y sus límites.

**Estado.** Se construyen las BLAS y la TLAS, y solo las recorren dos vistas de depuración (`r.Debug.View` 18 y 19): la imagen final es la misma con y sin ellas. Lo siguiente son las sombras (10.3).

## Decisiones

| Tema | Decisión |
|---|---|
| Activación | `r.RayTracing.Enabled`, solo al arrancar, porque los buffers necesitan un flag al crearse. Desactivado por defecto hasta 10.3 |
| Soporte | Hacen falta `AccelerationStructure`, `RayQuery` y `RayTracingPipeline`. Este último, aunque solo se usen ray queries: los estados de NVRHI incluyen la etapa de ray tracing en sus barreras. Lo decide `RayTracingSupport` y nadie más |
| Sin soporte | No se crea nada, los contadores son 0 y todo se dibuja con raster. Es lo normal en MoltenVK |
| BLAS | Una por malla, con su LOD 0 completo y una geometría por submesh. Se construye una vez y se compacta |
| TLAS | Se construye entera en cada frame: las posiciones son relativas a la cámara y la compactación cambia las direcciones de las BLAS |
| Quién entra | Los objetos con algún submesh de LOD 0 que no sea Blend, se vean o no. Fuera los de escala cero, cuya matriz no tiene inversa |
| Opacidad | `ForceOpaque` en la instancia si ningún submesh de LOD 0 es Masked ni Blend. En las demás decide el shader |

## De un impacto a sus datos

```
slot      = InstanceID()                                    GpuInstanceData, y con él GpuMeshData y GpuLodData
dibujo    = GpuInstanceData::firstDraw + GeometryIndex()    InstanceDrawData, y con él el material
triángulo = PrimitiveIndex()                                del submesh
```

La cara frontal es la antihoraria, como en raster, también en las instancias reflejadas. Es lo que Vulkan hace sin flags: su regla habla de caras horarias, pero en un espacio de mano izquierda. `TriangleFrontCounterclockwise` la invertiría.

## Trazar y leer el material (10.2)

Se traza con **ray queries en compute**, sin shader table:

- Los materiales ya están en buffers bindless, así que un impacto se resuelve sin cambiar de shader. Una shader table obligaría a compilar un hit shader por cada material shader y a mantener sus registros al cargar y liberar.
- Las sombras solo necesitan saber si algo tapa el rayo, que es el caso ideal de la ray query.
- Solo en compute: la barrera de NVRHI para la TLAS no cubre los pixel shaders.
- Si un ticket posterior sombrea impactos con materiales muy distintos (13.8), puede volver a decidirlo. `RayTracingScene` no cambiaría.

**Bindings.** Los de `SceneBindings` más los dos de `RayTracingView`: la TLAS y el buffer de índices de todas las mallas. `InstanceDrawData` gana un cuarto campo, `firstIndex`, con el primer índice del submesh en ese buffer:

```
vértice k = g_Indices[draw.firstIndex + 3 * PrimitiveIndex() + k]     de GpuLodData del LOD 0
```

**Material.** `EvaluateMaterial` está dentro del pixel shader de cada material y un rayo puede dar con cualquiera. Los rayos evalúan una sola fórmula, `factor * color de vértice * textura`, cuyos datos localiza `MaterialRayColor` en la cabecera del bloque. En `Core_PBR` es exactamente su color base y su opacidad. Un material Masked con huecos procedurales, que no cabe en la fórmula, es opaco para los rayos, y se avisa al cargarlo.

`Shaders/RayTracing/RayScene.hlsli` declara los bindings y dos funciones, sin el bucle, que es de cada pase:

| Función | Qué da |
|---|---|
| `LoadRaySurface(hit, direction, coneWidth)` | Color, opacidad y normal geométrica de mundo del impacto o candidato. `coneWidth`: ancho del cono del rayo al llegar, en metros |
| `IsRayCandidateSolid(hit, direction, coneWidth)` | Si un candidato detiene el rayo: no si el submesh es Blend (`INSTANCE_DRAW_NOT_OPAQUE`), ni si es Masked con `opacity < alphaCutoff`. No mira las caras |

- Sin derivadas, el mip sale del cono del rayo y de la relación entre el área del triángulo en la textura y en el mundo. Fuente: Akenine-Möller et al., «Texture Level of Detail Strategies for Real-Time Ray Tracing», Ray Tracing Gems, 2019. Con una diferencia: su fórmula toma el eje largo de la elipse del cono sobre la superficie, y aquí se toma el corto, o un dieciseisavo del largo si es mayor, que es el mip de los samplers anisótropos de raster. Con el eje largo, la opacidad de las hojas lejanas sale más borrosa y los huecos, mayores que los de raster. A cambio, en ángulos rasantes hay más aliasing.
- `SampleMaterialTextureLevel` es `SampleMaterialTexture` con ese nivel: respeta los modos de dirección y el filtro nearest.
- Las instancias `ForceOpaque` no generan candidatos: solo pagan el alpha test las que tienen algún submesh Masked o Blend.

**LOD.** Los rayos ven el LOD 0 y raster dibuja otra superficie, a no más de `RayTracingView::receiverError * distancia a la cámara`. Un rayo que sale de un píxel del G-buffer empieza a esa distancia a lo largo de la normal, más el margen del redondeo. El error en pantalla es como mucho `r.Mesh.MaxErrorPixels`. Con `r.Mesh.Lod` mayor que 0 no hay límite.

**Fallback.** `r.RayTracing.Enabled` y `RayTracingSupport::IsEnabled`, que desde aquí exige también `RayQuery`: sin él no se crean ni las estructuras. En cada frame, un `RayTracingView` que no es válido: el pase usa su técnica de raster.

**Comprobación.** Dos vistas de `r.Debug.View` trazan los rayos de la cámara: 18, el color base, que se compara con la 1; y 19, la diferencia de distancia con el G-buffer: rojo si el rayo llega antes que raster, azul si llega después o no da con nada, y gris si coinciden.

La 19 compara la distancia del punto de raster al plano del triángulo del rayo, no la diferencia a lo largo del rayo, que en ángulos rasantes es mucho mayor que el error entre superficies. Admite `receiverError` más 1/256 de píxel (la rejilla a la que raster ajusta los vértices) más una millonésima de la distancia (redondeo).

Medido en los tests (RX 7900 XTX, 256×256, esfera con relieve): con LOD continuo, con `r.Mesh.MaxErrorPixels` 1 (25 259 triángulos) difieren 44 píxeles, 2 de ellos fuera de la silueta; con 4 (12 844 triángulos), 41 y ninguno.

## El frame

```
SceneResources::Apply              sube vértices e índices
RayTracingScene::ApplyAssets       BlasPool::Release y Add. Si cambia alguna malla, también Submit
GpuScene::Update
RayTracingScene::AddBuildPass      BlasPool::Submit (construye, compacta y libera), lista de instancias, y la pasada BuildTlas
```

- `BlasPool::Submit` va en su propia lista de comandos, antes que la del frame. Se llama en todos los frames, porque la compactación espera a que la GPU diga el tamaño.
- De cada instancia se guarda lo que no depende de la cámara. Solo se rehace cuando `GpuScene` dice que el objeto ha cambiado; en cada frame se copian la traslación y la dirección de la BLAS.
- `BuildTlas` es una pasada Compute con `AutomaticBarriers` que escribe la TLAS. Quien la recorra declara `Read(tlas)`, y el grafo pone la barrera.

## Coste

RX 7900 XTX, Shipping, 3840×2160, pueblo de referencia: 5693 instancias y 16 mallas.

| | Coste |
|---|---|
| GPU, `BuildTlas` | 0,31–0,36 ms de media, según la hora del día |
| Render Thread, `BlasPool::Submit` sin trabajo | 0,001 ms |
| Render Thread, lista de instancias | 0,03–0,04 ms |
| Render Thread, grabar la TLAS (copia de 364 KB) | 0,05–0,06 ms |
| Memoria de las BLAS | 5,0 MiB; 14,3 sin compactar |

El frame medio sube 0,3–0,4 ms, en dos ejecuciones con RT y dos sin él, de 960 frames por pasada. El Render Thread, que ya superaba su presupuesto, sube unos 0,1 ms: es la suma de la tabla, porque en su total la diferencia no se distingue del ruido. En el benchmark, `BuildTlas` sale como «Fuera del presupuesto»: los presupuestos son sin ray tracing.

La TLAS se construye aunque nada se mueva. Con la cámara y la escena quietas se podría conservar la anterior; no se hace, porque en un juego casi no ocurre.

## Límites conocidos

- **Color para los rayos.** Es `factor * color de vértice * textura` y nada más: un Masked con otra fórmula es macizo para los rayos, y se avisa una vez por material maestro. Si al material le falta la textura, cuenta como 1, aunque su shader declare otro valor por defecto.
- **Memoria agotada.** Si la GPU se queda sin memoria al crear una estructura, `createAccelStruct` de NVRHI usa el buffer nulo sin comprobarlo y el proceso cae. El motor captura excepciones y rechaza lo nulo, pero ese caso no llega a verlo. Habría que corregirlo en NVRHI o crear las estructuras sin él.
- **Una asignación por BLAS.** Cada una tiene su propia memoria de Vulkan, y hay un máximo de asignaciones (`maxMemoryAllocationCount`, que puede ser 4096). Con miles de mallas distintas habrá que repartirlas en bloques grandes.
- **LOD 0.** Los clusters y LODs que dibuja raster se apartan de él hasta el error admitido en píxeles. Los rayos que salen de una superficie dibujada deben contar con esa distancia.
- **Sin deformación.** `BlasPool::Refit` existe y está probado, pero la escena no lo usa: faltan las mallas animadas.
- **Si falla una subida de mallas**, el renderer desactiva el ray tracing hasta que se reinicie: construir con índices indefinidos podría colgar la GPU.

## Fuentes

- Khronos, especificación de Vulkan, [«Acceleration Structures»](https://docs.vulkan.org/spec/latest/chapters/accelstructures.html) y [«Ray Traversal»](https://docs.vulkan.org/spec/latest/chapters/raytraversal.html).
- Akenine-Möller et al., «Texture Level of Detail Strategies for Real-Time Ray Tracing», Ray Tracing Gems, 2019.
- NVIDIA, [«Best Practices for Using NVIDIA RTX Ray Tracing (Updated)»](https://developer.nvidia.com/blog/best-practices-for-using-nvidia-rtx-ray-tracing-updated/).
