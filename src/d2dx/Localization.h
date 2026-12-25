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

#include "Options.h"
#include "Texts.inl"

#include <string>

namespace d2dx
{
	enum class TextId
	{
#define D2DX_TEXT_ID(id, english, french) id,
		D2DX_TEXTS(D2DX_TEXT_ID)
#undef D2DX_TEXT_ID
		Count
	};

	/* UTF-8. */
	const char* GetText(
		_In_ Language language,
		_In_ TextId id);

	/* The text with its "{}" replaced by 'argument'. */
	std::string FormatText(
		_In_ Language language,
		_In_ TextId id,
		_In_ const std::string& argument);

	/* The name of a language, written in that language. */
	const char* GetLanguageName(
		_In_ Language language);
}
