# Phosphor Icons

`phosphor-icons-atlas.png` is a rasterized icon atlas derived from the
[Phosphor Icons](https://phosphoricons.com/) regular-weight font.

- Icon library: [Phosphor Icons](https://github.com/phosphor-icons/core)
- Font source: `Phosphor.ttf` from
  [egui-phosphor 0.14.0](https://github.com/amPerl/egui-phosphor), the same
  icon family used by the reference wgpu/Rust editor.
- Original icons: Phosphor Icons
- License: MIT, https://github.com/phosphor-icons/core/blob/main/LICENSE
- Changes: the regular-weight glyphs used by the editor were rasterized into a
  fixed 512 x 448 atlas with 8 columns, 7 rows and 64 x 64 cells.

`Resources/Icons/generate_phosphor_atlas.py` documents the exact glyph set and
cell order. `Phosphor.ttf` is kept beside the atlas so the source artwork can be
regenerated and audited.

## MIT License

Copyright (c) 2020 Phosphor Icons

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

## egui-phosphor

The bundled `Phosphor.ttf` is distributed by the egui-phosphor project, which
is licensed under MIT OR Apache-2.0:

Copyright (c) 2023 Romet Tagobert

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
