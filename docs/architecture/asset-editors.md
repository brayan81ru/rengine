# Editores de assets, previsualización y grafos

Tickets E.19a a E.23b, E.26f, E.30a a E.30c y 8.3a a 8.3c de `MASTER_PLAN.md`. Contratos en `RealityAssetMeta/Material`, `RealityRenderer/{Scene,Preview}`, `RealityEngine/Application/Offscreen*` y `RealityEditor/{Documents,Preview,Material,Mesh,Texture,Assets,Thumbnails,Profiler}`. Los materiales, en `materials.md` y `docs/formats/rmaterial.md`.

Estado: E.19a a E.19i, E.22a, E.23a, E.23b y E.26f implementados. E.30b y E.30d implementados. E.30a y E.30c tienen sus headers nuevos escritos, sin implementar.

## Principios

- **WYSIWYG.** Una previsualización es un `World` normal que dibujan `SceneExtractor` y `SceneRenderer`. No hay un segundo renderer ni shaders de imitación.
- **Solo lo que el motor hace.** Un ajuste del editor antiguo sin soporte en el motor o en el cooker no aparece.
- **Un solo código** para lo que el cooker escribe y el editor previsualiza (`RealityAssetMeta/Material`).
- **Los mismos núcleos:** `PropertyTree`, undo, `ISettingsEditor`, `AssetPicker`. Un editor no trae su propio inspector.

## Qué se toma del editor antiguo

Rutas de `C:\dev\ReallityEngineC++\engine\src\Reallity`.

| Antiguo | Aquí | Cambio |
|---|---|---|
| `Editor/AssetEditors*` (pestañas y panel) | `AssetDocumentHost`, `IAssetDocument` | Una clase por editor y registro por `AssetType` en lugar de un `switch` |
| `AssetPreviewScene` | `PreviewStage`, `PreviewViewport` | Mismo escenario: cielo, Sol, suelo y exposición fija; valores en CVars |
| `AssetEditorMaterial` | `MaterialDocument`, `MaterialEditor` | Sale de los metadatos del shader; añade instancias, opciones y muestreo |
| `AssetEditorTexture*` | `TextureEditor` | Se ve el `.dds` de la GPU, no el fuente descodificado |
| `AssetEditorMeshDetails` | `MeshEditor`, `MeshFacts` | Los huecos de material se pueden editar |
| `NodeGraphEditor*`, `NodeGraphLayout*` | E.20a a E.20c | Sobre `core::NodeGraph`, sin conocer materiales |
| `MaterialNodeLibrary*`, `MaterialGraphCompiler*` | 8.3a | Solo los nodos con soporte; genera la función de superficie |
| `CurveField`, `GradientField` | E.20d | Sobre `ParameterCurve` y `ColorGradient` |
| `ThumbnailQueue`, `ThumbnailRenderer`, `ThumbnailCache` | `OffscreenView`, `AssetThumbnails`, `ThumbnailStage` | Igual idea: de una en una, imagen vieja hasta la nueva, LRU. Se añade la caché en disco |
| `ContentBrowserWidgets`, `AssetSort` | `AssetCardDrawing`, `AssetBrowserPanel` | Tarjetas con su imagen, historial de carpetas, filtros y orden |

No se traen, porque el motor no los tiene: sRGB manual, invertir el canal verde o la imagen y el umbral de cobertura de alfa. El uso de una textura lo decide el shader que la usa.

## Documentos

La escena es la primera pestaña y no se cierra. Un asset activo ocupa la zona central y el inspector. En un frame se dibuja solo una cosa, así que basta el `SceneRenderer` actual y no hay copias de los assets. Ver la escena y un asset a la vez es de E.22b.

```
doble clic en el navegador -> AssetDocumentHost::Open -> IAssetDocument
  Draw / DrawDetails -> GetPreviewFrame() -> { World + cámara | textura }
  SceneSession::ExtractPreview(World) -> FrameProxy -> SceneRenderer
```

Guardar es `ISettingsEditor::ApplyChanges`: escribe el fuente y pide cocinar. La pregunta al cerrar, Ctrl+Z y Ctrl+S son los que ya existen. En el navegador, el doble clic abre el editor; añadir a la escena queda en arrastrar y en el menú.

## Material en vivo

