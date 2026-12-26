# SGD2FreeRes in D2DX

D2DX embeds SlashGaming Diablo II Free Resolution (SGD2FreeRes) by Mir Drualga, under the GNU Affero
General Public License version 3 or later.

**The DLL is built from source** by `tools/build-sgd2freeres.ps1`, from the `thirdparty/sgd2fr`
submodule: a version modified by sk2001 since December 26, 2026 and reduced to what D2DX needs. Its
changes are listed in `thirdparty/sgd2fr/CHANGELOG.md`. It names its config file after the DLL, so it
reads `d2dx_sgd2freeres.json` and does not overwrite an installation of SGD2FreeRes that a player
already has.

`SGD2FreeRes.mpq` is the official file of SGD2FreeRes 3.0.3.1, unchanged. `SGD2FreeRes.mpq.lzma` is
that file compressed with PocketLzma.

D2DX 1.1 and earlier embedded a binary-patched copy of the official 3.0.3.1 DLL instead. That way of
separating the config file was first documented by Jack Rayner (https://github.com/jackrayner/d2dx).
