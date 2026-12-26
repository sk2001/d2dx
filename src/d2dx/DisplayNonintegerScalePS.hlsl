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

Texture2D sceneTexture : register(t0);

/*
	Nearest sampling with soft texel borders, for scales that are not whole numbers: the sample stays at the
	center of its texel, and only moves towards the next one within a band of 1/sharpness screen pixel at
	each side of the border. The bilinear sampler then does the blend.
*/
float2 SharpBilinearUV(float2 uv, float sharpness, float4 textureSize_invTextureSize)
{
	const float2 position = uv * textureSize_invTextureSize.xy;
	const float2 pixelSize = fwidth(position);
	const float2 border = floor(position + 0.5);
	const float2 fromBorder = clamp((position - border) * sharpness / max(pixelSize, 1e-5), -0.5, 0.5);
	return (border + fromBorder) * textureSize_invTextureSize.zw;
}

float4 main(
	in DisplayPSInput ps_in) : SV_TARGET
{
	return ApplyScanlines(sceneTexture.Sample(BilinearSampler, SharpBilinearUV(ps_in.tc, 2.0, ps_in.textureSize_invTextureSize)), ps_in);
}