| Cambio | Camino | Coste |
|---|---|---|
| Valor de un parámetro | `engine::MaterialParameters` | Copiar el bloque |
| Textura, muestreo, modo, caras, corte, opción o padre | Borrador: `.rmat` en memoria (`MaterialResolver`, `MaterialWriter`) | Una actualización del material y, si cambia la permutación, sus pipelines en segundo plano |

El borrador ocupa el sitio del material cocinado, así que también se ve en la escena y en sus instancias. Al guardar sigue puesto hasta que llega el cocinado. Descartar lo quita. Un material no válido no se dibuja: queda el último válido, con sus errores a la vista.

En un master los valores se editan directamente. En una instancia, cada fila se sustituye antes con su casilla.

## Cambios en lo que ya existe

Los hace el ticket indicado.

**E.19a, `RealityCore` y `AssetCooker`**
- `core::Metadata m_metadata` en `MaterialParameterDesc`, `MaterialTextureDesc` y `MaterialOptionDesc`, con las claves de `PropertyMetadata`. `Core_PBR` las rellena: nombre, ayuda, categoría, `Color`, límites.
- El lector, el escritor, la validación y la resolución de cadenas salen del cooker hacia `RealityAssetMeta/Material`. `SourceMaterial` y compañía desaparecen.

**E.19b, `RealityEngine`**
- `RenderAssets::Reload(loader, ids)`: lee del nuevo cocinado, vuelve a leer solo esos assets, conserva el actual hasta tener el nuevo y los cambia en el mismo frame, con el master antes que sus instancias. `SceneAssets::Reload` da los que cambiaron comparando los hashes de contenido de los dos manifiestos.
- `SceneExtractor::SetMaterialDraft(id, bytes)` y `ClearMaterialDraft(id)`, sobre `AssetLoader::Open` (nuevo, en `RealityCore`).
- `SceneExtractor::KeepLoaded(const World*)`: sus assets no caducan mientras se dibuja otro mundo.
- `SceneSession::ExtractPreview(world, camera, extent, proxy)`: en lugar de `Extract` en ese frame.

**E.19c, `RealityRenderer` y `RealityEngine`**
- `SceneProxy::view` (`SceneViewSettings`). Si cambia `key`, `SceneRenderer` descarta todo lo temporal, como en un arranque limpio. También tras dibujar una textura. `Extract` deja los valores por defecto: la vista se escribe después. Hace falta porque los `objectId` de dos mundos coinciden.
- `SceneRenderer::AddTexturePreviewPass(TexturePreviewProxy)`. El pase es privado: triángulo completo y una vista de un solo mip (`nvrhi::BindingSetItem::Texture_SRV` con `TextureSubresourceSet`, comprobado en `nvrhi.h`).
- `FrameProxy::m_texturePreview`, opcional. `FrameRenderer` dibuja la textura en lugar de la escena y de su UI. La aplicación lo escribe en cada frame: vacío, con la escena.
- El pipeline del pase se pide la primera vez que se muestra una textura; hasta que está, se ve el fondo.

**E.19d, `RealityEditor` y `Apps/Editor`**
- `AssetBrowserActions::m_openAsset`. `AssetInspector` pasa a usar `AssetSettingsView`. `EditorApplication` incluye los documentos en `ConfirmSettings`.
- `sys.Editor.Preview.Sky` es por defecto `Engine/Sky/DefaultSky.dds`, el cielo del motor (E.19h, `Content/README.md`), que tiene todo proyecto.
- El suelo es `Engine/Preview/Ground*.rmesh` (E.19i), sin material y sin escala: muestra la cuadrícula de 1 m del motor. Se elige el menor lado (12, 48, 192 o 768 m) que baste.

## Miniaturas (E.22a, E.23a y E.23b)

Piden dibujar otra vista en el mismo frame. E.22a (hecho) separa en `SceneRenderer` los recursos de los assets del estado de cada vista:

| De todas las vistas (`SharedRenderResources`) | De cada una |
|---|---|
| Mallas, texturas y materiales (`SceneResources`), BLAS (`RayTracingMeshes`), pipelines (`MaterialPrograms`, `BindingLayoutCache`) | `GpuScene`, TLAS, HZB, sombras, cielo filtrado, historia y los objetos de los pases |

- `SceneRenderer::CreateView(formato)` da otra vista. Con el formato de una que ya existe no compila ningún pipeline.
- `ApplyAssets`, una vez por frame y en cualquiera de ellas, con los assets de todas.
- Cada vista tiene sus mapas de sombras. Quien deje de usar una un rato la destruye: volver a crearla no compila nada.

