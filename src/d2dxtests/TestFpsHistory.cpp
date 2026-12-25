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
#include "pch.h"
#include "CppUnitTest.h"
#include "../d2dx/FpsHistory.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace d2dx;

namespace d2dxtests
{
	TEST_CLASS(TestFpsHistory)
	{
	public:
		TEST_METHOD(TestEmpty)
		{
			FpsHistory history;
			Assert::AreEqual(0, history.GetCount());
			Assert::AreEqual(0.0f, history.GetMin());
			Assert::AreEqual(0.0f, history.GetMax());
		}

		TEST_METHOD(TestOneSamplePerTenthOfASecond)
		{
			/* A clock of 1000 ticks per second and a frame every 20 ticks: 50 fps. */
			FpsHistory history;
			for (int32_t frame = 0; frame <= 10; ++frame)
			{
				history.AddFrame(frame * 20, 1000);
			}

			Assert::AreEqual(2, history.GetCount());
			Assert::AreEqual(50.0f, history.GetSamples()[0], 0.01f);
			Assert::AreEqual(50.0f, history.GetSamples()[1], 0.01f);
		}

		TEST_METHOD(TestOldestSamplesAreReplaced)
		{
			/* One frame per sample: first 10 fps once, then 5 fps a hundred times. */
			FpsHistory history;
			int64_t ticks = 0;
			history.AddFrame(ticks, 1000);
			history.AddFrame(ticks += 100, 1000);
			Assert::AreEqual(10.0f, history.GetMax(), 0.01f);

			for (int32_t i = 0; i < FpsHistory::Capacity; ++i)
			{
				history.AddFrame(ticks += 200, 1000);
			}

			Assert::AreEqual(FpsHistory::Capacity, history.GetCount());
			Assert::AreEqual(1, history.GetOffset());
			Assert::AreEqual(5.0f, history.GetMin(), 0.01f);
			Assert::AreEqual(5.0f, history.GetMax(), 0.01f);
		}

		TEST_METHOD(TestReset)
		{
			FpsHistory history;
			history.AddFrame(0, 1000);
			history.AddFrame(100, 1000);
			history.Reset();
			Assert::AreEqual(0, history.GetCount());
			Assert::AreEqual(0, history.GetOffset());
		}
	};
}
