# Ray tracing

Ticket 10.1: las estructuras de aceleración de la escena. Los detalles están en los headers de `RealityRHI/RayTracing` y en `RealityRenderer/Private/RayTracing/RayTracingScene.h`; aquí se explica cómo encajan, lo que cuestan y sus límites.

**Estado.** Se construyen las BLAS y la TLAS, y ningún shader del motor las recorre todavía: la imagen es la misma con y sin ellas. Lo siguiente es el acceso a materiales (10.2) y las sombras (10.3).

## Decisiones

| Tema | Decisión |
|---|---|
| Activación | `r.RayTracing.Enabled`, solo al arrancar, porque los buffers necesitan un flag al crearse. Desactivado por defecto hasta 10.3 |
| Soporte | Hacen falta `AccelerationStructure` y `RayTracingPipeline`, también para usar solo ray queries: los estados de NVRHI incluyen la etapa de ray tracing en sus barreras. Lo decide `RayTracingSupport` y nadie más |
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

- **Memoria agotada.** Si la GPU se queda sin memoria al crear una estructura, `createAccelStruct` de NVRHI usa el buffer nulo sin comprobarlo y el proceso cae. El motor captura excepciones y rechaza lo nulo, pero ese caso no llega a verlo. Habría que corregirlo en NVRHI o crear las estructuras sin él.
- **Una asignación por BLAS.** Cada una tiene su propia memoria de Vulkan, y hay un máximo de asignaciones (`maxMemoryAllocationCount`, que puede ser 4096). Con miles de mallas distintas habrá que repartirlas en bloques grandes.
- **LOD 0.** Los clusters y LODs que dibuja raster se apartan de él hasta el error admitido en píxeles. Los rayos que salen de una superficie dibujada deben contar con esa distancia.
- **Sin deformación.** `BlasPool::Refit` existe y está probado, pero la escena no lo usa: faltan las mallas animadas.
- **Si falla una subida de mallas**, el renderer desactiva el ray tracing hasta que se reinicie: construir con índices indefinidos podría colgar la GPU.

## Fuentes

- Khronos, especificación de Vulkan, [«Acceleration Structures»](https://docs.vulkan.org/spec/latest/chapters/accelstructures.html) y [«Ray Traversal»](https://docs.vulkan.org/spec/latest/chapters/raytraversal.html).
- NVIDIA, [«Best Practices for Using NVIDIA RTX Ray Tracing (Updated)»](https://developer.nvidia.com/blog/best-practices-for-using-nvidia-rtx-ray-tracing-updated/).
