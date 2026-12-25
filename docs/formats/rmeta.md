# Metadatos de assets (`.rmeta`) y del proyecto (`Assets.rcook`)

Cada fuente tiene a su lado un `.rmeta`: quién es el asset, cómo se interpreta su fuente y cómo se cocina en cada despliegue. Equivale al `.meta` de Unity y a los ajustes de importación de Unreal. Se guarda en el control de versiones junto al fuente.

**Nunca se despliega.** El cooker aplica los metadatos al cocinar; el juego solo ve assets cocinados y `.pak`. Leer estos archivos es cosa del módulo `RealityAssetMeta`, que solo enlazan el cooker y el editor. Lo que el runtime necesita (id, tipo y dependencias) ya está en `Assets.rmanifest`, que no cambia.

Estado: el modelo, los archivos, el cocinado y la caché están implementados (E.26a a E.26d). Faltan el inspector (E.26e) y mover en el editor (E.26f).

## `.rmeta`

El nombre es el del fuente entero más `.rmeta`: `Props/Crate.glb.rmeta`.

```json
{
    "version": 1,
    "identity": "Props/Crate",
    "importer": "Model",
    "importerVersion": 1,
    "import": {
        "MaterialMode": "External",
        "Materials": [
            { "Name": "Planks", "Material": "Props/Crate/Planks.rmat" }
        ]
    },
    "cook": { "LodCount": 5 },
    "platforms": {
        "macos": { "Clusters": { "Enabled": false } }
    },
    "profiles": {
        "Demo": { "LodCount": 2 }
    }
}
```

| Clave | Obligatoria | Valor |
|---|---|---|
| `version` | Sí | 1: estructura del archivo |
| `identity` | Sí | Identidad permanente (abajo) |
| `importer` | Sí | `Model`, `Texture`, `Font`, `Material`, `Scene` o `Prefab`. Debe corresponder a la extensión del fuente |
| `importerVersion` | Sí | Versión del significado de los ajustes de ese importador |
| `import` | No | Ajustes de importación: iguales en todos los destinos |
| `cook` | No | Ajustes de cocinado del asset |
| `platforms` | No | Lo mismo para `windows`, `linux` o `macos` |
| `profiles` | No | Lo mismo para un perfil de despliegue, por su nombre |

- `cook`, `platforms` y `profiles` guardan **solo lo que se sustituye**. Un ajuste presente con el valor por defecto no es lo mismo que uno ausente: el presente gana al proyecto.
- Las claves de los ajustes son los nombres de la reflexión. Un struct es un objeto, un enum es el nombre de su valor y un array se sustituye entero.
- JSON estricto en UTF-8 (se admite BOM), de no más de `sys.Cooker.MaxSourceFileMB`. Es un error una clave desconocida o repetida, otro tipo, un valor fuera de rango o una plataforma desconocida. Un perfil que no existe en el proyecto es un aviso y se conserva.
- Se escribe siempre igual para el mismo contenido (orden fijo, cuatro espacios, LF), para que los diffs sean mínimos.

### Versiones

Añadir un ajuste no sube `importerVersion`: el que falta se hereda. Renombrarlo o cambiar su significado sí, con su conversión al leer. Una versión más nueva que la conocida es un error y el archivo no se toca. Los cambios en el **código** que cocina no están aquí, sino en la clave de la caché.

## Identidad

`identity` es la ruta del fuente, sin extensión, **cuando se creó el asset**. No cambia nunca. Los archivos cocinados se llaman como ella, no como la ruta actual:

```
fuente:   Village/Crate.glb        (movido desde Props/)
identity: Props/Crate
salida:   Props/Crate.rmesh, Props/Crate/Planks.rmat
AssetId:  FNV-1a de "Props/Crate.rmesh", el mismo de antes
```

- `AssetId`, el manifiesto, `.rscene`, `.rmat` y `.rmesh` no cambian de formato. Un asset que nunca se ha movido conserva el id que ya tenía, así que **las escenas y los materiales actuales cargan sin convertir nada**.
- Las salidas secundarias (materiales y texturas embebidas, `_linear`, `_normal`, el atlas de una fuente) cuelgan de la misma identidad, sin guardar sus ids.
- Mover un fuente con su `.rmeta` da los mismos bytes en las mismas rutas.
- `AssetId::FromPath` en código C++ usa la ruta de identidad, no la actual.
- Un fuente sin `.rmeta` tiene la identidad de su ruta y ningún ajuste propio. Moverlo sin `.rmeta` cambia su id.
- Un asset nuevo cuya identidad ya esté ocupada (por otro del mismo importador que se movió) recibe `Props/Crate#2`.
- Dos fuentes del mismo importador con la misma identidad, sin distinguir mayúsculas, son un error que nombra a ambos: suele ser una copia hecha con su `.rmeta`. El cooker no elige; el editor da una identidad nueva a la copia, con aviso.

