# Fuentes `.rmaterial` y `.rmatinst`

Materiales escritos a mano, sin depender de un glTF u OBJ, como en Unreal y Unity, o creados al [importar un modelo](rimport.md). Son archivos JSON en UTF-8 dentro del directorio de fuentes; el cooker los convierte en [`.rmat`](rmat.md). El runtime nunca los lee.

| Fuente | Qué es | Salida |
|---|---|---|
| `Materials/Gold.rmaterial` | Un **master**: shader, modo, opciones y valores | `Materials/Gold.rmat` |
| `Materials/GoldWorn.rmatinst` | Una **instancia**: un padre y los valores que sustituye | `Materials/GoldWorn.rmat` |

Dos fuentes que den la misma salida, también un material de un modelo, son un error.

## `.rmaterial`

```json
{
    "shader": "Core_PBR",
    "blendMode": "masked",
    "alphaCutoff": 0.4,
    "twoSided": true,
    "parameters": {
        "BaseColorFactor": [1.0, 0.77, 0.34, 1.0],
        "MetallicFactor": 1.0,
        "RoughnessFactor": 0.25
    },
    "textures": {
        "BaseColorTexture": "Textures/Gold.dds",
        "NormalTexture": {
            "path": "Textures/Scratches.dds",
            "addressU": "clampToEdge",
            "addressV": "repeat",
            "filter": "linear",
            "texCoord": 1
        }
    }
}
```

| Clave | Obligatoria | Valor | Defecto |
|---|---|---|---|
| `shader` | Sí | Nombre de un material shader del registro (`MaterialShaderRegistry`) | |
| `blendMode` | No | `"opaque"`, `"masked"` o `"blend"`. `blend` solo si la base del shader lo permite | `"opaque"` |
| `alphaCutoff` | No | Número no negativo. Solo con `"masked"` | 0.5 |
| `twoSided` | No | `true` o `false` | `false` |
| `options` | No | Objeto: opción estática (`MATERIAL_...`) a un entero de 0 a su número de valores menos 1. `Core_PBR` no tiene ninguna | Las del shader |
| `parameters` | No | Objeto: nombre a un número (`Float`) o a un array de 2, 3 o 4 números | Los del shader |
| `textures` | No | Objeto: nombre a una ruta, o a un objeto con `path` y el muestreo | Ninguna |

Los nombres de parámetros y texturas de `Core_PBR` están en [rmat.md](rmat.md). Solo se escribe lo que el archivo dice: lo demás toma el valor por defecto del shader al cargar.

Muestreo de una textura: `addressU` y `addressV` son `"repeat"` (defecto), `"mirroredRepeat"` o `"clampToEdge"`; `filter`, `"linear"` (defecto) o `"nearest"`; `texCoord`, 0 (defecto) o 1.

## `.rmatinst`

```json
{
    "parent": "Materials/Gold.rmat",
    "alphaCutoff": 0.6,
    "parameters": { "RoughnessFactor": 0.7 },
    "textures": { "BaseColorTexture": "Textures/GoldWorn.dds" }
}
```

| Clave | Obligatoria | Valor |
|---|---|---|
| `parent` | Sí | Ruta de asset del `.rmat` padre |
| `parameters`, `textures` | No | Como en `.rmaterial`, solo lo que sustituye |
| `alphaCutoff` | No | Solo si el master es `"masked"`. Sin él, el del padre |

- El padre puede ser un master (de un `.rmaterial` o de un modelo, como `Props/Box/Wood.rmat`) u otra instancia. El cooker aplana la cadena: la salida apunta siempre al master, con las sustituciones de toda la cadena; gana la más cercana a la instancia.
- Una instancia no cambia `shader`, `blendMode`, `twoSided` ni `options`: son errores.
- Una textura sustituida reemplaza también su muestreo.

## Texturas

`path` es la ruta de asset de la textura de una imagen, sin sufijo de uso: `Textures/Gold.dds` para `Textures/Gold.png`, o `Characters/Hero/Skin.dds` para una imagen embebida que algún material del modelo use. El cooker decide el formato según el uso que declara el shader y, si la imagen tiene varios, escribe en el `.rmat` la ruta con su sufijo (`_linear`, `_normal`; ver [README.md](README.md#nombres-de-las-texturas)). Una imagen gris no vale como mapa de normales.

## Errores

A diferencia del runtime, que ignora con un aviso los nombres que no coinciden, el cooker falla y no escribe nada si:

- el archivo no es un objeto JSON estricto (sin comentarios, comas finales ni `NaN`), tiene un byte cero o supera `sys.Cooker.MaxSourceFileMB`; un BOM inicial se admite;
- hay una clave desconocida o repetida, o un valor de otro tipo;
- el shader no existe, o un parámetro, textura u opción no es suyo, o el número de componentes no coincide;
- el padre no existe (la ruta distingue mayúsculas) o los padres forman un ciclo;
- una textura no existe.
