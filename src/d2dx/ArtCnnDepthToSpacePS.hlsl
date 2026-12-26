// MIT License

// Copyright (c) 2024 Joao Chrisostomo, Kacper Michajlow

// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:

// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.

// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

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

/* Generated from the GLSL original by a script; only the weights and the arithmetic are kept. */
#include "Constants.hlsli"
#include "Display.hlsli"

Texture2D featureTexture : register(t0);
Texture2D gameTexture : register(t1);

/* The brightness the network works on (BT.709). */
float Luma(float3 color)
{
	return dot(color, float3(0.2126, 0.7152, 0.0722));
}

float4 main(
	in DisplayPSInput ps_in,
	in float4 position : SV_POSITION) : SV_TARGET
{
	const int2 p = int2(position.xy);
	const int2 sub = int2(uint2(p) % 2u);
	const float luma = saturate(featureTexture.Load(int3(int2(uint2(p) / 2u), 0))[sub.y * 2 + sub.x]);

	/* The network gives the brightness; the colors are those of the game, enlarged bilinearly. */
	float2 textureSize;
	gameTexture.GetDimensions(textureSize.x, textureSize.y);
	const float2 pixel = clamp((float2(p) + 0.5) * 0.5, 0.5, effects.zw - 0.5);
	const float3 base = gameTexture.SampleLevel(BilinearSampler, pixel / textureSize, 0).rgb;

	return float4(saturate(base + (luma - Luma(base))), 1);
}
