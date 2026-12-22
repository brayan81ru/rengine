# `.rfont`: fuentes MSDF

Los glifos de una fuente para cualquier tamaño: sus métricas y el lugar de cada uno en un atlas de campos de distancia con signo multicanal (Chlumsky et al., "Improved Corners with Multi-Channel Signed Distance Fields", CGF 37(1), 2018). Usa el contenedor y las reglas de [README.md](README.md). Los layouts están en `Formats/Font*.h` y el lector es `FontView`.

Magic `RFNT`, versión 1, `AssetType::Font`.

## Archivos que produce una fuente

| Fuente | Salida |
|---|---|
| `Fonts/Mono.ttf` (u `.otf`) | `Fonts/Mono.rfont` y `Fonts/Mono/Atlas.dds` |

El atlas es un `.dds` 2D `R8G8B8A8Unorm` (lineal), con un solo mip, sin compresión por bloques (rompe los bordes) y con alfa 1. No le afectan las CVars de texturas. En el manifiesto es una textura y la única dependencia del `.rfont`.

## Secciones

Todas con índice 0 y `kFlagRequired`.

| Sección | Tipo | Elementos |
|---|---|---|
| `Info` | 1 | Un `FontInfo` |
| `Glyphs` | 2 | `FontGlyph`, por código Unicode estrictamente creciente. Al menos uno |
| `Kerning` | 3 | `FontKerning`, por `(m_left, m_right)` estrictamente creciente. No existe si no hay pares |

## Unidades

- **em:** el tamaño de la fuente. Un texto de 20 px multiplica por 20. Las posiciones son relativas a la pluma, sobre la línea base, con +Y hacia arriba.
- **Texels:** del atlas, desde su esquina superior izquierda, con +Y hacia abajo.
- **Distancia:** la mediana de RGB. Vale 0,5 en el borde y más dentro. Entre 0 y 1 hay `m_distanceRange` texels; en pantalla son `m_distanceRange * tamaño / m_emSize` píxeles, y por debajo de 1 no queda margen para el antialiasing.

Los dos rectángulos de un glifo (`plane` en em, `atlas` en texels) tienen las mismas proporciones e incluyen medio rango de margen alrededor del dibujo. Entre glifos del atlas queda al menos un texel a cero.

## Reglas que comprueba el lector

- `Info`: exactamente uno; `m_atlas` distinto de cero; tamaño del atlas distinto de cero; `m_emSize`, `m_distanceRange`, `m_ascender` y `m_lineHeight` positivos; `m_descender` no positivo; `m_fallbackGlyph` menor que el número de glifos.
- Glifos: código no mayor que 0x10FFFF ni sustituto; avance no negativo; `min <= max`; rectángulo de atlas dentro del atlas. Sin dibujo (algún lado de longitud cero), los ocho valores son cero.
- Kerning: ambos códigos existen en `Glyphs`; avance distinto de cero.
- Todos los floats son finitos.

## Carácter de sustitución

`m_fallbackGlyph` es U+FFFD si la fuente lo tiene; si no, `?`; si no, el primer glifo con dibujo; si ninguno dibuja, el primero.

## Cocinado

| CVar | Por defecto | Rango |
|---|---|---|
| `sys.Cooker.Font.EmSize` | 48 | 16 a 256 texels por em |
| `sys.Cooker.Font.DistanceRange` | 8 | 2 a 32 texels |
| `sys.Cooker.Font.MaxAtlasDimension` | 4096 | 64 a 16384 |
| `sys.Cooker.Font.Characters` | ASCII, Latin-1, guiones, comillas, viñeta, puntos suspensivos, euro y U+FFFD | Códigos en hexadecimal y rangos: `20-7E,A0-FF,2026` |

Un valor numérico fuera de rango de `EmSize` o `DistanceRange` se sustituye por el defecto; el de `MaxAtlasDimension` se recorta. Una lista de caracteres mal escrita es un error.

- Métricas, contornos y kerning con stb_truetype; campos con el núcleo de msdfgen. Las métricas verticales son las de `hhea` y `m_lineHeight = ascender - descender + lineGap`.
- Los caracteres pedidos que la fuente no tiene se omiten sin aviso. Más de 8192 presentes es un error.
- El atlas es la potencia de dos más pequeña en la que caben, con ancho igual o doble que el alto.
- Los contornos se orientan todos a la vez, así que los solapados forman una unión. Una fuente con contornos de orientación incoherente entre sí se verá mal.
- El valor de cada canal se redondea a 1/65536 antes de pasar a 8 bits: msdfgen usa funciones de la `libm` para las curvas y así la salida es la misma en todas las plataformas.

Limitaciones:

- No admite colecciones (`.ttc`).
- Kerning: el que entiende stb_truetype (tabla `kern` formato 0 y ajustes de pares de GPOS que solo cambian el avance). Sin ligaduras ni composición de texto complejo.
- **Las fuentes son entradas de confianza.** stb_truetype no comprueba los offsets internos: el cooker verifica que las tablas y sus referencias principales están dentro del archivo, lo que detecta archivos dañados, no maliciosos. Las fuentes nunca llegan al runtime.
