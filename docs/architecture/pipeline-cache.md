# Caché y compilación de pipelines

Cómo se cumple la política de compilación de shaders de la spec (§5, R5.12 y R5.13) en el juego desplegado, sin tirones. Tickets E.29a a E.29e de `MASTER_PLAN.md`.

Estado: E.29a, E.29b y E.29c implementados. El resto, diseñado.

Hay tres pasos distintos, y solo el tercero puede causar tirones en un juego desplegado:

| Paso | Cuándo |
|---|---|
| HLSL a SPIR-V | Al compilar el motor. En caliente solo en desarrollo. Shipping no enlaza DXC |
| Cargar el SPIR-V y crear el módulo | En ejecución, en el hilo que crea el pipeline |
| SPIR-V a código de la GPU (`vkCreate*Pipelines`) | En ejecución, de milisegundos a segundos. Es lo que se guarda en la caché |

## Qué había

| Pieza | Situación antes de E.29 |
|---|---|
| `rhi::PipelineCacheFile` | Correcto: valida fabricante, GPU, versión del driver, UUID y hash, y escribe de forma atómica. Se guarda al arrancar y al cerrar: un cierre brusco pierde lo compilado al jugar |
| Pases fijos | Todos usan `RequestNow`: se crean en serie en el hilo principal, con la ventana oculta, también en modo 1 y también los de depuración |
| Modo 1 (workers) | Solo afecta a los materiales que no usan las opciones por defecto. Todos en la misma cola que la carga de assets, sin orden de urgencia ni límite propio |
| Modo 0 (inmediato) | No precompila nada. Un material nuevo crea sus pipelines en el Render Thread a mitad de partida: **es un tirón** |
| Qué usa el juego | No se sabe antes de cargar cada material |
| Medida | No distingue lo compilado de lo leído de la caché |

## Decisión principal: enumerar, no reproducir partidas

Los pipelines de este motor salen de dos sitios:

- **Pases fijos.** Los conoce el código, según las capacidades de la GPU y el formato de salida.
- **Materiales.** Cada programa (shader y opciones) por cada pase y variante. Los programas se conocen al cocinar.

Por eso no se guardan descripciones completas de pipelines, como Fossilize o la caché empaquetada de Unreal: dependerían de la GPU del desarrollador, de los layouts y de los formatos, y habría que volver a grabarlas con cada cambio. Se despliega la lista de **programas de material** y cada equipo deriva de ella sus pipelines, con sus capacidades. Es el enfoque del PSO Precaching de Unreal, que Epic recomienda frente a grabar partidas. La grabación queda para lo que el cooker no puede ver: materiales creados por código o scripts.

```
materiales cocinados ──┐
                       ├─ AssetCooker ─> Cooked/Pipelines.rpipelines ─> MaterialPrograms ─┐
ProjectSettings/       │                                                                  ├─> PipelineLibrary
Pipelines.txt ─────────┘                                         pases fijos ─────────────┘        │
      ^                                                                              PipelineCompileQueue
      └── r.Pipelines.RecordFile (Player o editor, en desarrollo)                                  │
                                                                   caché del usuario <── PipelineCacheSaver
```

### `Pipelines.rpipelines`

Contenedor de `docs/formats/README.md`, junto al manifiesto y fuera de él. Secciones en `PipelineSetSection`. Reglas del cooker:

1. Un programa por cada combinación distinta de shader y opciones de los `.rmat` master, con **todas** sus opciones (las que faltan, con su valor por defecto). Las instancias no aportan ninguno.
2. Más los de `ProjectSettings/Pipelines.txt`.
3. Ordenados por número de materiales que los usan, y después por nombre: salida determinista.
4. Un programa cuyo shader no está en el registro, o sin su SPIR-V compilado, hace fallar la exportación y lo dice. Al cocinar en desarrollo solo avisa.

En ejecución, una lista ausente o dañada no impide jugar: se avisa y los programas se piden al cargar cada material.

### Grabación

Fuera de Shipping, `r.Pipelines.RecordFile` (vacía por defecto) da un archivo de texto al que se añaden, al cerrar, los programas usados que no estaban en la lista desplegada. Se conserva lo que ya tenía. Con `ProjectSettings/Pipelines.txt` queda en el proyecto y en el control de versiones. Esté o no activa, cada programa no previsto se avisa una vez en el log: es el «missed» de Unreal.

## Identidad: `PipelineKey`

