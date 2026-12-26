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
		TEST_METHOD(CutsLongMessagesAndKeepsTheOrder)
		{
			const std::string longText(5000, 'x');
			D2DX_LOG("long %s", longText.c_str());
			D2DX_LOG("after %i", 42);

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

			const size_t cut = content.find("long xxx");
			const size_t next = content.find("after 42\n");
			Assert::IsTrue(cut != std::string::npos && next != std::string::npos);
			Assert::IsTrue(next > cut && next - cut < 1100);
			Assert::AreEqual('\n', content[next - 1]);
		}
	};
}
