# Avisos de software de terceros

Registro del código y las librerías de terceros que usa Reality Engine. Se actualiza con cada dependencia nueva.

## Código incluido en el repositorio

| Componente | Versión fijada | Licencia | Origen | Ubicación |
|---|---|---|---|---|
| NVRHI | commit `648f745142a929a1a61c91799a3be1f6969bbcf8` | MIT | https://github.com/NVIDIA-RTX/NVRHI | `third_party/nvrhi` (submódulo) |
| Triplets de vcpkg `x64-linux` y `arm64-osx` (con `-ffp-contract=off` para el cooker) | `microsoft/vcpkg` en la baseline | MIT | https://github.com/microsoft/vcpkg/tree/master/triplets | `third_party/vcpkg-triplets` |
| Port de vcpkg para kubazip | 0.3.16, `microsoft/vcpkg` en `0cd8f102740ded67d1f23db399054666f3b95c90` | MIT | https://github.com/microsoft/vcpkg/tree/master/ports/kubazip | `third_party/vcpkg-ports/kubazip` |

El overlay de kubazip existe porque, con la baseline fijada, los archivos descargados de kubazip 0.3.7 y 0.3.6 no
coinciden con el SHA512 de sus ports. Se puede retirar cuando la baseline avance a una versión que incluya 0.3.16 o posterior.

## Assets incluidos en el repositorio

| Componente | Versión fijada | Licencia | Origen | Ubicación |
|---|---|---|---|---|
| Droid Sans Mono (`DroidSansMono.ttf`, sin modificar; datos digitalizados © 2007 Google Corporation) | blob git `b7bf5b4aa8ad5a8c8036653734d83006c6a376ee` (108128 bytes) | Apache-2.0, texto y aviso en el `NOTICE` que la acompaña | AOSP `platform/frameworks/base`, `data/fonts` | `Projects/Sandbox/Assets/Fonts` |
| Roboto 2.138 (`Roboto-Regular.ttf`, `Roboto-Medium.ttf`, `Roboto-Bold.ttf`, sin modificar; Copyright 2011 Google Inc.) | blobs git `54a284dca14ec4ba84bbb59d0ae11de02af844a0`, `307e1ba88168fa10c20601f1edfc4f49935e3829` y `9f9f52046bfef439ac38f79db65eb0c392df2729` | Apache-2.0, texto en el `LICENSE` que las acompaña | https://github.com/googlefonts/roboto | `Source/RealityEditorUI/Resources/Fonts` |
| Phosphor Icons (`Phosphor.ttf` 2.1, peso regular, sin modificar; Copyright (c) 2020 Phosphor Icons; de Tobias Fried y Helena Zhang) | blob git `7c1b8a7ad06519d3e61ddb1ef128dfce7df3b9d9`, el de egui-phosphor 0.14.0 según el proyecto de origen | MIT, texto en el `PHOSPHOR_ICONS_LICENSE.md` que la acompaña | https://github.com/phosphor-icons/core, vía https://github.com/amPerl/egui-phosphor (MIT OR Apache-2.0, Copyright (c) 2023 Romet Tagobert) | `Source/RealityEditorUI/Resources/Icons` |

Sandbox usa Droid Sans Mono cocinada (`.rfont` y atlas): toda distribución binaria que la incluya debe acompañarla de ese `NOTICE`.

El editor incrusta Roboto y Phosphor en su ejecutable: toda distribución binaria del editor debe acompañarlas de su
`LICENSE` y de `PHOSPHOR_ICONS_LICENSE.md`.

## Código adaptado