```
AssetThumbnails::Get (tarjetas visibles) -> memoria | disco | cola
  ThumbnailStage -> SceneSession::ExtractOffscreen -> FrameProxy::m_offscreen
  Render Thread: OffscreenView -> TextureReadback -> OffscreenImageExchange
  AssetThumbnails -> ImGuiImages::Create, ThumbnailDiskCache::Write
```

- **De una en una.** Una petición se repite en cada frame hasta que llega su imagen. Se copia cuando los assets están en la GPU, no quedan pipelines pendientes y han pasado `r.OffscreenView.SettleFrames`.
- **Coste.** La segunda vista solo existe mientras hay peticiones: un juego no la crea. Mientras existe tiene mapas de sombras de tamaño completo.
- **Clave.** `ThumbnailKey`: contenido cocinado del asset y de todas sus dependencias (`CookedHashes`), tamaño, CVars del escenario y versión. Un cambio de `r.*` no invalida nada.
- **Formato `.rthumb`.** `ThumbnailFileHeader` y píxeles RGBA8 sin comprimir (256 KiB), porque no hay descodificador de PNG en el motor. Es caché local, limitada por `sys.Editor.Thumbnails.DiskMB`.
- **Sin guardar.** Con cambios de material sin guardar no se dibuja ninguna: los borradores sustituyen al material en todos los mundos. Se ven las que ya había.
- **Sin miniatura.** Escenas, prefabs, cubos, arrays y texturas 3D siguen con su icono.

### Cambios en headers que ya existen

**E.23a, `RealityEngine`**
- `FrameProxy::m_offscreen` (`OffscreenViewProxy`), también en `Clear`.
- `FrameRenderer`: es dueño de `OffscreenView`; `Create` recibe el `OffscreenImageExchange`; llama a su `BeginFrame` y, en `Draw`, a su `Draw` antes de construir el grafo del frame. No en `DrawWarmup`.
- `ApplicationHost::GetOffscreenImages()`.
- `SceneExtractor::ExtractView(world, proxy) -> LoadProgress` (la cámara la añade quien llama): después de `Extract` en el mismo frame. No llama a `RenderAssets::Update` (es una vez por frame) y deja `proxy.assets` vacío. El progreso es solo el de ese mundo y no entra en `GetLoadProgress`, para que ni la pantalla de carga ni `--screenshot` lo esperen.
- `LoadProgress::m_failed`.
- `ImGuiImages::Create(ancho, alto, píxeles)` y `Release(id)`. Los ids son del rango bajo, los de `ImGuiTextureUpdate`, así que `ImGuiRenderer` no cambia: el contador pasa de `ImGuiSession` a `ImGuiImages` y `EndFrame` añade sus altas y bajas a `ImGuiProxy::textures`.
- `SceneRenderer::DropHistory()`: la siguiente petición empieza como en un arranque limpio.
- Crear la vista ocupa un frame propio, antes del primero que dibuja.
- `SceneRenderer::AddTexturePreviewPass`: aclarar que «no en el mismo grafo que AddPasses» es de una misma vista.

**E.23b, `RealityEditor` y `Apps/Editor`**
- `AssetCatalogEntry::m_cookedHash`, que `AssetCatalogScanner` rellena en su worker con `CookedHashes` (0: sin cocinar).
- `SceneSession::ExtractOffscreen(world, camera, extent, proxy) -> LoadProgress`, sobre `ExtractView`.
- `AssetCardDrawing::Card` gana la imagen y su aspecto. `AssetBrowserPanel` y `AssetPicker` reciben un `AssetThumbnails*`, que puede ser nulo.
- `EditorApplication` crea `AssetThumbnails` antes de los paneles, llama a `Extract` tras extraer la escena o el documento y espera a `IsBusy` con `--screenshot`.

**Añadido al implementar E.23b**
- `SceneExtractor::UseViewTexture(id) -> LoadProgress`: el estado de carga de la textura de una miniatura de textura o de fuente.
- `IAssetDocument::HasDrafts()`: mientras un documento sustituye assets cocinados (también entre guardar y cocinar) no se dibuja ninguna miniatura; tampoco mientras el catálogo escanea.
- `PreviewViewport::FrameAsset(camera, bounds)` estática. Las miniaturas de mallas y materiales se ven al 65 % de esa distancia: con la de la previsualización el asset ocupa poco en una tarjeta.
- Un material del motor sin fuente (`Engine/Materials/DefaultGrid`) no se abre, y el aviso dice por qué.

