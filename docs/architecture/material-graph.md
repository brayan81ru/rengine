# Grafo de materiales

Tickets 8.3a a 8.3e, E.20a a E.20d, E.21a y E.21b de `MASTER_PLAN.md`. Implementado: 8.3a, 8.3b1, 8.3b2, 8.3c, 8.3d, E.20a a E.20d, E.21a y E.21b. Del resto, solo los headers. Formatos: [rmatgraph.md](../formats/rmatgraph.md) y [rmat.md](../formats/rmat.md). Materiales: [materials.md](materials.md). Editores: [asset-editors.md](asset-editors.md).

## Decisiones

1. **Un grafo es un master**, como un Material de Unreal. `Brick.rmatgraph` da `Brick.rmat`; para tener variantes se crean instancias (`.rmatinst`), que solo cambian parámetros y no compilan nada. No hay un asset «shader» aparte ni un `.rmaterial` sobre un grafo.
2. **Solo la función de superficie.** Vértices, pases, G-Buffer y luz son del shader base. El shader base es el del nodo de salida.
3. **El SPIR-V va dentro del `.rmat`.** Material y código cambian a la vez, y recarga, borradores, dependencias y exportación no necesitan nada nuevo.
4. **El registro sigue congelado.** De él salen las bases. La descripción de un shader generado es del `.rmat` y la comparte su `MaterialMaster`, que ya es un `shared_ptr` por esto.
5. **La ruta de un shader generado es el hash de su SPIR-V** (`Generated/<hash>`). Todo lo que se guarda por ruta (`ShaderLibrary`, `MaterialPrograms`, caché de pipelines) sigue siendo correcto sin invalidar nada, y dos grafos con el mismo código comparten pipelines.
6. **El runtime no compila.** DXC solo lo ejecuta el cooker, también para la previsualización.
7. **Los parámetros y las texturas son listas del grafo, y los nodos los nombran**, como el blackboard de Unity. Un parámetro se lee desde varios nodos y se edita en un solo sitio.

## Recorrido

```
.rmatgraph -> MaterialGraphFile -> MaterialGraphSource
  MaterialGraphCompiler (sin DXC; editor y cooker) -> HLSL + MaterialShaderDesc + nodo de cada línea
    GeneratedShaderCompiler (cooker: DXC, spirv-val, caché) -> GeneratedMaterialShader
      MaterialResolver + MaterialWriter -> .rmat con Program
        MaterialFileReader -> GeneratedShaderSource::Add -> MaterialPrograms::Request -> pipelines en segundo plano
```

## Contratos nuevos

| Módulo | Headers | Ticket |
|---|---|---|
| `RealityCore/NodeGraph` | `NodeMetadata`, `GraphGroup`, `GraphComment`, `GraphAnnotations`, `AnnotatedGraph` | 8.3a |
| `RealityAssetMeta/MaterialGraph` | `MaterialGraphSource`, `MaterialGraphParameter`, `MaterialGraphTexture`, `MaterialGraphFile`, `MaterialNodeLibrary`, `HlslLanguage`, `MaterialGraphCompiler`, `CompiledMaterialGraph`, `MaterialGraphDiagnostic`, `MaterialGraphEdits` | 8.3a |
| `RealityCore/Formats` | `MaterialProgramInfo`, `MaterialProgramTexture`, `MaterialProgramEntry`, `MaterialEntryPoint` | 8.3b1 |
| `RealityCore/Material` | `GeneratedMaterialShader`, `MaterialEntryCode` | 8.3b1 |
| `Tools/AssetCooker` | `Material/GeneratedShaderCompiler`, `Material/DxcMessageMapper`, `Cook/MaterialGraphCooker`, `Cook/GraphPreviewCommand` | 8.3b1 |
| `RealityRenderCore/Shaders` | `GeneratedShaderSource` | 8.3b2 |
| `RealityEngine/RenderBridge` | `GeneratedShaderLoader` | 8.3c |
| `RealityEditor/NodeGraph` | `INodeGraphDocument`, `NodeGraphCanvas`, `GraphGeometry`, `GraphViewTransform`, `GraphSelection`, `NodeGraphInteraction`, `GraphCanvasInput`, `NodeGraphOperations`, `GraphPinRef`, `GraphRect`, `GraphNodeNote`, `NodeSearch`, `NodeAddMenu`, `NodePropertySource` | E.20a |
| | `GraphFragment` | E.20b |
| | `GraphAutoLayout`, `GraphMinimap` | E.20c |
| `RealityEditorUI/Widgets`, `RealityEditor/Inspector` | `CurveField`, `GradientField`; `CurveDrawer`, `GradientDrawer` | E.20d |
| `RealityEditor/MaterialGraph` | `MaterialGraphEditor`, `MaterialGraphDocument`, `MaterialGraphPropertySource`, `GraphShaderJob`, `GraphShaderJobDesc`, `MaterialGraphBlackboard` | E.21a |
| | `MaterialGraphCodeView` | E.21b |

