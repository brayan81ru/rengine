# Propuesta: introducción del editor

Estado: propuesta para decisión del autor. No modifica la SPEC, `CLAUDE.md` ni `MASTER_PLAN.md`.

## Resumen

1. **Conviene empezar ya**, en una pista paralela («Fase E»). El motor ya tiene reflexión, escenas, prefabs, gizmos, outline, consola e ImGui. La mayor parte del editor no toca los archivos en los que trabaja la Fase 7.
2. **El editor antiguo se porta por piezas, no entero.** Se aprovechan los widgets, el skin, los paneles, la interacción de los gizmos y el lienzo de nodos. Se reescriben la clase `EditorLayer`, los inspectores, el undo y el host de editores de assets.
3. **La base es un único modelo de propiedades.** Inspectores, undo, multiselección, overrides de prefab y datos de scripts pasan por él. La reflexión de C++ y el esquema de los scripts C# son dos orígenes de datos detrás de la misma interfaz.
4. **Lo que falta en el motor es concreto:** metadatos de UI en las propiedades, docking de ImGui, texturas del motor dentro de ImGui, nombres de entidad y capturar o restaurar partes de una escena.
5. **Dos hitos tempranos:** H1, un editor que muestra la escena con el skin, la consola y las CVars; H2, un editor que modifica la escena con undo y la guarda.

**Alcance de la revisión.** Es un análisis estático: no se compiló ni ejecutó ninguno de los dos proyectos. Del editor antiguo se leyeron a fondo widgets, iconos, paneles, propiedades, atajos, miniaturas, catálogo, arranque y partes de `EditorLayer.cpp`. De los gizmos, el editor de nodos, los editores de assets y el Project Hub se leyeron cabeceras y documentación, no todo el código; su esfuerzo real se confirma al abrir cada ticket. Las líneas son aproximadas.

---

## 1. Evaluación del editor antiguo

Origen: `C:\dev\ReallityEngineC++`. Son unos 155 archivos y 28 200 líneas. Rutas abreviadas:

- `src/` = `engine/src/Reallity/Editor/`
- `inc/` = `engine/include/Reallity/Editor/`

Veredictos: **portar** (cambios mecánicos), **adaptar** (se conserva la lógica y cambia el acoplamiento), **reescribir** (solo sirve como referencia) y **descartar**.

| Subsistema | Líneas | Madurez | Veredicto |
|---|---:|---|---|
| Widgets | 3 900 | Alta | Portar, un archivo por widget |
| Skin y tema | 730 | Alta | Portar, separando los tokens |
| Iconos y fuentes | 440 | Media | Adaptar: iconos como fuente |
| Property panel | 810 | Media | Portar el dibujo, reescribir los datos |
| Inspectores | 1 420 | Media | Reescribir sobre reflexión |
| Registro de componentes | 260 | Baja | Descartar |
| Undo | 100 | Baja | Reescribir |
| Atajos | 210 | Alta | Adaptar a un registro de comandos |
| Docking y paneles | 850 | Alta | Portar; el viewport se reescribe |
| Content browser y miniaturas | 1 500 + 1 600 en `EditorLayer` | Media | Adaptar |
| Gizmos y cámara | 2 500 | Alta | Adaptar |
| Editor de nodos | 4 000 | Alta | Adaptar al grafo genérico |
| Editores de assets | 2 900 | Media | Reescribir el host, adaptar los diseños |
| Consola y panel de CVars | 960 | Alta | Adaptar la vista, descartar la lógica |
| Project Hub y arranque | 1 700 | Media | Aplazar |
| `EditorLayer` | 5 500 | Funciona, pero no es mantenible | Descartar como clase |

En torno a 16 000 líneas contienen comportamiento aprovechable (estimación). Ninguna se copia sin revisar convenciones, ImGui 1.92 y la regla de una clase por archivo.

### 1.1 Widgets — portar

Es la pieza más valiosa: campos numéricos con texto a la izquierda, ejes de color, campo de asset con asignar, mostrar y limpiar, listas de selección múltiple, curvas, gradientes, diálogos, avisos y una galería de prueba.

- `src/UI/Widgets.cpp` reúne todos los campos en 894 líneas. Hay que dividirlo.
- **Pérdida silenciosa de texto:** los buffers son fijos (512, 1 024 y 8 192 bytes) en `Widgets.cpp:95`, `:119` y `:130`. Editar un texto más largo lo trunca.
- Estado global en `Widgets.cpp:85-87` (selector de assets, selector de carpetas y anclas de selección).
- `DirectoryField` recorre el disco en cada frame mientras está abierto (`Widgets.cpp:661-665`).
- Solo hay `float` e `int`. El motor nuevo usa `double` en las posiciones y enteros de 64 bits.
- Los campos devuelven solo «ha cambiado». Para el undo también hace falta saber cuándo empieza y termina la edición.
- `BrandLogo` decodifica con `stb_image`, que en el motor nuevo solo puede usar el cooker.

### 1.2 Skin — portar

`EditorTheme` define unos 65 colores y 110 medidas, con dos skins (oscuro y alto contraste) y escala de UI.

- Estado global mutable (`src/EditorTheme.cpp:11-14`).
- Las medidas de paneles concretos están mezcladas con las generales (`inc/EditorTheme.h:87-220`). Los tokens comunes van en el tema; cada panel guarda los suyos.

### 1.3 Iconos y fuentes — adaptar

- Los iconos son un atlas PNG con caché estática ligada al renderer (`src/UI/Icons.cpp:24-37`), que hay que vaciar a mano al cambiar de ventana (`:174-184`).
- El orden del atlas y el del enum se sincronizan a mano (`:46-47`).
- **Propuesta:** cargar `Phosphor.ttf` como fuente de ImGui combinada con la de texto. Desaparecen el atlas, `stb_image` y la textura ajena, y los iconos escalan bien.

