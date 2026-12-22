# Formato `.rmesh`

Magic `RMSH`, versión 1. Contenedor, versionado y validación común: [README.md](README.md).

## Convenciones

Las de glTF 2.0: metros, mano derecha, +Y arriba, caras frontales en sentido antihorario y coordenadas de textura con origen arriba a la izquierda. Posiciones en `float` y en espacio de malla; la posición de mundo en `double` es de la entidad.

## Secciones

| Sección | Tipo | Elemento | Stride | `m_index` | Obligatoria |
|---|---|---|---|---|---|
| `Info` | 1 | `MeshInfo`, uno solo | 24 | 0 | Sí |
| `MaterialSlots` | 2 | `MeshMaterialSlot` | 16 | 0 | Sí |
| `Lods` | 3 | `MeshLod`, de 1 a 8 | 20 | 0 | Sí |
| `Submeshes` | 4 | `MeshSubmesh` | 36 | 0 | Sí |
| `Strings` | 5 | bytes | 1 | 0 | Si algún slot tiene nombre |
| `Positions` | 16 | `MeshVertexPosition` | 12 | LOD | Sí |
| `Attributes` | 17 | `MeshVertexAttributes` | 16 | LOD | Sí |
| `TexCoords1` | 18 | `MeshVertexTexCoord` | 8 | LOD | No |
| `Colors` | 19 | `MeshVertexColor` | 4 | LOD | No |
| `Indices` | 32 | `uint16` o `uint32` | 2 o 4 | LOD | Sí |

Se escriben con `kFlagRequired` todas menos `TexCoords1` y `Colors`. Si una de estas dos existe, existe en todos los LODs.

## LODs

- El LOD 0 es el más detallado. Cada LOD tiene vértices e índices propios, sin compartir, para poder cargarlo y descartarlo por separado (Ticket 20.6).
- `MeshLod::m_error` es la desviación geométrica en metros. El runtime elige LOD proyectándola en pantalla; el umbral es una CVar, no un dato del archivo.
- `Submeshes` contiene primero los submeshes del LOD 0, luego los del 1, y así. Un LOD puede tener menos submeshes que el anterior.

## Vértices

Streams separados: la profundidad, las sombras y las BLAS solo leen `Positions`. Todas las zancadas son múltiplo de 4, como exige MoltenVK (`docs/research/moltenvk.md`).

`MeshVertexAttributes` guarda normal y tangente en mapeo octaédrico de 16 bits. Codificación de un vector unitario `v`:

```
p = v.xy / (|v.x| + |v.y| + |v.z|)
e = v.z >= 0 ? p : (1 - |p.yx|) * signNotZero(p)        signNotZero(0) = +1
normal     = round(e * 32767)
tangent[0] = round(e.x * 32767)
tangent[1] = handedness * (1 + round((e.y * 0.5 + 0.5) * 32766))
```

`round` redondea al entero más cercano y los empates se alejan de cero. La orientación (`handedness`) es el `w` de la tangente de glTF: `bitangent = cross(normal, tangent) * w`. Se calcula por píxel con los vectores interpolados y sin normalizar, como pide MikkTSpace.

## Índices

Lista de triángulos. 16 bits si el LOD tiene como mucho 65535 vértices y 32 si tiene más: el tipo se deduce de `m_vertexCount` y el stride debe coincidir. Son relativos al primer vértice del LOD.

## Validación propia

- `Info` tiene un elemento; `Lods`, entre 1 y 8.
- Cada LOD tiene sus tres secciones obligatorias, y ninguna sección por LOD tiene un `m_index` fuera de rango.
- Cada stream tiene `m_vertexCount` elementos e `Indices` tiene `m_indexCount`.
- Los rangos de submeshes cubren `Submeshes` sin huecos; los de índices cubren cada LOD sin huecos. Los conteos no son cero y los de índices son múltiplo de 3.
- `m_materialSlot` está dentro de `MaterialSlots`.
- **Todos los índices son menores que `m_vertexCount`.** Sin esto, un archivo dañado haría leer a la GPU fuera del buffer.
- Cajas finitas con mínimo menor o igual que máximo; `m_error` finito, cero en el LOD 0 y no decreciente.
- El contenido de los streams (posiciones no finitas) no hace falta recorrerlo en Shipping: no provoca accesos fuera de rango.

## Extensiones previstas

Cada ticket define sus secciones; aquí solo se comprueba que caben sin cambiar la versión.

| Ticket | Cómo encaja |
|---|---|
| 7.4 Meshlets | Secciones nuevas, opcionales. Quien no las conoce dibuja los LODs discretos, que además son el fallback |
| 16.x Skinning | Stream nuevo por LOD con huesos y pesos, más una sección con el esqueleto. Sin él, la malla se ve en reposo |
| 16.5 Morph targets | Deltas dispersos en secciones nuevas por LOD |
| 10.1 BLAS | Nada nuevo: usa `Positions` e `Indices` |
| 20.6 Streaming | Cada LOD se lee por los offsets de la tabla |
