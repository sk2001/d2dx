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
#include "FrameMonitor.h"
#include "Utils.h"
#include "Options.h"
#include "StallSampler.h"

#include <intrin.h>
#include <pdh.h>
#include <psapi.h>
#include <atomic>

#pragma comment(lib, "pdh.lib")

using namespace d2dx;

namespace
{
	const char* const hitchFileName = D2DX_LOG_PATH("d2dx_hitches.txt");
	SRWLOCK fileLock = SRWLOCK_INIT;

	/*
		The "% Processor Performance" counter of Windows: the speed of the processor cores while they run,
		100% being the nominal frequency. More with a boost, less when the processor is slowed down.
		It is an average since the previous reading, and reading it can take milliseconds.
	*/
	volatile LONG cpuPerformance = -1;
	volatile LONG cpuSampling = 0;

	DWORD WINAPI SampleCpuWorkItem(PVOID)
	{
		static PDH_HQUERY query = nullptr;
		static PDH_HCOUNTER counter = nullptr;

		if (!query)
		{
			/* The English name works whatever the language of Windows. */
			if (PdhOpenQueryW(nullptr, 0, &query) != ERROR_SUCCESS ||
				PdhAddEnglishCounterW(query, L"\\Processor Information(_Total)\\% Processor Performance", 0, &counter) != ERROR_SUCCESS)
			{
				/* Left as unknown: cpuSampling stays set, so there is no other attempt. */
				return 0;
			}
		}

		PDH_FMT_COUNTERVALUE value;

		/* The first collection only gives a starting point, so formatting it fails. */
		if (PdhCollectQueryData(query) == ERROR_SUCCESS &&
			PdhGetFormattedCounterValue(counter, PDH_FMT_LONG | PDH_FMT_NOCAP100, nullptr, &value) == ERROR_SUCCESS)
		{
			InterlockedExchange(&cpuPerformance, value.longValue);
		}

		InterlockedExchange(&cpuSampling, 0);
		return 0;
	}

	DWORD WINAPI AppendWorkItem(PVOID context)
	{
		char* text = (char*)context;

		AcquireSRWLockExclusive(&fileLock);

		FILE* file = nullptr;
		if (fopen_s(&file, hitchFileName, "a") == 0 && file)
		{
			fputs(text, file);
			fclose(file);
		}

		ReleaseSRWLockExclusive(&fileLock);
		free(text);
		return 0;
	}

	/* The file is written on another thread so that writing it never causes a hitch. */
	void Append(const char* line)
	{
		SYSTEMTIME t;
		GetLocalTime(&t);

		char text[2304];
		sprintf_s(text, "%04u-%02u-%02u %02u:%02u:%02u.%03u %s\n",
			t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, line);

		char* copy = _strdup(text);
		if (copy && !QueueUserWorkItem(AppendWorkItem, copy, WT_EXECUTEDEFAULT))
		{
			free(copy);
		}
	}

	/*
		What the watchdog knows of the current frame: when it started, or 0 if it is not to be watched,
		and which frame it is, so that a stalled one is sampled once.
	*/
	std::atomic<uint64_t> watchedSince{ 0 };
	std::atomic<uint32_t> watchedFrame{ 0 };
	HANDLE renderThread = nullptr;

	DWORD WINAPI WatchdogThread(PVOID)
	{
		uint32_t sampledFrame = 0;
		uint32_t samplesLeft = 200;

		while (samplesLeft > 0)
		{
			Sleep(20);

			const uint64_t since = watchedSince;
			const uint32_t frame = watchedFrame;

			if (!since || frame == sampledFrame || GetTickCount64() - since < FrameMonitor::StallMs)
			{
				continue;
			}

			sampledFrame = frame;
			--samplesLeft;

			const std::string where = StallSampler::Describe(renderThread);

			/* The frame may have ended meanwhile: the sample would then be of another one. */
			if (!where.empty() && frame == watchedFrame)
			{
				char line[2048];
				_snprintf_s(line, _TRUNCATE, "STALL rendering thread at: %s", where.c_str());
				Append(line);
			}
		}

		return 0;
	}

	/* The older sessions are kept, so the file is only removed once it gets large. */
	void StartSession()
	{
		CreateDirectoryA(D2DX_LOG_DIRECTORY, nullptr);

		WIN32_FILE_ATTRIBUTE_DATA data;
		if (GetFileAttributesExA(hitchFileName, GetFileExInfoStandard, &data) && data.nFileSizeLow > 1024 * 1024)
		{
			DeleteFileA(hitchFileName);
		}

		Append("--- New session. Times in ms. Loading a new area also shows up as a hitch. ---");
	}

