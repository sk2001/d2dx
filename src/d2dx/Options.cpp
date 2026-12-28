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

#include <algorithm>
#include <climits>
#include <cstring>

#include "../../thirdparty/tomlc17/src/tomlc17.h"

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

	/* As written in the cfg file, in the order of the Language enum. */
	const char* const languageCodes[(int32_t)Language::Count] = { "en", "fr" };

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
	for (OptionsFlag flag : {
		OptionsFlag::Frameless, OptionsFlag::Borderless, OptionsFlag::RememberPosition,
		OptionsFlag::AllowOversize, OptionsFlag::SmoothTextures,
		OptionsFlag::ShowFps, OptionsFlag::FpsGraph, OptionsFlag::NoClipCursor, OptionsFlag::HitchLog })
	{
		SetFlag(flag, true);
	}
}

Options::~Options() noexcept
{
}

namespace
{
	/* Every setting stored in d2dx.cfg is described once, here. The table drives reading the file, writing it
	   (ToCfgText) and the command line switches. */
	enum class Kind
	{
		Flag,
		Int,
		Pair,
		Hotkey,
		Language,
	};

	struct OptionDesc final
	{
		const char* section;
		const char* key;
		Kind kind;

		OptionsFlag flag;
		int32_t (*getInt)(const Options&);
		void (*setInt)(Options&, int32_t);
		void (*getPair)(const Options&, int32_t*);
		void (*setPair)(Options&, int32_t, int32_t);
		HotkeyAction hotkey;

		const char* commandLine; /* switch that sets the flag, or nullptr */
		bool saved;              /* written by ToCfgText */
	};

#define FLAG_OPTION(section, key, flag, commandLine, saved) \
	{ section, key, Kind::Flag, flag, nullptr, nullptr, nullptr, nullptr, HotkeyAction::Menu, commandLine, saved }

#define INT_OPTION(section, key, getter, setter) \
	{ section, key, Kind::Int, OptionsFlag::Count, \
		[](const Options& o) -> int32_t { return (int32_t)(getter); }, \
		[](Options& o, int32_t v) { setter; }, \
		nullptr, nullptr, HotkeyAction::Menu, nullptr, true }

#define PAIR_OPTION(section, key, getter, setter) \
	{ section, key, Kind::Pair, OptionsFlag::Count, nullptr, nullptr, \
		[](const Options& o, int32_t* v) { getter; }, \
		[](Options& o, int32_t a, int32_t b) { setter; }, \
		HotkeyAction::Menu, nullptr, true }

#define HOTKEY_OPTION(key, action) \
	{ "keys", key, Kind::Hotkey, OptionsFlag::Count, nullptr, nullptr, nullptr, nullptr, action, nullptr, true }

#define LANGUAGE_OPTION(section, key) \
	{ section, key, Kind::Language, OptionsFlag::Count, nullptr, nullptr, nullptr, nullptr, HotkeyAction::Menu, nullptr, true }

