# Formato `.rmat`

Magic `RMAT`, versión 1. Contenedor, versionado y validación común: [README.md](README.md).

Un material nombra un shader registrado y da valores a sus parámetros y texturas, también por nombre. No contiene el layout de constantes del shader: el renderer lo resuelve al cargar, así que cambiar el shader no obliga a recocinar materiales.

Un `.rmat` es un **master** o una **instancia**. Sale de un modelo (glTF u OBJ, siempre un master de `Core_PBR` con todos sus parámetros) o de un archivo [`.rmaterial` o `.rmatinst`](rmaterial.md), escrito a mano o creado al [importar un modelo](rimport.md).

## Secciones

Todas con `m_index` 0 y `kFlagRequired`.

| Sección | Tipo | Elemento | Stride | Obligatoria |
|---|---|---|---|---|
| `Info` | 1 | `MaterialInfo`, uno solo | 20 | Sí |
| `Parameters` | 2 | `MaterialParameter` | 28 | Si hay parámetros |
| `Textures` | 3 | `MaterialTexture` | 24 | Si hay texturas |
| `Strings` | 4 | bytes | 1 | Sí (nombre del shader) |
| `Parent` | 5 | `AssetId`, uno solo | 8 | Solo en una instancia |
| `Options` | 6 | `MaterialOption` | 12 | Solo en un master que fije opciones estáticas |

Parámetros, texturas y opciones van ordenados por nombre, en orden de bytes y sin repetidos.

- Falta un nombre que el shader tiene: se usa el valor por defecto del shader.
- Sobra un nombre o el tipo no coincide: se ignora con un aviso. No es corrupción.
- Una opción que el shader tiene y el archivo no, toma su valor por defecto; una que sobra o fuera de rango se ignora con un aviso.

## Instancias

Un archivo con `Parent` es una instancia:

- `Parent` es el id de su master, un `.rmat` sin `Parent`, y nunca el propio. Si en origen hay una cadena de instancias, el cooker la aplana: junta las sustituciones (gana la más cercana a la instancia) y apunta al master.
- `Parameters` y `Textures` son solo las sustituciones. Lo que no está se toma del master, no del valor por defecto del shader.
- El shader, el modo de transparencia y los flags de `Info` son copia de los del master. `m_alphaCutoff` es el de la instancia.
- No tiene `Options`.
- El master es una dependencia directa en el manifiesto, como sus propias texturas. Las texturas del master son dependencias del master.

Un archivo solo no permite saber si `Parent` es de verdad un master: eso lo comprueba quien carga los dos.

## `Core_PBR`

Los nombres están en `CorePbrMaterial.h`. Significado y valores por defecto de glTF 2.0.

| Parámetro | Tipo | Defecto | Notas |
|---|---|---|---|
| `BaseColorFactor` | Float4 | 1, 1, 1, 1 | RGB lineal y alfa |
| `MetallicFactor` | Float | 1 | |
| `RoughnessFactor` | Float | 1 | Rugosidad perceptual |
| `Reflectance` | Float | 0.5 | Reflectancia de los dieléctricos, como en Filament: F0 = 0.16 · reflectance². glTF no la da |
| `NormalScale` | Float | 1 | Escala X e Y |
| `OcclusionStrength` | Float | 1 | |
| `EmissiveFactor` | Float3 | 0, 0, 0 | cd/m². `emissiveFactor * emissiveStrength` |

| Textura | Espacio | Canales |
|---|---|---|
| `BaseColorTexture` | sRGB | RGB y alfa sin premultiplicar |
| `MetallicRoughnessTexture` | Lineal | G rugosidad, B metal |
| `NormalTexture` | Lineal | RG son X e Y, con +Y arriba; Z se reconstruye |
| `OcclusionTexture` | Lineal | R |
| `EmissiveTexture` | sRGB, o lineal si es HDR | RGB |

`MetallicRoughnessTexture` y `OcclusionTexture` pueden ser el mismo asset. El espacio de color lo decide el formato del `.dds`, no el material: si una imagen se usa como color y como dato, el cooker genera dos texturas.

## Validación propia

- `Info` tiene un elemento, nombre de shader no vacío, `m_blendMode` conocido y sin flags desconocidos (`UnsupportedFeature` en ambos casos).
- `m_alphaCutoff` finito y no negativo.
- Tipos de parámetro conocidos (`UnsupportedFeature`), valores finitos y cero en los componentes sobrantes.
- Nombres no vacíos y en orden estricto.
- `Parent`, si está, tiene un solo id distinto de cero, y entonces no hay `Options` (`Corrupt`).
- Textura con id distinto de cero, enums conocidos y `m_texCoordSet` 0 o 1.

## Extensiones previstas

La jerarquía de materiales está en [materials.md](../architecture/materials.md). Los números de sección están reservados; el lector actual rechaza estos archivos (`UnsupportedFeature`) hasta que cada ticket los añada.

**Material Graph (Ticket 8.3b1).** El `.rmat` de un [`.rmatgraph`](rmatgraph.md) lleva dentro su shader. Las cuatro secciones son requeridas, y están todas o ninguna, salvo `ProgramTextures`, que falta si no hay texturas:

| Sección | Tipo | Elemento | Stride |
|---|---|---|---|
| `Program` | 7 | `MaterialProgramInfo`, uno solo | 40 |
| `ProgramTextures` | 8 | `MaterialProgramTexture`, las declaradas, por nombre | 28 |
| `ProgramEntries` | 9 | `MaterialProgramEntry`, por punto de entrada | 24 |
| `ProgramCode` | 10 | SPIR-V, palabras de 32 bits | 4 |

- `MaterialInfo::m_shader` es la ruta de asset del propio archivo. Sus instancias copian ese nombre y no llevan programa.
- `Parameters` tiene todos los parámetros del shader; sus valores son los valores por defecto.
- No hay `Parent` ni `Options`.
- `m_codeHash` coincide con el código. `m_interfaceVersion` distinta de `kInterfaceVersion`: `UnsupportedVersion`, hay que recocinar.
- El SPIR-V va dentro, y no en un archivo aparte, para que el material y su código cambien a la vez: recarga, borradores, dependencias y exportación funcionan como en cualquier material.
- El punto de entrada `Forward` está si la base tiene `m_canBlend`, sea cual sea el modo del material.

Valores nuevos de enums: `MaterialBlendMode::Dithered = 3` (Ticket 8.4), y los tipos de parámetro nuevos en `MaterialParameterType`.
