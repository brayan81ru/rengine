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
| `Clusters` | 48 | `MeshCluster` | 64 | 0 | No |
| `ClusterGroups` | 49 | `MeshClusterGroup` | 32 | 0 | No |
| `ClusterNodes` | 50 | `MeshClusterNode` | 32 | 0 | No |
| `ClusterVertices` | 51 | `uint32` | 4 | 0 | No |
| `ClusterTriangles` | 52 | `uint32` | 4 | 0 | No |

Se escriben con `kFlagRequired` todas menos `TexCoords1`, `Colors` y las de clusters. Si `TexCoords1` o `Colors` existe, existe en todos los LODs. Las cinco de clusters existen todas o ninguna.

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

## Jerarquía de clusters (Ticket 7.4)

Permite que cada parte de la malla tenga su propio nivel de detalle. Es opcional: sin ella se dibujan los LODs. Límites y fuentes en `MeshClusterFormat`.

- Un **cluster** tiene hasta 64 vértices y 124 triángulos de un solo submesh. Sus vértices son índices de los del LOD 0, porque simplificar no crea vértices: no se guarda ninguno nuevo.
- Un **grupo** son clusters vecinos del mismo nivel y submesh. Sus triángulos se simplifican juntos con el borde del grupo bloqueado, y el resultado se divide en los clusters del nivel siguiente.
- Un **nodo** agrupa grupos u otros nodos para descartarlos juntos. La raíz es el nodo 0.

### Qué clusters se dibujan

El error proyectado de una esfera `(center, radius)` con error `e`, desde una cámara a la distancia `d` de su centro, es `e / max(d - radius, near)` por un factor de la proyección. Es aceptable si no supera el umbral. Un cluster se dibuja si:

```
aceptable(m_lodCenter, m_lodRadius, m_lodError)                      el suyo lo es
no aceptable(group.m_center, group.m_radius, group.m_parentError)    el de quien lo reemplaza no lo es
```

Dos condiciones hacen que siempre salga una superficie completa, sin grietas ni solapes:

1. La esfera y el error propios de un cluster son **los mismos bits** que los del grupo del que salió. Así, en cada borde entre niveles, los dos lados deciden lo contrario.
2. Al subir de nivel, la esfera contiene a las anteriores y el error no baja.

Los bordes de cada grupo, y los vértices compartidos por posición entre submeshes, nunca se mueven.

### Cómo los genera el cooker

- Para cada submesh del LOD 0: clusters (`meshopt_buildMeshlets`), grupos (`meshopt_partitionClusters`), simplificación de cada grupo con su borde bloqueado y nueva división en clusters, hasta que no quede nada por simplificar.
- El error de un grupo (`m_parentError`) es el mayor `m_lodError` de sus clusters más el error de su simplificación: cota de la distancia al LOD 0, en metros.
- Un grupo que conserva más de `StuckRatio` de sus triángulos, o el único cluster que queda, es una raíz (`kRootError`). Sus vértices no se mueven en los niveles siguientes, para que los vecinos sigan coincidiendo con él.
- Si el árbol superase `kMaxNodeDepth`, o las posiciones fueran tan grandes que alguna esfera no fuese finita, la malla se escribe sin jerarquía y con un aviso.

| CVar | Por defecto | Rango |
|---|---|---|
| `sys.Cooker.Mesh.Clusters.Enabled` | `true` | |
| `sys.Cooker.Mesh.Clusters.MinTriangles` | 1024 | Las mallas con menos triángulos en el LOD 0 no tienen jerarquía |
| `sys.Cooker.Mesh.Clusters.GroupSize` | 16 | 4 a 24 clusters de media por grupo |
| `sys.Cooker.Mesh.Clusters.SimplifyRatio` | 0.5 | 0.01 a 0.99 |
| `sys.Cooker.Mesh.Clusters.StuckRatio` | 0.85 | 0.01 a 0.99 |
| `sys.Cooker.Mesh.Clusters.ConeWeight` | 0.25 | 0 a 1 |

## Validación propia

- `Info` tiene un elemento; `Lods`, entre 1 y 8.
- Cada LOD tiene sus tres secciones obligatorias, y ninguna sección por LOD tiene un `m_index` fuera de rango.
- Cada stream tiene `m_vertexCount` elementos e `Indices` tiene `m_indexCount`.
- Los rangos de submeshes cubren `Submeshes` sin huecos; los de índices cubren cada LOD sin huecos. Los conteos no son cero y los de índices son múltiplo de 3.
- `m_materialSlot` está dentro de `MaterialSlots`.
- **Todos los índices son menores que `m_vertexCount`.** Sin esto, un archivo dañado haría leer a la GPU fuera del buffer.
- Cajas finitas con mínimo menor o igual que máximo; `m_error` finito, cero en el LOD 0 y no decreciente.
- El contenido de los streams (posiciones no finitas) no hace falta recorrerlo en Shipping: no provoca accesos fuera de rango.
- Clusters, si los hay:
  - Conteos dentro de `MeshClusterFormat`; rangos de vértices y triángulos consecutivos, sin huecos, que cubren sus secciones.
  - Los rangos de los grupos cubren `Clusters` y los de las hojas cubren `ClusterGroups`, sin huecos; `m_group` es el grupo que contiene al cluster.
  - Los hijos de los nodos internos van seguidos del nodo 1 al último, en orden de anchura, así que no hay ciclos. La profundidad no supera `kMaxNodeDepth`.
  - `ClusterVertices` es menor que los vértices del LOD 0, los tres índices de cada triángulo son menores que los vértices de su cluster y su último byte es cero. `m_submesh` existe en el LOD 0.
  - Esferas y errores finitos y no negativos. `m_isLeaf` es 0 o 1 y los reservados son cero.
  - Las relaciones entre esferas y errores de niveles distintos las comprueba el cooker en sus tests, no el lector: si fallan, la imagen es incorrecta, pero no hay accesos fuera de rango.

## Extensiones previstas

Cada ticket define sus secciones; aquí solo se comprueba que caben sin cambiar la versión.

| Ticket | Cómo encaja |
|---|---|
| 16.x Skinning | Stream nuevo por LOD con huesos y pesos, más una sección con el esqueleto. Sin él, la malla se ve en reposo |
| 16.5 Morph targets | Deltas dispersos en secciones nuevas por LOD |
| 10.1 BLAS | Nada nuevo: usa `Positions` e `Indices` |
| 20.6 Streaming | Cada LOD se lee por los offsets de la tabla |