	const OptionDesc optionTable[] =
	{
		INT_OPTION("window", "scale", o.GetWindowScale(), o.SetWindowScale(v)),
		PAIR_OPTION("window", "position", { v[0] = o.GetWindowPosition().x; v[1] = o.GetWindowPosition().y; }, o.SetWindowPosition({ a, b })),
		FLAG_OPTION("window", "frameless", OptionsFlag::Frameless, nullptr, true),
		FLAG_OPTION("window", "windowed", OptionsFlag::Windowed, "-dxwindowed", true),
		FLAG_OPTION("window", "borderless", OptionsFlag::Borderless, "-dxborderless", true),
		INT_OPTION("window", "monitor", o.GetMonitor(), o.SetMonitor(v)),
		FLAG_OPTION("window", "alwaysontop", OptionsFlag::AlwaysOnTop, nullptr, true),
		FLAG_OPTION("window", "rememberposition", OptionsFlag::RememberPosition, nullptr, true),

		PAIR_OPTION("game", "size", { v[0] = o.GetUserSpecifiedGameSize().width; v[1] = o.GetUserSpecifiedGameSize().height; }, o.SetUserSpecifiedGameSize({ a, b })),
		INT_OPTION("game", "filtering", o.GetFiltering(), o.SetFiltering((FilteringOption)v)),
		FLAG_OPTION("game", "oversize", OptionsFlag::AllowOversize, nullptr, true),
		FLAG_OPTION("game", "smoothtextures", OptionsFlag::SmoothTextures, "-dxsmoothtextures", true),
		INT_OPTION("game", "fpslimit", o.GetFpsLimit(), o.SetFpsLimit(v)),
		FLAG_OPTION("game", "autofpslimit", OptionsFlag::AutoFpsLimit, nullptr, true),
		INT_OPTION("game", "backgroundfpslimit", o.GetBackgroundFpsLimit(), o.SetBackgroundFpsLimit(v)),
		INT_OPTION("game", "scaling", o.GetScaling(), o.SetScaling((ScalingMode)v)),
		INT_OPTION("game", "sharpness", o.GetSharpness(), o.SetSharpness(v)),
		INT_OPTION("game", "scanlines", o.GetScanlines(), o.SetScanlines(v)),
		INT_OPTION("game", "brightness", o.GetBrightness(), o.SetBrightness(v)),
		INT_OPTION("game", "contrast", o.GetContrast(), o.SetContrast(v)),
		FLAG_OPTION("game", "hitchlog", OptionsFlag::HitchLog, nullptr, true),
		FLAG_OPTION("game", "transparentpanels", OptionsFlag::TransparentPanels, nullptr, true),
		FLAG_OPTION("game", "loadfarrooms", OptionsFlag::LoadFarRooms, nullptr, true),
		FLAG_OPTION("game", "stalllog", OptionsFlag::StallLog, nullptr, true),

		HOTKEY_OPTION("menu", HotkeyAction::Menu),
		HOTKEY_OPTION("screenshot", HotkeyAction::Screenshot),
		HOTKEY_OPTION("mouselock", HotkeyAction::MouseLock),

		LANGUAGE_OPTION("overlay", "language"),
		INT_OPTION("overlay", "uiscale", o.GetUiScale(), o.SetUiScale(v)),
		FLAG_OPTION("overlay", "showfps", OptionsFlag::ShowFps, nullptr, true),
		FLAG_OPTION("overlay", "fpsgraph", OptionsFlag::FpsGraph, nullptr, true),
		PAIR_OPTION("overlay", "fpsposition", { v[0] = o.GetFpsPosition().x; v[1] = o.GetFpsPosition().y; }, o.SetFpsPosition({ a, b })),

		FLAG_OPTION("optouts", "noclipcursor", OptionsFlag::NoClipCursor, "-dxnoclipcursor", true),
		FLAG_OPTION("optouts", "nofpsfix", OptionsFlag::NoFpsFix, "-dxnofpsfix", true),
		FLAG_OPTION("optouts", "noresmod", OptionsFlag::NoResMod, "-dxnoresmod", true),
		FLAG_OPTION("optouts", "nowide", OptionsFlag::NoWide, "-dxnowide", true),
		FLAG_OPTION("optouts", "novsync", OptionsFlag::NoVSync, "-dxnovsync", true),
		FLAG_OPTION("optouts", "noaa", OptionsFlag::NoAntiAliasing, "-dxnoaa", true),
		FLAG_OPTION("optouts", "nocompatmodefix", OptionsFlag::NoCompatModeFix, "-dxnocompatmodefix", true),
		FLAG_OPTION("optouts", "notitlechange", OptionsFlag::NoTitleChange, "-dxnotitlechange", true),
		FLAG_OPTION("optouts", "nomotionprediction", OptionsFlag::NoMotionPrediction, "-dxnomop", true),

		FLAG_OPTION("debug", "dumptextures", OptionsFlag::DbgDumpTextures, "-dxdbg_dump_textures", false),
	};

#undef FLAG_OPTION
#undef INT_OPTION
#undef PAIR_OPTION
#undef HOTKEY_OPTION
#undef LANGUAGE_OPTION

	/* Order in which the sections are written. */
	const char* const sectionOrder[] = { "window", "game", "keys", "overlay", "optouts" };

	int32_t ClampToInt32(int64_t value)
	{
		return (int32_t)min((int64_t)INT32_MAX, max((int64_t)INT32_MIN, value));
	}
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

	toml_result_t result = toml_parse(cfg, (int)cfgLen);

	if (!result.ok)
	{
		toml_free(result);
		return;
	}

	for (const OptionDesc& desc : optionTable)
	{
		toml_datum_t table = toml_get(result.toptab, desc.section);

		if (table.type != TOML_TABLE)
		{
			continue;
		}

		toml_datum_t value = toml_get(table, desc.key);

		switch (desc.kind)
		{
		case Kind::Flag:
		{
			if (value.type == TOML_BOOLEAN)
			{
				SetFlag(desc.flag, value.u.boolean);
			}
			break;
		}
		case Kind::Int:
		{
			if (value.type == TOML_INT64)
			{
				desc.setInt(*this, ClampToInt32(value.u.int64));
			}
			break;
		}
		case Kind::Pair:
		{
			if (value.type == TOML_ARRAY && value.u.arr.size >= 2 &&
				value.u.arr.elem[0].type == TOML_INT64 &&
				value.u.arr.elem[1].type == TOML_INT64)
			{
				desc.setPair(*this, ClampToInt32(value.u.arr.elem[0].u.int64), ClampToInt32(value.u.arr.elem[1].u.int64));
			}
			break;
		}
		case Kind::Hotkey:
		{
			if (value.type == TOML_STRING)
			{
				SetHotkey(desc.hotkey, value.u.s);
			}
			break;
		}
		case Kind::Language:
		{
			for (int32_t i = 0; value.type == TOML_STRING && i < (int32_t)Language::Count; ++i)
			{
				if (strcmp(value.u.s, languageCodes[i]) == 0)
				{
					SetLanguage((Language)i);
				}
			}
			break;
		}
		}
	}