### 1.4 Property panel — portar el dibujo, reescribir los datos

La presentación es buena: grupos, filtro, valor modificado y restablecer.

- Las lambdas guardan referencias directas a los datos (`src/UI/PropertyPanel.cpp:17-30`, `:82-83`, `:154`). Con EnTT, el componente puede moverse y la referencia queda colgando.
- `Draw()` devuelve un único `bool`: no indica qué propiedad cambió ni si la edición terminó.
- No representa valores distintos en una selección múltiple.

### 1.5 Inspectores y registro de componentes — reescribir y descartar

- `InspectorModels.cpp` tiene 1 049 líneas con rangos, textos y nombres de enums escritos a mano (`:24-42`, `:323-357`).
- Restablecer el entorno enumera más de 25 campos a mano (`:476-508`). Un campo nuevo que se olvide no se restablece.
- Obtener el transform para dibujarlo ya lo marca como modificado (`:118`, `:181`).
- Los 14 componentes se registran a mano con seis funciones cada uno. La notificación no es uniforme: el reset de Mesh Renderer usa `Modify` y los demás `GetComponent` (`src/Inspector/ComponentRegistry.cpp:41` frente a `:52`, `:63`, `:74` y `:85`).
- Con varias entidades seleccionadas solo se edita la activa (`src/EditorLayer.cpp:3484-3508`).

El `engine::ComponentRegistry` actual ya cubre obtener, añadir, asignar, notificar y quitar. **Sí se aprovechan** los textos de ayuda, los rangos y el orden de los campos: pasan a ser metadatos. `ParameterInspector.h` (53 líneas, guiado por tablas) ya apuntaba en esa dirección.

### 1.6 Datos de scripts — reescribir, conservar el concepto

`src/EditorLayer.cpp:3209-3449` dibuja las propiedades de scripts a partir de un esquema (tipo, etiqueta, valor por defecto, rango, paso, enum, asset) y guarda solo lo que difiere del valor por defecto. El concepto es el correcto para C#. La implementación depende de `nlohmann::json` y de Lua.

### 1.7 Undo — reescribir

- Cada paso serializa la escena completa a JSON (`src/EditorLayer.cpp:417-425`), con un máximo de 100 copias. Coste y memoria crecen con la escena.
- Deshacer recrea toda la escena (`:452-477`).
- Los editores de assets y de grafos tienen sus propios historiales (`src/NodeGraphEditorInternal.h:129-130` guarda copias del grafo entero).
- El cambio se declara a mano con `MarkSceneDirty()` en unos 25 sitios. Es fácil olvidarlo.

### 1.8 Atajos — adaptar

`ShortcutRouter.cpp` es una función pura y con tests. Su tabla es fija y está duplicada con la lista de teclas (`:61-104`), así que no se puede reasignar. Pasa a ser un registro de comandos que comparten menús, barra, atajos y paleta.

### 1.9 Docking y paneles — portar

`PanelHost` resuelve la disposición por defecto, la persistencia, el foco y los separadores.

- Guardar la disposición incluye la lista de paneles, y al cargar debe coincidir exactamente (`src/UI/PanelHost.cpp:123-133`, `:145-149`). Añadir un panel descarta la disposición del usuario. En un editor que crece con cada ticket ocurriría a menudo, así que hay que cambiarlo.
- Usa `imgui_internal.h`; ese uso debe quedar encerrado en este módulo.
- El viewport era el hueco central de la ventana (`:262`, `:297-300`), no una textura. Eso impide varios viewports y acoplarlo libremente.

### 1.10 `EditorLayer` — descartar como clase

`src/EditorLayer.cpp` tiene 5 386 líneas. Un único `struct Impl` reúne unos 110 estados (`:280-393`) y unos 140 métodos: selección, undo, jerarquía, assets, inspector, preferencias, picking y Play. `docs/RefactoringPlan.md` ya pedía dividirlo. Se usa como **especificación de comportamiento**, panel a panel:

| Comportamiento | Líneas |
|---|---|
| Jerarquía | 1348-1600 |
| Operaciones de assets | 1603-2650 |
| Content browser | 2647-3187 |
| Inspector | 3189-3585 |
| Entorno, proyecto y preferencias | 3587-3905 |
| Picking | 3976-4240 |
| Play | 4597-4685 |

### 1.11 Content browser y miniaturas — adaptar

- `ThumbnailCache.cpp` (LRU con hilo propio) está bien acotado. Se porta usando `core::ThreadPool`.
- `AssetCatalog::Refresh` recorre el disco y abre los metadatos de cada archivo en el hilo de UI (`src/UI/AssetCatalog.cpp:94-146`). `Find` es lineal (`:170-176`).
- Previsualizaciones y miniaturas usan un segundo renderer completo (`editor/main.cpp:264-271`), con sus recursos duplicados.
- La importación se ejecuta dentro del editor. En el motor nuevo no es posible: Assimp y DXC solo pueden estar en el cooker. Se lanza `AssetCooker` como proceso aparte.

### 1.12 Gizmos — adaptar

Interacción muy completa: ejes, planos, anillos, snapping, pivotes, selección múltiple, volúmenes y splines.

- Depende de su `Scene`, su cámara y posiciones en `float` (`src/TransformGizmoInternal.h:81-86`, `:147-178`).
- Escribe directamente en los componentes. Debe pasar por `TransformHierarchy` y por una transacción de undo.
- `Manipulators/Manipulator.cpp` y ImGuizmo son una ruta antigua. No se portan.

### 1.13 Editor de nodos — adaptar

Búsqueda, menús, grupos, minimapa, blackboard, portapapeles y auto layout: es la UX más trabajada.

