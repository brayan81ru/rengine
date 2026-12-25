# Reality Engine — Plan Maestro

Cubre los requisitos de las secciones 1–10 de `REALITY_ENGINE_SPEC.md`. La sección 11 (agentes) está en `.claude/agents/`.

## Cómo usarlo

- Pide «implementa el Ticket X.Y». Se comprueba que sus dependencias estén `Hecho` y lo ejecuta el agente indicado.
- Estados: `Pendiente`, `En curso`, `Hecho`, `Bloqueado`.
- Si un ticket no cabe en una sesión, `reality-architect` lo divide (`X.Ya`, `X.Yb`) antes de implementarlo.
- Además de sus criterios propios, todo ticket cumple la definición de terminado de `CLAUDE.md`.

## Decisiones de arquitectura

| # | Tema | Decisión |
|---|---|---|
| 1 | FSR | FSR SDK 2.4 (FSR 4.1.2 por ML y 3.1.6 analítico). Sustituye a «FSR 3.4+» de la spec. Confirmado por el autor. |
| 2 | Dependencias | Manifiesto vcpkg con versiones fijadas; `third_party/` para NVRHI y SDKs de upscaling. Confirmado por el autor. |
| 3 | Verificación | Windows en local; GitHub Actions compila Linux y macOS con tests sin GPU. Confirmado por el autor. |
| 4 | Orden | Vertical primero: malla PBR cocinada en pantalla cuanto antes. Confirmado por el autor. |
| 5 | Compilación de shaders | El cooker genera SPIR-V. El runtime carga SPIR-V y crea pipelines al inicio o en background. HLSL en caliente solo en desarrollo. |
| 6 | Capas | Physics, Audio, AI y Scripting no incluyen headers de Engine; los puentes con EnTT viven en `RealityEngine`. El Renderer solo consume proxies. |
| 7 | Reflexión | C++20 no tiene reflexión nativa: registro explícito de tipos en `RealityCore`. |
| 8 | .NET | .NET 10 LTS. Hay que instalar el SDK 10 antes de la Fase 17. |
| 9 | Ray Reconstruction | En Vulkan solo con DLSS (Ray Regeneration de AMD es solo DX12 en SDK 2.4); denoiser propio como respaldo. |
| 10 | Hardware | El equipo local tiene una AMD RX 7900 XTX: lo específico de NVIDIA queda pendiente de verificar. |
| 11 | macOS | Fallback obligatorio para RT, mesh shaders y upscalers. NVRHI sobre MoltenVK confirmado en el CI sobre la GPU paravirtual, sin probar en un Mac real (Ticket 2.5, `docs/research/moltenvk.md`). |
| 12 | Formatos añadidos | `.rsound` (audio) y `.rnavmesh` (navegación), no definidos en la spec. |
| 13 | UI de juego | Solo render de sprites y texto; un framework de widgets para juegos no está en la spec. Los widgets del editor son otra cosa (decisión 17). |
| 14 | Convención espacial | Mano derecha, +Y arriba, cámara hacia -Z, metros, radianes, profundidad de clip [0, 1]. Coincide con glTF. Confirmado por el autor. |
| 15 | CVars | Un valor por capa: Default < Project < Scalability < User < CommandLine < Runtime. Lectura inmediata desde cualquier hilo; callbacks solo en el Game Thread. |
| 16 | Archivos versionados | El archivo incluye el esquema con el que se escribió; las propiedades se emparejan por nombre. Es para objetos reflejados; mallas y texturas usan cabeceras propias. Sin conversión automática entre tipos: propiedad obsoleta más función de actualización. |
| 17 | Editor | Fase E en paralelo al renderer, en `RealityEditorUI`, `RealityEditor` y `Apps/Editor`, fuera de Shipping. Confirmado por el autor. Análisis en `docs/roadmap/EDITOR_PROPOSAL.md`. |
| 18 | Aspecto del editor | Mismo layout, skin, iconos y gráficos que el editor anterior del autor. Docking de Dear ImGui dentro de una sola ventana del sistema, como en aquel. Confirmado por el autor. |
| 19 | Datos del editor | Un único modelo de propiedades para componentes, scripts, assets, CVars y nodos; inspectores y undo pasan por él. |
| 20 | Metadatos de assets | Un `.rmeta` junto a cada fuente y `Assets.rcook` por proyecto deciden identidad, importación y cocinado por plataforma y perfil. Exigencia del autor. Solo los leen el cooker y el editor (`RealityAssetMeta`) y nunca se despliegan. El id sigue siendo el hash de una ruta, la de identidad, que ya no cambia al mover el fuente. Formato en `docs/formats/rmeta.md`. |

## Sandbox (demo incremental)

`Apps/Sandbox` es una sola aplicación que crece con el motor. Cada fase se cierra cuando Sandbox muestra lo que aportó, sin perder lo anterior; el autor lo comprueba en Windows en la parada de fin de fase. Usa solo la API pública de los módulos y el motor nunca depende de ella.

| Fase | Qué se ve en Sandbox |
|---|---|
| 2 | Ventana, GPU y capacidades detectadas, controles de teclado y gamepad (incluye lo de la Fase 1: CVars, `.ini`, `--cvar`). La demo 2D de color y miniaturas de esta fase se retiró |
| 3 | Pases del RDG sobre Render Thread |
| 4 | Assets cocinados y sus datos en el log |
| 5 | Primera malla PBR con cámara |
| 6 | Curvas, tweening, gizmos, outline, texto y consola |
| 7–14 | Escena creciente: GPU-driven, materiales, luces, RT, entorno, post, GI y upscalers |
| 15–18 | Física, animación, scripts C#, IA y audio |
| 19–20 | Partículas, terreno, agua y vegetación; carga desde `.pak` y streaming |
| 21 | Base de la escena de demostración del Ticket 21.4 |

A partir de la Fase 3, ampliar Sandbox forma parte del último ticket de cada fase.

### Cómo ejecutarlo

```
cmake --preset windows-debug
cmake --build --preset windows-debug
build\windows-debug\Apps\Sandbox\Debug\Sandbox.exe
```

En Linux y macOS el ejecutable queda en `build/<preset>/Apps/Sandbox/Sandbox`. Los shaders, los `.ini` y los assets cocinados quedan junto al ejecutable (`Shaders/`, `Config/`, `Assets/`); los ajustes del usuario se leen de `RealityEngine/Sandbox.ini` en su carpeta de datos (`%LOCALAPPDATA%` en Windows).

Los fuentes de los assets están en `Apps/Sandbox/Assets/` (propios). El build los cocina con `AssetCooker`, también en Shipping: los presets `*-shipping` construyen el cooker como herramienta de build y Sandbox no lo enlaza. Solo se vuelven a cocinar si cambia un fuente, su lista o el cooker. Con `REALITY_BUILD_COOKER=OFF`, Sandbox arranca sin assets y lo avisa en el log.

Al arrancar escribe en el log la GPU y sus capacidades, los ajustes con la capa que decide cada uno y la lista de controles. Después carga todos los assets en segundo plano, siguiendo las dependencias, y escribe los datos de cada uno: LODs de las mallas, parámetros y texturas de los materiales, y formato, tamaño y mips de las texturas. Termina con `Assets: N loaded, M failed`. El título de la ventana muestra la GPU y el estado.

| Acción | Teclado | Ratón | Gamepad |
|---|---|---|---|
| Mirar | | Arrastrar con el derecho | Stick derecho |
| Moverse | W A S D | (con el derecho pulsado) | Stick izquierdo |
| Bajar / subir | Q / E | (con el derecho pulsado) | Gatillos |
| Más rápido | Shift izquierdo | (con el derecho pulsado) | LB |
| Restablecer la cámara | R | | A (sur) |
| Vista de depuración | F2 | | B (este) |
| Outline del siguiente objeto | O | | Cruceta derecha |
| Noche / día | N | | Cruceta arriba |
| Estadísticas | F3 | Su botón | |
| Consola | Tecla sobre Tab | | |
| Pantalla completa | F11, Alt+Enter | | Y (norte) |
| VSync (no, sí, mailbox) | V | | X (oeste) |
| Lista de controles | F1 | | Back |
| Salir | Escape | Cerrar la ventana | Start |

Opciones útiles (`--cvar nombre=valor`, o en `Config/Engine.ini`):

- `sys.Sandbox.ExitAfterFrames=120`: sale tras esos fotogramas.
- `sys.Sandbox.Night=true`: arranca de noche, donde se ven las luces puntuales y focales, entre ellas una lámpara quieta de cada preset (con `sys.Sandbox.Lights.Count=0` se ven solas). Por defecto es de día; la tecla N o la cruceta arriba cambia entre ambos.
- `sys.Sandbox.Sun.Elevation=12`: altura del Sol en grados; también `.Azimuth`. Las flechas lo mueven, a `.Speed` grados por segundo.
- `sys.Sandbox.Motion.Speed=0`: detiene la barra que gira y la bola que cruza.
- `r.Debug.View=9` a `12`: cascadas, texels, penumbra y visibilidad de las sombras (F2 pasa por todas).
- `sys.Sandbox.Lights.Count=1024`: número de luces de la escena (256 por defecto); también `.Intensity`, `.Range` y `.Speed`.
- `sys.Sandbox.Materials.PulseSpeed=0`: para la bola cuyo material cambia en ejecución (`Materials/PaintGlow.rmat`); también `.PulseLuminance`.
- `r.Device.Validation=1`: baja la validación; en Debug es 2 (con sincronización) por defecto. No disponible en Shipping.
- `r.RenderThread.BufferCount=3`: triple buffer de proxies entre el Game Thread y el Render Thread (2 por defecto); absorbe fotogramas irregulares a cambio de un fotograma más de latencia.
- `r.Swapchain.VSync=0`, `sys.Sandbox.Window.Fullscreen=true`.

Comandos de la consola para los materiales: `material.set Materials/Paint.rmat RoughnessFactor 0.9` cambia un parámetro, también en las instancias que no lo dan; `material.reset Materials/Paint.rmat` vuelve a los valores del archivo.

Códigos de salida: 0 correcto, 1 fallo (incluidos errores de validación), 77 sin sistema de ventanas o GPU compatible.

## Fases

| Fase | Contenido | Tickets | Depende de fases |
|---|---|---|---|
| 0 | Fundaciones de build | 5 | — |
| 1 | Core mínimo | 13 | 0 |
| 2 | Ventana, RHI y dispositivo | 9 | 0, 1 |
| 3 | RenderCore | 7 | 1, 2 |
| 4 | Cooker mínimo | 5 | 0, 1 |
| 5 | Vertical: primera malla PBR | 7 | 1, 2, 3, 4 |
| 6 | Sistemas core reutilizables | 10 | 1, 5 |
| 7 | Render GPU-driven | 6 | 4, 5 |
| 8 | Materiales y shaders core | 11 | 6, 7 |
| 9 | Luces, sombras, cámaras, sondas y decals | 10 | 5, 6, 7, 8 |
| 10 | Ray Tracing | 3 | 2, 7, 8, 9 |
| 11 | Entorno, atmósfera y clima | 12 | 5, 9 |
| 12 | Imagen: AA, exposición, color, post y salida | 12 | 5, 6, 7, 9 |
| 13 | AO, reflexiones, refracciones y GI | 12 | 9, 10, 12 |
| 14 | Upscalers y latencia | 7 | 12, 13 |
| 15 | Física | 3 | 1, 5 |
| 16 | Animación | 9 | 4, 5, 6, 12, 15 |
| 17 | Scripting C# | 7 | 0, 1, 6, 15 |
| 18 | IA y audio | 5 | 1, 6, 15 |
| 19 | Partículas, terreno, agua y vegetación | 10 | 6, 7, 8, 9, 11, 12, 13, 15 |
| 20 | Paquetes, datos y streaming | 7 | 1, 2, 4, 6, 16, 17, 18, 19 |
| 21 | Integración y cierre | 4 | 2, 14, 19, 20 |
| E | Editor (en paralelo desde la Fase 7) | 44 | 6; los últimos tickets, también 8, 9, 17 y 20 |

Dentro de una fase, el orden lo marca `Depende de`. Ningún ticket depende de otro posterior. La Fase E no sigue el orden numérico: avanza junto a las demás y cada ticket espera a los que indica.

## Fase 0 — Fundaciones de build

### Ticket 0.1 — Repositorio y estructura CMake de 10 módulos
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: Build
- Depende de: — | Spec: §1, §2 (R1.1, R1.2, R1.18, R2.9)
- Alcance: git init, .gitignore, árbol de carpetas, CMake C++20 con un target vacío por módulo y el cooker.
- Archivos principales: `CMakeLists.txt, Source/*/CMakeLists.txt`
- Aceptación: configura y compila en Windows; cada target enlaza solo lo permitido en CLAUDE.md.

### Ticket 0.2 — Presets, warnings y dependencias
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: Build
- Depende de: 0.1 | Spec: §1, §2 (R1.4, R1.16, R2.11)
- Alcance: CMakePresets (windows, linux, macos; debug, release, shipping), warnings como error, vcpkg.json con baseline fijada, third_party/ con NVRHI y NOTICES.md.
- Archivos principales: `CMakePresets.json, vcpkg.json, third_party/NOTICES.md`
- Aceptación: configuración limpia desde cero funciona; Assimp declarado solo como dependencia del cooker.

### Ticket 0.3 — Tests y comprobación de capas
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: Build
- Depende de: 0.2 | Spec: §1, §2 (R1.18, R2.11)
- Alcance: framework de tests con ctest y script que falla ante includes hacia capas superiores, ciclos o Assimp en runtime.
- Archivos principales: `Tests/CMakeLists.txt, cmake/CheckLayers.cmake`
- Aceptación: ctest en verde; un include prohibido de prueba hace fallar la comprobación.

### Ticket 0.4 — CI multiplataforma
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: Build
- Depende de: 0.3 | Spec: §1 (R1.5, R1.6)
- Alcance: GitHub Actions para Windows, Linux y macOS ARM64 con caché de vcpkg y tests sin GPU (requiere remoto en GitHub, a crear por el autor).
- Archivos principales: `.github/workflows/ci.yml`
- Aceptación: los tres jobs compilan y pasan tests.

### Ticket 0.5 — Compilación mínima de shaders en el build
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: Build
- Depende de: 0.2 | Spec: §5 (R5.12)
- Alcance: regla CMake que compila HLSL a SPIR-V con DXC del Vulkan SDK, previa al cooker de shaders.
- Archivos principales: `cmake/CompileShaders.cmake, Shaders/`
- Aceptación: un shader de prueba se compila y valida con spirv-val.

## Fase 1 — Core mínimo

### Ticket 1.1 — Log, asserts y abstracción de plataforma
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 0.3 | Spec: §1, §2 (R1.2, R2.9)
- Alcance: logger por categorías, asserts, rutas y archivos por plataforma.
- Archivos principales: `RealityCore/Log, RealityCore/Platform`
- Aceptación: tests de log y rutas en las tres plataformas.

### Ticket 1.1b — Correcciones de contrato de log y archivos
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.1 | Spec: §1, §2 (R1.2, R2.9)
- Alcance: escritura atómica y creación de directorios en `FileSystem`; ubicación de origen propia en `LogRecord` y `AssertInfo` en lugar de `std::source_location`; búsqueda de categorías de log por nombre.
- Archivos principales: `RealityCore/Platform/FileSystem, RealityCore/Log, RealityCore/Assert`
- Aceptación: un fallo al escribir conserva el archivo anterior; se emite un registro con archivo y línea arbitrarios; se cambia el nivel de una categoría por su nombre.

### Ticket 1.2 — Allocators propios
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.1 | Spec: §2 (R2.1)
- Alcance: linear/frame, pool y stack con estadísticas.
- Archivos principales: `RealityCore/Memory`
- Aceptación: tests de alineación, agotamiento y reutilización.

### Ticket 1.3 — Math y coordenadas de mundo
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.1 | Spec: §2, §3 (R2.2, R3.9)
- Alcance: GLM en float y double, transform de mundo, conversión relativa a origen, AABB y frustum.
- Archivos principales: `RealityCore/Math`
- Aceptación: a 1000 km del origen el error relativo a cámara es menor de 1 mm.

### Ticket 1.4 — Thread pool con work stealing
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.2 | Spec: §2, §3 (R2.3, R3.4)
- Alcance: colas por worker, tareas, dependencias y espera cooperativa.
- Archivos principales: `RealityCore/Threading`
- Aceptación: test de estrés de 100k tareas sin pérdidas ni bloqueos.

### Ticket 1.5 — Registro de CVars
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.1 | Spec: §1 (R1.19, R1.21)
- Alcance: CVars tipadas con ayuda, flags y callbacks seguros entre hilos.
- Archivos principales: `RealityCore/CVar`
- Aceptación: tests por tipo; el callback se dispara una vez por cambio.

### Ticket 1.6 — Persistencia .ini y perfiles de escalabilidad
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.1b, 1.5 | Spec: §1 (R1.20, R1.22)
- Alcance: carga y guardado .ini, orden de precedencia y cinco perfiles.
- Archivos principales: `RealityCore/Config, Config/*.ini`
- Aceptación: round-trip sin pérdidas; cambiar de perfil actualiza las CVars.

### Ticket 1.7 — Reflexión C++20
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.2, 1.3 | Spec: §2, §3 (R2.4, R3.6)
- Alcance: registro explícito de tipos, propiedades y metadatos.
- Archivos principales: `RealityCore/Reflection`
- Aceptación: enumerar, leer y escribir propiedades de un tipo registrado.

### Ticket 1.8 — Serialización binaria versionada
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.7 | Spec: §2, §3 (R2.5, R3.6)
- Alcance: archivo binario con versión, sobre reflexión.
- Archivos principales: `RealityCore/Serialization`
- Aceptación: round-trip y carga de una versión anterior.

### Ticket 1.9 — Correcciones de contrato de CVars y configuración
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.6 | Spec: §1 (R1.19, R1.20, R1.22)
- Alcance:
  - `CVarIniFile::Save` solo borra entradas que `Load` habría aplicado: conserva las de CVars no registradas, nombres mal formados, valores inválidos y capas prohibidas por los flags.
  - `CVarRegistry::Unregister` devuelve a la espera los valores de Project, Scalability, User y CommandLine, como si la CVar aún no se hubiera registrado; los de Runtime se descartan.
  - `ScalabilityController::SetProfile` escribe en User, después limpia Runtime y devuelve `CVarSetResult` (`Shadowed` si manda CommandLine, que nunca se limpia).
  - `LogCategoryCVars` pasa de `Log/` a `Config/`, para que `Log` no dependa de `CVar`.
- Archivos principales: `RealityCore/Config, RealityCore/CVar`
- Aceptación: tests de que cargar y guardar conserva byte a byte un valor inválido, un nombre mal formado y una CVar prohibida por flags (en Shipping, o probando la regla de flags por separado); borrar con `Clear` un valor válido sí lo quita del archivo; destruir `ScalabilityController` antes de `Save` no pierde el perfil elegido; `SetProfile` tiene efecto tras fijar el perfil en Runtime y devuelve `Shadowed` con CommandLine; ningún archivo de `Log/` incluye `CVar/`.

### Ticket 1.10 — Correcciones de contrato de reflexión, archivos y GLM
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.8 | Spec: §2, §3 (R2.2, R2.4, R2.5, R3.6)
- Alcance:
  - `TypeRegistry::Resolve` devuelve `nullptr`, sin modificar el registro, si está congelado y el tipo no existe; y `nullptr` si `Add` rechaza el array.
  - `EnumBuilder` exige en compilación un tipo subyacente fijo (`requires { E{0}; }`).
  - `TypeRegistry::Add` rechaza la versión 0, que `Read` considera corrupta.
  - `ArchiveSerializer::Read` avisa en el log, una vez por propiedad del esquema y lectura, cuando omite una propiedad que existe con otro tipo. Sin conversión automática.
  - `[[nodiscard]]` en `FileSystem::WriteBinary` y `WriteText`.
  - Enlazar `glm::glm-header-only` en lugar de `glm::glm`, compilada sin las macros `GLM_FORCE_*`.
- Archivos principales: `RealityCore/Reflection, RealityCore/Serialization, RealityCore/Platform/FileSystem.h, Source/RealityCore/CMakeLists.txt`
- Aceptación: tests de `Resolve` tras `Freeze` (nulo, `GetAll` sin cambios, sin assert) y con nombre de array ya ocupado; una comprobación en compilación acepta enums con tipo fijo y rechaza uno sin él; registrar la versión 0 produce un assert y no registra el tipo; el test de cambio de tipo de un enum comprueba un único aviso aunque haya varios elementos; ningún target enlaza la librería compilada de GLM; CI en verde en las tres plataformas.

### Ticket 1.11 — Arranque de la configuración y línea de comandos
- Estado: Hecho | Agente: `reality-architect` (headers), `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.9 | Spec: §1 (R1.19, R1.20, R1.22)
- Alcance: argumentos del proceso en UTF-8 por plataforma, lectura de `--cvar nombre=valor` a la capa CommandLine y un objeto dueño del orden de arranque y cierre: Project, User, CommandLine, `LogCategoryCVars` y `ScalabilityController`; al cerrar, guardar User antes de destruirlos. Hoy nada escribe la capa CommandLine ni instancia esas clases.
- Archivos principales: `RealityCore/Config, RealityCore/Platform`
- Aceptación: tests de precedencia entre las tres fuentes, de una CVar registrada después del arranque, de argumentos mal formados y no ASCII, y de que un nivel de log y un perfil elegidos por el usuario sobreviven a un cierre y un nuevo arranque.

### Ticket 1.12 — Detección de esperas prohibidas en ThreadPool
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.4 | Spec: §2, §3 (R2.3, R3.4)
- Alcance: cada tarea recuerda qué tarea la envió; `Wait` dentro de una tarea produce un assert si la tarea esperada sigue pendiente y no la envió la actual. La tarea actual se restaura al anidar ejecuciones. El interbloqueo por dependencias indirectas sigue sin detectarse y queda documentado.
- Archivos principales: `RealityCore/Threading`
- Aceptación: una tarea que espera a otra ajena y pendiente produce un assert de forma determinista; esperar a una hija, desde un hilo externo o a una tarea completada no lo produce; los tests de estrés y de cero asignaciones siguen en verde.

## Fase 2 — Ventana, RHI y dispositivo

### Ticket 2.1 — Ventana GLFW
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 1.5, 1.9, 1.10 | Spec: §1 (R1.9, R1.2)
- Alcance: ciclo de vida, eventos, redimensionado y pantalla completa.
- Archivos principales: `RealityRHI/Platform`
- Aceptación: abrir, redimensionar y cerrar sin fugas.

### Ticket 2.2 — Entrada unificada
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityCore, RealityRHI
- Depende de: 2.1 | Spec: §1 (R1.11)
- Alcance: interfaz de entrada en Core e implementación GLFW para teclado, ratón y gamepads.
- Archivos principales: `RealityCore/Input, RealityRHI/Platform`
- Aceptación: tests con fuente simulada; gamepad conectado en caliente detectado.

### Ticket 2.3 — Dispositivo NVRHI sobre Vulkan 1.3
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 2.1, 1.11 | Spec: §1, §2 (R1.7, R2.7, R1.4, R1.5)
- Alcance: instancia, selección de GPU, colas, capacidades y validation layers.
- Archivos principales: `RealityRHI/Device`
- Aceptación: arranca en la GPU local y registra capacidades sin errores de validación.

### Ticket 2.4 — Swapchain y presentación
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 2.3 | Spec: §1 (R1.7)
- Alcance: swapchain, frames en vuelo, vsync y recreación.
- Archivos principales: `RealityRHI/Swapchain`
- Aceptación: limpia a color durante 10 min con redimensionados, sin errores.

### Ticket 2.5 — Investigación de NVRHI sobre MoltenVK
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 2.4 | Spec: §1 (R1.6, R1.8)
- Alcance: comprobar extensiones que exige NVRHI frente a MoltenVK, probar arranque en CI macOS y documentar fallbacks.
- Archivos principales: `docs/research/moltenvk.md`
- Aceptación: informe con carencias, decisión y tickets nuevos si hacen falta.

### Ticket 2.5b — Portability subset
- Estado: Hecho | Agente: `reality-architect` (headers), `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 2.5 | Spec: §1 (R1.6, R1.8)
- Alcance: consultar `VkPhysicalDevicePortabilitySubsetFeaturesKHR` y la alineación mínima de zancada de vértice, habilitar al crear el dispositivo las características que se ofrezcan y exponer en las capacidades lo que falte. Hoy se habilita la extensión sin ninguna de ellas (`docs/research/moltenvk.md`, §5.1).
- Archivos principales: `RealityRHI/Device`
- Aceptación: tests de CPU con un perfil simulado de portability, completo y parcial; sin la extensión no se encadena la estructura; en Windows, `RealityRHI.Gpu` sigue sin errores de validación.

### Ticket 2.6 — Recursos, barreras y subida de datos
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 2.4 | Spec: §2 (R2.7, R2.8)
- Alcance: buffers, texturas, samplers, staging y seguimiento de estados.
- Archivos principales: `RealityRHI/Resources`
- Aceptación: subida y lectura de vuelta verificadas; synchronization validation limpia.

### Ticket 2.7 — Bindless descriptors
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 2.6, 0.5 | Spec: §6 (R6.2)
- Alcance: tablas globales de texturas y buffers con índices estables.
- Archivos principales: `RealityRHI/Bindless`
- Aceptación: un shader muestrea 1000 texturas por índice sin errores.

### Ticket 2.8 — Sandbox y demo de la Fase 2
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: Apps
- Depende de: 2.2, 2.7 | Spec: §1 (R1.9, R1.11)
- Alcance: ejecutable `Apps/Sandbox` con `ConfigSession`, ventana, entrada y dispositivo; muestra lo indicado en la sección Sandbox. La comprobación de capas impide que un módulo dependa de la aplicación.
- Archivos principales: `Apps/Sandbox`
- Aceptación: arranca en Windows, responde a teclado, ratón y gamepad, y cierra sin errores de validación; compila en las tres plataformas.

