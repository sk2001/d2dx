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

#include <string>

namespace d2dx
{
	enum class OptionsFlag
	{
		NoClipCursor,
		NoFpsFix,
		NoResMod,
		NoAntiAliasing,
		NoCompatModeFix,
		NoTitleChange,
		NoVSync,
		NoMotionPrediction,

		DbgDumpTextures,

		SmoothTextures, /* textures smoothed with Scale2x and rendering at twice the size */

		Frameless,
		Windowed,
		Borderless,
		AllowOversize,
		ShowFps,
		RememberPosition,
		AlwaysOnTop,
		AutoFpsLimit,
		FpsGraph,
		HitchLog, /* d2dx_hitches.txt, see FrameMonitor */
		TransparentPanels, /* the built-in resolution mod leaves the world visible around the panels */
		LoadFarRooms, /* the built-in resolution mod draws the map that a large screen shows */
		StallLog, /* its STALL lines, which suspend the game thread */

		Count
	};

	struct Hotkey final
	{
		bool ctrl = false;
		bool alt = false;
		bool shift = false;
		int32_t vk = 0;
	};

	enum class HotkeyAction
	{
		Menu = 0,
		Screenshot = 1,
		MouseLock = 2,
		Count = 3
	};

	enum class HotkeyResult
	{
		Ok,
		Unsupported,
		NeedsModifier,
		Conflict
	};

	enum class FilteringOption
	{
		HighQuality = 0,
		Bilinear = 1,
		CatmullRom = 2,
		Auto = 3,
		Xbr = 4,
		Fsr = 5,
		Xbrz = 6,
		Crt = 7,
		ScaleFx = 8,
		Anime4k = 9,
		Anime4kL = 10,
		ArtCnn = 11,
		Nnedi3 = 12,
		Count = 13
	};

	/* Language of the menu and of its notices. */
	enum class Language
	{
		English = 0,
		French = 1,
		Count = 2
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

		/* Describes every saved setting in cfg format. A windowMode of 0, 1 or 2 (framed window, borderless
		   window, fullscreen) overrides the windowed and borderless start-up flags; -1 keeps them as they are. */
		std::string ToCfgText(
			_In_ int32_t windowMode = -1) const;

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

		Hotkey GetHotkey(
			_In_ HotkeyAction action) const;

		/* Parses text such as "ctrl+f1". Returns false (and changes nothing) if the text is invalid. */
		bool SetHotkey(
			_In_ HotkeyAction action,
			_In_z_ const char* text);

		/* For a key pressed by the player. Unlike SetHotkey, refuses keys the game needs and keys already in use.
		   Nothing changes unless the result is Ok. */
		HotkeyResult AssignHotkey(
			_In_ HotkeyAction action,
			_In_ const Hotkey& hotkey);

		std::string GetHotkeyText(
			_In_ HotkeyAction action) const;

		ScalingMode GetScaling() const;

		void SetScaling(
			_In_ ScalingMode scaling);

		/* Percent, 0 to 100. */
		int32_t GetSharpness() const;

		void SetSharpness(
			_In_ int32_t sharpness);

		int32_t GetScanlines() const;

		void SetScanlines(
			_In_ int32_t scanlines);

		/* 0 = disabled, otherwise 30 to 240. */
		int32_t GetBackgroundFpsLimit() const;

		void SetBackgroundFpsLimit(
			_In_ int32_t fpsLimit);

		/* Percent. 0 = automatic, otherwise 50 to 400. */
		int32_t GetUiScale() const;

		void SetUiScale(
			_In_ int32_t uiScale);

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

		/* Place of the FPS counter, in thousandths of the free space of the screen on each axis, so that it stays
		   in the same corner at any resolution. -1 on an axis means the default place (top left). */
		Offset GetFpsPosition() const;

		void SetFpsPosition(
			_In_ Offset position);

		Language GetLanguage() const;

		void SetLanguage(
			_In_ Language language);

		void SetMonitor(
			_In_ int32_t monitor);

		void SetFiltering(
			_In_ FilteringOption filtering);

	private:
		uint32_t _flags = 0;
		int32_t _windowScale = 2;
		Offset _windowPosition{ -1, -1 };
		Size _userSpecifiedGameSize{ 1068, 600 };
		FilteringOption _filtering{ FilteringOption::Anime4k };
		int32_t _monitor = 0;
		int32_t _fpsLimit = 25;	/* the rate of the game logic */
		ScalingMode _scaling = ScalingMode::Proportional;
		int32_t _scanlines = 0;
		int32_t _sharpness = 0;
		int32_t _backgroundFpsLimit = 30;
		int32_t _uiScale = 97;
		Hotkey _hotkeys[(int32_t)HotkeyAction::Count] =
		{
			{ true, false, false, VK_F1 },
			{ true, false, false, VK_F12 },
			{ true, false, false, VK_F2 },
		};
		int32_t _brightness = 9;
		int32_t _contrast = 120;
		Offset _fpsPosition{ 0, 0 };
		Language _language = Language::English;
	};
}