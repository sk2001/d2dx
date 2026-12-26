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
#include <array>
#include "CppUnitTest.h"
#include "../d2dx/Metrics.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace d2dx;
using namespace DirectX;

namespace Microsoft
{
	namespace VisualStudio
	{
		namespace CppUnitTestFramework
		{
			template<> static std::wstring ToString<Offset>(const Offset& t) { return ToString(t.x) + L", " + ToString(t.y); }
			template<> static std::wstring ToString<Size>(const Size& t) { return ToString(t.width) + L"x" + ToString(t.height); }
		}
	}
}

namespace d2dxtests
{
	TEST_CLASS(TestStandardMetrics)
	{
	public:
		TEST_METHOD(TestGetStandardDesktopSizes)
		{
			auto standardDesktopSizes = d2dx::Metrics::GetStandardDesktopSizes();
			Assert::IsTrue(standardDesktopSizes.capacity > 8);
		}

		TEST_METHOD(TestGetGameSize)
		{
			auto suggestedGameSize = d2dx::Metrics::GetSuggestedGameSize({ 1920, 1080 }, false);
			Assert::AreEqual(Size(720, 540), suggestedGameSize);

			// Odd desktop size that isn't large enough to divide down.
			suggestedGameSize = d2dx::Metrics::GetSuggestedGameSize({ 1000, 500 }, true);
			Assert::AreEqual(Size(1000, 500), suggestedGameSize);
			
			// Odd desktop size where a 2x integer scale would result in a too small game size.
			suggestedGameSize = d2dx::Metrics::GetSuggestedGameSize({ 2001, 1003 }, true);
			Assert::AreEqual(Size(1436, 720), suggestedGameSize);
		}

		void AssertThatGameSizeIsIntegerScale(Size desktopSize, bool wide, bool lenient)
		{
			auto suggestedGameSize = d2dx::Metrics::GetSuggestedGameSize(desktopSize, wide);
			auto renderRect = d2dx::Metrics::GetRenderRect(suggestedGameSize, desktopSize, wide);
			Assert::IsTrue(renderRect.offset.x >= 0);
			Assert::IsTrue(renderRect.offset.y >= 0);
			Assert::IsTrue(renderRect.size.width > 0);
			Assert::IsTrue(renderRect.size.height > 0);
			Assert::IsTrue((renderRect.offset.x + renderRect.size.width) <= desktopSize.width);
			Assert::IsTrue((renderRect.offset.y + renderRect.size.height) <= desktopSize.height);

			if (renderRect.offset.x > 0 && renderRect.offset.y > 0)
			{
				Assert::IsTrue(renderRect.offset.x < 16 || renderRect.offset.y < 16);
			}

			int32_t reconstructedDesktopWidth = renderRect.size.width + renderRect.offset.x * 2;
			int32_t reconstructedDesktopHeight = renderRect.size.height + renderRect.offset.y * 2;

			if (lenient)
			{
				/* The "remainder" on the right may not be exactly equal to desktop width. */
				Assert::IsTrue(desktopSize.width == reconstructedDesktopWidth || desktopSize.width == reconstructedDesktopWidth + 1);

				/* The "remainder" on the bottom may not be exactly equal to desktop height. */
				Assert::IsTrue(desktopSize.height == reconstructedDesktopHeight || desktopSize.height == reconstructedDesktopHeight + 1);
			}
			else
			{
				Assert::AreEqual(desktopSize.width, reconstructedDesktopWidth);
				Assert::AreEqual(desktopSize.height, reconstructedDesktopHeight);
			}
		}

		TEST_METHOD(TestRenderRectsAreGoodForStandardDesktopSizes)
		{
			auto standardDesktopSizes = d2dx::Metrics::GetStandardDesktopSizes();
			for (uint32_t i = 0; i < standardDesktopSizes.capacity; ++i)
			{
				AssertThatGameSizeIsIntegerScale(standardDesktopSizes.items[i], false, false);
				AssertThatGameSizeIsIntegerScale(standardDesktopSizes.items[i], true, false);
			}
		}

		TEST_METHOD(TestRenderRectsAreGoodForNonStandardDesktopSizes)
		{
			for (int32_t width = 50; width < 1600; ++width)
			{
				AssertThatGameSizeIsIntegerScale({ width, 503 }, false, true);
				AssertThatGameSizeIsIntegerScale({ width, 503 }, true, true);
			}
			for (int32_t height = 50; height < 1600; ++height)
			{
				AssertThatGameSizeIsIntegerScale({ 614, height }, false, true);
				AssertThatGameSizeIsIntegerScale({ 614, height }, true, true);
			}
		}
	};

