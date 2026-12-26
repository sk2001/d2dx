# Modifications to SGD2FreeRes in D2DX

D2DX embeds SlashGaming Diablo II Free Resolution (SGD2FreeRes) 3.0.3.1 by Mir Drualga, under the GNU
Affero General Public License version 3 or later. `SGD2FreeRes.mpq` is the official file. **The DLL is
modified** (change made to this copy on 2026-12-26): the name of the configuration file it reads,
`SGD2FreeResolution.json` (23 bytes, at file offset 0x307cc), is replaced by `d2dx_sgd2freeres.json`
followed by two zero bytes, so that D2DX does not overwrite an installation of SGD2FreeRes that a player
already has. Nothing else differs. The corresponding source is that of the tag 3.0.3.1 of
https://github.com/mir-diablo-ii-tools/SlashGaming-Diablo-II-Free-Resolution with this one change.

## Reproducing it

- Official archive `SGD2FreeRes.3.0.3.1.-.Vanilla.zip`, SHA-256
  `4469a1f8d5299e9af935d088324504be5eed948f49c26aa568797a77d1c28463`
- Official `SGD2FreeRes.dll`, SHA-256 `ad59e227dfe1a4a1d26ce5f6b717a0ae27858656d14bf31ca8efb63becc50d39`
- Modified `SGD2FreeRes.dll`, SHA-256 `408b1b5e0fd53295273a0c3af1745f4cac2554d73cf2e44f57337527c1c8bfa7`
- `SGD2FreeRes.dll.lzma` is the modified DLL compressed with PocketLzma (32-bit build without
  optimisation).

The change, and the way to make it, were first documented by Jack Rayner
(https://github.com/jackrayner/d2dx); the modified file is identical to his.