Un header que incluye otro de un ticket posterior (`NodeGraphCanvas` con `GraphMinimap` y `GraphFragment`) se compila igual: quien llega antes añade el header a CMake y deja la función sin efecto.

De `RealityCore` se reutiliza sin cambios: `NodeGraph`, `NodeGraphSchema`, `NodeGraphSerializer`, `GraphCodeSession`, `NodeImplementationRegistry`, `GraphTopology`, `ParameterCurve`, `ColorGradient`, `CurveLut` y `MaterialParameterCode`.

## Generación

Un solo archivo, en el orden de [materials.md](materials.md): include de la base, texto de `MaterialParameterCode::Write`, preludio de los nodos, `EvaluateMaterial` con el cuerpo de la sesión e include de `Material/SurfacePasses.hlsli`.

- Una entrada de la salida sin conectar ni cambiar no escribe nada: queda el valor de `MakeDefaultMaterialSurface`.
- Los parámetros y texturas de la descripción van por nombre. Cambiar un valor por defecto no cambia el texto.
- **Coordenadas.** Un `Texture.Sample` con `UV` sin conectar pasa `input.texCoords`, y el muestreo elige el juego. Con `UV` conectada pasa `float4(uv, uv)`, así que la conexión manda. Los derivados son implícitos: los tres puntos de entrada son de píxel.
- **Normales.** `Texture.SampleNormal` decodifica como `Core_PBR`: XY de RG y Z reconstruida. `NormalTexture` es otro tipo de pin, sin conversión, para que un mapa de normales no se lea como color.
- **Curvas y gradientes** (8.3d): `CurveLut` de hasta 64 texels como `static const` en el preludio. No son parámetros: cambiarlos compila.

### Rayos

Los rayos no ejecutan `EvaluateMaterial`: ven `factor * color de vértice * textura` ([raytracing.md](raytracing.md)). El compilador rellena `m_rayColorFactor` y `m_rayColorTexture` solo si `baseColor` y `opacity` son el RGB y el A del mismo producto de, como mucho, un `Parameter.Float4`, el color de vértice y un `Texture.Sample` con `UV` sin conectar. Si un grafo Masked no cumple esto, sus sombras RT no tienen huecos y hay un aviso en el nodo de salida. Compilar un any-hit por grafo resolvería el límite; es otro ticket, si hace falta.

## Nodos

Nombre de tipo: `<Familia>.<Variante>`. Variantes de número: Float, Float2, Float3 y Float4. El menú muestra una entrada por familia (`NodeMetadata::kFamily`) y elige la variante por el cable; un nodo puede cambiar de variante.

| Lote | Categoría | Familias |
|---|---|---|
| **1 (8.3a)** | Output | `Output.<base>`, una por shader base, con sus campos |
| | Constant | `Constant`, `Constant.Color` |
| | Parameter | `Parameter` |
| | Texture | `Texture.Color`, `Texture.Data`, `Texture.Normal`, `Texture.Sample` (RGBA, RGB, R, G, B, A), `Texture.SampleNormal` (con intensidad) |
| | Input | `Input.TexCoord` (juego 0 o 1), `Input.VertexColor` |
| | Math | `Add`, `Subtract`, `Multiply`, `Divide`, `Lerp`, `OneMinus`, `Saturate`, `Power` |
| | UV | `TilingOffset` |
| **2 (8.3d)** | Input | `Input.WorldNormal`, `Input.ViewDirection`, `Input.Fresnel`, `Input.PixelPosition`, `Input.IsFrontFace` |
| | Math | `Min`, `Max`, `Clamp`, `Remap`, `Modulo`, `Step`, `Smoothstep`, `Abs`, `Sign`, `Floor`, `Ceil`, `Round`, `Fraction`, `SquareRoot`, `Exp`, `Log`, `Sine`, `Cosine` |
| | Vector | `Combine`, `Split`, `Dot`, `Cross`, `Normalize`, `Length`, `Distance`, `Reflect` |
| | Color | `Blend`, `Saturation`, `Contrast`, `Luminance` |
| | Texture | `NormalStrength`, `NormalBlend`, `UnpackORM` |
| | Curve | `Curve.Sample`, `Gradient.Sample` |

