# Exportar un juego

Ticket E.28a de `MASTER_PLAN.md`. Los contratos están en `Tools/AssetCooker/Private/Project` y `RealityEditor/Deploy`. El juego desplegado y sus carpetas, en `projects.md`; la lista de pipelines, en `pipeline-cache.md`.

Estado: implementado (E.28a). Verificado en Windows; Linux queda para la CI y el paquete de macOS está sin probar en un Mac.

```
cmake --build --preset windows-shipping --target PlayerPackage
AssetCooker --export --project Projects/Sandbox --profile Windows
```

El panel Deploy ejecuta ese mismo comando (`GameExport`). El editor no copia nada por su cuenta.

## Resultado

```
Builds/Windows/
  RealityExport.txt          registro del export, no se distribuye
  Sandbox/                   lo que se distribuye
    Sandbox.exe              Player con el nombre del proyecto
    msvcp140.dll, vcruntime140.dll, vcruntime140_1.dll
    Shaders/ Config/ Licenses/
    Game/                    Project.rproject, ProjectSettings/, Cooked/
```

| | Windows | Linux | macOS |
|---|---|---|---|
| Carpeta | `Sandbox/` | `Sandbox/` | `Sandbox.app/` |
| Ejecutable | `Sandbox.exe` | `Sandbox` | `Contents/MacOS/Sandbox` |
| Datos (`Shaders`, `Config`, `Licenses`, `Game`) | Raíz | Raíz | `Contents/Resources/` |
| Bibliotecas | Runtime de MSVC, junto al ejecutable | Ninguna: `-static-libstdc++ -static-libgcc` | `Contents/Frameworks/`: `libvulkan.1.dylib` y `libMoltenVK.dylib`, con `Contents/Resources/vulkan/icd.d/MoltenVK_icd.json` |
| Lo pone el sistema | Driver con Vulkan 1.3 | Driver, `libvulkan.so.1`, X11 o Wayland y una glibc no más antigua que la de compilación | macOS |

- **Cómo encuentra Player su `Game/`:** junto a los datos, como hoy, sin argumentos ni directorio de trabajo. En macOS los datos no pueden ir en `Contents/MacOS`, porque la firma del bundle lo prohíbe. `PlatformPaths::ResourceDirectory()` da `Contents/Resources` si el ejecutable está en un bundle, y si no la carpeta del ejecutable.
- **Vulkan en macOS:** es la disposición de LunarG para bundles. El loader busca los ICD primero en `Contents/Resources/vulkan/icd.d`; `library_path` es relativo al JSON: `../../../Frameworks/libMoltenVK.dylib`. Player lleva el RPATH `@executable_path/../Frameworks`. Sin verificar hasta probarlo en un Mac.
- **Sin ventana de consola:** en Shipping, Player usa el subsistema de ventanas de Windows, con su mismo `main` (`/ENTRY:mainCRTStartup`).
- **Licencias:** los avisos de `NOTICES.md` y los `copyright` de vcpkg de lo que enlaza Player deben acompañar al binario.

## El paquete de Player

Player no lo compila la exportación: lo prepara la compilación, solo en Shipping, con el objetivo `PlayerPackage`, en `build/<preset>/PlayerPackage`. Es una lista cerrada (`Player.ini`, con el tamaño de cada archivo) y no «lo que haya junto al ejecutable», donde también hay `.pdb`, el `Game/` de ejemplo y otros restos. Formato en `PlayerPackageFile.h`.

Se busca en este orden (`PlayerPackageLocator`):

1. `--player <carpeta>`: CI, y paquetes de otra plataforma traídos de otra máquina.
2. `Players/<plataforma>/` junto a AssetCooker: un motor distribuido ya compilado.
3. `Players.ini` junto a AssetCooker: lo genera la compilación del editor, como `SampleProjects.ini`, con la carpeta del preset Shipping de este equipo.