- Está atado a materiales y a los nodos de su motor (`inc/NodeGraphEditor.h:3-6`; `src/NodeGraphEditorInternal.h:3-5`, `:203-217`).
- `core::NodeGraph` ya guarda la posición de cada nodo y los metadatos del tipo de nodo. No tiene grupos, comentarios ni blackboard, y `NodePropertyDesc` no lleva metadatos (rango, unidad). Eso hay que añadirlo.
- **El grafo de materiales del editor antiguo no se copia:** compilaba shaders completos en el runtime. Aquí el grafo solo genera la función de superficie dentro de un shader base (Ticket 8.3).

### 1.14 Editores de assets — reescribir el host

- `AssetEditorTab` tiene en un solo struct los campos de materiales, grafos, partículas, mallas y texturas (`src/AssetEditorsInternal.h:30-76`). Cada tipo nuevo lo agranda. Se sustituye por una interfaz de documento por tipo.
- Los diseños de los paneles de malla, textura y material sí sirven de referencia.

### 1.15 Consola, CVars y arranque

- **Consola:** el motor nuevo ya tiene la lógica (`Console`). Solo se adaptan los filtros por nivel, los colores y el autocompletado.
- **Panel de CVars:** agrupa y filtra, útil desde el primer día. Contiene casos especiales por el texto de la etiqueta (`src/UI/CVarPanel.cpp:145-152`), que no se portan.
- **Project Hub:** crea y destruye un dispositivo Vulkan solo para el selector (`editor/main.cpp:78-160`). El motor nuevo aún no tiene concepto de proyecto. Se aplaza.
- **Conviene conservar** las opciones de captura (`--screenshot`, abrir panel, seleccionar entidad): permiten pruebas visuales reproducibles.

---

## 2. Arquitectura objetivo

### 2.1 Módulos

| Módulo | Puede depender de | Contiene |
|---|---|---|
| `Source/RealityEditorUI` | Core, Dear ImGui | tema, fuentes, iconos, widgets, diálogos, avisos, paneles, registro de comandos |
| `Source/RealityEditor` | RealityEditorUI y los módulos de runtime | modelo de propiedades, selección, undo, inspectores, viewport, documentos, sesión de Play |
| `Apps/Editor` | RealityEditor | ejecutable, arranque y opciones |

```
Apps/Editor -> RealityEditor -> RealityEditorUI -> RealityCore
                     |
                     +-> RealityEngine -> Renderer, RenderCore, RHI, Physics, Audio, AI, Scripting
AssetCooker: proceso aparte, nunca enlazado
```

- `RealityEditorUI` no conoce entidades ni assets del motor. Así se prueba sin GPU y todos los paneles comparten los mismos controles.
- Ningún módulo de runtime conoce el editor. Se comprueba en `cmake/RealityLayers.cmake`, que hoy rechaza cualquier archivo de un módulo no declarado.
- La lista de módulos con permiso para ImGui (`RealityLayers.cmake:96`) pasa a incluir los del editor. EnTT no: el editor usa la API de `RealityEngine`.
- `REALITY_BUILD_EDITOR` está desactivado en los presets `*-shipping`.
- `ImGuiSession` sigue siendo la única dueña del contexto de ImGui.

### 2.2 Núcleo de widgets y skin

- **Tema** (`EditorTheme`): tokens de color, espaciado y tipografía. Lo posee la aplicación. Hoy `ImGuiSession` aplica `StyleColorsDark` y un estilo base privado: necesita un punto para recibir estilo y fuentes y volver a aplicarlos al cambiar la escala.
- **Un widget por archivo**, con la misma respuesta en todos:

| Campo de la respuesta | Uso |
|---|---|
| `changed` | aplicar el valor |
| `editStarted` | abrir la transacción de undo |
| `editFinished` | cerrarla |
| `editCancelled` | restaurar el valor (Escape) |

- **Regla:** los paneles no llaman a widgets crudos de ImGui si existe el equivalente del núcleo. Así el skin es realmente único.
- La galería de widgets se porta al principio: es la forma de comprobar el skin en cada cambio.

### 2.3 Modelo de datos y propiedades

Una propiedad se identifica con datos estables, nunca con un puntero guardado:

```
PropertyHandle = documento + objetos (SceneEntityId) + componente + PropertyPath
```

| Origen | Estado | Notas |
|---|---|---|
| Componentes C++ | Existe la base | `TypeInfo` y `engine::ComponentRegistry` |
| Transform | Adaptador propio | Escribe con `TransformHierarchy`; el quaternion se edita como Euler |
| CVars | Adaptador | `CVarRegistry`; no usa el undo de la escena |
| Componentes de script C# | Tras la Fase 17 | Esquema dinámico y datos opacos |
| Assets y materiales | Tras 8.2 | Mismo contrato |
| Nodos de grafo | Tras 8.1 | Propiedades de `NodeType` |

**Por qué los scripts necesitan otro origen.** `TypeRegistry` se congela tras el registro, y el hot-reload de C# cambia los tipos con el editor abierto. El esquema del script se guarda aparte y se sustituye al recargar.

Comportamiento común a todos los orígenes:

- **Leer** varias entidades devuelve un valor o «distintos». Editar un eje de un vector cambia solo ese eje en cada objeto.
- **Escribir** pasa siempre por una transacción y notifica con `ComponentType::m_notifyChange`.
- **Valor por defecto:** el de un componente recién construido. No se enumera a mano.
- **Prefabs:** se compara con el valor del prefab. Las acciones son revertir y aplicar.

**Metadatos.** `core::Metadata` ya admite clave y valor, pero `EngineTypes.cpp:42-62` registra las propiedades solo con su nombre. Un color es indistinguible de un vector, y los límites y unidades solo están en comentarios. Se fijan estas claves como constantes:

| Grupo | Claves |
|---|---|
| Presentación | `DisplayName`, `Tooltip`, `Category`, `Order`, `Hidden`, `ReadOnly` |
| Números | `Min`, `Max`, `SoftMin`, `SoftMax`, `Step`, `Unit`, `Logarithmic` |
| Semántica | `Color`, `AssetType`, `LayerMask`, `Multiline` |
| Condiciones | `VisibleIf`, `EnabledIf` (igualdad con otra propiedad; lo complejo va en una personalización) |

No afectan a la serialización, como ya establece `Metadata.h`. Los límites de UI no sustituyen a la validación del motor.

### 2.4 Selección, comandos y undo

- **Selección:** lista ordenada de `SceneEntityId` con una entidad activa. El editor la refleja en `SelectedComponent` para el outline, y ese componente no se guarda en la escena.
- **Undo por documento** (escena, material, grafo), con comandos pequeños:

| Comando | Guarda |
|---|---|
| Asignar propiedad | bytes anteriores y nuevos por objeto (`ArchiveSerializer`) |
| Añadir o quitar componente | tipo y valor archivado |
| Crear o borrar entidades | fragmento de escena con los mismos ids |
| Cambiar de padre u orden | padre y posición anteriores |
| Override de prefab | entrada anterior y nueva |

- Un arrastre completo es un único paso.
- El estado «modificado» se calcula con la posición en el historial. Deshacer hasta el punto guardado deja el documento limpio, sin llamadas manuales.
- El límite del historial es por memoria y se fija con una CVar.

### 2.5 Inspectores centralizados

Un solo `InspectorRegistry`, con tres niveles:

1. **Automático:** cualquier tipo reflejado con metadatos, sin código.
2. **Drawer de propiedad:** por tipo o metadato (color, asset, curva, gradiente, máscara de capas).
3. **Personalización de componente:** solo para grupos condicionales, botones o previsualizaciones. Reordena y añade, pero lee y escribe con `PropertyHandle`.

El mismo núcleo sirve para entidad, asset, material, CVars, ajustes de proyecto y nodo de grafo. Un componente nuevo aparece en el editor sin tocar el editor.

### 2.6 Viewport como textura

`SceneRenderer::AddPasses` ya dibuja sobre una textura del RDG, así que el renderer está casi listo. Falta la otra mitad: `ImGuiSession.cpp:129-139` descarta toda imagen que no sea de ImGui.

- **Contrato propuesto:** un rango reservado de `ImGuiTextureId` para imágenes externas. Al añadir el pase se indica a qué textura del RDG corresponde cada una, y el pase declara su lectura para que las barreras sean correctas. Después se amplía a texturas de assets.
- **Tamaño:** el panel fija la extensión del frame siguiente. Se evita crear texturas en cada píxel del arrastre.
- **Color:** la escena llega ya mapeada a pantalla. Hay que verificar que no se aplica dos veces la conversión sRGB y que el alfa es opaco.
- **Entrada:** el viewport es una ventana de ImGui, por lo que ImGui querría siempre el ratón. El editor concede la entrada a la cámara, al gizmo o al juego según hover, foco y captura.
- **Picking:** primero rayo contra AABB en CPU, y contra triángulos si hiciera falta. Un buffer de ids en GPU puede llegar tras la Fase 7, cuando la escena en GPU sea estable.
- **Varios viewports:** tras 9.7. Cada `SceneRenderer` posee los recursos GPU de sus assets, así que duplicarlo duplicaría la memoria.

### 2.7 Edit y Play

- Dos `World`: el de edición no avanza; el de juego se crea con `SceneSaver` y `SceneLoader` en memoria. Al parar, se descarta.
- En Edit no se llama a `GameLoop::Tick`. Solo se actualizan jerarquía y destrucciones pendientes, más los sistemas que se declaren seguros para edición.
- Durante Play el inspector sirve para ajustar el juego, con aviso de que esos cambios se pierden.

### 2.8 Qué falta en el motor actual

| Carencia | Evidencia | Ticket |
|---|---|---|
| Docking | `vcpkg.json` usa `imgui` sin features | E.1 |
| Estilo y fuentes externas en ImGui; forma del cursor | `ImGuiSession.cpp:193-194`, `:237-246` | E.2 |
| Imágenes del motor en ImGui | `ImGuiSession.cpp:129-139` | E.4 |
| Metadatos de UI | `EngineTypes.cpp:42-62` | E.7 |
| Rangos en CVars | `ICVar.h` solo expone ayuda, tipo y valor por defecto | E.7 |
| Nombre de entidad; texto de los tags | `TagComponent` solo guarda hashes | E.8 |
| Fragmentos de escena con ids | solo se guarda o carga la escena entera | E.10 |
| **Componentes desconocidos** | `SceneLoader.h:19-21`: se omiten y al guardar se pierden | E.10 |
| Orden entre hermanos | `SetParent` siempre añade al final | E.10 |
| Consulta, reversión y aplicación de overrides | `OverrideBuilder` es privado | E.18 |
| Nombre y ruta de un asset | `AssetId` es un hash de la ruta lógica | E.16 |
| Datos de scripts | Fase 17 pendiente | E.24 |

Dos merecen atención especial:

- **Componentes desconocidos.** Abrir y guardar una escena sin un plugin o script disponible destruye datos. Debe resolverse antes de permitir guardar.
- **Identidad de assets.** Al ser un hash de la ruta, renombrar o mover un asset rompe sus referencias. Hasta decidirlo, el editor no ofrecerá mover ni renombrar.

---

## 3. Puntos de introducción

### 3.1 Momento