- Un color necesita su alfa sin el nodo `Split` del lote 2: las variantes de cuatro componentes de `Constant` y `Parameter`, `Constant.Color` e `Input.VertexColor` tienen además una salida por canal (`R`, `G`, `B`, `A`).
- `Divide`, `Modulo`, `Remap`, `Smoothstep`, `Power`, `Normalize`, `SquareRoot` y `Log` protegen sus casos sin definir: un NaN en el G-Buffer se extiende por el post.
- `Color.Blend` tiene una variante por modo (Multiply, Screen, Overlay, SoftLight, Add, Subtract, Difference, Darken, Lighten), que se elige con «Change Variant».
- `NormalBlend`: Reoriented Normal Mapping (Barré-Brisebois y Hill, «Blending in Detail», 2012).
- Conversiones: las de `HlslLanguage`.

**Fuera, porque el motor no lo da a un material:** tiempo, posición de mundo absoluta (`MaterialInput::position` es relativa a la cámara y el resultado cambiaría al moverla), profundidad y color de escena, refracción y desplazamiento de vértices. Cada uno llega con el ticket de su feature, que añade el campo a `MaterialInput` y su nodo. Del editor anterior tampoco pasan los parámetros `Bool`, `Int` y `String`: `MaterialParameterType` no los tiene.

## Lienzo

El comportamiento es el del editor anterior (`Editor/NodeGraphEditor*.cpp`), con el estado repartido: `NodeGraphInteraction` y `GraphGeometry` no usan ImGui y se prueban sin ventana.

| Acción | Control |
|---|---|
| Añadir | `Tab`, doble clic o clic derecho en el vacío; soltar un cable en el vacío ofrece solo lo compatible |
| Conectar | Arrastrar entre pines. Arrastrar desde una entrada conectada se lleva el cable; soltarlo en el vacío lo quita |
| Seleccionar | Clic, `Ctrl` o `Shift`, rectángulo, `Ctrl+A` |
| Vista | Botón central, o `Espacio`/`Alt` con el izquierdo; rueda hacia el cursor; `Home` todo; `F` la selección |
| Editar | `Supr`, `Ctrl+C`, `X`, `V`, `D`, `G`; `Escape` cancela el arrastre |
| Focus | Botón de la barra: solo el lienzo. `F11` no, porque es de la ventana |

Un nodo sin seleccionar enseña un resumen de sus valores; el activo, los campos. Los valores usan los mismos drawers que el Inspector, a través de `NodePropertySource`. El nodo de salida es único: no se borra ni se copia.

## Pestaña del grafo

- Centro: lienzo, con la previsualización flotante arriba a la izquierda (se redimensiona y se oculta).
- Detalles, propios de la pestaña: nodo activo, parámetros y texturas, shader base y estado del material, errores y código.
- Texturas: `AssetPicker` con asignar, mostrar y quitar. Soltar una imagen en el lienzo crea la textura, su nodo y su `Texture.Sample`; usa `AssetDrag::Accept` y `Reject`.

### En vivo

| Cambio | Camino |
|---|---|
| Valor por defecto de un parámetro | `engine::MaterialParameters` |
| Textura, muestreo, modo, caras, corte | Borrador con el shader que ya hay |
| Código | `GraphShaderJob` tras `sys.Editor.MaterialGraph.CompileDelay` (0,3 s) sin cambios; después, borrador |

- Los errores del grafo y el código se ven en el mismo frame, sin DXC. Los de DXC vuelven con su nodo.
- Con un error, o mientras compila, sigue el último material válido.
- Guardar escribe el `.rmatgraph` y pide cocinar. La caché de shaders (`--shader-cache`, en `Library/`) es la misma, así que no se vuelve a ejecutar DXC. Un grafo con errores se puede guardar: es trabajo del usuario, y el cooker conserva el material anterior.
- El borrador cambia también la escena y sus instancias.

## Cambios en lo que ya existe

