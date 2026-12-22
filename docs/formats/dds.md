# Texturas `.dds`

DDS estándar, legible por herramientas externas. Referencia: [guía de Microsoft](https://learn.microsoft.com/en-us/windows/win32/direct3ddds/dx-graphics-dds-pguide).

El motor acepta un subconjunto: siempre con la extensión `DX10` (`DdsHeaderDxt10`) y con un formato de `DxgiFormat`. Así hay una sola forma de expresar cada textura y sRGB siempre es explícito. El cooker convierte las demás variantes.

```
0     DdsFileHeader   148 bytes: magic, DDS_HEADER y DDS_HEADER_DXT10
148   texels          sin relleno, hasta el final del archivo
```

Orden de los texels: elemento del array, cara (+X, -X, +Y, -Y, +Z, -Z), mip de mayor a menor, corte de profundidad, fila de arriba abajo.

## Tamaño de un mip

Dimensiones del mip `i`: `max(1, d >> i)` en cada eje; en 3D también la profundidad.

- BC: `max(1, (w + 3) / 4) * max(1, (h + 3) / 4) * bloque`, con bloque de 8 bytes en BC1 y BC4 y de 16 en el resto.
- Sin comprimir: `w * h * bytesPorTexel`.

En 3D se multiplica por la profundidad del mip.

## Valores que escribe el cooker

Los campos que no aparecen llevan el valor por defecto del struct.

| Campo | Valor |
|---|---|
| `m_flags` | `Caps`, `Height`, `Width`, `PixelFormat`; `LinearSize` si es BC, si no `Pitch`; `MipCount` si hay más de un mip; `Depth` si es 3D |
| `m_pitchOrLinearSize` | BC: tamaño del mip 0 (de un corte, si es 3D). Sin comprimir: bytes por fila |
| `m_depth` | Profundidad si es 3D, si no 0 |
| `m_mipCount` | Número de mips, al menos 1 |
| `m_caps` | `Texture`; `Complex` si hay más de una superficie; `MipMap` si hay más de un mip |
| `m_caps2` | `CubeAllFaces` si es cubo, `Volume` si es 3D, si no 0 |
| `m_miscFlag` | `TextureCube` si es cubo |
| `m_arraySize` | Elementos; en cubos, número de cubos; en 3D, 1 |
| `m_miscFlags2` | `Straight` si el alfa es transparencia, `Opaque` si no hay alfa, `Custom` si es otro dato |

## Formatos recomendados

| Uso | Formato |
|---|---|
| Color base, emisivo | `Bc7UnormSrgb` |
| Normales | `Bc5Unorm`: X e Y en [0, 1], +Y arriba |
| Metal y rugosidad | `Bc7Unorm` |
| Un solo canal | `Bc4Unorm` |
| HDR | `Bc6hUf16` |
| LUT 3D | `R16G16B16A16Float` |

Los mips se filtran en espacio lineal. Las normales se renormalizan en cada mip.

## Validación

Un `.dds` no tiene versión ni hash; la integridad la da `ManifestEntry::m_contentHash`. El lector comprueba:

1. Hay al menos 148 bytes; magic `DDS `, tamaños 124 y 32, `FourCC` activo con valor `DX10` (`WrongFormat`).
2. El formato está en `DxgiFormat` y no es `Unknown`; la dimensión es 2D o 3D (`UnsupportedFeature`).
3. Ancho y alto entre 1 y el límite. En 3D, profundidad entre 1 y su límite, un solo elemento y sin flag de cubo.
4. `m_arraySize` al menos 1, y capas totales (por 6 en cubos, en 64 bits) dentro de `kMaxArrayLayers`. En cubos, ancho igual a alto.
5. `m_mipCount` entre 1 y `floor(log2(dimensión mayor)) + 1`.
6. La suma de todos los mips y capas, calculada en 64 bits, es exactamente el tamaño del archivo menos 148.

No se comprueban `m_flags`, `m_caps` ni `m_pitchOrLinearSize`: Microsoft avisa de que muchos escritores los rellenan mal. El tamaño se calcula siempre. Los límites del dispositivo y su soporte de BC se comprueban al crear la textura, no al leer el archivo.