	TEST_CLASS(TestScalingModes)
	{
	public:
		TEST_METHOD(TestStretchFillsTheDisplay)
		{
			auto rect = d2dx::Metrics::GetRenderRectForMode({ 640, 480 }, { 1920, 1040 }, ScalingMode::Stretch, true);
			Assert::AreEqual(0, rect.offset.x);
			Assert::AreEqual(0, rect.offset.y);
			Assert::AreEqual(1920, rect.size.width);
			Assert::AreEqual(1040, rect.size.height);
		}

		TEST_METHOD(TestIntegerUsesTheLargestIntegerFactor)
		{
			auto rect = d2dx::Metrics::GetRenderRectForMode({ 640, 480 }, { 1920, 1080 }, ScalingMode::Integer, true);
			Assert::AreEqual(1280, rect.size.width);
			Assert::AreEqual(960, rect.size.height);
			Assert::AreEqual(320, rect.offset.x);
			Assert::AreEqual(60, rect.offset.y);
		}

		TEST_METHOD(TestIntegerFallsBackWhenTheGameIsLargerThanTheDisplay)
		{
			auto rect = d2dx::Metrics::GetRenderRectForMode({ 1920, 1080 }, { 1280, 720 }, ScalingMode::Integer, true);
			Assert::IsTrue(rect.size.width > 0 && rect.size.height > 0);
			Assert::IsTrue(rect.offset.x >= 0 && rect.offset.y >= 0);
			Assert::IsTrue(rect.offset.x + rect.size.width <= 1280);
			Assert::IsTrue(rect.offset.y + rect.size.height <= 720);
		}

		TEST_METHOD(TestProportionalKeepsTheAspectRatio)
		{
			auto rect = d2dx::Metrics::GetRenderRectForMode({ 640, 480 }, { 1920, 1080 }, ScalingMode::Proportional, true);
			Assert::AreEqual(1440, rect.size.width);
			Assert::AreEqual(1080, rect.size.height);
			Assert::AreEqual(240, rect.offset.x);
			Assert::AreEqual(0, rect.offset.y);
		}

		TEST_METHOD(TestAllModesStayInsideTheDisplay)
		{
			const Size games[] = { { 640, 480 }, { 960, 540 }, { 1280, 720 }, { 1068, 600 } };
			for (const Size& game : games)
			{
				for (int32_t w = 200; w < 2600; w += 37)
				{
					for (int32_t h = 150; h < 1500; h += 41)
					{
						for (int32_t m = 0; m < (int32_t)ScalingMode::Count; ++m)
						{
							auto rect = d2dx::Metrics::GetRenderRectForMode(game, { w, h }, (ScalingMode)m, true);
							Assert::IsTrue(rect.size.width > 0 && rect.size.height > 0);
							Assert::IsTrue(rect.offset.x >= 0 && rect.offset.y >= 0);
							Assert::IsTrue(rect.offset.x + rect.size.width <= w);
							Assert::IsTrue(rect.offset.y + rect.size.height <= h);
						}
					}
				}
			}
		}
	};

