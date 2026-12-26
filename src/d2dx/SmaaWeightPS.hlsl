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

#include "Smaa.hlsli"

Texture2D edgesTexture : register(t0);
Texture2D areaTexture : register(t1);
Texture2D searchTexture : register(t2);

float4 main(
	in DisplayPSInput ps_in,
	in float4 position : SV_POSITION) : SV_TARGET
{
	float2 size;
	edgesTexture.GetDimensions(size.x, size.y);
	smaaMetrics = float4(1.0 / size, size);

	const float2 tc = position.xy * smaaMetrics.xy;
	float2 pixel;
	float4 offset[3];
	SMAABlendingWeightCalculationVS(tc, pixel, offset);
	return SMAABlendingWeightCalculationPS(tc, pixel, offset, edgesTexture, areaTexture, searchTexture, float4(0, 0, 0, 0));
}
