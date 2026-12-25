# Proyectos

Un juego es una carpeta con `Project.rproject`. El editor, el cooker, Player, Sandbox y la exportación reciben la misma ruta (`--project`). Los contratos están en `RealityCore/Project`, `RealityEngine/Project`, `RealityEditor/Project` y `Tools/AssetCooker/Private/Project`; los tickets, E.25a a E.25f, E.27 y E.28 de `MASTER_PLAN.md`.

Estado: implementados el formato, las rutas, el cooker (E.25a), la migración del Sandbox (E.25b), el editor con proyecto (E.25c), el Hub y las plantillas (E.25d) el pueblo como escena (E.25f) y los paneles Project y Deploy (E.25e) y el Player (E.27). La exportación, pendiente.

## Carpetas

```
MiJuego/
  Project.rproject      nombre, versión del formato y del motor
  .gitignore            Library/, UserSettings/ y Builds/
  Assets/               fuentes con su .rmeta; también las escenas (Assets/Scenes/)
  ProjectSettings/
    Engine.ini          CVars del proyecto, con sys.Project.StartupScene
    Scalability.ini     opcional: sustituye entero al del motor
    Layers.ini          nombres de las capas
    Tags.txt            nombres de los tags, uno por línea
    Assets.rcook        perfiles de despliegue y ajustes de cocinado por tipo
  Library/              regenerable, fuera del control de versiones
    Cooked/<destino>/   assets cocinados y su manifiesto
    Index/<destino>.json
    Cache/              caché del cooker, común a todos los destinos
    Editor/             espacio de trabajo del editor (CookWorkspace)
  UserSettings/         de cada usuario, fuera del control de versiones
    State.ini           última escena y perfil que se muestra
    Recovery/           copias de recuperación
    Editor.lock         impide abrirlo en dos editores
  Builds/<perfil>/      juegos exportados
```

| Unity | Aquí |
|---|---|
| `Assets`, `.meta` | `Assets`, `.rmeta` |
| `ProjectSettings` | `ProjectSettings` |
| `Library`, `UserSettings` | Iguales |
| `ProjectVersion.txt` | `Project.rproject` |
| Hub, plantillas | Project Hub, `Templates/` |

- `Project.rproject` tiene un nombre fijo, como una carpeta de Git: no hay dos posibles. Es un `.ini`, no JSON, para que el runtime lo lea sin RapidJSON.
- **Una sola raíz de fuentes por proyecto.** Las rutas lógicas son relativas a `Assets/`. Las mallas del menú Create (`Editor/Primitives`) son parte de cada proyecto: llegan con la plantilla, como en el editor anterior. Así el cooker no necesita mezclar carpetas.
- `Assets.rcook` pasa de la raíz de los fuentes a `ProjectSettings/`: no es un asset. Con `--source`, sin proyecto, sigue en la raíz. Hoy el repositorio no tiene ninguno.
- `<destino>` es `Platform-windows` o `Profile-Demo`, para que un perfil llamado `windows` no pise a la plataforma.
- Borrar `Library/` nunca pierde trabajo; por eso la recuperación está en `UserSettings/`.
- Las preferencias del editor (skin, escala, cámara) y la disposición de los paneles son del usuario, no del proyecto: siguen en su carpeta de datos.

## Quién lee qué

| | Editor | AssetCooker | Player y Sandbox |
|---|---|---|---|
| Entrada | `--project`, o el Hub | `--project` y `--platform` o `--profile` | `--project`, o la carpeta `Game/` junto al ejecutable |
| Fuentes y `.rmeta` | Sí | Sí | No |
| `Engine.ini`, `Scalability.ini`, `Layers.ini` | Sí | No | Sí |
| `Assets.rcook` | Sí | Sí | No |
| `Library/` | Sí | Escribe | Solo `Cooked/<destino>` |

`--library <carpeta>` cambia dónde está `Library/`. Lo usa la compilación para no escribir en el árbol de fuentes ni compartir la carpeta entre presets.

```
Editor      --project Projects/Sandbox
AssetCooker --project Projects/Sandbox --platform linux
AssetCooker --export --project Projects/Sandbox --profile "Windows"
Player      --project Projects/Sandbox --profile "Demo"
```

### Juego desplegado

La exportación escribe `Builds/<perfil>/<juego>/` con este contenido (`export.md`).

`Game/` tiene `Project.rproject`, `ProjectSettings/` (sin `Assets.rcook`, tags ni CVars `sys.Editor.*` y `sys.Cooker.*`) y `Cooked/`, que E.28b sustituye por `.pak`. `GameContentLocator` da las mismas rutas para un proyecto y para un juego desplegado, así que Player no los distingue. Un Player de Shipping no acepta `--project`.

## Abrir, crear y cambiar de proyecto

