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
	Freescale version of the xBRZ algorithm.

	xBRZ: Copyright (C) Zenju (zenju AT gmx DOT de), GNU General Public License version 3.
	Freescale shader approach: Copyright (C) Hyllian.
*/
#include "Constants.hlsli"
#include "Display.hlsli"

Texture2D sceneTexture : register(t0);

static const float EqualColorTolerance = 30.0 / 255.0;
static const float DominantDirectionThreshold = 3.6;
static const float SteepDirectionThreshold = 2.2;

static float3 colors[25];

float Distance(float3 a, float3 b)
{
	const float3 d = a - b;
	const float3 w = float3(0.2627, 0.6780, 0.0593);
	const float y = dot(d, w);
	const float cb = (d.b - y) * (0.5 / (1.0 - w.b));
	const float cr = (d.r - y) * (0.5 / (1.0 - w.r));
	return sqrt(y * y + cb * cb + cr * cr);
}

bool Same(float3 a, float3 b)
{
	return Distance(a, b) < EqualColorTolerance;
}

int2 Rotate(int2 v, int corner)
{
	return corner == 0 ? v : (corner == 1 ? int2(-v.y, v.x) : (corner == 2 ? -v : int2(v.y, -v.x)));
}

float3 Texel(int x, int y, int corner)
{
	const int2 o = Rotate(int2(x, y), corner);
	return colors[(o.y + 2) * 5 + (o.x + 2)];
}

/* 0: no blending, 1: blend, 2: blend along a dominant edge. For the corner between E, F, H and I. */
int CornerBlend(int corner)
{
	const float3 E = Texel(0, 0, corner), F = Texel(1, 0, corner), H = Texel(0, 1, corner), I = Texel(1, 1, corner);

	if ((Same(E, F) && Same(H, I)) || (Same(E, H) && Same(F, I)))
	{
		return 0;
	}

	const float alongEdge = Distance(Texel(-1, 1, corner), E) + Distance(E, Texel(1, -1, corner)) +
		Distance(Texel(0, 2, corner), I) + Distance(I, Texel(2, 0, corner)) + 4.0 * Distance(H, F);
	const float acrossEdge = Distance(Texel(-1, 0, corner), H) + Distance(H, Texel(1, 2, corner)) +
		Distance(Texel(0, -1, corner), F) + Distance(F, Texel(2, 1, corner)) + 4.0 * Distance(E, I);

	if (alongEdge >= acrossEdge || Same(E, F) || Same(E, H))
	{
		return 0;
	}

	return DominantDirectionThreshold * alongEdge < acrossEdge ? 2 : 1;
}

float4 main(
	in DisplayPSInput ps_in) : SV_TARGET
{
	const float2 texelPos = ps_in.tc * ps_in.textureSize_invTextureSize.xy;
	const float2 dxdy = max(float2(abs(ddx(texelPos.x)), abs(ddy(texelPos.y))), 0.0001);
	const float2 p = frac(texelPos) - 0.5;
	const int2 center = int2(floor(texelPos));
	const float width = max(dxdy.x, dxdy.y);

	[unroll] for (int y = 0; y < 5; ++y)
	{
		[unroll] for (int x = 0; x < 5; ++x)
		{
			colors[y * 5 + x] = sceneTexture.Load(int3(max(center + int2(x - 2, y - 2), 0), 0)).rgb;
		}
	}

	/* Anti-aliased nearest-neighbor, as in DisplayNonintegerScalePS.hlsl. */
	const float2 aaFactor = saturate((0.5 - abs(p)) * 2.0 / dxdy);
	float3 result = sceneTexture.SampleLevel(BilinearSampler, ps_in.tc - p * aaFactor * ps_in.textureSize_invTextureSize.zw, 0).rgb;

	int blends[4];

	[unroll] for (int i = 0; i < 4; ++i)
	{
		blends[i] = CornerBlend(i);
	}

	[unroll] for (int corner = 0; corner < 4; ++corner)
	{
		if (blends[corner] == 0)
		{
			continue;
		}

		const float3 B = Texel(0, -1, corner), C = Texel(1, -1, corner), D = Texel(-1, 0, corner);
		const float3 E = Texel(0, 0, corner), F = Texel(1, 0, corner), G = Texel(-1, 1, corner);
		const float3 H = Texel(0, 1, corner), I = Texel(1, 1, corner);

		/* Position in the pixel, rotated so that this corner is the bottom right one. */
		const float2 q = corner == 0 ? p : (corner == 1 ? float2(p.y, -p.x) : (corner == 2 ? -p : float2(-p.y, p.x)));

		const bool lineBlend = blends[corner] == 2 ||
			!((blends[((uint)corner + 3u) % 4u] != 0 && !Same(E, G)) ||
			(blends[((uint)corner + 1u) % 4u] != 0 && !Same(E, C)) ||
			(Same(G, H) && Same(H, I) && Same(I, F) && Same(F, C) && !Same(E, I)));

		float coverage;

		if (lineBlend)
		{
			coverage = smoothstep(-0.5 * width, 0.5 * width, (q.x + q.y - 0.5) * 0.7071);

			if (SteepDirectionThreshold * Distance(F, G) <= Distance(H, C) && !Same(E, G) && !Same(D, G))
			{
				coverage = max(coverage, smoothstep(-0.5 * width, 0.5 * width, (0.5 * q.x + q.y - 0.25) * 0.8944));
			}

			if (SteepDirectionThreshold * Distance(H, C) <= Distance(F, G) && !Same(E, C) && !Same(B, C))
			{
				coverage = max(coverage, smoothstep(-0.5 * width, 0.5 * width, (q.x + 0.5 * q.y - 0.25) * 0.8944));
			}
		}
		else
		{
			/* Only round the corner. */
			coverage = smoothstep(-0.5 * width, 0.5 * width, (q.x + q.y - 0.7071) * 0.7071);
		}

		result = lerp(result, Distance(E, F) <= Distance(E, H) ? F : H, coverage);
	}

	return ApplyScanlines(float4(result, 1), ps_in);
}
