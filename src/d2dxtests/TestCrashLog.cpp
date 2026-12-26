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
#include "../d2dx/Utils.h"

#include <fstream>
#include <sstream>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace d2dxtests
{
	TEST_CLASS(TestCrashLog)
	{
	public:
		static std::string ReadFile(const char* path)
		{
			std::ifstream file(path, std::ios::binary);
			std::stringstream buffer;
			buffer << file.rdbuf();
			return buffer.str();
		}

		TEST_METHOD(TestWriteCrashLogWithDetails)
		{
			const char* path = "d2dx-test-crash.txt";
			Assert::IsTrue(d2dx::WriteCrashLog(path, "Something broke", "GPU: test\r\nGame size: 1x1"));

			const std::string text = ReadFile(path);
			Assert::IsTrue(text.find("D2DX crash log") != std::string::npos);
			Assert::IsTrue(text.find("Something broke") != std::string::npos);
			Assert::IsTrue(text.find("GPU: test") != std::string::npos);

			DeleteFileA(path);
		}

		TEST_METHOD(TestWriteCrashLogWithoutDetails)
		{
			const char* path = "d2dx-test-crash2.txt";
			Assert::IsTrue(d2dx::WriteCrashLog(path, "Only a message", nullptr));
			Assert::IsTrue(ReadFile(path).find("Only a message") != std::string::npos);
			DeleteFileA(path);
		}

		TEST_METHOD(TestWriteMiniDump)
		{
			const char* path = "d2dx-test-crash.dmp";
			Assert::IsTrue(d2dx::WriteMiniDump(path, nullptr));
			Assert::IsTrue(ReadFile(path).rfind("MDMP", 0) == 0);
			DeleteFileA(path);
		}

		TEST_METHOD(TestWriteMiniDumpFailsForAnInvalidPath)
		{
			Assert::IsFalse(d2dx::WriteMiniDump("no-such-directory\\x.dmp", nullptr));
		}

		TEST_METHOD(TestWriteCrashLogFailsForAnInvalidPath)
		{
			Assert::IsFalse(d2dx::WriteCrashLog("no-such-directory\\\\x.txt", "message", nullptr));
		}
	};
}
