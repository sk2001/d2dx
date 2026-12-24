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
#include "Options.h"
#include "Buffer.h"
#include "Utils.h"

#include "../../thirdparty/toml/toml.h"

using namespace d2dx;

namespace
{
	struct NamedKey
	{
		const char* name;
		int32_t vk;
	};

	const NamedKey namedKeys[] =
	{
		{ "insert", VK_INSERT }, { "delete", VK_DELETE }, { "home", VK_HOME }, { "end", VK_END },
		{ "pageup", VK_PRIOR }, { "pagedown", VK_NEXT }, { "pause", VK_PAUSE }, { "scrolllock", VK_SCROLL },
		{ "printscreen", VK_SNAPSHOT }, { "tab", VK_TAB }, { "space", VK_SPACE }, { "backspace", VK_BACK },
		{ "up", VK_UP }, { "down", VK_DOWN }, { "left", VK_LEFT }, { "right", VK_RIGHT },
	};

	bool ParseHotkey(const char* text, Hotkey* hotkey)
	{
		Hotkey result;
		bool hasKey = false;

		std::string token;
		const std::string full = std::string(text) + "+";

		for (char c : full)
		{
			if (c != '+')
			{
				if (c != ' ')
				{
					token += (char)tolower((unsigned char)c);
				}
				continue;
			}

			if (token.empty())
			{
				return false;
			}

			if (token == "ctrl" || token == "control")
			{
				result.ctrl = true;
			}
			else if (token == "alt")
			{
				result.alt = true;
			}
			else if (token == "shift")
			{
				result.shift = true;
			}
			else if (hasKey)
			{
				return false; /* only one non-modifier key */
			}
			else
			{
				int32_t vk = 0;

				if (token.size() >= 2 && token[0] == 'f' && isdigit((unsigned char)token[1]))
				{
					const int32_t n = atoi(token.c_str() + 1);
					if (n >= 1 && n <= 24)
					{
						vk = VK_F1 + n - 1;
					}
				}
				else if (token.size() == 1 && (isalpha((unsigned char)token[0]) || isdigit((unsigned char)token[0])))
				{
					vk = toupper((unsigned char)token[0]);
				}
				else
				{
					for (const NamedKey& key : namedKeys)
					{
						if (token == key.name)
						{
							vk = key.vk;
						}
					}
				}

				if (vk == 0)
				{
					return false;
				}

				result.vk = vk;
				hasKey = true;
			}

			token.clear();
		}

		if (!hasKey)
		{
			return false;
		}

		*hotkey = result;
		return true;
	}

	std::string FormatHotkey(const Hotkey& hotkey)
	{
		std::string text;

		if (hotkey.ctrl) text += "ctrl+";
		if (hotkey.alt) text += "alt+";
		if (hotkey.shift) text += "shift+";

		if (hotkey.vk >= VK_F1 && hotkey.vk <= VK_F24)
		{
			text += "f" + std::to_string(hotkey.vk - VK_F1 + 1);
			return text;
		}

		for (const NamedKey& key : namedKeys)
		{
			if (key.vk == hotkey.vk)
			{
				return text + key.name;
			}
		}

		text += (char)tolower(hotkey.vk);
		return text;
	}
}

Options::Options()
{
}

Options::~Options() noexcept
{
}

