/*
	This file is part of D2DX.

	Copyright (C) 2021  Bolrog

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
#pragma once

#include "ErrorHandling.h"
#include "Buffer.h"

namespace d2dx
{
	namespace detail
	{
		__declspec(noinline) void Log(_In_z_ const char* s);

		/* Logs one line. A message too long for the buffer is cut instead of ending the game. */
		void LogFormat(_In_z_ _Printf_format_string_ const char* fmt, ...);
	}

	int64_t TimeStart();
	/* A double: a float would only hold the time since the start to the nearest millisecond after a few hours. */
	double TimeEndMs(int64_t start);


/* The files D2DX writes to explain what happened are kept together, next to the game. */
#define D2DX_LOG_DIRECTORY "logs"
#define D2DX_LOG_PATH(name) D2DX_LOG_DIRECTORY "\\" name

#ifdef NDEBUG
#define D2DX_DEBUG_LOG(fmt, ...)
#else
#define D2DX_DEBUG_LOG(fmt, ...) \
	{ \
		d2dx::detail::LogFormat(fmt, __VA_ARGS__); \
	}
#endif

#define D2DX_LOG(fmt, ...) \
	{ \
		d2dx::detail::LogFormat(fmt, __VA_ARGS__); \
	}

	/* For a message that would otherwise be written again and again while the game runs. */
#define D2DX_LOG_ONCE(fmt, ...) \
	{ \
		static bool isLogged = false; \
		if (!isLogged) \
		{ \
			isLogged = true; \
			D2DX_LOG(fmt, __VA_ARGS__) \
		} \
	}

	struct WindowsVersion 
	{
		uint32_t major;
		uint32_t minor;
		uint32_t build;
	};

	WindowsVersion GetWindowsVersion();

	/* Registers a function that fills a buffer with a description of the current state, used in crash logs. */
	void SetCrashDiagnosticProvider(
		_In_opt_ void (*provider)(void* context, char* buffer, size_t bufferSize),
		_In_opt_ void* context);

	/* Writes a crash log file. Returns false if the file could not be written. */
	bool WriteCrashLog(
		_In_z_ const char* path,
		_In_z_ const char* message,
		_In_opt_z_ const char* details);

	/*
		Writes a minidump of this process, or of the process given. exceptionInfo may be null, and is
		only for this process. Returns false if it could not be written. A process that dumps itself
		can deadlock: it is only done when it is crashing anyway.
	*/
	bool WriteMiniDump(
		_In_z_ const char* path,
		_In_opt_ struct _EXCEPTION_POINTERS* exceptionInfo,
		_In_opt_ HANDLE process = nullptr);

	/* Logs unhandled exceptions to d2dx-crash.txt and writes d2dx-crash.dmp before letting the usual handlers run. */
	void InstallCrashHandler();

	WindowsVersion GetActualWindowsVersion();

	Buffer<char> ReadTextFile(
		_In_z_ const char* filename);

	void DumpTexture(
		_In_ uint32_t hash,
		_In_ int32_t w,
		_In_ int32_t h,
		_In_reads_(pixelsSize) const uint8_t* pixels,
		_In_ uint32_t pixelsSize,
		_In_ uint32_t textureCategory,
		_In_reads_(256) const uint32_t* palette);

	bool DecompressLZMAToFile(
		_In_reads_(dataSize) const uint8_t* data,
		_In_ uint32_t dataSize,
		_In_z_ const char* filename);
}
