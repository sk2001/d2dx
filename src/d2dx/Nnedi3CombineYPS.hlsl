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

Texture2D gameTexture : register(t0);
Texture2D betweenTexture : register(t1);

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
	/* The rows of the game, with the rows computed by the network in between. */
	const int3 q = int3(p.x, p.y >> 1, 0);

	return uint(p.y) % 2u == 0u ? Luma(gameTexture.Load(q).rgb) : betweenTexture.Load(q).x;
}
