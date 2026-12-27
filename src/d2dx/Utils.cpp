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
#include "pch.h"
#include "Utils.h"
#include <DbgHelp.h>
#include <share.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION 1
#include "../../thirdparty/stb/stb_image_write.h"

#define POCKETLZMA_LZMA_C_DEFINE
#include "../../thirdparty/pocketlzma/pocketlzma.hpp"

#pragma comment(lib, "Netapi32.lib")

using namespace d2dx;

static bool _hasSetFreq = false;
static double _freq = 0.0;

static void warmup()
{
    if (_hasSetFreq)
        return;

    LARGE_INTEGER li;
    QueryPerformanceFrequency(&li);
    _freq = double(li.QuadPart) / 1000.0;
    _hasSetFreq = true;
}

int64_t d2dx::TimeStart()
{
    warmup();
    LARGE_INTEGER li;
    QueryPerformanceCounter(&li);
    return (int64_t)li.QuadPart;
}

double d2dx::TimeEndMs(int64_t sinceThisTime)
{
    warmup();
    LARGE_INTEGER li;
    QueryPerformanceCounter(&li);
    assert(_freq);
    return double(li.QuadPart - sinceThisTime) / _freq;
}

#define STATUS_SUCCESS (0x00000000)

typedef NTSTATUS(WINAPI* RtlGetVersionPtr)(PRTL_OSVERSIONINFOW);

WindowsVersion d2dx::GetWindowsVersion()
{
    /* Read once; the static is initialized in a thread-safe way and needs no heap allocation. */
    static const WindowsVersion cachedVersion = []() -> WindowsVersion
    {
        HMODULE hMod = ::GetModuleHandleW(L"ntdll.dll");
        if (hMod)
        {
            RtlGetVersionPtr fxPtr = (RtlGetVersionPtr)::GetProcAddress(hMod, "RtlGetVersion");
            if (fxPtr != nullptr)
            {
                RTL_OSVERSIONINFOW rovi = { 0 };
                rovi.dwOSVersionInfoSize = sizeof(rovi);
                if (STATUS_SUCCESS == fxPtr(&rovi))
                {
                    return { rovi.dwMajorVersion, rovi.dwMinorVersion, rovi.dwBuildNumber };
                }
            }
        }
        return { 0, 0, 0 };
    }();

    return cachedVersion;
}

WindowsVersion d2dx::GetActualWindowsVersion()
{
    LPSERVER_INFO_101 bufptr = nullptr;

    [[maybe_unused]] DWORD result = NetServerGetInfo(nullptr, 101, (LPBYTE*)&bufptr);

    if (!bufptr)
    {
        return { 0,0,0 };
    }

    WindowsVersion version{ bufptr->sv101_version_major, bufptr->sv101_version_minor, 0 };
    NetApiBufferFree(bufptr);
    return version;
}

static SRWLOCK logLock = SRWLOCK_INIT;
static bool logFileOpened = false;
static FILE* logFile = nullptr;