_Use_decl_annotations_
void Options::ApplyCfg(
	const char* cfg)
{
	auto cfgLen = strlen(cfg);

	if (cfgLen > 65536)
	{
		D2DX_FATAL_ERROR("Configuration file size limit exceeded.");
	}

	Buffer<char> cfgTemp{ cfgLen + 1, true };
	Buffer<char> errorMsg{ 1024, true };

	strcpy_s(cfgTemp.items, cfgTemp.capacity, cfg);

	auto root = toml_parse(cfgTemp.items, errorMsg.items, errorMsg.capacity);

	if (!root)
	{
		return;
	}

	toml_table_t* optouts = toml_table_in(root, "optouts");

	if (optouts)
	{
		toml_datum_t datum;

#define READ_OPTOUTS_FLAG(flag, cfgStringName) \
	datum = toml_bool_in(optouts, cfgStringName); \
	if (datum.ok) \
	{ \
		SetFlag(flag, datum.u.b); \
	}

		READ_OPTOUTS_FLAG(OptionsFlag::NoClipCursor, "noclipcursor");
		READ_OPTOUTS_FLAG(OptionsFlag::NoFpsFix, "nofpsfix");
		READ_OPTOUTS_FLAG(OptionsFlag::NoResMod, "noresmod");
		READ_OPTOUTS_FLAG(OptionsFlag::NoWide, "nowide");
		READ_OPTOUTS_FLAG(OptionsFlag::NoLogo, "nologo");
		READ_OPTOUTS_FLAG(OptionsFlag::NoVSync, "novsync");
		READ_OPTOUTS_FLAG(OptionsFlag::NoAntiAliasing, "noaa");
		READ_OPTOUTS_FLAG(OptionsFlag::NoCompatModeFix, "nocompatmodefix");
		READ_OPTOUTS_FLAG(OptionsFlag::NoTitleChange, "notitlechange");
		READ_OPTOUTS_FLAG(OptionsFlag::NoMotionPrediction, "nomotionprediction");

#undef READ_OPTOUTS_FLAG
	}

	auto game = toml_table_in(root, "game");

	if (game)
	{
		auto gameSize = toml_array_in(game, "size");
		if (gameSize)
		{
			auto w = toml_int_at(gameSize, 0);
			auto h = toml_int_at(gameSize, 1);

			if (w.ok && h.ok)
			{
				SetUserSpecifiedGameSize({ (int32_t)w.u.i, (int32_t)h.u.i });
			}
		}

		auto filtering = toml_int_in(game, "filtering");
		if (filtering.ok)
		{
			_filtering = (FilteringOption)filtering.u.i;
		}

		auto scaling = toml_int_in(game, "scaling");
		if (scaling.ok)
		{
			SetScaling((ScalingMode)scaling.u.i);
		}

		auto scanlines = toml_int_in(game, "scanlines");
		if (scanlines.ok)
		{
			SetScanlines((int32_t)scanlines.u.i);
		}

		auto backgroundFpsLimit = toml_int_in(game, "backgroundfpslimit");
		if (backgroundFpsLimit.ok)
		{
			SetBackgroundFpsLimit((int32_t)backgroundFpsLimit.u.i);
		}

		auto fpsLimit = toml_int_in(game, "fpslimit");
		if (fpsLimit.ok)
		{
			SetFpsLimit((int32_t)fpsLimit.u.i);
		}

		auto brightness = toml_int_in(game, "brightness");
		if (brightness.ok)
		{
			SetBrightness((int32_t)brightness.u.i);
		}

		auto contrast = toml_int_in(game, "contrast");
		if (contrast.ok)
		{
			SetContrast((int32_t)contrast.u.i);
		}

		auto oversize = toml_bool_in(game, "oversize");
		if (oversize.ok)
		{
			SetFlag(OptionsFlag::AllowOversize, oversize.u.b);
		}
	}

	auto window = toml_table_in(root, "window");

	if (window)
	{
		auto windowScale = toml_int_in(window, "scale");
		if (windowScale.ok)
		{
			SetWindowScale((int32_t)windowScale.u.i);
		}

		auto windowPosition = toml_array_in(window, "position");
		if (windowPosition)
		{
			auto x = toml_int_at(windowPosition, 0);
			auto y = toml_int_at(windowPosition, 1);
			
			if (x.ok && y.ok)
			{
				SetWindowPosition({ (int32_t)x.u.i, (int32_t)y.u.i });
			}
		}

		auto frameless = toml_bool_in(window, "frameless");
		if (frameless.ok)
		{
			SetFlag(OptionsFlag::Frameless, frameless.u.b);
		}

		auto monitor = toml_int_in(window, "monitor");
		if (monitor.ok)
		{
			_monitor = (int32_t)monitor.u.i;
		}

		auto alwaysOnTop = toml_bool_in(window, "alwaysontop");
		if (alwaysOnTop.ok)
		{
			SetFlag(OptionsFlag::AlwaysOnTop, alwaysOnTop.u.b);
		}

		auto rememberPosition = toml_bool_in(window, "rememberposition");
		if (rememberPosition.ok)
		{
			SetFlag(OptionsFlag::RememberPosition, rememberPosition.u.b);
		}

		auto windowed = toml_bool_in(window, "windowed");
		if (windowed.ok)
		{
			SetFlag(OptionsFlag::Windowed, windowed.u.b);
		}

		auto borderless = toml_bool_in(window, "borderless");
		if (borderless.ok)
		{
			SetFlag(OptionsFlag::Borderless, borderless.u.b);
		}
	}

	auto keys = toml_table_in(root, "keys");

	if (keys)
	{
		const char* names[] = { "menu", "screenshot", "mouselock" };
		for (int32_t i = 0; i < (int32_t)HotkeyAction::Count; ++i)
		{
			auto value = toml_string_in(keys, names[i]);
			if (value.ok)
			{
				SetHotkey((HotkeyAction)i, value.u.s);
				free(value.u.s);
			}
		}
	}

	auto overlay = toml_table_in(root, "overlay");

	if (overlay)
	{
		auto uiScale = toml_int_in(overlay, "uiscale");
		if (uiScale.ok)
		{
			SetUiScale((int32_t)uiScale.u.i);
		}

		auto showFps = toml_bool_in(overlay, "showfps");
		if (showFps.ok)
		{
			SetFlag(OptionsFlag::ShowFps, showFps.u.b);
		}
	}

	auto debug = toml_table_in(root, "debug");

	if (debug)
	{
		auto dumpTextures = toml_bool_in(debug, "dumptextures");
		if (dumpTextures.ok)
		{
			SetFlag(OptionsFlag::DbgDumpTextures, dumpTextures.u.b);
		}
	}

	toml_free(root);
}

