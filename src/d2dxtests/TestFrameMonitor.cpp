#include "pch.h"
#include "CppUnitTest.h"
#include "../d2dx/FrameMonitor.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace d2dx;

namespace d2dxtests
{
	TEST_CLASS(TestFrameMonitor)
	{
	public:
		TEST_METHOD(WritesNothingWhenDisabled)
		{
			DeleteFileA("logs\\d2dx_hitches.txt");
			FrameMonitor& monitor = FrameMonitor::Instance();
			monitor.SetEnabled(false);

			for (int32_t i = 0; i < 3; ++i)
			{
				monitor.EndFrame(true, true, 100, 10);
				Sleep(50);
			}

			monitor.SetEnabled(true);
			Assert::AreEqual(INVALID_FILE_ATTRIBUTES, GetFileAttributesA("logs\\d2dx_hitches.txt"));
		}

		TEST_METHOD(TestTimeOutsideD2dxIsTheRestOfTheFrame)
		{
			FrameSample sample;
			sample.totalMs = 50.0f;
			sample.timerMs[(int32_t)FrameTimer::Submit] = 5.0f;
			sample.timerMs[(int32_t)FrameTimer::Swap] = 10.0f;
			sample.timerMs[(int32_t)FrameTimer::Present] = 8.0f;

			sample.reads = 3;
			sample.filtering = 11;
			sample.smaa = true;
			sample.readBytes = 5 * 1024;

			const std::string text = FrameMonitor::FormatFrame(sample);

			Assert::IsTrue(text.find("total=50.0 outside=35.0 submit=5.0") == 0);
			Assert::IsTrue(text.find("swap=10.0 (present=8.0") != std::string::npos);
			Assert::IsTrue(text.find("reads=3 (5 kB)") != std::string::npos);
			Assert::IsTrue(text.find("filter=ArtCNN smaa=1") != std::string::npos);
		}
	};
}