| Opción | Ventaja | Inconveniente |
|---|---|---|
| Esperar al final | No interrumpe al renderer | Cada componente llega sin metadatos y hay que revisarlos todos después |
| Parar el renderer | Editor antes | Retrasa la Fase 7 y 8 |
| **Pista paralela (recomendada)** | Cada feature estrena su inspector | Exige coordinar los archivos compartidos |

### 3.2 Orden respecto a las fases

| Cuándo | Editor | Requiere |
|---|---|---|
| Durante la Fase 7 | E.1–E.3 y E.7–E.11: base, UI, propiedades, undo | Nada de la Fase 7 |
| Tras cerrar 7.1 | E.4–E.6: imágenes, viewport, consola y CVars (**H1**) | `RealityRenderer` estable |
| Fases 7 y 8 | E.12–E.18: jerarquía, guardado (**H2**), gizmo, Play, assets, prefabs | Tickets E anteriores |
| Tras 8.2 | E.19: materiales | Instancias de material |
| Tras 8.3 | E.20, E.21: editor de grafos | Material Graph |
| Tras 9.7 | E.22, E.23: varios viewports, miniaturas, previsualizaciones | Vistas múltiples |
| Tras 17.4 | E.24: datos de scripts C# | Hot-reload |
| Fase 20 | E.25: proyecto y Hub | Decidir qué es un proyecto |

### 3.3 Trabajo en paralelo

- **Sin conflicto con la Fase 7:** `RealityEditorUI`, modelo de propiedades, undo, metadatos y escenas.
- **Con conflicto:** E.4 toca `ImGuiRenderer` y su shader. Se hace entre tickets de renderer, no a la vez.
- **Archivos compartidos:** `RealityLayers.cmake`, `vcpkg.json` y `EngineTypes.cpp`. Un solo agente los cambia cada vez.
- Dos agentes no deben compilar en el mismo árbol. Si se trabaja a la vez, cada uno en su propio worktree y directorio de build.

### 3.4 Qué desbloquea cada feature del renderer

| Feature | Aporta al editor |
|---|---|
| 7.2–7.5 culling y meshlets | Vistas de depuración y contadores en el viewport |
| 8.1, 8.2 materiales | Editor de instancias de material |
| 8.3 Material Graph | Editor de nodos |
| 9.1–9.6 luces y sombras | Inspectores y gizmos de luz |
| 9.7 viewports y LayerMask | Vista dividida, previsualizaciones, máscara de capas |
| 9.8, 9.9 sondas y decals | Gizmos de volumen |
| 11.1, 11.9 entorno y clima | Inspector de entorno y presets |
| 12.x exposición y post | Inspector de imagen por volumen |
| 16.7, 17.5, 18.3, 18.5, 19.1 | Nuevos esquemas del mismo editor de nodos |

### 3.5 Regla de entrega

Texto propuesto para la definición de terminado, vigente desde que E.11 esté `Hecho`:

> Todo ticket que añada o cambie un componente, un asset editable o una CVar entrega sus metadatos de editor (nombre, ayuda, categoría, unidad y límites). Si el inspector automático no basta, entrega también su personalización en `RealityEditor`. Un test sin GPU comprueba que las propiedades tienen metadatos válidos y que editar, deshacer y rehacer restauran el valor.

E.7 anota los componentes que ya existen, para que la regla empiece sin deuda. Los tickets del renderer no editan `RealityEditor` si el inspector automático es suficiente.

---

## 4. Tickets propuestos

Módulos y agentes sujetos a las decisiones de la sección 5.4. Los contratos nuevos los escribe antes `reality-architect` (solo `.h`), según el flujo de `CLAUDE.md`. Los tickets sin mención de GPU se prueban en CI.

**Hitos:**

- **H1 — Ver:** E.1 a E.6. La escena se ve en un panel, con skin, docking, consola y CVars.
- **H2 — Editar:** E.7 a E.13. Seleccionar, editar con undo, crear, borrar y guardar. Es el primer editor de uso diario.
- **H3 — Producir:** E.14 a E.18. Gizmos, Play, assets y prefabs.
- **H4 — Autoría:** E.19 a E.25, según lleguen las features.

### Ticket E.1 — Módulos del editor y docking
- Estado: Pendiente | Agente: `asset-cooker-qa-eng` | Módulo: build
- Depende de: 6.8b, aprobación de 5.4 | Spec: añadido
- Alcance: `RealityEditorUI`, `RealityEditor` y `Apps/Editor` vacíos, reglas de capas, `REALITY_BUILD_EDITOR` y feature `docking-experimental` de ImGui.
- Archivos principales: `cmake/RealityLayers.cmake`, `vcpkg.json`, `CMakePresets.json`
- Aceptación: compila en los tres sistemas; Shipping no construye el editor; un include del editor desde el runtime hace fallar la comprobación de capas; Sandbox se ve igual.

### Ticket E.2 — Tema, fuentes e iconos
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditorUI, RealityEngine
- Depende de: E.1 | Spec: añadido
- Alcance: tokens, dos skins, escala, Roboto y Phosphor combinadas, y punto de estilo, fuentes y cursor en `ImGuiSession`.
- Archivos principales: `RealityEditorUI/Theme`, `RealityEngine/ImGui`
- Aceptación: cambiar skin y escala en caliente; todos los iconos existen en la fuente (test); licencias en `NOTICES.md`; Sandbox conserva su aspecto.

### Ticket E.3 — Núcleo de widgets y galería
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditorUI
- Depende de: E.2 | Spec: añadido
- Alcance: campos (bool, enteros, float y double, vectores, color, texto, enum, búsqueda), botones, secciones, menús, splitter, diálogos, avisos y galería. Cada campo admite «distintos» e informa del inicio y fin de la edición. Dividir en E.3a (campos) y E.3b (contenedores y diálogos) si no cabe.
- Archivos principales: `RealityEditorUI/Widgets`
- Aceptación: tests sin GPU de inicio, fin y cancelación de cada campo; un texto de 100 KB no se trunca; la galería los muestra todos en ambos skins.

