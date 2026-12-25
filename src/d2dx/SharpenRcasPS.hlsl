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
	Robust contrast adaptive sharpening (RCAS) of AMD FidelityFX Super Resolution 1.0.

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

float3 LoadPixel(int2 position, int2 size)
{
	return sceneTexture.Load(int3(clamp(position, 0, size - 1), 0)).rgb;
}

float4 main(
	in DisplayPSInput ps_in) : SV_TARGET
{
	const int2 size = int2(ps_in.textureSize_invTextureSize.xy + 0.5);
	const int2 p = int2(ps_in.tc * ps_in.textureSize_invTextureSize.xy);

	const float3 b = LoadPixel(p + int2(0, -1), size);
	const float3 d = LoadPixel(p + int2(-1, 0), size);
	const float3 e = LoadPixel(p, size);
	const float3 f = LoadPixel(p + int2(1, 0), size);
	const float3 h = LoadPixel(p + int2(0, 1), size);

	const float3 lowest = min(min(b, d), min(f, h));
	const float3 highest = max(max(b, d), max(f, h));

	const float3 hitLow = lowest / max(4.0 * highest, 0.00001);
	const float3 hitHigh = (1.0 - highest) / min(4.0 * lowest - 4.0, -0.00001);
	const float3 lobes = max(-hitLow, hitHigh);

	/* FSR always sharpens a little; the setting raises the strength from half to full. */
	const float strength = 0.5 + 0.5 * effects.y;
	const float lobe = max(-0.1875, min(max(lobes.r, max(lobes.g, lobes.b)), 0.0)) * strength;

	return float4((lobe * (b + d + f + h) + e) / (4.0 * lobe + 1.0), 1);
}