	toml_free(result);
}

_Use_decl_annotations_
std::string Options::ToCfgText(
	int32_t windowMode) const
{
	std::string text =
		"#\r\n"
		"# D2DX configuration, saved by D2DX (in-game menu, CTRL-F1 by default).\r\n"
		"# See d2dx-defaults.cfg for a description of every setting.\r\n"
		"#\r\n";

	for (const char* section : sectionOrder)
	{
		text += std::string("\r\n[") + section + "]\r\n";

		for (const OptionDesc& desc : optionTable)
		{
			if (!desc.saved || strcmp(desc.section, section) != 0)
			{
				continue;
			}

			text += std::string(desc.key) + "=";

			switch (desc.kind)
			{
			case Kind::Flag:
			{
				bool value = GetFlag(desc.flag);

				/* The window mode, when known, takes precedence over the start-up flags. */
				if (windowMode >= 0 && desc.flag == OptionsFlag::Windowed)
				{
					value = windowMode != 2;
				}
				else if (windowMode >= 0 && desc.flag == OptionsFlag::Borderless && windowMode != 2)
				{
					value = windowMode == 1;
				}

				text += value ? "true" : "false";
				break;
			}
			case Kind::Int:
				text += std::to_string(desc.getInt(*this));
				break;
			case Kind::Pair:
			{
				int32_t value[2] = { 0, 0 };
				desc.getPair(*this, value);
				text += "[" + std::to_string(value[0]) + "," + std::to_string(value[1]) + "]";
				break;
			}
			case Kind::Hotkey:
				text += "\"" + GetHotkeyText(desc.hotkey) + "\"";
				break;
			case Kind::Language:
				text += std::string("\"") + languageCodes[(int32_t)_language] + "\"";
				break;
			}

			text += "\r\n";
		}
	}

	return text;
}

_Use_decl_annotations_
void Options::ApplyCommandLine(
	const char* cmdLine)
{
	for (const OptionDesc& desc : optionTable)
	{
		if (desc.kind == Kind::Flag && desc.commandLine && strstr(cmdLine, desc.commandLine))
		{
			SetFlag(desc.flag, true);
		}
	}

	if (strstr(cmdLine, "-dxscale3")) SetWindowScale(3);
	else if (strstr(cmdLine, "-dxscale2")) SetWindowScale(2);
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

HotkeyResult Options::AssignHotkey(
	_In_ HotkeyAction action,
	_In_ const Hotkey& hotkey)
{
	/* The key is supported if its text reads back as the same key. Alt+F4 belongs to Windows. */
	Hotkey parsed;
	if (!ParseHotkey(FormatHotkey(hotkey).c_str(), &parsed) || parsed.vk != hotkey.vk ||
		(hotkey.alt && hotkey.vk == VK_F4))
	{
		return HotkeyResult::Unsupported;
	}

	const bool typingKey =
		(hotkey.vk >= 'A' && hotkey.vk <= 'Z') || (hotkey.vk >= '0' && hotkey.vk <= '9') ||
		hotkey.vk == VK_SPACE || hotkey.vk == VK_TAB || hotkey.vk == VK_BACK || hotkey.vk == VK_DELETE ||
		(hotkey.vk >= VK_LEFT && hotkey.vk <= VK_DOWN);

	if (typingKey && !hotkey.ctrl && !hotkey.alt)
	{
		return HotkeyResult::NeedsModifier;
	}

	for (int32_t i = 0; i < (int32_t)HotkeyAction::Count; ++i)
	{
		const Hotkey& other = _hotkeys[i];

		if (i != (int32_t)action && other.vk == hotkey.vk && other.ctrl == hotkey.ctrl &&
			other.alt == hotkey.alt && other.shift == hotkey.shift)
		{
			return HotkeyResult::Conflict;
		}
	}

	_hotkeys[(int32_t)action] = hotkey;
	return HotkeyResult::Ok;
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

int32_t Options::GetSharpness() const
{
	return _sharpness;
}

void Options::SetSharpness(
	_In_ int32_t sharpness)
{
	_sharpness = min(100, max(0, sharpness));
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

Offset Options::GetFpsPosition() const
{
	return _fpsPosition;
}

void Options::SetFpsPosition(
	_In_ Offset position)
{
	_fpsPosition = { min(1000, max(-1, position.x)), min(1000, max(-1, position.y)) };
}

Language Options::GetLanguage() const
{
	return _language;
}

void Options::SetLanguage(
	_In_ Language language)
{
	_language = ((int32_t)language >= 0 && (int32_t)language < (int32_t)Language::Count) ? language : Language::English;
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
