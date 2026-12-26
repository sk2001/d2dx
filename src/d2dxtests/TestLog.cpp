#include "pch.h"
#include "CppUnitTest.h"

#include <share.h>
#include <string>

#include "../d2dx/Utils.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace d2dxtests
{
	TEST_CLASS(TestLog)
	{
	public:
		TEST_METHOD(WritesARepeatedMessageOnce)
		{
			for (int32_t i = 0; i < 100; ++i)
			{
				D2DX_LOG_ONCE("repeated %i", 7);
			}

			const std::string content = ReadLog();
			const size_t first = content.find("repeated 7");
			Assert::IsTrue(first != std::string::npos);

			/* Every line starts with its date and time: "2026-12-26 12:43:08.412 ". */
			const size_t previousEnd = content.rfind('\n', first);
			const size_t lineStart = previousEnd == std::string::npos ? 0 : previousEnd + 1;
			Assert::AreEqual((size_t)24, first - lineStart);
			Assert::AreEqual('-', content[lineStart + 4]);
			Assert::AreEqual(':', content[lineStart + 13]);
			Assert::AreEqual('.', content[lineStart + 19]);
			Assert::IsTrue(content.find("repeated 7", first + 1) == std::string::npos);
		}

		TEST_METHOD(CutsLongMessagesAndKeepsTheOrder)
		{
			const std::string longText(5000, 'x');
			D2DX_LOG("long %s", longText.c_str());
			D2DX_LOG("after %i", 42);

			const std::string content = ReadLog();

			const size_t cut = content.find("long xxx");
			const size_t next = content.find("after 42\n");
			Assert::IsTrue(cut != std::string::npos && next != std::string::npos);
			Assert::IsTrue(next > cut && next - cut < 1100);
			Assert::AreEqual('\n', content[next - 25]);
		}

	private:
		static std::string ReadLog()
		{
			/* The log is still open for writing, so it is read in shared mode. */
			FILE* file = _fsopen(D2DX_LOG_PATH("d2dx_log.txt"), "r", _SH_DENYNO);
			Assert::IsNotNull(file);
			std::string content;
			char buffer[4096];
			while (fgets(buffer, sizeof(buffer), file))
			{
				content += buffer;
			}
			fclose(file);
			return content;
		}
	};
}
