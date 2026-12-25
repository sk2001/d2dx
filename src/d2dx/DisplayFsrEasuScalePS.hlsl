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

	You should have received a copy of the GNU General Public License
	along with D2DX.  If not, see <https://www.gnu.org/licenses/>.
*/

/*
	Edge adaptive upscaling (EASU) of AMD FidelityFX Super Resolution 1.0.

	Copyright (c) 2021 Advanced Micro Devices, Inc. All rights reserved.

	Permission is hereby granted, free of charge, to any person obtaining a copy of this software and
	associated documentation files (the "Software"), to deal in the Software without restriction, including
	without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
	copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to
	the following conditions:

	The above copyright notice and this permission notice shall be included in all copies or substantial
	portions of the Software.

	THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT
	LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
	IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
	WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
	SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/
#include "Constants.hlsli"
#include "Display.hlsli"

Texture2D sceneTexture : register(t0);

float3 LoadTexel(int2 position)
{
	return sceneTexture.Load(int3(max(position, 0), 0)).rgb;
}

/* Accumulates the edge direction and length seen by one of the four nearest texels.
   b is left of c, d is right of c, a is above and e below. */
void Accumulate(inout float2 dir, inout float len, float weight, float a, float b, float c, float d, float e)
{
	const float dirX = d - b;
	float lenX = max(abs(d - c), abs(c - b));
	lenX = lenX > 0.0 ? saturate(abs(dirX) / lenX) : 0.0;
	dir.x += dirX * weight;
	len += lenX * lenX * weight;

	const float dirY = e - a;
	float lenY = max(abs(e - c), abs(c - a));
	lenY = lenY > 0.0 ? saturate(abs(dirY) / lenY) : 0.0;
	dir.y += dirY * weight;
	len += lenY * lenY * weight;
}

void Tap(inout float3 color, inout float weight, float2 offset, float2 dir, float2 len, float lobe, float clipping, float3 c)
{
	float2 v = float2(dot(offset, dir), dot(offset, float2(-dir.y, dir.x))) * len;
	const float d2 = min(dot(v, v), clipping);
	float window = 2.0 / 5.0 * d2 - 1.0;
	float base = lobe * d2 - 1.0;
	window *= window;
	base *= base;
	window = 25.0 / 16.0 * window - (25.0 / 16.0 - 1.0);
	const float w = window * base;
	color += c * w;
	weight += w;
}

float4 main(
	in DisplayPSInput ps_in) : SV_TARGET
{
	float2 pp = ps_in.tc * ps_in.textureSize_invTextureSize.xy - 0.5;
	const int2 fp = int2(floor(pp));
	pp = frac(pp);

	/*     b c
	     e f g h
	     i j k l
	       n o     */
	static const int2 offsets[12] =
	{
		int2(0, -1), int2(1, -1),
		int2(-1, 0), int2(0, 0), int2(1, 0), int2(2, 0),
		int2(-1, 1), int2(0, 1), int2(1, 1), int2(2, 1),
		int2(0, 2), int2(1, 2),
	};

	float3 c[12];
	float l[12];

	[unroll] for (int i = 0; i < 12; ++i)
	{
		c[i] = LoadTexel(fp + offsets[i]);
		l[i] = c[i].g + 0.5 * (c[i].r + c[i].b);
	}

	float2 dir = 0;
	float len = 0;
	Accumulate(dir, len, (1 - pp.x) * (1 - pp.y), l[0], l[2], l[3], l[4], l[7]);
	Accumulate(dir, len, pp.x * (1 - pp.y), l[1], l[3], l[4], l[5], l[8]);
	Accumulate(dir, len, (1 - pp.x) * pp.y, l[3], l[6], l[7], l[8], l[10]);
	Accumulate(dir, len, pp.x * pp.y, l[4], l[7], l[8], l[9], l[11]);

	const float dirSquared = dot(dir, dir);
	dir = dirSquared < 1.0 / 32768.0 ? float2(1, 0) : dir * rsqrt(dirSquared);
	len *= 0.5;
	len *= len;

	const float stretch = dot(dir, dir) / max(abs(dir.x), abs(dir.y));
	const float2 len2 = float2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
	const float lobe = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * len;
	const float clipping = 1.0 / lobe;

	float3 color = 0;
	float weight = 0;

	[unroll] for (int j = 0; j < 12; ++j)
	{
		Tap(color, weight, float2(offsets[j]) - pp, dir, len2, lobe, clipping, c[j]);
	}

	/* Limit ringing to the range of the four nearest texels. */
	const float3 lowest = min(min(c[3], c[4]), min(c[7], c[8]));
	const float3 highest = max(max(c[3], c[4]), max(c[7], c[8]));

	return ApplyScanlines(float4(clamp(color / weight, lowest, highest), 1), ps_in);
}