_Use_decl_annotations_
void Options::ApplyCommandLine(
	const char* cmdLine)
{
	if (strstr(cmdLine, "-dxnoclipcursor")) SetFlag(OptionsFlag::NoClipCursor, true);
	if (strstr(cmdLine, "-dxnofpsfix")) SetFlag(OptionsFlag::NoFpsFix, true);
	if (strstr(cmdLine, "-dxnoresmod")) SetFlag(OptionsFlag::NoResMod, true);
	if (strstr(cmdLine, "-dxnowide")) SetFlag(OptionsFlag::NoWide, true);
	if (strstr(cmdLine, "-dxnologo")) SetFlag(OptionsFlag::NoLogo, true);
	if (strstr(cmdLine, "-dxnovsync")) SetFlag(OptionsFlag::NoVSync, true);
	if (strstr(cmdLine, "-dxnoaa")) SetFlag(OptionsFlag::NoAntiAliasing, true);
	if (strstr(cmdLine, "-dxnocompatmodefix")) SetFlag(OptionsFlag::NoCompatModeFix, true);
	if (strstr(cmdLine, "-dxnotitlechange")) SetFlag(OptionsFlag::NoTitleChange, true);
	if (strstr(cmdLine, "-dxnomop")) SetFlag(OptionsFlag::NoMotionPrediction, true);
	if (strstr(cmdLine, "-dxwindowed")) SetFlag(OptionsFlag::Windowed, true);
	if (strstr(cmdLine, "-dxborderless")) SetFlag(OptionsFlag::Borderless, true);

	if (strstr(cmdLine, "-dxscale3")) SetWindowScale(3);
	else if (strstr(cmdLine, "-dxscale2")) SetWindowScale(2);

	if (strstr(cmdLine, "-dxdbg_dump_textures")) SetFlag(OptionsFlag::DbgDumpTextures, true);
}

