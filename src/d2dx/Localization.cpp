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
#include "Localization.h"

using namespace d2dx;

namespace
{
	/* One column per language, in the order of the Language enum. */
	const char* const texts[(int32_t)TextId::Count][(int32_t)Language::Count] =
	{
#define D2DX_TEXT_ROW(id, english, french) { english, french },
		D2DX_TEXTS(D2DX_TEXT_ROW)
#undef D2DX_TEXT_ROW
	};
}

_Use_decl_annotations_
const char* d2dx::GetText(
	Language language,
	TextId id)
{
	return texts[(int32_t)id][(int32_t)language];
}

_Use_decl_annotations_
std::string d2dx::FormatText(
	Language language,
	TextId id,
	const std::string& argument)
{
	std::string text = GetText(language, id);
	const size_t place = text.find("{}");

	if (place != std::string::npos)
	{
		text.replace(place, 2, argument);
	}

	return text;
}

_Use_decl_annotations_
const char* d2dx::GetLanguageName(
	Language language)
{
	return language == Language::French ? "Français" : "English";
}