Si no hay ninguno, el error dice el comando que lo crea. El paquete tiene que ser de la plataforma del perfil, de Shipping y de la versión del motor. Esa versión no cambia durante el desarrollo, así que además se avisa si el paquete es más antiguo que el ejecutable de AssetCooker: sus shaders o sus formatos pueden no ser los del editor.

Cada plataforma se compila en su sistema. Exportar para otra funciona con su paquete, pero desde Windows no se puede dar permiso de ejecución: se avisa.

## Pasos

| | Etapa | Falla si |
|---|---|---|
| 1 | Comprobar: proyecto, perfil, escena inicial, paquete y salida. Es lo rápido, antes de cocinar | Algo de eso no es válido |
| 2 | Tomar `Library/Export.lock` | Hay otra exportación del proyecto |
| 3 | Cocinar el perfil en `Library/`, con su caché | Error del cooker; un programa de materiales sin registrar o sin su SPIR-V **en el paquete** |
| 4 | Copiar Player (`PlayerPackageCopier`) | |
| 5 | Escribir `Game/` (`GameFolderWriter`) | La escena inicial o un archivo del manifiesto no están |
| 6 | Repasar la carpeta (`ExportAudit`) | Hay un fuente, un metadato, una caché o un símbolo |
| 7 | Sustituir la exportación anterior (`ExportOutput::Commit`) | El juego anterior está en marcha |

- **Shaders:** se comprueban contra los del paquete, que son los que se distribuyen, no contra los del editor. Los de los pases fijos los cubre la lista del paquete.
- **`Engine.ini`** pierde los comentarios y las CVars del editor, del cooker y de depuración (`DeployedConfig`).
- **La caché de pipelines** no se distribuye: solo vale para una GPU y un driver.

## Seguridad de la salida

`ExportOutput` es la única clase que borra. Regla: solo se borra lo que está en el registro de un export.

- Una carpeta con contenido y sin `RealityExport.txt`, o con un archivo que no está en él, detiene la exportación con su nombre. Protege, por ejemplo, partidas guardadas o un `--output` equivocado.
- Se escribe en `<salida>.reality-new` y se cambia al final con dos renombrados. Un corte entre ambos lo repara la siguiente exportación.
- Dentro del proyecto solo vale una carpeta de `Builds/`.

## Cancelar

Cancelar es terminar el proceso: por lo anterior, es seguro en cualquier punto. `PlatformProcess::Run` gana una variante con `ProcessRunOptions` (cancelación y salida línea a línea). Cerrar el editor también cancela.

## Editor

Sección «Export» del panel Deploy: perfil elegido, carpeta de salida, «Export Game», «Export To...» (pide la carpeta con `onExportTo`, porque el diálogo del sistema se abre entre dos frames), y durante la exportación la etapa y «Cancel». Al acabar, la ruta y «Run», si es de la plataforma del editor.

- «Export To...» no se guarda: una ruta absoluta es de un equipo y `Assets.rcook` es de todos.
- Antes ofrece guardar la escena y aplicar los ajustes, porque se exporta lo que hay en disco.
- Desactivado, con su motivo, sin AssetCooker, sin perfiles, en solo lectura o con `CookQueue` ocupada. Mientras exporta, las importaciones esperan.
- Los errores se muestran en un diálogo, como los de cocinar, y enteros en la consola.

## Nombre e icono

- El nombre es el del proyecto, que ya es válido como nombre de archivo en los tres sistemas. Da también la carpeta de datos del usuario: cambiarlo deja atrás la configuración del jugador.
- El icono es de E.28c. Necesita un codificador de PNG, recursos de Windows que solo se pueden escribir desde Windows, `.icns` y un `.desktop`. Hasta entonces el juego tiene el icono del sistema.

## Cambios en lo que ya existe