Hash de 64 bits del contenido: el SPIR-V de cada shader, layouts, estado y formatos, descritos por valor (`PipelineKeyBuilder`). Es igual en cada ejecución.

Sirve para **saber y contar**, no para validar: qué se compiló ya en este equipo, cuánto falta y qué cambió. Quien decide si reutiliza un binario es el driver, con su propio hash. Un error en una clave solo falsea el progreso.

Necesita `Shader::contentHash` (FNV-1a del SPIR-V), que `ShaderLibrary` calcula al cargar.

## Qué invalida y qué se recompila

| Cambio | Cómo se detecta | Qué se recompila |
|---|---|---|
| Otra GPU | El archivo es de cada GPU: `Pipelines-<fabricante>-<dispositivo>.cache` | Todo, la primera vez. Volver a la anterior no compila nada |
| Driver | `driverVersion` y `pipelineCacheUUID` de la cabecera | Todo |
| Shader | Cambia su hash y, con él, las claves | Solo los pipelines que lo usan |
| Estado, formato o layout | Cambian las claves | Solo esos |
| Versión del motor | No es un criterio propio: se ve en los cambios anteriores | Solo lo que cambió |
| Capacidades (RT, mesh shaders, `r.Device.DisabledFeatures`) | Se piden otros pipelines, con otras claves | Los nuevos |
| Formato del archivo o `PipelineKey::kVersion` | Cabecera | Formato: todo. Clave: nada, pero cuenta como nuevo una vez |
| Archivo dañado o mayor que `r.PipelineCache.MaxMegabytes` (512) | Hash y tamaño | Todo |

Borrar la caché en cada versión del motor sería más simple, pero obligaría a recompilar todo en cada parche. El límite de tamaño existe porque Vulkan no permite quitar entradas viejas de un `VkPipelineCache`.

### Archivo, versión 2

`PipelineCacheFileHeader` sube a `kFormatVersion = 2`. Little-endian. Los archivos de la versión 1 se ignoran.

| Offset | Bytes | Campo |
|---|---|---|
| 0 | 56 | Los campos actuales, con `m_headerSize = 72` |
| 56 | 8 | `m_keyCount` (uint64) |
| 64 | 4 | `m_keyVersion` (uint32): `PipelineKey::kVersion`. Si es otro, se ignoran las claves y se conservan los datos |
| 68 | 4 | Reservado, cero |
| 72 | 8 × `m_keyCount` | Claves, estrictamente crecientes |
| después | `m_dataSize` | Datos de `vkGetPipelineCacheData` |

`m_dataHash` cubre claves y datos. `m_dataSize` cuenta solo los datos. `static_assert(sizeof == 72)`. Antes de usar `m_keyCount` se comprueba contra el tamaño del archivo, sin desbordar. Claves y datos van juntos para que nunca digan cosas distintas. RealityRHI las trata como números opacos: `Save(std::span<const std::uint64_t> keys, std::uint32_t keyVersion)` y `GetKeys(keyVersion)`; la capa RHI no conoce `PipelineKey`.

## Modos

La CVar es la que ya existe, `r.Pipelines.CreationMode`, y la fija el proyecto en `ProjectSettings/Engine.ini`. Cambia el significado de 0: `PipelineCreationMode::Immediate` pasa a llamarse `Precompile`.

| | 0, `Precompile` (Modo 1 de la spec) | 1, `Background` (Modo 2) |
|---|---|---|
| Antes del primer frame | Pases fijos, respaldos y todos los programas de la lista | Pases fijos y respaldos |
| Durante la partida | Nada pendiente | El resto, por urgencia |
| Material no previsto | En segundo plano, con respaldo, y se avisa | En segundo plano, con respaldo |
| Primera ejecución | Espera con barra de progreso | Empieza antes; puede verse el respaldo |
| Con caché | Arranque casi inmediato | Igual |

En ningún modo se crea un pipeline en el Render Thread durante la partida. Una `PipelineLibrary` sin workers, la de herramientas y tests, sigue creando al pedir.

### Arranque

1. `ApplicationHost` carga la caché antes de crear ningún pipeline.
2. `StartupScreen` crea su único pipeline.
3. `SceneRenderer::Create` y los demás **piden** sus pipelines sin esperar, y los compilan todos los workers. Hoy es en serie.
4. En modo `Precompile` se piden también los programas de la lista, como `Predicted`.
5. `PipelineStartup` decide cuándo empezar. Si pasa `r.Pipelines.ScreenDelay` (0,5 s), se muestra la ventana con la barra. La ventana sigue atendiendo eventos y se puede cerrar.
6. `SceneRenderer` comprueba el resultado: sin un pase imprescindible, falla como hoy; sin uno opcional (sombras RT), usa su alternativa.
7. Se guarda la caché y empieza `Run`.

