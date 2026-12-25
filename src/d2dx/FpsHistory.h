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

#include <cstdint>

namespace d2dx
{
	/* The frame rate of the last ten seconds, one sample per tenth of a second, for the overlay graph. */
	class FpsHistory final
	{
	public:
		static constexpr int32_t Capacity = 100;

		/* Call once per presented frame. 'ticks' is a monotonic clock running at 'ticksPerSecond'. */
		void AddFrame(
			int64_t ticks,
			int64_t ticksPerSecond)
		{
			if (!_started)
			{
				_started = true;
				_startTicks = ticks;
				return;
			}

			++_frames;
			const int64_t elapsed = ticks - _startTicks;

			if (elapsed * 10 < ticksPerSecond)
			{
				return;
			}

			_samples[_next] = (float)((double)_frames * (double)ticksPerSecond / (double)elapsed);
			_next = (_next + 1) % Capacity;
			_count = _count < Capacity ? _count + 1 : Capacity;
			_startTicks = ticks;
			_frames = 0;
		}

		void Reset()
		{
			*this = FpsHistory();
		}

		/* The samples form a ring: the oldest one is at GetOffset(). */
		const float* GetSamples() const { return _samples; }
		int32_t GetCount() const { return _count; }
		int32_t GetOffset() const { return _count < Capacity ? 0 : _next; }

		/* 0 when there is no sample yet. */
		float GetMin() const
		{
			float result = _count > 0 ? _samples[0] : 0.0f;
			for (int32_t i = 1; i < _count; ++i)
			{
				result = _samples[i] < result ? _samples[i] : result;
			}
			return result;
		}

		float GetMax() const
		{
			float result = 0.0f;
			for (int32_t i = 0; i < _count; ++i)
			{
				result = _samples[i] > result ? _samples[i] : result;
			}
			return result;
		}

	private:
		float _samples[Capacity] = {};
		int32_t _count = 0;
		int32_t _next = 0;
		int32_t _frames = 0;
		int64_t _startTicks = 0;
		bool _started = false;
	};
}
