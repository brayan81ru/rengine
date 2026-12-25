# Formatos de assets

Salida del AssetCooker y entrada del runtime. Los layouts exactos están en `Source/RealityCore/Public/RealityCore/Formats/`; aquí se explican las reglas que un struct no puede expresar.

| Archivo | Contenido | Documento |
|---|---|---|
| `.rmesh` | Malla con LODs | [rmesh.md](rmesh.md) |
| `.rmat` | Material | [rmat.md](rmat.md) |
| `.rmaterial`, `.rmatinst` | Fuentes de texto de un material, no son salida del cooker | [rmaterial.md](rmaterial.md) |
| `.rmatgraph` | Fuente de texto de un material hecho con nodos, no es salida del cooker (Ticket 8.3a) | [rmatgraph.md](rmatgraph.md) |
| `.rimport` | Retirado: los huecos están ahora en el `.rmeta` del modelo | [rimport.md](rimport.md) |
| `.rmeta`, `Assets.rcook` | Identidad y ajustes de cocinado de cada fuente y del proyecto; nunca se despliegan | [rmeta.md](rmeta.md) |
| `.dds` | Textura | [dds.md](dds.md) |
| `.rfont` | Fuente MSDF | [rfont.md](rfont.md) |
| `.rscene`, `.rprefab` | Escena y prefab | [rscene.md](rscene.md) |
| `Assets.rmanifest` | Lista de todos los assets cocinados | Este |
| `Pipelines.rpipelines` | Programas de material del juego, fuera del manifiesto | [rpipelines.md](rpipelines.md) |

## Contenedor

`.rmesh`, `.rmat`, `.rfont`, `.rscene`, `.rprefab`, `.rpipelines` y el manifiesto comparten estructura. DDS es un formato estándar y no la usa.

```
0     AssetFileHeader                 32 bytes
32    AssetSectionRecord[N]           40 bytes cada uno
...   secciones                       cada una en un múltiplo de 16
```

- Little-endian, sin punteros. Los offsets se cuentan desde el inicio del archivo.
- La tabla está ordenada por `(m_type, m_index)`, sin pares repetidos.
- Las secciones siguen el orden de la tabla. Solo las separa el relleno de alineación, y el archivo acaba con el último byte de la última.
- Una sección es un array de elementos de tamaño `m_stride`. Si el array está vacío, la sección no existe.
- Relleno y campos reservados: siempre cero.
- Cada sección tiene su hash (FNV-1a de 64 bits) y la cabecera tiene el de la tabla, así que se puede leer y comprobar un solo LOD. El hash detecta corrupción accidental, no manipulación: de eso se ocupa el `.pak` (Ticket 20.1).

### Versionado

El runtime solo acepta la versión actual de cada formato. No hay conversión: los assets se vuelven a cocinar desde sus fuentes. `.rscene` y `.rprefab` no tienen otra fuente: sus cambios de contenido los absorbe la reflexión ([rscene.md](rscene.md)).

| Cambio | Qué se hace |
|---|---|
| Datos nuevos que un lector antiguo puede ignorar | Tipo de sección nuevo. La versión no cambia |
| Datos nuevos sin los que el asset se vería o funcionaría mal | Tipo de sección nuevo con `kFlagRequired`. La versión no cambia |
| Valor nuevo de un enum o flag nuevo | Se añade al final. Los lectores antiguos rechazan el archivo |
| Otro layout u otro significado en una sección existente | Sube la versión del formato |

Los números de sección y de enum no se reutilizan nunca.

## Identificador de asset

`AssetId` es el FNV-1a de 64 bits de la **ruta lógica**: la del archivo cocinado, relativa a la raíz de assets y con extensión, por ejemplo `Characters/Hero.rmesh`.

Una ruta lógica válida:

- usa solo ASCII imprimible (0x20 a 0x7E), sin `\ : * ? " < > |`;
- separa con `/`, sin barra inicial, final ni doble;
- no tiene componentes `.` ni `..`, ni componentes que acaben en punto o espacio;
- no tiene componentes con un nombre reservado de Windows: `CON`, `PRN`, `AUX`, `NUL`, `COM1` a `COM9` y `LPT1` a `LPT9`, en mayúsculas o minúsculas, solos o seguidos de una extensión (`aux.dds`, `NUL.tar.gz`, `con .dds`). Windows abriría un dispositivo en lugar del archivo ([referencia](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file)). Se rechazan en todas las plataformas;
- distingue mayúsculas de minúsculas, pero dos rutas del mismo manifiesto no pueden diferir solo en eso, porque Windows y macOS no las distinguen en disco.

ASCII evita que el mismo nombre dé dos ids según cómo normalice Unicode cada sistema. El cooker falla con un mensaje claro si una ruta no es válida, si dos rutas tienen el mismo id o si un id es cero. El cooker y el runtime comparten la comprobación (`AssetPath`).

Si un archivo fuente produce varios assets, los secundarios van en una carpeta con su nombre: `Characters/Hero.glb` da `Characters/Hero.rmesh` y `Characters/Hero/Body.rmat`. Un modelo importado ([rmeta.md](rmeta.md)) no los genera: sus materiales y texturas son fuentes propias en `Characters/Hero/Materials/` y `Characters/Hero/Textures/`, con la identidad que tenían dentro del modelo (`Characters/Hero/Body`).

