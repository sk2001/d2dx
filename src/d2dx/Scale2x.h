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
#pragma once

#include <cstdint>

namespace d2dx
{
	/* Doubles the size of a texture by repeating each pixel: it looks as it did, for text. */
	inline void Double(
		_In_reads_(width * height) const uint8_t* src,
		_In_ int32_t width,
		_In_ int32_t height,
		_Out_writes_(width * height * 4) uint8_t* dst)
	{
		for (int32_t y = 0; y < height * 2; ++y)
		{
			for (int32_t x = 0; x < width * 2; ++x)
			{
				dst[y * width * 2 + x] = src[(y / 2) * width + x / 2];
			}
		}
	}

	/*
		Doubles the size of a palettized texture with the Scale2x (EPX) rule. It only copies existing
		indices, so palettes and the chroma key keep working. dst receives width*2 x height*2 bytes.
		Pixels outside the texture are taken to be the same as the nearest one inside it.
	*/
	inline void Scale2x(
		_In_reads_(width * height) const uint8_t* src,
		_In_ int32_t width,
		_In_ int32_t height,
		_Out_writes_(width * height * 4) uint8_t* dst)
	{
		for (int32_t y = 0; y < height; ++y)
		{
			const uint8_t* row = src + y * width;
			const uint8_t* above = y > 0 ? row - width : row;
			const uint8_t* below = y < height - 1 ? row + width : row;
			uint8_t* dst0 = dst + y * width * 4;
			uint8_t* dst1 = dst0 + width * 2;

			for (int32_t x = 0; x < width; ++x)
			{
				const uint8_t b = above[x];
				const uint8_t d = row[x > 0 ? x - 1 : x];
				const uint8_t e = row[x];
				const uint8_t f = row[x < width - 1 ? x + 1 : x];
				const uint8_t h = below[x];
				const bool edge = b != h && d != f;

				dst0[2 * x] = edge && d == b ? d : e;
				dst0[2 * x + 1] = edge && b == f ? f : e;
				dst1[2 * x] = edge && d == h ? d : e;
				dst1[2 * x + 1] = edge && h == f ? f : e;
			}
		}
	}
}
