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

| Ticket | Cómo encaja |
|---|---|
| 8.2 Material Instance | Sección requerida nueva con el material padre; `Parameters` y `Textures` pasan a ser sustituciones |
| 8.2 Permutaciones | Sección nueva con las opciones estáticas |
| 8.3 Material Graph | El shader generado se registra con su nombre y se referencia igual |
| 8.4 Alpha-to-Coverage | Valor nuevo de `MaterialBlendMode` |
| Tipos de parámetro nuevos | Valor nuevo de `MaterialParameterType` |