### Nombres de las texturas

| Origen | Ruta sin sufijo |
|---|---|
| Archivo de imagen | La suya: `Props/Wood.png` da `Props/Wood.dds`, también si solo la usa un modelo de otra carpeta |
| Imagen dentro de un `.glb` | La carpeta del modelo: `Characters/Hero.glb` da `Characters/Hero/Skin.dds` |

El nombre de una imagen embebida es el que tiene en el modelo, sin extensión de imagen, o `Texture<n>` si no tiene. Como en los materiales, los caracteres no válidos pasan a `_`, un nombre reservado lleva `_` delante y uno repetido, un número (`Skin_2`). Solo se cocinan las que usa algún material, y no se comparten entre modelos.

Una imagen da una textura por cada forma de usarla, porque cambian el formato y el filtrado de los mips. La primera de esta lista que se use se queda con el nombre sin sufijo y las demás lo llevan:

| Uso | Sufijo si no es la primera |
|---|---|
| Color (sRGB, o lineal si la imagen es HDR) | Nunca lo lleva |
| Datos lineales: metal, rugosidad, oclusión | `_linear` |
| Normales | `_normal` |

Así, `Wood.png` usada solo como normales da `Wood.dds`; usada además como color, `Wood.dds` es el color y las normales pasan a `Wood_normal.dds`. Consecuencias:

- El nombre no dice el uso de la textura. El espacio de color está en el formato del `.dds`.
- Un uso nuevo puede cambiar el significado de una ruta. Los `.rmat` se cocinan a la vez y siempre quedan bien; quien nombre una textura desde otro sitio debe comprobarlo.
- Si ya existe una imagen `Wood_linear.png`, su textura choca con la generada y el cooker falla: hay que renombrarla.

Un archivo de imagen que no usa ningún material también se cocina, sin sufijo: como datos lineales si es gris y no es HDR, y si no como color.

## Manifiesto

`Assets.rmanifest` está en la raíz de los assets cocinados.

| Sección | Tipo | Elementos |
|---|---|---|
| `Entries` | 1 | `ManifestEntry`, por id estrictamente creciente (búsqueda binaria) |
| `Dependencies` | 2 | `AssetId` |
| `Strings` | 3 | Rutas |

- Las dependencias son solo las directas: malla a materiales, material a texturas e instancia de material a su master y a sus texturas.
- `m_contentHash` cubre el archivo entero y es la única comprobación de integridad de un `.dds`.
- No guarda fechas, rutas absolutas ni datos de las fuentes. La caché del cooker (Ticket E.26d) y el índice del editor son otros archivos, fuera de los assets cocinados.
- Un `m_type` desconocido es válido: ese asset no se puede cargar, pero el resto sí.

## Salida determinista

Cocinar el mismo contenido da los mismos bytes en cada ejecución y en cada plataforma. El escritor:

1. Rellena los structs desde sus valores por defecto y escribe ceros en relleno y reservados.
2. Ordena todo lo que el formato pide ordenado. No depende del orden del sistema de archivos, de tablas hash ni de los hilos.
3. Guarda cada texto una sola vez, en orden de bytes y sin huecos.
4. Escribe `-0.0` como `+0.0`, y nunca NaN ni infinito.
5. No depende de la contracción a FMA ni de funciones matemáticas de la plataforma cuyo redondeo varíe (`sin`, `pow`). GCC contrae por defecto donde hay FMA, y ARM64 siempre la tiene: el cooker y sus dependencias se compilan con `-ffp-contract=off`.

## Validación

Todo archivo es dato no confiable. El lector comprueba, en este orden, y no reserva memoria según un tamaño leído hasta haberlo validado:

1. Hay al menos 32 bytes y el magic es el esperado (`WrongFormat`).
2. La versión es la actual (`UnsupportedVersion`). `m_headerSize` es 32 y `m_fileSize` es el tamaño real.
3. `m_sectionCount` no es cero y la tabla cabe en el archivo. Su hash coincide.
4. Por cada sección: orden estricto, flags conocidos (`UnsupportedFeature`), stride distinto de cero, tamaño distinto de cero y múltiplo del stride, y offset exactamente en la siguiente posición alineada. La última acaba en `m_fileSize`.
5. Una sección desconocida se salta, salvo que tenga `kFlagRequired` (`UnsupportedFeature`). Una conocida tiene el stride de su tipo.
6. El hash de cada sección que se va a usar.
7. Las reglas propias del formato: secciones obligatorias, enums en rango, índices y rangos dentro de sus arrays, floats finitos, textos en UTF-8 dentro de `Strings`.

Salvo donde se indica otra cosa, el resultado es `Corrupt`. Las sumas y productos se hacen en 64 bits comprobando el desbordamiento (`offset > total || size > total - offset`). La memoria leída puede no estar alineada: los structs se copian con `memcpy` o se carga el archivo en un buffer alineado a 16.

Las rutas del manifiesto se validan con las reglas de la ruta lógica antes de abrir nada: es lo que impide salir de la raíz de assets. Además, `m_id` debe ser el hash de la ruta.
