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

#include "FrameMonitor.h"

#include <d3d11.h>
#include <wrl/client.h>

namespace d2dx
{
	/*
		Measures how long the graphics card takes to draw each part of a frame, with timestamp queries.
		The results are read a few frames later, without ever waiting for the graphics card.
		The marks of a frame are made in the order of GpuMark, from Game to End.
	*/
	class GpuTimer final
	{
	public:
		GpuTimer(
			_In_ ID3D11Device* device,
			_In_ ID3D11DeviceContext* deviceContext);

		/* Records that a part of the frame starts here. Does nothing unless the frame was started. */
		void Mark(
			_In_ GpuMark mark);

		/* Starts the measure of a frame, and hands the finished ones to the FrameMonitor. */
		void BeginFrame();

	private:
		static constexpr int32_t SlotCount = 8;

		struct Slot final
		{
			Microsoft::WRL::ComPtr<ID3D11Query> disjoint;
			Microsoft::WRL::ComPtr<ID3D11Query> timestamps[(int32_t)GpuMark::Count];
			bool pending = false;
		};

		void Collect();

		ID3D11DeviceContext* _deviceContext;
		Slot _slots[SlotCount];
		int32_t _write = 0;
		int32_t _read = 0;
		int32_t _nextMark = 0;
		bool _recording = false;
		bool _available = true;
	};
}
