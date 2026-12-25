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
#include "pch.h"
#include "CppUnitTest.h"

#include "../d2dx/Scale2x.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace d2dxtests
{
	TEST_CLASS(TestScale2x)
	{
	public:
		TEST_METHOD(SmoothsADiagonal)
		{
			const uint8_t src[4] = {
				1, 0,
				0, 1 };
			const uint8_t expected[16] = {
				1, 1, 0, 0,
				1, 0, 1, 0,
				0, 1, 0, 1,
				0, 0, 1, 1 };
			uint8_t dst[16] = {};

			d2dx::Scale2x(src, 2, 2, dst);

			for (int32_t i = 0; i < 16; ++i)
			{
				Assert::AreEqual((int32_t)expected[i], (int32_t)dst[i]);
			}
		}

		TEST_METHOD(DoubleKeepsTheShape)
		{
			const uint8_t src[4] = {
				1, 0,
				0, 1 };
			uint8_t dst[16] = {};

			d2dx::Double(src, 2, 2, dst);

			for (int32_t i = 0; i < 16; ++i)
			{
				Assert::AreEqual((int32_t)src[(i / 8) * 2 + (i % 4) / 2], (int32_t)dst[i]);
			}
		}

		TEST_METHOD(KeepsStraightEdgesAndSize)
		{
			const uint8_t src[4] = {
				7, 9,
				7, 9 };
			uint8_t dst[17] = {};
			dst[16] = 123;

			d2dx::Scale2x(src, 2, 2, dst);

			for (int32_t i = 0; i < 16; ++i)
			{
				Assert::AreEqual((i & 2) ? 9 : 7, (int32_t)dst[i]);
			}
			Assert::AreEqual(123, (int32_t)dst[16]);
		}
	};
}