	TEST_CLASS(TestMouseMapping)
	{
	public:
		TEST_METHOD(TestGameToDisplayAtIntegerScale)
		{
			const Size game{ 640, 480 };
			const Rect rect{ 160, 60, 1280, 960 };
			auto p = d2dx::Metrics::MapGameToDisplay({ 0, 0 }, game, rect);
			Assert::AreEqual(160, p.x);
			Assert::AreEqual(60, p.y);
			p = d2dx::Metrics::MapGameToDisplay({ 640, 480 }, game, rect);
			Assert::AreEqual(1440, p.x);
			Assert::AreEqual(1020, p.y);
			p = d2dx::Metrics::MapGameToDisplay({ 100, 50 }, game, rect);
			Assert::AreEqual(360, p.x);
			Assert::AreEqual(160, p.y);
		}

		TEST_METHOD(TestDisplayToGameClampsTheMargins)
		{
			const Size game{ 640, 480 };
			const Rect rect{ 160, 60, 1280, 960 };
			auto p = d2dx::Metrics::MapDisplayToGame({ 0, 0 }, game, rect);
			Assert::AreEqual(0, p.x);
			Assert::AreEqual(0, p.y);
			p = d2dx::Metrics::MapDisplayToGame({ 360, 160 }, game, rect);
			Assert::AreEqual(100, p.x);
			Assert::AreEqual(50, p.y);
		}

		TEST_METHOD(APositionPastTheImageStaysInsideTheGame)
		{
			const Size game{ 640, 480 };
			const Rect rect{ 160, 60, 1280, 960 };
			const auto p = d2dx::Metrics::MapDisplayToGame({ 1900, 1070 }, game, rect);
			Assert::AreEqual(639, p.x);
			Assert::AreEqual(479, p.y);
		}

		TEST_METHOD(TestRoundTripStaysInsideTheGame)
		{
			const Size game{ 640, 480 };
			const Rect rects[] = { { 0, 0, 640, 480 }, { 160, 60, 1280, 960 }, { 0, 0, 1920, 1080 }, { 240, 0, 1440, 1080 } };
			for (const Rect& rect : rects)
			{
				for (int32_t x = 0; x < game.width; x += 13)
				{
					for (int32_t y = 0; y < game.height; y += 11)
					{
						auto display = d2dx::Metrics::MapGameToDisplay({ x, y }, game, rect);
						auto back = d2dx::Metrics::MapDisplayToGame(display, game, rect);
						Assert::IsTrue(abs(back.x - x) <= 1);
						Assert::IsTrue(abs(back.y - y) <= 1);
					}
				}
			}
		}
	};

	TEST_CLASS(TestFrameLimiter)
	{
	public:
		TEST_METHOD(AFrameOnTimeWaitsForItsTurn)
		{
			Assert::AreEqual(1100ll, Metrics::GetNextFrameTicks(1000, 1050, 100));
			/* A little late: it goes at once, and the following ones keep the pace. */
			Assert::AreEqual(1100ll, Metrics::GetNextFrameTicks(1000, 1300, 100));
		}

		TEST_METHOD(AFrameFarTooLateDoesNotWait)
		{
			Assert::AreEqual(5000ll, Metrics::GetNextFrameTicks(1000, 5000, 100));
			Assert::AreEqual(5000ll, Metrics::GetNextFrameTicks(0, 5000, 100));
		}
	};

	TEST_CLASS(TestAutoFpsLimit)
	{
	public:
		TEST_METHOD(TestStaysJustUnderTheRefreshRate)
		{
			Assert::AreEqual(117, d2dx::Metrics::ComputeAutoFpsLimit(120));
			Assert::AreEqual(57, d2dx::Metrics::ComputeAutoFpsLimit(60));
			Assert::AreEqual(141, d2dx::Metrics::ComputeAutoFpsLimit(144));
		}

		TEST_METHOD(TestNeverGoesBelowTheFloor)
		{
			Assert::AreEqual(24, d2dx::Metrics::ComputeAutoFpsLimit(25));
			Assert::AreEqual(24, d2dx::Metrics::ComputeAutoFpsLimit(2));
		}
	};
}
