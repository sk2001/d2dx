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
			Assert::AreEqual(1, options.GetWindowScale());
			Assert::AreEqual(-1, options.GetWindowPosition().x);
			Assert::AreEqual(-1, options.GetWindowPosition().y);
			Assert::AreEqual(-1, options.GetUserSpecifiedGameSize().width);
			Assert::AreEqual(0, options.GetMonitor());
			Assert::AreEqual(0, options.GetFpsLimit());
			Assert::AreEqual(0, options.GetBrightness());
			Assert::AreEqual(100, options.GetContrast());
			Assert::IsTrue(options.GetFiltering() == FilteringOption::HighQuality);
			Assert::IsFalse(options.GetFlag(OptionsFlag::Borderless));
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
			Assert::IsFalse(options.GetFlag(OptionsFlag::NoLogo));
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
