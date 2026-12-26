#include "pch.h"
#include "Metrics.h"

using namespace d2dx;
using namespace DirectX;

struct MetricsTableEntry final
{
	Size desktopSize;
	Size gameSize;
	Size gameSizeWide;
};

static const struct MetricsTableEntry metricsTable[] =
{
	{
		.desktopSize { 1280, 720 },
		.gameSize { 960, 720 },
		.gameSizeWide { 1280, 720 },
	},
	{
		.desktopSize { 1360, 768 },
		.gameSize { 1024, 768 },
		.gameSizeWide { 1360, 768 },
	},
	{
		.desktopSize { 1366, 768 },
		.gameSize { 1024, 768 },
		.gameSizeWide { 1366, 768 },
	},
	{
		.desktopSize { 1280, 800 },
		.gameSize { 1066, 800 },
		.gameSizeWide { 1280, 800 },
	},
	{
		.desktopSize { 1536, 864 },
		.gameSize { 1152, 864 },
		.gameSizeWide { 1536, 864 },
	},
	{
		.desktopSize { 1440, 900 },
		.gameSize { 1200, 900 },
		.gameSizeWide { 1440, 900 },
	},
	{
		.desktopSize { 1600, 900 },
		.gameSize { 1200, 900 },
		.gameSizeWide { 1600, 900 },
	},
	{
		.desktopSize { 1280, 1024 },
		.gameSize { 640, 480 },
		.gameSizeWide { 640, 512 },
	},
	{
		.desktopSize { 1400, 1050 },
		.gameSize { 700, 525 },
		.gameSizeWide { 700, 525 },
	},
	{
		.desktopSize { 1680, 1050 },
		.gameSize { 700, 525 },
		.gameSizeWide { 840, 525 },
	},
	{
		.desktopSize { 1920, 1080 },
		.gameSize { 720, 540 },
		.gameSizeWide { 960, 540 },
	},
	{
		.desktopSize { 2560, 1080 },
		.gameSize { 720, 540 },
		.gameSizeWide { 960, 540 }, /* note: doesn't cover entire monitor */
	},
	{
		.desktopSize { 2048, 1152 },
		.gameSize { 768, 576 },
		.gameSizeWide { 1024, 576 },
	},
	{
		.desktopSize { 1600, 1200 },
		.gameSize { 800, 600 },
		.gameSizeWide { 800, 600 },
	},
	{
		.desktopSize { 1920, 1200 },
		.gameSize { 800, 600 },
		.gameSizeWide { 960, 600 },
	},
	{
		.desktopSize { 2560, 1440 },
		.gameSize { 960, 720 },
		.gameSizeWide { 1280, 720 },
	},
	{
		.desktopSize { 3440, 1440 },
		.gameSize { 960, 720 },
		.gameSizeWide { 1280, 720 }, /* note: doesn't cover entire monitor */
	},
	{
		.desktopSize { 2048, 1536 },
		.gameSize { 1024, 768 },
		.gameSizeWide { 1024, 768 },
	},
	{
		.desktopSize { 2560, 1600 },
		.gameSize { 710, 532 },
		.gameSizeWide { 852, 532 },
	},
	{
		.desktopSize { 2560, 2048 },
		.gameSize { 852, 640 },
		.gameSizeWide { 852, 682 },
	},
	{
		.desktopSize { 3200, 2048 },
		.gameSize { 852, 640 },
		.gameSizeWide { 1066, 682 },
	},
	{
		.desktopSize { 3840, 2160 },
		.gameSize { 960, 720 },
		.gameSizeWide { 1280, 720 },
	},
	{
		.desktopSize { 4096, 2160 },
		.gameSize { 960, 720 },
		.gameSizeWide { 1364, 720 },
	},
	{
		.desktopSize { 4320, 2160 },
		.gameSize { 960, 720 },
		.gameSizeWide { 1440, 720 },
	},
	{
		.desktopSize { 3200, 2400 },
		.gameSize { 800, 600 },
		.gameSizeWide { 800, 600 },
	},
	{
		.desktopSize { 3840, 2400 },
		.gameSize { 800, 600 },
		.gameSizeWide { 960, 600 },
	},
};

