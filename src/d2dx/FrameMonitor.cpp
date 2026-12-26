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

#include <intrin.h>
#include <psapi.h>

using namespace d2dx;

namespace
{
	const char* const hitchFileName = "d2dx_hitches.txt";
	SRWLOCK fileLock = SRWLOCK_INIT;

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

		char text[768];
		sprintf_s(text, "%04u-%02u-%02u %02u:%02u:%02u.%03u %s\n",
			t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, line);

		char* copy = _strdup(text);
		if (copy && !QueueUserWorkItem(AppendWorkItem, copy, WT_EXECUTEDEFAULT))
		{
			free(copy);
		}
	}

	/* The older sessions are kept, so the file is only removed once it gets large. */
	void StartSession()
	{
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
}

FrameMonitor& FrameMonitor::Instance()
{
	static FrameMonitor instance;
	return instance;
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
		"reads=%u (%llu kB) pagefaults=%u",
		sample.totalMs, outside, submit, sample.timerMs[(int32_t)FrameTimer::Upload],
		swap, sample.timerMs[(int32_t)FrameTimer::Present], sample.timerMs[(int32_t)FrameTimer::Limiter],
		sample.uploads, sample.uploadedBytes / 1024, sample.vertices, sample.batches,
		sample.sleepMs, sample.vertexBufferDiscards,
		sample.reads, sample.readBytes / 1024, sample.pageFaults);

	return text;
}

_Use_decl_annotations_
void FrameMonitor::AddTime(
	FrameTimer timer,
	int64_t startTicks)
{
	_sample.timerMs[(int32_t)timer] += TimeEndMs(startTicks);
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
	ULONG64 cycles = 0;
	QueryThreadCycleTime(GetCurrentThread(), &cycles);
	const uint64_t tsc = __rdtsc();

	if (_frameStart == 0)
	{
		StartSession();
		MeasureCpuSpeed();
		_summaryStart = TimeStart();
	}
	else
	{
		_sample.totalMs = TimeEndMs(_frameStart);
		_sample.vertices = vertices;
		_sample.batches = batches;

		const IO_COUNTERS io = GetIoCounters();
		_sample.reads = (uint32_t)(io.ReadOperationCount - _lastReads);
		_sample.readBytes = io.ReadTransferCount - _lastReadBytes;
		_sample.pageFaults = GetMemoryCounters().PageFaultCount - _lastPageFaults;

		/* Menus and a game in the background run slowly on purpose. */
		if (isInGame && _wasInGame && hasFocus)
		{
			++_frames;
			_worstMs = max(_worstMs, _sample.totalMs);

			if (_sample.totalMs > HitchMs)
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
	sprintf_s(line, "HITCH %s | thread busy=%i%% cpu speed=%i%% free address space=%u MB",
		FormatFrame(_sample).c_str(), busy, MeasureCpuSpeed(), GetFreeAddressSpaceMb());
	Append(line);
}

void FrameMonitor::WriteSummary()
{
	const PROCESS_MEMORY_COUNTERS_EX memory = GetMemoryCounters();

	char line[384];
	sprintf_s(line, "MINUTE frames in game=%u hitches=%u worst=%.1f | private=%u MB free address space=%u MB largest free block=%u MB cpu speed=%i%%",
		_frames, _hitches, _worstMs, (uint32_t)(memory.PrivateUsage >> 20),
		GetFreeAddressSpaceMb(), GetLargestFreeBlockMb(), MeasureCpuSpeed());
	Append(line);

	_frames = 0;
	_hitches = 0;
	_worstMs = 0;
}

/* Times a fixed amount of work (well under 1 ms): 100% is the fastest seen since the game started. */
int32_t FrameMonitor::MeasureCpuSpeed()
{
	const int64_t start = TimeStart();

	uint32_t value = 1;
	for (int32_t i = 0; i < 200000; ++i)
	{
		value = value * 1664525u + 1013904223u;
	}

	volatile uint32_t sink = value;
	(void)sink;

	const float ms = max(0.0001f, TimeEndMs(start));

	if (_bestProbeMs == 0 || ms < _bestProbeMs)
	{
		_bestProbeMs = ms;
	}

	return (int32_t)(100.0f * _bestProbeMs / ms);
}

_Use_decl_annotations_
ScopedFrameTimer::ScopedFrameTimer(
	FrameTimer timer) :
	_timer{ timer },
	_start{ TimeStart() }
{
}

ScopedFrameTimer::~ScopedFrameTimer()
{
	FrameMonitor::Instance().AddTime(_timer, _start);
}
