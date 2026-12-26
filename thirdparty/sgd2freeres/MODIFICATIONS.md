# Modifications to SGD2FreeRes in D2DX

D2DX embeds SlashGaming Diablo II Free Resolution (SGD2FreeRes) 3.0.2.0 by Mir Drualga, under the GNU
Affero General Public License version 3 or later. **The embedded DLL is modified**: the name of the
configuration file it reads, `SGD2FreeResolution.json`, is replaced by `d2dx_sgd2freeres.json`, so that
D2DX does not overwrite an installation of SGD2FreeRes that a player already has. The change was made in
the original D2DX project (bolrog/d2dx). The corresponding source is that of the tag 3.0.2.0 of
https://github.com/mir-diablo-ii-tools/SlashGaming-Diablo-II-Free-Resolution with this one change.

The change was identified and documented by Jack Rayner (https://github.com/jackrayner/d2dx), who
compared the embedded DLL with the official one: the only difference is these 23 bytes, at file offset
0x2f964.