	PROCESS_MEMORY_COUNTERS_EX GetMemoryCounters()
	{
		PROCESS_MEMORY_COUNTERS_EX counters = {};
		counters.cb = sizeof(counters);
		GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&counters, sizeof(counters));
		return counters;
	}

	IO_COUNTERS GetIoCounters()
	{
		IO_COUNTERS counters = {};
		GetProcessIoCounters(GetCurrentProcess(), &counters);
		return counters;
	}

	uint32_t GetFreeAddressSpaceMb()
	{
		MEMORYSTATUSEX status = {};
		status.dwLength = sizeof(status);
		GlobalMemoryStatusEx(&status);
		return (uint32_t)(status.ullAvailVirtual >> 20);
	}

	uint32_t GetLargestFreeBlockMb()
	{
		MEMORY_BASIC_INFORMATION info;
		uint8_t* address = nullptr;
		SIZE_T largest = 0;

		while (VirtualQuery(address, &info, sizeof(info)) == sizeof(info))
		{
			if (info.State == MEM_FREE && info.RegionSize > largest)
			{
				largest = info.RegionSize;
			}

			uint8_t* next = (uint8_t*)info.BaseAddress + info.RegionSize;
			if (next <= address)
			{
				break;
			}
			address = next;
		}

		return (uint32_t)(largest >> 20);
	}

	/* The figures of the last minute, counted by the rendering thread. */
	struct Summary final
	{
		uint32_t frames;
		uint32_t hitches;
		float worstMs;
		int32_t cpuAverage;
		int32_t cpuMin;
		int32_t filtering;
		bool smaa;
		GpuSummary gpu;
	};

	DWORD WINAPI SummaryWorkItem(PVOID context)
	{
		const Summary* summary = (const Summary*)context;
		const PROCESS_MEMORY_COUNTERS_EX memory = GetMemoryCounters();

		char line[512];
		sprintf_s(line, "MINUTE frames in game=%u hitches=%u worst=%.1f | private=%u MB free address space=%u MB largest free block=%u MB cpu perf avg=%i%% min=%i%% filter=%s smaa=%i%s",
			summary->frames, summary->hitches, summary->worstMs, (uint32_t)(memory.PrivateUsage >> 20),
			GetFreeAddressSpaceMb(), GetLargestFreeBlockMb(), summary->cpuAverage, summary->cpuMin,
			FrameMonitor::FilterName(summary->filtering), summary->smaa ? 1 : 0,
			FrameMonitor::FormatGpu(summary->gpu).c_str());
		Append(line);

		delete summary;
		return 0;
	}
}

FrameMonitor& FrameMonitor::Instance()
{
	static FrameMonitor instance;
	return instance;
}

_Use_decl_annotations_
const char* FrameMonitor::FilterName(
	int32_t filtering)
{
	/* The order of FilteringOption. */
	static const char* const names[] = { "Sharp", "Bilinear", "Catmull-Rom", "Automatic", "xBR", "FSR1",
		"xBRZ", "CRT", "ScaleFX", "Anime4K", "Anime4K-L", "ArtCNN", "NNEDI3" };
	static_assert(ARRAYSIZE(names) == (size_t)FilteringOption::Count, "a filter has no name");

	return filtering >= 0 && filtering < ARRAYSIZE(names) ? names[filtering] : "?";
}

_Use_decl_annotations_
std::string FrameMonitor::FormatFrame(
	const FrameSample& sample)
{
	const float submit = sample.timerMs[(int32_t)FrameTimer::Submit];
	const float swap = sample.timerMs[(int32_t)FrameTimer::Swap];
	const float outside = max(0.0f, sample.totalMs - submit - swap);

	char text[384];
	sprintf_s(text,
		"total=%.1f outside=%.1f submit=%.1f (upload=%.1f) swap=%.1f (present=%.1f limiter=%.1f) "
		"textures=%u (%u kB) vertices=%u batches=%u gamesleep=%u vbdiscard=%u "
		"reads=%u (%llu kB) pagefaults=%u filter=%s smaa=%i",
		sample.totalMs, outside, submit, sample.timerMs[(int32_t)FrameTimer::Upload],
		swap, sample.timerMs[(int32_t)FrameTimer::Present], sample.timerMs[(int32_t)FrameTimer::Limiter],
		sample.uploads, sample.uploadedBytes / 1024, sample.vertices, sample.batches,
		sample.sleepMs, sample.vertexBufferDiscards,
		sample.reads, sample.readBytes / 1024, sample.pageFaults,
		FilterName(sample.filtering), sample.smaa ? 1 : 0);

	return text;
}

