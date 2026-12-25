# Materiales

Contrato del Ticket 8.1. Los detalles de cada tipo están en sus headers; aquí se explica cómo encajan y qué debe cumplir el HLSL.

## Jerarquía

| Nivel | Qué decide | Dónde está |
|---|---|---|
| Shader Base | Vértices, pases, G-Buffer, iluminación y qué campos tiene la superficie | `core::ShaderBaseDesc` y su HLSL |
| Material shader | La función que rellena la superficie, y sus parámetros, texturas y opciones | `core::MaterialShaderDesc` y su HLSL, escrito a mano o generado por un Material Graph |
| Material Master | Un material shader con sus opciones, modo de transparencia y caras fijados | `.rmat` sin padre. `renderer::MaterialMaster` |
| Material Instance | Solo valores de parámetros, texturas y `alphaCutoff` | `.rmat` con padre. `renderer::MaterialInstance` |

- Un `.rmat` sin padre es a la vez master y su primera instancia. Es lo que ya produce el cooker desde glTF.
- El cooker lo produce desde glTF u OBJ, o desde un [`.rmaterial` o `.rmatinst`](../formats/rmaterial.md) escrito a mano.
- Los pipelines dependen de la **variante** (`renderer::MaterialProgram`: shader y opciones), no del master. Mil `.rmat` de `Core_PBR` con las mismas opciones usan los mismos.
- Una instancia no puede cambiar nada estático. Si su `.rmat` difiere de su master, manda el master, con un aviso.

## Añadir un shader

1. Escribir el HLSL de la base (si hace falta una nueva) y del material shader.
2. Describirlos con `ShaderBaseDesc` y `MaterialShaderDesc`, y añadirlos a `MaterialShaderRegistry` antes de `Freeze`. Los del motor, en `CoreMaterialShaders`; los de un juego o un test, en su propio código.
3. Añadir sus variantes a la lista de shaders del build.

El renderer, el cooker y el editor solo recorren el registro. Ninguno debe comparar nombres de shaders, salvo `Core_PBR` como material por defecto y como destino de la importación de glTF.

## Contrato del HLSL

Un material shader se compila como un archivo, con sus opciones como macros. Orden obligatorio:

```hlsl
#include "Core_PBR/ShaderBase.hlsli"         // 1. La base: MaterialSurface y sus funciones.
#include "Core_PBR/MaterialParameters.hlsli" // 2. Los parámetros. Código generado.

void EvaluateMaterial(MaterialInput input, MaterialParameters parameters, inout MaterialSurface surface)
{
    surface.roughness = parameters.RoughnessFactor;
}

#include "Material/SurfacePasses.hlsli"      // 3. Los puntos de entrada, comunes a todos.
```

### Lo que define la base

| Símbolo | Uso |
|---|---|
| `struct MaterialSurface` | Los campos de `ShaderBaseDesc::m_surfaceFields`, con los mismos nombres y tipos. `opacity` es obligatorio |
| `MaterialSurface MakeDefaultMaterialSurface()` | Los valores por defecto de la descripción |
| `GBufferTargets EncodeMaterialSurface(MaterialInput input, MaterialBlockHeader header, MaterialSurface surface)` | Pasa la normal a espacio de mundo, la invierte en las caras traseras si el material es de dos caras y escribe el G-Buffer. Con `m_hasCustomData` devuelve `GBufferCustomTargets` |
| `float3 ShadeMaterialSurface(MaterialInput input, MaterialBlockHeader header, MaterialSurface surface)` | Emisión y luz, sin multiplicar por la opacidad. Solo con `m_canBlend` |
| `#define SURFACE_NO_BLEND` | Solo sin `m_canBlend`: `SurfacePasses.hlsli` no declara `forwardPS`, y el build no lo compila |

### Lo que hace `SurfacePasses.hlsli`

Carga el bloque, llama a `EvaluateMaterial` sobre la superficie por defecto y aplica lo que es común a todos los materiales, como el descarte y, en 8.6, la humedad. Puntos de entrada:

