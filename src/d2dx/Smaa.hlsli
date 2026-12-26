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

/* What SMAA (thirdparty/smaa) needs: the passes are those of SMAA 1x, preset "high". */
#include "Constants.hlsli"
#include "Display.hlsli"

/* The size of the textures the passes read and write; set by each shader. */
static float4 smaaMetrics;

#define SMAA_RT_METRICS smaaMetrics
#define SMAA_PRESET_HIGH
#define SMAA_CUSTOM_SL
#define SMAATexture2D(tex) Texture2D tex
#define SMAATexturePass2D(tex) tex
#define SMAASampleLevelZero(tex, coord) tex.SampleLevel(BilinearSampler, coord, 0)
#define SMAASampleLevelZeroPoint(tex, coord) tex.SampleLevel(PointSampler, coord, 0)
#define SMAASampleLevelZeroOffset(tex, coord, offset) tex.SampleLevel(BilinearSampler, coord, 0, offset)
#define SMAASample(tex, coord) tex.Sample(BilinearSampler, coord)
#define SMAASamplePoint(tex, coord) tex.Sample(PointSampler, coord)
#define SMAASampleOffset(tex, coord, offset) tex.Sample(BilinearSampler, coord, offset)
#define SMAA_FLATTEN [flatten]
#define SMAA_BRANCH [branch]
#define SMAAGather(tex, coord) tex.Gather(BilinearSampler, coord, 0)
#include "../../thirdparty/smaa/SMAA.hlsl"

/* Interface and text are left as they are, as with FXAA. */
bool IsInterface(float id)
{
	return id >= 16381.5 / 16383.0;
}