/* Written at once by the calling thread: the lines stay in order and none is lost in a crash. */
_Use_decl_annotations_
void d2dx::detail::Log(
    const char* s)
{
    OutputDebugStringA(s);

    AcquireSRWLockExclusive(&logLock);

    if (!logFileOpened)
    {
        logFileOpened = true;
        CreateDirectoryA(D2DX_LOG_DIRECTORY, nullptr);
        /* The log can be read or copied while the game runs, which fopen_s would not allow. */
        logFile = _fsopen(D2DX_LOG_PATH("d2dx_log.txt"), "w", _SH_DENYWR);
    }

    if (logFile)
    {
        /* Same format as the stutter log, so that the two files can be read side by side. */
        SYSTEMTIME t;
        GetLocalTime(&t);
        fprintf(logFile, "%04u-%02u-%02u %02u:%02u:%02u.%03u ",
            t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        fwrite(s, strlen(s), 1, logFile);
        fflush(logFile);
    }

    ReleaseSRWLockExclusive(&logLock);
}

void d2dx::detail::LogFormat(
    const char* fmt,
    ...)
{
    char line[1024];

    va_list args;
    va_start(args, fmt);
    /* Room is left for the end of line. */
    _vsnprintf_s(line, sizeof(line) - 1, _TRUNCATE, fmt, args);
    va_end(args);

    strcat_s(line, "\n");
    Log(line);
}

_Use_decl_annotations_
Buffer<char> d2dx::ReadTextFile(
    const char* filename)
{
    FILE* cfgFile = nullptr;

    errno_t err = fopen_s(&cfgFile, filename, "r");

    if (err < 0 || !cfgFile)
    {
        Buffer<char> str(1);
        str.items[0] = 0;
        return str;
    }

    fseek(cfgFile, 0, SEEK_END);

    long size = ftell(cfgFile);

    if (size <= 0)
    {
        Buffer<char> str(1);
        str.items[0] = 0;
        fclose(cfgFile);
        return str;
    }

    fseek(cfgFile, 0, SEEK_SET);

    Buffer<char> str(size + 1, true);

    fread_s(str.items, str.capacity, size, 1, cfgFile);
    
    str.items[size] = 0;

    fclose(cfgFile);

    return str;
}

_Use_decl_annotations_
char* d2dx::detail::GetMessageForHRESULT(
    HRESULT hr,
    const char* func,
    int32_t line) noexcept
{
    static Buffer<char> buffer(4096);
    auto msg = std::system_category().message(hr);
    sprintf_s(buffer.items, buffer.capacity, "%s line %i\nHRESULT: 0x%08x\nMessage: %s", func, line, hr, msg.c_str());
    return buffer.items;
}

_Use_decl_annotations_
void d2dx::detail::ThrowFromHRESULT(
    HRESULT hr,
    const char* func,
    int32_t line)
{
#ifndef NDEBUG
    __debugbreak();
#endif

    throw ComException(hr, func, line);
}

namespace
{
	void (*crashDiagnosticProvider)(void*, char*, size_t) = nullptr;
	void* crashDiagnosticContext = nullptr;
	LPTOP_LEVEL_EXCEPTION_FILTER previousExceptionFilter = nullptr;
	volatile LONG crashLogInProgress = 0;

	typedef BOOL(WINAPI* MiniDumpWriteDumpFunc)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE,
		PMINIDUMP_EXCEPTION_INFORMATION, PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
	MiniDumpWriteDumpFunc miniDumpWriteDump = nullptr;

	/* dbghelp.dll is loaded ahead of time, as loading a library while crashing is not safe. */
	void LoadMiniDumpWriter()
	{
		if (miniDumpWriteDump)
		{
			return;
		}

		HMODULE dbghelp = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
		if (dbghelp)
		{
			miniDumpWriteDump = reinterpret_cast<MiniDumpWriteDumpFunc>(GetProcAddress(dbghelp, "MiniDumpWriteDump"));
		}
	}

	void FillCrashDetails(char* buffer, size_t bufferSize)
	{
		buffer[0] = 0;

		if (!crashDiagnosticProvider)
		{
			return;
		}

		/* The state may be damaged at this point: never let the provider make things worse. */
		__try
		{
			crashDiagnosticProvider(crashDiagnosticContext, buffer, bufferSize);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			buffer[0] = 0;
		}
	}

	void WriteCrashLogWithDetails(const char* message)
	{
		static char details[4096];
		FillCrashDetails(details, sizeof(details));
		CreateDirectoryA(D2DX_LOG_DIRECTORY, nullptr);
		d2dx::WriteCrashLog(D2DX_LOG_PATH("d2dx-crash.txt"), message, details);
	}

	LONG WINAPI CrashExceptionFilter(EXCEPTION_POINTERS* exceptionInfo)
	{
		if (InterlockedCompareExchange(&crashLogInProgress, 1, 0) == 0)
		{
			char message[256];
			const EXCEPTION_RECORD* record = exceptionInfo->ExceptionRecord;
			sprintf_s(message, "Unhandled exception 0x%08lX at address 0x%p", record->ExceptionCode, record->ExceptionAddress);
			WriteCrashLogWithDetails(message);
			d2dx::WriteMiniDump(D2DX_LOG_PATH("d2dx-crash.dmp"), exceptionInfo);
		}

		return previousExceptionFilter ? previousExceptionFilter(exceptionInfo) : EXCEPTION_CONTINUE_SEARCH;
	}
}

_Use_decl_annotations_
void d2dx::SetCrashDiagnosticProvider(
	void (*provider)(void*, char*, size_t),
	void* context)
{
	crashDiagnosticProvider = provider;
	crashDiagnosticContext = context;
}

_Use_decl_annotations_
bool d2dx::WriteCrashLog(
	const char* path,
	const char* message,
	const char* details)
{
	FILE* file = nullptr;
	if (fopen_s(&file, path, "wb") != 0 || !file)
	{
		return false;
	}

	SYSTEMTIME t;
	GetLocalTime(&t);

	fprintf(file, "D2DX crash log\r\n%04u-%02u-%02u %02u:%02u:%02u\r\n\r\n%s\r\n",
		t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, message);

	if (details && details[0])
	{
		fprintf(file, "\r\n%s\r\n", details);
	}

	fclose(file);
	return true;
}

_Use_decl_annotations_
bool d2dx::WriteMiniDump(
	const char* path,
	EXCEPTION_POINTERS* exceptionInfo,
	HANDLE process)
{
	LoadMiniDumpWriter();
	if (!miniDumpWriteDump)
	{
		return false;
	}

	HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	MINIDUMP_EXCEPTION_INFORMATION exception{ GetCurrentThreadId(), exceptionInfo, FALSE };

	const BOOL written = miniDumpWriteDump(
		process ? process : GetCurrentProcess(),
		process ? GetProcessId(process) : GetCurrentProcessId(),
		file,
		static_cast<MINIDUMP_TYPE>(MiniDumpNormal | MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithUnloadedModules),
		exceptionInfo ? &exception : nullptr,
		nullptr,
		nullptr);

	CloseHandle(file);
	return written != FALSE;
}

void d2dx::InstallCrashHandler()
{
	LoadMiniDumpWriter();
	previousExceptionFilter = SetUnhandledExceptionFilter(CrashExceptionFilter);
}

void d2dx::detail::FatalException() noexcept
{
    try
    {
        std::rethrow_exception(std::current_exception());
    }
    catch (const std::exception& e)
    {
        D2DX_LOG("%s", e.what());
        WriteCrashLogWithDetails(e.what());
        MessageBoxA(nullptr, e.what(), "D2DX Fatal Error", MB_OK | MB_ICONSTOP);
        TerminateProcess(GetCurrentProcess(), static_cast<UINT>(-1));
    }
}

_Use_decl_annotations_
void d2dx::detail::FatalError(
    const char* msg) noexcept
{
    D2DX_LOG("%s", msg);
    WriteCrashLogWithDetails(msg);
    MessageBoxA(nullptr, msg, "D2DX Fatal Error", MB_OK | MB_ICONSTOP);
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(-1));
}