## Fase 3 — RenderCore

### Ticket 3.1 — Contrato del RDG
- Estado: Hecho | Agente: `reality-architect` | Módulo: RealityRenderCore
- Depende de: 2.6 | Spec: §5 (R5.2, R5.3, R5.4)
- Alcance: headers de pases, recursos virtuales, accesos y compilación del grafo.
- Archivos principales: `RealityRenderCore/RDG`
- Aceptación: headers compilan; el diseño cubre aliasing, fusión y culling.

### Ticket 3.2 — RDG: compilación y ejecución
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRenderCore
- Depende de: 3.1 | Spec: §5 (R5.4)
- Alcance: orden de pases, barreras automáticas y culling de pases sin uso.
- Archivos principales: `RealityRenderCore/RDG`
- Aceptación: tests de CPU de orden y culling; frame de prueba sin errores.

### Ticket 3.3 — RDG: recursos transitorios con aliasing
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRenderCore
- Depende de: 3.2 | Spec: §2, §5 (R5.2, R2.8)
- Alcance: Transient Resource Pool y aliasing de memoria por tiempo de vida.
- Archivos principales: `RealityRenderCore/Transient`
- Aceptación: dos recursos no solapados comparten memoria; estadística de VRAM visible.

### Ticket 3.4 — RDG: fusión de pases y marcadores de GPU
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRenderCore
- Depende de: 3.3 | Spec: §5 (R5.3)
- Alcance: fusionar pases compatibles y medir tiempo de GPU por pase.
- Archivos principales: `RealityRenderCore/RDG`
- Aceptación: el grafo de prueba reduce pases; tiempos por pase registrados.

### Ticket 3.5 — Librería de shaders y caché de pipelines
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRenderCore
- Depende de: 3.2 | Spec: §5 (R5.12)
- Alcance: carga de SPIR-V con reflexión, permutaciones y caché de pipelines al inicio.
- Archivos principales: `RealityRenderCore/Shaders`
- Aceptación: segundo arranque usa la caché; fallo claro si falta un shader.

### Ticket 3.6 — Pipelines en background con fallback
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRenderCore
- Depende de: 3.5, 1.4, 1.12 | Spec: §5 (R5.13)
- Alcance: creación en workers, shader de respaldo y CVar de modo; recompilación HLSL solo en build de desarrollo.
- Archivos principales: `RealityRenderCore/Shaders`
- Aceptación: sin tirones al aparecer un material nuevo; Shipping no enlaza DXC.

### Ticket 3.7 — Render Thread y proxies
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRenderCore
- Depende de: 3.2, 1.4, 1.12 | Spec: §3 (R3.2)
- Alcance: hilo dedicado, colas de comandos y doble/triple buffer de proxies por CVar.
- Archivos principales: `RealityRenderCore/RenderThread`
- Aceptación: estrés sin carreras; Game Thread nunca bloquea más de un frame.

## Fase 4 — Cooker mínimo

### Ticket 4.1 — Formatos base de malla, textura y material
- Estado: Hecho | Agente: `reality-architect` | Módulo: RealityCore
- Depende de: 1.8, 1.10 | Spec: §10 (R10.20, R10.22, R10.24)
- Alcance: headers binarios versionados de .rmesh, .rmat y manifiesto de assets; DDS para texturas.
- Archivos principales: `RealityCore/Formats`
- Aceptación: static_assert de tamaños; especificación en docs/formats.

### Ticket 4.2 — Cooker CLI e importación de mallas
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker
- Depende de: 4.1, 0.2 | Spec: §2, §10 (R2.10, R10.32, R10.34, R10.24)
- Alcance: CLI, Assimp para GLB y OBJ, MikkTSpace, meshoptimizer y escritura de .rmesh y .rmat.
- Archivos principales: `Tools/AssetCooker/Mesh`
- Aceptación: cocinar modelos de referencia; salida idéntica byte a byte entre ejecuciones.

### Ticket 4.3 — Cooker de texturas a DDS
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker
- Depende de: 4.2 | Spec: §10 (R10.20, R10.35, R10.36)
- Alcance: PNG, JPG, TGA, TIFF, HDR y EXR a DDS con mips y BC1-BC7/BC6H.
- Archivos principales: `Tools/AssetCooker/Texture`
- Aceptación: DDS válidos; prueba por cada formato de entrada.

### Ticket 4.4 — Cooker de shaders a SPIR-V
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker
- Depende de: 4.2 | Spec: §2, §5 (R2.10, R5.12)
- Alcance: sustituye la regla de 0.5 por el cooker con DXC o Slang, includes, permutaciones y validación de layouts C++/HLSL.
- Archivos principales: `Tools/AssetCooker/Shader`
- Aceptación: SPIR-V pasa spirv-val; un layout incoherente rompe el build.

### Ticket 4.5 — Carga de assets en runtime
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 4.3, 1.4, 1.12 | Spec: §2 (R2.11)
- Alcance: proveedor de archivos sueltos y carga asíncrona de .rmesh, DDS y .rmat.
- Archivos principales: `RealityCore/Assets`
- Aceptación: carga verificada por test; rechazo de archivos corruptos.

### Ticket 4.6 — BC6H con extremos de más precisión
- Estado: Pendiente | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker
- Depende de: 4.3 | Spec: §10 (R10.20)
- Motivo: `Bc6hEncoder` solo escribe el modo de una región con extremos de 10 bits, que son pasos de hasta un 3 % en cada canal. En `Engine/Sky/DefaultSky.dds` el error frente al `.hdr` es de menos del 2 % en el 98 % de los texels (en pantalla, 0,2 códigos de media y 2 como mucho en la zona medida), y en las zonas lisas se adivinan los bloques. No es la causa principal de las bandas del cielo, que era la salida de 8 bits sin tramado (`r.Tonemap.Dither`).
- Alcance: los modos de una región con extremos de 11, 12 y 16 bits y diferencias (12, 13 y 14 de la referencia); por cada bloque, el de menos error. `BlockDecoder` de los tests los descodifica. Sube `CookVersions::kTexture`.
- Archivos principales: `Tools/AssetCooker/Texture/Bc6hEncoder`
- Aceptación: un degradado HDR suave se descodifica con menos error que hoy; el resto no empeora; salida determinista.

## Fase 5 — Vertical: primera malla PBR

### Ticket 5.1 — ECS y escena
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 1.7 | Spec: §3 (R3.1, R3.5)
- Alcance: registro EnTT, mundo, bucle de juego y ciclo de sistemas.
- Archivos principales: `RealityEngine/Scene`
- Aceptación: crear y destruir 100k entidades; orden de sistemas determinista.

### Ticket 5.2 — TransformComponent
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 5.1, 1.3 | Spec: §3 (R3.9, R3.10, R3.11, R3.12)
- Alcance: transform double, jerarquía, Layers, Tags y Movilidad.
- Archivos principales: `RealityEngine/Transform`
- Aceptación: tests de jerarquía, dirty flags, ciclos rechazados y máscaras.

### Ticket 5.3 — Cámara física y luz direccional
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 5.2, 2.2 | Spec: §1, §7 (R7.4, R7.13, R1.15)
- Alcance: componentes con EV100 y lux según Filament y cámara libre.
- Archivos principales: `RealityEngine/Camera, RealityEngine/Light`
- Aceptación: EV100 coincide con valores de referencia de Filament.

### Ticket 5.4 — Puente de proxies ECS a Renderer
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 5.3, 3.7, 4.5 | Spec: §3 (R3.2, R3.9)
- Alcance: extracción de proxies y conversión relativa a cámara.
- Archivos principales: `RealityEngine/RenderBridge`
- Aceptación: sin temblor a 1000 km; Renderer no incluye EnTT.

### Ticket 5.5 — G-Buffer y pase base
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 5.4, 3.5, 2.7 | Spec: §1, §5 (R5.1, R1.14)
- Alcance: depth prepass, G-Buffer compacto y materiales bindless.
- Archivos principales: `RealityRenderer/Deferred, Shaders/GBuffer`
- Aceptación: canales del G-Buffer visualizables; validación limpia.

### Ticket 5.6 — Core_PBR y lighting deferred
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 5.5 | Spec: §1, §5, §6, §7 (R6.12, R5.1, R1.15, R7.1)
- Alcance: exposición manual EV100, tonemap provisional, BRDF de Filament con compensación de energía (incluye la DFG LUT) y luz direccional física.
- Archivos principales: `Shaders/Core_PBR, Shaders/Lighting`
- Aceptación: hito: malla cocinada iluminada; rejilla rugosidad/metal comparada con Filament.

### Ticket 5.7 — IBL y cielo HDR inicial
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 5.6 | Spec: §1, §8 (R8.7, R1.15)
- Alcance: prefiltrado, irradiancia y skybox.
- Archivos principales: `RealityRenderer/Environment`
- Aceptación: furnace test con pérdida de energía menor del 2 %. Se exige en todo el rango metálico de 0 a 1.
- Excepción a Filament (decisión del autor, 2026-12-22): con metálico intermedio, el material se evalúa como dieléctrico y como metal y se mezclan los resultados, en luz directa y de entorno. Filament interpola los parámetros y pierde hasta un 24 % de energía con 0,5. Con 0 y 1 coincide con Filament.

## Fase 6 — Sistemas core reutilizables

### Ticket 6.1 — Core Node Graph: modelo
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.8 | Spec: §3 (R3.13)
- Alcance: grafo, nodos, pines tipados, conexiones y serialización.
- Archivos principales: `RealityCore/NodeGraph`
- Aceptación: rechaza tipos incompatibles y ciclos prohibidos; round-trip.

### Ticket 6.2 — Core Node Graph: evaluación y compilación
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 6.1 | Spec: §3 (R3.13)
- Alcance: orden topológico, registro de nodos y backends de ejecución o generación.
- Archivos principales: `RealityCore/NodeGraph`
- Aceptación: un grafo de prueba se evalúa y genera salida determinista.

### Ticket 6.3 — Cálculo de curvas
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 1.3 | Spec: §3 (R3.15)
- Alcance: Bezier, Hermite, Catmull-Rom, splines, longitud de arco y muestreo.
- Archivos principales: `RealityCore/Curves`
- Aceptación: comparación numérica con valores analíticos.

### Ticket 6.4 — Curvas de parámetros
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 6.3, 1.8 | Spec: §3 (R3.14)
- Alcance: pistas float, vector y gradiente serializables, con LUT para GPU.
- Archivos principales: `RealityCore/CurveParams`
- Aceptación: evaluación CPU y LUT coinciden dentro de tolerancia.

### Ticket 6.5 — Tweening
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 6.3 | Spec: §3 (R3.16)
- Alcance: easings, secuencias, paralelos y callbacks.
- Archivos principales: `RealityCore/Tween`
- Aceptación: valores finales exactos; callbacks una sola vez.

### Ticket 6.6 — Gizmos y debug draw
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 5.6, 1.3 | Spec: §3 (R3.17)
- Alcance: interfaz en Core y pase de líneas, arcos, cajas, esferas y flechas.
- Archivos principales: `RealityCore/DebugDraw, RealityRenderer/Gizmos`
- Aceptación: todas las primitivas visibles con grosor estable.

### Ticket 6.7 — Outline de selección
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 6.6 | Spec: §3, §6 (R3.18, R6.7)
- Alcance: stencil y Jump Flood con color y grosor por CVar.
- Archivos principales: `RealityRenderer/Outline`
- Aceptación: contorno estable a cualquier distancia, con y sin oclusión.

### Ticket 6.8 — Sprites y texto MSDF
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 5.6 | Spec: §6 (R6.17, R6.18)
- Alcance: Core_2D_Sprites_UI, Core_Fonts_UI, atlas MSDF cocinado y batching mínimo (sin framework de widgets).
- Archivos principales: `Shaders/Core_UI, RealityRenderer/UI`
- Aceptación: texto nítido de 8 a 200 px; sprites con alpha correctos.

### Ticket 6.8a — Dear ImGui: dibujo
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRHI, RealityRenderer
- Depende de: 6.8 | Spec: sin requisito propio (petición del autor)
- Alcance: Dear ImGui (MIT) para overlays, estadísticas, texto de depuración, la consola y el futuro editor. El renderer dibuja una copia de los datos de ImGui (`ImGuiProxy`) sin incluir ni enlazar la librería, y la plataforma da el portapapeles. No sustituye a los sprites ni al texto MSDF de 6.8.
- Archivos principales: `RealityRenderer/ImGui`, `Shaders/ImGui`
- Aceptación: color, recorte, alfa y cambios de textura correctos en tests de GPU; cero errores de Vulkan Validation Layers.

### Ticket 6.8b — Dear ImGui: sesión, estadísticas y entrada
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine, Apps
- Depende de: 6.8a | Spec: sin requisito propio (petición del autor)
- Alcance: contexto y entrada de ImGui en el Game Thread, texto de depuración, overlay de estadísticas y su integración en Sandbox. Se compila siempre; `sys.ImGui.Enabled` lo apaga por defecto en Shipping.
- Archivos principales: `RealityEngine/ImGui`, `RealityEngine/Stats`, `vcpkg.json`, `third_party/NOTICES.md`
- Aceptación: overlay visible e interactivo en Sandbox; cuando tiene el foco, la entrada no llega a la escena.

### Ticket 6.9 — Consola en runtime
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 6.6, 1.6, 6.8b | Spec: §1 (R1.23)
- Alcance: consola sobre Dear ImGui con historial, autocompletado y comandos sobre CVars.
- Archivos principales: `RealityEngine/Console`
- Aceptación: cambiar una CVar en ejecución tiene efecto inmediato.

### Ticket 6.10 — Escenas y prefabs
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 5.2, 1.8 | Spec: §3, §10 (R3.7, R3.8, R10.18, R10.19)
- Alcance: .rscene y .rprefab con referencias y overrides.
- Archivos principales: `RealityEngine/Serialization`
- Aceptación: guardar, cargar y comparar escena idéntica.

## Fase 7 — Render GPU-driven

### Ticket 7.1 — Escena en GPU y dibujo indirecto
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 5.6 | Spec: §5 (R5.6)
- Alcance: buffers persistentes de instancias y DrawIndexedIndirect.
- Archivos principales: `RealityRenderer/GpuScene`
- Aceptación: 10k instancias con un número constante de llamadas de CPU.

### Ticket 7.2 — Frustum culling y LOD en compute
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 7.1 | Spec: §5 (R5.6)
- Alcance: culling y selección de LOD en compute.
- Archivos principales: `Shaders/Culling`
- Aceptación: contadores coinciden con una referencia en CPU.

### Ticket 7.3 — HZB y oclusión en dos pasadas
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 7.2 | Spec: §5 (R5.8)
- Alcance: pirámide de profundidad y two-pass occlusion.
- Archivos principales: `Shaders/HZB`
- Aceptación: sin popping al girar; porcentaje ocluido visible.

### Ticket 7.4 — Jerarquía de meshlets en el cooker
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker
- Depende de: 4.2 | Spec: §5, §10 (R5.9, R10.24)
- Alcance: clusters, grupos, simplificación y errores en .rmesh.
- Archivos principales: `Tools/AssetCooker/Meshlet`
- Aceptación: sin grietas entre niveles en los modelos de prueba.

### Ticket 7.5 — Render de meshlets con LOD continuo
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 7.3, 7.4 | Spec: §5 (R5.7, R5.9)
- Alcance: culling por cluster, DrawMeshTasks y fallback compute+indirect.
- Archivos principales: `RealityRenderer/Meshlets`
- Aceptación: misma imagen en ambas rutas; error en pantalla por CVar.

### Ticket 7.6 — Forward+ para translúcidos
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 7.3 | Spec: §5, §6 (R5.5, R6.4)
- Alcance: clusters de luces y pase translúcido ordenado.
- Archivos principales: `RealityRenderer/ForwardPlus`
- Aceptación: 256 luces; translúcidos correctos frente a opacos.

**Presupuestos de rendimiento (objetivo del autor, 2026-12-23):** 100–120 fps estables en 4K nativo, sin reescaladores ni ray tracing, en GPU de clase RX 7900 XTX o RTX 4080. Todo ticket de render se mide contra `docs/architecture/performance.md`.

## Fase 8 — Materiales y shaders core

**Los materiales son assets** (decisión del autor, 2026-12-23): Master e Instance se tratan como cualquier otro asset, igual que en Unreal y Unity: fuente propio, `AssetId` y entrada en el manifiesto, carga y liberación por el sistema de assets, referencias desde mallas y escenas, y en el editor se crean, se buscan, se asignan, se editan, se guardan y se recargan.

**Orden (decisión del autor, 2026-12-23):** primero un PBR correcto y después las sombras; avanzar en features del motor y dejar los detalles de gestión de assets para el editor. Tras 8.2b se hace push y CI y se pasa a las sombras (ver el orden en la Fase 9). Después vienen 8.4 y 8.3 (el grafo, junto con el editor). Los tickets 8.5 a 8.11 se aplazan hasta después de la Fase 9.

### Ticket 8.1 — Jerarquía de materiales y registro de shaders
- Estado: Hecho | Agente: `reality-architect`, `graphics-shader-eng` | Módulo: RealityCore, RealityRenderer
- Depende de: 7.6, 6.2 | Spec: §6 (R6.1, R6.25)
- Alcance: contratos de Shader Base, Master, Instance y registro extensible. Cada Shader Base define la estructura de superficie que rellena un material, escrito a mano o generado por un grafo.
- Archivos principales: `RealityCore/Material`, `RealityRenderer/Material`, `docs/architecture/materials.md`
- Hecho: `Core_PBR` pasa por el registro. Dos shaders que solo registran los tests (`Shaders/Test/Flat`, con su propia base, y `Shaders/Test/Stripes`) se ven bien en todos los pases sin tocar el renderer. Las 14 capturas de Sandbox son idénticas a las de antes. Pendiente en 8.2: `Parent` y `Options` en `.rmat`.
- Aceptación: registrar un shader de prueba sin tocar el renderer; la imagen de `Core_PBR` no cambia.

### Ticket 8.2 — Material Master e Instance bindless
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 8.1 | Spec: §6 (R6.1, R6.2)
- Alcance: parámetros por instancia en buffers bindless y permutaciones: secciones `Parent` y `Options` de `.rmat`, en el lector, el cooker (`asset-cooker-qa-eng`) y el puente de escena (`engine-ecs-anim-eng`: el master se carga antes que sus instancias y se libera después). Materiales independientes, como en Unreal y Unity (decisión del autor, 2026-12-23): el cooker lee fuentes JSON de texto, `.rmaterial` para un Master escrito desde cero (shader del registro, modo, parámetros, texturas y opciones) y `.rmatinst` para una Instance (padre y valores que sustituye), sin depender de un glTF u OBJ. Incluye cambiar parámetros en ejecución desde el juego (lo necesita 8.8).
- Archivos principales: `RealityRenderer/Material`
- Hecho: las instancias comparten el master y solo tienen su bloque de parámetros; `RenderAssets` ordena la carga y la liberación, y `engine::MaterialParameters` cambia parámetros en ejecución. Sandbox tiene cuatro bolas con `Materials/Paint.rmaterial` y tres `.rmatinst`, y los comandos `material.set` y `material.reset`. No hay instancias creadas en ejecución ni cambio de texturas en ejecución.
- Aceptación: 1000 instancias sin pipelines adicionales. Un material y una instancia creados solo con archivos de texto se cocinan y se ven en Sandbox.

### Ticket 8.2b — Importar un modelo como assets propios
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker
- Depende de: 8.2 | Spec: §10 (R10.22)
- Alcance: paso de importación de glTF/GLB (y OBJ), distinto del cocinado, que escribe junto al modelo sus fuentes editables, `<modelo>/Materials/*.rmaterial` y `<modelo>/Textures/*`, y `<fichero>.rimport` con el material de cada hueco de la malla. El cocinado usa esos assets y la malla cocinada los referencia por `AssetId`. Reimportar actualiza la geometría sin sobrescribir lo que ya existe: los huecos nuevos crean material y los desaparecidos se avisan. Un hueco puede reasignarse a cualquier material. La lógica vive en el cooker para que la reutilicen la línea de comandos y el editor (E.17).
- Archivos principales: `Tools/AssetCooker/Import`
- Hecho: `AssetCooker --source <dir> --import <modelo>` (`ModelAssetImporter`, formato en `docs/formats/rimport.md`). Tests en `Tests/AssetCooker/ImportTest.cpp`: el cocinado tras importar da las mismas texturas byte a byte y los mismos materiales salvo las rutas; no comparado en GPU. Linux y macOS pendientes de CI.
- Aceptación: importar un GLB con texturas embebidas deja materiales y texturas organizados y la malla se ve igual; editar un material y reimportar conserva la edición; reasignar un hueco se refleja al cocinar.

El Ticket 8.3 (Material Graph sobre los shaders base) se divide en 8.3a a 8.3e. Un grafo es un master, y sus variantes son instancias. Como en Unity Shader Graph, el grafo no escribe shaders completos: solo genera la función de superficie (color base, normal, rugosidad, metálico, oclusión, emisivo, opacidad) que se compila dentro del shader base elegido. Vértices, pases, G-Buffer e iluminación son del shader base y el grafo no puede cambiarlos. Diseño, nodos de cada lote y cambios en headers existentes en `docs/architecture/material-graph.md`. Los headers nuevos de 8.3a a 8.3d, E.20a a E.20d, E.21a y E.21b están escritos, sin compilar; quien los implementa los añade a CMake.

### Ticket 8.3a — Formato y compilador del Material Graph
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `asset-cooker-qa-eng` | Módulo: RealityCore, RealityAssetMeta
- Depende de: 8.2, 6.2, E.19a | Spec: §3, §6, §10 (R3.13, R6.1, R10.22)
- Alcance: metadatos de propiedades y pines, grupos y comentarios junto a `core::NodeGraph`; `.rmatgraph` de texto; biblioteca con los nodos del lote 1; `ICodeLanguage` de HLSL; generador de la función de superficie y `MaterialGraphEdits`. Sin DXC, para que el editor también lo use.
- Archivos principales: `RealityCore/NodeGraph`, `RealityAssetMeta/MaterialGraph`, `docs/formats/rmatgraph.md`
- Hecho: compilador, `.rmatgraph`, nodos del lote 1 y `MaterialGraphEdits`, con tests en `Tests/RealityAssetMeta/MaterialGraphTest.cpp`. El HLSL de un grafo de prueba compila con DXC y pasa `spirv-val` en sus tres puntos de entrada (comprobado a mano; el test de todos los nodos es de 8.3b1). Linux y macOS pendientes de CI.
- Aceptación: sin GPU: el mismo grafo da el mismo texto, también con los nodos movidos o agrupados; la ida y vuelta conserva el grafo; una salida que falta o repetida, un nombre desconocido o una textura sin conectar dan un error con el id de su nodo; un ciclo, un tipo incompatible o un archivo dañado se rechazan al leer; todos los nodos tienen emisor y metadatos.

### Ticket 8.3b1 — Cocinar un Material Graph
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `asset-cooker-qa-eng` | Módulo: AssetCooker, RealityCore, RealityAssetMeta
- Depende de: 8.3a, E.26d | Spec: §6, §10 (R6.1, R10.22)
- Alcance: el cooker compila con DXC la función generada dentro de su shader base y escribe el SPIR-V y su descripción dentro del `.rmat` (secciones 7 a 10); caché de shaders, `--compile-graph` para la previsualización, errores de DXC con su nodo, e instancias (`.rmatinst`) de un grafo.
- Archivos principales: `Tools/AssetCooker/Material`, `Tools/AssetCooker/Cook`, `RealityCore/Formats`, `RealityCore/Material`
- Aceptación: todos los nodos compilan sin avisos y pasan `spirv-val`; un error de DXC da su nodo; con caché y sin ella, los mismos bytes; el segundo cocinado no ejecuta DXC, y cambiar un include sí; un `.rmat` con cualquier sección dañada se rechaza; los `.rmat` de Sandbox no cambian. Se anota lo que tarda un grafo pequeño.
- Hecho: en Windows. `--compile-graph` de un grafo pequeño (cooker de Debug): 0,8 s sin caché y 0,1 s con ella, así que no hace falta un proceso abierto. Tests en `Tests/AssetCooker/MaterialGraphCookTest.cpp`. Los nodos del lote 1 van en un solo grafo. Linux y macOS pendientes de CI.

### Ticket 8.3b2 — Shaders generados en ejecución
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `graphics-shader-eng` | Módulo: RealityRenderCore, RealityRenderer, RealityEngine
- Depende de: 8.3b1, E.19b | Spec: §5, §6 (R5.13, R6.1)
- Alcance: `GeneratedShaderSource`; el renderer lee el shader del `.rmat` con el registro congelado, y al recargarlo dibuja el anterior hasta que los pipelines del nuevo están. Un `.rmatgraph` de ejemplo en `Projects/Sandbox`.
- Archivos principales: `RealityRenderCore/Shaders`, `RealityRenderer/Material`, `RealityEngine/Application`
- Aceptación: con GPU y sin errores de validación: un grafo equivalente a `Core_PBR` da su misma imagen, también Masked, en sombras y RT; sustituirlo por otro se ve sin reiniciar y ningún frame enseña el material de respaldo; las imágenes de referencia no cambian; el runtime no enlaza DXC.
- Hecho: en Windows. Tests en `MaterialGraphGpuTest.cpp` (opaco, Masked y Blend, con mapas de sombra y con rayos; sustitución en caliente con `banned == 0`), `MaterialLibraryTest.cpp`, `MaterialProgramsTest.cpp` y `GeneratedShaderSourceTest.cpp`. Editor, Player y un juego exportado en Shipping dibujan el mismo grafo sin errores de validación (en Shipping no hay capas). Ejemplo: `Projects/Sandbox/Assets/Materials/Tiles.rmatgraph`, que ninguna escena usa. Linux y macOS pendientes de CI.