_Use_decl_annotations_
void GpuSummary::Add(
	const GpuFrame& frame)
{
	float totalMs = 0;

	for (int32_t i = 0; i < GpuPartCount; ++i)
	{
		sumMs[i] += frame.partMs[i];
		totalMs += frame.partMs[i];
	}

	worstMs = max(worstMs, totalMs);
	++frames;
}

_Use_decl_annotations_
GpuFrame FrameMonitor::GpuTimes(
	const uint64_t* timestamps,
	uint64_t frequency)
{
	GpuFrame frame;

	for (int32_t i = 0; i < GpuPartCount; ++i)
	{
		if (frequency && timestamps[i + 1] > timestamps[i])
		{
			frame.partMs[i] = (float)((double)(timestamps[i + 1] - timestamps[i]) * 1000.0 / (double)frequency);
		}
	}

	return frame;
}

_Use_decl_annotations_
std::string FrameMonitor::FormatGpu(
	const GpuSummary& summary)
{
	if (summary.frames == 0)
	{
		return {};
	}

	float averageMs[GpuPartCount];
	float totalMs = 0;

	for (int32_t i = 0; i < GpuPartCount; ++i)
	{
		averageMs[i] = summary.sumMs[i] / summary.frames;
		totalMs += averageMs[i];
	}

	char text[128];
	sprintf_s(text, " | gpu avg=%.2f (draw=%.2f aa=%.2f upscale=%.2f scale=%.2f) worst=%.2f",
		totalMs, averageMs[(int32_t)GpuMark::Game], averageMs[(int32_t)GpuMark::AntiAliasing],
		averageMs[(int32_t)GpuMark::Upscale], averageMs[(int32_t)GpuMark::Scale], summary.worstMs);

	return text;
}

_Use_decl_annotations_
void FrameMonitor::AddGpuFrame(
	const GpuFrame& frame)
{
	/* Like the other figures, only those of a game count. */
	if (_enabled && _wasInGame)
	{
		_gpu.Add(frame);
	}
}

_Use_decl_annotations_
void FrameMonitor::SetEnabled(
	bool enabled)
{
	if (enabled == _enabled)
	{
		return;
	}

	/* The next frame starts over: the time spent disabled is not a slow frame. */
	_enabled = enabled;
	watchedSince = 0;
	_frameStart = 0;
	_sample = {};
	_gpu = {};
	_frames = 0;
	_hitches = 0;
	_worstMs = 0;
	_cpuSum = 0;
	_cpuSamples = 0;
	_cpuMin = -1;
}

_Use_decl_annotations_
void FrameMonitor::AddTime(
	FrameTimer timer,
	int64_t startTicks)
{
	_sample.timerMs[(int32_t)timer] += (float)TimeEndMs(startTicks);
}

_Use_decl_annotations_
void FrameMonitor::AddUpload(
	uint32_t bytes)
{
	++_sample.uploads;
	_sample.uploadedBytes += bytes;
}

_Use_decl_annotations_
void FrameMonitor::AddSleep(
	int32_t ms)
{
	_sample.sleepMs += (uint32_t)max(0, ms);
}

void FrameMonitor::AddVertexBufferDiscard()
{
	++_sample.vertexBufferDiscards;
}

