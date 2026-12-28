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
#include "../d2dx/Options.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace d2dx;

namespace d2dxtests
{
	TEST_CLASS(TestOptions)
	{
	public:
		TEST_METHOD(TestDefaults)
		{
			Options options;
			Assert::AreEqual(2, options.GetWindowScale());
			Assert::AreEqual(-1, options.GetWindowPosition().x);
			Assert::AreEqual(-1, options.GetWindowPosition().y);
			Assert::AreEqual(1068, options.GetUserSpecifiedGameSize().width);
			Assert::AreEqual(0, options.GetMonitor());
			Assert::AreEqual(0, options.GetFpsLimit());
			Assert::AreEqual(9, options.GetBrightness());
			Assert::AreEqual(120, options.GetContrast());
			Assert::IsTrue(options.GetFiltering() == FilteringOption::Anime4k);
			Assert::IsTrue(options.GetFlag(OptionsFlag::Borderless));
			Assert::IsFalse(options.GetFlag(OptionsFlag::NoVSync));
		}

		TEST_METHOD(TestSetFlag)
		{
			Options options;
			options.SetFlag(OptionsFlag::ShowFps, true);
			Assert::IsTrue(options.GetFlag(OptionsFlag::ShowFps));
			Assert::IsFalse(options.GetFlag(OptionsFlag::AlwaysOnTop));
			options.SetFlag(OptionsFlag::ShowFps, false);
			Assert::IsFalse(options.GetFlag(OptionsFlag::ShowFps));
		}

		TEST_METHOD(TestSettersClamp)
		{
			Options options;

			options.SetWindowScale(9);
			Assert::AreEqual(3, options.GetWindowScale());
			options.SetWindowScale(0);
			Assert::AreEqual(1, options.GetWindowScale());

			options.SetFpsLimit(-5);
			Assert::AreEqual(0, options.GetFpsLimit());
			options.SetFpsLimit(5000);
			Assert::AreEqual(1000, options.GetFpsLimit());

			options.SetBrightness(-999);
			Assert::AreEqual(-50, options.GetBrightness());
			options.SetBrightness(999);
			Assert::AreEqual(50, options.GetBrightness());

			options.SetContrast(0);
			Assert::AreEqual(50, options.GetContrast());
			options.SetContrast(500);
			Assert::AreEqual(150, options.GetContrast());

			options.SetMonitor(-3);
			Assert::AreEqual(0, options.GetMonitor());

			options.SetFiltering((FilteringOption)42);
			Assert::IsTrue(options.GetFiltering() == FilteringOption::HighQuality);
		}

		TEST_METHOD(TestApplyCfg)
		{
			const char* cfg =
				"[window]\n"
				"scale=2\n"
				"position=[100,50]\n"
				"frameless=true\n"
				"windowed=true\n"
				"borderless=true\n"
				"monitor=2\n"
				"alwaysontop=true\n"
				"rememberposition=true\n"
				"[game]\n"
				"size=[1280,720]\n"
				"filtering=3\n"
				"fpslimit=144\n"
				"brightness=-10\n"
				"contrast=120\n"
				"oversize=true\n"
				"[overlay]\n"
				"showfps=true\n"
				"[optouts]\n"
				"noclipcursor=true\n"
				"novsync=true\n";

			Options options;
			options.ApplyCfg(cfg);

			Assert::AreEqual(2, options.GetWindowScale());
			Assert::AreEqual(100, options.GetWindowPosition().x);
			Assert::AreEqual(50, options.GetWindowPosition().y);
			Assert::IsTrue(options.GetFlag(OptionsFlag::Frameless));
			Assert::IsTrue(options.GetFlag(OptionsFlag::Windowed));
			Assert::IsTrue(options.GetFlag(OptionsFlag::Borderless));
			Assert::AreEqual(2, options.GetMonitor());
			Assert::IsTrue(options.GetFlag(OptionsFlag::AlwaysOnTop));
			Assert::IsTrue(options.GetFlag(OptionsFlag::RememberPosition));
			Assert::AreEqual(1280, options.GetUserSpecifiedGameSize().width);
			Assert::AreEqual(720, options.GetUserSpecifiedGameSize().height);
			Assert::IsTrue(options.GetFiltering() == FilteringOption::Auto);
			Assert::AreEqual(144, options.GetFpsLimit());
			Assert::AreEqual(-10, options.GetBrightness());
			Assert::AreEqual(120, options.GetContrast());
			Assert::IsTrue(options.GetFlag(OptionsFlag::AllowOversize));
			Assert::IsTrue(options.GetFlag(OptionsFlag::ShowFps));
			Assert::IsTrue(options.GetFlag(OptionsFlag::NoClipCursor));
			Assert::IsTrue(options.GetFlag(OptionsFlag::NoVSync));
		}

		TEST_METHOD(TestXbrFilteringIsReadAndSaved)
		{
			Options options;
			options.ApplyCfg("[game]\nfiltering=4\n");
			Assert::IsTrue(options.GetFiltering() == FilteringOption::Xbr);

			Options reloaded;
			reloaded.ApplyCfg(options.ToCfgText().c_str());
			Assert::IsTrue(reloaded.GetFiltering() == FilteringOption::Xbr);
		}

		TEST_METHOD(TestNewFiltersAndSharpnessAreSaved)
		{
			const FilteringOption filters[] = { FilteringOption::Fsr, FilteringOption::Xbrz, FilteringOption::Crt,
				FilteringOption::ScaleFx, FilteringOption::Anime4k };

			for (FilteringOption filter : filters)
			{
				Options options;
				options.SetFiltering(filter);
				options.SetSharpness(65);

				Options reloaded;
				reloaded.ApplyCfg(options.ToCfgText().c_str());
				Assert::IsTrue(reloaded.GetFiltering() == filter);
				Assert::AreEqual(65, reloaded.GetSharpness());
			}

			Options options;
			options.SetSharpness(500);
			Assert::AreEqual(100, options.GetSharpness());
			options.SetSharpness(-5);
			Assert::AreEqual(0, options.GetSharpness());
		}

		TEST_METHOD(TestApplyCfgIgnoresUnknownAndInvalid)
		{
			Options options;
			options.ApplyCfg("[window]\nscale=2\nunknown=1\n[nothing]\nx=1\n");
			Assert::AreEqual(2, options.GetWindowScale());

			// An invalid cfg leaves the options untouched.
			options.ApplyCfg("this is not [valid toml");
			Assert::AreEqual(2, options.GetWindowScale());
		}

		TEST_METHOD(TestDefaultHotkeys)
		{
			Options options;
			Assert::AreEqual(std::string("ctrl+f1"), options.GetHotkeyText(HotkeyAction::Menu));
			Assert::AreEqual(std::string("ctrl+f12"), options.GetHotkeyText(HotkeyAction::Screenshot));
			Assert::AreEqual(std::string("ctrl+f2"), options.GetHotkeyText(HotkeyAction::MouseLock));
			Assert::IsTrue(options.GetHotkey(HotkeyAction::Menu).ctrl);
			Assert::AreEqual((int32_t)VK_F1, options.GetHotkey(HotkeyAction::Menu).vk);
		}

		TEST_METHOD(TestSetHotkey)
		{
			Options options;

			Assert::IsTrue(options.SetHotkey(HotkeyAction::Menu, "Ctrl + Alt + Shift + F10"));
			Assert::AreEqual(std::string("ctrl+alt+shift+f10"), options.GetHotkeyText(HotkeyAction::Menu));

			Assert::IsTrue(options.SetHotkey(HotkeyAction::Screenshot, "p"));
			Assert::AreEqual((int32_t)'P', options.GetHotkey(HotkeyAction::Screenshot).vk);
			Assert::IsFalse(options.GetHotkey(HotkeyAction::Screenshot).ctrl);

			Assert::IsTrue(options.SetHotkey(HotkeyAction::MouseLock, "alt+insert"));
			Assert::AreEqual(std::string("alt+insert"), options.GetHotkeyText(HotkeyAction::MouseLock));
		}

		TEST_METHOD(TestSetHotkeyRejectsInvalidText)
		{
			Options options;

			Assert::IsFalse(options.SetHotkey(HotkeyAction::Menu, ""));
			Assert::IsFalse(options.SetHotkey(HotkeyAction::Menu, "ctrl"));
			Assert::IsFalse(options.SetHotkey(HotkeyAction::Menu, "ctrl+f1+f2"));
			Assert::IsFalse(options.SetHotkey(HotkeyAction::Menu, "ctrl+f25"));
			Assert::IsFalse(options.SetHotkey(HotkeyAction::Menu, "ctrl++f1"));
			Assert::IsFalse(options.SetHotkey(HotkeyAction::Menu, "banana"));

			// A rejected text leaves the previous hotkey untouched.
			Assert::AreEqual(std::string("ctrl+f1"), options.GetHotkeyText(HotkeyAction::Menu));
		}

		TEST_METHOD(TestApplyCfgKeys)
		{
			Options options;
			options.ApplyCfg("[keys]\nmenu=\"alt+f9\"\nscreenshot=\"nonsense\"\nmouselock=\"shift+m\"\n");

			Assert::AreEqual(std::string("alt+f9"), options.GetHotkeyText(HotkeyAction::Menu));
			Assert::AreEqual(std::string("ctrl+f12"), options.GetHotkeyText(HotkeyAction::Screenshot));
			Assert::AreEqual(std::string("shift+m"), options.GetHotkeyText(HotkeyAction::MouseLock));
		}

		TEST_METHOD(TestNewSettings)
		{
			Options options;
			Assert::IsTrue(options.GetScaling() == ScalingMode::Proportional);
			Assert::AreEqual(0, options.GetScanlines());
			Assert::AreEqual(30, options.GetBackgroundFpsLimit());
			Assert::AreEqual(97, options.GetUiScale());

			options.SetScaling((ScalingMode)9);
			Assert::IsTrue(options.GetScaling() == ScalingMode::Auto);
			options.SetScaling(ScalingMode::Stretch);
			Assert::IsTrue(options.GetScaling() == ScalingMode::Stretch);

			options.SetScanlines(500);
			Assert::AreEqual(100, options.GetScanlines());
			options.SetScanlines(-4);
			Assert::AreEqual(0, options.GetScanlines());

			options.SetBackgroundFpsLimit(5);
			Assert::AreEqual(30, options.GetBackgroundFpsLimit());
			options.SetBackgroundFpsLimit(60);
			Assert::AreEqual(60, options.GetBackgroundFpsLimit());
			options.SetBackgroundFpsLimit(0);
			Assert::AreEqual(0, options.GetBackgroundFpsLimit());
			options.SetBackgroundFpsLimit(9999);
			Assert::AreEqual(240, options.GetBackgroundFpsLimit());

			options.SetUiScale(10);
			Assert::AreEqual(50, options.GetUiScale());
			options.SetUiScale(1000);
			Assert::AreEqual(400, options.GetUiScale());
			options.SetUiScale(-1);
			Assert::AreEqual(0, options.GetUiScale());
		}

		TEST_METHOD(TestAssignHotkey)
		{
			Options options;
			Hotkey hotkey;

			hotkey.vk = VK_F9;
			Assert::IsTrue(options.AssignHotkey(HotkeyAction::Menu, hotkey) == HotkeyResult::Ok);
			Assert::AreEqual(std::string("f9"), options.GetHotkeyText(HotkeyAction::Menu));

			hotkey.vk = 'I';
			Assert::IsTrue(options.AssignHotkey(HotkeyAction::Menu, hotkey) == HotkeyResult::NeedsModifier);
			hotkey.ctrl = true;
			Assert::IsTrue(options.AssignHotkey(HotkeyAction::Menu, hotkey) == HotkeyResult::Ok);
			Assert::IsTrue(options.AssignHotkey(HotkeyAction::Screenshot, hotkey) == HotkeyResult::Conflict);
			Assert::AreEqual(std::string("ctrl+f12"), options.GetHotkeyText(HotkeyAction::Screenshot));

			hotkey.vk = VK_NUMPAD1;
			Assert::IsTrue(options.AssignHotkey(HotkeyAction::Menu, hotkey) == HotkeyResult::Unsupported);
			hotkey.vk = VK_F4;
			hotkey.alt = true;
			Assert::IsTrue(options.AssignHotkey(HotkeyAction::Menu, hotkey) == HotkeyResult::Unsupported);
			Assert::AreEqual(std::string("ctrl+i"), options.GetHotkeyText(HotkeyAction::Menu));
		}

		TEST_METHOD(TestFpsPosition)
		{
			Options options;
			Assert::AreEqual(0, options.GetFpsPosition().x);
			Assert::AreEqual(0, options.GetFpsPosition().y);

			options.SetFpsPosition({ 5000, -50 });
			Assert::AreEqual(1000, options.GetFpsPosition().x);
			Assert::AreEqual(-1, options.GetFpsPosition().y);

			options.SetFpsPosition({ 250, 750 });
			Options restored;
			restored.ApplyCfg(options.ToCfgText().c_str());
			Assert::AreEqual(250, restored.GetFpsPosition().x);
			Assert::AreEqual(750, restored.GetFpsPosition().y);
		}

		TEST_METHOD(TestApplyCfgNewSettings)
		{
			Options options;
			options.ApplyCfg("[game]\nscaling=2\nscanlines=40\nbackgroundfpslimit=45\n[overlay]\nuiscale=150\n");
			Assert::IsTrue(options.GetScaling() == ScalingMode::Proportional);
			Assert::AreEqual(40, options.GetScanlines());
			Assert::AreEqual(45, options.GetBackgroundFpsLimit());
			Assert::AreEqual(150, options.GetUiScale());
		}

		TEST_METHOD(TestCfgTextRoundTrip)
		{
			Options options;
			options.SetWindowScale(2);
			options.SetWindowPosition({ 120, 80 });
			options.SetUserSpecifiedGameSize({ 1280, 720 });
			options.SetMonitor(2);
			options.SetFiltering(FilteringOption::Auto);
			options.SetScaling(ScalingMode::Integer);
			options.SetScanlines(35);
			options.SetFpsLimit(144);
			options.SetBackgroundFpsLimit(45);
			options.SetBrightness(-12);
			options.SetContrast(110);
			options.SetUiScale(175);
			options.SetHotkey(HotkeyAction::Menu, "alt+f9");
			options.SetHotkey(HotkeyAction::Screenshot, "shift+p");
			options.SetHotkey(HotkeyAction::MouseLock, "f7");

			const OptionsFlag savedFlags[] =
			{
				OptionsFlag::Frameless, OptionsFlag::Windowed, OptionsFlag::Borderless, OptionsFlag::AlwaysOnTop,
				OptionsFlag::RememberPosition, OptionsFlag::AllowOversize, OptionsFlag::ShowFps,
				OptionsFlag::NoClipCursor, OptionsFlag::NoFpsFix, OptionsFlag::NoResMod, OptionsFlag::NoWide,
				OptionsFlag::NoVSync, OptionsFlag::NoAntiAliasing, OptionsFlag::NoCompatModeFix,
				OptionsFlag::NoTitleChange, OptionsFlag::NoMotionPrediction, OptionsFlag::AutoFpsLimit,
				OptionsFlag::FpsGraph,
			};

			for (OptionsFlag flag : savedFlags)
			{
				options.SetFlag(flag, true);
			}

			const std::string text = options.ToCfgText();

			Options restored;
			restored.ApplyCfg(text.c_str());

			Assert::AreEqual(text, restored.ToCfgText());

			for (OptionsFlag flag : savedFlags)
			{
				Assert::IsTrue(restored.GetFlag(flag));
			}

			Assert::AreEqual(2, restored.GetWindowScale());
			Assert::AreEqual(120, restored.GetWindowPosition().x);
			Assert::AreEqual(1280, restored.GetUserSpecifiedGameSize().width);
			Assert::AreEqual(2, restored.GetMonitor());
			Assert::AreEqual(144, restored.GetFpsLimit());
			Assert::AreEqual(std::string("alt+f9"), restored.GetHotkeyText(HotkeyAction::Menu));
			Assert::AreEqual(std::string("f7"), restored.GetHotkeyText(HotkeyAction::MouseLock));
		}

		TEST_METHOD(TestCfgTextOfDefaultsRoundTrips)
		{
			Options defaults;
			Options restored;
			restored.SetWindowScale(3);
			restored.SetFlag(OptionsFlag::NoWide, true);
			restored.ApplyCfg(defaults.ToCfgText().c_str());
			Assert::AreEqual(defaults.ToCfgText(), restored.ToCfgText());
		}

		TEST_METHOD(TestCfgTextWindowMode)
		{
			Options options;
			options.SetFlag(OptionsFlag::Borderless, true);

			// Framed window: windowed, not borderless.
			std::string text = options.ToCfgText(0);
			Assert::IsTrue(text.find("windowed=true") != std::string::npos);
			Assert::IsTrue(text.find("borderless=false") != std::string::npos);

			// Borderless window.
			text = options.ToCfgText(1);
			Assert::IsTrue(text.find("windowed=true") != std::string::npos);
			Assert::IsTrue(text.find("borderless=true") != std::string::npos);

			// Fullscreen: not windowed, the borderless flag is kept as it was.
			text = options.ToCfgText(2);
			Assert::IsTrue(text.find("windowed=false") != std::string::npos);
			Assert::IsTrue(text.find("borderless=true") != std::string::npos);

			// Unknown mode: the flags are written as they are.
			text = options.ToCfgText();
			Assert::IsTrue(text.find("windowed=false") != std::string::npos);
		}

		TEST_METHOD(TestCfgTextDoesNotContainDebugSettings)
		{
			Options options;
			options.SetFlag(OptionsFlag::DbgDumpTextures, true);
			Assert::IsTrue(options.ToCfgText().find("dumptextures") == std::string::npos);
		}

		TEST_METHOD(TestSmoothTexturesIsOnByDefaultAndCanBeTurnedOff)
		{
			Options options;
			Assert::IsTrue(options.GetFlag(OptionsFlag::SmoothTextures));

			options.ApplyCfg("[game]\nsmoothtextures=false\n");
			Assert::IsFalse(options.GetFlag(OptionsFlag::SmoothTextures));
			Assert::IsTrue(options.ToCfgText().find("smoothtextures=false") != std::string::npos);
		}

		TEST_METHOD(TestCfgOutOfRangeValuesAreClamped)
		{
			Options options;
			options.ApplyCfg("[window]\nscale=99\nmonitor=-5\n[game]\nbrightness=99999999999\nscanlines=-3\nfiltering=77\n");
			Assert::AreEqual(3, options.GetWindowScale());
			Assert::AreEqual(0, options.GetMonitor());
			Assert::AreEqual(50, options.GetBrightness());
			Assert::AreEqual(0, options.GetScanlines());
			Assert::IsTrue(options.GetFiltering() == FilteringOption::HighQuality);
		}

		TEST_METHOD(HitchLogIsOnUnlessTurnedOff)
		{
			Options options;
			Assert::IsTrue(options.GetFlag(OptionsFlag::HitchLog));

			options.ApplyCfg("[game]\nhitchlog=false\n");
			Assert::IsFalse(options.GetFlag(OptionsFlag::HitchLog));
			Assert::IsTrue(options.ToCfgText().find("hitchlog=false") != std::string::npos);
		}

		TEST_METHOD(StallLogIsOffUnlessTurnedOn)
		{
			Options options;
			Assert::IsFalse(options.GetFlag(OptionsFlag::StallLog));

			options.ApplyCfg("[game]\nstalllog=true\n");
			Assert::IsTrue(options.GetFlag(OptionsFlag::StallLog));
			Assert::IsTrue(options.ToCfgText().find("stalllog=true") != std::string::npos);
		}

		TEST_METHOD(TransparentPanelsAreOffUnlessTurnedOn)
		{
			Options options;
			Assert::IsFalse(options.GetFlag(OptionsFlag::TransparentPanels));

			options.ApplyCfg("[game]\ntransparentpanels=true\n");
			Assert::IsTrue(options.GetFlag(OptionsFlag::TransparentPanels));
			Assert::IsTrue(options.ToCfgText().find("transparentpanels=true") != std::string::npos);
		}

		TEST_METHOD(LoadFarRoomsIsOffUnlessTurnedOn)
		{
			Options options;
			Assert::IsFalse(options.GetFlag(OptionsFlag::LoadFarRooms));

			options.ApplyCfg("[game]\nloadfarrooms=true\n");
			Assert::IsTrue(options.GetFlag(OptionsFlag::LoadFarRooms));
			Assert::IsTrue(options.ToCfgText().find("loadfarrooms=true") != std::string::npos);
		}

		TEST_METHOD(TestApplyCommandLine)
		{
			Options options;
			options.ApplyCommandLine("D2.exe -w -dxwindowed -dxborderless -dxnoclipcursor -dxscale3");
			Assert::IsTrue(options.GetFlag(OptionsFlag::Windowed));
			Assert::IsTrue(options.GetFlag(OptionsFlag::Borderless));
			Assert::IsTrue(options.GetFlag(OptionsFlag::NoClipCursor));
			Assert::AreEqual(3, options.GetWindowScale());
			Assert::IsFalse(options.GetFlag(OptionsFlag::NoVSync));
		}
	};
}
