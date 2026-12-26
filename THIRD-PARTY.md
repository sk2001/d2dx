# Third-party components

D2DX itself is released under the GNU General Public License, version 3 or later (see `LICENSE.txt`).
It includes the following components, each under its own license. Their full license texts are gathered in
`THIRD-PARTY-LICENSES.txt`, which is part of each release. The source code matching a release is the tag of
the same name in [sk2001/d2dx](https://github.com/sk2001/d2dx).

| Component | Used for | License | Where |
|---|---|---|---|
| [Dear ImGui](https://github.com/ocornut/imgui) 1.93.1 | In-game settings menu | MIT | `thirdparty/imgui/LICENSE.txt` |
| SGD2FreeRes 3.0.2.0 by Mir Drualga | Built-in resolution mod (embedded in the DLL and loaded by D2DX) | GNU Affero General Public License v3 or later, with additional permissions for use with Diablo II | `thirdparty/sgd2freeres/SGD2FreeRes - LICENSE.md`, `SGD2FreeRes - COPYING`; [source of 3.0.2.0](https://github.com/mir-diablo-ii-tools/SlashGaming-Diablo-II-Free-Resolution/tree/3.0.2.0) |
| [Microsoft Detours](https://github.com/microsoft/Detours) 4.0.1 | Hooking of Windows and game functions | MIT | `thirdparty/detours/` (headers and libraries) |
| [tomlc17](https://github.com/cktan/tomlc17) R261116 | Reading `d2dx.cfg` | MIT | `tomlc17-LICENSE.txt` |
| PocketLzma by Robin Berg Pettersen | Decompressing the embedded resolution mod | BSD 2-Clause | `thirdparty/pocketlzma/pocketlzma-LICENSE.txt` |
| [stb_image_write](https://github.com/nothings/stb) 1.19 by Sean Barrett | Writing screenshots and texture dumps | MIT or public domain (your choice) | end of `thirdparty/stb_image/stb_image_write.h` |
| FNV hash by Glenn Fowler, Phong Vo and Landon Curt Noll | Hashing textures | Public domain | `thirdparty/fnv/license.txt` |
| xBR level 2 algorithm by Hyllian | The xBR scaling filter | MIT | header of `src/d2dx/DisplayXbrScalePS.hlsl` |
| FidelityFX Super Resolution 1.0 and CAS algorithms by AMD | The FSR 1 filter and the sharpness setting | MIT | headers of `DisplayFsrEasuScalePS.hlsl`, `SharpenRcasPS.hlsl`, `SharpenCasPS.hlsl` in `src/d2dx` |
| xBRZ algorithm by Zenju, freescale approach by Hyllian | The xBRZ filter | GNU General Public License v3 | header of `src/d2dx/DisplayXbrzScalePS.hlsl` |
| [ScaleFX](https://github.com/libretro/slang-shaders) by Sp00kyFox | The ScaleFX filter | MIT | headers of `src/d2dx/ScaleFxPass*.hlsl` |
| [Anime4K](https://github.com/bloc97/Anime4K) v3.2 Upscale CNN x2 (S and L) by bloc97 | The Anime4K filters | MIT | headers of `src/d2dx/Anime4k*.hlsl` |
| [ArtCNN](https://github.com/Artoriuz/ArtCNN) C4F16 by João Chrisóstomo | The ArtCNN filter | MIT | headers of `src/d2dx/ArtCnn*.hlsl` |
| NNEDI3 (nns64, win8x4) from [mpv-prescalers](https://github.com/bjin/mpv-prescalers) by bjin | The NNEDI3 filter | LGPL-3.0 | headers of `src/d2dx/Nnedi3*.hlsl` |
| [SMAA](https://github.com/iryoku/smaa) by Jorge Jimenez et al. | The SMAA anti-aliasing | MIT | `thirdparty/smaa/LICENSE.txt` |
| ProggyClean and ProggyForever fonts by Tristan Grimmer and others | The text of the menu | MIT | comments in `thirdparty/imgui/imgui_draw.cpp` |
| FXAA 3.11 by Timothy Lottes (NVIDIA) | The anti-aliasing | Notice of NVIDIA | header of `src/d2dx/FXAA.hlsli` |
| Catmull-Rom filtering by TheRealMJP | The Catmull-Rom filter | MIT | comment in `src/d2dx/DisplayCatmullRomScalePS.hlsl` |
| 3dfx Glide 3 headers | Definitions of the Glide API that D2DX implements | 3dfx Interactive header notice, kept as in the original D2DX project | `thirdparty/glide3/` |

## Notes

- The Glide headers come from the original D2DX project and carry the notice of 3dfx Interactive, Inc.
  in their file headers. They are used only to describe the Glide API that Diablo II calls.
- Diablo II is a trademark of Blizzard Entertainment. This project is not affiliated with or endorsed
  by Blizzard Entertainment.
- D2DX is based on [bolrog/d2dx](https://github.com/bolrog/d2dx) by Bolrog.