_Use_decl_annotations_
void d2dx::DumpTexture(
    uint32_t hash,
    int32_t w,
    int32_t h,
    const uint8_t* pixels,
    uint32_t pixelsSize,
    uint32_t textureCategory,
    const uint32_t* palette)
{
    char s[256];

    if (!std::filesystem::exists("dump"))
    {
        std::filesystem::create_directory("dump");
    }

    sprintf_s(s, "dump/%u", textureCategory);

    if (!std::filesystem::exists(s))
    {
        std::filesystem::create_directory(s);
    }

    sprintf_s(s, "dump/%u/%08x.bmp", textureCategory, hash);

    if (std::filesystem::exists(s))
    {
        return;
    }

    Buffer<uint32_t> data(w * h * 4);

    for (int32_t j = 0; j < h; ++j)
    {
        for (int32_t i = 0; i < w; ++i)
        {
            uint8_t idx = pixels[i + j * w];
            uint32_t c = palette[idx] | 0xFF000000;
        
            c = (c & 0xFF00FF00) | ((c & 0xFF) << 16) | ((c >> 16) & 0xFF);

            data.items[i + j * w] = c;
        }
    }
    stbi_write_bmp(s, w, h, 4, data.items);
}

_Use_decl_annotations_
bool d2dx::DecompressLZMAToFile(
    const uint8_t* data,
    uint32_t dataSize,
    const char* filename)
{
    bool succeeded = true;
    plz::PocketLzma p;
    std::vector<uint8_t> decompressed;
    HANDLE file = nullptr;
    DWORD bytesWritten = 0;

    auto status = p.decompress(data, dataSize, decompressed);

    if (status != plz::StatusCode::Ok)
    {
        succeeded = false;
        goto end;
    }

    file = CreateFileA(filename, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        file = nullptr;
    }

    if (!file)
    {
        succeeded = false;
        goto end;
    }

    if (!WriteFile(file, decompressed.data(), decompressed.size(), &bytesWritten, nullptr))
    {
        succeeded = false;
        goto end;
    }

end:
    if (file)
    {
        CloseHandle(file);
    }

    return succeeded;
}
