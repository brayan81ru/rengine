# Importar un modelo (`.rimport`)

> **Retirado (E.26c).** Los huecos de un modelo importado están ahora en los ajustes de importación de su [`.rmeta`](rmeta.md#model-import). Cocinar o importar con un `.rimport` es un error: `AssetCooker --source <dir> --create-metadata` pasa sus huecos al `.rmeta` y lo borra. Este documento describe el formato que convierte; las reglas de importar y reimportar siguen valiendo, con el `.rmeta` en lugar del `.rimport`, y los assets nuevos ya no cambian de ruta.

Cocinar un `.glb` u `.obj` genera sus materiales dentro de la salida, y no se pueden editar. **Importarlo** los convierte en assets propios, con fuente en el directorio de fuentes, como en Unreal y Unity. El runtime no distingue nada: la malla cocinada referencia materiales por `AssetId`.

```
AssetCooker --source <dir> --import Props/Crate.glb [--import <otro>]... [--cvar nombre=valor]...
```

- El modelo se nombra por su ruta dentro del directorio de fuentes, con sus mayúsculas.
- No cocina nada y no admite `--output`. Imprime los archivos que escribe.
- Es lo único del cooker que escribe en las fuentes. La lógica está en `ModelAssetImporter`, que usará el editor (E.17).
- Cada modelo se importa por separado: si uno falla no se escribe nada suyo y el código de salida es 1.

## Qué escribe

| Archivo | Contenido |
|---|---|
| `Props/Crate/Materials/<material>.rmaterial` | Un master de `Core_PBR` por material, con sus valores ([rmaterial.md](rmaterial.md)) |
| `Props/Crate/Textures/<imagen>.<ext>` | Las imágenes embebidas que usa algún material, con sus bytes originales. La extensión sale del contenido |
| `Props/Crate.glb.rimport` | El material de cada hueco de la malla |

Las imágenes externas no se copian: el material las nombra donde están (`Props/CrateOrm.dds`).

Los nombres salen de los del modelo, que no son de fiar, con las reglas de [README.md](README.md#nombres-de-las-texturas): los caracteres no válidos (también `/` y `\`) pasan a `_`, un nombre reservado de Windows lleva `_` delante, uno repetido lleva un número y ninguno pasa de 100 caracteres. Un material sin nombre es `Material<n>`, y una imagen sin nombre, `Texture<n>`.

## Formato

```json
{
    "version": 1,
    "slots": [
        { "name": "Planks", "material": "Props/Crate/Materials/Planks.rmat" },
        { "name": "Planks", "occurrence": 1, "material": "Materials/Gold.rmat" },
        { "name": null, "material": null }
    ]
}
```

| Clave | Obligatoria | Valor |
|---|---|---|
| `version` | Sí | 1 |
| `slots` | Sí | Array de huecos, sin claves (`name`, `occurrence`) repetidas |
| `name` | Sí | Nombre del material en el modelo, que puede ser `""`. `null`: las primitivas sin material |
| `occurrence` | No (0) | Cuál de los materiales del archivo con ese nombre, en su orden |
| `material` | Sí | Ruta de asset de un `.rmat`, o `null` para el material por defecto del motor |

Un hueco puede reasignarse a **cualquier** material: se cambia `material` por la ruta del `.rmat` de un `.rmaterial`, de un `.rmatinst` o de otro modelo. La ruta distingue mayúsculas.

Es JSON estricto en UTF-8 (se admite BOM), de no más de `sys.Cooker.MaxSourceFileMB`. Una clave desconocida o repetida, u otro tipo, es un error.

## Al cocinar

Un modelo con `.rimport` no genera materiales ni texturas propias: cada hueco toma el material que dice el archivo, y la malla depende de él.

- El material no existe: error, y no se escribe nada.
- Un hueco del modelo no está en el archivo (el modelo cambió y no se ha vuelto a importar): aviso, y usa el material por defecto.
- Un `.rimport` sin su modelo: aviso, y se ignora.

Sin `.rimport`, el cocinado es el de siempre.

Importar **cambia las rutas** de los materiales y de las texturas embebidas (`Props/Crate/Planks.rmat` pasa a `Props/Crate/Materials/Planks.rmat`, y `Props/Crate/Wood.dds` a `Props/Crate/Textures/Wood.dds`). Quien los nombrase (una escena, el padre de un `.rmatinst`, la textura de un `.rmaterial`) debe cambiar la ruta; el cooker falla si falta.

## Reimportar

Volver a importar solo añade. La geometría se actualiza al cocinar.

- Un hueco que ya está en el `.rimport` no se toca: se conserva la asignación y no se crea nada, aunque se haya borrado su `.rmaterial`. Para generarlo otra vez se quita su entrada.
- Un hueco nuevo crea su `.rmaterial` y su entrada.
- Un hueco que el modelo ya no tiene se avisa y **se conserva**, por si vuelve.
- Ningún `.rmaterial` ni imagen existentes se escriben. Si ya hay un `.rmaterial` o `.rmatinst` con el nombre que tocaba, se usa tal cual, con un aviso. Si hay una imagen con ese nombre y los mismos bytes, se usa; si es distinta, la nueva lleva un número (`Wood_2.png`).
- El `.rimport` solo se reescribe si hay huecos nuevos, conservando los que tenía.
- Si el modelo cambia un material o una imagen de un hueco que ya existe, esos cambios **no** llegan a los assets importados.

Los huecos se reconocen por el nombre del material: renombrarlo en el modelo crea un hueco nuevo, y reordenar materiales del mismo nombre (o sin nombre) intercambia sus asignaciones.

## Equivalencia con el cocinado sin importar

La malla se ve igual: los `.rmaterial` guardan todos los parámetros de `Core_PBR` que da el modelo, el modo de transparencia, `alphaCutoff`, las dos caras y el muestreo de cada textura (modos U y V, filtro y `texCoord`), y las texturas cocinadas tienen los mismos bytes. Lo que el cooker no aplica al cocinar (transformaciones de textura, mapas que `Core_PBR` no usa) tampoco se importa.

Excepción: una imagen **gris** usada como mapa de normales en un glTF no se puede expresar, porque un `.rmaterial` la rechaza. Se deja fuera con un aviso, como ya se hace con un mapa de alturas de un OBJ.
