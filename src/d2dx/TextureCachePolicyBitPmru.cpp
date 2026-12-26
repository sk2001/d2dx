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
#include "TextureCachePolicyBitPmru.h"
#include "ISimd.h"

using namespace d2dx;

_Use_decl_annotations_
TextureCachePolicyBitPmru::TextureCachePolicyBitPmru(
	uint32_t capacity,
	const std::shared_ptr<ISimd>& simd) :
	_capacity{ capacity },
	_contentKeys{ capacity, true },
	_usedInFrameBits{ capacity >> 5, true },
	_mruBits{ capacity >> 5, true }
{
	assert(!(capacity & 63));
	assert(capacity < 0xFFFF);
	assert(simd);

	/* At most half of the slots are used, which keeps the searches short. */
	uint32_t slotBits = 1;
	while ((1u << slotBits) < capacity * 2)
	{
		++slotBits;
	}

	_slots = Buffer<uint16_t>(1u << slotBits, true);
	_slotShift = 32 - slotBits;
}

_Use_decl_annotations_
uint32_t TextureCachePolicyBitPmru::HomeSlot(
	uint32_t contentKey) const
{
	return (contentKey * 2654435761u) >> _slotShift;
}

_Use_decl_annotations_
void TextureCachePolicyBitPmru::AddToTable(
	int32_t index)
{
	const uint32_t mask = _slots.capacity - 1;
	uint32_t slot = HomeSlot(_contentKeys.items[index]);

	while (_slots.items[slot])
	{
		slot = (slot + 1) & mask;
	}

	_slots.items[slot] = (uint16_t)(index + 1);
}

_Use_decl_annotations_
void TextureCachePolicyBitPmru::RemoveFromTable(
	int32_t index)
{
	const uint32_t mask = _slots.capacity - 1;
	uint32_t hole = HomeSlot(_contentKeys.items[index]);

	while (_slots.items[hole] != index + 1)
	{
		assert(_slots.items[hole]);
		hole = (hole + 1) & mask;
	}

	/* The following entries are moved back, so that no search stops at the hole before reaching them. */
	for (uint32_t slot = (hole + 1) & mask; _slots.items[slot]; slot = (slot + 1) & mask)
	{
		const uint32_t home = HomeSlot(_contentKeys.items[_slots.items[slot] - 1]);

		if (((slot - home) & mask) >= ((slot - hole) & mask))
		{
			_slots.items[hole] = _slots.items[slot];
			hole = slot;
		}
	}

	_slots.items[hole] = 0;
}

_Use_decl_annotations_
int32_t TextureCachePolicyBitPmru::Find(
	uint32_t contentKey,
	int32_t lastIndex)
{
	assert(contentKey != 0);

	if (_capacity == 0)
	{
		return -1;
	}

	if (lastIndex >= 0 && lastIndex < (int32_t)_capacity &&
		contentKey == _contentKeys.items[lastIndex])
	{
		_usedInFrameBits.items[lastIndex >> 5] |= 1 << (lastIndex & 31);
		_mruBits.items[lastIndex >> 5] |= 1 << (lastIndex & 31);
		return lastIndex;
	}

	const uint32_t mask = _slots.capacity - 1;

	for (uint32_t slot = HomeSlot(contentKey); _slots.items[slot]; slot = (slot + 1) & mask)
	{
		const int32_t findIndex = _slots.items[slot] - 1;

		if (_contentKeys.items[findIndex] == contentKey)
		{
			_usedInFrameBits.items[findIndex >> 5] |= 1 << (findIndex & 31);
			_mruBits.items[findIndex >> 5] |= 1 << (findIndex & 31);
			return findIndex;
		}
	}

	return -1;
}

_Use_decl_annotations_
int32_t TextureCachePolicyBitPmru::Insert(
	uint32_t contentKey,
	bool& evicted)
{
	if (_capacity == 0)
	{
		evicted = false;
		return -1;
	}

	int32_t replacementIndex = -1;

	for (uint32_t i = 0; i < _mruBits.capacity; ++i)
	{
		DWORD ri;
		if (BitScanForward(&ri, (DWORD)~_mruBits.items[i]))
		{
			replacementIndex = (int32_t)(i * 32 + ri);
			break;
		}
	}

	if (replacementIndex < 0)
	{
		memcpy(_mruBits.items, _usedInFrameBits.items, sizeof(uint32_t) * _mruBits.capacity);

		for (uint32_t i = 0; i < _mruBits.capacity; ++i)
		{
			DWORD ri;
			if (BitScanForward(&ri, (DWORD)~_mruBits.items[i]))
			{
				replacementIndex = (int32_t)(i * 32 + ri);
				break;
			}
		}
	}

	if (replacementIndex < 0)
	{
		D2DX_LOG("All texture atlas entries used in a single frame, starting over!");
		memset(_mruBits.items, 0, sizeof(uint32_t) * _mruBits.capacity);
		memset(_usedInFrameBits.items, 0, sizeof(uint32_t) * _usedInFrameBits.capacity);

		for (uint32_t i = 0; i < _mruBits.capacity; ++i)
		{
			DWORD ri;
			if (BitScanForward(&ri, (DWORD)~_mruBits.items[i]))
			{
				replacementIndex = (int32_t)(i * 32 + ri);
				break;
			}
		}
	}

	_mruBits.items[replacementIndex >> 5] |= 1 << (replacementIndex & 31);
	_usedInFrameBits.items[replacementIndex >> 5] |= 1 << (replacementIndex & 31);

	evicted = _contentKeys.items[replacementIndex] != 0;

	if (evicted)
	{
		RemoveFromTable(replacementIndex);
	}
	else
	{
		++_usedCount;
	}

	_contentKeys.items[replacementIndex] = contentKey;
	AddToTable(replacementIndex);

	return replacementIndex;
}

void TextureCachePolicyBitPmru::OnNewFrame()
{
	memset(_usedInFrameBits.items, 0, sizeof(uint32_t) * _usedInFrameBits.capacity);
}

uint32_t TextureCachePolicyBitPmru::GetUsedCount() const
{
	return _usedCount;
}
