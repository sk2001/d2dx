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
#pragma once

#include "IRenderContext.h"
#include "GpuTimer.h"
#include "Overlay.h"
#include "Utils.h"
#include "ITextureCache.h"
#include "RenderContextResources.h"
#include "Types.h"

namespace d2dx
{
	class Vertex;
	class Batch;

	enum class RenderContextSyncStrategy
	{
		AllowTearing = 0,
		Interval0 = 1,
		FrameLatencyWaitableObject = 2,
		Interval1 = 3,
	};

	enum class RenderContextSwapStrategy
	{
		FlipDiscard = 0,
		Discard = 1,
	};

	enum class RenderContextBackbufferSizingStrategy
	{
		SetSourceSize = 0,
		ResizeBuffers = 1,
	};

	class RenderContext final : public IRenderContext
	{
	public:
		RenderContext(
			_In_ HWND hWnd,
			_In_ Size gameSize,
			_In_ Size windowSize,
			_In_ ScreenMode initialScreenMode,
			_In_ ID2DXContext* d2dxContext);
		
		virtual ~RenderContext() noexcept { SetCrashDiagnosticProvider(nullptr, nullptr); }

		virtual HWND GetHWnd() const override;

		virtual void LoadGammaTable(
			_In_reads_(valueCount) const uint32_t* values,
			_In_ uint32_t valueCount) override;

		virtual void BeginGpuFrame() override;

		virtual uint32_t BulkWriteVertices(
			_In_reads_(vertexCount) const Vertex* vertices,
			_In_ uint32_t vertexCount) override;

		virtual TextureCacheLocation UpdateTexture(
			_In_ const Batch& batch,
			_In_reads_(tmuDataSize) const uint8_t* tmuData,
			_In_ uint32_t tmuDataSize) override;

		virtual void Draw(
			_In_ const Batch& batch,
			_In_ uint32_t startVertexLocation) override;

		virtual void Present() override;

		virtual bool IsDeviceLost() const override
		{
			return _deviceLost;
		}

		virtual void Release() override;

		virtual Size GetWindowSize() const override
		{
			return _windowSize;
		}

		/* Undoes what the constructor hooks to the object, also when it failed half way. */
		static void Detach(
			_In_ HWND hWnd);

		virtual void SetFrameHasText(
			_In_ bool hasText) override
		{
			_frameHasText = hasText;
		}

		virtual void WriteToScreen(
			_In_reads_(width* height) const uint32_t* pixels,
			_In_ int32_t width,
			_In_ int32_t height,
			_In_ bool isCinematic) override;

		virtual void SetPalette(
			_In_ int32_t paletteIndex,
			_In_reads_(256) const uint32_t* palette) override;

		virtual const Options& GetOptions() const override;

		virtual ITextureCache* GetTextureCache(
			_In_ const Batch& batch) const override;

		virtual void SetSizes(
			_In_ Size gameSize,
			_In_ Size windowSize) override;

		virtual void GetCurrentMetrics(
			_Out_opt_ Size* gameSize,
			_Out_opt_ Rect* renderRect,
			_Out_opt_ Size* desktopSize) const override;

		virtual void ToggleFullscreen() override;

		virtual int32_t GetWindowMode() const override;

		virtual void RequestWindowUpdate(
			_In_ int32_t mode) override;

		virtual void RefreshCursorClip() override;

		virtual void RequestScreenshot() override;

		virtual std::string GetDiagnosticText() const override;

		void ApplyPendingWindowUpdate();

		void SetHasFocus(
			_In_ bool hasFocus);

		void OnWindowMoved();

		bool HandleOverlayMessage(
			_In_ HWND hWnd,
			_In_ UINT uMsg,
			_In_ WPARAM wParam,
			_In_ LPARAM lParam,
			_Out_ LRESULT* result);

		virtual float GetFrameTime() const override;
		virtual int32_t GetFrameTimeFp() const override;

		virtual ScreenMode GetScreenMode() const override;

		void ClipCursor();
		void UnclipCursor();

	private:
		bool IsIntegerScale() const;

		void UpdateViewport(
			_In_ Rect rect,
			_In_ int32_t viewportScale = 1);

		/* The size the game image is rendered at: the game size, or twice that with Scale2x. */
		Size GetInternalSize() const { return { _gameSize.width * _textureScale, _gameSize.height * _textureScale }; }

		void SetRenderTargets(
			_In_opt_ ID3D11RenderTargetView* rtv0,
			_In_opt_ ID3D11RenderTargetView* rtv1);

		void SetRasterizerState(
			_In_ ID3D11RasterizerState* rasterizerState);

		void SetBlendState(
			_In_ AlphaBlend alphaBlend);

		uint32_t UpdateVerticesWithFullScreenTriangle(
			_In_ Size srcSize,
			_In_ Size srcTextureSize,
			_In_ Rect dstRect);

		bool IsFrameLatencyWaitableObjectSupported() const;

		bool IsAllowTearingFlagSupported() const;

		void ResizeBackbuffer();

		void SetShaderState(
			_In_opt_ ID3D11VertexShader* vs,
			_In_opt_ ID3D11PixelShader* ps,
			_In_opt_ ID3D11ShaderResourceView* psSrv0,
			_In_opt_ ID3D11ShaderResourceView* psSrv1);

		void SetBlendState(
			_In_ ID3D11BlendState* blendState);

