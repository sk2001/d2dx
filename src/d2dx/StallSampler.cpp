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
#include "StallSampler.h"

using namespace d2dx;

namespace
{
	constexpr size_t StackWords = 8 * 1024;
	constexpr size_t MaxCallLength = 7;
	constexpr int32_t MaxFrames = 24;

	/* Only one thread samples at a time. */
	SRWLOCK sampleLock = SRWLOCK_INIT;
	uintptr_t stack[StackWords];

	/* The name of the export of a module that starts just before an address, if any is close. */
	const char* FindExport(
		const uint8_t* module,
		uint32_t rva,
		uint32_t* offset)
	{
		const auto dos = (const IMAGE_DOS_HEADER*)module;
		const auto nt = (const IMAGE_NT_HEADERS*)(module + dos->e_lfanew);
		const IMAGE_DATA_DIRECTORY& directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];

		if (!directory.VirtualAddress)
		{
			return nullptr;
		}

		const auto exports = (const IMAGE_EXPORT_DIRECTORY*)(module + directory.VirtualAddress);
		const auto functions = (const uint32_t*)(module + exports->AddressOfFunctions);
		const auto names = (const uint32_t*)(module + exports->AddressOfNames);
		const auto ordinals = (const uint16_t*)(module + exports->AddressOfNameOrdinals);

		const char* name = nullptr;
		/* Further than this, the address is more likely in a function that is not exported. */
		uint32_t best = 0x200;

		for (uint32_t i = 0; i < exports->NumberOfNames; ++i)
		{
			const uint32_t function = functions[ordinals[i]];

			if (function <= rva && rva - function < best)
			{
				best = rva - function;
				name = (const char*)(module + names[i]);
			}
		}

		*offset = best;
		return name;
	}

	/* Appends an address if it is in the code of a module. A return address must follow a call. */
	bool AppendAddress(
		std::string& text,
		uintptr_t address,
		bool isReturnAddress)
	{
		MEMORY_BASIC_INFORMATION info;

		if (!VirtualQuery((const void*)address, &info, sizeof(info)) ||
			info.State != MEM_COMMIT || info.Type != MEM_IMAGE ||
			!(info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
		{
			return false;
		}

		if (isReturnAddress)
		{
			const size_t length = min(MaxCallLength, (size_t)(address - (uintptr_t)info.BaseAddress));

			if (!StallSampler::FollowsCall((const uint8_t*)address - length, length))
			{
				return false;
			}
		}

		const uint8_t* module = (const uint8_t*)info.AllocationBase;
		char path[MAX_PATH] = {};

		if (!GetModuleFileNameA((HMODULE)module, path, MAX_PATH))
		{
			return false;
		}

		const char* fileName = strrchr(path, '\\');
		fileName = fileName ? fileName + 1 : path;

		const uint32_t rva = (uint32_t)(address - (uintptr_t)module);
		uint32_t offset = 0;
		/* The game and the mods export few functions: the closest name would mislead. */
		char windows[MAX_PATH] = {};
		const UINT windowsLength = GetWindowsDirectoryA(windows, MAX_PATH);
		const bool isOfWindows = windowsLength > 0 && _strnicmp(path, windows, windowsLength) == 0;
		const char* name = isOfWindows ? FindExport(module, rva, &offset) : nullptr;

		char frame[256];
		if (name)
		{
			sprintf_s(frame, "%.64s!%.128s+0x%x", fileName, name, offset);
		}
		else
		{
			sprintf_s(frame, "%.64s+0x%x", fileName, rva);
		}

		if (!text.empty())
		{
			text += " < ";
		}
		text += frame;
		return true;
	}
}

_Use_decl_annotations_
bool StallSampler::FollowsCall(
	const uint8_t* code,
	size_t length)
{
	/* call rel32 */
	if (length >= 5 && code[length - 5] == 0xE8)
	{
		return true;
	}

	/* call r/m32: FF /2, whose length depends on the addressing mode. */
	for (const size_t size : { 2, 3, 4, 6, 7 })
	{
		if (length >= size && code[length - size] == 0xFF && (code[length - size + 1] & 0x38) == 0x10)
		{
			return true;
		}
	}

	return false;
}

_Use_decl_annotations_
std::string StallSampler::Describe(
	HANDLE thread)
{
	AcquireSRWLockExclusive(&sampleLock);

	CONTEXT context = {};
	context.ContextFlags = CONTEXT_CONTROL;
	size_t words = 0;
	bool sampled = false;

	if (SuspendThread(thread) != (DWORD)-1)
	{
		MEMORY_BASIC_INFORMATION info;

		if (GetThreadContext(thread, &context))
		{
			sampled = true;

			if (VirtualQuery((const void*)context.Esp, &info, sizeof(info)) && info.State == MEM_COMMIT)
			{
				const uintptr_t end = (uintptr_t)info.BaseAddress + info.RegionSize;
				words = min(StackWords, (size_t)(end - context.Esp) / sizeof(uintptr_t));
				memcpy(stack, (const void*)context.Esp, words * sizeof(uintptr_t));
			}
		}

		ResumeThread(thread);
	}

	std::string text;

	if (sampled)
	{
		AppendAddress(text, context.Eip, false);
		int32_t frames = 1;

		for (size_t i = 0; i < words && frames < MaxFrames; ++i)
		{
			if (AppendAddress(text, stack[i], true))
			{
				++frames;
			}
		}
	}

	ReleaseSRWLockExclusive(&sampleLock);
	return text;
}