### Ticket E.4 — Imágenes externas en ImGui
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer, RealityEngine
- Depende de: 7.1, 6.8b | Spec: añadido
- Alcance: ids reservados para texturas del RDG y de assets, con dependencia de lectura declarada.
- Archivos principales: `RealityRenderer/ImGui`, `RealityEngine/ImGui`
- Aceptación: una textura del RDG se ve en una ventana de ImGui con el color correcto (test de píxeles); un id no registrado no se dibuja y se avisa una vez; sin errores de validación.

### Ticket E.5 — Aplicación, paneles y viewport
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditorUI, RealityEditor, Apps/Editor
- Depende de: E.3, E.4 | Spec: añadido
- Alcance: arranque, `PanelHost` con disposición guardada, registro de comandos y atajos, panel de viewport, cámara de edición y reparto de la entrada. Dividir en E.5a (aplicación, paneles y comandos) y E.5b (viewport).
- Archivos principales: `RealityEditorUI/Panels`, `RealityEditor/Viewport`, `Apps/Editor`
- Aceptación: abre una escena por línea de comandos y navega por ella; redimensionar no da errores de validación; añadir un panel conserva la disposición del usuario; escribir en un campo no mueve la cámara; `--screenshot` guarda una captura.

### Ticket E.6 — Consola y CVars acopladas
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.5, 6.9 | Spec: añadido
- Alcance: vista de `Console` con filtros y autocompletado, y panel de CVars con búsqueda, categorías, capa activa y restablecer. El panel lee `CVarRegistry` directamente; E.9 lo pasa al modelo de propiedades común.
- Archivos principales: `RealityEditor/Console`
- Aceptación: cambiar una CVar se ve en el viewport; las de solo arranque aparecen bloqueadas y lo explican; la lógica de `Console` no se duplica. **Cierra H1.**

### Ticket E.7 — Metadatos de editor
- Estado: Pendiente | Agente: `rhi-render-core-eng` | Módulo: RealityCore, RealityEngine
- Depende de: 1.10, 5.3 | Spec: §3 (reflexión)
- Alcance: claves normalizadas, rango opcional en CVars y anotación de los componentes existentes.
- Archivos principales: `RealityCore/Reflection`, `RealityCore/CVar`, `RealityEngine/World`
- Aceptación: un test falla si falta un metadato obligatorio, hay una clave desconocida o el valor por defecto está fuera de rango; los archivos de escena no cambian.

### Ticket E.8 — Nombres de entidades y tags
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 6.10 | Spec: §3
- Alcance: `NameComponent` serializable y tabla de nombres de tags para herramientas.
- Archivos principales: `RealityEngine/World`
- Aceptación: round trip de nombres en escena y prefab; las escenas anteriores cargan; un tag sin nombre conocido muestra su hash.

### Ticket E.9 — Modelo de propiedades
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.1, E.7 | Spec: añadido
- Alcance: `PropertyHandle`, orígenes de reflexión, transform y CVars, valores distintos y valor por defecto. Si E.6 ya está hecho, su panel de CVars pasa a este modelo.
- Archivos principales: `RealityEditor/Properties`
- Aceptación: tests sin GPU de lectura y escritura sobre varias entidades; ningún handle guarda punteros entre frames (test que recoloca el componente); el transform solo se escribe con `TransformHierarchy`.

### Ticket E.10 — Fragmentos de escena sin pérdida
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine
- Depende de: 6.10 | Spec: §3 (serialización)
- Alcance: capturar y restaurar un subárbol con los mismos ids o con ids nuevos, conservar los componentes no registrados y ordenar hermanos.
- Archivos principales: `RealityEngine/Serialization`, `RealityEngine/World`
- Aceptación: borrar y restaurar un subárbol deja la escena guardada idéntica; una escena con un componente desconocido se abre y guarda sin perderlo; duplicar corrige las referencias internas.

### Ticket E.11 — Undo e inspectores
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.3, E.9, E.10 | Spec: añadido
- Alcance: transacciones, historial por documento, selección, `InspectorRegistry`, inspector automático, añadir y quitar componentes. Dividir en E.11a (selección y undo) y E.11b (inspectores).
- Archivos principales: `RealityEditor/Commands`, `RealityEditor/Inspector`
- Aceptación: todos los componentes registrados se editan sin código propio; un arrastre es un paso de undo; editar diez entidades se deshace de una vez; 1 000 operaciones aleatorias deshechas dejan la escena inicial (test).

### Ticket E.12 — Jerarquía y picking
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.5, E.8, E.11 | Spec: añadido
- Alcance: árbol con búsqueda, selección múltiple, arrastrar para emparentar u ordenar, crear, duplicar, borrar y renombrar; picking en CPU y enfocar la selección.
- Archivos principales: `RealityEditor/Hierarchy`, `RealityEditor/Viewport`
- Aceptación: cada operación tiene undo; un clic selecciona el objeto más cercano y muestra su outline; 10 000 entidades sin dibujar las filas ocultas.

### Ticket E.13 — Documento de escena
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.12 | Spec: añadido
- Alcance: nueva, abrir, guardar y guardar como, aviso de cambios y copia de recuperación.
- Archivos principales: `RealityEditor/Documents`
- Aceptación: editar, guardar y reabrir conserva todo; un fallo al escribir no daña el archivo anterior; deshacer hasta lo guardado quita la marca de modificado. **Cierra H2.**

