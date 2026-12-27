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

		/* Of another process: one that dumps itself can deadlock, which would block the tests. */
		TEST_METHOD(TestWriteMiniDump)
		{
			const char* path = "d2dx-test-crash.dmp";
			char commandLine[] = "ping.exe -n 60 127.0.0.1";
			STARTUPINFOA startupInfo = { sizeof(startupInfo) };
			PROCESS_INFORMATION process = {};
			Assert::IsTrue(CreateProcessA(nullptr, commandLine, nullptr, nullptr, FALSE,
				CREATE_NO_WINDOW, nullptr, nullptr, &startupInfo, &process) != FALSE);

			/* A process can only be dumped once its loader has run. */
			bool written = false;
			for (int32_t attempt = 0; attempt < 50 && !written; ++attempt)
			{
				Sleep(100);
				written = d2dx::WriteMiniDump(path, nullptr, process.hProcess);
			}

			TerminateProcess(process.hProcess, 0);
			WaitForSingleObject(process.hProcess, 5000);
			CloseHandle(process.hThread);
			CloseHandle(process.hProcess);

			Assert::IsTrue(written);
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