### Rutas dentro de los textos

Una ruta de asset escrita en un `.rmaterial`, un `.rmatinst` o en `Materials` se busca así:

1. como ruta de identidad, es decir, la del archivo cocinado;
2. si no existe, como ruta actual del fuente.

Si ambas existen y son distintas gana la primera, con un aviso. Así un movimiento no obliga a reescribir los textos. Las referencias nuevas del editor se escriben como ruta de identidad.

Las imágenes que nombra un modelo se buscan igual: relativas a la identidad del modelo y, si no hay, relativas a su lugar actual. Un `.mtl` no es un asset: se mueve con su `.obj`.

## Ajustes

Son los que el cooker ya tiene. Los rangos y los defectos están en los headers de `RealityAssetMeta`.

### `Texture`: `cook`

| Ajuste | CVar que le da el defecto |
|---|---|
| `ColorFormat`: `Auto`, `Bc1`, `Bc2`, `Bc3`, `Bc7`, `Rgba8` | `sys.Cooker.Texture.ColorFormat` |
| `DataFormat`: `Auto`, `Bc1` a `Bc5`, `Bc7`, `Rgba8` | `sys.Cooker.Texture.DataFormat` |
| `NormalFormat`: `Auto`, `Bc5`, `Bc7`, `Rgba8` | `sys.Cooker.Texture.NormalFormat` |
| `HdrFormat`: `Auto`, `Bc6h`, `Rgba16f` | `sys.Cooker.Texture.HdrFormat` |
| `GenerateMips`, `AlphaWeightedMips` | `sys.Cooker.Texture.` y el mismo nombre |
| `MaxDimension`, `RefinePasses` | `sys.Cooker.Texture.` y el mismo nombre |

El uso de la imagen (color, datos o normales) no es un ajuste: lo dicen los materiales. Una imagen embebida en un modelo no tiene `.rmeta`: usa los ajustes de textura del proyecto. Para darle los suyos, se importa el modelo.

### `Model`: `cook`

| Ajuste | CVar que le da el defecto |
|---|---|
| `LodCount`, `LodTriangleRatio`, `LodMaxRelativeError`, `OverdrawThreshold` | `sys.Cooker.Mesh.` y el mismo nombre |
| `Clusters`: `Enabled`, `MinTriangles`, `GroupSize`, `SimplifyRatio`, `StuckRatio`, `ConeWeight` | `sys.Cooker.Mesh.Clusters.` y el mismo nombre |

### `Model`: `import`

Sustituye al `.rimport`.

| Ajuste | Valor |
|---|---|
| `MaterialMode` | `Embedded` (defecto): el modelo genera sus materiales al cocinar. `External`: usa los de `Materials` |
| `Materials` | Solo con `External`. Un elemento por hueco: `Name`, `IsUnnamed` (primitivas sin material), `Occurrence` y `Material` (ruta de un `.rmat`; vacía, el material por defecto). En cada elemento se omite lo que tiene su valor por defecto |

El resto de las reglas de [rimport.md](rimport.md) se mantienen: qué se importa, qué se conserva al reimportar y qué pasa con un hueco nuevo. Cambia una cosa: los assets que nacen al importar reciben como identidad la ruta que tenían dentro del modelo (`Props/Crate/Planks`, aunque el archivo sea `Props/Crate/Materials/Planks.rmaterial`), y por eso importar ya **no rompe** las referencias a ellos. Volver a `Embedded` sin borrarlos da dos assets con la misma ruta: error.

### `Font`: `cook`

`EmSize`, `DistanceRange`, `MaxAtlasDimension` y `Characters`, con el defecto de `sys.Cooker.Font.` y el mismo nombre.

### `Material`, `Scene` y `Prefab`

Solo identidad: el propio archivo es su configuración.

### Lo que no es un ajuste

`sys.Cooker.MaxSourceFileMB`, `.Mesh.MaxTriangles`, `.Texture.MaxMegapixels` y `.Texture.Workers` son límites o velocidad de una ejecución, no describen el asset, y siguen siendo solo CVars.

### Importadores futuros

Audio, animación, `.rdata`, `.rscriptgraph`, partículas y demás añaden su `AssetImporterKind`, su struct de ajustes con metadatos de editor y su sección en este documento **en el ticket que implementa su cocinado**. El lector, el escritor, el resolutor, la caché y el inspector son genéricos y no se tocan. No se reservan ajustes sin implementar.

## `Assets.rcook`

