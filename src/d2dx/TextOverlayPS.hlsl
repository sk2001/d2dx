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
#include "Display.hlsli"

/* Draws the in-game text again, sharp, over the image made by the display filter. */

Texture2D sceneTexture : register(t0);
Texture2D<float> idTexture : register(t1);

/* Anti-aliased nearest-neighbor sampling, taken from https://www.shadertoy.com/view/WtjyWy by user Amarcoli. */
float2 nearestSampleUV_AA(float2 uv, float sharpness, float4 textureSize_invTextureSize) {
	float2 tileUv = uv * textureSize_invTextureSize.xy;
	float2 dxdy = float2(ddx(tileUv.x), ddy(tileUv.y));

	float2 texelDelta = frac(tileUv) - 0.5;
	float2 distFromEdge = 0.5 - abs(texelDelta);
	float2 aa_factor = saturate(distFromEdge * sharpness / dxdy);

	return uv - texelDelta * aa_factor * textureSize_invTextureSize.zw;
}

float4 main(
	in DisplayPSInput ps_in) : SV_TARGET
{
	const int2 texel = int2(ps_in.tc * ps_in.textureSize_invTextureSize.xy);
	const int gamePixel = max(1, int(c_textureScale.x));

	/* One game pixel around the letters is taken too, or the filtered ones would show as a halo. */
	bool isText = false;

	for (int y = -1; y <= 1; ++y)
	{
		for (int x = -1; x <= 1; ++x)
		{
			const float id = idTexture.Load(int3(texel + int2(x, y) * gamePixel, 0));
			isText = isText || abs(id * 16383.0 - 16382.0) < 0.5;
		}
	}

	if (!isText)
	{
		discard;
	}

	return sceneTexture.Sample(BilinearSampler, nearestSampleUV_AA(ps_in.tc, 2.0, ps_in.textureSize_invTextureSize));
}