### Ticket 8.3c — Shaders generados en el juego exportado
- Estado: Hecho | Agente: `asset-cooker-qa-eng` (cooker y exportación), `graphics-shader-eng` (precarga) | Módulo: AssetCooker, RealityEngine, RealityRenderer
- Depende de: 8.3b2, E.28a | Spec: §5, §10 (R5.12, R10.22)
- Alcance: los programas de los grafos en `Pipelines.rpipelines`, `GeneratedShaderLoader`, su precarga al arrancar y la exportación.
- Archivos principales: `Tools/AssetCooker/Project`, `RealityEngine/RenderBridge`
- Aceptación: un juego exportado en Shipping con un material de grafo se ve como en el editor, sin fuentes `.rmatgraph` ni HLSL en su carpeta y con `banned == 0`.
- Hecho: en Windows. La lista de programas y la exportación ya valían (8.3b1, E.28a); faltaban `GeneratedShaderLoader` y la precarga, que también usa el editor. Comprobado a mano con una copia de Sandbox y `Tiles` en la malla Knot: el Player exportado en Shipping lo dibuja como el editor, sin `.rmatgraph` ni HLSL; con la caché vacía compila 164 pipelines al arrancar y ninguno después (`0 in a frame`). Tests en `Tests/RealityEngine/GeneratedShaderLoaderTest.cpp` y `MaterialProgramsTest.cpp`. Linux y macOS pendientes de CI.

### Ticket 8.3d — Biblioteca completa de nodos de material
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: RealityAssetMeta
- Depende de: 8.3b1, 6.4, E.20d | Spec: §3, §6 (R3.14, R6.1)
- Alcance: los nodos del lote 2 de `docs/architecture/material-graph.md`, con curvas y gradientes.
- Archivos principales: `RealityAssetMeta/MaterialGraph`
- Hecho: en Windows. Los nodos del lote 2 completos; curvas y gradientes horneados en el shader con hasta 64 texels. Arreglado de paso: un `.rmatgraph` con una constante como 0.1 no se podía volver a leer, y deshacer la primera edición de una curva dejaba el nodo distinto. Tests en `MaterialGraphTest.cpp`, `MaterialGraphCookTest.cpp`, `MaterialGraphEditorTest.cpp` y `MaterialGraphGpuTest.cpp` (curva, gradiente y casos límite contra la CPU). Player y exportación no se han probado aparte. Linux y macOS pendientes de CI.
- Aceptación: todas las variantes compilan con DXC sin avisos; las divisiones, potencias, normalizaciones y logaritmos no dan NaN en sus casos límite; el valor de una curva en el shader coincide con `CurveLut::Sample`; cada nodo tiene categoría, ayuda y límites.

### Ticket 8.3e — Liberar programas generados
- Estado: Pendiente | Agente: `reality-architect` (cambios de headers), `graphics-shader-eng`, `rhi-render-core-eng` | Módulo: RealityRenderer, RealityRenderCore
- Depende de: 8.3b2, E.21a | Spec: §5, §6 (R5.13, R6.1)
- Alcance: destruir el shader y los pipelines de un programa generado que ya no usa ningún master, y reutilizar su número.
- Archivos principales: `RealityRenderer/Material`, `RealityRenderCore/Shaders`
- Aceptación: 200 cambios de código seguidos no aumentan el número de programas ni de pipelines; sin errores de validación; la imagen no cambia.

### Ticket 8.4 — Modos de transparencia
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 8.2 | Spec: §6 (R6.3, R6.4, R6.5, R6.6)
- Alcance: Opaque, Blend, Masked y Dithered Alpha. Dithered se dibuja en el G-Buffer como Masked: descarta según el alfa contra un ruido estable por píxel (Jimenez, «Next Generation Post Processing in Call of Duty: Advanced Warfare», SIGGRAPH 2014) que rota en cada frame solo si hay un resolve temporal (TAA o upscaler). Sin él el patrón queda fijo. El prepass, las sombras, el outline y los vectores de movimiento descartan los mismos píxeles. No hay Alpha-to-Coverage ni ruta MSAA.
- Archivos principales: `Shaders/Material`
- Aceptación: escena de prueba con los cuatro modos; en Dithered la fracción de píxeles dibujados sigue al alfa, y prepass y G-Buffer coinciden sin agujeros ni píxeles sueltos.

### Ticket 8.5 — POM y Silhouette POM
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 8.2 | Spec: §6 (R6.8, R6.9)
- Alcance: parallax con autosombra y recorte de silueta, toggleables.
- Archivos principales: `Shaders/Material/Parallax`
- Aceptación: sin escalones visibles en ángulos rasantes con calidad Epic.

### Ticket 8.6 — Humedad y flujos de agua
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 8.2 | Spec: §6 (R6.10, R6.11)
- Alcance: capa global por porosidad y escurrimiento según normal de mundo y oclusión.
- Archivos principales: `Shaders/Material/Wetness`
- Aceptación: el flujo sigue la gravedad en una esfera; parámetro global lo controla.

### Ticket 8.7 — Core_MultiLayer_PBR
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 8.2 | Spec: §6 (R6.13)
- Alcance: capas con conservación de energía estilo Substrate.
- Archivos principales: `Shaders/Core_MultiLayer_PBR`
- Aceptación: furnace test sin ganancia de energía.

### Ticket 8.8 — Core_PBR_Toon
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 8.2, 6.7 | Spec: §6 (R6.14, R6.7)
- Alcance: rampas de cel-shading y outline por material.
- Archivos principales: `Shaders/Core_PBR_Toon`
- Aceptación: rampa y grosor editables en ejecución.

### Ticket 8.9 — Core_Skin
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 8.2 | Spec: §6 (R6.19)
- Alcance: SSS separable o Burley opcional.
- Archivos principales: `Shaders/Core_Skin`
- Aceptación: comparación con SSS activado y desactivado.

### Ticket 8.10 — Core_Eyes
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 8.2 | Spec: §6 (R6.20)
- Alcance: refracción de córnea y parallax de iris.
- Archivos principales: `Shaders/Core_Eyes`
- Aceptación: iris coherente al orbitar la cámara.

### Ticket 8.11 — Core_Hair
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 8.4 | Spec: §6 (R6.22, R6.5)
- Alcance: BSDF anisotrópica de Filament o Marschner y Dithered Alpha.
- Archivos principales: `Shaders/Core_Hair`
- Aceptación: brillos anisotrópicos estables en movimiento.

## Fase 9 — Luces, sombras, cámaras, sondas y decals

**Orden (decisión del autor, 2026-12-23):** primero las cascadas del Sol con PCSS (9.4 y 9.6), después las luces point y spot y sus sombras (9.1 y 9.5) y, por último, las sombras por ray tracing (10.1, 10.2, 12.1 y 10.3). Luego el resto de la fase. El 9.10 depende del 8.6, así que se hace después de él.

**Calidad de sombras (exigencia del autor, 2026-12-23):** son un elemento clave del motor: estables, óptimas, físicamente correctas y con calidad visual AAA. Vale para 9.4, 9.5 y 9.6. No habrá sombras de contacto en espacio de pantalla (decisión del autor): el detalle donde los objetos se apoyan lo resuelven los propios mapas de sombra.
- **Estables:** ningún borde parpadea ni repta al mover o girar la cámara, sin depender de TAA. Cascadas de tamaño fijo (esfera envolvente) alineadas a la rejilla de texels, transición suave entre cascadas y patrones de filtrado que no cambian entre frames. Se comprueba con secuencias de cámara en tests de GPU.
- **Correctas:** sin acné, peter-panning ni fugas de luz (bias por pendiente y por normal en unidades de texel); la penumbra sale del tamaño de la fuente (diámetro angular del Sol, radio de la luz) y crece con la distancia al oclusor; se compara con una referencia por trazado de rayos en CPU.
- **Óptimas:** culling en GPU por cascada y por cara, caché de lo estático, y presupuesto de GPU medido y publicado en cada ticket a 1080p.
- **Visibles:** vistas de depuración (cascadas, texels, penumbra) y una escena de Sandbox pensada para revisar sombras a corta, media y larga distancia.

### Ticket 9.1 — Luces point y spot
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 7.6 | Spec: §7 (R7.3, R7.6, R7.1, R7.7)
- Alcance: componentes con lumen/candela, atenuación de Filament, presets y CastShadows.
- Archivos principales: `RealityEngine/Light, Shaders/Lighting`
- Hecho: `PointLightComponent` y `SpotLightComponent` (lumen o candela como en Filament, radio de fuente, `CastShadows`), `LightPresets`, reflexión y escena, y extracción a `PunctualLightProxy`, que ya lleva lo que necesita 9.5. En GPU, la iluminancia medida en una pared difiere de la analítica menos de un 0,1 %. Los shaders no cambian. Aún sin sombras (9.5). Linux y macOS, en la CI de la fase.
- Aceptación: iluminancia medida coincide con el cálculo analítico.

### Ticket 9.2 — Luz rectangular LTC
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 9.1, 9.5 | Spec: §7 (R7.5, R7.7)
- Alcance: sombras de la luz rectangular sobre el sistema del 9.5; RectangleLightComponent con LUTs LTC.
- Archivos principales: `Shaders/Lighting/LTC`
- Aceptación: comparación con integración de referencia.

### Ticket 9.3 — Cookies en todos los tipos de luz
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 9.2 | Spec: §7 (R7.2)
- Alcance: cookies 2D y cúbicas por bindless.
- Archivos principales: `Shaders/Lighting/Cookie`
- Aceptación: una cookie visible por cada tipo de luz.

### Ticket 9.4 — CSM direccional
- Estado: Hecho | Agente: `reality-architect`, `graphics-shader-eng`, `engine-ecs-anim-eng` (extracción) | Módulo: RealityRenderer, RealityEngine
- Depende de: 7.2 | Spec: §7 (R7.8, R7.7, R7.10)
- Alcance: hasta 4 cascadas, resoluciones 1024 a 8192, estabilización, caché de lo estático, hard shadows, vistas de depuración y CVars. Proyectan Opaque y Masked; Blend recibe sombra y no la proyecta.
- Archivos principales: `RealityRenderer/Shadows`, `docs/architecture/shadows.md`
- Hecho: los seis pasos del documento, con resultados y tiempos publicados en él. Verificado en Windows; Linux y macOS, en la CI de la fase. Quedan para 9.6 la penumbra y la secuencia con la luz en movimiento.
- Aceptación: sin shimmering al mover o girar la cámara, con los tests de estabilidad del documento y su control negativo; sin acné, peter-panning ni fugas; visualización de cascadas; tiempos de GPU a 1080p publicados.

### Ticket 9.5 — Sombras de point y spot
- Estado: Hecho | Agente: `reality-architect` (contratos), `rhi-render-core-eng` (límite por asignación), `graphics-shader-eng` | Módulo: RealityRenderer, RealityRHI
- Depende de: 9.1, 9.6 | Spec: §7 (R7.7, R7.8, R7.10, R7.11, R7.12)
- Alcance: atlas de sombras (spot, una vista; point, seis caras), resolución por tamaño en pantalla, presupuesto de luces y de caras sin saltos, caché según Movilidad, culling en GPU por cara, los filtros de 9.6 con la penumbra del radio de la fuente, vistas de depuración y escena de Sandbox. Incluye corregir el error de validación de las cascadas de 8192.
- Archivos principales: `RealityRenderer/Shadows`, `Shaders/Shadows`, `docs/architecture/shadows.md`, `Config/Scalability.ini`
- Hecho: los siete pasos del documento, con resultados, tiempos, límites y cambios de contrato publicados en él; distancia máxima de la luz y de su sombra, por luz y con fundido; y prioridad para las luces cuyo volumen toca la vista. Verificado en Windows; Linux y macOS, en la CI de la fase. Falta medir en una GPU de gama media: por estimación, High no cumpliría allí los objetivos de tiempo.
- Aceptación: las luces estáticas no redibujan cada frame (0 caras en 300 frames); tests de estabilidad y de referencia del documento, con sus controles negativos; sin costuras entre caras; sin errores de validación con cualquier CVar; tiempos de GPU a 1080p publicados.

### Ticket 9.5b — Escenario de referencia y medición de rendimiento
- Estado: Hecho | Agente: `graphics-shader-eng`, `asset-cooker-qa-eng` | Módulo: Apps, RealityRenderer
- Depende de: 9.5 | Spec: §5
- Alcance: escena densa de juego (geometría, vegetación simple, muchas luces con sombra, objetos en movimiento), recorrido de cámara repetible y medición automática en Shipping a 4K con media y percentil 99 por bloque. Primera optimización de lo que supere su presupuesto, empezando por PCSS.
- Archivos principales: `Apps/Sandbox`, `docs/architecture/performance.md`
- Hecho: pueblo de referencia, recorrido y `--target Benchmark`, que mide de tarde, con el Sol a 5° y de noche. Frame medio en 4K: de 15,9 a 5,8 ms de tarde, de 17,9 a 10,5 con el Sol a 5° y de 15,9 a 11,5 de noche. No cumplen su presupuesto las sombras del Sol, las de luces locales ni el Render Thread, y las transparencias solo en parte: causas y propuestas en el documento. Verificado en Windows; Linux y macOS, en la CI de la fase.
- Aceptación: un comando genera el informe; cada bloque existente cumple su presupuesto o queda documentado por qué no.

### Ticket 9.6 — Filtros PCF y PCSS
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 9.4 | Spec: §7 (R7.11, R7.12)
- Alcance: selector Hard/PCF/PCSS con parámetros por CVar, común a todas las luces. Contratos hechos en 9.4.
- Archivos principales: `Shaders/Shadows`, `docs/architecture/shadows.md`
- Hecho: PCSS por defecto, con capa lejana y mapa de techos, y PCF y Hard por `r.Shadows.Filter`. También la secuencia con la luz en movimiento y la copia parcial de 9.4. Resultados, tiempos, límites y cambios de contrato, en el documento. Verificado en Windows; Linux y macOS, en la CI de la fase. Falta medir en una GPU de gama media.
- Aceptación: sin acné ni peter-panning en la escena de prueba; penumbra dentro de las tolerancias del documento frente a la referencia en CPU; sin ruido ni parpadeo sin TAA; tiempos de GPU a 1080p publicados.

### Ticket 9.7 — Viewports, stacking y LayerMask
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 9.1, 6.10 | Spec: §1, §7 (R7.14, R7.15, R7.16, R1.10)
- Alcance: varias cámaras y ventanas, StackDepth y LayerMask.
- Archivos principales: `RealityEngine/Camera, RealityRenderer/View`
- Aceptación: dos ventanas y una cámara apilada con capas distintas.

### Ticket 9.8 — Reflection probes
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer, RealityEngine
- Depende de: 9.6, 5.7 | Spec: §7 (R7.17, R7.18)
- Alcance: componentes, captura, prefiltrado, esfera y caja con parallax correction.
- Archivos principales: `RealityRenderer/Probes`
- Aceptación: reflejo alineado con las paredes en una sala de prueba.

### Ticket 9.9 — Deferred decals y Core_PBR_DeferredDecal
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 9.6 | Spec: §6, §7 (R7.19, R6.16)
- Alcance: decals PBR clusterizados con orden y máscara de capas.
- Archivos principales: `Shaders/Core_PBR_DeferredDecal`
- Aceptación: 256 decals sin costuras ni artefactos de mip.

### Ticket 9.10 — Decals de agua
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 9.9, 8.6 | Spec: §6, §7 (R7.20, R6.10, R6.11)
- Alcance: humedad, flujo y splats por normal.
- Archivos principales: `Shaders/Core_PBR_DeferredDecal`
- Aceptación: charcos, flujo vertical y salpicaduras correctos.

## Fase 10 — Ray Tracing

### Ticket 10.1 — BLAS y TLAS
- Estado: Hecho | Agente: `reality-architect` (contratos), `rhi-render-core-eng` (RHI y RDG), `graphics-shader-eng` (`RayTracingScene`) | Módulo: RealityRHI, RealityRenderCore, RealityRenderer
- Depende de: 7.1, 2.5 | Spec: §5 (R5.10, R5.11)
- Alcance: construcción, compactación, actualización y detección de soporte. La TLAS como recurso del RDG. Una BLAS por malla con su LOD 0 y una TLAS por frame con los objetos de la escena. Desactivado por defecto (`r.RayTracing.Enabled`) hasta que lo use el 10.3.
- Archivos principales: `RealityRHI/RayTracing`, `RealityRenderCore/RDG`, `RealityRenderer/RayTracing`, `docs/architecture/raytracing.md`
- Hecho: BLAS por malla, compactadas, y TLAS por frame, con impactos comprobados por ray query en los tests. En el pueblo (5693 instancias, RX 7900 XTX, 4K, Shipping): 0,31–0,36 ms de GPU, unos 0,1 ms de Render Thread y 5 MiB. Sin soporte, la imagen es idéntica y no se crea nada. Límites: si la GPU se queda sin memoria dentro de `createAccelStruct`, NVRHI cae; y cada BLAS es una asignación de Vulkan. El resto, en el documento. Verificado en Windows; Linux y macOS, en la CI de la fase.
- Aceptación: TLAS de la escena de prueba; arranque sin RT sigue funcionando.

### Ticket 10.2 — Pipeline RT y acceso a materiales
- Estado: Hecho | Agente: `reality-architect` (contratos), `graphics-shader-eng` | Módulo: RealityRenderer, con un cambio pequeño en RealityCore y otro en RealityRHI
- Depende de: 10.1, 8.2 | Spec: §5 (R5.10, R5.11)
- Alcance: ray query en compute, geometría bindless, alpha test de los materiales Masked y fallback por CVar (`r.RayTracing.Enabled`).
- Archivos principales: `RealityRenderer/RayTracing`, `Shaders/RayTracing`, `docs/architecture/raytracing.md`
- Aceptación: vista de depuración de rayos primarios coincide con raster, con `r.Mesh.Lod 0` (los mismos triángulos) y con el LOD continuo; los huecos de un material Masked se ven en los dos; sin RT, la imagen es idéntica.
- Hecho: ray queries en compute y vistas de depuración 18 y 19. Verificado en Windows con los casos de ray tracing; la suite completa y la CI de Linux y macOS, al cerrar la fase.

### Ticket 10.3 — RT Shadows
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 10.2, 9.6, 12.1 | Spec: §7 (R7.9)
- Alcance: sombras trazadas con denoiser espacio-temporal.
- Archivos principales: `Shaders/RayTracing/Shadows`
- Aceptación: sin ruido ni ghosting según métrica de referencia; fallback a CSM.
- Hecho: sombra del Sol con un rayo por píxel, filtro con la forma de la penumbra sobre la superficie y acumulación limitada por los vecinos. Sin soporte, cascadas; las transparencias las siguen usando. En el pueblo (RX 7900 XTX, 4K, Shipping), 2,25–2,54 ms para el bloque del Sol. Límites en `docs/architecture/raytracing.md`. Verificado en Windows con los casos de esta sombra; la suite completa y la CI de Linux y macOS, al cerrar la fase.

## Fase 11 — Entorno, atmósfera y clima

### Ticket 11.1 — EnvironmentComponent y volúmenes
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 9.7 | Spec: §7, §8 (R8.1, R8.2, R7.16)
- Alcance: volumen global o BBox, mezcla y activación por Layer u objeto.
- Archivos principales: `RealityEngine/Environment`
- Aceptación: transición continua al cruzar el borde.

### Ticket 11.2 — Viento
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 11.1 | Spec: §8 (R8.3)
- Alcance: dirección, velocidad, ráfagas y flujos vectoriales subidos a GPU.
- Archivos principales: `RealityEngine/Wind`
- Aceptación: gizmo de viento y valores estables por frame.

### Ticket 11.3 — Tiempo y astronomía
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 11.1 | Spec: §7, §8 (R8.4, R8.5, R7.1)
- Alcance: hora, latitud, longitud, avance, Sol y Luna con lux físicos.
- Archivos principales: `RealityEngine/TimeOfDay`
- Aceptación: posición solar a menos de 1 grado de una efeméride de referencia.

### Ticket 11.4 — Cielo sólido, HDR y físico
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 11.3, 5.7 | Spec: §8 (R8.6, R8.7, R8.8)
- Alcance: selector de cielo y atmósfera multi-scattering (Hillaire).
- Archivos principales: `RealityRenderer/Sky`
- Aceptación: amanecer a noche sin banding; perspectiva aérea.

### Ticket 11.5 — Nubes 2D
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 11.4, 11.2 | Spec: §8 (R8.9)
- Alcance: capas de nubes movidas por el viento.
- Archivos principales: `Shaders/Sky/Clouds2D`
- Aceptación: sí/no y parámetros por CVar.

### Ticket 11.6 — Nubes volumétricas
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 11.5 | Spec: §8 (R8.10)
- Alcance: raymarching con reproyección y sombras de nube.
- Archivos principales: `Shaders/Sky/CloudsVolumetric`
- Aceptación: sin ghosting con cámara y viento en movimiento.

### Ticket 11.7 — Niebla exponencial de altura
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 11.4 | Spec: §8 (R8.15)
- Alcance: height fog integrada con el cielo y los translúcidos.
- Archivos principales: `Shaders/Fog`
- Aceptación: sí/no y parámetros; sin costura en el horizonte.

### Ticket 11.8 — Niebla volumétrica y god rays
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 11.7, 9.6 | Spec: §8 (R8.16)
- Alcance: froxels con sombras, luces locales y filtrado temporal.
- Archivos principales: `Shaders/Fog/Volumetric`
- Aceptación: haces correctos; sin flicker.

### Ticket 11.9 — Weather System y presets
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 11.6, 11.8 | Spec: §8 (R8.11)
- Alcance: presets que modifican cielo, nubes y viento con transiciones.
- Archivos principales: `RealityEngine/Weather`
- Aceptación: cambiar de preset interpola sin saltos.

### Ticket 11.10 — Lluvia
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 11.9, 9.10 | Spec: §8 (R8.12)
- Alcance: precipitación, mapa de cobertura superior y acumulación por humedad y decals.
- Archivos principales: `RealityRenderer/Weather`
- Aceptación: bajo techo no llueve ni se moja.

### Ticket 11.11 — Nieve
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 11.10 | Spec: §8 (R8.13)
- Alcance: precipitación y acumulación progresiva según normal y cobertura.
- Archivos principales: `RealityRenderer/Weather`
- Aceptación: acumula y se derrite según el preset.

### Ticket 11.12 — Relámpagos
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 11.9 | Spec: §8 (R8.14)
- Alcance: destellos atmosféricos y luz transitoria con sombras.
- Archivos principales: `RealityRenderer/Weather`
- Aceptación: destello ilumina escena, nubes y niebla.

## Fase 12 — Imagen: AA, exposición, color, post y salida

### Ticket 12.1 — Velocity buffer y jitter
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 7.5, 7.6 | Spec: §5, §8 (R5.16, R8.44)
- Alcance: vectores de movimiento por objeto, jitter y bias de mips.
- Archivos principales: `RealityRenderer/Velocity`
- Aceptación: vectores correctos con instancias y meshlets.
- Hecho: velocidad y profundidad anterior en el G-buffer (`r.Debug.View` 20), transformaciones anteriores por instancia y jitter de Halton (`r.TemporalJitter.Samples`, 0 por defecto). El bias de mips se hará con el TAA (12.3): sin escalado ni acumulación solo añadiría aliasing.

### Ticket 12.2 — FXAA y SMAA
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 12.1 | Spec: §5 (R5.14, R5.15)
- Alcance: ambos filtros con selector por CVar.
- Archivos principales: `Shaders/AA`
- Aceptación: comparación visual en patrón de prueba.

### Ticket 12.3 — TAA con variance clipping
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 12.2 | Spec: §5 (R5.16)
- Alcance: historia, variance clipping y rechazo por profundidad.
- Archivos principales: `Shaders/AA/TAA`
- Aceptación: sin ghosting en la secuencia de referencia; un material Dithered converge a una transparencia lisa con la cámara quieta y sin estelas al moverla.

### Ticket 12.4 — Exposición física y auto-exposición
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 5.6 | Spec: §7, §8 (R8.17, R7.13)
- Alcance: histograma en compute, activo por defecto, y modo manual.
- Archivos principales: `Shaders/Post/Exposure`
- Aceptación: adaptación suave; EV100 manual coincide con Filament.

### Ticket 12.5 — AgX y Neutral
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 12.4 | Spec: §8 (R8.18, R8.21)
- Alcance: AgX con Gentle, Normal y Punchy, y tonemapper Neutral.
- Archivos principales: `Shaders/Post/Tonemap`
- Aceptación: valores de una rampa coinciden con la referencia.

### Ticket 12.6 — ACES 2.0 y Filmic
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 12.5 | Spec: §8 (R8.19, R8.20)
- Alcance: implementación de ACES 2.0 y curva filmic.
- Archivos principales: `Shaders/Post/Tonemap`
- Aceptación: comparación con salida de referencia de ACES.

### Ticket 12.7 — LUT 3D y Color Correction
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 12.6, 6.4 | Spec: §8, §10 (R8.22, R8.23, R10.21, R10.37)
- Alcance: importar .cube y .dds, temperatura, tinte, saturación, contraste y LGG, animables con curvas de parámetros.
- Archivos principales: `Shaders/Post/ColorGrading, Tools/AssetCooker/Lut`
- Aceptación: LUT identidad no altera la imagen.

### Ticket 12.8 — Bloom, Lens Flares y Sun Shafts
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 12.4 | Spec: §8 (R8.38, R8.39, R8.40)
- Alcance: bloom multi-escala, flares con dirty lens y rayos crepusculares.
- Archivos principales: `Shaders/Post/Bloom`
- Aceptación: activación individual; sin parpadeo por píxeles brillantes.

### Ticket 12.9 — Vignette, aberración y film grain
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 12.5 | Spec: §8 (R8.41, R8.42, R8.47)
- Alcance: tres efectos físicos con parámetros.
- Archivos principales: `Shaders/Post/Lens`
- Aceptación: activación individual; grain en el espacio correcto.

### Ticket 12.10 — Motion blur de cámara y por objeto
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 12.1 | Spec: §8 (R8.43, R8.44)
- Alcance: tile max y reconstrucción según obturación.
- Archivos principales: `Shaders/Post/MotionBlur`
- Aceptación: activación independiente de ambos.

