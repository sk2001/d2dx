#include "pch.h"
#include "CppUnitTest.h"
#include "../d2dx/StallSampler.h"
#include "../d2dx/FrameMonitor.h"

#include <fstream>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace d2dx;

namespace d2dxtests
{
	static DWORD WINAPI WaitForTheEvent(PVOID event)
	{
		WaitForSingleObject((HANDLE)event, 10000);
		return 0;
	}

	TEST_CLASS(TestStallSampler)
	{
	public:
		TEST_METHOD(TestAFrameThatLastsIsWrittenAsAStall)
		{
			FrameMonitor& monitor = FrameMonitor::Instance();
			monitor.SetEnabled(false);
			monitor.SetEnabled(true);
			DeleteFileA("logs\\d2dx_hitches.txt");
			monitor.SetStallLog(true);

			monitor.EndFrame(true, true, 100, 10);
			Sleep(FrameMonitor::StallMs * 3);
			monitor.SetEnabled(false);
			monitor.SetStallLog(false);
			Sleep(200);
			monitor.SetEnabled(true);

			std::ifstream file("logs\\d2dx_hitches.txt");
			const std::string text{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };

			Assert::IsTrue(text.find("STALL rendering thread at: ntdll.dll!") != std::string::npos);
		}

		TEST_METHOD(TestOnlyAddressesAfterACallAreReturnAddresses)
		{
			const uint8_t relative[] = { 0x90, 0x90, 0xE8, 1, 2, 3, 4 };
			const uint8_t throughRegister[] = { 0x90, 0xFF, 0xD2 };
			const uint8_t throughImport[] = { 0xFF, 0x15, 1, 2, 3, 4 };
			const uint8_t none[] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };

			Assert::IsTrue(StallSampler::FollowsCall(relative, sizeof(relative)));
			Assert::IsTrue(StallSampler::FollowsCall(throughRegister, sizeof(throughRegister)));
			Assert::IsTrue(StallSampler::FollowsCall(throughImport, sizeof(throughImport)));
			Assert::IsFalse(StallSampler::FollowsCall(none, sizeof(none)));
		}

		TEST_METHOD(TestDescribesWhereAWaitingThreadIs)
		{
			const HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
			const HANDLE thread = CreateThread(nullptr, 0, WaitForTheEvent, event, 0, nullptr);
			Sleep(100);

			const std::string where = StallSampler::Describe(thread);

			SetEvent(event);
			const DWORD waited = WaitForSingleObject(thread, 5000);
			CloseHandle(thread);
			CloseHandle(event);

			Logger::WriteMessage(where.c_str());
			Assert::AreEqual((DWORD)WAIT_OBJECT_0, waited);
			Assert::IsTrue(where.find("ntdll.dll!") != std::string::npos);
			Assert::IsTrue(where.find("d2dxtests.dll+0x") != std::string::npos);
		}
	};
}