| Entrada | Pases | Qué hace |
|---|---|---|
| `maskedPS` | Prepass, outline y, después, sombras y vectores de movimiento | Solo descarta. El compilador elimina lo que no afecta a `opacity` |
| `gbufferPS` | G-Buffer | Nunca descarta: el test de profundidad `Equal` ya excluye los huecos |
| `forwardPS` | Forward+ | Color premultiplicado |

Los tres llaman a la misma función, y el descarte está escrito una sola vez. Por eso el prepass y el G-Buffer coinciden.

### Lo que puede usar un material

`MaterialInput` da, ya interpolados: los dos juegos de coordenadas de textura, el color de vértice, la normal y la tangente de mundo, la posición relativa a la cámara, la dirección hacia la cámara, el píxel y si es una cara frontal.

- Las texturas se muestrean solo con `SampleMaterialTexture(parameters.MiTextura, input.texCoords)`, nunca con `Sample`. `texCoords` lleva los dos juegos (`xy` y `zw`), y la referencia de la textura dice cuál usa. Los rayos no ejecutan `EvaluateMaterial`: ven `m_rayColorFactor * color de vértice * m_rayColorTexture` de `MaterialShaderDesc`, así que un shader que pueda ser Masked debe darlos. Ver [raytracing.md](raytracing.md).
- `surface.normal` está en espacio tangente, con +Y arriba.
- `surface.emission` está en cd/m², sin la exposición.
- No declara bindings, no descarta y no lee el G-Buffer ni las luces.

Es también todo lo que puede generar un grafo: el nodo de salida tiene una entrada por cada `SurfaceFieldDesc`. Los shaders de los grafos no entran en el registro: ver [material-graph.md](material-graph.md).

## Bloque de un material

Todos los materiales están en un único `ByteAddressBuffer`; el índice de material de un draw es la dirección de su bloque dividida por 16. `core::MaterialLayout` calcula los offsets y `core::MaterialParameterCode` escribe con ella el HLSL que los lee.

`MaterialParameters.hlsli` de un shader escrito a mano se guarda en el repositorio, y un test comprueba que es exactamente lo que da `MaterialParameterCode`, sin contar los finales de línea. Nadie escribe un offset a mano.

## Carga y liberación

Un material es un asset más: la primera vez que se usa se carga, y se libera tras `r.RenderAssets.RetainedFrames` frames sin uso. Usar una instancia es usar también su master y las texturas de los dos. `engine::RenderAssets` garantiza este orden en `SceneAssetUpdates`:

- El master se anuncia antes que sus instancias, o antes en la misma lista, y se libera después de ellas.
- Una instancia cuyo padre es ella misma, otra instancia, no existe o no se puede leer, falla con un error y se dibuja con el material por defecto.

Una instancia comparte el `MaterialMaster` y solo tiene su bloque: el del master con sus sustituciones encima. No pide ningún `MaterialProgram`.

## Cambiar parámetros en ejecución

```cpp
extractor.GetMaterialParameters().Set(core::AssetId::FromPath("Materials/Lamp.rmat"), "RoughnessFactor", 0.4f);
```

- `engine::MaterialParameters` es del Game Thread. El siguiente `SceneExtractor::Extract` pone los cambios en `SceneAssetUpdates::materialParameters`, dentro del proxy del frame, y el Render Thread los aplica después de las cargas. Solo se vuelve a copiar a la GPU el bloque que cambia.
- Cambia el asset: lo ven todos los objetos que lo usan. Para que cambie uno solo, se le da su propia instancia.
- Un cambio en un master llega a sus instancias, salvo a las que dan ese parámetro en su archivo o lo han cambiado. `Reset` vuelve al valor de los archivos.
- Los cambios sobreviven a que el material se libere y se vuelva a cargar. No se guardan en la escena.

## Modos de transparencia

