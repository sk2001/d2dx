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
#pragma once

#include <string>
#include <vector>

namespace d2dx
{
	/* The settings profiles, one file per profile in the d2dx-profiles folder, and the name of the one in use.
	   Profile contents are cfg text; this class does not interpret them. */
	class ProfileStore final
	{
	public:
		static constexpr const char* DefaultName = "Default";

		/* 'root' is the folder of the game, empty for the current folder, otherwise ending with a backslash. */
		explicit ProfileStore(
			const std::string& root = "");

		/* Letters, digits, space, '-' and '_', at most 48 characters, and not a name reserved by Windows. */
		static bool IsValidName(
			const std::string& name);

		/* Makes sure that there is a profile to use and returns its name. The first time, the settings of
		   d2dx.cfg become the Default profile (or 'defaultText' if there is no such file), and the presets of
		   earlier versions become profiles. These older files are left as they are. */
		std::string Initialize(
			const std::string& defaultText);

		/* Sorted by name. */
		std::vector<std::string> List() const;

		bool Exists(
			const std::string& name) const;

		bool Load(
			const std::string& name,
			std::string& text) const;

		/* The previous content of the profile is kept in <name>.cfg.bak. */
		bool Save(
			const std::string& name,
			const std::string& text) const;

		/* Fails if the name is invalid or already taken. */
		bool Create(
			const std::string& name,
			const std::string& text) const;

		/* The Default profile cannot be deleted. */
		bool Delete(
			const std::string& name) const;

		/* The name of the profile in use, Default if none was recorded or if it no longer exists. */
		std::string GetActive() const;

		bool SetActive(
			const std::string& name) const;

	private:
		std::string GetPath(
			const std::string& name) const;

		std::string _root;
		std::string _directory;
	};
}
