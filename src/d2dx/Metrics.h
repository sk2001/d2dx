#pragma once

#include "Buffer.h"
#include "Types.h"

namespace d2dx
{
	namespace Metrics
	{
		Size GetSuggestedGameSize(
			_In_ Size desktopSize,
			_In_ bool wide) noexcept;
		
		Rect GetRenderRect(
			_In_ Size gameSize,
			_In_ Size desktopSize,
			_In_ bool wide) noexcept;
		
		/* Like GetRenderRect, but with an explicit scaling mode. */
		Rect GetRenderRectForMode(
			_In_ Size gameSize,
			_In_ Size displaySize,
			_In_ ScalingMode mode,
			_In_ bool wide) noexcept;

		/* When the frame rate limiter lets the next frame go, in ticks of the clock. */
		int64_t GetNextFrameTicks(
			_In_ int64_t previousTicks,
			_In_ int64_t now,
			_In_ int64_t period) noexcept;

		/* Frame-rate cap that stays just under the refresh rate of the display (refresh rate - 3, at least 24),
		   so that frames are never queued up behind the display. */
		int32_t ComputeAutoFpsLimit(
			_In_ int32_t refreshRate) noexcept;

		/* Converts a position in the game image to a position on the display. */
		Offset MapGameToDisplay(
			_In_ Offset gamePos,
			_In_ Size gameSize,
			_In_ Rect renderRect) noexcept;

		/* Converts a position on the display to a position in the game image.
		   Positions in the margins around the image are clamped to the left and top edges. */
		Offset MapDisplayToGame(
			_In_ Offset displayPos,
			_In_ Size gameSize,
			_In_ Rect renderRect) noexcept;

		Buffer<Size> GetStandardDesktopSizes() noexcept;
	}
}