_Use_decl_annotations_
Size d2dx::Metrics::GetSuggestedGameSize(
	Size desktopSize,
	bool wide) noexcept
{
	for (int32_t i = 0; i < ARRAYSIZE(metricsTable); ++i)
	{
		if (metricsTable[i].desktopSize.width == desktopSize.width &&
			metricsTable[i].desktopSize.height == desktopSize.height)
		{
			return wide ? metricsTable[i].gameSizeWide : metricsTable[i].gameSize;
		}
	}

	Size size = { 0, 0 };
	for (int32_t scaleFactor = 1; scaleFactor <= 8; ++scaleFactor)
	{
		size.width = desktopSize.width / scaleFactor;
		size.height = desktopSize.height / scaleFactor;
		if ((desktopSize.height / (scaleFactor + 1)) <= 600)
		{
			break;
		}
	}

	if (size.height > 720)
	{
		const float aspect = (float)desktopSize.width / desktopSize.height;
		size.width = (int32_t)(aspect * 720);
		size.height = 720;
	}

	return size;
}

_Use_decl_annotations_
Rect d2dx::Metrics::GetRenderRect(
	Size gameSize,
	Size desktopSize,
	bool wide) noexcept
{
	int32_t scaleFactor = 1;

	while (
		gameSize.width * (scaleFactor + 1) <= desktopSize.width &&
		gameSize.height * (scaleFactor + 1) <= desktopSize.height)
	{
		++scaleFactor;
	}

	Rect rect
	{
		(desktopSize.width - gameSize.width * scaleFactor) / 2,
		(desktopSize.height - gameSize.height * scaleFactor) / 2,
		gameSize.width * scaleFactor,
		gameSize.height * scaleFactor
	};

	/* Allow for a small amount of black margin on all sides. When more than that,
	   rescale the image with a non-integer factor. */
	if (rect.offset.x < 0 || rect.offset.y < 0 || (rect.offset.x >= 16 && rect.offset.y >= 16))
	{
		float scaleFactorF = (float)desktopSize.width / rect.size.width;
		int32_t scaledHeight = (int32_t)(rect.size.height * scaleFactorF);

		/* Keep the margins symmetric: same parity as the desktop height. */
		if (((desktopSize.height - scaledHeight) & 1) && scaledHeight < desktopSize.height)
		{
			++scaledHeight;
		}
		rect.offset.x = 0;
		rect.offset.y = (desktopSize.height - scaledHeight) / 2;

		/* Integer division rounds towards zero: make sure an overflow of a single pixel is not mistaken for a fit. */
		if (scaledHeight > desktopSize.height)
		{
			rect.offset.y = -1;
		}
		rect.size.width = desktopSize.width;
		rect.size.height = scaledHeight;

		if (rect.offset.x < 0 || rect.offset.y < 0)
		{
			const float marginScaleFactor = (float)desktopSize.height / rect.size.height;
			int32_t scaledWidth = (int32_t)(rect.size.width * marginScaleFactor);

			/* Keep the margins symmetric: same parity as the desktop width. */
			if (((desktopSize.width - scaledWidth) & 1) && scaledWidth < desktopSize.width)
			{
				++scaledWidth;
			}
			rect.offset.x = (desktopSize.width - scaledWidth) / 2;
			rect.offset.y = 0;
			rect.size.width = scaledWidth;
			rect.size.height = desktopSize.height;
		}
	}

	assert(
		rect.offset.x >= 0 &&
		rect.offset.y >= 0 &&
		rect.size.width > 0 &&
		rect.size.height > 0 &&
		(rect.offset.x + rect.size.width) <= desktopSize.width &&
		(rect.offset.y + rect.size.height) <= desktopSize.height);

	return rect;
}