## Detalles de cada editor de asset (E.19j)

Los editores de asset no usan el Inspector principal. `AssetDocumentHost` parte el área de cada pestaña: previsualización a la izquierda (`IAssetDocument::Draw`) y panel de detalles a la derecha (`IAssetDocument::DrawDetails`), con su búsqueda y su desplazamiento, separados por un divisor. El ancho es `sys.Editor.Documents.DetailsWidth` y se guarda en el estado de usuario del proyecto. El Inspector sigue mostrando la selección de la escena, o los ajustes de importación del asset seleccionado en el navegador, y en él `Ctrl+Z` es de la escena o del asset, no del documento. Todo editor nuevo (grafo de materiales) lo hereda por implementar `IAssetDocument`.

## Campos de asset (E.19k)

`AssetPicker` es el único campo de asset (Inspector, editores de material y malla y los futuros): lista, arrastrar y soltar y, como en el editor anterior, tres botones: asignar el asset seleccionado en el navegador (solo si es del tipo del campo y está cocinado; si no, la ayuda dice por qué), mostrar el asignado en el navegador (abre el panel, entra en su carpeta, quita el filtro de tipo y desplaza hasta él) y quitarlo (salvo donde hace falta, como el padre de una instancia). En un campo de solo lectura solo queda mostrar. Todo cambio es un paso de deshacer.

Para que el campo del Inspector sirva, los ajustes de importación del asset seleccionado solo ocupan el Inspector cuando no hay ninguna entidad seleccionada.

## Arrastre de assets (E.30d)

Todo destino de un asset usa `AssetDrag`: `Accept` marca el destino y dice qué hará soltar; `Reject`, en rojo, por qué no se puede. La aplicación dibuja la vista del cursor una vez por frame, después de todos los destinos. El navegador no dibuja ninguna propia.

## Calidad del proyecto (E.30a)

Una sección «Rendering» en `ProjectSettingsPanel` (`RenderSettingsSection`), con los grupos de `RenderSettingGroups`. Sale de tablas: un ticket del renderer que añade una CVar la apunta en un grupo o en la lista de internas, y un test falla si falta.

El perfil de escalabilidad está en una capa más fuerte que el proyecto, así que las 17 CVars de sombras que fija `Config/Scalability.ini` se muestran con el valor del perfil y no se editan. Lo que sí elige el proyecto es el perfil inicial, en la capa Project. Editar los valores de cada perfil desde el editor queda **pendiente de decisión del autor**: haría falta un documento de `ProjectSettings/Scalability.ini` y que `ScalabilityController` lo recargase.

Cambios en lo que ya existe:
- `core::CVarRange` en las definiciones de las CVars `r.*` que se muestran. Hoy no lo usa ninguna. La tabla privada `kRanges` de `ProjectPropertySource.cpp` desaparece.
- `ProjectSettingsPanelDesc::caps` (`const rhi::DeviceCaps*`, puede ser nulo).

Como todo ese panel, un cambio se usa al aplicar.

## Luces y materiales en la escena (E.30b)

- `LightPresetList` da nombre a los presets; los valores siguen en `engine::LightPresets`. `LightInspector` añade preset y temperatura a los tres tipos de luz.
- La temperatura no se guarda: se escribe el color y se estima al revés. Guardarla sería un cambio de formato de escena sin efecto en la imagen.
- `MeshComponentInspector` muestra una fila por hueco, con su nombre.
- `MaterialDrop` espera a su propio `ScenePicker` y escribe solo el hueco del triángulo que hay bajo el cursor.

Cambios en lo que ya existe:
- `core::ColorTemperature::EstimateKelvin(color) -> std::optional<float>`: vacío si el color no es el de una lámpara.
- `engine::RenderMeshInfo::slotNames`, en paralelo a `materials`.
- `MeshRaycaster::HitTriangles` devuelve `std::optional<MeshHit>`; `PickHit::m_materialSlot`.
- `SceneOperations::SetMaterial(entity, slot, material)` y `CreateLight(LightPresetItem, parent)`, cada una un paso de undo.
- `StandardInspectors::Register` registra los dos inspectores; el menú «Create» tiene un submenú por tipo de luz.
- `EditorApplication::DropOnViewport` acepta también `AssetType::Material`.

