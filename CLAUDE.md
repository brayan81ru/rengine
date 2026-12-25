# Reality Engine

Motor de videojuegos en C++20 (runtime y herramientas) y C# (.NET 10, scripting). Autor: **Brayan Rivas**.
Plataformas: Windows x64, Linux x64, macOS ARM64. Gráficos: NVRHI sobre Vulkan 1.3+ (MoltenVK en macOS). Ventanas y entrada: GLFW.

- Requisitos: `REALITY_ENGINE_SPEC.md` (no modificar sin permiso del autor).
- Plan y estado: `docs/roadmap/MASTER_PLAN.md` (fuente de verdad de qué hacer y en qué orden).

## Módulos (capas CMake)

| Módulo | Puede depender de | Contiene |
|---|---|---|
| `RealityCore` | nada interno | memoria, math, CVars, threads, reflexión, serialización, formatos binarios, `.pak`, node graph, curvas, tweening, interfaces de entrada y debug draw |
| `RealityRHI` | Core | NVRHI, plataforma GLFW, swapchain, bindless, BLAS/TLAS, interfaz de upscalers |
| `RealityRenderCore` | Core, RHI | RDG, recursos transitorios, shaders y pipelines |
| `RealityRenderer` | Core, RHI, RenderCore | pases de render, materiales, luces, entorno, GI, post, partículas, terreno, agua, vegetación, gizmos |
| `RealityPhysics` | Core | Jolt |
| `RealityAudio` | Core | audio 3D |
| `RealityAI` | Core | Recast/Detour, máquinas de estado |
| `RealityScripting` | Core | host CoreCLR, interop, Visual Scripting → C# |
| `RealityEngine` | todos los anteriores | ECS, escena, cámaras, luces, animación, streaming, puentes con los demás módulos |
| `RealityEditorUI` | Core | tema, fuentes, iconos, widgets, diálogos y paneles del editor sobre Dear ImGui |
| `RealityEditor` | RealityEditorUI y todos los del runtime | propiedades, selección, undo, inspectores, viewport y documentos del editor |
| `RealityAssetMeta` | Core | metadatos de assets (`.rmeta`): ajustes de importación y de cocinado. Solo lo enlazan el cooker y el editor; nunca se distribuye |
| `Apps/` (`Sandbox`, `Editor`) | la API pública de cualquier módulo | ejecutables de demostración y el del editor; ningún módulo depende de ellos |
| `Tools/AssetCooker` | Core | Assimp, DXC/Slang, MikkTSpace, meshoptimizer, empaquetado |

El editor (`RealityEditorUI`, `RealityEditor`, `Apps/Editor`) no se construye en Shipping y ningún módulo del runtime depende de él. Dear ImGui solo lo incluyen `RealityEngine`, los módulos del editor y las aplicaciones.

## Reglas inviolables

1. **Una clase por par `.h`/`.cpp`**, con el nombre de la clase. Archivos cortos y una sola responsabilidad (SRP). Enums y structs POD compartidos van en su propio header.
2. **Cero dependencias circulares.** Una capa nunca incluye headers de una superior. Physics, Audio, AI y Scripting no conocen EnTT ni `RealityEngine`: exponen interfaces y el puente vive en `RealityEngine`.
3. **`RealityRenderer` solo consume Render Proxies.** Nunca incluye EnTT.
4. **El runtime jamás enlaza ni incluye Assimp, DXC, MikkTSpace ni el cooker.** Solo lee formatos propietarios y `.pak`. Compilar HLSL en caliente es un módulo opcional de desarrollo, desactivado en Shipping.
5. **Código específico de plataforma aislado** en carpetas `Platform/<Windows|Linux|Mac>`; nada de `#ifdef` de SO en lógica común.
6. **Precisión:** posiciones de mundo en `double`; el Render Thread las convierte a `float` relativo a cámara.
7. **Toda opción configurable es una `CVar`.** Sin valores mágicos.
8. **Capacidades opcionales** (RT, mesh shaders, upscalers, HDR, VRR) se consultan en tiempo de ejecución y tienen fallback.

## Calibración física

- Google Filament es la referencia exacta para BRDFs, unidades (lux, lumen, candela, EV100) y cámara física.
- Cada técnica de render cita en un comentario su fuente (paper, SIGGRAPH, Frostbite, Unreal, Filament).
- Se permite adaptar código MIT, BSD o Apache 2.0: conservar el aviso de licencia y registrarlo en `third_party/NOTICES.md`. Ninguna otra licencia sin permiso.

## Hilos y propiedad de datos

- **Game Thread:** lógica, ECS, scripts. Dueño del registro EnTT.
- **Render Thread:** consume proxies con doble o triple buffer. No lee el ECS.
- **Physics Thread:** Jolt a paso fijo; intercambia estado en barreras e interpola.
- **Workers:** pool con work stealing para shaders, culling, descompresión y streaming.

## Convenciones

- `Source/<Módulo>/Public/<Módulo>/` y `Source/<Módulo>/Private/`; tests en `Tests/<Módulo>/`; shaders en `Shaders/`; C# en `Managed/`; cooker en `Tools/AssetCooker/`; aplicaciones en `Apps/`; proyectos de ejemplo en `Projects/` y plantillas de proyecto en `Templates/` (`docs/architecture/projects.md`).
- Espacio de mundo (igual que glTF): mano derecha, +Y arriba, cámara mirando hacia -Z, unidades en metros.
- Namespace `reality::<modulo>`. Tipos y funciones `PascalCase`, miembros `m_camelCase`, interfaces con prefijo `I`.
- CVars: `r.Shadows.CSM.Resolution` (prefijos `r.`, `p.`, `a.`, `ai.`, `s.`, `sys.`).
- Identificadores y comentarios en inglés; documentación en español.
- Dependencias: `vcpkg.json` con versiones fijadas; NVRHI y SDKs de upscaling en `third_party/`.

## Flujo por ticket

1. Leer el ticket en `MASTER_PLAN.md` y comprobar que sus dependencias están `Hecho`.
2. Si introduce un contrato nuevo, `reality-architect` escribe primero los `.h`.
3. Implementa el agente asignado, sin salirse del alcance.
4. Verificar cada criterio de aceptación; reportar lo que no se pudo verificar.
5. Actualizar el `Estado` del ticket (`Pendiente`, `En curso`, `Hecho`, `Bloqueado`).

**Regla de entrega del editor:** todo ticket que añada o cambie un componente, un asset editable o una CVar entrega sus metadatos de editor (nombre, ayuda, categoría, unidad y límites); si el inspector automático no basta, su personalización en `RealityEditor`; y un test sin GPU de metadatos y de editar, deshacer y rehacer.

**Definición de terminado:** compila sin warnings, tests en verde, cero errores de Vulkan Validation Layers y CI en verde en Linux y macOS (tests sin GPU).

## Comandos (disponibles tras la Fase 0)

```
git submodule update --init   # tras clonar
cmake --preset windows-debug
cmake --build --preset windows-debug
ctest --preset windows-debug
```