### Ticket 12.11 — DOF con bokeh y autofocus
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer, RealityEngine
- Depende de: 12.3, 9.7 | Spec: §7, §8 (R8.45, R8.46, R7.13)
- Alcance: DOF físico y enfoque por Tag, LayerMask o Transform.
- Archivos principales: `Shaders/Post/DOF`
- Aceptación: el foco sigue al objetivo con transición suave.

### Ticket 12.12 — HDR10 y VRR
- Estado: Pendiente | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 12.6 | Spec: §1, §8 (R1.12, R1.13, R8.18)
- Alcance: swapchain Rec.2020/PQ, tonemapping HDR, metadatos y modos de presentación VRR.
- Archivos principales: `RealityRHI/Swapchain`
- Aceptación: verificado en pantalla HDR y VRR (manual); fallback SDR limpio.

## Fase 13 — AO, reflexiones, refracciones y GI

### Ticket 13.1 — SSAO y HBAO
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 12.3 | Spec: §8 (R8.24, R8.25)
- Alcance: AO con selector y denoise.
- Archivos principales: `Shaders/AO`
- Aceptación: sin halos en la escena de prueba.

### Ticket 13.2 — GTAO
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 13.1 | Spec: §8 (R8.26)
- Alcance: GTAO con multi-bounce de Filament.
- Archivos principales: `Shaders/AO/GTAO`
- Aceptación: comparación con referencia trazada.

### Ticket 13.3 — RTAO
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 13.2, 10.3 | Spec: §8 (R8.27)
- Alcance: AO trazada con denoiser y fallback a GTAO.
- Archivos principales: `Shaders/AO/RTAO`
- Aceptación: sin ruido ni ghosting según métrica.

### Ticket 13.4 — SSR físicamente correcto
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 12.3, 9.8 | Spec: §8 (R8.29)
- Alcance: trazado sobre HZB, BRDF importance sampling y fallback a probes.
- Archivos principales: `Shaders/Reflections/SSR`
- Aceptación: coherente con probes en bordes; estable.

### Ticket 13.5 — Planar Reflections
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 13.4 | Spec: §8 (R8.28)
- Alcance: vista reflejada con plano de recorte y resolución configurable.
- Archivos principales: `RealityRenderer/PlanarReflection`
- Aceptación: reflejo correcto en suelo de prueba.

### Ticket 13.6 — RT Reflections
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 13.4, 10.3 | Spec: §8 (R8.30)
- Alcance: reflexiones trazadas con denoiser y fallback a SSR.
- Archivos principales: `Shaders/RayTracing/Reflections`
- Aceptación: sin ruido ni ghosting según métrica.

### Ticket 13.7 — Refracción raster y RT
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 13.6 | Spec: §8 (R8.31, R8.32)
- Alcance: refracción de translúcidos y RTRefractions.
- Archivos principales: `Shaders/Refraction`
- Aceptación: IOR correcto frente a referencia; fallback raster.

### Ticket 13.8 — Harness de calidad temporal
- Estado: Pendiente | Agente: `asset-cooker-qa-eng` | Módulo: Tests
- Depende de: 12.3 | Spec: §8 (R8.33)
- Alcance: secuencias deterministas, capturas de referencia y métricas de ruido y ghosting.
- Archivos principales: `Tests/ImageQuality`
- Aceptación: detecta una regresión inyectada a propósito.

### Ticket 13.9 — SSGI
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 13.8, 13.4 | Spec: §8 (R8.34, R8.33)
- Alcance: GI de pantalla con acumulación y denoiser.
- Archivos principales: `Shaders/GI/SSGI`
- Aceptación: pasa los umbrales del harness.

### Ticket 13.10 — Irradiance Volumes
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 13.8, 10.2 | Spec: §8 (R8.35, R8.33)
- Alcance: componente, bake offline en GPU, serialización y muestreo sin fugas.
- Archivos principales: `RealityRenderer/GI/IrradianceVolume`
- Aceptación: escena bakeada carga sin RT; sin fugas de luz.

### Ticket 13.11 — DDGI
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 13.10 | Spec: §8 (R8.36, R8.33)
- Alcance: probes dinámicas trazadas con visibilidad y relocalización.
- Archivos principales: `Shaders/GI/DDGI`
- Aceptación: converge tras mover una luz; pasa umbrales.

### Ticket 13.12 — RTGI
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 13.11 | Spec: §8 (R8.37, R8.33)
- Alcance: GI trazada con ReSTIR o equivalente y denoiser.
- Archivos principales: `Shaders/GI/RTGI`
- Aceptación: pasa umbrales en cámara estática y móvil.

## Fase 14 — Upscalers y latencia

### Ticket 14.1 — Interfaz de upscalers
- Estado: Pendiente | Agente: `reality-architect` | Módulo: RealityRHI
- Depende de: 12.3 | Spec: §5 (R5.17, R5.18, R5.19, R5.20)
- Alcance: contrato común, entradas requeridas, resolución dinámica y capacidades.
- Archivos principales: `RealityRHI/Upscaling`
- Aceptación: implementación nula funciona a escala 100 % y 67 %.

### Ticket 14.2 — FSR SDK 2.4 upscaling
- Estado: Pendiente | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 14.1 | Spec: §5 (R5.17)
- Alcance: FSR 4.1.2 y FSR 3.1.6 analítico como respaldo.
- Archivos principales: `RealityRHI/Upscaling/Fsr, third_party`
- Aceptación: ambos verificados en la GPU AMD local.

### Ticket 14.3 — FSR Frame Generation
- Estado: Pendiente | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 14.2, 12.12 | Spec: §5 (R5.19)
- Alcance: generación de frames, UI separada y frame pacing.
- Archivos principales: `RealityRHI/Upscaling/Fsr`
- Aceptación: pacing estable medido; UI sin artefactos.

### Ticket 14.4 — DLSS Super Resolution
- Estado: Pendiente | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 14.1 | Spec: §5 (R5.18)
- Alcance: integración por SDK oficial de NVIDIA sobre Vulkan.
- Archivos principales: `RealityRHI/Upscaling/Dlss`
- Aceptación: Bloqueado por hardware: verificar en GPU NVIDIA; en AMD queda desactivado sin error.

### Ticket 14.5 — DLSS Frame Generation y Ray Reconstruction
- Estado: Pendiente | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 14.4, 13.12 | Spec: §5 (R5.19, R5.20)
- Alcance: integración y sustitución del denoiser propio cuando esté activo.
- Archivos principales: `RealityRHI/Upscaling/Dlss`
- Aceptación: Bloqueado por hardware: verificar en GPU NVIDIA; denoiser propio como respaldo.

### Ticket 14.6 — AMD Anti-Lag
- Estado: Pendiente | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 14.3 | Spec: §5 (R5.22)
- Alcance: VK_AMD_anti_lag y medición de latencia.
- Archivos principales: `RealityRHI/Latency`
- Aceptación: marcadores visibles y mejora medida en GPU local.

### Ticket 14.7 — NVIDIA Reflex
- Estado: Pendiente | Agente: `rhi-render-core-eng` | Módulo: RealityRHI
- Depende de: 14.6 | Spec: §5 (R5.21)
- Alcance: VK_NV_low_latency2 con marcadores de frame.
- Archivos principales: `RealityRHI/Latency`
- Aceptación: Bloqueado por hardware: verificar en GPU NVIDIA.

## Fase 15 — Física

### Ticket 15.1 — Mundo Jolt e interfaz
- Estado: Pendiente | Agente: `physics-ai-audio-eng` | Módulo: RealityPhysics
- Depende de: 1.4, 1.3 | Spec: §2, §10 (R10.1, R2.9)
- Alcance: inicialización multihilo en doble precisión, cuerpos, formas, capas y consultas.
- Archivos principales: `RealityPhysics/World`
- Aceptación: tests de caída, raycast y determinismo.

### Ticket 15.2 — Hilo de físicas dedicado
- Estado: Pendiente | Agente: `physics-ai-audio-eng` | Módulo: RealityPhysics
- Depende de: 15.1 | Spec: §3, §10 (R3.3, R10.1)
- Alcance: paso fijo, buffers de estado y barreras.
- Archivos principales: `RealityPhysics/Thread`
- Aceptación: paso estable con frame rate variable; sin carreras.

### Ticket 15.3 — Puente Physics-ECS
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 15.2, 5.2 | Spec: §3, §10 (R10.2, R3.3)
- Alcance: componentes, sincronización en barreras, interpolación y debug draw.
- Archivos principales: `RealityEngine/Physics`
- Aceptación: movimiento suave a 30 y 240 Hz; mobility respetada.

## Fase 16 — Animación

### Ticket 16.1 — Formatos .rskel y .ranim
- Estado: Pendiente | Agente: `reality-architect` | Módulo: RealityCore
- Depende de: 4.1 | Spec: §10 (R10.25, R10.26)
- Alcance: headers de esqueleto, sockets, colisionadores, curvas y eventos.
- Archivos principales: `RealityCore/Formats`
- Aceptación: static_assert y documentación.

### Ticket 16.2 — Importación de esqueletos, animaciones y FBX
- Estado: Pendiente | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker
- Depende de: 16.1, 4.2 | Spec: §10 (R10.33, R10.25, R10.26)
- Alcance: FBX y GLB con skins, morphs y clips.
- Archivos principales: `Tools/AssetCooker/Animation`
- Aceptación: modelo de referencia cocinado sin deformaciones.

### Ticket 16.3 — Pose y muestreo de clips
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 16.2, 5.2, 6.4 | Spec: §10 (R10.12, R10.13)
- Alcance: muestreo, mezcla, curvas y notifies.
- Archivos principales: `RealityEngine/Animation`
- Aceptación: notifies disparados una vez, también en loops.

### Ticket 16.4 — GPU Skinning
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 16.3, 12.1 | Spec: §10 (R10.7)
- Alcance: skinning en compute con velocidad y actualización de BLAS.
- Archivos principales: `Shaders/Skinning`
- Aceptación: 100 personajes; motion vectors correctos.

### Ticket 16.5 — Morph Targets
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 16.4 | Spec: §10 (R10.8)
- Alcance: deltas dispersos en compute.
- Archivos principales: `Shaders/Skinning/Morph`
- Aceptación: pesos animables por curva.

### Ticket 16.6 — Skeleton Sockets
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 16.3 | Spec: §10 (R10.9)
- Alcance: anclar entidades a huesos.
- Archivos principales: `RealityEngine/Animation/Socket`
- Aceptación: el objeto anclado sigue sin retraso de un frame.

### Ticket 16.7 — Animation State Machine
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 16.3, 6.2 | Spec: §10 (R10.14)
- Alcance: estados, transiciones, parámetros, blend spaces, capas y aditivas.
- Archivos principales: `RealityEngine/Animation/Graph`
- Aceptación: locomoción de prueba con transiciones continuas.

### Ticket 16.8 — Keyframe Animation System
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 16.3, 6.4 | Spec: §10 (R10.15, R10.26)
- Alcance: crear pistas por API, guardar .ranim y reproducir.
- Archivos principales: `RealityEngine/Animation/Keyframe`
- Aceptación: round-trip de una animación creada por código.

### Ticket 16.9 — Colisionadores por hueso y ragdolls
- Estado: Pendiente | Agente: `physics-ai-audio-eng` | Módulo: RealityPhysics, RealityEngine
- Depende de: 16.7, 15.3 | Spec: §10 (R10.10, R10.11)
- Alcance: generación de cuerpos y constraints, activación y mezcla con animación.
- Archivos principales: `RealityPhysics/Ragdoll`
- Aceptación: ragdoll estable sin explosiones; recuperación a animación.

## Fase 17 — Scripting C#

### Ticket 17.1 — Host CoreCLR
- Estado: Pendiente | Agente: `scripting-csharp-eng` | Módulo: RealityScripting
- Depende de: 0.4, 1.1 | Spec: §1, §4 (R4.1, R1.3)
- Alcance: hostfxr con .NET 10 en las tres plataformas (requisito previo: instalar SDK 10).
- Archivos principales: `RealityScripting/Host, Managed`
- Aceptación: llama a un método C# en CI de los tres sistemas.

### Ticket 17.2 — Interop zero-allocation
- Estado: Pendiente | Agente: `scripting-csharp-eng` | Módulo: RealityScripting
- Depende de: 17.1 | Spec: §4 (R4.3, R4.7, R4.6)
- Alcance: tabla de punteros de función para log, CVars e input.
- Archivos principales: `RealityScripting/Interop`
- Aceptación: benchmark sin asignaciones administradas por frame.

### Ticket 17.3 — API de entidades, componentes y física
- Estado: Pendiente | Agente: `scripting-csharp-eng` | Módulo: RealityEngine, RealityScripting
- Depende de: 17.2, 15.3 | Spec: §3, §4 (R4.4, R4.5, R3.1)
- Alcance: puente en Engine y API C# con ciclo de vida de scripts.
- Archivos principales: `RealityEngine/Scripting, Managed/Reality.Api`
- Aceptación: un script mueve una entidad y lanza un raycast.

### Ticket 17.4 — Hot-reload
- Estado: Pendiente | Agente: `scripting-csharp-eng` | Módulo: RealityScripting
- Depende de: 17.3 | Spec: §4 (R4.2)
- Alcance: AssemblyLoadContext descargable con conservación de estado.
- Archivos principales: `RealityScripting/Reload`
- Aceptación: 10 recargas sin fugas del contexto.

### Ticket 17.5 — Nodos y formato .rscriptgraph
- Estado: Pendiente | Agente: `scripting-csharp-eng` | Módulo: RealityScripting
- Depende de: 17.3, 6.2 | Spec: §4, §10 (R4.8, R10.28)
- Alcance: catálogo de nodos, validación y serialización.
- Archivos principales: `RealityScripting/VisualGraph`
- Aceptación: grafo de prueba válido hace round-trip.

### Ticket 17.6 — Transpilador a C# con Roslyn
- Estado: Pendiente | Agente: `scripting-csharp-eng` | Módulo: RealityScripting
- Depende de: 17.5, 17.4 | Spec: §4 (R4.9, R4.11)
- Alcance: generar .cs legible, compilar y exportar.
- Archivos principales: `Managed/Reality.GraphCompiler`
- Aceptación: la salida es determinista y compila.

### Ticket 17.7 — Depuración de grafos
- Estado: Pendiente | Agente: `scripting-csharp-eng` | Módulo: RealityScripting
- Depende de: 17.6 | Spec: §4 (R4.10)
- Alcance: PDB, mapa nodo-línea y adjuntar depurador.
- Archivos principales: `Managed/Reality.GraphCompiler`
- Aceptación: un breakpoint en el .cs generado se detiene (manual).

## Fase 18 — IA y audio

### Ticket 18.1 — NavMesh con Recast multi-agente
- Estado: Pendiente | Agente: `physics-ai-audio-eng` | Módulo: RealityAI
- Depende de: 1.8, 1.4 | Spec: §10 (R10.3, R10.4)
- Alcance: generación por tiles para varios radios y alturas, .rnavmesh.
- Archivos principales: `RealityAI/NavMesh`
- Aceptación: dos tamaños de agente obtienen rutas distintas.

### Ticket 18.2 — Componentes de navegación
- Estado: Pendiente | Agente: `physics-ai-audio-eng` | Módulo: RealityAI, RealityEngine
- Depende de: 18.1, 15.3 | Spec: §10 (R10.5, R10.4)
- Alcance: DetourCrowd, agentes, obstáculos, offmesh links y debug draw.
- Archivos principales: `RealityEngine/Navigation`
- Aceptación: multitud llega sin atravesarse.

### Ticket 18.3 — AI State Machine por nodos
- Estado: Pendiente | Agente: `physics-ai-audio-eng` | Módulo: RealityAI
- Depende de: 18.2, 6.2 | Spec: §10 (R10.6)
- Alcance: estados, transiciones, blackboard y nodos de acción.
- Archivos principales: `RealityAI/StateMachine`
- Aceptación: patrullar, perseguir y volver en una escena.

### Ticket 18.4 — Motor de audio espacial 3D
- Estado: Pendiente | Agente: `physics-ai-audio-eng` | Módulo: RealityAudio
- Depende de: 1.4, 1.2 | Spec: §10 (R10.16)
- Alcance: mezclador, voces, streaming, atenuación, panorama y Doppler; .rsound cocinado.
- Archivos principales: `RealityAudio/Mixer, Tools/AssetCooker/Audio`
- Aceptación: sin cortes ni locks en el hilo de audio.

### Ticket 18.5 — Audio Cues por nodos
- Estado: Pendiente | Agente: `physics-ai-audio-eng` | Módulo: RealityAudio, RealityEngine
- Depende de: 18.4, 6.2 | Spec: §3, §10 (R10.17, R3.13)
- Alcance: nodos de selección, mezcla, envolventes y componente emisor.
- Archivos principales: `RealityAudio/Cue`
- Aceptación: cue aleatorio y en capas reproducible con semilla.

## Fase 19 — Partículas, terreno, agua y vegetación

### Ticket 19.1 — Grafo y simulación GPU de partículas
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 8.3b2, 6.4, 11.2 | Spec: §9, §10 (R9.1, R9.4, R10.23)
- Alcance: .rparticle, emisores, módulos y simulación en compute.
- Archivos principales: `RealityRenderer/Particles`
- Aceptación: 1M partículas; parámetros por curvas.

### Ticket 19.2 — Core_Particle
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 19.1, 11.8 | Spec: §6, §9 (R9.2, R9.3, R6.15)
- Alcance: iluminación, sombras, distorsión y soft particles.
- Archivos principales: `Shaders/Core_Particle`
- Aceptación: partículas reciben niebla y sombras.

### Ticket 19.3 — Terreno de malla en 64 bits
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer, RealityEngine
- Depende de: 7.5, 15.3 | Spec: §9 (R9.11, R9.12)
- Alcance: tiles, LOD sin grietas, culling, colisión y cooker de terreno.
- Archivos principales: `RealityRenderer/Terrain, Tools/AssetCooker/Terrain`
- Aceptación: 10x10 km sin temblor ni grietas.

### Ticket 19.4 — Core_Terrain y Terrain Blend
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 19.3, 8.2 | Spec: §6 (R6.23)
- Alcance: capas, pesos y mezcla de objetos con el terreno, toggleable.
- Archivos principales: `Shaders/Core_Terrain`
- Aceptación: una roca se funde sin costura dura.

### Ticket 19.5 — Océano espectral
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 12.3, 11.2 | Spec: §9 (R9.5, R9.10)
- Alcance: FFT oceánica, malla con LOD y volúmenes localizados.
- Archivos principales: `RealityRenderer/Water`
- Aceptación: sin tiling evidente; reacciona al viento.

### Ticket 19.6 — Core_Ocean: sombreado, espuma y cáusticas
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 19.5, 13.7 | Spec: §6, §8, §9 (R6.24, R9.7, R9.8, R8.32)
- Alcance: reflexión, refracción, absorción, espuma y cáusticas.
- Archivos principales: `Shaders/Core_Ocean`
- Aceptación: costa y fondo poco profundo correctos.

### Ticket 19.7 — Ríos e interacción
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer, RealityEngine
- Depende de: 19.6, 19.3, 15.3 | Spec: §9 (R9.6, R9.9)
- Alcance: splines con flujo direccional, ondas por objetos y flotación.
- Archivos principales: `RealityRenderer/Water`
- Aceptación: objeto flota río abajo y deja estela.

### Ticket 19.8 — Vegetación instanciada y Core_Vegetation
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 19.3, 9.6 | Spec: §6, §9 (R9.13, R6.21)
- Alcance: scatter, LODs, impostores, viento y grass SSS.
- Archivos principales: `Shaders/Core_Vegetation`
- Aceptación: 100k instancias; viento coherente con el entorno.

### Ticket 19.9 — Vegetación con meshlets
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: 19.8, 7.5 | Spec: §9 (R9.14)
- Alcance: ruta geométrica con cluster culling y viento.
- Archivos principales: `RealityRenderer/Vegetation`
- Aceptación: densidad alta sin popping.

### Ticket 19.10 — Vegetación voxel a distancia
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer, AssetCooker
- Depende de: 19.9 | Spec: §9 (R9.15)
- Alcance: voxelización en cooker y transición continua.
- Archivos principales: `RealityRenderer/Vegetation/Voxel`
- Aceptación: transición imperceptible en la secuencia de referencia.

## Fase 20 — Paquetes, datos y streaming

### Ticket 20.1 — Formato .pak
- Estado: Pendiente | Agente: `reality-architect` | Módulo: RealityCore
- Depende de: 4.1 | Spec: §2, §10 (R10.29, R10.30, R10.31, R2.6)
- Alcance: cabecera, índice, bloques comprimidos, bundles y cifrado autenticado. Solo contiene assets cocinados y su manifiesto; la cabecera dice la plataforma del perfil, para que Player rechace un paquete de otra.
- Archivos principales: `RealityCore/Pak`
- Aceptación: especificación revisada, con versionado y modelo de amenazas.

### Ticket 20.2 — Empaquetador .pak
- Estado: Pendiente | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker
- Depende de: 20.1, 4.2, E.26b | Spec: §10 (R10.29, R10.30, R10.31)
- Alcance: LZ4, Zstd, AES y bundles; clave fuera del repositorio. Empaqueta la salida de un perfil de despliegue; compresión, bundles y nombre de la clave son opciones que este ticket añade a `CookProfile` y a `Assets.rcook`.
- Archivos principales: `Tools/AssetCooker/Pak`
- Aceptación: salida reproducible y verificable; solo entra lo que está en `Assets.rmanifest`, así que un fuente o un metadato en la carpeta no llega al `.pak`.

### Ticket 20.3 — Lector y descifrador .pak
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore
- Depende de: 20.2, 4.5 | Spec: §2, §10 (R2.6, R10.29, R10.31)
- Alcance: montaje, lectura por bloques y descompresión en workers.
- Archivos principales: `RealityCore/Pak`
- Aceptación: round-trip; datos manipulados se rechazan.

### Ticket 20.4 — Tablas de datos .rdata
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityCore, AssetCooker
- Depende de: 20.3, 1.7 | Spec: §10 (R10.27)
- Alcance: esquema por reflexión, cooker y consulta.
- Archivos principales: `RealityCore/Data`
- Aceptación: cargar tabla y consultar por clave.

### Ticket 20.5 — Formatos restantes y proyecto completo
- Estado: Pendiente | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker
- Depende de: 20.2, E.26d, 16.2, 19.1, 17.5, 6.10 | Spec: §10 (R10.18, R10.19, R10.22, R10.23, R10.28)
- Alcance: cocinado de todos los assets a .pak, con los importadores que falten y sus ajustes de `.rmeta`, sobre la caché de E.26d.
- Archivos principales: `Tools/AssetCooker/Cook`
- Aceptación: un proyecto de prueba completo se ejecuta solo desde .pak.

### Ticket 20.6 — Streaming asíncrono de assets
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 20.3, 2.7 | Spec: §10 (R10.38)
- Alcance: prioridades, presupuestos de memoria, mips y LODs.
- Archivos principales: `RealityEngine/Streaming`
- Aceptación: sin bloqueos del Game Thread.

### Ticket 20.7 — World streaming
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 20.6, 19.3, 18.2 | Spec: §9, §10 (R10.38, R9.11)
- Alcance: celdas, carga y descarga con histéresis de entidades, física y navmesh.
- Archivos principales: `RealityEngine/WorldPartition`
- Aceptación: recorrido de 10 km sin tirones ni fugas.

## Fase 21 — Integración y cierre

### Ticket 21.1 — Perfiles de escalabilidad completos
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 14.6, 19.10 | Spec: §1 (R1.22)
- Alcance: asignar cada CVar de calidad a los cinco perfiles.
- Archivos principales: `Config/Scalability.ini`
- Aceptación: los cinco perfiles cargan y se diferencian en coste.

### Ticket 21.2 — Presupuestos de rendimiento y memoria
- Estado: Pendiente | Agente: `asset-cooker-qa-eng` | Módulo: Tests
- Depende de: 21.1, 20.7 | Spec: §5 (R5.1, R5.2)
- Alcance: benchmarks reproducibles, presupuestos por pase y contención de los mutex globales de `ThreadPool` (se dividen solo si la medida lo justifica).
- Archivos principales: `Tests/Performance`
- Aceptación: informe por perfil; regresión detectada en CI local.

### Ticket 21.3 — Paridad Linux y macOS
- Estado: Pendiente | Agente: `asset-cooker-qa-eng` | Módulo: Build
- Depende de: 21.2, 2.5 | Spec: §1, §5 (R1.5, R1.6, R1.8, R5.11)
- Alcance: ejecución con GPU y fallbacks de RT, mesh shaders y upscalers.
- Archivos principales: `docs/platforms.md`
- Aceptación: requiere hardware Linux y macOS; resultados documentados.

### Ticket 21.4 — Escena de demostración y auditoría de la spec
- Estado: Pendiente | Agente: `reality-architect` | Módulo: Proyecto
- Depende de: 21.3 | Spec: §1 (R1.14, R1.16, R1.17)
- Alcance: escena que ejercita cada sistema y revisión de requisitos, SRP y licencias.
- Archivos principales: `docs/audit.md`
- Aceptación: cada requisito con evidencia o ticket de seguimiento.

## Fase E — Editor

Avanza en paralelo a la Fase 7 y siguientes. El análisis, el layout que se reproduce y la lista de recursos están en `docs/roadmap/EDITOR_PROPOSAL.md`. El editor antiguo (`C:\dev\ReallityEngineC++`, del autor) se porta por piezas.

**Hitos:** H1 «Ver» (E.1 a E.6), H2 «Editar» (E.7 a E.13), H3 «Producir» (E.14 a E.18, con E.25a a E.25f y E.26a a E.26f) y H4 «Autoría» (E.19a a E.24, con E.30a a E.30c). E.27, E.29a a E.29f, E.28a y E.28b son el juego desplegado. Al cerrar H2 se revisa el ritmo y si conviene un agente dedicado.