## Rendimiento (E.30c)

`ProfilerPanel` muestra lo que el motor ya mide. `GpuTimingRequest` enciende `r.RDG.GpuTimings` solo mientras el panel se ve, en la capa Runtime.

- Los tiempos de GPU son por grupo de pases: el RDG une los compatibles. «Each Pass» desactiva `r.RDG.MergePasses` para verlos sueltos, con un frame algo más lento.
- No hay tiempo de CPU por pase, solo por hilo. Medirlo sería un ticket del RDG.

Cambios en lo que ya existe:
- `rhi::Device::QueryMemory() -> std::optional<GpuMemoryStats>`, con `VK_EXT_memory_budget` como extensión opcional en `DeviceConfig::Build`. **No existe hoy ninguna consulta de memoria de GPU.** Es un complemento de `VkPhysicalDeviceMemoryProperties2`; MoltenVK la ofrece con Metal 2.0. Sin ella, vacío.
- `FrameStats::graphNumber` y `timedGraphNumber`, de `FrameRenderer::GetGraphNumber` y `GetTimedGraphNumber`, para no contar dos veces un grafo.
- `ApplicationFrame::m_gameMilliseconds`: el Game Thread en el frame anterior, sin la espera al Render Thread.

## Grafo de materiales

1. **8.3a, compilador.** `.rmatgraph` es texto con un `core::NodeGraph`, el shader base y la lista de propiedades públicas. `RealityAssetMeta` tiene el esquema de nodos y el generador HLSL (`ICodeLanguage`), así que el editor puede enseñar el código y los errores sin DXC. Genera solo la función de superficie.
2. **8.3b, shaders generados.** El cooker ejecuta DXC sobre el shader base con esa función y escribe el SPIR-V y su descripción como un asset. En la aplicación, `MaterialShaderRegistry` está congelado al arrancar: hace falta poder añadir y sustituir los generados sin reiniciar. Es la parte con más riesgo.
3. **8.3c, exportación.** Los shaders generados viajan en el juego y entran en `Pipelines.rpipelines`.
4. **E.21.** El editor guarda y pide cocinar; un error marca su nodo y sigue el último material válido. Un material creado sobre un grafo se edita con `MaterialEditor` como cualquier otro, porque sus parámetros son metadatos.

Nodos de la primera versión: los que se calculan con lo que el shader base da a la función de superficie. Refracción, profundidad de escena o desplazamiento de vértices llegan con los tickets de su feature.

## Lo que el motor hace y el editor no muestra

| Feature | Hoy | Ticket |
|---|---|---|
| Calidad: perfiles de escalabilidad, sombras, RT, tonemap, LOD, meshlets | Lista de CVars sin agrupar | E.30a |
| Presets de luces y temperatura de color | Solo en Sandbox | E.30b |
| Nombres de los huecos en `MeshComponent`; soltar un material sobre un objeto | No | E.30b |
| Tiempos de GPU por pase | Existen en el renderer, sin panel | E.30c |
| Prefabs, modo Play | No | E.18, E.15 |
| Fuentes: ver sus glifos | Solo ajustes | E.23b |

## Tests

Sin GPU: ida y vuelta de `MaterialSourceFile`; los `.rmat` iguales byte a byte antes y después de mover el código; undo de cada propiedad, cambio de shader y de padre, ciclos; `PreviewStage`; pestañas y cierre con cambios; operaciones de archivo con fallo a medias.

Con GPU, un caso por cosa: borrador igual píxel a píxel que el cocinado; alternar escena y previsualización no deja historia (misma imagen que un arranque limpio); cada canal y mip de una textura conocida; `RealityEditor.Parity` igual.

Del segundo lote, sin GPU: `CookedHashes` cambia con una dependencia indirecta; `.rthumb` de ida y vuelta, truncado y dañado; límite de disco; toda CVar `r.*` en un grupo o entre las internas; presets iguales a `LightPresets`; ida y vuelta de la temperatura; hueco bajo el rayo; editar, deshacer y rehacer; un grafo medido se cuenta una vez. Con GPU: la imagen de `OffscreenView` igual a la de una vista normal, y la escena igual píxel a píxel con y sin petición.
