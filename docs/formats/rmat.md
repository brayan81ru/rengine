# Formato `.rmat`

Magic `RMAT`, versión 1. Contenedor, versionado y validación común: [README.md](README.md).

Un material nombra un shader registrado y da valores a sus parámetros y texturas, también por nombre. No contiene el layout de constantes del shader: el renderer lo resuelve al cargar, así que cambiar el shader no obliga a recocinar materiales.

## Secciones

Todas con `m_index` 0 y `kFlagRequired`.

| Sección | Tipo | Elemento | Stride | Obligatoria |
|---|---|---|---|---|
| `Info` | 1 | `MaterialInfo`, uno solo | 20 | Sí |
| `Parameters` | 2 | `MaterialParameter` | 28 | Si hay parámetros |
| `Textures` | 3 | `MaterialTexture` | 24 | Si hay texturas |
| `Strings` | 4 | bytes | 1 | Sí (nombre del shader) |

Parámetros y texturas van ordenados por nombre, en orden de bytes y sin repetidos.

- Falta un nombre que el shader tiene: se usa el valor por defecto del shader.
- Sobra un nombre o el tipo no coincide: se ignora con un aviso. No es corrupción.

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
- Textura con id distinto de cero, enums conocidos y `m_texCoordSet` 0 o 1.

## Extensiones previstas

La jerarquía de materiales está en [materials.md](../architecture/materials.md). Los números de sección están reservados; el lector actual rechaza estos archivos (`UnsupportedFeature`) hasta que cada ticket los añada.

| Ticket | Sección | Tipo | Elemento | Cómo encaja |
|---|---|---|---|---|
| 8.2 Material Instance | `Parent` | 5 | `AssetId`, uno solo, stride 8 | Requerida. El material es una instancia: `Parameters` y `Textures` son sustituciones |
| 8.2 Opciones estáticas | `Options` | 6 | `MaterialOption`, stride 12 | Requerida. Ordenadas por nombre. No puede estar junto a `Parent` |
| 8.3 Material Graph | `Program` y sus texturas | 7 y 8 | Se fijan en 8.3 | Requeridas. Describen el shader generado: base, ruta del SPIR-V y texturas declaradas. `Parameters` tiene entonces todos los parámetros, con sus valores por defecto |

Reglas de `Parent`:

- Apunta siempre a un master, un `.rmat` sin `Parent`, y nunca a sí mismo. Si en origen hay una cadena de instancias, el cooker la aplana: junta las sustituciones y apunta al master.
- El shader, el modo de transparencia y los flags de `Info` son copia de los del master. `m_alphaCutoff` es propio de la instancia.
- El master es una dependencia directa en el manifiesto.

Valores nuevos de enums: `MaterialBlendMode::Dithered = 3` (Ticket 8.4), y los tipos de parámetro nuevos en `MaterialParameterType`.
