/*
	This file is part of D2DX.

	Copyright (C) 2021  Bolrog

	D2DX is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	D2DX is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with D2DX.  If not, see <https://www.gnu.org/licenses/>.
*/
#include "Constants.hlsli"
#include "Game.hlsli"

Texture2DArray<uint> tex : register(t0);
Texture1DArray palette : register(t1);

uint Fetch(int2 texel, uint atlasIndex)
{
	return tex.Load(int4(texel, atlasIndex, 0));
}

/*
	Scale2x (EPX), applied while drawing: the screen has two pixels per texel in each direction, and each
	of them may take the index of the two neighbors on its side. Pixels outside the texture are taken to
	be the same as the nearest one inside it.
*/
uint FetchSmoothed(int2 doubled, int2 size, uint atlasIndex)
{
	const int2 texel = doubled >> 1;
	const int2 side = doubled & 1;
	const int2 last = size - 1;

	const uint b = Fetch(int2(texel.x, max(texel.y - 1, 0)), atlasIndex);
	const uint d = Fetch(int2(max(texel.x - 1, 0), texel.y), atlasIndex);
	const uint e = Fetch(texel, atlasIndex);
	const uint f = Fetch(int2(min(texel.x + 1, last.x), texel.y), atlasIndex);
	const uint h = Fetch(int2(texel.x, min(texel.y + 1, last.y)), atlasIndex);

	const uint vertical = side.y ? h : b;
	const uint horizontal = side.x ? f : d;

	return b != h && d != f && horizontal == vertical ? horizontal : e;
}

void main(
	in GamePSInput ps_in,
	out GamePSOutput ps_out)
{
	const uint atlasIndex = ps_in.atlasIndex_paletteIndex_surfaceId_flags.x;
	const bool chromaKeyEnabled = ps_in.atlasIndex_paletteIndex_surfaceId_flags.w & 1;
	const uint surfaceId = ps_in.atlasIndex_paletteIndex_surfaceId_flags.z;
	const uint paletteIndex = ps_in.atlasIndex_paletteIndex_surfaceId_flags.y;

	const int textureScale = int(c_textureScale.x);
	const uint indexedColor = textureScale > 1 && ps_in.smoothedSize.x > 0 ?
		FetchSmoothed(int2(ps_in.tc), int2(ps_in.smoothedSize), atlasIndex) :
		Fetch(int2(uint2(ps_in.tc) / uint(textureScale)), atlasIndex);

	if (chromaKeyEnabled && indexedColor == 0)
		discard;

	const float4 textureColor = palette.Load(int3(indexedColor, paletteIndex, 0));

	ps_out.color = ps_in.color * textureColor;
	ps_out.surfaceId = ps_in.color.a > 0.5 ? surfaceId * 1.0 / 16383.0 : 0.0;
}
