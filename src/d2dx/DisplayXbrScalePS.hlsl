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
	The edge detection follows the xBR level 2 algorithm:

	Copyright (C) 2011-2016 Hyllian - sergiogdb@gmail.com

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

/*
	Edge-directed smoothing following the xBR level 2 algorithm by Hyllian (MIT license, see THIRD-PARTY.md).

	Each game pixel E is examined with its 5x5 neighborhood. For each of its four corners, rotated so that
	it is the bottom right one:

	          B1
	       A  B  C
	    D0 D [E] F  F4
	       G  H  I  I4
	          H5 I5

	if the colors show a diagonal edge between H and F, the corner is filled with F or H.
*/

/* Below this distance two colors count as the same. */
static const float SameColorThreshold = 0.06;

static float3 colors[25];
static float3 yuvs[25];

/* Turns an offset of the bottom right corner into the offset for another corner (a multiple of 90 degrees). */
int TexelIndex(int2 offset, int corner)
{
	int2 o = offset;

	if (corner == 1)
	{
		o = int2(-offset.y, offset.x);
	}
	else if (corner == 2)
	{
		o = -offset;
	}
	else if (corner == 3)
	{
		o = int2(offset.y, -offset.x);
	}

	return (o.y + 2) * 5 + (o.x + 2);
}

float Distance(float3 a, float3 b)
{
	float3 d = abs(a - b);
	return dot(d, float3(1.0, 0.45, 0.45));
}

bool Differs(float3 a, float3 b)
{
	return Distance(a, b) > SameColorThreshold;
}

/* Anti-aliased nearest-neighbor sampling, as in DisplayNonintegerScalePS.hlsl. */
float3 SampleSharp(float2 uv, float2 dxdy, float4 textureSize_invTextureSize)
{
	float2 texelDelta = frac(uv * textureSize_invTextureSize.xy) - 0.5;
	float2 aaFactor = saturate((0.5 - abs(texelDelta)) * 2.0 / dxdy);
	return sceneTexture.SampleLevel(BilinearSampler, uv - texelDelta * aaFactor * textureSize_invTextureSize.zw, 0).rgb;
}

float4 main(
	in DisplayPSInput ps_in) : SV_TARGET
{
	const float2 texelPos = ps_in.tc * ps_in.textureSize_invTextureSize.xy;
	const float2 dxdy = max(float2(abs(ddx(texelPos.x)), abs(ddy(texelPos.y))), 0.0001);
	const float2 p = frac(texelPos) - 0.5;
	const int2 center = int2(floor(texelPos));

	[unroll] for (int y = 0; y < 5; ++y)
	{
		[unroll] for (int x = 0; x < 5; ++x)
		{
			const float3 c = sceneTexture.Load(int3(max(center + int2(x - 2, y - 2), 0), 0)).rgb;
			colors[y * 5 + x] = c;
			yuvs[y * 5 + x] = float3(
				dot(c, float3(0.299, 0.587, 0.114)),
				dot(c, float3(-0.169, -0.331, 0.5)),
				dot(c, float3(0.5, -0.419, -0.081)));
		}
	}

	float3 result = SampleSharp(ps_in.tc, dxdy, ps_in.textureSize_invTextureSize);

	/* Width of the transition along an edge, one output pixel. */
	const float width = max(dxdy.x, dxdy.y);

	[unroll] for (int corner = 0; corner < 4; ++corner)
	{
		const float3 B = yuvs[TexelIndex(int2(0, -1), corner)];
		const float3 C = yuvs[TexelIndex(int2(1, -1), corner)];
		const float3 D = yuvs[TexelIndex(int2(-1, 0), corner)];
		const float3 E = yuvs[TexelIndex(int2(0, 0), corner)];
		const float3 F = yuvs[TexelIndex(int2(1, 0), corner)];
		const float3 F4 = yuvs[TexelIndex(int2(2, 0), corner)];
		const float3 G = yuvs[TexelIndex(int2(-1, 1), corner)];
		const float3 H = yuvs[TexelIndex(int2(0, 1), corner)];
		const float3 I = yuvs[TexelIndex(int2(1, 1), corner)];
		const float3 I4 = yuvs[TexelIndex(int2(2, 1), corner)];
		const float3 H5 = yuvs[TexelIndex(int2(0, 2), corner)];
		const float3 I5 = yuvs[TexelIndex(int2(1, 2), corner)];

		/* How much the colors vary along each of the two diagonals. */
		const float alongEdge = Distance(E, C) + Distance(E, G) + Distance(I, H5) + Distance(I, F4) + 4.0 * Distance(H, F);
		const float acrossEdge = Distance(H, D) + Distance(H, I5) + Distance(F, I4) + Distance(F, B) + 4.0 * Distance(E, I);

		const bool isEdge =
			alongEdge < acrossEdge &&
			Differs(E, F) && Differs(E, H) &&
			((Differs(F, B) && Differs(H, D)) ||
				(!Differs(E, I) && Differs(F, I4) && Differs(H, I5)) ||
				!Differs(E, G) || !Differs(E, C));

		if (isEdge)
		{
			/* Position in the pixel, seen from the corner: (0.5, 0.5) is the corner itself. */
			float2 q = p;

			if (corner == 1)
			{
				q = float2(p.y, -p.x);
			}
			else if (corner == 2)
			{
				q = -p;
			}
			else if (corner == 3)
			{
				q = float2(-p.y, p.x);
			}

			/* 45 degree edge. */
			float coverage = smoothstep(-0.5 * width, 0.5 * width, (q.x + q.y - 0.5) * 0.7071);

			/* Flatter and steeper edges, which continue into the neighboring pixel. */
			if (2.0 * Distance(F, G) <= Distance(H, C) && Differs(E, G) && Differs(D, G))
			{
				coverage = max(coverage, smoothstep(-0.5 * width, 0.5 * width, (0.5 * q.x + q.y - 0.25) * 0.8944));
			}

			if (Distance(F, G) >= 2.0 * Distance(H, C) && Differs(E, C) && Differs(B, C))
			{
				coverage = max(coverage, smoothstep(-0.5 * width, 0.5 * width, (q.x + 0.5 * q.y - 0.25) * 0.8944));
			}

			const int neighbor = Distance(E, F) <= Distance(E, H) ?
				TexelIndex(int2(1, 0), corner) :
				TexelIndex(int2(0, 1), corner);

			result = lerp(result, colors[neighbor], coverage);
		}
	}

	return ApplyScanlines(float4(result, 1), ps_in);
}