**8.3a, `RealityCore` y `RealityAssetMeta`**
- `NodePropertyDesc::m_metadata` y `PinDesc::m_metadata` (`core::Metadata`), al final. El comentario de `NodeType::m_metadata` remite a `NodeMetadata`.
- `MaterialResolver::Resolve`: sobrecarga con `const core::MaterialShaderDesc&` en lugar del registro. La actual la usa.
- `AssetImporterKind::Material` incluye `.rmatgraph`.

**8.3b1, cooker y `RealityCore`**
- `MaterialSection`: `Program = 7`, `ProgramTextures = 8`, `ProgramEntries = 9`, `ProgramCode = 10`. `MaterialView`: `HasProgram`, `GetProgram`, `GetProgramTextures`, `GetProgramEntries`, `GetProgramCode`, con la validación de `rmat.md`.
- `MaterialWriter::Write(material, const core::GeneratedMaterialShader* = nullptr)`.
- `PendingMaterial::shader` (`shared_ptr<const core::MaterialShaderDesc>`, con metadatos) y `::program`. `StandaloneMaterialCooker` resuelve una instancia con el shader de su padre.
- `SourceScanner` y `ScanResult`: lista de `.rmatgraph`. `Cooker`: grafos antes que materiales.
- `AssetCooker` enlaza `ShaderCookerLib` y recibe las rutas de DXC, `spirv-val` y `Shaders/` de CMake, como hoy el build de shaders, con opciones para cambiarlas. La exportación de un editor instalado sin el árbol del motor necesitará llevarlos: no es de estos tickets.
- `CookVersions::kMaterialGraph`, `--shader-cache` y `ExportAudit` con `.rmatgraph`. Sin `--shader-cache`, la caché es `Shaders/` dentro de la de `--cache`. La versión de DXC de la clave es el hash de sus archivos, para no ejecutarlo.
- Ayudantes nuevos del cooker: `Material/ShaderCache`, `Material/ShaderIncludes`, `Material/ShaderToolDefaults` y `Cook/MaterialSourceTextures`. `ShaderCompileRequest::dependencyFile` puede estar vacío y `ShaderToolRunner::RunOnFile` se ejecuta de uno en uno.
- Los grafos del contenido del motor (`Content/`) no se cocinan: no hay ninguno.
- `Pipelines.rpipelines`: un shader generado se nombra por la ruta de su `.rmat`. `PipelineProgramCollector` lo acepta sin buscar `.spv` sueltos.

**8.3b2, `RealityRenderCore`, `RealityRenderer` y `RealityEngine`**
- `ApplicationShaders`: `GeneratedShaderSource` entre `ShaderLibrary` y las demás fuentes, también en Shipping. `ShaderReloader` ignora las rutas `Generated/`.
- `SceneRenderer::Create` recibe `GeneratedShaderSource&`; `MaterialLibrary` y `MaterialFileReader` la usan. Orden al cargar un master: `GeneratedMaterialShader::Read`, `Add` de cada entrada, `MaterialPrograms::Request`. Antes, porque `ShaderLibrary` recuerda los fallos.
- `ReadMaster`: con `Program` usa la descripción del archivo. Los masters siguen funcionando con `registry.FindShader` si no lo tienen.
- `MaterialPrograms` guarda sus propios `shared_ptr` a las descripciones.
- Recargar un master cambia su programa y su bloque a la vez: hasta que sus pipelines están, se dibuja el master anterior, y no el gris de respaldo. Es lo que evita un parpadeo en cada edición.
  - Lo hace `MaterialLibrary::BeginReplacement`, que usa `SceneResources::Apply` cuando un material se libera y se carga en la misma llamada, y `FinishReplacements`, tras `MaterialPrograms::Update`. Vale para cualquier material, también sin grafo. El anterior conserva su bloque y sus texturas (`TextureResources::Retire`).
  - Un parámetro que cambia mientras tanto se escribe en los dos. Si un pipeline nuevo falla, se ve el respaldo, como en cualquier shader.

**8.3c, `RealityEngine` y `RealityRenderer`**
- `SceneRenderer::Prewarm` recibe también `span<const core::GeneratedMaterialShader>`. `ApplicationHost` los pide a `GeneratedShaderLoader` al leer la lista (también en el editor), con los `.rmat` de la carpeta de la lista, y antes del primer frame.
- `Prewarm` solo trata como generado un nombre de `IsGeneratedName`; si falta, avisa.

