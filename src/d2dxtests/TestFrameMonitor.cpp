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

		TEST_METHOD(TestALowFrameRateLimitIsNotAHitch)
		{
			Assert::AreEqual(FrameMonitor::HitchMs, FrameMonitor::HitchThresholdMs(0), 0.001f);
			Assert::AreEqual(FrameMonitor::HitchMs, FrameMonitor::HitchThresholdMs(120), 0.001f);
			Assert::AreEqual(60.0f, FrameMonitor::HitchThresholdMs(25), 0.001f);
		}

		TEST_METHOD(TestGpuTimesAreTheGapsBetweenMarks)
		{
			const uint64_t timestamps[(int32_t)GpuMark::Count] = { 1000, 3000, 3500, 7500, 8000 };
			const GpuFrame frame = FrameMonitor::GpuTimes(timestamps, 1000000);

			Assert::AreEqual(2.0f, frame.partMs[(int32_t)GpuMark::Game], 0.001f);
			Assert::AreEqual(0.5f, frame.partMs[(int32_t)GpuMark::AntiAliasing], 0.001f);
			Assert::AreEqual(4.0f, frame.partMs[(int32_t)GpuMark::Upscale], 0.001f);
			Assert::AreEqual(0.5f, frame.partMs[(int32_t)GpuMark::Scale], 0.001f);
		}

		TEST_METHOD(TestGpuSummaryGivesAveragesAndWorstFrame)
		{
			GpuSummary summary;
			Assert::IsTrue(FrameMonitor::FormatGpu(summary).empty());

			GpuFrame frame;
			frame.partMs[(int32_t)GpuMark::Game] = 1.0f;
			frame.partMs[(int32_t)GpuMark::Upscale] = 2.0f;
			summary.Add(frame);
			frame.partMs[(int32_t)GpuMark::Upscale] = 4.0f;
			summary.Add(frame);

			Assert::AreEqual(std::string(" | gpu avg=4.00 (draw=1.00 aa=0.00 upscale=3.00 scale=0.00) worst=5.00"),
				FrameMonitor::FormatGpu(summary));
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
