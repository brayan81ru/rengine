# REALITY ENGINE — Especificación Técnica Maestra y Arquitectura de Ingeniería

> **INSTRUCCIÓN DE EJECUCIÓN PARA CLAUDE CODE (MODO BOOTSTRAP / `opusplan`):**
> Lee esta especificación técnica de principio a fin. **NO escribas código C++ ni shaders todavía.**
> Tu única misión inicial es montar la infraestructura completa de ingeniería agéntica para **Reality Engine** de forma que ninguna feature quede fuera del plan de desarrollo:
> 1. Crea `CLAUDE.md` en la raíz del repositorio con todas las reglas arquitectónicas, SRP estricta (1 clase = 1 archivo `.h`/`.cpp` corto y cohesivo), calibración física basada en Google Filament, aislamiento multiplataforma y separación total entre `Tools/AssetCooker` (Assimp/DXC) y el `Runtime` (formatos binarios propietarios + `.pak`).
> 2. Crea la carpeta `.claude/agents/` con los **7 subagentes especializados** definidos en la **Sección 11**, configurando su YAML frontmatter, permisos de herramientas y modelos (`model: opus` únicamente para arquitectura y gráficos/shaders; `model: sonnet` para sistemas RHI, ECS/animación, física/IA/audio, scripting C# y cooker/QA).
> 3. Crea `docs/roadmap/MASTER_PLAN.md` cubriendo **el 100 % de los requerimientos listados en este documento**, desglosados en fases ordenadas por dependencias técnicas reales y divididas en **Tickets atómicos y verificables** (`Ticket 1.1`, `Ticket 1.2`, etc.), donde cada ticket sea lo suficientemente acotado para implementarse y compilar limpiamente vía CMake en una sola sesión.

---

## 1. Arquitectura Base, Plataformas y Reglas de Ingeniería
* **Nombre del Motor:** **Reality Engine**.
* **Autor:** **Brayan Rivas**.
* **Lenguajes Principales:**
  * **C++20** para el núcleo del motor, renderizador, física, audio, IA y herramientas.
  * **C# (.NET CoreCLR / Roslyn)** para scripting de gameplay y compilación de grafos visuales.
* **Plataformas Objetivo:** Windows (x64), Linux (x64) y macOS (Apple Silicon / ARM64).
* **API Gráfica y Gestión de Ventanas:**
  * **NVRHI** utilizando **Vulkan 1.3+** como API gráfica predeterminada en Windows/Linux y **MoltenVK** en macOS.
  * **GLFW** para gestión de ventanas multiplataforma, soporte multi-viewport y entrada unificada (teclado, ratón, gamepads).
  * **VRR (Variable Refresh Rate):** Soporte para G-Sync / FreeSync configurable mediante `CVar`.
  * **HDR (High Dynamic Range):** Salida HDR10 (*Rec.2020 / PQ*) configurable mediante `CVar`.
* **Validación Técnica y Calibración Física:**
  * Todas las técnicas de renderizado deben basarse en implementaciones oficiales y literatura académica validada (SIGGRAPH, Frostbite, Unreal Engine).
  * Todos los parámetros de iluminación, BRDFs, unidades lumínicas (Lux, Lumen, Candela) y cámara física deben tomar como referencia exacta los modelos físicamente calibrados de **Google Filament**.
  * Se autoriza referenciar, utilizar 1:1 o adaptar código de terceros con licencias permisivas (MIT, BSD, Apache 2.0) para reducir tiempos de desarrollo y ganar precisión matemática.
* **Reglas Inviolables de Diseño y Código (SRP):**
  * **Una clase por archivo (`.h` / `.cpp`)**.
  * Implementaciones cortas, limpias y con una única responsabilidad (Single Responsibility Principle) para facilitar el mantenimiento, la extensión del sistema y la integración sin errores.
  * Cero dependencias circulares entre módulos CMake.
* **Sistema de Configuración Avanzado (`CVars`):**
  * Registro global tipado (`bool`, `int`, `float`, `string`) con persistencia en archivos `.ini`, *callbacks* de actualización en tiempo real, perfiles de escalabilidad (`Low`, `Medium`, `High`, `Epic`, `Cinematic`) y consola interactiva en tiempo de ejecución.

---

## 2. Arquitectura Modular (Capas CMake)
El proyecto se estructura en librerías con flujo de dependencias estrictamente unidireccional (ninguna capa inferior puede incluir headers de una capa superior):

1. `RealityCore`: Gestión de memoria (Custom Allocators), Math (GLM + coordenadas 64 bits `double`), `CVars`, Thread Pool, Reflexión C++20, Serialización binaria, Lector/Descifrador `.pak`, Core Node Graph System, Core Curves Parameter System, Core Curves Calculation System y Core Tweening System.
2. `RealityRHI`: Abstracción sobre NVRHI (Vulkan / MoltenVK), barreras de recursos, *Transient Resource Pool*, *Bindless Descriptors*, preparación de estructuras Ray Tracing (**BLAS / TLAS**) y capa abstracta de Escaladores (*Upscalers*).
3. `RealityRenderCore`: Render Dependency Graph (**RDG / Frame Graph**), gestor de compilación de shaders SPIR-V (inicio y background) y gestión de recursos GPU.
4. `RealityRenderer`: Pipeline Deferred/Forward+ hiper-optimizado, GPU Culling + HZB, Meshlets, Materiales PBR, Iluminación, Sombras, Entorno/Clima, GI, Post-Procesado, Partículas GPU, Terrenos, Océano/Ríos, Vegetación y Gizmos/Outlines.
5. `RealityPhysics`: Integración multihilo desacoplada con **Jolt Physics**.
6. `RealityAudio`: Motor de audio espacial 3D conectado al Core Node Graph System para composición de sonidos.
7. `RealityAI`: Generación de mallas de navegación con **Recast & Detour**, agentes de tamaño variable y máquinas de estados lógicas basadas en nodos.
8. `RealityScripting`: Host embebido de **.NET (CoreCLR)** para scripts en C# y transpilador **Visual Scripting → C# (Roslyn)**.
9. `RealityEngine`: ECS (**EnTT**), Escena, `TransformComponent` (LWC 64-bit, Layers, Tags, Movilidad), Cámaras físicas, Luces físicas, Animación (GPU Skinning, AnimGraph, Ragdolls, Keyframes) y *On-Demand Async World Streaming*.
10. `Tools/AssetCooker`: Herramienta **offline** independiente que integra **Assimp**, **DXC/Slang**, **MikkTSpace** y **meshoptimizer** para importar formatos externos a los formatos binarios propietarios de Reality Engine y empaquetarlos en `.pak`. **El Runtime jamás enlaza ni incluye Assimp.**
11. `RealityEditorUI`: Núcleo unificado de interfaz del editor sobre **Dear ImGui** (tema, fuentes, iconos, widgets, diálogos y paneles). Solo depende de `RealityCore`.
12. `RealityEditor`: Editor del motor (modelo de propiedades, selección, *undo*, inspectores, *viewport* y documentos) sobre `RealityEditorUI` y los módulos de runtime. Su ejecutable es `Apps/Editor`. **Ningún módulo de runtime depende del editor y Shipping no lo incluye.**

---

## 3. Core Systems, Concurrencia y Herramientas Base (Editor-Ready)
* **Modelo de Concurrencia Multi-Hilo:**
  * **Main / Game Thread:** Lógica de juego, actualización del ECS y ejecución de scripts C#.
  * **Dedicated Render Thread:** Hilo de renderizado dedicado desacoplado mediante *Double/Triple Buffering* de *Render Proxies* (patrón UE4).
  * **Dedicated Physics Thread:** Hilo de físicas independiente con **Jolt Physics** ejecutándose a *Fixed Timestep* y sincronizado perfectamente con la actualización del ECS mediante puntos de barrera e interpolación.
  * **Worker / Async Streaming Pool:** Pool de hilos con *Work Stealing* para compilación de shaders en paralelo, *culling*, descompresión de paquetes y streaming de mundo abierto.
* **ECS (`EnTT`), Reflexión y Serialización:**
  * Gestión íntegra de la escena y sus elementos basada en **EnTT**.
  * Sistema de **Reflexión C++20** y serialización automática para componentes, prefabs, escenas e integración con el Editor.
  * **Componente Base `TransformComponent`:**
    * Precisión de **64 bits (`double`)** en coordenadas de mundo (*Large World Coordinates*) convertidas a espacio relativo a cámara (`float` 32 bits) en el *Render Thread*.
    * Jerarquía padre-hijo.
    * **Layers y Tags:** Replicando la funcionalidad de Unity (máscaras de bits por capa y etiquetas múltiples).
    * **Movilidad:** Replicando la funcionalidad de Unreal Engine (`Static`, `Stationary`, `Movable`).
* **Sistemas Core Reutilizables (Diseñados para Futuro Editor):**
  * **Core Node Graph System:** Abstracción genérica de grafos de nodos y pines tipados reutilizable en:
    1. *Material Graphs*
    2. *GPU Particles*
    3. *Animation State Machines*
    4. *Visual Scripting*
    5. *AI Logic State Machines*
    6. *Composición de sonidos (Audio Cues)*
  * **Core Curves Parameter System:** Evaluación de curvas de parámetros dinámicos (`float`, vectores, gradientes de color) para materiales, partículas, animación y post-procesado.
  * **Core Curves Calculation System:** Motor matemático para calcular y muestrear todo tipo de curvas (Bezier, Hermite, Catmull-Rom, Splines) preparado para dibujar curvas en un futuro editor.
  * **Core Tweening System:** Sistema de interpolación temporal (*easing functions*, secuencias, *callbacks*) para propiedades y transformaciones.
  * **Core Gizmos System:** Sistema de dibujado y shaders dedicados de líneas, círculos, arcos, cajas, esferas y flechas para visualizar *gizmos*, *helpers* y volúmenes de depuración.
  * **Core Outline Selection System:** Shader y pase dedicado (*Stencil + Jump Flood Algorithm*) para seleccionar y resaltar objetos en escena.
* **Editor (`RealityEditorUI`, `RealityEditor`):** se desarrolla en paralelo al renderizador, con el mismo layout, skin y gráficos del editor anterior del autor.
  * **Núcleo unificado de widgets** con un único skin.
  * **Modelo de datos y comportamiento** común para componentes del motor y componentes de scripts, con *undo* y selección múltiple.
  * **Núcleo centralizado de inspectores** para distintos escenarios (entidades, assets, materiales, `CVars`, grafos).

---

## 4. Scripting: C# y Visual Scripting (`RealityScripting`)
* **Scripting en C#:**
  * Runtime **.NET (CoreCLR)** embebido multiplataforma (Windows, Linux, macOS) con soporte para recarga en caliente (*Hot-Reload*) de ensamblados `.dll`.
  * Interoperabilidad de alto rendimiento C++20 ↔ C# (*zero-allocation interop* mediante punteros de función no administrados) para acceder a entidades EnTT, componentes, física, input y `CVars`.
* **Visual Scripting (Compilado a C#):**
  * Construido sobre el **Core Node Graph System**.
  * **Compilación interna a C#:** Todo grafo de Visual Scripting se transpila automáticamente a código fuente **`.cs`** estructurado y se compila mediante **Roslyn**, obteniendo rendimiento nativo de C#, depuración con puntos de interrupción reales y capacidad de exportar el grafo a código C# editable.

---

## 5. Renderizador Avanzado (`RealityRHI`, `RealityRenderCore`, `RealityRenderer`)
* **Deferred Rendering Hiper-Optimizado:**
  * Diseño inteligente de pases mediante **Render Dependency Graph (RDG)** para reutilizar al máximo *Render Targets* en VRAM (*Transient Resource Aliasing*), fusionar pases compatibles y eliminar pases redundantes (*Pass Culling*).
  * Soporte híbrido **Forward+** para materiales traslúcidos.
* **Optimizaciones GPU-Driven:**
  * **GPU Culling:** *Frustum Culling* y selección de LOD en *Compute Shaders* mediante `DrawIndexedIndirect` / `DrawMeshTasks`.
  * **HIZ (Hierarchical Z-Buffer):** *Two-Pass Occlusion Culling* en GPU.
  * **Soporte de Meshlets (estilo Nanite):** Clusterización jerárquica de mallas con selección continua de nivel de detalle por error proyectado en pantalla.
* **Preparación para Ray Tracing:**
  * Todas las estructuras de aceleración (**BLAS / TLAS**) y buffers de geometría preparados en la capa RHI para compatibilidad total con Ray Tracing (activable donde Vulkan RT esté disponible y con *fallback* limpio en plataformas sin RT como MoltenVK).
* **Compilación de Shaders (Configurable por `CVars`):**
  * Modo 1: Precompilación / carga de caché SPIR-V al iniciar el *runtime*.
  * Modo 2: Compilación en *background* (en paralelo) con shader de respaldo (*fallback*) mientras finaliza la compilación.
* **Anti-Aliasing (Configurable por `CVars`):**
  * `FXAA`
  * `SMAA`
  * `TAA` (con *variance clipping* para evitar *ghosting*)
* **Escaladores (Configurables por `CVars`):**
  * **AMD FSR 3.4+**
  * **NVIDIA DLSS 4+**
  * Soporte para **Frame Generation**.
  * Soporte para **Ray Reconstruction**.
  * Soporte para **Reducción de Latencia** (NVIDIA Reflex / AMD Anti-Lag según hardware/plataforma).

---

## 6. Materiales y Catálogo de Shaders Core
* **Estructura Jerárquica:** `Shader Base (HLSL)` → `Material Graph (Node-Based)` → `Material Master` → `Material Instance` (parámetros en buffers *Bindless*).
* **Características Globales de Material (Opcionales / Toggleables):**
  * Modos de transparencia: *Opaque*, *Alpha Blending*, *Dithered Alpha* (dithering resuelto por TAA), *Cutout Transparency (Masked)*.
  * Efectos de superficie: *Outlining*, *Parallax Occlusion Mapping (POM)* y *Silhouette POM (SPOM)*.
  * **Capa Global de Humedad y Flujos de Agua:** Soporte global en los materiales para mapas/capas de humedad (oscurecimiento de albedo y reducción de rugosidad por porosidad) y flujos animados de agua escurriendo según la normal del mundo y oclusión.
* **Catálogo de Shaders Core:**
  1. `Core_PBR`: Shader PBR estándar físicamente calibrado (Google Filament).
  2. `Core_MultiLayer_PBR`: Shader PBR multicapa estilo *Substrate* (mezcla física de capas de materiales).
  3. `Core_PBR_Toon`: Shader PBR estilizado (*cel-shading* con control de rampas y *outlining*).
  4. `Core_Particle`: Shader para partículas GPU (iluminación, sombras, distorsión, *soft particles*).
  5. `Core_PBR_DeferredDecal`: Shader PBR para *Deferred Decals*.
  6. `Core_2D_Sprites_UI`: Shader *unlit* para sprites 2D e interfaz de usuario.
  7. `Core_Fonts_UI`: Shader *unlit* para fuentes de UI (soporte MSDF/SDF nítido).
  8. `Core_Skin`: Shader de piel con *Subsurface Scattering (SSS)* opcional.
  9. `Core_Eyes`: Shader de ojos con refracción de córnea y *Parallax* de iris.
  10. `Core_Vegetation`: Shader de vegetación con *Grass SSS* opcional y animación por viento.
  11. `Core_Hair`: Shader de cabello con sombreado anisotrópico y *Dithered Alpha* resuelto por TAA.
  12. `Core_Terrain`: Shader de terreno con *Terrain Blend Support* (opcional/toggleable) para mezclar suavemente objetos y rocas sobre el terreno.
  13. `Core_Ocean`: Shader de océano, agua y ríos con simulación espectral, refracción, cáusticas y espuma.
  14. *Extensible:* Arquitectura preparada para registrar nuevos shaders core fácilmente.

---

## 7. Luces, Sombras, Cámaras, Sondas y Decals
* **Luces (`LightComponent`):**
  * Unidades físicas reales (Lux, Lumen, Candela) y presets por defecto calibrados para cada tipo de luz (Sol, Luna, Bombilla, etc.).
  * Soporte para **Texturas Cookies** proyectadas en todos los tipos de luz.
  * Tipos implementados:
    * `PointLightComponent` (Puntuales)
    * `DirectionalLightComponent` (Direccionales)
    * `RectangleLightComponent` (Rectangulares / Área LTC)
    * `SpotLightComponent` (Focales)
* **Sombras (`CastShadows` boolean configurable por luz):**
  * **CSM (Cascaded Shadow Maps):** Resoluciones `1024`, `2048`, `4096`, `8192`, máximo de **4 cascadas**, con todos los parámetros configurables detalladamente mediante `CVars`.
  * **RT Shadows:** Sombras por Ray Tracing.
  * **Filtros de Sombra:** *Hard (Duras)*, *PCF* y *PCSS*, con parámetros configurables detalladamente mediante `CVars`.
* **Cámaras (`CameraComponent`):**
  * Parámetros con unidades físicas reales (apertura f-stop, velocidad de obturación, ISO, distancia focal, sensor).
  * Soporte para múltiples *Viewports*.
  * **Camera Stacking:** Apilado de múltiples cámaras controlado mediante profundidad (`StackDepth`).
  * **LayerMask:** Definición exacta de qué *Layers* renderiza cada cámara.
* **Reflection Probes:**
  * Componentes y gestión completa de sondas de reflexión (esféricas y en caja con *Parallax Correction*).
* **Deferred Decals System:**
  * Sistema completo de *Deferred Decals* PBR con soporte específico para mapas/capas de humedad, flujos de agua corriendo y *splats*/salpicaduras de agua basadas en normales.

---

## 8. Entorno (`EnvironmentComponent`), Atmósfera, GI y Post-Procesado
* **Volumen de Entorno:**
  * **Tipo de Volumen:** *Global* o *Localizado (BBox Volume)* con distancia de mezcla.
  * **Activación:** Configurable por *Layer* o por entrada de objeto/cámara en el volumen (estilo Unity).
* **Viento (`Wind`):**
  * Configuración global dentro del volumen: dirección, velocidad, cadencia/ráfagas y soporte para vectores de flujo de viento personalizados.
* **Tiempo y Astronomía (`Time`):**
  * Control detallado de hora, longitud, latitud, avance automático del tiempo y vinculación física de la posición y movimiento de los astros (Sol y Luna).
* **Tipo de Cielo (`Sky`):**
  * *Color Sólido*
  * *HDR Cubemap*
  * *Physically Sky* (vinculado a los parámetros de tiempo y viento del volumen):
    * Parámetros completos de **Atmospheric Multi-Scattering** (Rayleigh y Mie).
    * **Nubes (Sí/No, Tipo y parámetros por tipo):**
      * *2D Clouds*
      * *Volumetric Clouds*
    * **Weather System:** Sistema de clima detallado con presets capaz de acceder y modificar dinámicamente los parámetros de cielo, nubes y viento:
      * **Rain (Lluvia):** Con oclusión de techos (detección de cobertura superior) y acumulación dinámica de agua/humedad usando el sistema de *Deferred Decals* y materiales.
      * **Snow (Nieve):** Acumulación progresiva en superficies.
      * **Relámpagos (Lightning):** Destellos atmosféricos y emisión de luz transitoria.
* **Niebla (`Fog` — Sí/No y parámetros detallados por tipo):**
  * *Niebla normal* (Exponential Height Fog).
  * *Niebla volumétrica* (soporte total de niebla volumétrica 3D y luces volumétricas / *god rays*).
* **Exposición (`Exposure`):**
  * Control detallado con parámetros físicos y **Auto-Exposición** por histograma (activa por defecto).
* **Tone Mapper y Color:**
  * **AgX** con soporte HDR y presets por defecto: `Gentle`, `Normal`, `Punchy`.
  * **ACES 2.0**
  * **Filmic**
  * **Neutral**
  * Soporte de **Texturas LUT 3D**.
  * **Color Correction:** Activación (Sí/No) + parámetros detallados (temperatura, tinte, saturación, contraste, Lift/Gamma/Gain).
* **Ambient Occlusion (Sí/No, Tipo y parámetros por tipo):**
  * `SSAO`
  * `HBAO`
  * `GTAO`
  * `RTAO`
* **Reflections (Sí/No, Tipo y parámetros detallados por tipo):**
  * Soporte para **Planar Reflections** configurables.
  * `SSR` (Physically Corrected).
  * `RTReflections`.
* **Refractions:**
  * `RTRefractions` (y soporte de refracción en materiales traslúcidos/agua).
* **Global Illumination (`GI` — Sí/No, Tipo y parámetros por tipo):**
  * *Requisito crítico:* Énfasis extremo en optimización, reducción de ruido y eliminación de *ghosting* (**tolerancia cero a ruido y ghosting**).
  * `SSGI` (Screen-Space Global Illumination — solución rápida).
  * `Irradiance Volumes GI` (solución pre-bakeada estática).
  * `DDGI` (solución RT dinámica con probes).
  * `RTGI` (solución RT con rayos).
* **Post-Processing (Activación Sí/No individual + parámetros detallados):**
  * **Bloom** (físico multi-escala).
  * **Lens Flares** (con soporte para textura *Dirty Lens*).
  * **Sun Shafts** (*Crepuscular Rays*).
  * **Vignette**.
  * **Chromatic Aberration**.
  * **Motion Blur** (cámara).
  * **Per-Object Motion Blur**.
  * **DOF (Depth of Field):** Con soporte *Bokeh* y enfoque automático basado en objeto (configurable por `Tag`, `LayerMask` o referencia a `Transform`).
  * **Cinematic Film Grain:** Físicamente correcto y configurable.

---

## 9. Mundos Abiertos, Terrenos, Agua, Partículas y Vegetación
* **Partículas GPU (Node-Based):**
  * *Assets* instanciables construidos sobre el *Core Node Graph System*.
  * Soporte óptimo de iluminación y sombras, distorsión por refracción, *soft particles* y parámetros controlados mediante el *Core Curves Parameter System*.
* **Sistema Completo de Agua, Océano y Ríos:**
  * Simulaciones inspiradas en *Crimson Desert* (espectro oceánico, olas, interacción, espuma, cáusticas y flujo direccional en ríos) que pueden ser embebidas en volúmenes localizados.
* **Terrenos Grandes Basados en Mallas (Estilo Unreal Engine):**
  * Terrenos basados en mallas dinámicas con precisión de **64 bits (`double`)**, particionamiento espacial y optimización extrema para mundos abiertos.
* **Vegetación Avanzada:**
  * Soporte para **vegetación tradicional** (instancing con viento y LODs).
  * Soporte para **vegetación geométrica basada en meshlets y voxels en la distancia** (solución estilo Unreal Engine para densidad masiva sin *popping*).

---

## 10. Física, Inteligencia Artificial, Animación y Pipeline de Assets
* **Física (`RealityPhysics`):**
  * Simulación multihilo basada en **Jolt Physics**.
  * Ejecución en hilo de físicas dedicado y sincronizado perfectamente con la actualización del ECS.
* **Inteligencia Artificial (`RealityAI`):**
  * Integración con **Recast & Detour** para generación de mallas de navegación (*NavMesh*).
  * Soporte para **agentes de tamaño variable** (múltiples radios/alturas).
  * Componentes de navegación avanzados y **AI Logic State Machine** basada en el *Core Node Graph System*.
* **Animación (`RealityEngine`):**
  * **GPU Skinning** y **Morph Targets** (Blend Shapes).
  * **Skeleton Sockets** (anclaje de objetos/componentes a huesos).
  * **Skeleton Physics:** Generación de colisionadores físicos por hueso y **Ragdolls** basados en física (Jolt).
  * Soporte para **curvas de animación** y **eventos de animación (Notifies)**.
  * **Animation State Machine:** Gestión de estados y parámetros basada en el *Core Node Graph System* con amplia variedad de nodos y funciones de mezcla/ajuste.
  * **Keyframe Animation System:** Sistema de animación por *keyframes* capaz de generar y reproducir animaciones en nuestro formato propietario.
* **Assets, Formatos Propietarios y World Streaming:**
  * **Formatos Propios de Assets:**
    * Escenas (`.rscene`)
    * Prefabs (`.rprefab`)
    * Texturas: **DDS** directamente con soporte de *mipmaps*, compresión bloque (BC1–BC7) y HDR (BC6H).
    * Texturas LUT: Formatos estándar (`.cube` / `.dds`).
    * Materiales (`.rmat`) y Grafos de Materiales (`.rmatgraph`).
    * Partículas (`.rparticle`).
    * Mallas y Mallas Animadas (`.rmesh`) con soporte de **LOD** y **Meshlets**.
    * Esqueletos (`.rskel`) con soporte para *sockets* y colisionadores físicos.
    * Animaciones (`.ranim`) con soporte de curvas y eventos.
    * Assets de gestión de datos y tablas de datos (`.rdata`).
    * Grafos de Visual Scripting (`.rscriptgraph`).
  * **Paquetes (`.pak`):**
    * Sistema de empaquetado con opciones de compresión (**LZ4 / Zstd**), separación en *bundles* y claves/encriptación (AES) para seguridad.
  * **Importación Offline (Assimp en `Tools/AssetCooker`):**
    * Conversión a nuestros formatos propietarios desde: `GLB`, `FBX`, `OBJ` y texturas (`JPG`, `HDR`, `EXR`, `PNG`, `TGA`, `TIFF`, `LUTs`).
  * **Runtime Streaming:**
    * **On-Demand Async Assets Streaming / World Streaming** en tiempo de ejecución para juegos de mundo abierto.

---

## 11. Equipo de Subagentes Especializados (`.claude/agents/`)
Claude Code debe crear exactamente estos **7 archivos de agente** en `.claude/agents/` con su YAML frontmatter, herramientas restringidas por rol y asignación óptima de modelos para `opusplan`:

1. `reality-architect.md` (`model: opus`)
   * **Rol:** Principal Engine Architect.
   * **Responsabilidad:** Diseña exclusivamente archivos de cabecera (`.h`), contratos entre módulos, el Render Dependency Graph (RDG), las cabeceras binarias de los formatos propios/`.pak` y desglosa los tickets en `MASTER_PLAN.md`. **Tiene prohibido escribir archivos `.cpp` o `.hlsl`.**
2. `rhi-render-core-eng.md` (`model: sonnet`)
   * **Rol:** RHI & RenderCore Systems Engineer.
   * **Responsabilidad:** Implementa NVRHI sobre Vulkan/MoltenVK, GLFW, VRR/HDR10, barreras de recursos, *Transient Resource Pool*, *Bindless Descriptors*, estructuras **BLAS/TLAS** y la interfaz de escaladores (FSR 3.4+ / DLSS 4+).
3. `graphics-shader-eng.md` (`model: opus`)
   * **Rol:** Principal Graphics & Shader Programmer.
   * **Responsabilidad:** Implementa los shaders HLSL/SPIR-V calibrados con Google Filament, los 13+ shaders core, GPU Culling + HZB, Meshlets, sombras CSM/RT/PCSS, cielo atmosférico, clima (lluvia/nieve/relámpagos), niebla volumétrica, GI/AO/SSR sin *ghosting*, agua/océano/ríos, terrenos y post-procesado.
4. `engine-ecs-anim-eng.md` (`model: sonnet`)
   * **Rol:** Core Engine, ECS & Animation Engineer.
   * **Responsabilidad:** Implementa `CVars`, Custom Allocators, EnTT, Reflexión C++20, `TransformComponent` (LWC 64-bit, Layers, Tags, Movilidad), Cámaras, Luces, *Core Node Graph System*, *Curves/Tweening*, *Gizmos/Outlines*, GPU Skinning/Morphs, *AnimGraph*, *Ragdolls* y *Async World Streaming*.
5. `physics-ai-audio-eng.md` (`model: sonnet`)
   * **Rol:** Simulation, AI & Audio Engineer.
   * **Responsabilidad:** Implementa el hilo dedicado de **Jolt Physics** sincronizado con EnTT, la integración de **Recast & Detour** (*NavMesh* multi-agente), *AI State Machines* basadas en nodos y el motor de audio 3D espacial.
6. `scripting-csharp-eng.md` (`model: sonnet`)
   * **Rol:** C# Runtime & Visual Scripting Compiler Engineer.
   * **Responsabilidad:** Implementa el host embebido de **.NET CoreCLR**, el puente de interoperabilidad C++20 ↔ C# *zero-allocation* y el compilador **Visual Scripting (Node Graph) → C# (Roslyn)**.
7. `asset-cooker-qa-eng.md` (`model: sonnet`)
   * **Rol:** Asset Pipeline & Build/QA Verifier Engineer.
   * **Responsabilidad:** Implementa `Tools/AssetCooker` (Assimp, DXC/Slang, MikkTSpace, meshoptimizer, DDS, empaquetador `.pak` con cifrado y *bundles*), ejecuta compilaciones CMake multiplataforma, valida layouts de shaders contra C++ y depura errores de Vulkan Validation Layers.