_Use_decl_annotations_
void FrameMonitor::EndFrame(
	bool isInGame,
	bool hasFocus,
	uint32_t vertices,
	uint32_t batches)
{
	if (!_enabled)
	{
		return;
	}

	/* The work done here is not watched. */
	watchedSince = 0;

	ULONG64 cycles = 0;
	QueryThreadCycleTime(GetCurrentThread(), &cycles);
	const uint64_t tsc = __rdtsc();

	if (_frameStart == 0)
	{
		StartSession();
		SampleCpuPerformance();
		_summaryStart = TimeStart();
	}
	else
	{
		if (TimeEndMs(_cpuSampleStart) >= 1000.0f)
		{
			const int32_t cpu = cpuPerformance;
			if (cpu >= 0)
			{
				_cpuSum += cpu;
				++_cpuSamples;
				_cpuMin = _cpuMin < 0 ? cpu : min(_cpuMin, cpu);
			}

			SampleCpuPerformance();
		}

		_sample.totalMs = (float)TimeEndMs(_frameStart);
		_sample.vertices = vertices;
		_sample.batches = batches;
		_sample.filtering = _filtering;
		_sample.smaa = _smaa;

		const IO_COUNTERS io = GetIoCounters();
		_sample.reads = (uint32_t)(io.ReadOperationCount - _lastReads);
		_sample.readBytes = io.ReadTransferCount - _lastReadBytes;
		_sample.pageFaults = GetMemoryCounters().PageFaultCount - _lastPageFaults;

		/* Menus and a game in the background run slowly on purpose. */
		if (isInGame && _wasInGame && hasFocus)
		{
			++_frames;
			_worstMs = max(_worstMs, _sample.totalMs);

			if (_sample.totalMs > _hitchMs)
			{
				++_hitches;
				WriteHitch(cycles - _lastCycles, tsc - _lastTsc);
			}
		}

		if (TimeEndMs(_summaryStart) >= 60000.0f)
		{
			WriteSummary();
			_summaryStart = TimeStart();
		}
	}

	_wasInGame = isInGame;
	_sample = {};

	/* The next frame starts after the work done here. */
	QueryThreadCycleTime(GetCurrentThread(), &cycles);
	_lastCycles = cycles;
	_lastTsc = __rdtsc();

	const IO_COUNTERS io = GetIoCounters();
	_lastReads = io.ReadOperationCount;
	_lastReadBytes = io.ReadTransferCount;
	_lastPageFaults = GetMemoryCounters().PageFaultCount;
	_frameStart = TimeStart();

	/* The option can be turned on while the game runs. */
	if (_stallLog)
	{
		StartWatchdog();
	}

	++watchedFrame;
	watchedSince = _stallLog && isInGame && hasFocus ? GetTickCount64() : 0;
}

void FrameMonitor::StartWatchdog()
{
	if (renderThread)
	{
		return;
	}

	/* The thread runs until the process ends, so the code it runs must never be unloaded. */
	HMODULE module = nullptr;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
		(LPCWSTR)&WatchdogThread, &module))
	{
		return;
	}

	renderThread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, GetCurrentThreadId());

	if (renderThread)
	{
		const HANDLE watchdog = CreateThread(nullptr, 0, WatchdogThread, nullptr, 0, nullptr);
		if (watchdog)
		{
			CloseHandle(watchdog);
		}
	}
}

_Use_decl_annotations_
void FrameMonitor::WriteHitch(
	uint64_t cycles,
	uint64_t tsc)
{
	if (_linesLeft == 0)
	{
		return;
	}
	--_linesLeft;

	/* Both count at the same constant rate, so their ratio is the share of the frame spent running. */
	const int32_t busy = tsc ? (int32_t)min(100ull, cycles * 100 / tsc) : 0;

	char line[640];
	sprintf_s(line, "HITCH %s | thread busy=%i%% cpu perf=%i%% free address space=%u MB",
		FormatFrame(_sample).c_str(), busy, (int32_t)cpuPerformance, GetFreeAddressSpaceMb());
	Append(line);
}

void FrameMonitor::WriteSummary()
{
	/* Looking through the whole address space takes time: it is done away from the rendering thread. */
	Summary* summary = new (std::nothrow) Summary{ _frames, _hitches, _worstMs,
		_cpuSamples ? (int32_t)(_cpuSum / _cpuSamples) : -1, _cpuMin, _filtering, _smaa, _gpu };

	if (summary && !QueueUserWorkItem(SummaryWorkItem, summary, WT_EXECUTEDEFAULT))
	{
		delete summary;
	}

	_gpu = {};
	_frames = 0;
	_hitches = 0;
	_worstMs = 0;
	_cpuSum = 0;
	_cpuSamples = 0;
	_cpuMin = -1;
}

void FrameMonitor::SampleCpuPerformance()
{
	_cpuSampleStart = TimeStart();

	if (InterlockedCompareExchange(&cpuSampling, 1, 0) == 0 &&
		!QueueUserWorkItem(SampleCpuWorkItem, nullptr, WT_EXECUTEDEFAULT))
	{
		InterlockedExchange(&cpuSampling, 0);
	}
}

_Use_decl_annotations_
ScopedFrameTimer::ScopedFrameTimer(
	FrameTimer timer) :
	_timer{ timer },
	_start{ FrameMonitor::Instance().IsEnabled() ? TimeStart() : 0 }
{
}

ScopedFrameTimer::~ScopedFrameTimer()
{
	if (_start)
	{
		FrameMonitor::Instance().AddTime(_timer, _start);
	}
}
