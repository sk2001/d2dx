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

Texture2D sceneTexture : register(t0);
Texture2D weightsTexture : register(t1);
Texture2D<float> idTexture : register(t2);

float4 main(
	in DisplayPSInput ps_in,
	in float4 position : SV_POSITION) : SV_TARGET
{
	float2 size;
	sceneTexture.GetDimensions(size.x, size.y);
	smaaMetrics = float4(1.0 / size, size);

	const float2 tc = position.xy * smaaMetrics.xy;

	if (IsInterface(idTexture.Load(int3(position.xy, 0))))
	{
		return sceneTexture.SampleLevel(PointSampler, tc, 0);
	}

	float4 offset;
	SMAANeighborhoodBlendingVS(tc, offset);
	return SMAANeighborhoodBlendingPS(tc, offset, sceneTexture, weightsTexture);
}