**E.20a, `RealityEditorUI`**
- `EditorPalette`: los campos `graph*` del editor anterior, con sus valores en los dos skins (`EditorSkins.cpp`). Las medidas están en `GraphGeometry::Metrics`.
- CVars `sys.Editor.Graph.MinZoom` y `MaxZoom`.

**E.20d, `RealityCore` y `RealityEditor`**
- `NodePropertyDesc::m_objectType` (`std::string`): el nombre reflejado de lo que hay en un `GraphObject`. `NodePropertySource` lo convierte y así usa los drawers de curva y gradiente.
- `StandardInspectors` registra los dos drawers.

**E.21a, `RealityEditor` y `Apps/Editor`**
- `EditorDocuments`: la fábrica de `AssetType::Material` elige editor por la extensión del fuente.
- `MaterialLivePreview::Show(material, const core::GeneratedMaterialShader* = nullptr)`.
- `AssetAuthoring::CreateMaterialGraph` y su entrada en el menú «Create» del navegador, con `MaterialGraphEdits::MakeDefault`.
- `CookQueueDesc::m_shaderCache`. CVars `sys.Editor.MaterialGraph.CompileDelay` y `CompileTimeout`.

**E.21b, `RealityEditor`**
- `MaterialDocument` y `MaterialPropertySource`: `Inheritance` con un `shared_ptr` a la descripción del padre, que para un `.rmatgraph` sale de `MaterialGraphCompiler`. Una instancia de instancia sigue la cadena hasta él.

**8.3e, `RealityRenderer` y `RealityRenderCore`**
- `MaterialPrograms` reutiliza los números de los programas generados sin masters; `IMaterialPass::RemoveProgram`, `ShaderLibrary::Forget`, `PipelineLibrary::Release`, `GeneratedShaderSource::Remove`. Se libera cuando la GPU ha terminado los frames que los usaban.

## Orden

8.3a, 8.3b1, 8.3b2, E.20a, E.21a. Aquí ya se crea un material con nodos de principio a fin. Después E.20b, E.20d, 8.3d, E.21b, 8.3c, E.20c y 8.3e. E.20a solo depende de 8.3a y puede ir en paralelo a 8.3b1 y 8.3b2.

## Tests

Sin GPU:
- 8.3a: ida y vuelta del texto; mismo HLSL en dos ejecuciones y con los nodos movidos o agrupados; cada error con su nodo; archivo truncado o dañado; todos los nodos con emisor (`GetMissing`) y con metadatos válidos; `MaterialGraphEdits`.
- 8.3b1: todos los nodos compilan con DXC sin avisos, en un solo grafo por variante; un mensaje de DXC da el nodo; el mismo cocinado con caché y sin ella; `.rmat` con cada sección dañada; una instancia de un grafo.
- 8.3b2: `GeneratedShaderSource` desde varios hilos; sustituir un material con sus pipelines pendientes. Con GPU, `MaterialGraphGpuTest.cpp`, con los grafos de `Tests/RealityRenderer/Data/MaterialGraphs`, que cocina la compilación.
- E.20a a E.20c: `GraphGeometry`, `NodeGraphInteraction` con ratón simulado, deshacer y rehacer cada operación, `NodeSearch`, auto layout sin solapes.
- E.21a y E.21b: editar, deshacer y rehacer cada propiedad; `GraphShaderJob` con un cooker que falla o tarda; una instancia muestra nombre y rango.

Con GPU, un caso por cosa: un grafo igual a `Core_PBR` da su misma imagen, también Masked, con sombras y RT; cambiar el grafo en caliente no enseña el material de respaldo ni deja historia; borrador igual a cocinado.

## Riesgos

| Riesgo | Mitigación |
|---|---|
| Cada cambio de código deja un programa y sus pipelines hasta cerrar | Retardo de compilación; solo cuenta el código, no los valores; 8.3e lo libera |
| SPIR-V antiguo tras cambiar los bindings o los bloques del motor | La caché incluye el hash de los includes; `kInterfaceVersion` rechaza el resto |
| Masked con un grafo libre no tiene huecos en RT | Aviso en el nodo; ver [Rayos](#rayos) |
| Compilar tarda: proceso, DXC y tres puntos de entrada, y luego los pipelines | Se compilan en paralelo; se mide en 8.3b1. Si pasa de un segundo, un proceso que quede abierto |
| DXC no está en una instalación sin el SDK de Vulkan | El editor lo dice y sigue editando sin previsualizar el código |