**Orden recomendado tras E.17:** E.25a, E.25b, E.25c, E.25d, E.26f, E.27, E.15, E.25e, E.29a, E.29b, E.29c, E.29d, E.29e, E.28a, E.29f, E.18. E.25f puede hacerse en cualquier momento tras E.25b; E.28b espera a 20.3.

**Orden desde el 2026-12-25 (petición del autor: que el editor cubra todo lo que el motor ya hace, con editores de materiales, texturas y mallas y con previsualizaciones):**
1. Primer lote, con headers escritos: E.19a y E.19h; E.19b y E.19c; E.19d; E.19e; E.19f; E.19g. E.26f puede ir en paralelo.
2. Miniaturas y cobertura, con headers escritos: E.22a, E.23a, E.23b, E.30b, E.30c, E.30a. Los tres últimos no dependen entre sí ni de E.23a y E.23b.
3. Grafo, con headers escritos: 8.3a, 8.3b1, 8.3b2, E.20a, E.21a (aquí ya se crea un material con nodos de principio a fin); después E.20b, E.20d, 8.3d, E.21b, 8.3c, E.20c, 8.3e. E.20a puede ir en paralelo a 8.3b1 y 8.3b2.
4. Después: E.15, E.18, E.29f, E.22b (con 9.7) y E.24 (con 17.4).

**Convivencia con el renderer:** los tickets que tocan `RealityRenderer` o `Shaders/` (E.4, E.19c, E.22a, E.22b) se hacen entre tickets de renderer. Dos agentes no compilan en el mismo árbol: cada uno en su worktree.

**Regla de entrega, desde que E.11b esté `Hecho`:** todo ticket que añada o cambie un componente, un asset editable o una CVar entrega sus metadatos de editor (nombre, ayuda, categoría, unidad y límites). Si el inspector automático no basta, entrega también su personalización en `RealityEditor`. Un test sin GPU comprueba los metadatos y que editar, deshacer y rehacer restauran el valor.

### Ticket E.1 — Módulos del editor y docking
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: Build
- Depende de: 6.8b | Spec: §2 (R2.12)
- Alcance: `RealityEditorUI`, `RealityEditor` y `Apps/Editor` mínimos, reglas de capas con sus casos de prueba, `REALITY_BUILD_EDITOR` y feature `docking-experimental` de ImGui.
- Archivos principales: `cmake/RealityLayers.cmake, vcpkg.json, CMakeLists.txt, CMakePresets.json`
- Aceptación: compila en los tres sistemas; los headers de la Fase E pasan `verify_interface_header_sets`; Shipping no construye el editor; un include del editor desde el runtime hace fallar la comprobación de capas; Sandbox se ve igual.
- Nota: verificado solo en Windows; Linux y macOS quedan para la CI.

### Ticket E.2a — Cursor y escala de pantalla
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityCore, RealityRHI
- Depende de: 2.2 | Spec: §1 (R1.9, R1.11)
- Alcance: `core::ICursor` sobre los cursores estándar de GLFW y `Window::GetContentScale`.
- Archivos principales: `RealityCore/Input, RealityRHI/Platform`
- Aceptación: una forma que el sistema no tiene se muestra como flecha; la forma se conserva tras capturar y soltar el ratón; el modo headless la acepta sin efecto.

### Ticket E.2b — Tema, fuentes e iconos
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditorUI, RealityEditor, RealityEngine
- Depende de: E.1, E.2a | Spec: §3 (R3.19)
- Alcance: tokens y dos skins con los valores del editor antiguo, Roboto y Phosphor incrustadas, y personalización de estilo, fuentes, escala y cursor en `ImGuiSession`.
- Archivos principales: `RealityEditorUI/Theme, RealityEditorUI/Icons, RealityEngine/ImGui`
- Aceptación: cambiar skin y escala en caliente, sin fuentes borrosas; colores y medidas idénticos a los del editor antiguo (test); todos los iconos existen en la fuente (test); licencias en `NOTICES.md`; Sandbox conserva su aspecto.

### Ticket E.3a — Widgets: campos
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditorUI
- Depende de: E.2b | Spec: §3 (R3.19)
- Alcance: booleano, enteros, float y double, vectores, color, texto, lista y búsqueda. Cada campo admite «distintos» e informa del inicio, fin y cancelación de la edición.
- Archivos principales: `RealityEditorUI/Widgets`
- Aceptación: tests sin GPU de inicio, cambio, fin y cancelación de cada campo, y de pasar de un eje a otro con Tab; un texto de 100 KB no se trunca; dibujar un campo sin tocarlo no cambia ni un bit del valor; enteros de 64 bits exactos.

### Ticket E.3b — Widgets: contenedores, diálogos, avisos y galería
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditorUI
- Depende de: E.3a | Spec: §3 (R3.19)
- Alcance: botones, secciones, elementos de barra, menús, splitter, diálogos, avisos y galería.
- Archivos principales: `RealityEditorUI/Widgets, RealityEditorUI/Dialogs, RealityEditorUI/Toasts, RealityEditorUI/Gallery`
- Aceptación: un diálogo abierto desde el callback de otro funciona y cada callback se llama una vez (test); la galería muestra todos los widgets e iconos en ambos skins.

### Ticket E.4 — Imágenes externas en ImGui
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer, RealityEngine
- Depende de: 7.1, 6.8b | Spec: §3 (R3.19)
- Alcance: ids reservados para texturas del RDG y de assets, con dependencia de lectura declarada.
- Archivos principales: `RealityRenderer/ImGui, RealityEngine/ImGui`
- Aceptación: una textura del RDG se ve en una ventana de ImGui con el color correcto (test de píxeles); un id no registrado no se dibuja y se avisa una vez; sin errores de validación.

### Ticket E.5a — Aplicación, paneles y comandos
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditorUI, RealityEditor, Apps
- Depende de: E.3b | Spec: §3 (R3.19)
- Alcance: arranque, `PanelHost` con docking y la disposición por defecto del editor antiguo (zona central, columna derecha y panel inferior), menús, barra de estado, y registro de comandos y atajos.
- Archivos principales: `RealityEditorUI/Panels, RealityEditor/Application, Apps/Editor`
- Aceptación: la disposición por defecto coincide con el esquema de la propuesta (2.9); añadir un panel conserva la disposición guardada; los paneles no salen de la ventana; ningún atajo actúa mientras se escribe en un campo.

### Ticket E.5b — Viewport de escena
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.4, E.5a | Spec: §3 (R3.19)
- Alcance: escena como textura en la zona central, con pestañas y barras encima; cámara de edición (volar, orbitar, desplazar y zoom) y reparto de la entrada.
- Archivos principales: `RealityEditor/Viewport`
- Aceptación: abre una escena por línea de comandos y navega por ella; redimensionar no da errores de validación; escribir en un campo no mueve la cámara; `--screenshot` guarda una captura.
- Nota: la navegación con ratón y teclado no se ha probado a mano.

### Ticket E.5c — Logotipos, icono y splash
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, Apps
- Depende de: E.5b, 4.3 | Spec: §3 (R3.19)
- Alcance: gráficos de marca del editor antiguo cocinados a DDS, icono de la aplicación, «Acerca de» y splash de carga en la propia ventana del editor.
- Archivos principales: `Apps/Editor, RealityEditor/Application`
- Aceptación: logotipo en la barra de menús; el splash muestra el progreso real y pasa al editor sin parpadeo ni segunda ventana; el editor no enlaza `stb`.
- Nota: el splash va centrado dentro de la ventana normal (sin bordes y maximizar requiere cambios en RealityRHI); su progreso es por etapas (abrir escena y preparar la vista).

### Ticket E.6 — Consola y CVars acopladas
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.5b, 6.9 | Spec: §1 (R1.23)
- Alcance: vista de `Console` con filtros y autocompletado, y panel de CVars con búsqueda, categorías, capa activa y restablecer. El panel lee `CVarRegistry` directamente; E.9 lo pasa al modelo de propiedades común.
- Archivos principales: `RealityEditor/Console`
- Aceptación: cambiar una CVar se ve en el viewport; las de solo arranque aparecen bloqueadas y lo explican; la lógica de `Console` no se duplica. **Cierra H1** (con E.5c).
- Nota: el autocompletado es por prefijo (el de `engine::Console`), sin sugerencias de valores; los cambios del panel no se guardan (capa Runtime). Ratón y teclado sin probar a mano.

### Ticket E.7 — Metadatos de editor
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityCore, RealityEngine
- Depende de: 1.10, 5.3 | Spec: §3 (R3.6)
- Alcance: claves normalizadas (presentación, números, semántica y condiciones), rango opcional en CVars y anotación de los componentes existentes.
- Archivos principales: `RealityCore/Reflection, RealityCore/CVar, RealityEngine/Reflection`
- Aceptación: un test falla si falta un metadato obligatorio, hay una clave desconocida o el valor por defecto está fuera de rango; los archivos de escena no cambian.
- Nota: comprobado solo en Windows (MSVC); Linux y macOS pendientes del CI. Los metadatos no se serializan (tests de escena y prefab en verde). Ninguna CVar existente declara rango todavía.

### Ticket E.8 — Nombres de entidades y tags
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 6.10 | Spec: §3 (R3.8, R3.11)
- Alcance: `NameComponent` serializable y tabla de nombres de tags para herramientas.
- Archivos principales: `RealityEngine/Scene, RealityEngine/Transform`
- Aceptación: round trip de nombres en escena y prefab; las escenas anteriores cargan; un tag sin nombre conocido muestra su hash.
- Nota: `TagNames` solo está en memoria (`Read`/`Write` de texto); ninguna herramienta lo carga ni lo muestra todavía.

### Ticket E.9 — Modelo de propiedades
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.1, E.7 | Spec: §3 (R3.20)
- Alcance: `PropertyHandle`, orígenes de reflexión, transform y CVars, valores distintos y valor por defecto. Si E.6 ya está hecho, su panel de CVars pasa a este modelo.
- Archivos principales: `RealityEditor/Properties`
- Aceptación: tests sin GPU de lectura y escritura sobre varias entidades; ningún handle guarda punteros entre frames (test que recoloca el componente); el transform solo se escribe con `TransformHierarchy`.
- Nota: verificado solo en Windows. El panel de CVars lee y escribe con `CVarPropertySource`; capas y restablecer siguen en `CVarRegistry`. Ratón y teclado sin probar a mano.

### Ticket E.10 — Fragmentos de escena sin pérdida
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 6.10 | Spec: §3 (R3.7, R3.8)
- Alcance: capturar y restaurar un subárbol con los mismos ids o con ids nuevos, conservar los componentes no registrados y ordenar hermanos.
- Archivos principales: `RealityEngine/Serialization, RealityEngine/Transform`
- Aceptación: borrar y restaurar un subárbol deja la escena guardada idéntica; una escena con un componente desconocido se abre y guarda sin perderlo; duplicar corrige las referencias internas.
- Nota: verificado solo en Windows. Las órdenes `AddComponent` y `SetProperty` de componentes desconocidos se conservan en la raíz de la instancia sin aplicarse; `PrefabLinks::Unpack` las pierde. Una copia suelta de un miembro de prefab se coloca después de los miembros, no justo detrás del original.

### Ticket E.11a — Selección y undo
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.9, E.10 | Spec: §3 (R3.20)
- Alcance: selección con entidad activa, transacciones e historial por documento con límite de memoria por CVar.
- Archivos principales: `RealityEditor/Commands, RealityEditor/Selection`
- Aceptación: editar diez entidades se deshace de una vez; una edición cuyo campo deja de dibujarse se cierra sola; 1 000 operaciones aleatorias deshechas dejan la escena inicial (test).
- Nota: verificado solo en Windows. La aplicación aún no crea `SceneEditState` ni hay órdenes de menú para deshacer (`SceneEditCommands`, con la jerarquía y los inspectores). El historial guarda la selección que hay al cerrar la edición.

### Ticket E.11b — Inspectores
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.3a, E.5a, E.11a | Spec: §3 (R3.21)
- Alcance: `InspectorRegistry`, inspector automático, drawers por tipo o metadato, personalizaciones, y añadir y quitar componentes.
- Archivos principales: `RealityEditor/Inspector`
- Aceptación: todos los componentes registrados se editan sin código propio; un arrastre es un paso de undo; Escape restaura. Activa la regla de entrega: añadirla a `CLAUDE.md` (autorizado).
- Nota: verificado solo en Windows. Ratón y teclado sin probar a mano. Pendiente añadir la regla de entrega a `CLAUDE.md`. Un campo de asset solo muestra el id numérico hasta E.16. El inspector asigna memoria en cada frame (handles y lecturas de propiedades).

### Ticket E.12 — Jerarquía y picking
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.5b, E.8, E.11b | Spec: §3 (R3.10, R3.19)
- Alcance: árbol con búsqueda, selección múltiple, arrastrar para emparentar u ordenar, crear, duplicar, borrar y renombrar; picking en CPU y enfocar la selección.
- Archivos principales: `RealityEditor/Hierarchy, RealityEditor/Viewport`
- Aceptación: cada operación tiene undo; un clic selecciona el objeto más cercano y muestra su outline; 10 000 entidades sin dibujar las filas ocultas.
- Nota: verificado solo en Windows. Ratón y teclado (arrastrar, rectángulo, menús) sin probar a mano. El árbol se reconstruye y ordena en cada frame: sin medir con 10 000 entidades. La pestaña CVars pasa al panel inferior.

### Ticket E.13 — Documento de escena
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.12 | Spec: §3 (R3.8)
- Alcance: nueva, abrir, guardar y guardar como, aviso de cambios y copia de recuperación.
- Archivos principales: `RealityEditor/Documents`
- Aceptación: editar, guardar y reabrir conserva todo; un fallo al escribir no daña el archivo anterior; tras un cierre brusco se ofrece la copia de recuperación; deshacer hasta lo guardado quita la marca de modificado. **Cierra H2.**
- Nota: verificado solo en Windows. Diálogos, atajos, cierre de la ventana y oferta de recuperación sin probar a mano. Abrir y guardar como piden la ruta en un texto: no hay diálogo nativo de archivos.

### Ticket E.14 — Gizmo de transformación
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.12, 6.6 | Spec: §3 (R3.17)
- Alcance: mover, rotar y escalar, espacio local y mundial, pivotes, snapping y selección múltiple.
- Archivos principales: `RealityEditor/Gizmos`
- Aceptación: preciso a 100 km del origen; un arrastre es un paso de undo; Escape restaura; tests de la matemática sin GPU.
- Nota: verificado solo en Windows; ratón sin probar a mano (test con eventos simulados). Como dice el contrato, los planos son solo de mover (el editor anterior también los tenía al escalar), no hay rotación libre (trackball) y el espacio inicial es el mundial (antes, local). `--gizmo` elige la herramienta al arrancar.

### Ticket E.15 — Edit y Play
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, RealityEngine
- Depende de: E.13 | Spec: §3 (R3.19)
- Alcance: mundo de juego separado, Play, Pausa, avanzar un frame y Stop, y control de entrada.
- Archivos principales: `RealityEditor/Play`
- Aceptación: tras Play y Stop la escena guardada es idéntica byte a byte y conserva el undo; 50 ciclos no aumentan la memoria.

### Ticket E.26a — Metadatos de assets: modelo y archivos
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `asset-cooker-qa-eng` | Módulo: RealityAssetMeta (nuevo), Build
- Depende de: E.7, 4.3, 7.4 | Spec: §10 (R10.18, R10.22)
- Alcance: **va antes que E.16** (exigencia del autor). Módulo de herramientas `RealityAssetMeta`, que solo depende de Core y solo enlazan el cooker y el editor: ajustes por importador con su reflexión y metadatos de editor, lectura y escritura de `.rmeta` y `Assets.rcook`, capas y su resolución, e identidad. RapidJSON pasa a una feature de vcpkg que activan el cooker y el editor. La fila del módulo en `CLAUDE.md` necesita permiso del autor.
- Archivos principales: `Source/RealityAssetMeta, cmake/RealityLayers.cmake, vcpkg.json, docs/formats/rmeta.md`
- Aceptación: round trip exacto y texto estable de ambos archivos; claves, tipos, rangos y versiones no válidos dan un error con su motivo; un test por cada par de capas contiguas de la precedencia; `MetadataValidator` pasa con todos los ajustes; un test comprueba que los defectos son los de las CVars del cooker; `CheckLayers` falla, con su caso de prueba, si un módulo del runtime, Sandbox o Player incluye o enlaza `RealityAssetMeta`.

### Ticket E.26b — Cocinar con metadatos y perfiles
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker, Apps
- Depende de: E.26a | Spec: §10 (R10.18, R10.20, R10.22, R10.24)
- Alcance: el cooker lee `.rmeta` y `Assets.rcook`, resuelve los ajustes de cada asset, nombra las salidas por la identidad y busca las rutas de los textos por identidad y luego por ruta actual. `--platform`, `--profile`, `--index` y `--create-metadata`; este último sin `.rimport` todavía. `CookSettings` conserva los límites de la ejecución y sus CVars dan la capa de defecto. `.rmeta` de los assets de `Apps/`, con sus dependencias en CMake.
- Archivos principales: `Tools/AssetCooker/Cook, Tools/AssetCooker/Texture, Apps/*/Assets`
- Aceptación: con los `.rmeta` recién creados, la salida de Sandbox y del editor es idéntica byte a byte a la anterior, y la escena guardada `Showcase.rscene` carga; mover una imagen, un modelo y un material con sus `.rmeta` da la misma salida byte a byte; una identidad duplicada se rechaza nombrando los dos fuentes; dos texturas con distinto `MaxDimension` por perfil salen con su tamaño; sin destino, la salida no depende de la plataforma que cocina; el directorio de salida no contiene ningún metadato.

### Ticket E.26c — Importación de modelos en los metadatos
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker
- Depende de: E.26b, 8.2b | Spec: §10 (R10.32, R10.34)
- Alcance: los huecos del `.rimport` pasan a los ajustes de importación del modelo y el `.rimport` se retira: cocinar con uno da un error que indica `--create-metadata`, que lo convierte. Los assets que nacen al importar reciben la identidad que tenían dentro del modelo.
- Archivos principales: `Tools/AssetCooker/Import, docs/formats/rimport.md`
- Aceptación: los casos de prueba de 8.2b siguen en verde con `.rmeta`; convertir un `.rimport` conserva todas las asignaciones; una escena que usa un material embebido lo sigue encontrando tras importar el modelo; reimportar no pierde ajustes ni asignaciones.

### Ticket E.26d — Caché del cooker por asset
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker
- Depende de: E.26c | Spec: §10 (R10.20, R10.24)
- Alcance: `--cache` con la clave de `CookCacheRecord`: bytes de los fuentes, ajustes resueltos, contexto y versiones de formato y de código. Adelanta la caché de 20.5, que E.17 necesita para no recocinar todo en cada cambio.
- Archivos principales: `Tools/AssetCooker/Cache`
- Aceptación: con caché y sin ella, los mismos bytes; sin cambios no se comprime ni simplifica nada; cambiar un ajuste solo recocina los assets a los que llega, y uno de otra plataforma, ninguno; cambiar el uso de una textura la recocina; una entrada dañada o borrada se vuelve a cocinar.

### Ticket E.16 — Catálogo y navegador de assets
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.5b, E.11b, E.26b, 4.5 | Spec: §3 (R3.19)
- Alcance: catálogo con los fuentes, sus `.rmeta`, el índice del cooker y el manifiesto, que relaciona `AssetId`, ruta actual, identidad, tipo y fuente; navegador con carpetas, búsqueda, orden y lista; campo de asset en el inspector. Los materiales y las instancias aparecen como cualquier otro asset y se crean desde el navegador, con su `.rmeta`. Un fuente nuevo recibe su `.rmeta` al descubrirse, y una copia con la identidad repetida, una nueva, con aviso.
- Archivos principales: `RealityEditor/Assets`
- Aceptación: 10 000 assets sin bloquear la UI; asignar una malla desde el navegador se ve y se deshace; el navegador y el campo de asset muestran la ruta actual de un asset movido; un asset ausente muestra su id sin borrarlo.
- Nota: verificado solo en Windows con capturas y tests filtrados; sin probar a mano el ratón (arrastrar, menús, doble clic, "Open Scene"). Iconos por tipo, sin miniaturas de textura. Un asset creado en el navegador se cocina en la siguiente compilación (E.17). El catálogo lee las fuentes de `AssetSources.txt`, que genera la compilación, o de `--sources`. Mover, renombrar y borrar son de E.26f.

### Ticket E.26e — Ajustes de assets en el inspector
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.16 | Spec: §3 (R3.20, R3.21)
- Alcance: al seleccionar assets en el navegador, el inspector común muestra sus ajustes: importación, cocinado y una pestaña por plataforma y por perfil. `AssetMetaPropertySource` sobre el modelo de propiedades existente; casilla de sustituir en cada fila (`IPropertyOverrides`, que reutilizará E.18) y capa de la que sale cada valor; selección múltiple; undo propio; aplicar y revertir.
- Archivos principales: `RealityEditor/Assets, RealityEditor/Properties, RealityEditor/Commands, RealityEditor/Inspector`
- Aceptación: editar, deshacer y rehacer restauran el valor y también si estaba sustituido o heredado; el valor heredado que se muestra es el que cocina el cooker; diez texturas se editan a la vez; nada se escribe hasta aplicar; un `.rmeta` no válido o cambiado en disco no se sobrescribe; un ajuste nuevo aparece sin código de interfaz; el editor no enlaza el cooker.
- Nota: verificado solo en Windows con capturas y tests filtrados; sin probar a mano el ratón ni los atajos. Se seleccionan juntos assets del mismo importador y de la misma carpeta de fuentes. Un valor sustituido se muestra como lo dice su capa, y el límite del perfil se indica debajo. Los ajustes sin aplicar se conservan al cambiar de selección, pero se pierden sin preguntar al cerrar el editor. Los huecos de material (`Materials`) no se pueden editar por fila: es un límite del árbol de propiedades con arrays de structs.

### Ticket E.17 — Importar con AssetCooker
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: RealityEditor, AssetCooker
- Depende de: E.16, E.26d, E.26e, 4.2, 4.3 | Spec: §10 (R10.32, R10.35)
- Alcance: lanzar el cooker como proceso con la caché, progreso y errores legibles, cola y recarga del asset; importar crea el `.rmeta` y aplicar ajustes recocina. El editor cocina para su plataforma o para el perfil de despliegue que se elija, de modo que el viewport muestre los mismos datos que el juego desplegado.
- Archivos principales: `RealityEditor/Import, Tools/AssetCooker`
- Aceptación: importar glTF y PNG sin cerrar el editor; cambiar `MaxDimension` de una textura y aplicar recocina solo esa textura y se ve en el viewport; cambiar de perfil muestra sus assets; un fallo del cooker no afecta al editor ni sustituye el asset válido; el editor no enlaza Assimp, DXC ni `stb`.
- Nota: verificado solo en Windows: importar un `.glb` y un PNG, recocinar una sola textura y un import fallido, con capturas; los diálogos nativos, soltar archivos, "Apply", cambiar de perfil (no hay ninguno en el proyecto) y la pregunta al salir, sin probar a mano. glTF es `.glb`: un `.gltf` con archivos sueltos se rechaza. Sin diálogo nativo en Linux ni macOS (se pide la ruta). El cooker no informa de su avance: la barra es indeterminada. Al recargar, los objetos desaparecen unos frames. Contratos ampliados: `WindowEventType::FilesDropped` y `Window::TakeDroppedFiles` (RHI), `PlatformFileDialog` (Core), `RenderAssets::Reset`, `SceneExtractor::SetLoader` y `SceneSession::ReloadAssets`.

El Ticket E.25 (proyecto y Hub) se dividió en E.25a a E.25f y se adelantó aquí por exigencia del autor: ya no depende de 20.5. Diseño, carpetas, migración y tests en `docs/architecture/projects.md`.

### Ticket E.25a — Proyecto: formato, rutas y cooker
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `asset-cooker-qa-eng` | Módulo: RealityCore, RealityEngine, AssetCooker
- Depende de: E.17 | Spec: §3 (R3.19)
- Alcance: `Project.rproject`, `ProjectLayout`, `GameContentLocator` con sus opciones, `LayerFile` y `sys.Project.StartupScene`; el cooker acepta `--project` y `--library`, que dan fuentes, salida, índice, caché y `ProjectSettings/Assets.rcook` a cada destino. `--source` y `--output` se conservan para lo que no es un proyecto. Actualiza `docs/formats/rmeta.md`.
- Archivos principales: `RealityCore/Project, RealityEngine/Project, RealityEngine/Transform, Tools/AssetCooker/Project`
- Aceptación: tests sin GPU: round trip de `Project.rproject` que conserva comentarios y claves desconocidas; una versión más nueva o un nombre no válido se rechazan con su motivo; `GameContentLocator` da un proyecto y un juego desplegado; cocinar con `--project` da los mismos bytes que con `--source` y `--output`; dos perfiles y una plataforma no comparten carpeta de salida; un perfil de `ProjectSettings/Assets.rcook` se aplica; con `--library` fuera del proyecto no se escribe nada en él. El runtime sigue sin enlazar RapidJSON.
- Nota: verificado solo en Windows: tests sin GPU de `Project.rproject`, `GameContentLocator`, `LayerFile` y del cooker con `--project` (mismos bytes que con `--source`, perfiles, nada escrito en el proyecto). Ampliados `CookRequest::policyFile` y `SourceCatalog::Load`. Sin compilar aún con GCC ni Apple Clang: lo hace la CI.