		struct Constants final
		{
			float screenSize[2] = { 0.0f, 0.0f };
			float invScreenSize[2] = { 0.0f, 0.0f };
			uint32_t flags[4] = { 0, 0, 0, 0 };
			float effects[4] = { 0.0f, 0.0f, 0.0f, 0.0f }; /* scanlines, sharpness, internal width and height */
			float textureScale[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
		};

		static_assert(sizeof(Constants) == 16 * 4, "size of Constants");

		struct DeviceContextState final
		{
			Constants constants;
			ID3D11RasterizerState* rs = nullptr;
			ID3D11VertexShader* vs = nullptr;
			ID3D11PixelShader* ps = nullptr;
			ID3D11BlendState* bs = nullptr;
			ID3D11ShaderResourceView* psSrv0 = nullptr;
			ID3D11ShaderResourceView* psSrv1 = nullptr;
			ID3D11RenderTargetView* rtv0 = nullptr;
			ID3D11RenderTargetView* rtv1 = nullptr;
		};

		ScreenMode _screenMode = ScreenMode::Windowed;
		ComPtr<ID3D11Device> _device;
		ComPtr<ID3D11Device3> _device3;
		ComPtr<ID3D11DeviceContext> _deviceContext;
		ComPtr<ID3D11DeviceContext1> _deviceContext1;
		ComPtr<IDXGISwapChain1> _swapChain1;
		ComPtr<IDXGISwapChain2> _swapChain2;
		struct RenderTexture final
		{
			ComPtr<ID3D11RenderTargetView> rtv;
			ComPtr<ID3D11ShaderResourceView> srv;
			Size size = { 0, 0 };
			DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
		};

		ComPtr<ID3D11RenderTargetView> _backbufferRtv;
		RenderTexture _scaledImage;
		RenderTexture _passTextures[5];
		RenderTexture _upscaledImage;
		RenderTexture _smaaEdges;
		RenderTexture _smaaWeights;

		/* Anti-aliases the gamma corrected image into the game framebuffer. Returns false if it could not. */
		bool DrawSmaa();
		int32_t _textureScale = 1;
		bool _frameHasText = false;
		bool _deviceLost = false;

		/* Returns false, and remembers it, if the device was lost. Any other failure is fatal. */
		bool CheckDevice(
			_In_ HRESULT hr,
			_In_z_ const char* operation);
		uint32_t _upscaleFactor = 1;
		std::unique_ptr<RenderContextResources> _resources;
		std::unique_ptr<GpuTimer> _gpuTimer;

		uint32_t _frameCount = 0;
		Size _gameSize = { 0, 0 };
		Rect _renderRect = { 0,0,0,0 };
		Size _windowSize = { 0,0 };
		Size _desktopSize = { 0,0 };
		Offset _desktopOrigin = { 0,0 };
		int32_t _desktopClientMaxHeight = 0;
		bool _hasForcedMonitor = false;
		RECT _forcedMonitorWorkArea = { 0,0,0,0 };
		bool _borderless = false;
		int32_t _pendingWindowMode = -1;
		bool _pendingWindowUpdate = false;
		std::unique_ptr<Overlay> _overlay;

		void SelectMonitor();
		void ApplyMonitorChange();

		Rect ComputeRenderRect(
			_In_ Size gameSize,
			_In_ Size displaySize,
			_In_ bool wide) const;

		bool _hasFocus = true;
		int32_t _autoFpsLimit = 0;
		double _autoFpsLimitCheckedMs = 0.0;

		int32_t GetAutoFpsLimit();
		int32_t _appliedMonitor = 0;
		void SaveScreenshot();
		bool PrepareTexture(
			_Inout_ RenderTexture& texture,
			_In_ Size size,
			_In_ DXGI_FORMAT format);

		/* For the filters made of several passes: returns the upscaled game image, or nullptr. */
		ID3D11ShaderResourceView* UpscaleGameImage(
			_In_ FilteringOption filtering,
			_In_ ID3D11ShaderResourceView* gameImage,
			_Out_ Size* upscaledSize);

		void DrawPass(
			_In_ RenderContextPixelShader pixelShader,
			_In_ ID3D11ShaderResourceView* input0,
			_In_opt_ ID3D11ShaderResourceView* input1,
			_In_ const RenderTexture& target);
		void LimitFrameRate(
			_In_ int32_t fps);

		bool _screenshotRequested = false;
		int64_t _limiterNextTicks = 0;
		EventHandle _limiterTimer;
		uint32_t _vbWriteIndex = 0;
		uint32_t _vbCapacity = 0;
		Constants _constants;
		RenderContextSyncStrategy _syncStrategy = RenderContextSyncStrategy::AllowTearing;
		RenderContextSwapStrategy _swapStrategy = RenderContextSwapStrategy::FlipDiscard;
		RenderContextBackbufferSizingStrategy _backbufferSizingStrategy = RenderContextBackbufferSizingStrategy::SetSourceSize;
		DWORD _swapChainCreateFlags = 0;
		bool _dxgiAllowTearingFlagSupported = false;
		bool _frameLatencyWaitableObjectSupported = false;
		D3D_FEATURE_LEVEL _featureLevel = D3D_FEATURE_LEVEL_11_0;
		HWND _hWnd = nullptr;
		ID2DXContext* _d2dxContext = nullptr;
		DeviceContextState _shadowState;
		EventHandle _frameLatencyWaitableObject;
		int64_t _timeStart;
		bool _hasAdjustedWindowPlacement = false;

		double _prevTime = 0.0;
		double _frameTimeMs;
	};
}