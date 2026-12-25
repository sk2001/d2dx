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
#include "Constants.hlsli"
#include "Display.hlsli"

Texture2D sceneTexture : register(t0);

/* Imitation of a cathode ray tube: soft horizontally, one beam per row of game pixels, and a
   mask of vertical color stripes. The picture is not curved, so that the mouse stays accurate. */

float3 LoadTexel(int2 position)
{
	const float3 c = sceneTexture.Load(int3(max(position, 0), 0)).rgb;
	return c * c; /* to linear light, approximately */
}

float4 main(
	in DisplayPSInput ps_in) : SV_TARGET
{
	const float2 texelPos = ps_in.tc * ps_in.textureSize_invTextureSize.xy;
	const float2 dxdy = max(float2(abs(ddx(texelPos.x)), abs(ddy(texelPos.y))), 0.0001);
	const int2 center = int2(floor(texelPos));
	const float2 offset = frac(texelPos) - 0.5;

	float3 color = 0;
	float total = 0;

	[unroll] for (int x = -1; x <= 1; ++x)
	{
		const float distance = float(x) - offset.x;
		const float w = exp(-3.0 * distance * distance);
		color += LoadTexel(center + int2(x, 0)) * w;
		total += w;
	}

	color /= total;

	/* The beam and the mask need at least two output pixels per game pixel. */
	const float visibility = saturate(2.0 - 2.0 * dxdy.y * 1.25);

	/* A bright beam is wider than a dark one. */
	const float luminance = dot(color, float3(0.299, 0.587, 0.114));
	const float sharpness = lerp(10.0, 4.0, saturate(luminance));
	const float beam = exp(-sharpness * offset.y * offset.y) * 1.35;
	color *= lerp(1.0, beam, visibility);

	const uint column = uint(floor(texelPos.x / dxdy.x)) % 3u;
	const float3 mask = column == 0 ? float3(1.2, 0.85, 0.85) : (column == 1 ? float3(0.85, 1.2, 0.85) : float3(0.85, 0.85, 1.2));
	color *= lerp(float3(1, 1, 1), mask, visibility);

	return ApplyScanlines(float4(sqrt(saturate(color)), 1), ps_in);
}