_Use_decl_annotations_
Rect d2dx::Metrics::GetRenderRectForMode(
	Size gameSize,
	Size displaySize,
	ScalingMode mode,
	bool wide) noexcept
{
	if (mode == ScalingMode::Stretch)
	{
		return { 0, 0, displaySize.width, displaySize.height };
	}

	if (mode == ScalingMode::Integer)
	{
		const int32_t scaleFactor = min(displaySize.width / gameSize.width, displaySize.height / gameSize.height);

		if (scaleFactor >= 1)
		{
			const int32_t width = gameSize.width * scaleFactor;
			const int32_t height = gameSize.height * scaleFactor;
			return { (displaySize.width - width) / 2, (displaySize.height - height) / 2, width, height };
		}

		/* The game is larger than the display: an integer scale is impossible, fit it instead. */
		mode = ScalingMode::Proportional;
	}

	if (mode == ScalingMode::Proportional)
	{
		const float scale = min((float)displaySize.width / gameSize.width, (float)displaySize.height / gameSize.height);
		int32_t width = min(displaySize.width, max(1, (int32_t)(gameSize.width * scale)));
		int32_t height = min(displaySize.height, max(1, (int32_t)(gameSize.height * scale)));

		/* Keep the margins symmetric: same parity as the display size. */
		if (((displaySize.width - width) & 1) && width < displaySize.width)
		{
			++width;
		}

		if (((displaySize.height - height) & 1) && height < displaySize.height)
		{
			++height;
		}

		return { (displaySize.width - width) / 2, (displaySize.height - height) / 2, width, height };
	}

	return GetRenderRect(gameSize, displaySize, wide);
}

Buffer<Size> d2dx::Metrics::GetStandardDesktopSizes() noexcept
{
	Buffer<Size> standardDesktopSizes(ARRAYSIZE(metricsTable));

	for (int32_t i = 0; i < ARRAYSIZE(metricsTable); ++i)
	{
		standardDesktopSizes.items[i] = metricsTable[i].desktopSize;
	}

	return standardDesktopSizes;
}

int64_t d2dx::Metrics::GetNextFrameTicks(
	int64_t previousTicks,
	int64_t now,
	int64_t period) noexcept
{
	/* At the start, and after a frame far too late, there is nothing to wait for or to catch up:
	   waiting a whole period more would only make a slow frame slower. */
	if (previousTicks == 0 || now > previousTicks + period * 4)
	{
		return now;
	}

	return previousTicks + period;
}

int32_t d2dx::Metrics::ComputeAutoFpsLimit(
	int32_t refreshRate) noexcept
{
	return max(24, refreshRate - 3);
}

_Use_decl_annotations_
Offset d2dx::Metrics::MapGameToDisplay(
	Offset gamePos,
	Size gameSize,
	Rect renderRect) noexcept
{
	const float scaleX = (float)renderRect.size.width / gameSize.width;
	const float scaleY = (float)renderRect.size.height / gameSize.height;

	return {
		(int32_t)(gamePos.x * scaleX + renderRect.offset.x),
		(int32_t)(gamePos.y * scaleY + renderRect.offset.y) };
}

_Use_decl_annotations_
Offset d2dx::Metrics::MapDisplayToGame(
	Offset displayPos,
	Size gameSize,
	Rect renderRect) noexcept
{
	const float scaleX = (float)renderRect.size.width / gameSize.width;
	const float scaleY = (float)renderRect.size.height / gameSize.height;

	/* Kept inside the game: it reacts badly to a position outside of its resolution. */
	return {
		min((int32_t)(max(0.0f, displayPos.x - (float)renderRect.offset.x) / scaleX), gameSize.width - 1),
		min((int32_t)(max(0.0f, displayPos.y - (float)renderRect.offset.y) / scaleY), gameSize.height - 1) };
}