| Origen | Licencia | Qué se adapta | Ubicación |
|---|---|---|---|
| meshoptimizer 1.1, `demo/clusterlod.h` (Copyright (c) 2016-2026 Arseny Kapoulkine) | MIT, texto en `share/meshoptimizer/copyright` (ver abajo) | Algoritmo de la jerarquía de clusters: agrupar, bloquear bordes, simplificar y volver a dividir; reimplementado | `Tools/AssetCooker/Private/Meshlet` |
| Google Filament, `filament/src/Exposure.cpp` (Copyright (C) 2015 The Android Open Source Project) | Apache-2.0 | EV100, exposición, luminancia e iluminancia | `Source/RealityCore/Private/Math/Exposure.cpp` |
| Google Filament, `filament/src/details/Camera.cpp` y `LightManager` (mismo aviso) | Apache-2.0 | Límites de exposición, proyección por lente y valores de la luz direccional | `Source/RealityEngine/Private/Camera/CameraOptics.cpp`, `Source/RealityEngine/Public/RealityEngine/Light` |
| Google Filament v1.82.0, `shaders/src/surface_brdf.fs`, `surface_material.fs`, `surface_shading_lit.fs`, `surface_shading_model_standard.fs` y `surface_light_directional.fs` (Copyright (C) The Android Open Source Project) | Apache-2.0 | BRDF del modelo estándar, compensación de energía y Sol como luz de área | `Shaders/Core_PBR/Brdf.hlsli`, `Shaders/Lighting/Lighting.hlsli` |
| Google Filament v1.82.0, `shaders/src/surface_light_punctual.fs` (Copyright (C) The Android Open Source Project) | Apache-2.0 | Atenuación por distancia y por ángulo de las luces puntuales y focales | `Shaders/Lighting/PunctualLight.hlsli` |
| Google Filament v1.82.0, `filament/src/components/LightManager.cpp` y `filament/src/Color.cpp` (`Color::cct`) (Copyright (C) The Android Open Source Project) | Apache-2.0 | Unidades y cono de las luces puntuales y focales; color de una temperatura | `Source/RealityEngine/Private/Light`, `Source/RealityCore/Private/Math/ColorTemperature.cpp` |
| Google Filament v1.82.0, `libs/ibl/src/CubemapIBL.cpp` (Copyright (C) 2015 The Android Open Source Project) | Apache-2.0 | Integral de la tabla DFG con dispersión múltiple; muestreo por importancia de GGX y prefiltrado especular del entorno | `Shaders/Environment/DfgLut.hlsl`, `Shaders/Environment/ImportanceSampling.hlsli`, `Shaders/Environment/Prefilter.hlsl` |
| Google Filament v1.82.0, `libs/ibl/src/CubemapSH.cpp` (Copyright (C) 2015 The Android Open Source Project) | Apache-2.0 | Irradiancia en armónicos esféricos de 3 bandas, sin ventana | `Shaders/Environment/Prefilter.hlsl` |
| Google Filament v1.82.0, `shaders/src/surface_light_indirect.fs` y `surface_ambient_occlusion.fs` (Copyright (C) The Android Open Source Project) | Apache-2.0 | Luz del entorno: evaluación de la irradiancia, mip por rugosidad, dirección dominante y oclusión especular | `Shaders/Environment/Environment.hlsli` |
| Google Filament v1.82.0, `filament/src/ToneMapper.cpp` (Copyright (C) 2021 The Android Open Source Project), solo `PBRNeutralToneMapper` | Apache-2.0 | Tone mapping PBR Neutral | `Shaders/Tonemap/Tonemap.hlsl` |
| Los anteriores de `shaders/`, `libs/ibl` y `ToneMapper.cpp` | Apache-2.0 | Transcripción a C++ para comparar, solo en los tests | `Tests/RealityRenderer/FilamentReference.cpp` |

Texto de la licencia Apache 2.0: http://www.apache.org/licenses/LICENSE-2.0. Los cambios respecto al original son los de una
reimplementación en el estilo del motor.

## Dependencias resueltas por vcpkg

Baseline: `00d899c410b31467733472fc3a83a25729046b13`. El texto completo de cada licencia queda en
`build/<preset>/vcpkg_installed/<triplet>/share/<port>/copyright` y debe acompañar a cualquier distribución binaria.

