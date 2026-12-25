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
#include "ProfileStore.h"

#include <algorithm>
#include <cctype>

using namespace d2dx;

namespace
{
	bool ReadFileText(
		const std::string& path,
		std::string& text)
	{
		FILE* file = nullptr;
		if (fopen_s(&file, path.c_str(), "rb") != 0 || !file)
		{
			return false;
		}

		text.clear();
		char buffer[1024];
		size_t read;
		while ((read = fread(buffer, 1, sizeof(buffer), file)) > 0 && text.size() < 65000)
		{
			text.append(buffer, read);
		}

		fclose(file);
		return true;
	}

	bool WriteFileText(
		const std::string& path,
		const std::string& text)
	{
		FILE* file = nullptr;
		if (fopen_s(&file, path.c_str(), "wb") != 0 || !file)
		{
			return false;
		}

		const bool written = fwrite(text.data(), 1, text.size(), file) == text.size();
		return fclose(file) == 0 && written;
	}

	/* The names, without ".cfg", of the cfg files of a folder. */
	std::vector<std::string> ListCfgFiles(
		const std::string& directory)
	{
		std::vector<std::string> names;

		WIN32_FIND_DATAA findData;
		HANDLE handle = FindFirstFileA((directory + "\\*.cfg").c_str(), &findData);

		if (handle != INVALID_HANDLE_VALUE)
		{
			do
			{
				std::string name = findData.cFileName;
				name.resize(name.size() - 4);
				names.push_back(name);
			} while (FindNextFileA(handle, &findData));

			FindClose(handle);
		}

		std::sort(names.begin(), names.end());
		return names;
	}
}

ProfileStore::ProfileStore(
	const std::string& root) :
	_root{ root },
	_directory{ root + "d2dx-profiles" }
{
}

bool ProfileStore::IsValidName(
	const std::string& name)
{
	if (name.empty() || name.size() > 48 || name.front() == ' ' || name.back() == ' ')
	{
		return false;
	}

	std::string upper;
	for (char c : name)
	{
		if (!isalnum((unsigned char)c) && c != ' ' && c != '-' && c != '_')
		{
			return false;
		}
		upper += (char)toupper((unsigned char)c);
	}

	const bool numberedDevice = upper.size() == 4 && isdigit((unsigned char)upper[3]) &&
		(upper.compare(0, 3, "COM") == 0 || upper.compare(0, 3, "LPT") == 0);

	return !numberedDevice && upper != "CON" && upper != "PRN" && upper != "AUX" && upper != "NUL";
}

std::string ProfileStore::Initialize(
	const std::string& defaultText)
{
	const bool firstTime = List().empty();

	CreateDirectoryA(_directory.c_str(), nullptr);

	if (!Exists(DefaultName))
	{
		std::string text;
		if (!firstTime || !ReadFileText(_root + "d2dx.cfg", text))
		{
			text = defaultText;
		}
		WriteFileText(GetPath(DefaultName), text);
	}

	if (firstTime)
	{
		const std::string presets = _root + "d2dx-presets";

		for (const std::string& name : ListCfgFiles(presets))
		{
			std::string text;
			if (ReadFileText(presets + "\\" + name + ".cfg", text))
			{
				Create(name, text);
			}
		}
	}

	return GetActive();
}

std::vector<std::string> ProfileStore::List() const
{
	return ListCfgFiles(_directory);
}

bool ProfileStore::Exists(
	const std::string& name) const
{
	return GetFileAttributesA(GetPath(name).c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool ProfileStore::Load(
	const std::string& name,
	std::string& text) const
{
	return ReadFileText(GetPath(name), text);
}

bool ProfileStore::Save(
	const std::string& name,
	const std::string& text) const
{
	CreateDirectoryA(_directory.c_str(), nullptr);
	CopyFileA(GetPath(name).c_str(), (GetPath(name) + ".bak").c_str(), FALSE);
	return WriteFileText(GetPath(name), text);
}

bool ProfileStore::Create(
	const std::string& name,
	const std::string& text) const
{
	if (!IsValidName(name) || Exists(name))
	{
		return false;
	}

	CreateDirectoryA(_directory.c_str(), nullptr);
	return WriteFileText(GetPath(name), text);
}

bool ProfileStore::Delete(
	const std::string& name) const
{
	if (_stricmp(name.c_str(), DefaultName) == 0 || !DeleteFileA(GetPath(name).c_str()))
	{
		return false;
	}

	DeleteFileA((GetPath(name) + ".bak").c_str());
	return true;
}

std::string ProfileStore::GetActive() const
{
	std::string name;
	if (ReadFileText(_directory + "\\active.txt", name))
	{
		while (!name.empty() && isspace((unsigned char)name.back()))
		{
			name.pop_back();
		}

		if (IsValidName(name) && Exists(name))
		{
			return name;
		}
	}

	return DefaultName;
}

bool ProfileStore::SetActive(
	const std::string& name) const
{
	return WriteFileText(_directory + "\\active.txt", name);
}

std::string ProfileStore::GetPath(
	const std::string& name) const
{
	return _directory + "\\" + name + ".cfg";
}