Los perfiles de despliegue y los ajustes de los assets que no dan los suyos. En un proyecto está en `ProjectSettings/`; con `--source`, sin proyecto, en la raíz de los fuentes. Es opcional y sigue las mismas reglas de texto.

```json
{
    "version": 1,
    "profiles": [
        { "name": "Windows High", "platform": "windows" },
        { "name": "Demo", "platform": "windows" }
    ],
    "importers": {
        "Texture": {
            "importerVersion": 1,
            "cook": { "RefinePasses": 4 },
            "platforms": { "linux": { "MaxDimension": 8192 } },
            "profiles": { "Demo": { "MaxDimension": 2048 } }
        }
    }
}
```

Cada perfil tiene un nombre único y **una** plataforma. No confundir con los perfiles de escalabilidad (`Scalability.ini`), que el jugador cambia en ejecución: el de despliegue decide qué datos lleva el juego. Las opciones de empaquetado y de exportación las añadirán aquí los tickets 20.2 y E.28.

## Precedencia

De menor a mayor. Se decide **ajuste por ajuste**, y gana la última capa que lo da:

| # | Capa | Dónde |
|---|---|---|
| 1 | Defecto | CVars `sys.Cooker.*` de la ejecución |
| 2 | Proyecto | `importers.<tipo>.cook` |
| 3 | Proyecto, plataforma | `importers.<tipo>.platforms` |
| 4 | Proyecto, perfil | `importers.<tipo>.profiles` |
| 5 | Asset | `cook` |
| 6 | Asset, plataforma | `platforms` |
| 7 | Asset, perfil | `profiles` |

El asset gana siempre al proyecto, incluso a su perfil, **salvo en los límites de tamaño** (`MaxDimension` de una textura y `MaxAtlasDimension` de una fuente): el que el proyecto da a un perfil de despliegue (capa 4) es un máximo, y gana el menor de los dos. Con el ejemplo anterior, una textura cuyo `cook` diga `MaxDimension: 4096` sale a 2048 en `Demo`, y una que diga 1024 sigue en 1024; tampoco su propio `profiles` puede pasarlo. Las capas 2 y 3 del proyecto no son topes. En el resto de ajustes, un asset se aparta del perfil del proyecto con su `cook`. El inspector muestra de qué capa sale cada valor. `--cvar` cambia la capa 1, así que no gana a los archivos.

## Cooker

```
AssetCooker --source <dir> --output <dir> [--platform <nombre> | --profile <nombre>] [--cache <dir>] [--index <archivo>]
AssetCooker --source <dir> --create-metadata
AssetCooker --project <dir> [--library <dir>] (--platform <nombre> | --profile <nombre>)
```

Con `--project` (`docs/architecture/projects.md`) el proyecto da las carpetas y `--source`, `--output`, `--cache` e `--index` no se admiten. Se cocina `Assets/` con `ProjectSettings/Assets.rcook` a `Library/Cooked/<destino>`, con el índice en `Library/Index/<destino>.json` y la caché en `Library/Cache`; `<destino>` es `Platform-<plataforma>` o `Profile-<perfil>` (el espacio pasa a `+`). El destino es obligatorio, salvo para `--import` y `--create-metadata`, que solo toman `Assets/`. `--library` cambia `Library/` y no puede estar dentro de `Assets/`.

- Sin `--platform` ni `--profile` solo cuentan las capas 1, 2 y 5: la salida no depende de la máquina que cocina. Un perfil trae su plataforma.
- Cocinar **no escribe** en los fuentes. `--create-metadata` crea los `.rmeta` que faltan, con la identidad de su ruta, y convierte los `.rimport`. Los existentes no se tocan.
- Un `.rmeta` sin su fuente es un aviso y se ignora. Un `.rmeta` no válido es un error.
- `--index` escribe qué salidas dio cada fuente, para el catálogo del editor. Debe estar fuera del directorio de salida.
- En el directorio de salida solo hay assets cocinados y `Assets.rmanifest`.

### Caché

Con `--cache`, un asset se reutiliza si coincide todo lo que decide sus bytes (`CookCacheRecord`):

- los bytes de sus fuentes, incluidos los externos, como un `.mtl`;
- sus ajustes **ya resueltos**, no el texto del `.rmeta`;
- lo que le piden otros assets, como el uso de una textura;
- la versión de su formato y la del código que lo cocina.

Se guardan las mallas, las texturas y las fuentes (`.rfont` y su atlas), que es lo que cuesta; los materiales y las escenas se escriben siempre. Las rutas de los fuentes en la clave son relativas al fuente del asset.

Por eso cambiar un ajuste de `macos` no recocina nada en Windows, dos perfiles que coinciden en un asset comparten su resultado, y mover un fuente no lo recocina si el resto de sus datos es igual. Con caché o sin ella, los bytes de la salida son los mismos.