### Ticket E.25b — Sandbox como proyecto de ejemplo
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: Build, Apps, Tests
- Depende de: E.25a | Spec: §3 (R3.19)
- Alcance: `Projects/Sandbox` con los assets de Sandbox, las primitivas del editor, `Scenes/Showcase.rscene` y `Config/Engine.ini`, movidos con `git mv` y sus `.rmeta` sin tocar; función de CMake `reality_cook_project`; Sandbox lee `Game/` junto al ejecutable y acepta `--project`. El editor sigue igual por ahora: `AssetSources.txt` y la carpeta cocinada apuntan al proyecto. Corrige las rutas de tests, scripts, `NOTICES.md` y documentos.
- Archivos principales: `Projects/Sandbox, cmake/RealityProject.cmake, Apps/Sandbox, Apps/Editor/CMakeLists.txt, Tests`
- Aceptación: los assets cocinados son idénticos byte a byte a los de antes, más la escena; `Projects.Ids` (nuevo, sin GPU) falla si desaparece una ruta cocinada; `Showcase.rscene` y las escenas guardadas cargan; las capturas de Sandbox y del editor son iguales; compilar no escribe en `Projects/`; los assets se cocinan una vez por preset; `Sandbox.Smoke`, `Editor.Smoke`, los tests de GPU y `Benchmark` en Shipping funcionan con los mismos comandos; CI en verde en Linux y macOS, también con `REALITY_BUILD_COOKER=OFF` en local.
- Nota: verificado solo en Windows: los assets cocinados son idénticos a los de antes más la escena y las primitivas que no tenía Sandbox; capturas iguales salvo ruido; `Sandbox.Smoke`, `Editor.Smoke`, `Projects.Ids`, Shipping y `REALITY_BUILD_COOKER=OFF`. Sin ejecutar: la CI de Linux y macOS y la medida completa de `Benchmark`. El editor aún abre una copia de `Assets/Scenes` junto al ejecutable (E.25c).

### Ticket E.25c — Abrir un proyecto en el editor
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, RealityCore, Apps
- Depende de: E.25b, E.13 | Spec: §3 (R3.19)
- Alcance: `--project` y `--library`; `EditorProject` con bloqueo, estado del usuario, capas y tags; `Engine.ini` del proyecto, escena inicial y última escena, espacio de cocinado en `Library/Editor` y recuperación en `UserSettings/`. Sustituye a `AssetSources.txt`, `--assets`, `--sources`, `sys.Editor.ProjectName`, `sys.Editor.StartupScene` y `sys.Editor.Cook.Profile`. Los nombres de capas y tags llegan al inspector.
- Archivos principales: `RealityEditor/Project, RealityCore/Platform, Apps/Editor`
- Aceptación: abre `Projects/Sandbox` y un proyecto de otra carpeta sin recompilar; borrar `Library/` y abrir lo cocina de nuevo; un segundo editor sobre el mismo proyecto se rechaza con su motivo, y tras un cierre brusco se puede abrir; `Editor.Smoke` usa `--project`, no escribe en él y funciona con el proyecto abierto; la escena inicial se abre aunque su fuente se haya movido con su `.rmeta`; el perfil y la última escena se recuerdan por proyecto.
- Nota: verificado solo en Windows (Release): tests de proyecto, `Editor.Smoke`, apertura de `Projects/Sandbox` y de un proyecto creado en otra carpeta, recocinado tras borrar `Library/`, capturas y cero errores de validación. El bloqueo y el estado del usuario, probados con `EditorProject`; sin probar a mano un cierre brusco, una escena inicial movida ni cambiar de perfil. Sin compilar con GCC ni Apple Clang: lo hace la CI. Ampliados: `AssetCatalogDesc::m_policyFile`, `CookQueueDesc::m_policyFile`, `SceneDocumentCommands::SetSaveFolder` y las opciones `--project`, `--library` y `--save-scene`.

### Ticket E.25d — Project Hub y plantillas
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, RealityCore, Apps
- Depende de: E.25c | Spec: §3 (R3.19)
- Alcance: sin `--project`, el editor abre el Hub con el aspecto del editor antiguo: recientes con búsqueda, ejemplos, abrir y crear. Plantillas `Templates/Empty` y `Templates/Scene3D` (cámara, Sol, cielo, suelo y primitivas). New Project y Open Project en File. Elegir un proyecto inicia otro proceso del editor (`PlatformProcess::StartDetached`).
- Archivos principales: `RealityEditor/Project, Apps/Editor, Templates`
- Aceptación: crear un proyecto, cerrarlo y reabrirlo desde recientes; un nombre o una carpeta no válidos se explican antes de crear; un fallo a medias no deja nada; un proyecto que ya no está se muestra y se puede quitar; `Projects.Template.<nombre>` (sin GPU) cocina cada plantilla sin avisos y encuentra su escena inicial; cambiar de proyecto pregunta por los cambios sin guardar y aplica las CVars de solo arranque del nuevo.
- Nota: verificado solo en Windows (Release): capturas del Hub y del formulario, `Projects.Template.Empty` y `.Scene3D`, creación desde la plantilla (`ProjectCreator`) y `StartDetached` lanzando otro editor. Sin probar a mano los clics del Hub (abrir, buscar, quitar, crear), los diálogos nativos ni "New/Open Project" con cambios sin guardar. El Hub no tiene "Show in Explorer" del editor anterior (usaba el shell) y las fechas se muestran en UTC. Ampliados: `ProjectHubDesc::m_error` y `m_isCreating`, `ProjectHub::IsQuitRequested` y `--new-project`.

### Ticket E.25e — Ajustes de proyecto y perfiles de despliegue
- Estado: Hecho | Agente: `reality-architect` (headers), `engine-ecs-anim-eng` | Módulo: RealityEditor, RealityCore
- Depende de: E.25c, E.26e | Spec: §3 (R3.19, R3.21)
- Alcance: panel Project con nombre, escena inicial, capas, tags y CVars de la capa Project, y panel Deploy para crear y editar los perfiles y los ajustes por tipo de `Assets.rcook`, con el inspector común, undo, aplicar y revertir.
- Archivos principales: `RealityEditor/Project, RealityEditor/Properties`
- Aceptación: cambiar la escena inicial, una capa y una CVar escribe solo sus archivos y conserva los comentarios; una CVar que otra capa sustituye lo indica, y una de solo arranque avisa de reiniciar; crear un perfil con `MaxDimension`, elegirlo y ver la textura con ese tamaño; renombrar o borrar un perfil dice cuántos assets tienen ajustes suyos; deshacer restaura; un archivo cambiado en disco no se sobrescribe.
- Nota: verificado solo en Windows (Release): tests `Settings:*`, capturas de los paneles Project y Deploy, cocinado con un perfil con `MaxDimension` 64 (texturas reducidas, visible en el viewport) y cero errores de validación. Sin probar a mano los clics, diálogos (crear, renombrar, borrar, preguntar al salir) ni el aviso de reinicio. `r.Swapchain.VSync` se edita como número. Sin compilar con GCC ni Apple Clang. Ampliados: `GetSavedProfiles` (`CookPolicyDocument`), `HasChangedOnDisk` (`ProjectSettingsDocument`), `CVarList::MakeRow`, `ProjectPropertySource::m_metadata` y `EditorProject::Reload*`. Además, el viewport relee la óptica de la cámara en cada fotograma.

### Ticket E.25f — El pueblo como escena del proyecto
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: Apps
- Depende de: E.25b, E.8, E.10 | Spec: §3 (R3.8)
- Alcance: `VillageBuilder` pasa a generar `Scenes/Village.rscene`, que carga el benchmark y se abre en el editor. El recorrido y el movimiento siguen en código y encuentran a sus entidades por tag. Si la escena pasa de 5 MB, se genera al compilar en lugar de guardarse en Git.
- Archivos principales: `Apps/Sandbox/Private/Reference, Projects/Sandbox/Assets/Scenes`
- Aceptación: generarla dos veces da los mismos bytes; los fotogramas de referencia del benchmark son iguales a los de antes y su tiempo no cambia fuera del ruido; se abre en el editor.
- Nota: verificado solo en Windows (Shipping y Release): 744 KB, en Git; se regenera con `Sandbox --export-village Projects/Sandbox/Assets/Scenes/Village.rscene`. Dos generaciones dan los mismos bytes; tres fotogramas del benchmark son iguales salvo píxeles sueltos y los tiempos (600 frames por pasada) no cambian fuera del ruido; abre en el editor (5904 entidades, unos 67 fps). El movimiento está en `VillageCrowd` y encuentra sus entidades por tag (`ProjectSettings/Tags.txt`). El Hub muestra el logo horizontal y el fondo del editor anterior (`ProjectHubDesc::m_logo` y `m_logoAspect`). Sin compilar con GCC ni Apple Clang.

### Ticket E.26f — Mover y renombrar assets
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.17 | Spec: §10 (R10.18, R10.22)
- Alcance: mover, renombrar, duplicar y borrar desde el navegador, archivos y carpetas, siempre con su `.rmeta` y con el `.mtl` de un OBJ. Duplicar da una identidad nueva. Borrar avisa de quién lo usa y lleva los archivos a `Library/Editor/Trash`. Incluye «Mostrar usos». Headers: `AssetFileOperations`, `AssetUsers`.
- Archivos principales: `RealityEditor/Assets`
- Aceptación: mover y renombrar conserva todas las referencias de escenas, prefabs, materiales y modelos; si falla a medias, el fuente y su `.rmeta` siguen juntos; un movimiento hecho fuera del editor con el `.rmeta` también se reconoce.
- Nota: verificado solo en Windows (debug): tests sin GPU y capturas del menú y los diálogos (`--asset-action`); arrastrar y soltar y los atajos, sin probar a mano. Borrar mueve a `Library/Editor/Trash` (no usa la papelera del sistema) y no tiene deshacer. Los documentos afectados se cierran y se reabren. Sin compilar con GCC ni Apple Clang.

### Ticket E.18 — Prefabs en el editor
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine, RealityEditor
- Depende de: E.13, E.16 | Spec: §3 (R3.7)
- Alcance: API pública para consultar, revertir y aplicar overrides; marcas en inspector y jerarquía; crear, instanciar y desempaquetar.
- Archivos principales: `RealityEngine/Serialization, RealityEditor/Prefabs`
- Aceptación: revertir una propiedad elimina su override; aplicar actualiza las demás instancias; todo tiene undo. **Cierra H3.**

El Ticket E.19 se divide en E.19a a E.19g. Diseño de E.19a a E.23b y de E.30a a E.30c en `docs/architecture/asset-editors.md`, que lista también los cambios en headers que ya existen. Los headers nuevos de E.19a a E.19g y de E.26f están escritos; quien los implementa los añade a CMake.

### Ticket E.19a — Fuentes de material compartidos y metadatos de parámetros
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `asset-cooker-qa-eng` | Módulo: RealityAssetMeta, RealityCore, AssetCooker
- Depende de: E.26d, 8.2b | Spec: §6, §10 (R6.1, R10.22)
- Alcance: la lectura, la escritura, la validación, la resolución de instancias y el `.rmat` pasan del cooker a `RealityAssetMeta/Material`; metadatos en los parámetros, texturas y opciones de `MaterialShaderDesc`, rellenados en `Core_PBR`.
- Archivos principales: `RealityAssetMeta/Material, RealityCore/Material, Tools/AssetCooker/Material`
- Hecho: verificado en Windows: Sandbox cocinado byte a byte igual que antes. `StringTable` pasa del cooker a `RealityAssetMeta`. «Límites» son los de cada parámetro en sus metadatos (`Min`, `Max`), para el editor: el cooker no rechaza valores fuera de ellos. Linux y macOS pendientes de CI.
- Aceptación: los assets de Sandbox se cocinan byte a byte igual que antes; round trip de los dos fuentes; un error dice su clave; todo parámetro de `Core_PBR` tiene nombre, ayuda, categoría y límites.

### Ticket E.19b — Recargar un asset y borradores de material
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine, RealityEditor
- Depende de: E.19a, E.17 | Spec: §6 (R6.2)
- Alcance: `RenderAssets::Reload(ids)` en lugar de recargarlo todo al cocinar, borradores de `.rmat` en memoria, `SceneExtractor::KeepLoaded` y `SceneSession::ExtractPreview`.
- Archivos principales: `RealityEngine/RenderBridge, RealityEditor/Scene`
- Aceptación: tras cocinar un material no desaparece ningún objeto en ningún frame y solo se vuelven a subir los assets cambiados; un borrador da la misma imagen que su `.rmat` cocinado; quitarlo devuelve el cocinado; volver a la escena tras un documento no carga nada.
- Hecho: verificado en Windows con `RenderAssetsTest` y `SceneExtractorTest` (sin GPU). Qué ha cambiado sale de comparar los dos manifiestos en `SceneAssets::Reload`, no de `AssetCatalog`. Sin probar con GPU: el cambio en caliente en el renderer con validación y la imagen de un borrador frente a la de su `.rmat` cocinado (son los mismos bytes por el mismo camino). Linux y macOS pendientes de CI.

### Ticket E.19c — Ajustes de vista y vista de una textura
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer, RealityEngine
- Depende de: E.5b | Spec: §3 (R3.19)
- Alcance: `SceneProxy::view` (`SceneViewSettings`: clave de la historia, LOD forzado y vista de depuración) y el pase de `TexturePreviewProxy`, con su campo en `FrameProxy`.
- Archivos principales: `RealityRenderer/Scene, RealityRenderer/Preview, Shaders/Preview`
- Aceptación: alternar dos mundos con los mismos `objectId` da la misma imagen que un arranque limpio, también con sombras RT; el LOD forzado no cambia la CVar; cada mip y canal de una textura conocida da sus valores; sin usarlos, las imágenes de referencia no cambian y no se crea ningún pipeline.
- Hecho: verificado en Windows con GPU, sin errores de validación: `ViewSettingsGpuTest` (dos escenas alternadas, iguales byte a byte en cada frame a un arranque limpio, con cascadas, luces locales y sombras RT), `TexturePreviewGpuTest`, los 173 casos de GPU del renderer y `RealityEditor.Parity`. El pipeline de la vista se pide la primera vez. Incluye el tramado de la salida (`r.Tonemap.Dither`, activo por defecto): cambia como mucho un código de 8 bits y quita las bandas de los degradados, como el cielo; lo que queda de BC6H es del Ticket 4.6. Sin medir el coste de GPU. Linux y macOS pendientes de CI.

### Ticket E.19h — Cielo por defecto y contenido del motor
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: AssetCooker, RealityEditor, Build
- Depende de: E.17, E.25a | Spec: §10 (R6.1)
- Alcance: `Content/` del motor (rutas `Engine/`, ids estables), cocinado junto a cada proyecto sin copiarse en sus `Assets/`; el cielo del editor de referencia como `Engine/Sky/DefaultSky.dds`, usado por las escenas nuevas y las plantillas; visible y de solo lectura en el navegador. Las previsualizaciones lo usarán por defecto (E.19d).
- Archivos principales: `Content/`, `Tools/AssetCooker/Cook/EngineContentCooker`, `Source/RealityEditor/Private/Scene/DefaultScene.cpp`, `Templates/`
- Aceptación: una escena nueva de cualquier plantilla se ve con el cielo; el juego exportado lo lleva solo si lo usa; las escenas que eligen su cielo no cambian.
- Hecho: verificado en Windows con capturas del editor y `Tests/AssetCooker/EngineContentTest.cpp`; una exportación Shipping completa no se ha probado. Los materiales aún no pueden nombrar texturas del motor. Linux y macOS pendientes de CI.

### Ticket E.19i — Cuadrícula de 1 m como material por defecto
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: AssetCooker, RealityEngine, RealityEditor
- Depende de: E.19d, E.19h | Spec: §3, §10 (R3.19, R6.1)
- Alcance: la cuadrícula del editor de referencia como textura y material del motor (`Engine/Materials/DefaultGrid.rmat`); es lo que muestra un objeto sin material y el suelo de las previsualizaciones, con una repetición por metro sea cual sea su tamaño. El contenido del motor admite materiales y modelos. Las primitivas del menú "Create" dejan de tener material propio.
- Archivos principales: `Content/`, `RealityCore/Formats/EngineContent.h`, `Tools/AssetCooker/Cook/EngineContentCooker`, `SceneExtractor`, `PreviewStage`
- Aceptación: un objeto sin material se ve igual en el editor, en Player y en el juego exportado, que solo lleva la cuadrícula si alguna malla la necesita; un material sin mapa de color no cambia; el suelo no estira la textura.
- Hecho: verificado en Windows con capturas del editor (material, malla junto a una referencia de 1 m y cubo sin material), los tests de `AssetCooker`, `SceneExtractor`, `PreviewStage` y `Projects.*`, y `Player` con un proyecto (sin errores de validación, sin comparar su imagen). Una exportación completa no se ha probado: sí la selección de assets. `Engine/Materials/DefaultGrid.rmat` no se puede abrir en el editor de materiales, que necesita la fuente, como los materiales de un modelo. Las primitivas creadas en proyectos anteriores conservan su material gris. Linux y macOS pendientes de CI.

### Ticket E.19d — Documentos de asset y escenario de previsualización
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, Apps
- Depende de: E.16, E.19b, E.19c | Spec: §3 (R3.19)
- Alcance: `AssetDocumentHost`, `IAssetDocument`, `PreviewStage`, `PreviewViewport` y `AssetSettingsView`; abrir con doble clic; pregunta al cerrar con cambios.
- Archivos principales: `RealityEditor/Documents, RealityEditor/Preview, Apps/Editor`
- Aceptación: la escena conserva cámara, selección y undo al volver; cerrar una pestaña, el editor o el proyecto con cambios pregunta; con un documento activo la escena no se dibuja; `RealityEditor.Parity` sigue igual.
- Hecho: verificado en Windows con capturas del editor (`--open-asset`), `AssetDocumentTest`, `RealityEditor.Unit`, `Editor.Smoke` y `RealityEditor.Parity`. Mientras `MaterialEditor` (E.19e) y `MeshEditor` (E.19f) no se registren, `AssetPreviewDocument` abre materiales y mallas: vista previa y ajustes del `.rmeta`; las texturas se abren con E.19g. La pregunta al cerrar el editor o el proyecto reutiliza `ConfirmSettings` y no se ha probado a mano, como tampoco el ratón en la vista previa. Linux y macOS pendientes de CI.

### Ticket E.19e — Editor de materiales
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.19d | Spec: §3, §6 (R3.21, R6.1, R6.2)
- Alcance: edición de `.rmaterial` (shader, modo, caras, corte, parámetros, texturas con su muestreo y opciones) y `.rmatinst` (padre y valores sustituidos) con el inspector común, vista previa en esfera, cubo, plano o cápsula y resultado inmediato también en la escena.
- Archivos principales: `RealityEditor/Material`
- Aceptación: metálico y rugosidad se editan de forma continua entre 0 y 1; se ve sin recompilar shaders; guardar y cocinar da la misma imagen, sin parpadeo; todo tiene undo; un material no válido no se guarda y dice por qué; el código no nombra ningún shader.
- Hecho: verificado en Windows: `MaterialEditorTest` (metadatos, editar/deshacer/rehacer de master e instancia, guardar y cocinar con el mismo `.rmat` byte a byte, material no válido, parámetros frente a borrador), `MaterialDraftGpuTest` (con validación de sincronización y sin errores: borrador, guardado y cocinado dan la misma imagen, 0 píxeles distintos; cubre el cambio en GPU de E.19b) y capturas del editor. Los materiales de dentro de un modelo se rechazan con la indicación de importarlos. Cerrar la pestaña justo tras guardar, antes de que llegue el cocinado, enseña en la escena el anterior hasta entonces. La escena en vivo y el ratón no se han probado a mano. Linux y macOS pendientes de CI.

### Ticket E.19f — Editor de mallas
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.19d, 8.2b | Spec: §3 (R3.19)
- Alcance: vista previa con LOD forzado y vistas de depuración; vértices, triángulos y error por LOD, meshlets y tamaño; huecos de material con nombre, editables si son `External`; ajustes de LOD y meshlets de su `.rmeta`.
- Archivos principales: `RealityEditor/Mesh`
- Aceptación: los números coinciden con el `.rmesh`; reasignar un hueco se ve al momento y tras cocinar; cambiar los LOD y aplicar actualiza la malla y sus datos sin reabrirla.
- Hecho: verificado en Windows: `MeshEditorTest` (metadatos, editar/deshacer/rehacer y cocinado de los LOD; extraer materiales con `CookQueue` y reasignar un hueco con un paso de undo y tras cocinar; datos frente al `.rmesh`) y capturas del editor sin errores de validación. Sustituye a `AssetPreviewDocument`. Antes de guardar, elegir "None" en un hueco sigue mostrando el material cocinado. El ratón, el LOD forzado, las vistas de depuración y el botón de extraer en la interfaz no se han probado a mano. Linux y macOS pendientes de CI.

### Ticket E.19g — Editor de texturas
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.19d | Spec: §3 (R3.19)
- Alcance: la textura cocinada con mip, canal, exposición, mosaico, zoom y desplazamiento; formato, tamaño y memoria; variantes por uso; ajustes de su `.rmeta` por plataforma y perfil.
- Archivos principales: `RealityEditor/Texture`
- Aceptación: 1:1 muestra un texel por píxel; HDR se ve con exposición; cambiar formato o tamaño máximo y aplicar se ve sin reabrir; una textura de dentro de un modelo se ve, pero no se edita.
- Hecho: verificado en Windows: `TextureEditorTest` (metadatos, deshacer/rehacer y cocinado con otro tamaño máximo) y capturas del editor sin errores de validación con el cielo del motor (solo lectura), `Environment/Sky.hdr` y `Props/Checker.png`; el editor no copiaba `Shaders/Preview`. `SceneExtractor::UseTexture` carga la textura que se muestra. No probados a mano: ratón (zoom, desplazamiento), 1:1, exposición, canales, mosaico, lista de usos, textura de dentro de un modelo y el cambio en caliente tras guardar. Cubos, arrays y 3D no se previsualizan. Linux y macOS pendientes de CI.

El Ticket E.20 se divide en E.20a a E.20d. Diseño en `docs/architecture/material-graph.md`; headers hechos.

### Ticket E.20a — Editor de nodos: lienzo y edición básica
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, RealityEditorUI
- Depende de: E.11b, 8.3a | Spec: §3 (R3.13)
- Alcance: lienzo portado del editor anterior: zoom, desplazamiento, encuadre, nodos, pines y cables; seleccionar, mover, conectar, desconectar, borrar y añadir con búsqueda, todo con undo; propiedades del nodo con el inspector común.
- Archivos principales: `RealityEditor/NodeGraph, RealityEditorUI/Theme`
- Aceptación: funciona con un esquema de prueba sin conocer materiales; una conexión inválida explica el motivo; deshacer todo deja el grafo inicial; ratón simulado en tests sin ventana; 500 nodos fluidos, con su tiempo medido.
- Hecho: lienzo, selección, mover, conectar, borrar, añadir con búsqueda y propiedades del nodo, con tests en `Tests/RealityEditor/NodeGraphTest.cpp` (500 nodos: 0,54 ms de geometría e interacción por frame en Debug; el dibujado no está medido). Ya hay, sin dar por cerrados sus tickets, soltar cable en vacío, copiar y pegar, rectángulo de selección, menús y cambio de variante (E.20b), y grupos y minimapa (E.20c). Linux y macOS pendientes de CI.

### Ticket E.20b — Editor de nodos: edición completa
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.20a | Spec: §3 (R3.13)
- Alcance: soltar un cable en el vacío, copiar, cortar, pegar y duplicar entre pestañas, selección por rectángulo, menús de nodo, pin y cable, cambiar la variante de un nodo y campos sobre el nodo activo.
- Archivos principales: `RealityEditor/NodeGraph`
- Aceptación: soltar un cable en el vacío ofrece solo nodos compatibles y lo conecta; pegar conserva las conexiones internas y no copia la salida; cambiar de variante conserva las conexiones que encajan; cada operación es un paso de undo.
- Hecho: soltar cable, copiar, cortar, pegar y duplicar entre pestañas (un nodo pegado crea el parámetro o la textura que nombra, sin su valor), menús de nodo, pin y cable como los del editor anterior, cambio de variante y campos sobre el nodo activo, con tests en `Tests/RealityEditor/NodeGraphTest.cpp`, `GraphFieldsTest.cpp` y `MaterialGraphEditorTest.cpp`, y capturas. Linux y macOS pendientes de CI.

### Ticket E.20c — Editor de nodos: organización
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.20b | Spec: §3 (R3.13)
- Alcance: grupos, comentarios, minimapa, auto layout y modo Focus.
- Archivos principales: `RealityEditor/NodeGraph`
- Aceptación: el auto layout no solapa nodos y es un solo paso de undo; mover un grupo mueve sus nodos; nada de esto cambia el HLSL.
- Hecho: auto layout (`GraphAutoLayout`, un paso de undo), modo Focus (oculta la previsualización y los detalles de la pestaña), botón y edición de comentarios y nombre de grupos (menú o doble clic); grupos y minimapa ya existían. Tests en `MaterialGraphEditorTest.cpp` y capturas en Windows. Linux y macOS pendientes de CI.

### Ticket E.20d — Campos de curva y de gradiente
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditorUI, RealityEditor
- Depende de: E.11b | Spec: §3 (R3.21)
- Alcance: editores de `core::ParameterCurve` y `core::ColorGradient` para el inspector común, portados de `CurveField` y `GradientField`.
- Archivos principales: `RealityEditorUI/Widgets, RealityEditor/Inspector`
- Aceptación: lo dibujado coincide con la evaluación de Core; arrastrar una clave es un paso de undo.
- Hecho: `CurveField`, `GradientField`, sus drawers y `NodePropertyDesc::m_objectType`, con tests en `Tests/RealityEditor/GraphFieldsTest.cpp` y capturas en la galería de widgets. Ningún nodo ni componente usa aún curvas (8.3d). Linux y macOS pendientes de CI.

El Ticket E.21 se divide en E.21a y E.21b.

