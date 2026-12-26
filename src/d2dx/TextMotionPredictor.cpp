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
#include "TextMotionPredictor.h"

using namespace d2dx;
using namespace DirectX;

_Use_decl_annotations_
TextMotionPredictor::TextMotionPredictor(
	const std::shared_ptr<IGameHelper>& gameHelper) :
	_gameHelper{ gameHelper },
	_textMotions{ 512, true },
	_textsCount{ 0 },
	_frame{ 0 }
{
}

_Use_decl_annotations_
void TextMotionPredictor::Update(
	IRenderContext* renderContext)
{
	renderContext->GetCurrentMetrics(&_gameSize, nullptr, nullptr);

	const float dt = renderContext->GetFrameTime();
	int32_t expiredTextIndex = -1;

	for (int32_t i = 0; i < _textsCount; ++i)
	{
		TextMotion& tm = _textMotions.items[i];

		if (!tm.textAddress)
		{
			expiredTextIndex = i;
			continue;
		}

		if (abs((int64_t)_frame - (int64_t)tm.lastUsedFrame) > 2)
		{
			tm.textAddress = 0;
			expiredTextIndex = i;
			continue;
		}

		OffsetF targetVec = tm.targetPos - tm.currentPos;
		float targetDistance = targetVec.Length();
		targetVec.Normalize();

		float step = min(dt * 30.0f * targetDistance, targetDistance);

		auto moveVec = targetVec * step;

		tm.currentPos += moveVec;
	}

	// Gradually (one change per frame) compact the list.
	if (_textsCount > 0)
	{
		if (!_textMotions.items[_textsCount - 1].textAddress)
		{
			// The last entry is expired. Shrink the list.
			_textMotions.items[_textsCount - 1] = { };
			--_textsCount;
		}
		else if (expiredTextIndex >= 0 && expiredTextIndex < (_textsCount - 1))
		{
			// Some entry is expired. Move the last entry to that place, and shrink the list.
			_textMotions.items[expiredTextIndex] = _textMotions.items[_textsCount - 1];
			_textMotions.items[_textsCount - 1] = { };
			--_textsCount;
		}
	}

	++_frame;
}

_Use_decl_annotations_
uint32_t TextMotionPredictor::HashText(
	const wchar_t* str)
{
	return fnv_32a_buf((void*)str, wcslen(str) * sizeof(wchar_t), FNV1_32A_INIT);
}

/*
	A text is followed by what it says and by the address the game draws it from. The game may draw the
	same label from another buffer at the next frame: it is then the one of the same content that was
	close to there, if there is only one, or the label would jump back instead of gliding.
*/
_Use_decl_annotations_
Offset TextMotionPredictor::GetOffset(
	uintptr_t textAddress,
	uint32_t textHash,
	Offset posFromGame)
{
	/* How far a text can move between two frames, and how much closer than the others one must be. */
	const int32_t searchX = 34;
	const int32_t searchY = 17;
	const float clearlyCloser = 15.0f;

	const OffsetF posFromGameF{ (float)posFromGame.x, (float)posFromGame.y };
	int32_t textIndex = -1;
	int32_t nearIndex = -1;
	float nearDistance = 0.0f;
	bool isAmbiguous = false;

	for (int32_t i = 0; i < _textsCount; ++i)
	{
		TextMotion& tm = _textMotions.items[i];

		if (!tm.textAddress || tm.textHash != textHash)
		{
			continue;
		}

		const int32_t dx = tm.gamePos.x - posFromGame.x;
		const int32_t dy = tm.gamePos.y - posFromGame.y;
		const bool isNear = abs(dx) <= searchX && abs(dy) <= searchY;

		if (tm.textAddress == textAddress)
		{
			/* The texts beside an open panel do not glide, nor those that jumped far. */
			const bool isBesidePanel =
				((_gameHelper->ScreenOpenMode() & 1) && posFromGameF.x >= _gameSize.width / 2) ||
				((_gameHelper->ScreenOpenMode() & 2) && posFromGameF.x <= _gameSize.width / 2);

			if (isBesidePanel || !isNear)
			{
				tm.currentPos = posFromGameF;
			}

			textIndex = i;
			break;
		}

		if (isNear)
		{
			const float distance = sqrtf((float)(dx * dx + dy * dy));

			if (nearIndex < 0 || distance <= nearDistance - clearlyCloser)
			{
				nearIndex = i;
				nearDistance = distance;
				isAmbiguous = false;
			}
			else
			{
				isAmbiguous = true;
				nearDistance = min(nearDistance, distance);
			}
		}
	}

	if (textIndex < 0 && nearIndex >= 0 && !isAmbiguous)
	{
		textIndex = nearIndex;
		_textMotions.items[textIndex].textAddress = textAddress;
	}

	if (textIndex < 0)
	{
		if (_textsCount >= (int32_t)_textMotions.capacity)
		{
			D2DX_DEBUG_LOG("TMP: Too many texts.");
			return { 0, 0 };
		}

		textIndex = _textsCount++;
		_textMotions.items[textIndex].textAddress = textAddress;
		_textMotions.items[textIndex].textHash = textHash;
		_textMotions.items[textIndex].currentPos = posFromGameF;
	}

	TextMotion& tm = _textMotions.items[textIndex];
	tm.targetPos = posFromGameF;
	tm.gamePos = posFromGame;
	tm.lastUsedFrame = _frame;
	return { (int32_t)(tm.currentPos.x - posFromGame.x), (int32_t)(tm.currentPos.y - posFromGame.y) };
}
