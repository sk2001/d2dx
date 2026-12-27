//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU Lesser General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU Lesser General Public License for more details.
//
// You should have received a copy of the GNU Lesser General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.

/*
	This file is part of D2DX.

	D2DX is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	D2DX is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.
*/

/* Generated from the GLSL original by a script; only the weights and the arithmetic are kept. */
#include "Constants.hlsli"
#include "Display.hlsli"

Texture2D rowsTexture : register(t0);
Texture2D betweenTexture : register(t1);
Texture2D gameTexture : register(t2);

/* The brightness the network works on (BT.709). */
float Luma(float3 color)
{
	return dot(color, float3(0.2126, 0.7152, 0.0722));
}

float4 main(
	in DisplayPSInput ps_in,
	in float4 position : SV_POSITION) : SV_TARGET
{
	const int2 p = int2(position.xy);
	const int3 q = int3(p.x >> 1, p.y, 0);
	const float luma = uint(p.x) % 2u == 0u ? rowsTexture.Load(q).x : betweenTexture.Load(q).x;

	/* The network gives the brightness; the colors are those of the game, enlarged bilinearly. */
	float2 textureSize;
	gameTexture.GetDimensions(textureSize.x, textureSize.y);
	/* The network puts the pixels of the game on the even rows and columns, a quarter of a game pixel
	   off center: the colors are read at the same places, so that they do not fringe the edges. */
	const float2 pixel = clamp(float2(p) * 0.5 + 0.5, 0.5, effects.zw - 0.5);
	const float3 base = gameTexture.SampleLevel(BilinearSampler, pixel / textureSize, 0).rgb;

	return float4(saturate(base + (luma - Luma(base))), 1);
}