### Ticket E.21a — Editor de Material Graph: crear, ver y guardar
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, Apps
- Depende de: E.17, E.19e, E.19j, E.19k, E.20a, 8.3b2 | Spec: §6, §10 (R6.1, R10.22)
- Alcance: crear un `.rmatgraph` desde el navegador y abrirlo en su pestaña, con sus propios detalles: nodo activo, modo del material, parámetros y texturas (añadir, renombrar, quitar y editar su valor, con `AssetPicker`), lista de errores y previsualización en vivo sin guardar.
- Archivos principales: `RealityEditor/MaterialGraph, RealityEditor/Assets, Apps/Editor`
- Aceptación: crear un grafo, añadir una textura y un color, multiplicarlos y verlo en la previsualización y en la escena; cambiar un valor no compila; guardar y cocinar da la misma imagen sin parpadeo ni ejecutar DXC otra vez; un error conserva el último material válido y señala su nodo; el editor no enlaza DXC; editar, deshacer y rehacer cada propiedad (test sin GPU).
- Hecho: crear, abrir en pestaña con sus detalles, editar nodos, parámetros y texturas, errores en su nodo, previsualización, guardar y asignar a una malla, comprobado con capturas; tests en `Tests/RealityEditor/MaterialGraphEditorTest.cpp`. Sin comprobar a ojo que guardar y cocinar no parpadea ni vuelve a ejecutar DXC (comparten `Library/ShaderCache`). Linux y macOS pendientes de CI.

### Ticket E.21b — Editor de Material Graph: instancias y autoría
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.21a, E.20b | Spec: §6, §10 (R6.1, R10.22)
- Alcance: instancias de un grafo en `MaterialEditor`; metadatos de los parámetros (nombre, ayuda, categoría, unidad y límites), reordenarlos y arrastrarlos al lienzo; convertir una constante en parámetro; soltar imágenes en el lienzo con `AssetDrag`; elección del shader base; código generado.
- Archivos principales: `RealityEditor/MaterialGraph, RealityEditor/Material`
- Aceptación: un parámetro público aparece en la instancia con su nombre, ayuda y rango, y cambiarlo no compila; soltar una imagen crea sus nodos conectados y el destino se ve durante el arrastre; renombrar un parámetro actualiza sus nodos en un paso de undo; un clic en una línea del código selecciona su nodo.
- Hecho: instancias de un grafo en `MaterialEditor` (metadatos y orden del grafo), unidad y límites de parámetros, reordenar (botones o arrastrando en la lista), arrastrar al lienzo, «Convert to Parameter», elección de base, vista de código con clic a nodo, y pegar conserva valores e imagen. Soltar imágenes ya existía y no se ha probado de nuevo con ratón, como tampoco el arrastre de parámetros ni el clic en una línea del código. Tests en `MaterialGraphEditorTest.cpp` y capturas en Windows. Linux y macOS pendientes de CI.

El Ticket E.22 se divide: las miniaturas solo necesitan E.22a.

