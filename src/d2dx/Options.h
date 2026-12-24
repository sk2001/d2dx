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

#include "Types.h"

namespace d2dx
{
	enum class OptionsFlag
	{
		NoClipCursor,
		NoFpsFix,
		NoResMod,
		NoWide,
		NoLogo,
		NoAntiAliasing,
		NoCompatModeFix,
		NoTitleChange,
		NoVSync,
		NoMotionPrediction,

		DbgDumpTextures,

		Frameless,
		Windowed,
		Borderless,
		AllowOversize,
		ShowFps,
		RememberPosition,
		AlwaysOnTop,

		Count
	};

	enum class FilteringOption
	{
		HighQuality = 0,
		Bilinear = 1,
		CatmullRom = 2,
		Auto = 3,
		Count = 4
	};

	class Options final
	{
	public:
		Options();
		~Options() noexcept;

		void ApplyCfg(
			_In_z_ const char* cfg);

		void ApplyCommandLine(
			_In_z_ const char* cmdLine);

		bool GetFlag(
			_In_ OptionsFlag flag) const;

		void SetFlag(
			_In_ OptionsFlag flag,
			_In_ bool value);

		int32_t GetWindowScale() const;

		void SetWindowScale(
			_In_ int32_t zoomLevel);

		Offset GetWindowPosition() const;

		void SetWindowPosition(
			_In_ Offset windowPosition);

		Size GetUserSpecifiedGameSize() const;

		void SetUserSpecifiedGameSize(
			_In_ Size size);

		FilteringOption GetFiltering() const;

		int32_t GetMonitor() const;

		int32_t GetFpsLimit() const;

		void SetFpsLimit(
			_In_ int32_t fpsLimit);

		/* Percent, -50 to 50. */
		int32_t GetBrightness() const;

		void SetBrightness(
			_In_ int32_t brightness);

		/* Percent, 50 to 150. */
		int32_t GetContrast() const;

		void SetContrast(
			_In_ int32_t contrast);

		void SetMonitor(
			_In_ int32_t monitor);

		void SetFiltering(
			_In_ FilteringOption filtering);

	private:
		uint32_t _flags = 0;
		int32_t _windowScale = 1;
		Offset _windowPosition{ -1, -1 };
		Size _userSpecifiedGameSize{ -1, -1 };
		FilteringOption _filtering{ FilteringOption::HighQuality };
		int32_t _monitor = 0;
		int32_t _fpsLimit = 0;
		int32_t _brightness = 0;
		int32_t _contrast = 100;
	};
}