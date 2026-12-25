# Editores de assets, previsualización y grafos

Tickets E.19a a E.23, E.26f, E.30a a E.30c y 8.3a a 8.3c de `MASTER_PLAN.md`. Contratos en `RealityAssetMeta/Material`, `RealityRenderer/{Scene,Preview}` y `RealityEditor/{Documents,Preview,Material,Mesh,Texture,Assets}`. Los materiales, en `materials.md` y `docs/formats/rmaterial.md`.

Estado: E.19a a E.19h, E.22a y E.26f implementados.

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
| `ThumbnailQueue`, `ThumbnailRenderer`, `ThumbnailCache` | E.23 | Igual idea: una por frame, imagen vieja hasta la nueva, LRU |
| `ContentBrowserWidgets`, `AssetSort` | E.23 | Tarjetas, historial de carpetas, filtros y orden |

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

## Miniaturas (E.22a y E.23)

Piden dibujar otra vista en el mismo frame. E.22a (hecho) separa en `SceneRenderer` los recursos de los assets del estado de cada vista:

| De todas las vistas (`SharedRenderResources`) | De cada una |
|---|---|
| Mallas, texturas y materiales (`SceneResources`), BLAS (`RayTracingMeshes`), pipelines (`MaterialPrograms`, `BindingLayoutCache`) | `GpuScene`, TLAS, HZB, sombras, cielo filtrado, historia y los objetos de los pases |

- `SceneRenderer::CreateView(formato)` da otra vista. Con el formato de una que ya existe no compila ningún pipeline.
- `ApplyAssets`, una vez por frame y en cualquiera de ellas, con los assets de todas.
- Cada vista tiene sus mapas de sombras. Quien deje de usar una un rato la destruye: volver a crearla no compila nada.

E.23 dibuja con `PreviewStage` como mucho una miniatura por frame, la lee de la GPU y la guarda en `Library/Editor/Thumbnails`, con clave por hash de contenido, el de sus dependencias y la versión del escenario.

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
| Fuentes: ver sus glifos | Solo ajustes | E.23 |

## Tests

Sin GPU: ida y vuelta de `MaterialSourceFile`; los `.rmat` iguales byte a byte antes y después de mover el código; undo de cada propiedad, cambio de shader y de padre, ciclos; `PreviewStage`; pestañas y cierre con cambios; operaciones de archivo con fallo a medias.

Con GPU, un caso por cosa: borrador igual píxel a píxel que el cocinado; alternar escena y previsualización no deja historia (misma imagen que un arranque limpio); cada canal y mip de una textura conocida; `RealityEditor.Parity` igual.
