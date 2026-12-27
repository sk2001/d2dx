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
#include "GpuTimer.h"

using namespace d2dx;

_Use_decl_annotations_
GpuTimer::GpuTimer(
	ID3D11Device* device,
	ID3D11DeviceContext* deviceContext) :
	_deviceContext{ deviceContext }
{
	const D3D11_QUERY_DESC disjointDesc{ D3D11_QUERY_TIMESTAMP_DISJOINT, 0 };
	const D3D11_QUERY_DESC timestampDesc{ D3D11_QUERY_TIMESTAMP, 0 };

	for (auto& slot : _slots)
	{
		/* Without the queries the game still runs, the times are just not measured. */
		_available = _available && SUCCEEDED(device->CreateQuery(&disjointDesc, slot.disjoint.GetAddressOf()));

		for (auto& timestamp : slot.timestamps)
		{
			_available = _available && SUCCEEDED(device->CreateQuery(&timestampDesc, timestamp.GetAddressOf()));
		}
	}
}

void GpuTimer::BeginFrame()
{
	if (!_available || _recording || !FrameMonitor::Instance().IsEnabled())
	{
		return;
	}

	Collect();

	Slot& slot = _slots[_write];

	/* The graphics card is far behind: this frame is not measured. */
	if (slot.pending)
	{
		return;
	}

	_deviceContext->Begin(slot.disjoint.Get());
	_recording = true;
	_nextMark = 0;
	Mark(GpuMark::Game);
}

_Use_decl_annotations_
void GpuTimer::Mark(
	GpuMark mark)
{
	if (!_recording || (int32_t)mark != _nextMark)
	{
		return;
	}

	Slot& slot = _slots[_write];
	_deviceContext->End(slot.timestamps[_nextMark++].Get());

	if (mark == GpuMark::End)
	{
		_deviceContext->End(slot.disjoint.Get());
		slot.pending = true;
		_write = (_write + 1) % SlotCount;
		_recording = false;
	}
}

void GpuTimer::Collect()
{
	while (_slots[_read].pending)
	{
		Slot& slot = _slots[_read];
		D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint;

		if (_deviceContext->GetData(slot.disjoint.Get(), &disjoint, sizeof(disjoint), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK)
		{
			return;
		}

		uint64_t timestamps[(int32_t)GpuMark::Count] = {};
		bool complete = true;

		for (int32_t i = 0; i < (int32_t)GpuMark::Count; ++i)
		{
			complete = complete && _deviceContext->GetData(slot.timestamps[i].Get(), &timestamps[i], sizeof(timestamps[i]), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK;
		}

		if (!complete)
		{
			return;
		}

		/* A change of the clock of the graphics card during the frame makes its times meaningless. */
		if (!disjoint.Disjoint && disjoint.Frequency)
		{
			FrameMonitor::Instance().AddGpuFrame(FrameMonitor::GpuTimes(timestamps, disjoint.Frequency));
		}

		slot.pending = false;
		_read = (_read + 1) % SlotCount;
	}
}