### Ticket E.22a — Recursos de assets compartidos entre vistas
- Estado: Hecho | Agente: `reality-architect` (headers), `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: E.19c | Spec: §7 (R7.14)
- Alcance: separar en `SceneRenderer` los recursos GPU de los assets del estado de cada vista (historia, HZB, sombras) y dibujar una segunda vista fuera de pantalla en el mismo frame.
- Archivos principales: `RealityRenderer/Renderer`
- Aceptación: dos vistas no duplican la memoria de mallas, texturas ni BLAS; con una sola vista, ni la imagen ni el tiempo de frame cambian fuera del ruido.
- Nota: `SceneRenderer::CreateView`; lo común está en `SharedRenderResources`. Dos vistas en el mismo grafo dan, bit a bit, la imagen de dos renderers separados, con y sin ray tracing, y la segunda, con el mismo formato de salida, no compila pipelines. Benchmark Shipping antes/después, frame medio en ms: 6,65/6,60 de tarde, 9,60/9,29 con el Sol a 5° y 13,12/12,65 de noche (ruido). Verificado solo en Windows; sin compilar con GCC ni Apple Clang. Las comparaciones lentas de `ShadowsGpuTest` no se ejecutaron enteras, y la imagen de una sola vista no se comparó píxel a píxel con la del commit anterior. El editor aún no crea una segunda vista: es de E.23.

### Ticket E.19j — Panel de detalles propio en cada editor de asset
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, Apps
- Depende de: E.19d | Spec: §3 (R3.19)
- Alcance: los editores de material, textura y malla muestran sus detalles dentro de su pestaña, con divisor, ancho persistente, búsqueda y desplazamiento propios; el Inspector principal no cambia al activar una pestaña. Petición de QA del autor.
- Aceptación: capturas de los tres editores con el Inspector mostrando la escena; el ancho se guarda y se lee.

### Ticket E.19k — Herramientas de los campos de asset
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, Apps
- Depende de: E.19j | Spec: §3 (R3.19)
- Alcance: asignar el seleccionado, mostrar en el navegador y quitar en `AssetPicker`; un hueco de malla sin material enseña el material por defecto sin cocinar. El Inspector muestra los ajustes de un asset solo sin entidad seleccionada. Petición de QA del autor.
- Aceptación: test de compatibilidad y de deshacer sin GPU; capturas del Inspector y de los editores.

### Ticket E.22b — Varios viewports
- Estado: Pendiente | Agente: `graphics-shader-eng` (renderer), `engine-ecs-anim-eng` (editor) | Módulo: RealityRenderer, RealityEditor
- Depende de: E.22a, 9.7 | Spec: §7 (R7.14)
- Alcance: vista dividida dentro de la zona central, y la escena junto a un documento.
- Archivos principales: `RealityEditor/Viewport`
- Aceptación: cuatro vistas no multiplican la memoria de mallas y texturas; un viewport oculto no se dibuja.

El Ticket E.23 se divide en E.23a (motor) y E.23b (editor). Los cambios en headers que ya existen están en `docs/architecture/asset-editors.md`.

### Ticket E.23a — Vista fuera de pantalla con lectura
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `graphics-shader-eng` | Módulo: RealityEngine
- Depende de: E.22a | Spec: §3, §7 (R3.19, R7.14)
- Alcance: `OffscreenViewProxy` en `FrameProxy`, `OffscreenView` en `FrameRenderer`, `OffscreenImageExchange`; `SceneExtractor::ExtractView`; `ImGuiImages::Create` y `Release`.
- Archivos principales: `RealityEngine/Application, RealityEngine/RenderBridge, RealityEngine/ImGui`
- Aceptación: la imagen es la de una vista normal del mismo mundo; la escena no cambia en ningún píxel ni en sus tiempos de GPU mientras hay una petición; sin peticiones no existe la segunda vista ni se compila nada; cero errores de validación.
- Hecho: verificado en Windows con `OffscreenViewGpuTest` (0 píxeles de diferencia con una vista normal y en la escena, con cascadas y con sombras RT; sin pipelines nuevos ni errores de validación), `ViewportParityGpuTest` y los casos sin GPU de `ImGuiImages` y `SceneExtractor`. Crear la vista costaba 18-23 ms de CPU en un frame (Release): ahora se reparte en dos, de 15 ms y de 9-13 ms. Sigue siendo un tirón al pedir la primera imagen tras estar inactiva. Los tiempos de GPU de la escena no se han medido: la vista usa otro grafo y otro executor. Con sombras RT, 4 frames de asentamiento dejan hasta 60 de 16384 píxeles a más de 4 niveles de la imagen de 200 frames (`r.OffscreenView.SettleFrames`). Pendiente, anterior a este ticket: `AddCopy` de `FrameRenderer` da un error de sincronización (WRITE_AFTER_WRITE) si la escena es menor que la ventana. Linux y macOS pendientes de CI.

### Ticket E.23b — Miniaturas en el navegador y en los campos de asset
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `engine-ecs-anim-eng` | Módulo: RealityEditor, Apps
- Depende de: E.19d, E.23a | Spec: §3 (R3.19)
- Alcance: `AssetThumbnails` con `ThumbnailStage` (materiales, mallas, texturas 2D y fuentes), cola, caché en memoria y en disco (`.rthumb`), en las tarjetas, la lista y `AssetPicker`. El historial de carpetas, el orden y los filtros del navegador ya están hechos (E.16).
- Archivos principales: `RealityEditor/Thumbnails, RealityEditor/Assets`
- Aceptación: presupuesto por frame configurable; una miniatura se actualiza al cambiar su asset o una dependencia, y mientras tanto se ve la anterior; memoria y disco limitados; la segunda apertura no dibuja ninguna.

### Ticket E.30a — Panel de calidad
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `graphics-shader-eng` (`CVarRange` en las CVars `r.*`), `engine-ecs-anim-eng` | Módulo: RealityEditor, RealityRenderer, RealityRHI, RealityRenderCore
- Depende de: E.25e, 9.6, 10.3 | Spec: §1 (R1.21)
- Alcance: ajustes de render del proyecto agrupados (sombras del Sol y locales, ray tracing, tonemap, LOD y meshlets, anisotropía) con metadatos, y perfil de escalabilidad, sobre `ProjectPropertySource`. Una capacidad que el equipo no tiene se muestra desactivada con su motivo; lo que pide reiniciar lo dice.
- Archivos principales: `RealityEditor/Project`
- Nota: ninguna CVar `r.*` declara hoy sus límites. Las 17 que fija el perfil se muestran sin poder editarse, porque el perfil gana a la capa del proyecto. Pendiente de decisión del autor: editar los valores de cada perfil por proyecto. «Al momento» significa al pulsar Apply, como en el resto del panel Project; si el autor quiere verlo antes de aplicar, es otro cambio.
- Aceptación: cada CVar `r.*` de una feature implementada tiene grupo, ayuda y límites, comprobado por un test; un cambio se ve al momento y Player lo respeta.
- Hecho: verificado en Windows (Debug) con los casos `RenderSettings` y `Settings` de `RealityEditor` y capturas de la sección «Rendering» del panel Project; `CVarRange` declarado en las CVars `r.*` mostradas y en las de compilación de shaders. No comprobado: Apply a mano en el editor, el juego exportado, los avisos de capacidad en un equipo sin ella; Linux y macOS quedan para la CI. Cambios de contrato: `ProjectSettingsPanelDesc::caps` y `ProjectSettingsPanel::m_rendering`. Editar los valores de cada perfil sigue pendiente de decisión del autor.

### Ticket E.30b — Luces y materiales en la escena
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `engine-ecs-anim-eng` | Módulo: RealityEditor, RealityEngine, RealityCore
- Depende de: E.16, E.19b | Spec: §3 (R3.21)
- Alcance: presets de luz (`LightPresets`) y temperatura de color en el inspector y en el menú de crear; nombres de los huecos en `MeshComponent`; soltar un material sobre un objeto del viewport, en el hueco que hay bajo el cursor.
- Archivos principales: `RealityEditor/Inspector, RealityEditor/Viewport`
- Nota: la temperatura no se guarda en la escena: se escribe el color y se estima de él.
- Aceptación: un preset da los mismos valores que en Sandbox; soltar un material es un paso de undo y cambia solo ese hueco.
- Hecho: verificado en Windows (Debug) con los casos de `RealityEditor` y `ColorTemperature`, y capturas del inspector del Sol y de `Crate`; Linux y macOS quedan para la CI. Cambios de contrato: `AssetPicker::Draw` gana `isInherited` y los menús de crear usan `CreateMenu`. El panel Environment no se implementa: el cielo se edita en el Inspector (componente `Environment`, con el campo de asset) y las `r.Environment.*` son de E.30a; su aviso ya lo dice.

### Ticket E.30d — Respuesta visual al arrastrar assets
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, Apps
- Depende de: E.19k, E.30b | Spec: §3 (R3.19)
- Alcance: `AssetDrag`, por donde pasan todos los destinos: vista junto al cursor (miniatura o icono, nombre, cantidad y qué hará soltar), marca del destino válido y motivo de «no permitido». En campos de asset y huecos, viewport (caja del mesh que recibe el material, anillo donde se coloca un mesh), carpetas del navegador, Scene Explorer (ahora admite meshes) y previsualizaciones de los editores. `--drag` y `--drag-at` lo muestran en una captura.
- Aceptación: todo arrastre de asset se ve; ningún destino incompatible suelta en silencio.
- Hecho: capturas en Windows sobre el viewport (material y mesh) y sobre campos compatible e incompatible. Carpetas, Scene Explorer, previsualizaciones y el soltar con el ratón real no se han comprobado a mano.

### Ticket E.30c — Panel de rendimiento
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `graphics-shader-eng` (`Device::QueryMemory`), `engine-ecs-anim-eng` | Módulo: RealityEditor, RealityEngine, RealityRHI
- Depende de: E.12 | Spec: §3 (R3.19)
- Alcance: tiempos de CPU por hilo y de GPU por pase con historial, memoria de GPU si el dispositivo la da, y objetos y triángulos dibujados, con los datos que el renderer ya publica.
- Archivos principales: `RealityEditor/Profiler, RealityRHI/Device`
- Nota: el motor no mide la CPU por pase, y la GPU la mide por grupo de pases unidos; el panel puede dejar de unirlos. La memoria de GPU no se consulta hoy: falta `VK_EXT_memory_budget`, opcional.
- Aceptación: los tiempos coinciden con los de `GetGpuTimings`; cerrado no cuesta nada.
- Hecho: verificado en Windows (Debug) con los casos `Profiler*`, el de `DeviceConfig`, la consulta de memoria con validación y capturas del panel, unido y con «Each Pass»; Linux y macOS (sin la extensión, el panel lo dice) quedan para la CI. Añadido al contrato: `sys.Editor.Profiler.TargetFps`, con cuyo presupuesto se colorean los tiempos como en el editor anterior. No se mide el coste de las miniaturas, que usan su propio grafo.

### Ticket E.24 — Datos de scripts C#
- Estado: Pendiente | Agente: `scripting-csharp-eng` | Módulo: RealityScripting, RealityEngine, RealityEditor
- Depende de: E.10, E.11b, 17.4 | Spec: §3, §4 (R3.20, R4.2, R4.4)
- Alcance: esquema de propiedades publicado por C#, datos que guardan solo lo distinto del valor por defecto y origen dinámico en el modelo de propiedades.
- Archivos principales: `RealityScripting/Schema, RealityEngine/Scripting, RealityEditor/Properties`
- Aceptación: un campo público de C# aparece con rango y ayuda; el hot-reload conserva los valores por nombre; quitar y reponer un campo no pierde su dato; sin el ensamblado, los datos se conservan.

El Ticket E.26 (identidad permanente) se amplió a los metadatos de assets y se dividió en E.26a a E.26f, que están arriba, entre E.15 y E.18, en su orden de ejecución.

### Ticket E.27 — Player: el juego desplegado
- Estado: Hecho | Agente: `reality-architect` (headers), `engine-ecs-anim-eng` | Módulo: RealityEngine, Apps
- Depende de: E.13, E.25a
- Alcance: `Apps/Player`, el ejecutable del juego, como el Player de Unity: abre la escena inicial (`sys.Project.StartupScene`) del juego que hay en `Game/` o, fuera de Shipping, la de `--project` (`GameContentLocator`), con los assets cocinados, usa la cámara de la escena y se construye en Shipping sin ningún módulo del editor. El bucle de aplicación y render, hoy repetido en Sandbox y Editor, pasa a un anfitrión común que comparten Player y el modo Play (E.15), para que lo que se ve al probar sea lo que se despliega.
- Archivos principales: `Apps/Player`, `RealityEngine/Application`
- WYSIWYG (exigencia del autor): el editor muestra el mismo resultado visual que el juego. Editor y Player comparten el camino de render (extracción, `SceneRenderer`, ajustes del proyecto y de la escena, exposición y postproceso); cada uno decide cómo lo gestiona. Lo propio del editor (gizmos, iconos, selección) se dibuja encima y no altera la imagen de la escena.
- Aceptación: con la misma escena, cámara y resolución, la imagen del viewport del editor sin sus ayudas y la de Player coinciden píxel a píxel dentro de la tolerancia del ruido temporal, comprobado por un test; Player compila en Shipping y no enlaza `RealityEditor`, `RealityEditorUI`, `RealityAssetMeta`, Assimp ni DXC; arranca con solo los assets cocinados, sin perfiles ni metadatos.
- Nota: verificado en Windows (Debug y Shipping del Player); Linux y macOS quedan para la CI. `RealityEditor.Parity` da imágenes iguales píxel a píxel. La captura de Sandbox pasa a `sys.Capture.File` y `.Frame` (la escena, sin Dear ImGui). Un ajuste `r.*` de la capa del usuario del editor se avisa en el log al arrancar, porque el juego no lo tiene. El editor muestra los assets del perfil que se esté cocinando, así que para comparar con un juego exportado hay que elegir el mismo perfil.

Los tickets E.29a a E.29e completan 3.5 y 3.6 por exigencia del autor: Player respeta la política de compilación de shaders del proyecto y no tiene tirones. Van antes de exportar. Diseño, modos, invalidación y tests en `docs/architecture/pipeline-cache.md`.

**Decisiones del autor (E.29):** el modo por defecto es compilar al arrancar (`r.Pipelines.CreationMode` = `Precompile`), también en los juegos exportados. La pantalla de progreso de E.29c toma sus gráficos de ajustes, no de código fijo, para que E.29f la personalice. En modo en segundo plano, lo que aún no está compilado se dibuja en gris (material por defecto, como en Unreal y según la spec), con una CVar para ocultarlo hasta que esté listo.

### Ticket E.29a — Caché de pipelines: claves, guardado y medida
- Estado: Hecho | Agente: `reality-architect` (headers, hechos), `rhi-render-core-eng` | Módulo: RealityRHI, RealityRenderCore
- Depende de: E.27, 3.5 | Spec: §5 (R5.12)
- Alcance: `PipelineCreationMonitor` y `PipelineCreationBan` sobre la tabla de Vulkan-Hpp; `Shader::contentHash`, `PipelineKey` y `PipelineKeyBuilder`; `PipelineCacheFile` versión 2 con un archivo por GPU, las claves, la marca `.loading` y el tamaño máximo; `PipelineCacheSaver`; `r.PipelineCache.SimulatedDriverVersion`, solo en desarrollo.
- Archivos principales: `RealityRHI/Device, RealityRenderCore/Shaders`
- Aceptación: sin GPU: la clave no depende de direcciones, cambia con cada campo que cambia el pipeline y es igual en otra ejecución; un archivo cortado, de la versión 1, con otro driver o con un `m_keyCount` falso se rechaza. Con GPU: el monitor cuenta un pipeline creado directamente con NVRHI; una segunda ejecución solo da claves conocidas; con otro driver simulado, ninguna; terminar el proceso tras un guardado conserva el archivo; dos arranques sin primer frame descartan la caché. Cero errores de validación.
- Nota: verificado en Windows (Debug); Linux y macOS quedan para la CI. Sin prueba de terminar el proceso tras un guardado (la escritura es atómica). `GetKeys` recibe la versión de las claves y `ThreadPool` gana `SubmitBehind`. `ApplicationHost` ya usa la carpeta de caché por programa, confirma la carga y guarda al arrancar y al cerrar; el guardado periódico y el `PipelineCreationBan` en los frames son de E.29e.

### Ticket E.29b — Cola de compilación con urgencias
- Estado: Hecho | Agente: `rhi-render-core-eng` | Módulo: RealityRenderCore
- Depende de: E.29a, 3.6 | Spec: §5 (R5.12, R5.13)
- Alcance: `PipelineCompileQueue`, `PipelineUrgency` y `PipelineProgress` en `PipelineLibrary`; `Immediate` pasa a `Precompile` y con workers ningún `Request` crea en el hilo que llama; límites `r.Pipelines.LoadingWorkers` y `r.Pipelines.PlayingWorkers`; búsqueda por hash y `Update` solo sobre lo terminado.
- Archivos principales: `RealityRenderCore/Shaders`
- Aceptación: sin GPU: el orden por urgencia, `Raise`, el límite de workers, `Wait` de un trabajo sin empezar y la destrucción con trabajo pendiente; una tarea ajena del pool avanza con la cola llena. Con GPU: en los dos modos, `Request` bajo un `PipelineCreationBan` da `banned == 0`; `Recreate` conserva su comportamiento.
- Nota: verificado en Windows (Debug). `Request` sin urgencia pide como `InUse`. La CVar para ocultar lo que aún se dibuja en gris queda para E.29c, que es del renderer.

### Ticket E.29c — Renderer: pedir sin bloquear y pantalla de arranque
- Estado: Hecho | Agente: `graphics-shader-eng` | Módulo: RealityRenderer
- Depende de: E.29b, 8.2b | Spec: §5 (R5.11, R5.12, R5.13)
- Alcance: los pases piden sus pipelines sin `RequestNow` y `SceneRenderer::FinishCreation` comprueba el resultado; `MaterialPrograms::Prewarm` y urgencia al usarse; vistas de depuración bajo demanda; alternativas mientras falta un pipeline (cascadas por sombras RT, clusters indexados por meshlets); `StartupScreen` y su shader. No cambia la imagen final.
- Archivos principales: `RealityRenderer/Renderer, RealityRenderer/Material, RealityRenderer/Startup, Shaders/Startup`
- Aceptación: la misma imagen que antes con todo listo; el arranque sin caché usa varios workers y su tiempo, medido, baja respecto al actual; con el pipeline de las sombras RT retenido se ven las cascadas, y al llegar entra RT sin parpadeo; sin RT ni mesh shaders (`r.Device.DisabledFeatures`) no se pide ninguno de los suyos; un pase imprescindible que falla detiene el arranque con su motivo.
- Nota: verificado en Windows (Debug, RX 7900). Sin caché de la aplicación ni del driver, el arranque del renderer pasa de 5,6 s a 1,1 s (191 pipelines en serie frente a 133 en 15 workers); con caché, 3 ms de espera. `r.Pipelines.HideUnready` oculta lo pendiente en lugar de dibujarlo en gris. La pantalla se configura con `r.StartupScreen.*` y admite fondo y logotipo; mostrarla en la ventana es de E.29e: hasta entonces `FrameRenderer::Create` espera sin ella. Con `Precompile`, `PipelineStartup` debe esperar también a los `InUse`. Linux y macOS quedan para la CI.

### Ticket E.29d — Lista de pipelines del proyecto
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: RealityCore, AssetCooker
- Depende de: E.25a, E.26d, 8.2b | Spec: §5, §10 (R5.12, R10.22)
- Alcance: `Pipelines.rpipelines` (`PipelineSetFormat`, `PipelineSetView` y su escritor en el cooker), `MaterialProgramList` y `ProjectSettings/Pipelines.txt` en `ProjectLayout`. Puede hacerse en paralelo a E.29a a E.29c. Documenta el formato en `docs/formats`.
- Archivos principales: `RealityCore/Formats, RealityCore/Assets, RealityCore/Material, Tools/AssetCooker/Output`
- Aceptación: tests sin GPU: dos cocinados dan los mismos bytes; mil materiales con las mismas opciones dan un programa; un `.rmat` nuevo con otra opción lo añade también cuando el resto viene de la caché; un programa de `Pipelines.txt` aparece una vez; un shader sin registrar o sin su SPIR-V avisa con su nombre; un archivo dañado se rechaza; round trip del texto con un error que dice su línea.
- Nota: verificado en Windows (Debug); Linux y macOS quedan para la CI. El cooker gana `--shaders` (por defecto `Shaders/` junto a su ejecutable; la cocina del build no los comprueba) y `PipelineSetFormat::kMaxPrograms`. Que la exportación falle por un shader sin registrar o sin SPIR-V es de E.28a, que además copia el archivo. Formato en `docs/formats/rpipelines.md`.

### Ticket E.29e — Player y editor sin tirones
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine, RealityEditor, Apps
- Depende de: E.29c, E.29d, E.25e | Spec: §5 (R5.12, R5.13)
- Alcance: `PipelineStartup` en `ApplicationHost`, con la ventana atendida mientras se compila; guardado periódico; `PipelineCreationBan` en los frames; la lista del juego en Player, Sandbox y editor; `r.Pipelines.RecordFile`; avisos de programas no previstos; las CVars de compilación en el panel Project, con sus metadatos.
- Archivos principales: `RealityEngine/Application, Apps/Player, Apps/Editor, RealityEditor/Project`
- Aceptación: con Player y los dos modos, un material no previsto a mitad de partida da `banned == 0`; la segunda ejecución compila cero pipelines; con otro driver simulado se recompila todo una vez y la siguiente ejecución nada; en modo 0 el primer frame de la partida no usa el respaldo; la ventana se puede cerrar durante la barra de progreso, y con caché la barra no aparece; el modo del proyecto se cambia en el panel Project y Player lo respeta; en modo 1, el tiempo de frame del benchmark mientras se compila, medido y anotado; `RealityEditor.Parity` sigue igual.
- Nota: verificado en Windows (Debug; Player también en Release y Shipping, RX 7900); Linux y macOS quedan para la CI. `Player.Pipelines` comprueba cero pipelines en frames, segunda ejecución sin compilar, driver simulado y modo 1. `FrameRenderer` arranca en dos pasos (`Create`, `FinishCreation`) y Player gana `sys.Player.PipelineCacheDirectory` (solo desarrollo). Cerrar durante la barra se probó a mano en Windows. Modo 1 en frío (Release, sin VSync ni caché del driver): la compilación acaba en 1 o 2 frames, que coinciden con la carga de la escena (hasta 1,1 s también con todo en caché); después, 1,7 ms de media. No se midió con el benchmark de Sandbox. Ningún material de `Core_PBR` tiene opciones, así que el aviso de programa no previsto y la grabación solo se prueban en el renderer (con un shader de test), no el archivo que se escribe.

### Ticket E.29g — Carga de la escena sin tirones
- Estado: Hecho | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine, Apps
- Depende de: E.29e
- Alcance: mientras el cliente carga (`IApplicationClient::GetLoadProgress`), `ApplicationHost` mantiene la pantalla de arranque, con la barra incluyendo la carga, y dibuja la escena fuera de la vista (subidas, BLAS/TLAS, IBL, LUT DFG, primeras asignaciones); el tiempo del juego no avanza. `RenderAssets` reparte las subidas con `r.Loading.UploadBudgetMB` (32). El splash del editor espera también a los assets. Player y Sandbox usan la fase de carga.
- Aceptación: `Player.LoadFrames.Showcase` y `.Village` fallan si uno de los primeros `sys.Loading.CheckedFrames` (60) frames tras la carga supera `sys.Loading.MaxFrameMilliseconds` (200 en el test).
- Medido (Release, RX 7900 XTX, VSync activo). Antes, con un ejecutable nuevo para el driver: un frame de 1,1 a 1,3 s (BLAS 687 ms y TLAS 422 ms, compilación interna del driver); con su caché: 33 ms (Showcase) y 54 ms (Village) por subida de mallas y BLAS. Después: peor frame 10 ms en frío (la pantalla se ve unos 2,9 s) y 19 y 37 ms en caliente (listo a los 0,4 s).
- Queda: con VSync desactivado, una espera de unos 45 ms hacia el frame 100 (tiempos de GPU de los pases normales; probablemente el compositor al abrir la ventana, sin confirmar). Durante la compilación interna del driver la ventana no atiende eventos hasta unos 0,7 s. El editor no tiene la fase oculta del anfitrión: abrir una escena solo reparte las subidas. Linux y macOS quedan para la CI.

### Ticket E.29f — Pantalla de arranque personalizable
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine, RealityEditor
- Depende de: E.29c, E.25e, E.28a | Spec: §3 (R3.19)
- Alcance: el desarrollador integra la pantalla de compilación con su producto: imagen de fondo, logotipo, barra (posición y colores), textos y si muestra el porcentaje, como ajustes de despliegue editables en el panel Deploy, por perfil y con un valor común, con vista previa. El logotipo, el fondo y las demás imágenes son assets del proyecto, elegidos en el navegador y referenciados por su id: se cocinan y viajan dentro de los paquetes del juego, nunca como archivos sueltos, y Player los carga antes de compilar los pipelines.
- Aceptación: cambiar los ajustes cambia la pantalla de Player sin tocar código; dos perfiles pueden tener pantallas distintas; el juego exportado incluye esas imágenes aunque ninguna escena las use; sin ajustes se ve la de serie; una imagen que falta no impide arrancar.

### Ticket E.28a — Exportar el juego
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: RealityEditor, AssetCooker
- Depende de: E.27, E.25e, E.26d, E.29e
- Alcance: `AssetCooker --export --project --profile` (`ProjectExporter`), el mismo comando para el panel Deploy (`GameExport`, con progreso y cancelación) y para la CI: cocina el perfil, copia el Player de Shipping de su plataforma, que prepara el objetivo de CMake `PlayerPackage` con sus shaders, sin los de `Test/`, licencias y bibliotecas, y escribe `Game/` en `Builds/<perfil>/<juego>`, con los assets cocinados sueltos y `Pipelines.rpipelines`. El perfil no gana opciones aquí: las añaden E.28b, E.28c y E.29f. Diseño y cambios en lo que ya existe, en `docs/architecture/export.md`. La lógica de juego en C# entra con los tickets de scripting.
- Archivos principales: `Tools/AssetCooker/Project`, `RealityEditor/Deploy`, `Apps/Player`, `cmake`
- Aceptación: la carpeta exportada arranca el juego en una máquina sin el editor ni las fuentes de los assets; un test sin GPU recorre la carpeta y comprueba que no hay ningún fuente (modelos, imágenes que no sean `.dds`, `.ttf`, `.otf`, `.rmaterial`, `.rmatinst`) ni metadato (`.rmeta`, `.rimport`, `Assets.rcook`, tags, índice o caché del cooker); dos perfiles con distinto `MaxDimension` dan sus texturas con ese tamaño; sin escena inicial, o con un programa de la lista de pipelines sin sus shaders, falla y lo dice; la carpeta no tiene ninguna caché de pipelines ni `Pipelines.txt`; un fallo, o cancelar, deja la exportación anterior como estaba; una carpeta de salida que no es de una exportación, o con un archivo añadido, no se toca.
- Nota: verificado en Windows (export desde la línea de comandos y desde el panel Deploy, y juego exportado ejecutado desde otra carpeta). Linux queda para la CI; el paquete de macOS está sin probar en un Mac. «En una máquina sin el editor» se ha comprobado con una copia en este equipo, no en otro. Player no lleva los avisos propios del proyecto, como el `NOTICE` de su fuente.

### Ticket E.28b — Exportar en .pak
- Estado: Pendiente | Agente: `asset-cooker-qa-eng` | Módulo: RealityEditor, AssetCooker
- Depende de: E.28a, 20.3
- Alcance: la exportación empaqueta los assets en `.pak` y `GameContentLocator` los encuentra; las opciones de 20.2 se editan en el panel Deploy.
- Archivos principales: `Tools/AssetCooker/Project`, `Tools/AssetCooker/Pak`, `RealityCore/Project`
- Aceptación: el juego exportado se ve igual que con assets sueltos; el test de E.28a recorre también el índice de cada `.pak`; un `.pak` de otra plataforma se rechaza.

### Ticket E.28c — Icono del juego
- Estado: Pendiente | Agente: `asset-cooker-qa-eng` | Módulo: RealityAssetMeta, RealityEditor, AssetCooker
- Depende de: E.28a
- Alcance: icono e identificador del juego como ajustes de despliegue del perfil, elegido entre las imágenes del proyecto. La exportación lo escribe en los recursos del `.exe` (solo desde Windows), en un `.icns` con `Info.plist` en macOS, y en un `.png` con su `.desktop` en Linux.
- Archivos principales: `RealityAssetMeta`, `Tools/AssetCooker/Project`
- Aceptación: el juego exportado muestra su icono en el explorador de archivos y en la barra de tareas de cada sistema; sin icono se exporta igual que en E.28a; exportar para Windows desde otro sistema avisa de que no puede ponerlo.

### Ticket E.31 — Recocinar lo cambiado con el editor cerrado
- Estado: Hecho | Agente: `asset-cooker-qa-eng` | Módulo: RealityEditor, Apps/Editor
- Depende de: E.17
- Alcance: el editor con escritura cocina en cada arranque (en segundo plano, con las cachés del cooker) en lugar de decidirlo por las fechas de los archivos, y la copia de fuentes de `Library/Editor/Source` compara el contenido.
- Aceptación: un `.rmatgraph`, `.rmaterial`, textura, modelo, inclusión o shader del motor cambiado fuera del editor se ve al abrirlo, sin borrar `Library/`; un test sin GPU cambia un fuente conservando tamaño y fecha.

Los editores de animación, máquinas de estado, partículas, audio, terreno y curvas se añaden a su fase con la regla de entrega, sobre los núcleos de E.11b y E.20a a E.20d.

## Matriz de trazabilidad

| ID | Requisito | Tickets |
|---|---|---|
| R1.1 | Motor "Reality Engine", autor Brayan Rivas | 0.1 |
| R1.2 | C++20 para núcleo, renderer, física, audio, IA y herramientas | 0.1, 1.1, 2.1 |
| R1.3 | C# (.NET CoreCLR / Roslyn) para gameplay y grafos visuales | 17.1 |
| R1.4 | Plataforma Windows x64 | 0.2, 2.3 |
| R1.5 | Plataforma Linux x64 | 0.4, 2.3, 21.3 |
| R1.6 | Plataforma macOS ARM64 | 0.4, 2.5, 21.3 |
| R1.7 | NVRHI con Vulkan 1.3+ en Windows/Linux | 2.3, 2.4 |
| R1.8 | MoltenVK en macOS | 2.5, 21.3 |
| R1.9 | GLFW: ventanas multiplataforma | 2.1 |
| R1.10 | GLFW: multi-viewport | 9.7 |
| R1.11 | Entrada unificada: teclado, ratón, gamepads | 2.2 |
| R1.12 | VRR (G-Sync / FreeSync) por CVar | 12.12 |
| R1.13 | HDR10 Rec.2020 / PQ por CVar | 12.12 |
| R1.14 | Técnicas basadas en literatura e implementaciones validadas | 5.5, 21.4 |
| R1.15 | Calibración física según Google Filament | 5.3, 5.6, 5.7 |
| R1.16 | Uso de código permisivo (MIT, BSD, Apache 2.0) | 0.2, 21.4 |
| R1.17 | Una clase por archivo y SRP | 21.4 |
| R1.18 | Cero dependencias circulares entre módulos CMake | 0.1, 0.3 |
| R1.19 | CVars tipadas (bool, int, float, string) | 1.5, 1.9, 1.11 |
| R1.20 | CVars: persistencia .ini | 1.6, 1.9, 1.11 |
| R1.21 | CVars: callbacks en tiempo real | 1.5, E.30a |
| R1.22 | CVars: perfiles Low/Medium/High/Epic/Cinematic | 1.6, 1.9, 1.11, 21.1 |
| R1.23 | Consola interactiva en runtime | 6.9 |
| R2.1 | RealityCore: allocators propios | 1.2 |
| R2.2 | RealityCore: math GLM y coordenadas double | 1.3, 1.10 |
| R2.3 | RealityCore: thread pool | 1.4, 1.12 |
| R2.4 | RealityCore: reflexión C++20 | 1.7, 1.10 |
| R2.5 | RealityCore: serialización binaria | 1.8, 1.10 |
| R2.6 | RealityCore: lector/descifrador .pak | 20.1, 20.3 |
| R2.7 | RealityRHI: abstracción NVRHI | 2.3, 2.6 |
| R2.8 | RealityRenderCore: gestión de recursos GPU | 2.6, 3.3 |
| R2.9 | Capas CMake unidireccionales (10 módulos) | 0.1, 1.1, 15.1 |
| R2.10 | AssetCooker offline independiente con Assimp, DXC/Slang, MikkTSpace, meshoptimizer | 4.2, 4.4 |
| R2.11 | El runtime jamás enlaza ni incluye Assimp | 0.2, 0.3, 4.5 |
| R2.12 | Módulos del editor, sin dependencias desde el runtime y fuera de Shipping | E.1 |
| R3.1 | Main/Game Thread: lógica, ECS y scripts | 5.1, 17.3 |
| R3.2 | Render Thread dedicado con proxies y doble/triple buffer | 3.7, 5.4 |
| R3.3 | Physics Thread a paso fijo con barreras e interpolación | 15.2, 15.3 |
| R3.4 | Workers con work stealing | 1.4, 1.12 |
| R3.5 | Escena basada en EnTT | 5.1 |
| R3.6 | Reflexión y serialización de componentes | 1.7, 1.8, 1.10 |
| R3.7 | Prefabs | 6.10 |
| R3.8 | Escenas serializables, preparadas para Editor | 6.10 |
| R3.9 | TransformComponent: LWC 64-bit y conversión relativa a cámara | 1.3, 5.2, 5.4 |
| R3.10 | TransformComponent: jerarquía padre-hijo | 5.2 |
| R3.11 | Layers (máscaras) y Tags múltiples | 5.2 |
| R3.12 | Movilidad Static/Stationary/Movable | 5.2 |
| R3.13 | Core Node Graph System con pines tipados, reutilizable | 6.1, 6.2, 8.3a, 18.5, E.20a, E.20b, E.20c |
| R3.14 | Core Curves Parameter System (float, vector, gradiente) | 6.4 |
| R3.15 | Core Curves Calculation (Bezier, Hermite, Catmull-Rom, splines) | 6.3 |
| R3.16 | Core Tweening (easing, secuencias, callbacks) | 6.5 |
| R3.17 | Core Gizmos (líneas, círculos, arcos, cajas, esferas, flechas) | 6.6 |
| R3.18 | Core Outline Selection (stencil + Jump Flood) | 6.7 |
| R3.19 | Editor con núcleo unificado de widgets y el layout, skin y gráficos del editor anterior | E.2b, E.3a, E.3b, E.4, E.5a, E.5b, E.5c, E.12, E.15, E.16, E.19c, E.19d, E.19f, E.19g, E.23a, E.23b, E.25a, E.25b, E.25c, E.25d, E.25e, E.29f, E.30c, E.30d |
| R3.20 | Editor: modelo de datos común (componentes del motor y de scripts), undo y selección múltiple | E.9, E.11a, E.24 |
| R3.21 | Editor: núcleo centralizado de inspectores | E.11b, E.19e, E.20d, E.26e, E.30b |
| R4.1 | CoreCLR embebido multiplataforma | 17.1 |
| R4.2 | Hot-reload de ensamblados | 17.4 |
| R4.3 | Interop zero-allocation con punteros de función | 17.2 |
| R4.4 | API C# para entidades y componentes | 17.3 |
| R4.5 | API C# para física | 17.3 |
| R4.6 | API C# para input | 17.2 |
| R4.7 | API C# para CVars | 17.2 |
| R4.8 | Visual Scripting sobre Core Node Graph | 17.5 |
| R4.9 | Transpilación a .cs y compilación con Roslyn | 17.6 |
| R4.10 | Depuración con breakpoints reales | 17.7 |
| R4.11 | Exportar grafo a C# editable | 17.6 |
| R5.1 | Deferred rendering optimizado | 5.5, 5.6, 21.2 |
| R5.2 | RDG: aliasing de recursos transitorios | 3.1, 3.3, 21.2 |
| R5.3 | RDG: fusión de pases | 3.1, 3.4 |
| R5.4 | RDG: pass culling | 3.1, 3.2 |
| R5.5 | Forward+ para translúcidos | 7.6 |
| R5.6 | GPU frustum culling y LOD en compute con DrawIndexedIndirect | 7.1, 7.2 |
| R5.7 | DrawMeshTasks | 7.5 |
| R5.8 | HZB y oclusión en dos pasadas | 7.3 |
| R5.9 | Meshlets jerárquicos con LOD continuo por error en pantalla | 7.4, 7.5 |
| R5.10 | BLAS/TLAS y buffers de geometría para RT | 10.1, 10.2 |
| R5.11 | Fallback limpio sin Ray Tracing | 10.1, 10.2, 21.3, E.29c |
| R5.12 | Shaders: precompilación / caché SPIR-V al inicio | 0.5, 3.5, 4.4, E.29a, E.29b, E.29c, E.29d, E.29e |
| R5.13 | Shaders: compilación en background con fallback | 3.6, E.29b, E.29c, E.29e |
| R5.14 | FXAA | 12.2 |
| R5.15 | SMAA | 12.2 |
| R5.16 | TAA con variance clipping | 12.1, 12.3 |
| R5.17 | AMD FSR (SDK 2.4: FSR 4.1 y 3.1) | 14.1, 14.2 |
| R5.18 | NVIDIA DLSS 4+ | 14.1, 14.4 |
| R5.19 | Frame Generation | 14.1, 14.3, 14.5 |
| R5.20 | Ray Reconstruction | 14.1, 14.5 |
| R5.21 | Reducción de latencia: NVIDIA Reflex | 14.7 |
| R5.22 | Reducción de latencia: AMD Anti-Lag | 14.6 |
| R6.1 | Jerarquía Shader Base, Material Graph, Master, Instance | 8.1, 8.2, 8.3a, 8.3b1, 8.3b2, 8.3d, 8.3e, E.19a, E.19e, E.21a, E.21b |
| R6.2 | Parámetros de instancia en buffers bindless | 2.7, 8.2, E.19b, E.19e |
| R6.3 | Modo Opaque | 8.4 |
| R6.4 | Modo Alpha Blending | 7.6, 8.4 |
| R6.5 | Modo Dithered Alpha resuelto por TAA | 8.4, 8.11, 12.3 |
| R6.6 | Modo Masked (cutout) | 8.4 |
| R6.7 | Outlining de material | 6.7, 8.8 |
| R6.8 | Parallax Occlusion Mapping | 8.5 |
| R6.9 | Silhouette POM | 8.5 |
| R6.10 | Capa global de humedad (albedo y rugosidad por porosidad) | 8.6, 9.10 |
| R6.11 | Flujos de agua animados según normal y oclusión | 8.6, 9.10 |
| R6.12 | Core_PBR | 5.6 |
| R6.13 | Core_MultiLayer_PBR (estilo Substrate) | 8.7 |
| R6.14 | Core_PBR_Toon | 8.8 |
| R6.15 | Core_Particle | 19.2 |
| R6.16 | Core_PBR_DeferredDecal | 9.9 |
| R6.17 | Core_2D_Sprites_UI | 6.8 |
| R6.18 | Core_Fonts_UI (MSDF/SDF) | 6.8 |
| R6.19 | Core_Skin con SSS opcional | 8.9 |
| R6.20 | Core_Eyes (refracción y parallax) | 8.10 |
| R6.21 | Core_Vegetation (grass SSS y viento) | 19.8 |
| R6.22 | Core_Hair (anisotrópico, Dithered Alpha) | 8.11 |
| R6.23 | Core_Terrain con Terrain Blend | 19.4 |
| R6.24 | Core_Ocean | 19.6 |
| R6.25 | Registro extensible de shaders core | 8.1 |
| R7.1 | Unidades físicas de luz y presets calibrados | 5.6, 9.1, 11.3 |
| R7.2 | Cookies en todos los tipos de luz | 9.3 |
| R7.3 | PointLightComponent | 9.1 |
| R7.4 | DirectionalLightComponent | 5.3 |
| R7.5 | RectangleLightComponent (LTC) | 9.2 |
| R7.6 | SpotLightComponent | 9.1 |
| R7.7 | CastShadows por luz | 9.1, 9.4, 9.5 |
| R7.8 | CSM 1024-8192, máx. 4 cascadas, CVars | 9.4, 9.5 |
| R7.9 | RT Shadows | 10.3 |
| R7.10 | Sombras Hard | 9.4, 9.5 |
| R7.11 | PCF | 9.6, 9.5 |
| R7.12 | PCSS | 9.6, 9.5 |
| R7.13 | Cámara física (f-stop, obturación, ISO, focal, sensor) | 5.3, 12.4, 12.11 |
| R7.14 | Múltiples viewports | 9.7, E.22a, E.22b, E.23a |
| R7.15 | Camera Stacking por StackDepth | 9.7 |
| R7.16 | LayerMask por cámara | 9.7, 11.1 |
| R7.17 | Reflection probes esféricas | 9.8 |
| R7.18 | Reflection probes en caja con parallax correction | 9.8 |
| R7.19 | Deferred Decals PBR | 9.9 |
| R7.20 | Decals de humedad, flujos y splats de agua | 9.10 |
| R8.1 | Volumen de entorno global o BBox con mezcla | 11.1 |
| R8.2 | Activación por Layer u objeto/cámara | 11.1 |
| R8.3 | Viento: dirección, velocidad, ráfagas y flujo personalizado | 11.2 |
| R8.4 | Hora, latitud, longitud y avance automático | 11.3 |
| R8.5 | Posición física de Sol y Luna | 11.3 |
| R8.6 | Cielo de color sólido | 11.4 |
| R8.7 | Cielo HDR cubemap | 5.7, 11.4 |
| R8.8 | Cielo físico con multi-scattering Rayleigh/Mie | 11.4 |
| R8.9 | Nubes 2D | 11.5 |
| R8.10 | Nubes volumétricas | 11.6 |
| R8.11 | Weather System con presets | 11.9 |
| R8.12 | Lluvia con oclusión de techos y acumulación | 11.10 |
| R8.13 | Nieve con acumulación | 11.11 |
| R8.14 | Relámpagos | 11.12 |
| R8.15 | Exponential Height Fog | 11.7 |
| R8.16 | Niebla volumétrica y god rays | 11.8 |
| R8.17 | Exposición física y auto-exposición por histograma | 12.4 |
| R8.18 | AgX con presets Gentle/Normal/Punchy y HDR | 12.5, 12.12 |
| R8.19 | ACES 2.0 | 12.6 |
| R8.20 | Tonemapper Filmic | 12.6 |
| R8.21 | Tonemapper Neutral | 12.5 |
| R8.22 | LUT 3D | 12.7 |
| R8.23 | Color Correction (temperatura, tinte, saturación, contraste, LGG) | 12.7 |
| R8.24 | SSAO | 13.1 |
| R8.25 | HBAO | 13.1 |
| R8.26 | GTAO | 13.2 |
| R8.27 | RTAO | 13.3 |
| R8.28 | Planar Reflections | 13.5 |
| R8.29 | SSR físicamente correcto | 13.4 |
| R8.30 | RT Reflections | 13.6 |
| R8.31 | RT Refractions | 13.7 |
| R8.32 | Refracción en translúcidos y agua | 13.7, 19.6 |
| R8.33 | GI sin ruido ni ghosting | 13.8, 13.9, 13.10, 13.11, 13.12 |
| R8.34 | SSGI | 13.9 |
| R8.35 | Irradiance Volumes prebakeados | 13.10 |
| R8.36 | DDGI | 13.11 |
| R8.37 | RTGI | 13.12 |
| R8.38 | Bloom físico multi-escala | 12.8 |
| R8.39 | Lens Flares con Dirty Lens | 12.8 |
| R8.40 | Sun Shafts | 12.8 |
| R8.41 | Vignette | 12.9 |
| R8.42 | Chromatic Aberration | 12.9 |
| R8.43 | Motion Blur de cámara | 12.10 |
| R8.44 | Per-Object Motion Blur | 12.1, 12.10 |
| R8.45 | DOF con bokeh | 12.11 |
| R8.46 | Autofocus por Tag, LayerMask o Transform | 12.11 |
| R8.47 | Film Grain | 12.9 |
| R9.1 | Partículas GPU como assets sobre Node Graph | 19.1 |
| R9.2 | Partículas: iluminación y sombras | 19.2 |
| R9.3 | Partículas: distorsión y soft particles | 19.2 |
| R9.4 | Partículas controladas por Curves | 19.1 |
| R9.5 | Océano espectral con olas | 19.5 |
| R9.6 | Interacción con el agua | 19.7 |
| R9.7 | Espuma | 19.6 |
| R9.8 | Cáusticas | 19.6 |
| R9.9 | Ríos con flujo direccional | 19.7 |
| R9.10 | Agua en volúmenes localizados | 19.5 |
| R9.11 | Terrenos de mallas dinámicas en 64 bits | 19.3, 20.7 |
| R9.12 | Particionado espacial y optimización de terreno | 19.3 |
| R9.13 | Vegetación instanciada con viento y LODs | 19.8 |
| R9.14 | Vegetación con meshlets | 19.9 |
| R9.15 | Vegetación voxel a distancia sin popping | 19.10 |
| R10.1 | Jolt multihilo | 15.1, 15.2 |
| R10.2 | Física sincronizada con ECS | 15.3 |
| R10.3 | NavMesh con Recast/Detour | 18.1 |
| R10.4 | Agentes de tamaño variable | 18.1, 18.2 |
| R10.5 | Componentes de navegación | 18.2 |
| R10.6 | AI Logic State Machine sobre Node Graph | 18.3 |
| R10.7 | GPU Skinning | 16.4 |
| R10.8 | Morph Targets | 16.5 |
| R10.9 | Skeleton Sockets | 16.6 |
| R10.10 | Colisionadores por hueso | 16.9 |
| R10.11 | Ragdolls | 16.9 |
| R10.12 | Curvas de animación | 16.3 |
| R10.13 | Anim Notifies | 16.3 |
| R10.14 | Animation State Machine con nodos de mezcla | 16.7 |
| R10.15 | Keyframe Animation: crear y reproducir | 16.8 |
| R10.16 | Audio espacial 3D | 18.4 |
| R10.17 | Audio Cues sobre Node Graph | 18.5 |
| R10.18 | Formato .rscene | 6.10, 20.5, E.26a, E.26b, E.26f |
| R10.19 | Formato .rprefab | 6.10, 20.5 |
| R10.20 | Texturas DDS con mipmaps, BC1-BC7 y BC6H | 4.1, 4.3, 4.6 |
| R10.21 | LUT .cube / .dds | 12.7 |
| R10.22 | Formatos .rmat y .rmatgraph | 4.1, 8.3a, 8.3b1, 8.3c, 20.5, E.19a, E.21a, E.21b, E.26a, E.26b, E.26f |
| R10.23 | Formato .rparticle | 19.1, 20.5 |
| R10.24 | Formato .rmesh con LOD y meshlets | 4.1, 4.2, 7.4 |
| R10.25 | Formato .rskel con sockets y colisionadores | 16.1, 16.2 |
| R10.26 | Formato .ranim con curvas y eventos | 16.1, 16.2, 16.8 |
| R10.27 | Formato .rdata (tablas) | 20.4 |
| R10.28 | Formato .rscriptgraph | 17.5, 20.5 |
| R10.29 | .pak con LZ4/Zstd | 20.1, 20.2, 20.3 |
| R10.30 | .pak con bundles | 20.1, 20.2 |
| R10.31 | .pak con cifrado AES | 20.1, 20.2, 20.3 |
| R10.32 | Importar GLB | 4.2 |
| R10.33 | Importar FBX | 16.2 |
| R10.34 | Importar OBJ | 4.2 |
| R10.35 | Importar JPG, PNG, TGA, TIFF | 4.3 |
| R10.36 | Importar HDR y EXR | 4.3 |
| R10.37 | Importar LUTs | 12.7 |
| R10.38 | Streaming asíncrono de assets y mundo | 20.6, 20.7 |

## Riesgos

| Riesgo | Mitigación |
|---|---|
| NVRHI no funciona sobre MoltenVK | Ticket 2.5 temprano, antes de construir encima |
| Sin GPU NVIDIA ni equipos Linux/macOS | Tickets marcados; verificar antes de cerrar 14 y 21 |
| «Cero ruido y ghosting» es cualitativo | Ticket 13.8 fija métricas antes de implementar GI |
| Alcance muy grande | Cada fase termina en un estado ejecutable |
| Cambios de API en SDKs externos | Versiones fijadas y verificación en documentación oficial |
| El editor y el renderer se estorban | Pista paralela por hitos; worktree propio; E.4, E.19c, E.22a y E.22b entre tickets de renderer |
| Cada edición de un grafo crea shaders y pipelines | Retardo, caché por código y liberación en 8.3e |
| Un grafo Masked libre no tiene huecos en sombras y reflejos RT | Aviso en el nodo; el patrón factor · vértice · textura sí los tiene |
| Un bloqueo de la GPU o del driver pierde trabajo sin guardar | Copia de recuperación (E.13), cooker en otro proceso (E.17) y validación en Debug |
| Renombrar un tipo reflejado invalida los archivos que lo contienen | No renombrar tipos; decidir si se añaden alias de nombre antes del Ticket 6.10 |