| Port | Versión | Licencia | Usado por |
|---|---|---|---|
| entt | 3.16.0 | MIT | runtime (RealityEngine) |
| glfw3 | 3.4#1 | Zlib | runtime (RealityRHI); sin la feature `wayland` |
| glm | 1.0.3 | MIT | runtime (RealityCore) |
| imgui | 1.92.8, con la feature `docking-experimental` (tag `v1.92.8-docking`) y sin backends; incluye stb_truetype, stb_rect_pack y stb_textedit (MIT OR dominio público, se usan bajo MIT) y las fuentes ProggyClean y ProggyForever (MIT): avisos abajo | MIT | runtime (RealityEngine) y editor (RealityEditorUI) |
| spirv-reflect | 1.4.350.0 | Apache-2.0 (incluye `spirv.h` de SPIRV-Headers, con licencia Khronos de tipo MIT) | runtime (RealityRenderCore) |
| vulkan-headers | 1.4.350.0 | Apache-2.0 OR MIT | runtime (NVRHI) |
| assimp | 6.0.4#2 | BSD-3-Clause | solo AssetCooker |
| meshoptimizer | 1.1.1 | MIT | solo AssetCooker |
| mikktspace | 2020-10-06#3 | Licencia permisiva de tipo Zlib (cabecera de `mikktspace.h`, © 2011 Morten S. Mikkelsen) | solo AssetCooker |
| msdfgen | 1.13 (port `1.13+new-skia-api`, sin features: solo el núcleo) | MIT (© Viktor Chlumsky) | solo AssetCooker |
| jhasse-poly2tri | 2023-12-27#2 | BSD-3-Clause | solo AssetCooker (vía assimp) |
| kubazip | 0.3.16 (overlay) | MIT | solo AssetCooker (vía assimp) |
| minizip | 1.3.1#1 | Zlib | solo AssetCooker (vía assimp) |
| polyclipping | 6.4.2#13 | BSL-1.0 | solo AssetCooker (vía assimp) |
| pugixml | 1.15#1 | MIT | solo AssetCooker (vía assimp) |
| rapidjson | 2025-02-26 | MIT | solo AssetCooker (directo y vía assimp) |
| stb | 2024-07-29#1 | MIT OR CC-PDDC (se usa bajo MIT) | solo AssetCooker (directo: `stb_image` para PNG y JPEG, `stb_truetype` para fuentes, `stb_image_write` en sus tests; y vía assimp) |
| openexr | 3.4.12 | BSD-3-Clause | solo AssetCooker |
| imath | 3.2.2 | BSD-3-Clause | solo AssetCooker (vía openexr) |
| libdeflate | 1.25 | MIT | solo AssetCooker (directo: TIFF Deflate y CRC de PNG; y vía openexr) |
| openjph | 0.27.2#1 | BSD-2-Clause | solo AssetCooker (vía openexr) |
| utfcpp | 4.1.1 | BSL-1.0 | solo AssetCooker (vía assimp) |
| zlib | 1.3.2 | Zlib | solo AssetCooker (vía assimp) |

## Texto de las licencias del código incluido

### NVRHI

```
Copyright (c) 2014-2021, NVIDIA CORPORATION. All rights reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
DEALINGS IN THE SOFTWARE.
```

### microsoft/vcpkg (port de kubazip y triplets)

```
MIT License

Copyright (c) Microsoft Corporation

Permission is hereby granted, free of charge, to any person obtaining a copy of this
software and associated documentation files (the "Software"), to deal in the Software
without restriction, including without limitation the rights to use, copy, modify,
merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to the following
conditions:

The above copyright notice and this permission notice shall be included in all copies
or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE
OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

## Texto de las licencias de las dependencias enlazadas en el runtime

### Dear ImGui

```
The MIT License (MIT)

Copyright (c) 2014-2026 Omar Cornut

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

### stb (dentro de Dear ImGui: imstb_truetype.h, imstb_rectpack.h, imstb_textedit.h)

```
Copyright (c) 2017 Sean Barrett
Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:
The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

### ProggyClean y ProggyForever (fuentes incrustadas en imgui_draw.cpp)

ProggyClean.ttf: Copyright (c) 2004, 2005 Tristan Grimmer.
ProggyForever-Regular-minimal.ttf: Copyright (c) 2026 Disco Hello, Copyright (c) 2019,2023 Tristan Grimmer.

```
MIT License

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Contenido del motor

- `Content/Engine/Sky/DefaultSky.hdr`: cielo por defecto, aportado por el propietario del proyecto (es `TextureDefaultSkybox.hdr` de su motor anterior, `ReallityEngineC++`). No es de un tercero con licencia propia registrada.