- Sin `--project`, el editor abre el Hub: recientes, ejemplos, crear desde una plantilla y abrir del disco.
- **Elegir un proyecto inicia el editor de nuevo con `--project`**, como Unity. Hay CVars que solo se leen al arrancar (`r.RayTracing.Enabled`) y las fija el proyecto: cambiarlo en el mismo proceso dejaría las del anterior. Sustituye al criterio de E.25 de no recrear el dispositivo. Hace falta `PlatformProcess::StartDetached`, que añade E.25d.
- El orden de arranque es: `ProjectLayout::Find`, `EditorProject::Open`, `ConfigSession` con el `Engine.ini` del proyecto, y la aplicación.
- La escena inicial es una ruta de identidad. El editor busca su fuente en el catálogo; el juego la carga cocinada. Mover la escena no la rompe.
- Una plantilla es un proyecto completo con un `Template.ini`; se comprueba cocinándola. Crear es copiar y escribir el nombre: las identidades se conservan, porque los ids son propios de cada proyecto.
- `FormatVersion` más nueva: error. Motor más nuevo con el mismo formato: aviso.

## Migración del repositorio

| Hoy | Después |
|---|---|
| `Apps/Sandbox/Assets/` | `Projects/Sandbox/Assets/` |
| `Apps/Editor/Assets/Editor/Primitives/` | `Projects/Sandbox/Assets/Editor/Primitives/` y en cada plantilla |
| `Apps/Editor/Scenes/Showcase.rscene` | `Projects/Sandbox/Assets/Scenes/Showcase.rscene` |
| `Config/Engine.ini` | `Projects/Sandbox/ProjectSettings/Engine.ini` |
| `Apps/*/Scripts/generate_*.py` | `Projects/Sandbox/Generators/` |
| `Config/Scalability.ini` | Igual: es del motor |
| `Apps/Editor/Branding/` | Igual: es del editor, no de un proyecto |

- **Los ids no cambian.** Cada `.rmeta` se mueve con su fuente y ya dice la identidad (`Props/Crate`, `Editor/Primitives/Cube`, `Scenes/Showcase`), que coincide con la ruta nueva dentro de `Assets/`. Se mueve con `git mv`, sin tocar el contenido.
- Un solo proyecto de ejemplo: el pueblo y la escena de demostración comparten mallas y cielo.
- Copiar las primitivas, el suelo y el cielo a las plantillas no duplica nada en Git, que guarda una vez los archivos iguales.

### Qué sigue siendo código

| Parte de Sandbox | Destino |
|---|---|
| Aplicación, HUD, controles, luces animadas, noche y pruebas de depuración | Código. Se revisa cuando haya Player y scripts C# |
| `Benchmark/`, recorrido de la cámara y lo que se mueve | Código: la medida depende solo del número de frame |
| `VillageBuilder` | Pasa a ser el generador de `Scenes/Village.rscene` (E.25f), que se abre en el editor y que carga el benchmark (`Sandbox --export-village <archivo>`). Lo que se mueve está en `VillageCrowd`, por tag |
| `SceneBuilder` | Código; `Showcase.rscene` es su versión editable |

### Compilación

- Una función de CMake, `reality_cook_project(<nombre> <carpeta>)`, cocina con `--project` y `--library build/<preset>/Projects/<nombre>/Library` para la plataforma del equipo. Depende de los fuentes, de `Assets.rcook` y del cooker.
- Sandbox recibe un `Game/` junto al ejecutable, como un juego desplegado: arranca sin argumentos, también en Shipping para medir.
- El editor recibe `SampleProjects.ini`, con la ruta del proyecto y de su `Library/` de compilación. El Hub lo muestra como ejemplo.
- Los assets se cocinan una vez, no una por aplicación como hoy.
- Sin cooker (`REALITY_BUILD_COOKER=OFF`), `Game/` no tiene `Cooked/`: Sandbox arranca y lo avisa, como hoy.

### Tests

| Test | Cambio | CI |
|---|---|---|
| `Sandbox.Smoke` | Ninguno: usa su `Game/` | Se omite sin GPU (77) |
| `Editor.Smoke` | `--project Projects/Sandbox --library <la de la compilación>`; solo lectura, funciona con el proyecto abierto en otro editor | Se omite sin GPU (77) |
| Tests de GPU | Ninguno: usan shaders y mallas de prueba, no el proyecto | Como hoy |
| `AssetCooker` | Cambia la ruta de la fuente tipográfica | Los tres sistemas |
| Núcleo (`Scalability: the shipped .ini files`) | Lee el `Engine.ini` del proyecto de ejemplo | Los tres sistemas |
| `Projects.Ids` (nuevo) | La lista de rutas cocinadas de Sandbox contiene todas las de antes de migrar. Solo CMake, sin GPU | Los tres sistemas |
| `Projects.Template.<nombre>` (nuevo) | Cada plantilla se cocina sin errores ni avisos y tiene su escena inicial | Los tres sistemas |
| `Benchmark` | Mismo comando | No |

La migración se comprueba comparando byte a byte el directorio cocinado y las capturas de antes y de después.

## Fuera de alcance

- Lista de escenas por build: se despliega todo lo que se cocina. Las dependencias por escena llegan con los bundles (20.2).
- Paquetes o fuentes compartidas entre proyectos: solo si aparece la necesidad.
- Scripts C# del proyecto: `Assets/` con la Fase 17, que decidirá dónde compila su ensamblado (dentro de `Library/`).
- Shaders de los Material Graph del proyecto (8.3): su salida irá en `Library/Cooked`, no en `Shaders/`, que es del motor.