### Ticket E.14 — Gizmo de transformación
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor
- Depende de: E.12, 6.6 | Spec: §3 (gizmos)
- Alcance: mover, rotar y escalar, espacio local y mundial, pivotes, snapping y selección múltiple.
- Archivos principales: `RealityEditor/Gizmos`
- Aceptación: preciso a 100 km del origen; un arrastre es un paso de undo; Escape restaura; tests de la matemática sin GPU.

### Ticket E.15 — Edit y Play
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, RealityEngine
- Depende de: E.13 | Spec: añadido
- Alcance: mundo de juego separado, Play, Pausa, avanzar un frame y Stop, y control de entrada.
- Archivos principales: `RealityEditor/Play`
- Aceptación: tras Play y Stop la escena guardada es idéntica byte a byte y conserva el undo; 50 ciclos no aumentan la memoria.

### Ticket E.16 — Catálogo y navegador de assets
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, AssetCooker
- Depende de: E.5, E.11, 4.5 | Spec: añadido
- Alcance: índice que relaciona `AssetId`, ruta, tipo y fuente, generado por el cooker; navegador con carpetas, búsqueda, orden y lista; campo de asset en el inspector.
- Archivos principales: `RealityEditor/Assets`, `Tools/AssetCooker`
- Aceptación: 10 000 assets sin bloquear la UI; asignar una malla desde el navegador se ve y se deshace; un asset ausente muestra su id sin borrarlo.

### Ticket E.17 — Importar con AssetCooker
- Estado: Pendiente | Agente: `asset-cooker-qa-eng` | Módulo: RealityEditor, AssetCooker
- Depende de: E.16, 4.2, 4.3 | Spec: §10
- Alcance: lanzar el cooker como proceso, progreso y errores legibles, cola y recarga del asset.
- Archivos principales: `RealityEditor/Import`, `Tools/AssetCooker`
- Aceptación: importar glTF y PNG sin cerrar el editor; un fallo del cooker no afecta al editor ni sustituye el asset válido; el editor no enlaza Assimp, DXC ni `stb`.

### Ticket E.18 — Prefabs en el editor
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEngine, RealityEditor
- Depende de: E.13, E.16 | Spec: §3 (prefabs)
- Alcance: API pública para consultar, revertir y aplicar overrides; marcas en inspector y jerarquía; crear, instanciar y desempaquetar.
- Archivos principales: `RealityEngine/Serialization`, `RealityEditor/Prefabs`
- Aceptación: revertir una propiedad elimina su override; aplicar actualiza las demás instancias; todo tiene undo. **Cierra H3.**

### Ticket E.19 — Editor de instancias de material
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityEditor
- Depende de: E.11, E.16, 8.2 | Spec: §6 (R6.1, R6.2)
- Alcance: interfaz de documento de asset y edición de parámetros con el inspector común, con resultado inmediato en el viewport.
- Archivos principales: `RealityEditor/Documents`, `RealityEditor/Material`
- Aceptación: metálico y rugosidad se editan de forma continua entre 0 y 1; se ve sin recompilar shaders; guardar y volver a cocinar da la misma imagen.

### Ticket E.20 — Editor de nodos genérico
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, RealityCore
- Depende de: E.11, 6.2 | Spec: §3 (node graph)
- Alcance: lienzo sobre `core::NodeGraph` con conexiones, búsqueda, copiar y pegar, minimapa, auto layout y undo; metadatos de propiedades, grupos y comentarios en Core. Dividir en E.20a (datos y lienzo), E.20b (edición) y E.20c (organización).
- Archivos principales: `RealityEditor/NodeGraph`, `RealityCore/NodeGraph`
- Aceptación: funciona con un esquema de prueba sin conocer materiales; las conexiones inválidas explican el motivo; 500 nodos fluidos; grupos y comentarios no cambian el resultado del grafo.

### Ticket E.21 — Editor de Material Graph
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityEditor
- Depende de: E.17, E.19, E.20, 8.3 | Spec: §6, §10 (R6.1, R10.22)
- Alcance: esquema de materiales, elección del shader base, parámetros y errores del cooker sobre su nodo.
- Archivos principales: `RealityEditor/Material`
- Aceptación: el editor no genera shaders completos: guarda el `.rmatgraph` y lo compila el cooker; un error conserva el último material válido y señala el nodo.

### Ticket E.22 — Varios viewports y recursos GPU compartidos
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityRenderer, RealityEditor
- Depende de: E.5, 9.7 | Spec: §7 (R7.14)
- Alcance: varias vistas que comparten los recursos GPU de los assets, y vista dividida en el editor.
- Archivos principales: `RealityRenderer/View`, `RealityEditor/Viewport`
- Aceptación: cuatro vistas no multiplican la memoria de mallas y texturas; un viewport oculto no se dibuja.

### Ticket E.23 — Miniaturas y previsualizaciones
- Estado: Pendiente | Agente: `graphics-shader-eng` | Módulo: RealityEditor
- Depende de: E.16, E.19, E.22 | Spec: añadido
- Alcance: escena de previsualización, caché de miniaturas y vista previa en documentos.
- Archivos principales: `RealityEditor/Preview`
- Aceptación: presupuesto por frame configurable; una miniatura se actualiza al cambiar su asset; memoria limitada.

### Ticket E.24 — Datos de scripts C#
- Estado: Pendiente | Agente: `scripting-csharp-eng` | Módulo: RealityScripting, RealityEngine, RealityEditor
- Depende de: E.11, E.10, 17.4 | Spec: §4 (R4.2, R4.4)
- Alcance: esquema de propiedades publicado por C#, datos que guardan solo lo distinto del valor por defecto y origen dinámico en el modelo de propiedades.
- Archivos principales: `RealityScripting/Schema`, `RealityEngine/Scripting`, `RealityEditor/Properties`
- Aceptación: un campo público de C# aparece con rango y ayuda; el hot-reload conserva los valores por nombre; quitar y reponer un campo no pierde su dato; sin el ensamblado, los datos se conservan.

### Ticket E.25 — Proyecto y Project Hub
- Estado: Pendiente | Agente: `engine-ecs-anim-eng` | Módulo: RealityEditor, Apps/Editor
- Depende de: E.13, E.17, 20.5 | Spec: añadido
- Alcance: archivo de proyecto, recientes, crear y abrir, y ajustes de proyecto con el inspector común.
- Archivos principales: `RealityEditor/Project`, `Apps/Editor`
- Aceptación: crear un proyecto, reabrirlo y empaquetarlo; cambiar de proyecto sin recrear el dispositivo gráfico. **Cierra H4.**

**Fuera de estos tickets:** los editores de animación, máquinas de estado, partículas, audio, terreno y curvas. Cada uno se añade a su fase con la regla 3.5, reutilizando los núcleos de E.11 y E.20. Los widgets de curva y gradiente se portan con el primero que los necesite.

---

## 5. Riesgos, licencias y decisiones

### 5.1 Riesgos

| Riesgo | Mitigación |
|---|---|
| Repetir un `EditorLayer` gigante | Un panel por clase; servicios pequeños; ningún contexto con acceso a todo |
| El editor frena al renderer | Hitos cortos; inspector automático como norma |
| Colisiones entre agentes | E.4 entre tickets de renderer; worktree propio |
| Pérdida de datos al guardar | E.10 antes de E.13; escritura atómica; copia de recuperación |
| Referencias rotas al mover assets | No ofrecer mover ni renombrar hasta resolver la identidad (pregunta 8) |
| Docking marcado como experimental | Es la misma versión, 1.92.8; `imgui_internal.h` queda encerrado en `PanelHost` |
| Los metadatos se olvidan | Test que falla en CI |
| Bloqueo de GPU o driver con contenido en edición | Validación en Debug, límites de recursos, copia de recuperación y cooker en otro proceso |
| Portar errores junto al código | Tests primero: el editor antiguo ya tiene de gizmos, atajos, splitter, filtro y nodos |

### 5.2 Licencias

| Elemento | Licencia | Acción |
|---|---|---|
| Código del editor antiguo | MIT, «Reallity Engine contributors» | Confirmar que todo es del autor (pregunta 7) |
| Dear ImGui con docking | MIT | Ya registrada |
| Roboto | Apache-2.0 | Registrar y conservar la licencia |
| Phosphor Icons | MIT | Registrar; incluir el aviso del archivo TTF usado |
| ImGuizmo | MIT | No se necesita |
| Dear ImGui Test Engine | Licencia propia, no MIT | No usar sin permiso |

No se copia nada más de `Resources/`. En particular, `Resources/Clouds/UDS/reference` podría ser material de terceros y no tiene relación con el editor. El logotipo solo se usa si el autor lo confirma.

### 5.3 Cambios que requieren permiso del autor

| Documento | Cambio |
|---|---|
| `REALITY_ENGINE_SPEC.md` §2 | Añadir los módulos del editor a los diez actuales |
| `REALITY_ENGINE_SPEC.md` §3 | Pasar el editor de «futuro» a requisito |
| `REALITY_ENGINE_SPEC.md` §11 | Solo si se crea un octavo agente (hoy exige exactamente siete) |
| `CLAUDE.md` | Tabla de módulos y regla de entrega 3.5 |
| `MASTER_PLAN.md` | Fase E, trazabilidad y decisión 13 («un framework de widgets no está en la spec»), que seguiría vigente para la UI de juego |

### 5.4 Decisiones del autor

1. **¿Empezamos la Fase E en paralelo a la Fase 7?**
   Recomendación: sí, hasta H2; después se revisa el ritmo.
2. **¿Aceptas los dos módulos (`RealityEditorUI` y `RealityEditor`) y la aplicación `Apps/Editor`?**
   Recomendación: sí. Uno solo sería más simple, pero mezclaría los widgets con el motor, como en el proyecto anterior.
3. **¿Autorizas los cambios de 5.3 en la SPEC y en `CLAUDE.md`?**
   Recomendación: sí. E.1 no puede empezar sin ellos.
4. **¿Activamos `docking-experimental` de ImGui?**
   Recomendación: sí, sin ventanas flotantes fuera de la principal por ahora: exigen varios swapchains y conviene esperar a 9.7.
5. **¿Mantenemos el skin oscuro del editor anterior, con Roboto y Phosphor?**
   Recomendación: sí, con alto contraste como segundo skin.
6. **¿Creamos un agente dedicado al editor?**
   Recomendación: no de momento. Empezar con `engine-ecs-anim-eng` y decidir al cerrar H2, porque concentra la mayoría de los tickets.
7. **¿Es tuyo todo el código del repositorio anterior y puede incorporarse a este?**
   Recomendación: confirmarlo antes de portar la primera línea.
8. **¿Qué identifica a un asset: su ruta o un id permanente?**
   Recomendación: un id permanente en un archivo junto al fuente. Permite mover y renombrar, pero cambia un contrato ya hecho (`AssetId`), así que merece un ticket propio antes de tener mucho contenido.
9. **¿La regla «cada feature entrega su inspector» será obligatoria?**
   Recomendación: sí, a partir de E.11.
10. **¿Aplazamos el Project Hub al final?**
    Recomendación: sí. Hasta entonces se abre una carpeta o escena por línea de comandos.

**Siguiente paso:** con respuesta a las preguntas 1, 2, 3, 4 y 7, se incorporan los tickets al plan y `reality-architect` escribe los contratos de E.1 a E.3.
