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
Texture2D<float> idTexture : register(t1);

float2 main(
	in DisplayPSInput ps_in,
	in float4 position : SV_POSITION) : SV_TARGET
{
	const int2 p = int2(position.xy);
	const float id = idTexture.Load(int3(p, 0));

	/* As with FXAA, only the outlines of the things drawn are smoothed, not what is inside them. */
	bool isOutline = false;
	for (int y = -1; y <= 1; ++y)
	{
		for (int x = -1; x <= 1; ++x)
		{
			isOutline = isOutline || idTexture.Load(int3(p + int2(x, y), 0)) != id;
		}
	}

	if (!isOutline || IsInterface(id))
	{
		discard;
	}

	float2 size;
	sceneTexture.GetDimensions(size.x, size.y);
	smaaMetrics = float4(1.0 / size, size);

	const float2 tc = position.xy * smaaMetrics.xy;
	float4 offset[3];
	SMAAEdgeDetectionVS(tc, offset);
	return SMAAColorEdgeDetectionPS(tc, offset, sceneTexture);
}