_Use_decl_annotations_
bool Options::GetFlag(
	OptionsFlag flag) const
{
	return (_flags & (1 << (int32_t)flag)) != 0;
}

_Use_decl_annotations_
void Options::SetFlag(
	OptionsFlag flag,
	bool value) 
{
	uint32_t mask = 1 << (int32_t)flag;
	_flags &= ~mask;
	if (value)
	{
		_flags |= mask;
	}
}

int32_t Options::GetWindowScale() const
{
	return _windowScale;
}

void Options::SetWindowScale(
	_In_ int32_t windowScale)
{
	_windowScale = min(3, max(1, windowScale));
}

Offset Options::GetWindowPosition() const
{
	return _windowPosition;
}

void Options::SetWindowPosition(
	_In_ Offset windowPosition)
{
	_windowPosition = { max(-1, windowPosition.x), max(-1, windowPosition.y) };
}

Size Options::GetUserSpecifiedGameSize() const
{
	return _userSpecifiedGameSize;
}

void Options::SetUserSpecifiedGameSize(
	_In_ Size size)
{
	_userSpecifiedGameSize = { max(-1, size.width), max(-1, size.height) };
}

Hotkey Options::GetHotkey(
	_In_ HotkeyAction action) const
{
	return _hotkeys[(int32_t)action];
}

bool Options::SetHotkey(
	_In_ HotkeyAction action,
	_In_z_ const char* text)
{
	Hotkey hotkey;
	if (!ParseHotkey(text, &hotkey))
	{
		return false;
	}

	_hotkeys[(int32_t)action] = hotkey;
	return true;
}

std::string Options::GetHotkeyText(
	_In_ HotkeyAction action) const
{
	return FormatHotkey(_hotkeys[(int32_t)action]);
}

ScalingMode Options::GetScaling() const
{
	return _scaling;
}

void Options::SetScaling(
	_In_ ScalingMode scaling)
{
	_scaling = ((int32_t)scaling >= 0 && (int32_t)scaling < (int32_t)ScalingMode::Count) ? scaling : ScalingMode::Auto;
}

int32_t Options::GetScanlines() const
{
	return _scanlines;
}

void Options::SetScanlines(
	_In_ int32_t scanlines)
{
	_scanlines = min(100, max(0, scanlines));
}

int32_t Options::GetBackgroundFpsLimit() const
{
	return _backgroundFpsLimit;
}

void Options::SetBackgroundFpsLimit(
	_In_ int32_t fpsLimit)
{
	/* Below 30 the game logic itself would start to stall. */
	_backgroundFpsLimit = fpsLimit <= 0 ? 0 : min(240, max(30, fpsLimit));
}

int32_t Options::GetUiScale() const
{
	return _uiScale;
}

void Options::SetUiScale(
	_In_ int32_t uiScale)
{
	_uiScale = uiScale <= 0 ? 0 : min(400, max(50, uiScale));
}

int32_t Options::GetFpsLimit() const
{
	return _fpsLimit;
}

void Options::SetFpsLimit(
	_In_ int32_t fpsLimit)
{
	_fpsLimit = min(1000, max(0, fpsLimit));
}

int32_t Options::GetBrightness() const
{
	return _brightness;
}

void Options::SetBrightness(
	_In_ int32_t brightness)
{
	_brightness = min(50, max(-50, brightness));
}

int32_t Options::GetContrast() const
{
	return _contrast;
}

void Options::SetContrast(
	_In_ int32_t contrast)
{
	_contrast = min(150, max(50, contrast));
}

int32_t Options::GetMonitor() const
{
	return _monitor;
}

void Options::SetMonitor(
	_In_ int32_t monitor)
{
	_monitor = max(0, monitor);
}

void Options::SetFiltering(
	_In_ FilteringOption filtering)
{
	_filtering = ((int32_t)filtering >= 0 && (int32_t)filtering < (int32_t)FilteringOption::Count) ? filtering : FilteringOption::HighQuality;
}

FilteringOption Options::GetFiltering() const
{
	return _filtering;
}