| Modo | Pase | Variante de pipeline |
|---|---|---|
| Opaque | G-Buffer. El prepass no tiene pixel shader | Opaca |
| Masked | G-Buffer. Descarta con `opacity < alphaCutoff` | Con descarte |
| Dithered Alpha (8.4) | G-Buffer. Descarta contra el ruido del píxel; TAA lo alisa | Con descarte, la misma que Masked |
| Blend | Forward+ | La de `ForwardPass` |

Masked y Dithered se distinguen por un flag del bloque, no por una macro ni otro pipeline: 8.4 no duplica variantes. `MeshPipelineVariant::isMasked` pasa a significar «descarta». No hay Alpha-to-Coverage ni MSAA.

## Modelos de iluminación

El alfa de `GBuffer::surface` guarda el modelo de iluminación, de 0 a 255. 0 es el de `Core_PBR` y lo comparte toda base que no dé su propio `m_lightingShader`.

- El número lo asigna `MaterialPrograms` y llega al shader por la cabecera del bloque. No hay constantes que mantener a mano.
- El pase de iluminación dibuja un triángulo por cada modelo en uso, y su pixel shader ignora los píxeles de otros modelos. Si con varios modelos el coste es alto, se clasificarán tiles en compute sin cambiar este contrato.
- Los canales de `baseColor`, `normal` y `roughness` conservan su significado en todas las bases, porque los leen AO, reflexiones y decals. `metallic` y `reflectance` pueden cambiarlo.
- `GBuffer::customData` (RGBA8_UNORM) es para lo que no cabe. Las bases que lo usan se dibujan en un segundo pase de G-Buffer con un target más; si no hay ninguna visible, ni el pase ni la textura existen. Lo añade el primer ticket que lo necesite (8.8 a 8.11). Hasta entonces, `SceneRenderer::Create` falla con una base que lo pida.

## Variantes en segundo plano

Mientras falte un pipeline de una variante en cualquier pase, sus objetos usan la de respaldo en todos: gris, opaca y con el modelo de iluminación 0, sea cual sea el de su bloque. Mezclar shaders entre el prepass y el G-Buffer daría agujeros.

Los shaders de iluminación no tienen respaldo: se crean al inicio.

## Integración en el código

Hecha en 8.1. Un ejemplo completo de shader ajeno al renderer está en `Shaders/Test/Flat` y `Shaders/Test/Stripes`, con su registro en `Tests/RealityRenderer/TestMaterialShaders.cpp`.

| Qué había | En qué se convirtió |
|---|---|
| `MaterialResources`, `GpuMaterial` | `MaterialLibrary`, `MaterialInstance` |
| `MaterialData`, `MaterialTextureSlot` | `MaterialBlockHeader`, `MaterialTextureReference` y `MaterialParameters.hlsli` |
| `Scene/MeshSurface.hlsli`, `GetBaseColor`, `GetSurface` | `Core_PBR/Core_PBR.hlsl` y `Core_PBR/ShaderBase.hlsli` |
| Pixel shaders de `GBuffer/Mesh.hlsl` y `ForwardPlus/Translucent.hlsl` | `Material/SurfacePasses.hlsli`. Los de vértices no cambian |
| 8 buckets fijos (`CLUSTER_BUCKET_COUNT`) | 8 por variante. El número pasa a `ClusterCullingLimits`, y los contadores `groupshared` de `ClusterCulling.hlsl`, que tienen tamaño fijo, a sumas atómicas en el buffer |
| `DrawBatchKey` | Añade la variante de material, y es lo primero por lo que se ordena |
| `DeferredGeometry`, `ForwardPass`, `OutlinePass` | Implementan `IMaterialPass`, con pipelines por variante |
| `SceneRenderer::Create` | Recibe `const core::MaterialShaderRegistry&` |

## Por decidir en su ticket

- **8.5 y 8.6** añaden opciones y parámetros a los material shaders. El parallax ajusta las coordenadas de `MaterialInput` antes de `EvaluateMaterial`, también en `maskedPS`.
- **8.8** usa los [cambios en ejecución](#cambiar-parámetros-en-ejecución). Hoy solo cambian parámetros; no texturas ni `alphaCutoff`.