| Archivo | Cambio |
|---|---|
| `ExportRequest.h` | `m_playerDirectory` vacía: `PlayerPackageLocator`. Añadir `m_toolsDirectory`, la carpeta de AssetCooker |
| `ProjectExporter.h` | `Run` devuelve `std::optional<ExportResult>` y recibe `const std::function<void(std::string_view)>& onStage`. La salida se rige por `ExportOutput` |
| `CookRequest.h`, `Cooker`, `PipelineProgramCollector` | `requirePrograms`: los avisos de programas no registrados, no válidos o sin SPIR-V son errores |
| `main.cpp` del cooker | `ExportCommandLine` antes que `CookCommandLine`; vaciar la salida tras cada línea |
| `Tools/AssetCooker/CMakeLists.txt` | Los `.cpp` nuevos y la versión del motor (`PROJECT_VERSION`) como definición |
| `PlatformProcess.h` | `Run(executable, arguments, const ProcessRunOptions&)`; la de ahora la llama. `ProcessStatus::Cancelled` |
| `PlatformPaths.h` | `ResourceDirectory()`, una implementación por sistema |
| `PlayerPaths` | `Find` usa `ResourceDirectory()` |
| `Apps/Player/CMakeLists.txt`, `cmake/PlayerPackage.cmake` (nuevo) | Objetivo `PlayerPackage`, solo con `REALITY_SHIPPING`: vacía su carpeta, instala el componente, y escribe `Player.ini`. Una sola lista de carpetas de shaders. En Shipping: subsistema de ventanas, enlace estático de libstdc++ en Linux, RPATH y `Info.plist` en macOS |
| `Apps/Editor/CMakeLists.txt` | Generar `Players.ini` |
| `DeployPanelDesc.h`, `DeployPanel` | `GameExport*` (nulo: no puede), `onExport(profile, output)` y `onRunGame(executable)`; sección «Export». Cambiar el comentario de `DeployPanel.h` que la anuncia |
| `EditorApplication` | Dueño de `GameExport`; confirma cambios antes de empezar; `CookQueue::Update(false)` mientras exporta; `sys.Editor.Export.TimeoutSeconds` |
| `Projects/Sandbox/ProjectSettings/Assets.rcook` (nuevo) | Un perfil por plataforma |
| `ci.yml` | En Shipping, crear `PlayerPackage` antes de `ctest` |
| `projects.md` | Comando con `--export`, `Builds/<perfil>/<juego>/` y enlace a este documento |

`asset-cooker-qa-eng` hace el cooker, el paquete y la CI; `rhi-render-core-eng`, los cambios de `Platform/`; `engine-ecs-anim-eng`, Player y el editor.

## Tests

Sin GPU, con un paquete de Player de prueba:

- Dos perfiles con distinto `MaxDimension`; repetir una exportación sin cambios da los mismos archivos.
- Cada motivo de fallo del paso 1; un programa sin SPIR-V; un paquete incompleto, de Debug o de otra plataforma.
- `ExportOutput`: carpeta ajena, archivo añadido, enlace, salida que contiene el proyecto, cada punto de corte de `Commit`, y registro con `..` o rutas absolutas.
- `ExportAudit` con un archivo de cada tipo prohibido.
- `PlatformProcess`: cancelar, y recibir las líneas antes de que acabe.

Con el Shipping de cada sistema, en `ctest`: crear el paquete y exportar `Projects/Sandbox`. Con GPU, arrancar el juego exportado desde otra carpeta.

## Fuera de alcance

Instaladores, firma y notarización (macOS bloquea por defecto un juego descargado sin notarizar), compilar para otra plataforma, parches, y elegir escenas por perfil.

## Referencias

- CMake, [InstallRequiredSystemLibraries](https://cmake.org/cmake/help/latest/module/InstallRequiredSystemLibraries.html).
- LunarG, [Getting Started with the macOS Vulkan SDK](https://vulkan.lunarg.com/doc/view/latest/mac/getting_started.html) y [The State of Vulkan on Apple](https://www.lunarg.com/?p=4048).
