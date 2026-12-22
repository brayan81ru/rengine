# NVRHI sobre MoltenVK (Ticket 2.5)

Fecha: 2026-12-22. Estado: terminado, con el resultado del CI de macOS (sección 8).

## 1. Decisión

Se mantiene NVRHI sobre Vulkan 1.3 con MoltenVK 1.4.1. Sobre el papel, un Mac con Apple silicon cumple todas las características que hoy exige `DeviceConfig`: no hay ningún bloqueo conocido y no hace falta un backend Metal ni parchear NVRHI. Las carencias afectan a capacidades opcionales y a técnicas de fases posteriores.

El defecto propio que encontró el análisis (el motor habilitaba `VK_KHR_portability_subset` pero ninguna de sus características) está corregido en el Ticket 2.5b (sección 5.1). Falta probarlo en macOS.

Confirmada en el CI: el dispositivo se crea y los tests de GPU pasan sobre la GPU paravirtual del runner (sección 8). Falta un Mac real (Ticket 21.3).

## 2. Qué versión de MoltenVK se usa

- vcpkg **no** instala MoltenVK: `vcpkg.json` solo pide `glfw3`, `glm` y `vulkan-headers`.
- El CI instala el Vulkan SDK 1.4.350.0 de LunarG con `copy_only=1`. Su [`config.json`](https://sdk.lunarg.com/sdk/download/1.4.350.0/mac/config.json) compila MoltenVK desde la etiqueta **`v1.4.1`** (publicada el 2025-11-24).
- La última es [1.4.2](https://github.com/KhronosGroup/MoltenVK/blob/v1.4.2/Docs/Whats_New.md) (2026-07-20): añade `VK_EXT_sampler_filter_minmax` en GPUs Apple10 con macOS 26, `gl_DrawID`, corrige la recreación de swapchain con drawables de 1x1 y sube el mínimo a macOS 12.
- MoltenVK 1.4.x anuncia hasta Vulkan 1.4, pero limita el dispositivo a la versión que pide la aplicación: el motor pide 1.3.
- `bufferDeviceAddress`, obligatorio para el motor, requiere **macOS 13** o posterior. Ese es el mínimo del motor en macOS.

## 3. Método y fuentes

Lo que sigue sale de leer el código de la etiqueta `v1.4.1`, no de ejecutarlo:

- [`MVKDevice.mm`](https://github.com/KhronosGroup/MoltenVK/blob/v1.4.1/MoltenVK/MoltenVK/GPUObjects/MVKDevice.mm): características, límites, colas, superficie y portability subset.
- [`MVKExtensions.def`](https://github.com/KhronosGroup/MoltenVK/blob/v1.4.1/MoltenVK/MoltenVK/Layers/MVKExtensions.def): extensiones anunciadas.
- [Guía de uso](https://github.com/KhronosGroup/MoltenVK/blob/v1.4.1/Docs/MoltenVK_Runtime_UserGuide.md): limitaciones conocidas.
- [Primeros pasos del SDK en macOS](https://vulkan.lunarg.com/doc/view/1.4.350.0/mac/getting_started.html): variables de entorno.

De NVRHI se leyó `third_party/nvrhi/src/vulkan` (commit `648f745`).

## 4. Requisitos frente a soporte

### 4.1 NVRHI

NVRHI no exige ninguna extensión propia en Vulkan 1.3. Usa timeline semaphores, `synchronization2` y dynamic rendering, todos presentes. El resto lo activa solo si la aplicación declara la extensión:

| Extensión opcional de NVRHI | MoltenVK 1.4.1 |
|---|---|
| `EXT_debug_utils`, `EXT_debug_marker`, `EXT_debug_report`, `KHR_buffer_device_address` | Sí |
| `EXT_depth_clip_enable`, `EXT_mesh_shader`, `KHR_acceleration_structure`, `KHR_ray_query`, `KHR_ray_tracing_pipeline` | No |
| `EXT_mutable_descriptor_type`, `EXT_conservative_rasterization`, `KHR_fragment_shading_rate`, `EXT_opacity_micromap`, extensiones `NV_*` | No |

### 4.2 Características obligatorias del motor (`DeviceConfig`)

| Característica | MoltenVK 1.4.1 en Apple silicon |
|---|---|
| `samplerAnisotropy`, `independentBlend`, `fillModeNonSolid`, `depthBiasClamp`, `multiDrawIndirect`, `fragmentStoresAndAtomics`, lectura y escritura de storage images sin formato | Sí |
| `imageCubeArray` | Sí (Apple4 o Mac2) |
| `textureCompressionBC` | Lo que diga `MTLDevice.supportsBCTextureCompression`: esperado en Mac |
| `drawIndirectFirstInstance`, indexado dinámico de arrays, indexado no uniforme | Sí, según la familia Metal |
| `shaderDrawParameters`, `timelineSemaphore`, `runtimeDescriptorArray` y los `descriptorBinding*` que se piden | Sí |
| `bufferDeviceAddress` | Sí con macOS 13 |
| `synchronization2`, `dynamicRendering`, `shaderDemoteToHelperInvocation` | Sí |
| Extensión `VK_KHR_swapchain` | Sí |

Matiz: MoltenVK desactiva las **extensiones** de buffer device address si la GPU no tiene argument buffers Tier 2, aunque la característica siga a `true`. Todo Apple silicon es Tier 2; en la GPU paravirtual del CI no está comprobado.

### 4.3 Capacidades opcionales y fallbacks

| Capacidad (`DeviceFeature` o técnica) | En macOS | Fallback | Dónde se aplica |
|---|---|---|---|
| `AsyncComputeQueue`, `CopyQueue` | No: cuatro familias iguales (gráficos, cómputo y copia), así que no hay familia dedicada | Todo en la cola gráfica (ya implementado) | Hecho |
| `DrawIndirectCount` | No | `multiDrawIndirect` con los comandos descartados a `instanceCount = 0` | Fase 7 |
| `SamplerMinMax` | No en 1.4.1 (1.4.2 solo en Apple10) | Reducción manual en compute (HZB) | Fase 7 |
| `DepthClipDisable` | No | Ver sección 5.2 | 3.5, Fase 9 |
| `MeshShader` | No | Pipeline clásico con culling en compute | Fase 7 |
| `AccelerationStructure`, `RayQuery`, `RayTracingPipeline` | No | Sombras, AO, reflexiones y GI sin RT | Fases 10 y 13 |
| Átomos de 64 bits (buffer e imagen) | No | No diseñar rasterizado por software que dependa de ellos | Fase 7 |
| Geometry shaders y líneas anchas | No (líneas anchas solo con API privada de Metal) | Expandir a quads en vertex shader | Gizmos (Fase 6) |
| Consultas de estadísticas de pipeline | No | No usarlas | 3.4 |
| Timestamps | En GPUs Apple solo en fronteras de encoder: MoltenVK los aplaza al final de cada uno | Tiempos por pase aproximados en macOS; no medir dentro de un render pass | 3.4 |
| `HeapDirectlyIndexed` (`ResourceDescriptorHeap`) | No | Tablas bindless por array (ya es el plan) | 2.7 |
| Zancada de vértice | Múltiplo de 4 (`minVertexInputBindingStrideAlignment`) | Los formatos cocinados usan zancadas múltiplo de 4 en todas las plataformas | 4.1 |
| Upscalers y latencia | Ni DLSS ni Reflex; FSR sobre Vulkan en macOS sin verificar | TAAU propio | Fase 14 |

### 4.4 Presentación

| Punto | MoltenVK 1.4.1 | Comportamiento del motor |
|---|---|---|
| Superficie | `VK_EXT_metal_surface`, que pide GLFW | Sin cambios |
| Formato | `B8G8R8A8_SRGB` disponible | Sin cambios |
| Modos | FIFO siempre; IMMEDIATE en macOS. **No hay MAILBOX** | `SwapchainPlan` cae a FIFO (ya implementado) |
| Imágenes | Entre 2 y 3 | `r.Swapchain.ImageCount` se recorta (ya implementado) |
| HDR | Espacios HDR10 ST2084 y EDR, `VK_EXT_hdr_metadata` | Para el ticket de salida HDR (Fase 12); exige habilitar `VK_EXT_swapchain_colorspace` |
| VRR | Sin FIFO relaxed | Para el ticket de salida |

### 4.5 Límites bindless

Con argument buffers Tier 2, MoltenVK anuncia 1.000.000 en los límites `UpdateAfterBind` de imágenes y buffers, de sobra para el Ticket 2.7. Sin Tier 2 caen a los límites clásicos (cientos), y la aceptación de 2.7 (1000 texturas) no se podría cumplir.

## 5. Problemas encontrados en nuestro lado

### 5.1 Portability subset sin características (corregido, sin probar en macOS)

`DeviceConfig` añadía la extensión `VK_KHR_portability_subset`, pero no consultaba ni encadenaba `VkPhysicalDevicePortabilitySubsetFeaturesKHR`, así que todas quedaban deshabilitadas. MoltenVK ofrece, entre otras:

- `mutableComparisonSamplers`: samplers de comparación en descriptores. NVRHI crea samplers con `compareEnable` para las sombras.
- `imageViewFormatSwizzle`: el `ComponentMapping` de las vistas de NVRHI.
- `samplerMipLodBias`: `SamplerDesc::mipBias`, necesario con upscalers.
- `imageViewFormatReinterpretation`, `imageView2DOn3DImage`, `multisampleArrayImage`, `constantAlphaColorBlendFactors`, `triangleFans`, `events`.

No disponibles en MoltenVK: `pointPolygons`, `tessellationIsolines`, `tessellationPointMode`.

Desde el Ticket 2.5b, con la extensión el motor consulta las características y `minVertexInputBindingStrideAlignment`, habilita todas las que se ofrezcan y publica lo que falte en `DeviceCaps::portability` (y en el log). Sin la extensión no encadena ninguna de las dos estructuras. Quien use una de estas características comprueba su campo.

Usarlas sin habilitarlas es uso inválido de Vulkan aunque MoltenVK lo ejecute. En el código de [Vulkan-ValidationLayers](https://github.com/KhronosGroup/Vulkan-ValidationLayers) (rama `main`, 2026-12-21) no se encontraron comprobaciones de portability subset, así que **no se puede contar con que validation lo detecte**. Los tests de GPU actuales no usan ninguna.

Verificación: tests de CPU con perfiles simulados y, en Windows, `RealityRHI.Gpu` con la capa `VK_LAYER_KHRONOS_profiles` del SDK 1.4.350.0 emulando la extensión (`VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_profiles`). La emulación ejercita la consulta, la creación del dispositivo y el log, pero informa todas las características como ausentes (también según `vulkaninfo`), así que no prueba el caso parcial de MoltenVK.

### 5.2 Depth clip distinto según la plataforma

`nvrhi::RasterState::depthClipEnable` vale `false` por defecto. NVRHI solo lo aplica si está `VK_EXT_depth_clip_enable`: en Windows el recorte queda desactivado y en MoltenVK activado (el valor por defecto de Vulkan). El mismo pipeline dibujaría distinto.

Regla propuesta: los pipelines del motor fijan `depthClipEnable = true` salvo necesidad explícita; las sombras que quieran pancaking consultan `DeviceFeature::DepthClipDisable` y, si falta, aplastan la profundidad en el vertex shader. Aplica al Ticket 3.5 y a la Fase 9.

## 6. Ticket nuevo

**2.5b — Portability subset**: consultar y habilitar las características que ofrezca el dispositivo y exponer lo que falte. Añadido a `MASTER_PLAN.md` e implementado (sección 5.1), con un campo nuevo en `DeviceCaps` (`portability`, de tipo `PortabilityCaps`).

El resto no necesita tickets propios: son fallbacks de tickets ya planificados (sección 4.3). El empaquetado del loader y MoltenVK dentro de la aplicación de macOS no está cubierto por ningún ticket de forma explícita; conviene tratarlo en el 21.3.

## 7. Alternativa: KosmicKrisp

[KosmicKrisp](https://docs.mesa3d.org/drivers/kosmickrisp.html) es el driver Vulkan sobre Metal 4 de Mesa, incluido en el SDK de LunarG y [conforme con Vulkan 1.4](https://www.khronos.org/news/permalink/kosmickrisp-achieves-vulkan-1.4-conformance-on-apple-silicon). Exige Apple silicon y **macOS 26**. No se adopta: dejaría fuera macOS 13 a 15 y el runner actual es `macos-15`. El motor no depende de MoltenVK en su código, así que se puede evaluar más adelante cambiando `VK_DRIVER_FILES`.

## 8. Resultado en CI

El job de macOS tiene un paso **"GPU tests on MoltenVK (macOS, non-blocking)"** que fija `DYLD_LIBRARY_PATH`, `VK_DRIVER_FILES` y `VK_LAYER_PATH` (con `copy_only=1` el loader no encontraba nada y el test se saltaba siempre), y muestra la versión de macOS, `vulkaninfo` completo y la salida de `RealityRHI.Gpu`.

Resultado del 2026-12-22 (macOS 15.8.3, "Apple Paravirtual device", MoltenVK 1.4.1, Vulkan 1.3):

- El dispositivo se crea. `RealityRHI.Gpu` pasa sus 24 casos con synchronization validation: subida y lectura de vuelta, 1000 texturas bindless y swapchain.
- El nivel 3 (GPU-AV) arranca sin errores.
- Límites bindless: 1.000.000 de texturas y de buffers.
- Sin colas dedicadas de cómputo ni copia, y sin las capacidades opcionales de la sección 4.3.
- Portability subset: faltan `pointPolygons`, `samplerMipLodBias`, `tessellationIsolines` y `tessellationPointMode`. `samplerMipLodBias` no estaba previsto en la sección 5.1: `SamplerCache` deja `mipBias` a 0 y el sesgo debe aplicarse en el shader (relevante para los upscalers).

El paso sigue sin bloquear el job: hay una sola ejecución completa en verde y la GPU es paravirtual. Conviene quitar `continue-on-error` cuando se mantenga estable durante la Fase 3. Un resultado en esta GPU no sustituye a la verificación en un Mac real (Ticket 21.3). `Sandbox.Smoke` no se ejecuta en el CI de macOS.
