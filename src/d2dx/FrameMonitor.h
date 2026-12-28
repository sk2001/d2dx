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
#include <string>

namespace d2dx
{
	enum class FrameTimer
	{
		Submit,		/* draw calls and texture calls of the game */
		Upload,		/* new textures sent to the GPU, part of Submit */
		Swap,		/* the whole buffer swap */
		Present,	/* part of Swap */
		Limiter,	/* part of Swap */
		Count
	};

	/* The points of a frame at which the graphics card records the time: each part ends where the next starts. */
	enum class GpuMark
	{
		Game,			/* the draw calls of the game */
		AntiAliasing,	/* gamma correction and SMAA */
		Upscale,		/* the passes of the filters made of several */
		Scale,			/* scaling to the screen, sharpening and text */
		End,
		Count
	};

	static constexpr int32_t GpuPartCount = (int32_t)GpuMark::End;

	struct GpuFrame final
	{
		float partMs[GpuPartCount] = {};
	};

	struct GpuSummary final
	{
		uint32_t frames = 0;
		float sumMs[GpuPartCount] = {};
		float worstMs = 0;			/* the longest whole frame */

		void Add(
			_In_ const GpuFrame& frame);
	};

	struct FrameSample
	{
		float totalMs = 0;
		float timerMs[(int32_t)FrameTimer::Count] = {};
		uint32_t uploads = 0;
		uint32_t uploadedBytes = 0;
		uint32_t vertices = 0;
		uint32_t batches = 0;
		uint32_t sleepMs = 0;
		uint32_t vertexBufferDiscards = 0;
		uint32_t reads = 0;			/* file reads of the whole process during the frame */
		uint64_t readBytes = 0;
		uint32_t pageFaults = 0;
		int32_t filtering = -1;		/* a FilteringOption, or -1 if not known */
		bool smaa = false;
	};

	/*
		Writes d2dx_hitches.txt: one line for each frame of a game that took too long, and a summary
		every minute, to tell apart the causes of stutters (D2DX, the game, memory, a slowed down CPU).
		Only the thread that renders the game may call it.
	*/
	class FrameMonitor final
	{
	public:
		static constexpr float HitchMs = 33.4f;

		/* How long a frame must take to be a hitch: longer than HitchMs under a low frame rate limit. */
		static float HitchThresholdMs(
			_In_ int32_t fpsLimit)
		{
			const float limitedMs = fpsLimit > 0 ? 1500.0f / fpsLimit : 0.0f;
			return limitedMs > HitchMs ? limitedMs : HitchMs;
		}

		void SetFrameLimit(
			_In_ int32_t fpsLimit)
		{
			_hitchMs = HitchThresholdMs(fpsLimit);
		}

		/* A frame that still runs after this long is a stall: where the rendering thread is gets written. */
		static constexpr uint32_t StallMs = 100;

		static FrameMonitor& Instance();

		/* The name of a FilteringOption, as written in the log. */
		static _Ret_z_ const char* FilterName(
			_In_ int32_t filtering);

		static std::string FormatFrame(
			_In_ const FrameSample& sample);

		static GpuFrame GpuTimes(
			_In_reads_((int32_t)GpuMark::Count) const uint64_t* timestamps,
			_In_ uint64_t frequency);

		/* The average time of each part, or an empty string if nothing was measured. */
		static std::string FormatGpu(
			_In_ const GpuSummary& summary);

		void AddGpuFrame(
			_In_ const GpuFrame& frame);

		/* While disabled, nothing is measured or written. */
		void SetEnabled(
			_In_ bool enabled);

		bool IsEnabled() const
		{
			return _enabled;
		}

		/* Whether to look for stalls, which suspends the rendering thread for a moment. */
		void SetStallLog(
			_In_ bool stallLog)
		{
			_stallLog = stallLog;
		}

		/* The settings of the image, written with the hitches to tell what they were drawn with. */
		void SetImageSettings(
			_In_ int32_t filtering,
			_In_ bool smaa)
		{
			_filtering = filtering;
			_smaa = smaa;
		}

		void AddTime(
			_In_ FrameTimer timer,
			_In_ int64_t startTicks);

		void AddUpload(
			_In_ uint32_t bytes);

		void AddSleep(
			_In_ int32_t ms);

		void AddVertexBufferDiscard();

		void EndFrame(
			_In_ bool isInGame,
			_In_ bool hasFocus,
			_In_ uint32_t vertices,
			_In_ uint32_t batches);

	private:
		void WriteHitch(
			_In_ uint64_t cycles,
			_In_ uint64_t tsc);

		void WriteSummary();

		/* Starts the thread that looks for stalls, once. */
		void StartWatchdog();

		/* Asks another thread for a new CPU performance figure, once a second. */
		void SampleCpuPerformance();

		FrameSample _sample;
		GpuSummary _gpu;
		int64_t _frameStart = 0;
		int64_t _summaryStart = 0;
		uint64_t _lastCycles = 0;
		uint64_t _lastTsc = 0;
		uint32_t _lastPageFaults = 0;
		uint64_t _lastReads = 0;
		uint64_t _lastReadBytes = 0;
		int64_t _cpuSampleStart = 0;
		uint32_t _cpuSum = 0;
		uint32_t _cpuSamples = 0;
		int32_t _cpuMin = -1;
		float _worstMs = 0;
		uint32_t _frames = 0;
		uint32_t _hitches = 0;
		uint32_t _linesLeft = 2000;
		bool _wasInGame = false;
		bool _enabled = true;
		float _hitchMs = HitchMs;
		bool _stallLog = false;
		int32_t _filtering = -1;
		bool _smaa = false;
	};

	/* Adds the time until the end of the scope to one of the timers of the current frame. */
	class ScopedFrameTimer final
	{
	public:
		explicit ScopedFrameTimer(
			_In_ FrameTimer timer);

		~ScopedFrameTimer();

		ScopedFrameTimer(const ScopedFrameTimer&) = delete;
		ScopedFrameTimer& operator=(const ScopedFrameTimer&) = delete;

	private:
		FrameTimer _timer;
		int64_t _start;
	};
}
