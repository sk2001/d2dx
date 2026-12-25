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
#include "../d2dx/Localization.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace d2dx;

namespace d2dxtests
{
	namespace
	{
		/* The printf conversions and "{}" places of a text, in order. */
		std::string Placeholders(const std::string& text)
		{
			std::string result;

			for (size_t i = 0; i + 1 < text.size(); ++i)
			{
				if (text[i] == '%' || (text[i] == '{' && text[i + 1] == '}'))
				{
					result += text.substr(i, 2);
					++i;
				}
			}

			return result;
		}
	}

	TEST_CLASS(TestLocalization)
	{
	public:
		TEST_METHOD(TestEveryTextExistsWithTheSamePlaceholders)
		{
			for (int32_t i = 0; i < (int32_t)TextId::Count; ++i)
			{
				const std::string english = GetText(Language::English, (TextId)i);
				const std::string french = GetText(Language::French, (TextId)i);

				Assert::IsFalse(english.empty());
				Assert::IsFalse(french.empty());
				Assert::AreEqual(Placeholders(english), Placeholders(french));
			}
		}

		TEST_METHOD(TestFormatText)
		{
			Assert::AreEqual(std::string("Profile \"Hardcore\" saved."),
				FormatText(Language::English, TextId::ProfileSaved, "Hardcore"));
			Assert::AreEqual(std::string("Back"), FormatText(Language::English, TextId::Back, "unused"));
		}

		TEST_METHOD(TestLanguageIsEnglishByDefault)
		{
			Options options;
			Assert::IsTrue(options.GetLanguage() == Language::English);

			options.ApplyCfg("[overlay]\nshowfps=true\n");
			Assert::IsTrue(options.GetLanguage() == Language::English);
		}

		TEST_METHOD(TestLanguageIsSavedInTheProfile)
		{
			Options options;
			options.SetLanguage(Language::French);

			const std::string text = options.ToCfgText();
			Assert::IsTrue(text.find("language=\"fr\"") != std::string::npos);

			Options loaded;
			loaded.ApplyCfg(text.c_str());
			Assert::IsTrue(loaded.GetLanguage() == Language::French);
		}

		TEST_METHOD(TestUnknownLanguageIsIgnored)
		{
			Options options;
			options.ApplyCfg("[overlay]\nlanguage=\"de\"\n");
			Assert::IsTrue(options.GetLanguage() == Language::English);

			options.ApplyCfg("[overlay]\nlanguage=1\n");
			Assert::IsTrue(options.GetLanguage() == Language::English);
		}
	};
}