La pantalla se dibuja desde el hilo principal antes de que exista el Render Thread, que es quien posee el dispositivo después.

### Segundo plano

`PipelineCompileQueue` sustituye al envío directo al `ThreadPool`:

- **Orden:** `Required`, `InUse`, `Predicted`. Un programa sube a `InUse` cuando lo usa un material cargado.
- **Límite de workers:** `r.Pipelines.LoadingWorkers` durante el arranque (0: todos menos uno) y `r.Pipelines.PlayingWorkers` durante la partida (0: la cuarta parte, al menos uno). Compilar no se puede interrumpir, así que lo que protege el ritmo de los frames es cuántos lo hacen a la vez.
- **Turnos:** cada tarea hace un pipeline y pide otra con `ThreadPool::SubmitBehind`, para no retener la carga de assets (`Submit` desde un worker la pondría delante).
- `PipelineLibrary::Update` solo recorre lo terminado, no todos los pipelines. `Request` busca por hash, no en lista.

## Qué se ve mientras falta un pipeline

| Pipeline | Mientras tanto |
|---|---|
| Material raster (vértices o meshlets) | El programa `Material/Fallback` en todos los pases a la vez, en gris; con `r.Pipelines.HideUnready`, nada, ni su sombra |
| Meshlets de un programa con el camino indexado ya listo | El camino indexado de clusters, que da la misma imagen. El cambio es de todo el frame a la vez, porque mezclar caminos entre el prepass y el G-Buffer daría agujeros. Una vez activos los mesh shaders, un programa nuevo espera en el respaldo a los suyos, para no volver a reservar los buffers del camino indexado |
| Compute sin alternativa: culling, rejilla de luces, HZB, DFG, filtro del entorno | Son `Required`: ningún frame empieza sin ellos |
| Sombras RT (compute con ray query) | Cascadas, que ya son su alternativa. Al llegar, `Invalidate` empieza su historial |
| Vistas de depuración, outline y gizmos | Se piden al usarse por primera vez, y no al arrancar. La vista muestra la imagen final hasta entonces. Con el editor abierto, outline y gizmos son `Required` |

Regla para pases futuros (GI, reflexiones, partículas, upscalers): declaran una alternativa o son `Required`. Un pase que se activa con una CVar y tiene alternativa se pide como `InUse` al activarla.

Sin RT o sin mesh shaders, sus pipelines no se piden, no cuentan en el progreso y sus shaders no se cargan. En MoltenVK el mecanismo es el mismo.

## Guardado y cierres bruscos

- En la carpeta del usuario: `<datos>/RealityEngine/Games/<juego>/` para Player y la suya para el editor. Nunca en la del juego, que puede ser de solo lectura. La caché no se despliega: solo vale para una GPU y un driver.
- `PipelineCacheSaver`: al terminar el arranque, cada `r.PipelineCache.SaveInterval` segundos (30) si hay algo nuevo, y al cerrar. En un worker, con la escritura atómica que ya existe. Un cierre brusco pierde como mucho ese intervalo.
- **Una caché que hace caer al driver** no debe impedir jugar para siempre. Antes de cargarla se escribe `<archivo>.loading`, con un contador, y se borra al presentar el primer frame. Con dos arranques seguidos sin llegar ahí, se descarta la caché y se avisa.
- Dos procesos a la vez: gana el último que guarda. Solo cuesta recompilar.

## Cómo se mide

`rhi::PipelineCreationMonitor` cuenta todas las llamadas a `vkCreate*Pipelines`, sea quien sea quien las haga, y usa `VkPipelineCreationFeedback` (Vulkan 1.3) para saber si el driver encontró el pipeline en la caché de la aplicación. `PipelineCreationBan` marca los frames: crear dentro de uno cuenta como `banned` y se registra como error.

La duración no sirve como prueba: los drivers tienen su propia caché en disco, que también acelera la primera ejecución. Se comprueban los contadores:

| Test (GPU, se omite sin ella) | Comprueba |
|---|---|
| Tirones | En los dos modos, cargar una escena con materiales no previstos a mitad de partida: `banned == 0` |
| Segunda ejecución | `PipelineProgress::compiled == 0`; y cero aciertos perdidos donde el driver informa |
| Driver nuevo | `r.PipelineCache.SimulatedDriverVersion` (solo desarrollo) cambia la versión de la cabecera: se recompila todo una vez, y la siguiente nada |
| Shader cambiado | Solo se compilan los pipelines que lo usan |
| Precompilación | Al empezar la partida, `Predicted` está terminado y ningún material de la escena usa el respaldo |
| Cierre brusco | Terminar el proceso tras un guardado periódico conserva lo guardado |
| Capacidades | Con `r.Device.DisabledFeatures` sin RT ni mesh shaders no se pide ninguno de los suyos |

Sin GPU: claves, formato de la caché y de la lista, archivo de texto, `PipelineCompileQueue` y `PipelineStartup`.

Lo que queda fuera de control del motor: algún driver termina trabajo en el primer dibujo con un pipeline. Se mide con el benchmark, no se puede contar.

## Cambios en contratos que ya existen

Los hace quien implementa cada ticket:

| Header | Cambio | Ticket |
|---|---|---|
| `PipelineCacheFile`, `PipelineCacheFileHeader`, `PipelineCacheFileFormat` | Versión 2, claves, archivo por GPU (recibe la carpeta), `.loading`, tamaño máximo | E.29a |
| `Shader` | `contentHash` | E.29a |
| `PipelineCreationMode` | `Immediate` pasa a `Precompile` | E.29b |
| `PipelineLibrary` | `Request(request, PipelineUrgency)`, `Raise`, `GetProgress`, `GetKeys`, `SetKnownKeys`, `SetPlaying`. `RequestNow` queda para `StartupScreen`, herramientas y tests | E.29b |
| `IMaterialPass` | `AddProgram` recibe la urgencia en lugar de `isBlocking`; `RaiseProgram`; `GetMeshletStatus` separa los pipelines con mesh shader del estado del programa | E.29c |
| `MaterialPrograms` | `Prewarm` con la lista; sube la urgencia al usarse un programa; `IsHidden` (`r.Pipelines.HideUnready`: no dibuja lo pendiente en lugar de en gris) y `AreMeshletsReady` | E.29c |
| `SceneRenderer` | Creación en dos pasos: pedir, y `FinishCreation` cuando los `Required` acaban. `Prewarm`. `Create` recibe `hasTools`: sin él (Player), el contorno y los gizmos se piden al usarse | E.29c |
| `StartupScreenProxy` | `StartupScreenStyle` (colores y medidas, de las CVars `r.StartupScreen.*`) y texturas opcionales de fondo y logotipo, que E.29f llenará | E.29c |
| `ProjectLayout` | `GetPipelineListFile` | E.29d |
| `ApplicationHostDesc` | Carpeta de la caché y archivo de la lista | E.29e |

## Decisiones descartadas

| Alternativa | Motivo |
|---|---|
| Desplegar un `VkPipelineCache` | Solo vale para una GPU y un driver |
| Reproducir descripciones completas (Fossilize) | Ver «Decisión principal». Se toma de él que la clave describa el contenido y que el archivo aguante un corte |
| `VK_EXT_graphics_pipeline_library` y shader objects | NVRHI no los expone. Volver a valorarlo si los respaldos se notan |
| Destruir los pipelines tras precompilar, como Unreal | Ahorra memoria, pero recuperarlos cuesta milisegundos en el primer uso. Revisar si pasan de unos miles |

## Referencias

- Epic, [PSO Precaching for Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/pso-precaching-for-unreal-engine): enumerar en lugar de grabar, respaldo o no dibujar, «missed» y «too late».
- Epic, [Manually Creating Bundled PSO Caches](https://dev.epicgames.com/documentation/unreal-engine/manually-creating-bundled-pso-caches-in-unreal-engine): grabación y claves estables de shaders.
- Unity, [Trace PSOs](https://docs.unity3d.com/6000.6/Documentation/Manual/shader-pso-trace.html) y [prewarm](https://docs.unity3d.com/6000.6/Documentation/Manual/shader-prewarm.html): `GraphicsStateCollection`, grabación solo en desarrollo y calentamiento progresivo.
- Valve, [Fossilize](https://github.com/ValveSoftware/Fossilize): objetos identificados por el hash de su contenido.
- Kapoulkine, [Creating a Robust Pipeline Cache with Vulkan](https://zeux.io/2019/07/17/serializing-pipeline-cache/), 2019: cabecera, hash y versión del driver.
- Khronos, [VkPipelineCreationFeedbackFlagBits](https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineCreationFeedbackFlagBits.html).
