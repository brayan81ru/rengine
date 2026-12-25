# Fuente `.rmatgraph`

Un **master** cuya superficie calcula un grafo de nodos. Es JSON en UTF-8, como [`.rmaterial`](rmaterial.md). `Materials/Brick.rmatgraph` da `Materials/Brick.rmat`, que lleva dentro su shader compilado ([rmat.md](rmat.md)). Un `.rmatinst` lo nombra como padre igual que a cualquier otro master. El runtime nunca lee esta fuente.

Diseño: [material-graph.md](../architecture/material-graph.md). Código: `RealityAssetMeta/MaterialGraph/MaterialGraphFile`.

```json
{
    "version": 1,
    "blendMode": "masked",
    "alphaCutoff": 0.4,
    "parameters": [
        {
            "name": "Tint",
            "value": [1.0, 0.8, 0.6, 1.0],
            "displayName": "Tint",
            "category": "Base",
            "color": true
        },
        { "name": "Roughness", "value": 0.7, "min": 0.0, "max": 1.0 }
    ],
    "textures": [
        { "name": "BaseColorMap", "usage": "color", "path": "Textures/Brick.dds", "category": "Base" }
    ],
    "nextNodeId": 6,
    "nodes": [
        { "id": 1, "type": "Output.Core_PBR", "position": [640.0, 0.0] },
        { "id": 2, "type": "Texture.Color", "position": [0.0, 0.0], "properties": { "Name": "BaseColorMap" } },
        { "id": 3, "type": "Texture.Sample", "position": [260.0, 0.0] },
        { "id": 4, "type": "Parameter.Float4", "position": [260.0, 160.0], "properties": { "Name": "Tint" } },
        { "id": 5, "type": "Math.Multiply.Float4", "position": [460.0, 0.0] }
    ],
    "connections": [
        { "from": 2, "output": "Texture", "to": 3, "input": "Texture" },
        { "from": 3, "output": "RGBA", "to": 5, "input": "A" },
        { "from": 4, "output": "Value", "to": 5, "input": "B" },
        { "from": 5, "output": "Result", "to": 1, "input": "baseColor" }
    ],
    "groups": [
        { "id": 1, "name": "Color", "color": [0.2, 0.4, 0.6], "nodes": [2, 3, 4, 5] }
    ],
    "comments": [
        { "id": 1, "text": "Height goes in Alpha", "position": [0.0, -120.0], "size": [240.0, 80.0] }
    ]
}
```

## Claves

| Clave | Obligatoria | Valor |
|---|---|---|
| `version` | Sí | 1. Una mayor se rechaza |
| `blendMode`, `twoSided`, `alphaCutoff` | No | Como en `.rmaterial` |
| `parameters` | No | Lista, en el orden del editor. `name` y `value` obligatorios; el tipo sale de `value`: un número (`Float`) o un array de 2, 3 o 4 |
| `textures` | No | Lista. `name` y `usage` (`"color"`, `"data"`, `"normal"`) obligatorios; `path` y el muestreo, como en `.rmaterial` |
| `nextNodeId` | Sí | Mayor que todos los ids: un id no se reutiliza |
| `nodes` | Sí | Por id creciente. `id`, `type` y `position` obligatorios; `typeVersion` (defecto 1), `properties` y `inputs`, solo lo que no tiene el valor por defecto |
| `connections` | No | `from`, `output`, `to`, `input`: ids y nombres de pines |
| `groups`, `comments` | No | No cambian el resultado |

Metadatos admitidos en `parameters` y `textures`: `displayName`, `tooltip`, `category`; y solo en `parameters`, `unit`, `color`, `min`, `max`, `softMin`, `softMax`, `step` y `logarithmic`. Son las claves de `core::PropertyMetadata` y es lo que enseña una instancia.

El shader base no se escribe: es el del nodo de salida.

## Valores de un nodo

Booleano, número, array de 2 a 4 números o texto, según el tipo del valor por defecto del nodo. Un entero con parte decimal es un error. Un objeto reflejado, como una curva, es `{ "object": "<base64 de GraphObject::m_archive>" }`: su contenido es un archivo binario y no se edita a mano.

## Textura sin imagen

| `usage` | Lo que lee el shader |
|---|---|
| `color`, `data` | 1, 1, 1, 1 |
| `normal` | 0.5, 0.5, 1, 1 (plana) |

## Errores

Fallan al leer: JSON no estricto, clave desconocida o repetida, valor de otro tipo o no finito, versión mayor, tipo de nodo, propiedad o pin desconocidos, id repetido o cero, conexión que `core::NodeGraph` rechaza (tipos, ciclo, pin ocupado) y grupos o comentarios no válidos. Nada se descarta en silencio.

Un grafo bien escrito pero incompleto se lee y falla al compilar, con el id del nodo: ninguna salida o varias, un `Name` que no está en su lista o es de otro tipo, una textura sin conectar, o un nombre que no es un identificador HLSL o está repetido.
