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
#include "Batch.h"
#include "D2DXContextFactory.h"
#include "RenderContext.h"
#include "Version.h"
#include "../../thirdparty/stb/stb_image_write.h"
#include "Metrics.h"
#include "TextureCache.h"
#include "Vertex.h"
#include "Utils.h"
#include "FrameMonitor.h"

#define MAX_FRAME_LATENCY 1
#undef ALLOW_SET_SOURCE_SIZE

using namespace d2dx;
using namespace std;

extern int (WINAPI* ShowCursor_Real)(
	_In_ BOOL bShow);

extern BOOL(WINAPI* SetWindowPos_Real)(
	_In_ HWND hWnd,
	_In_opt_ HWND hWndInsertAfter,
	_In_ int X,
	_In_ int Y,
	_In_ int cx,
	_In_ int cy,
	_In_ UINT uFlags);

static LRESULT CALLBACK d2dxSubclassWndProc(HWND hWnd, UINT uMsg, WPARAM wParam,
	LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);

_Use_decl_annotations_
RenderContext::RenderContext(
	HWND hWnd,
	Size gameSize,
	Size windowSize,
	ScreenMode initialScreenMode,
	ID2DXContext* d2dxContext)
{
	_screenMode = initialScreenMode;

	_timeStart = TimeStart();

	_hWnd = hWnd;
	_d2dxContext = d2dxContext;

	memset(&_shadowState, 0, sizeof(_shadowState));

	_borderless = _d2dxContext->GetOptions().GetFlag(OptionsFlag::Borderless);
	SelectMonitor();

	_gameSize = gameSize;
	_windowSize = windowSize;
	_renderRect = ComputeRenderRect(
		gameSize,
		_screenMode == ScreenMode::FullscreenDefault ? _desktopSize : _windowSize,
		!_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoWide));

#ifndef NDEBUG
	ShowCursor_Real(TRUE);
#endif

	RECT clientRect;
	GetClientRect(hWnd, &clientRect);

	SetWindowSubclass((HWND)hWnd, d2dxSubclassWndProc, 1234, (DWORD_PTR)this);

	_featureLevel = D3D_FEATURE_LEVEL_11_0;
	D3D_FEATURE_LEVEL requestedFeatureLevels[] =
	{
		D3D_FEATURE_LEVEL_11_1,
		D3D_FEATURE_LEVEL_11_0,
		D3D_FEATURE_LEVEL_10_1
	};

	_dxgiAllowTearingFlagSupported = IsAllowTearingFlagSupported();
	_frameLatencyWaitableObjectSupported = false; //  IsFrameLatencyWaitableObjectSupported();

	_swapChainCreateFlags = 0;

	/* The tearing flag is always set when supported, so that VSync can be toggled at runtime. */
	if (_dxgiAllowTearingFlagSupported)
	{
		_swapChainCreateFlags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
	}

	if (_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoVSync))
	{
		if (_dxgiAllowTearingFlagSupported)
		{
			_syncStrategy = RenderContextSyncStrategy::AllowTearing;
			D2DX_LOG("Using 'AllowTearing' sync strategy.")
		}
		else
		{
			_syncStrategy = RenderContextSyncStrategy::Interval0;
			D2DX_LOG("Using 'Interval0' sync strategy.")
		}
	}
	else
	{
		if (_frameLatencyWaitableObjectSupported)
		{
			_syncStrategy = RenderContextSyncStrategy::FrameLatencyWaitableObject;
			_swapChainCreateFlags |= DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
			D2DX_LOG("Using 'FrameLatencyWaitableObject' sync strategy.")
		}
		else
		{
			_syncStrategy = RenderContextSyncStrategy::Interval1;
			D2DX_LOG("Using 'Interval1' sync strategy.")
		}
	}

	if (GetWindowsVersion().major >= 10)
	{
		_swapStrategy = RenderContextSwapStrategy::FlipDiscard;
		D2DX_LOG("Using 'FlipDiscard' swap strategy.")
	}
	else
	{
		_swapStrategy = RenderContextSwapStrategy::Discard;
		D2DX_LOG("Using 'Discard' swap strategy.")
	}

	DXGI_SWAP_CHAIN_DESC swapChainDesc;
	ZeroMemory(&swapChainDesc, sizeof(swapChainDesc));
	swapChainDesc.BufferCount = 2;
	swapChainDesc.BufferDesc.Width = _desktopSize.width;
	swapChainDesc.BufferDesc.Height = _desktopSize.height;
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDesc.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.OutputWindow = hWnd;
	swapChainDesc.BufferDesc.RefreshRate.Numerator = 0;
	swapChainDesc.BufferDesc.RefreshRate.Denominator = 0;
	swapChainDesc.SwapEffect = _swapStrategy == RenderContextSwapStrategy::FlipDiscard ? DXGI_SWAP_EFFECT_FLIP_DISCARD : DXGI_SWAP_EFFECT_DISCARD;
	swapChainDesc.Flags = _swapChainCreateFlags;
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.SampleDesc.Quality = 0;
	swapChainDesc.Windowed = TRUE;

#ifdef NDEBUG
	uint32_t flags = 0;
#else
	uint32_t flags = D3D11_CREATE_DEVICE_DEBUG;
#endif

	ComPtr<IDXGISwapChain> swapChain;

	D2DX_CHECK_HR(
		D3D11CreateDeviceAndSwapChain(
			NULL,
			D3D_DRIVER_TYPE_HARDWARE,
			NULL,
			flags,
			requestedFeatureLevels,
			ARRAYSIZE(requestedFeatureLevels),
			D3D11_SDK_VERSION,
			&swapChainDesc,
			swapChain.GetAddressOf(),
			&_device,
			&_featureLevel,
			&_deviceContext));

	D2DX_LOG("Created device supports %s.",
		_featureLevel == D3D_FEATURE_LEVEL_11_1 ? "D3D_FEATURE_LEVEL_11_1" :
		_featureLevel == D3D_FEATURE_LEVEL_11_0 ? "D3D_FEATURE_LEVEL_11_0" :
		_featureLevel == D3D_FEATURE_LEVEL_10_1 ? "D3D_FEATURE_LEVEL_10_1" : "unknown");

	D2DX_CHECK_HR(
		swapChain.As(&_swapChain1));

	ComPtr<IDXGIFactory> dxgiFactory;
	_swapChain1->GetParent(IID_PPV_ARGS(&dxgiFactory));
	if (dxgiFactory)
	{
		dxgiFactory->MakeWindowAssociation(hWnd, DXGI_MWA_NO_WINDOW_CHANGES);
	}

	_swapChain1.As(&_swapChain2);

#ifdef ALLOW_SET_SOURCE_SIZE
	if (_swapChain2)
	{
		_backbufferSizingStrategy = RenderContextBackbufferSizingStrategy::SetSourceSize;
		D2DX_LOG("Using 'SetSourceSize' backbuffer sizing strategy.");

		if (!_options.noVSync && _frameLatencyWaitableObjectSupported)
		{
			D2DX_LOG("Will sync using IDXGISwapChain2::GetFrameLatencyWaitableObject.");
			_frameLatencyWaitableObject = _swapChain2->GetFrameLatencyWaitableObject();
		}
	}
	else
#endif
	{
		_backbufferSizingStrategy = RenderContextBackbufferSizingStrategy::ResizeBuffers;
		D2DX_LOG("Using 'ResizeBuffers' backbuffer sizing strategy.")
	}

	if (SUCCEEDED(_deviceContext->QueryInterface(IID_PPV_ARGS(&_deviceContext1))))
	{
		D2DX_LOG("Device context supports ID3D11DeviceContext1. Will use this to discard resources and views.");
	}
	else
	{
		D2DX_LOG("Device context does not support ID3D11DeviceContext1.");
	}

	if (_syncStrategy == RenderContextSyncStrategy::FrameLatencyWaitableObject)
	{
		assert(_swapChain2);
		if (_swapChain2)
		{
			D2DX_LOG("Setting maximum frame latency to %i.", MAX_FRAME_LATENCY);
			D2DX_CHECK_HR(
				_swapChain2->SetMaximumFrameLatency(MAX_FRAME_LATENCY));
		}
	}
	else
	{
		ComPtr<IDXGIDevice1> dxgiDevice1;
		if (SUCCEEDED(_swapChain1->GetDevice(IID_PPV_ARGS(&dxgiDevice1))))
		{
			D2DX_LOG("Setting maximum frame latency to %i.", MAX_FRAME_LATENCY);
			D2DX_CHECK_HR(
				dxgiDevice1->SetMaximumFrameLatency(MAX_FRAME_LATENCY));
		}
	}

	// get a pointer directly to the back buffer
	ComPtr<ID3D11Texture2D> backbuffer;
	D2DX_CHECK_HR(
		_swapChain1->GetBuffer(0, __uuidof(ID3D11Texture2D), &backbuffer));

	// create a render target pointing to the back buffer
	D2DX_CHECK_HR(
		_device->CreateRenderTargetView(backbuffer.Get(), nullptr, &_backbufferRtv));

	backbuffer = nullptr;

	float color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	_deviceContext->ClearRenderTargetView(_backbufferRtv.Get(), color);

	/* Room for the largest frame: the game is a 32-bit process, and the driver can keep several copies. */
	_vbCapacity = D2DX_MAX_VERTICES_PER_FRAME;

	_textureScale = _d2dxContext->GetOptions().GetFlag(OptionsFlag::SmoothTextures) ? 2 : 1;

	SetSizes(_gameSize, _windowSize);

	SetCrashDiagnosticProvider(
		[](void* context, char* buffer, size_t bufferSize)
		{
			const std::string text = ((RenderContext*)context)->GetDiagnosticText();
			strncpy_s(buffer, bufferSize, text.c_str(), _TRUNCATE);
		},
		this);

	_overlay = std::make_unique<Overlay>(_hWnd, _device.Get(), _deviceContext.Get(), _d2dxContext, this);

	_gpuTimer = std::make_unique<GpuTimer>(_device.Get(), _deviceContext.Get());

	_resources = std::make_unique<RenderContextResources>(
			_vbCapacity * sizeof(Vertex),
			16 * sizeof(Constants),
			GetInternalSize(),
			_device.Get());

	SetRasterizerState(_resources->GetRasterizerState(true));
	_deviceContext->IASetInputLayout(_resources->GetInputLayout());

	ID3D11Buffer* cb = _resources->GetConstantBuffer();
	_deviceContext->VSSetConstantBuffers(0, 1, &cb);
	_deviceContext->PSSetConstantBuffers(0, 1, &cb);

	ID3D11SamplerState* samplerState[2] =
	{
		_resources->GetSamplerState(RenderContextSamplerState::Point),
		_resources->GetSamplerState(RenderContextSamplerState::Bilinear),
	};

	_deviceContext->PSSetSamplers(0, 2, samplerState);

	SetRenderTargets(
		_resources->GetFramebufferRtv(RenderContextFramebuffer::Game),
		_resources->GetFramebufferRtv(RenderContextFramebuffer::SurfaceId));

	uint32_t stride = sizeof(Vertex);
	uint32_t offset = 0;
	ID3D11Buffer* vbs[1] = { _resources->GetVertexBuffer() };
	_deviceContext->IASetVertexBuffers(0, 1, vbs, &stride, &offset);
}

void RenderContext::Release()
{
	Detach(_hWnd);
	_deviceContext->ClearState();
	_deviceContext->Flush();
}

_Use_decl_annotations_
void RenderContext::Detach(
	HWND hWnd)
{
	RemoveWindowSubclass(hWnd, d2dxSubclassWndProc, 1234);
	SetCrashDiagnosticProvider(nullptr, nullptr);
}

_Use_decl_annotations_
bool RenderContext::CheckDevice(
	HRESULT hr,
	const char* operation)
{
	if (hr != DXGI_ERROR_DEVICE_REMOVED && hr != DXGI_ERROR_DEVICE_RESET && hr != DXGI_ERROR_DEVICE_HUNG &&
		hr != DXGI_ERROR_DRIVER_INTERNAL_ERROR)
	{
		D2DX_CHECK_HR(hr);
		return true;
	}

	if (!_deviceLost)
	{
		_deviceLost = true;
		D2DX_LOG("Graphics device lost in %s: 0x%08x, reason 0x%08x.", operation, (uint32_t)hr, (uint32_t)_device->GetDeviceRemovedReason());
	}

	return false;
}

HWND RenderContext::GetHWnd() const
{
	return _hWnd;
}

void RenderContext::BeginGpuFrame()
{
	_gpuTimer->BeginFrame();
}

_Use_decl_annotations_
void RenderContext::Draw(
	const Batch& batch,
	uint32_t startVertexLocation)
{
	SetBlendState(batch.GetAlphaBlend());

	ITextureCache* atlas = GetTextureCache(batch);

	SetShaderState(
		_resources->GetVertexShader(RenderContextVertexShader::Game),
		_resources->GetPixelShader(RenderContextPixelShader::Game),
		atlas ? atlas->GetSrv(batch.GetTextureAtlas()) : nullptr,
		_resources->GetTexture1DSrv(RenderContextTexture1D::Palette));

	_deviceContext->Draw(batch.GetVertexCount(), startVertexLocation + batch.GetStartVertex());
}

bool RenderContext::IsIntegerScale() const
{
	float scaleX = ((float)_renderRect.size.width / GetInternalSize().width);
	float scaleY = ((float)_renderRect.size.height / GetInternalSize().height);

	return fabs(scaleX - floor(scaleX)) < 0.01 && fabs(scaleY - floor(scaleY)) < 0.01;
}

void RenderContext::Present()
{
	_gpuTimer->Mark(GpuMark::AntiAliasing);

	_deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	float color[] = { .0f, .0f, .0f, .0f };

	SetBlendState(AlphaBlend::Opaque);

	SetRenderTargets(
		_resources->GetFramebufferRtv(RenderContextFramebuffer::GammaCorrected),
		nullptr);

	_deviceContext->ClearRenderTargetView(_resources->GetFramebufferRtv(RenderContextFramebuffer::GammaCorrected), color);
	UpdateViewport({ 0,0,GetInternalSize().width, GetInternalSize().height });

	SetShaderState(
		_resources->GetVertexShader(RenderContextVertexShader::Display),
		_resources->GetPixelShader(RenderContextPixelShader::Gamma),
		_resources->GetFramebufferSrv(RenderContextFramebuffer::Game),
		_resources->GetTexture1DSrv(RenderContextTexture1D::GammaTable));

	auto startVertexLocation = _vbWriteIndex;
	uint32_t vertexCount = UpdateVerticesWithFullScreenTriangle(
		GetInternalSize(),
		_resources->GetFramebufferSize(),
		{ 0,0,GetInternalSize().width, GetInternalSize().height });

	_deviceContext->Draw(vertexCount, startVertexLocation);

	/* SMAA draws into the game framebuffer; without it, the gamma corrected image is used as it is. */
	const bool antiAliased = !_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoAntiAliasing) && DrawSmaa();

	SetRasterizerState(_resources->GetRasterizerState(false));

	const FilteringOption filtering = _d2dxContext->GetOptions().GetFiltering();

	ID3D11ShaderResourceView* gameImage = _resources->GetFramebufferSrv(
		antiAliased ? RenderContextFramebuffer::Game : RenderContextFramebuffer::GammaCorrected);

	Size upscaledSize{ 0, 0 };
	_gpuTimer->Mark(GpuMark::Upscale);
	ID3D11ShaderResourceView* upscaledImage = UpscaleGameImage(filtering, gameImage, &upscaledSize);
	_gpuTimer->Mark(GpuMark::Scale);

	/* FSR and the sharpness setting need a second pass: the scaled image is first drawn aside. */
	const bool sharpen =
		(filtering == FilteringOption::Fsr || _d2dxContext->GetOptions().GetSharpness() > 0) &&
		PrepareTexture(_scaledImage, _renderRect.size, DXGI_FORMAT_R10G10B10A2_UNORM);

	SetRenderTargets(_backbufferRtv.Get(), nullptr);
	_deviceContext->ClearRenderTargetView(_backbufferRtv.Get(), color);

	if (sharpen)
	{
		SetRenderTargets(_scaledImage.rtv.Get(), nullptr);
		UpdateViewport({ 0, 0, _renderRect.size.width, _renderRect.size.height });
	}
	else
	{
		UpdateViewport(_renderRect);
	}

	RenderContextPixelShader pixelShader;
	
	switch (filtering)
	{
	default:
	case FilteringOption::HighQuality:
		pixelShader = IsIntegerScale() ?
			RenderContextPixelShader::DisplayIntegerScale :
			RenderContextPixelShader::DisplayNonintegerScale;
		break;
	case FilteringOption::Bilinear:
		pixelShader = RenderContextPixelShader::DisplayBilinearScale;
		break;
	case FilteringOption::CatmullRom:
		pixelShader = RenderContextPixelShader::DisplayCatmullRomScale;
		break;
	case FilteringOption::Xbr:
		pixelShader = RenderContextPixelShader::DisplayXbrScale;
		break;
	case FilteringOption::Fsr:
		pixelShader = RenderContextPixelShader::DisplayFsrEasuScale;
		break;
	case FilteringOption::Xbrz:
		pixelShader = RenderContextPixelShader::DisplayXbrzScale;
		break;
	case FilteringOption::Crt:
		pixelShader = RenderContextPixelShader::DisplayCrtScale;
		break;
	case FilteringOption::ScaleFx:
		pixelShader = RenderContextPixelShader::DisplayNonintegerScale;
		break;
	case FilteringOption::Anime4k:
	case FilteringOption::Nnedi3:
	case FilteringOption::ArtCnn:
	case FilteringOption::Anime4kL:
		pixelShader = RenderContextPixelShader::DisplayCatmullRomScale;
		break;
	case FilteringOption::Auto:
		pixelShader = IsIntegerScale() ?
			RenderContextPixelShader::DisplayIntegerScale :
			RenderContextPixelShader::DisplayCatmullRomScale;
		break;
	}

	SetShaderState(
		_resources->GetVertexShader(RenderContextVertexShader::Display),
		_resources->GetPixelShader(pixelShader),
		upscaledImage ? upscaledImage : gameImage,
		nullptr);

	startVertexLocation = _vbWriteIndex;
	vertexCount = UpdateVerticesWithFullScreenTriangle(
		upscaledImage ? upscaledSize : GetInternalSize(),
		upscaledImage ? upscaledSize : _resources->GetFramebufferSize(),
		_renderRect);

	_deviceContext->Draw(vertexCount, startVertexLocation);

	SetShaderState(
		nullptr,
		nullptr,
		nullptr,
		nullptr);

	if (sharpen)
	{
		SetRenderTargets(_backbufferRtv.Get(), nullptr);
		UpdateViewport(_renderRect);

		SetShaderState(
			_resources->GetVertexShader(RenderContextVertexShader::Display),
			_resources->GetPixelShader(filtering == FilteringOption::Fsr ?
				RenderContextPixelShader::SharpenRcas :
				RenderContextPixelShader::SharpenCas),
			_scaledImage.srv.Get(),
			nullptr);

		startVertexLocation = _vbWriteIndex;
		vertexCount = UpdateVerticesWithFullScreenTriangle(
			_renderRect.size,
			_renderRect.size,
			_renderRect);

		_deviceContext->Draw(vertexCount, startVertexLocation);

		SetShaderState(
			nullptr,
			nullptr,
			nullptr,
			nullptr);
	}

	/* The filters would distort the letters, so the in-game text is drawn again without them. */
	if (_frameHasText && (filtering != FilteringOption::HighQuality || sharpen))
	{
		SetRenderTargets(_backbufferRtv.Get(), nullptr);
		UpdateViewport(_renderRect);

		SetShaderState(
			_resources->GetVertexShader(RenderContextVertexShader::Display),
			_resources->GetPixelShader(RenderContextPixelShader::TextOverlay),
			gameImage,
			_resources->GetFramebufferSrv(RenderContextFramebuffer::SurfaceId));

		startVertexLocation = _vbWriteIndex;
		vertexCount = UpdateVerticesWithFullScreenTriangle(
			GetInternalSize(),
			_resources->GetFramebufferSize(),
			_renderRect);

		_deviceContext->Draw(vertexCount, startVertexLocation);

		SetShaderState(
			nullptr,
			nullptr,
			nullptr,
			nullptr);
	}

	/* The screenshot and the menu are not measured. */
	_gpuTimer->Mark(GpuMark::End);

#ifndef NDEBUG
	if (!(_frameCount & 255))
	{
		D2DX_LOG("Texture cache use: %u, %u, %u, %u, %u, %u, %u",
			this->_resources->GetTextureCache(8, 8)->GetUsedCount(),
			this->_resources->GetTextureCache(16, 16)->GetUsedCount(),
			this->_resources->GetTextureCache(32, 32)->GetUsedCount(),
			this->_resources->GetTextureCache(64, 64)->GetUsedCount(),
			this->_resources->GetTextureCache(128, 128)->GetUsedCount(),
			this->_resources->GetTextureCache(256, 256)->GetUsedCount(),
			this->_resources->GetTextureCache(256, 128)->GetUsedCount());
	}
#endif

	if (_screenshotRequested)
	{
		_screenshotRequested = false;
		SaveScreenshot();
	}

	if (_overlay)
	{
		_overlay->Render();
	}

	RenderContextSyncStrategy syncStrategy = _syncStrategy;

	if (syncStrategy != RenderContextSyncStrategy::FrameLatencyWaitableObject)
	{
		if (_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoVSync))
		{
			syncStrategy = (_dxgiAllowTearingFlagSupported && _swapStrategy == RenderContextSwapStrategy::FlipDiscard) ?
				RenderContextSyncStrategy::AllowTearing :
				RenderContextSyncStrategy::Interval0;
		}
		else
		{
			syncStrategy = RenderContextSyncStrategy::Interval1;
		}
	}

	const int64_t presentStart = TimeStart();

	switch (syncStrategy)
	{
	case RenderContextSyncStrategy::AllowTearing:
		CheckDevice(_swapChain1->Present(0, DXGI_PRESENT_ALLOW_TEARING), "Present");
		break;
	case RenderContextSyncStrategy::Interval0:
		CheckDevice(_swapChain1->Present(0, 0), "Present");
		break;
	case RenderContextSyncStrategy::FrameLatencyWaitableObject:
		CheckDevice(_swapChain1->Present(0, 0), "Present");
		::WaitForSingleObjectEx(_frameLatencyWaitableObject.Get(), 1000, true);
		break;
	case RenderContextSyncStrategy::Interval1:
		CheckDevice(_swapChain1->Present(1, 0), "Present");
		break;
	}

	FrameMonitor::Instance().AddTime(FrameTimer::Present, presentStart);

	{
		const Options& options = _d2dxContext->GetOptions();

		int32_t fpsLimit = options.GetFpsLimit();

		if (options.GetFlag(OptionsFlag::AutoFpsLimit))
		{
			const int32_t autoLimit = GetAutoFpsLimit();
			if (autoLimit > 0)
			{
				fpsLimit = fpsLimit > 0 ? min(fpsLimit, autoLimit) : autoLimit;
			}
		}

		const int32_t backgroundFpsLimit = options.GetBackgroundFpsLimit();

		if (!_hasFocus && backgroundFpsLimit > 0)
		{
			fpsLimit = fpsLimit > 0 ? min(fpsLimit, backgroundFpsLimit) : backgroundFpsLimit;
		}

		if (fpsLimit > 0)
		{
			ScopedFrameTimer timer{ FrameTimer::Limiter };
			LimitFrameRate(fpsLimit);
		}
	}

	double curTime = TimeEndMs(_timeStart);
	_frameTimeMs = curTime - _prevTime;
	_prevTime = curTime;

	if (_deviceContext1)
	{
		_deviceContext1->DiscardView(_resources->GetFramebufferRtv(RenderContextFramebuffer::Game));
		_deviceContext1->DiscardView(_backbufferRtv.Get());
	}

	_resources->OnNewFrame();

	SetRenderTargets(
		_resources->GetFramebufferRtv(RenderContextFramebuffer::Game),
		_resources->GetFramebufferRtv(RenderContextFramebuffer::SurfaceId)
	);

	_deviceContext->ClearRenderTargetView(_resources->GetFramebufferRtv(RenderContextFramebuffer::Game), color);
	_deviceContext->ClearRenderTargetView(_resources->GetFramebufferRtv(RenderContextFramebuffer::SurfaceId), color);

	UpdateViewport({ 0,0,_gameSize.width, _gameSize.height }, _textureScale);

	SetRasterizerState(_resources->GetRasterizerState(true));

	SetShaderState(
		_resources->GetVertexShader(RenderContextVertexShader::Game),
		_resources->GetPixelShader(RenderContextPixelShader::Game),
		nullptr,
		nullptr);

	++_frameCount;
}

_Use_decl_annotations_
void RenderContext::LoadGammaTable(
	_In_reads_(valueCount) const uint32_t* values,
	_In_ uint32_t valueCount)
{
	_deviceContext->UpdateSubresource(
		_resources->GetTexture1D(RenderContextTexture1D::GammaTable), 0, nullptr, values, valueCount * sizeof(uint32_t), 0);
}

_Use_decl_annotations_
void RenderContext::WriteToScreen(
	const uint32_t* pixels,
	int32_t width,
	int32_t height,
	bool isCinematic)
{
	/* Only the picture of a cinematic is kept, without its black bands, to fill the screen. */
	const Size cinematicSize = _resources->GetCinematicTextureSize();
	ID3D11Texture2D* texture = isCinematic ? _resources->GetCinematicTexture() : _resources->GetVideoTexture();
	const uint32_t* source = isCinematic ? pixels + width * ((height - cinematicSize.height) / 2) : pixels;

	D3D11_MAPPED_SUBRESOURCE ms;
	if (CheckDevice(_deviceContext->Map(texture, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms), "Map"))
	{
		memcpy(ms.pData, source, width * (isCinematic ? cinematicSize.height : height) * 4);
		_deviceContext->Unmap(texture, 0);
	}

	SetBlendState(AlphaBlend::Opaque);

	SetShaderState(
		_resources->GetVertexShader(RenderContextVertexShader::Display),
		_resources->GetPixelShader(RenderContextPixelShader::Video),
		isCinematic ? _resources->GetCinematicSrv() : _resources->GetVideoSrv(),
		nullptr);

	uint32_t startVertexLocation = _vbWriteIndex;
	uint32_t vertexCount = UpdateVerticesWithFullScreenTriangle(isCinematic ? cinematicSize : _gameSize,
		isCinematic ? cinematicSize : _resources->GetVideoTextureSize(),
		{ 0,0,GetInternalSize().width, GetInternalSize().height });
	UpdateViewport({ 0,0,GetInternalSize().width, GetInternalSize().height });
	_deviceContext->Draw(vertexCount, startVertexLocation);

	/* For a cinematic, this frame is shown with the shape of its picture instead of that of the game. */
	const Rect gameRenderRect = _renderRect;
	if (isCinematic)
	{
		_renderRect = ComputeRenderRect(
			cinematicSize,
			_screenMode == ScreenMode::FullscreenDefault ? _desktopSize : _windowSize,
			!_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoWide));
	}

	Present();
	_renderRect = gameRenderRect;
}

_Use_decl_annotations_
void RenderContext::SetBlendState(
	AlphaBlend alphaBlend)
{
	SetBlendState(_resources->GetBlendState(alphaBlend));
}

_Use_decl_annotations_
uint32_t RenderContext::BulkWriteVertices(
	const Vertex* vertices,
	uint32_t vertexCount)
{
	auto mapType = D3D11_MAP_WRITE_NO_OVERWRITE;
	if ((_vbWriteIndex + vertexCount) > _vbCapacity)
	{
		mapType = D3D11_MAP_WRITE_DISCARD;
		_vbWriteIndex = 0;
		FrameMonitor::Instance().AddVertexBufferDiscard();
		assert(vertexCount <= _vbCapacity);
		vertexCount = min(vertexCount, _vbCapacity);
	}

	const uint32_t startVertexLocation = _vbWriteIndex;

	if (vertexCount > 0)
	{
		D3D11_MAPPED_SUBRESOURCE mappedSubResource = { 0 };
		if (CheckDevice(_deviceContext->Map(_resources->GetVertexBuffer(), 0, mapType, 0, &mappedSubResource), "Map"))
		{
			Vertex* pMappedVertices = (Vertex*)mappedSubResource.pData + _vbWriteIndex;
			memcpy(pMappedVertices, vertices, sizeof(Vertex) * vertexCount);
			_deviceContext->Unmap(_resources->GetVertexBuffer(), 0);
		}
	}

	_vbWriteIndex += vertexCount;

	return startVertexLocation;
}

_Use_decl_annotations_
uint32_t RenderContext::UpdateVerticesWithFullScreenTriangle(
	Size srcSize,
	Size srcTextureSize,
	Rect dstRect)
{
	Vertex vertices[3] = {
		Vertex{ 0, 0, srcTextureSize.width, srcTextureSize.height, 0xFFFFFFFF, false, srcSize.height, 0, srcSize.width },
		Vertex{ dstRect.size.width * 2, 0, srcTextureSize.width, srcTextureSize.height, 0xFFFFFFFF, false, srcSize.height, 0, srcSize.width },
		Vertex{ 0, dstRect.size.height * 2, srcTextureSize.width, srcTextureSize.height, 0xFFFFFFFF, false, srcSize.height, 0, srcSize.width },
	};

	auto mapType = D3D11_MAP_WRITE_NO_OVERWRITE;

	if ((_vbWriteIndex + ARRAYSIZE(vertices)) > _vbCapacity)
	{
		mapType = D3D11_MAP_WRITE_DISCARD;
		_vbWriteIndex = 0;
		FrameMonitor::Instance().AddVertexBufferDiscard();
	}

	D3D11_MAPPED_SUBRESOURCE mappedSubResource = { 0 };
	if (CheckDevice(_deviceContext->Map(_resources->GetVertexBuffer(), 0, mapType, 0, &mappedSubResource), "Map"))
	{
		Vertex* pMappedVertices = (Vertex*)mappedSubResource.pData + _vbWriteIndex;
		memcpy(pMappedVertices, vertices, sizeof(Vertex) * ARRAYSIZE(vertices));
		_deviceContext->Unmap(_resources->GetVertexBuffer(), 0);
	}

	_vbWriteIndex += ARRAYSIZE(vertices);

	return ARRAYSIZE(vertices);
}

_Use_decl_annotations_
TextureCacheLocation RenderContext::UpdateTexture(
	const Batch& batch,
	const uint8_t* tmuData,
	uint32_t tmuDataSize)
{
	if (!batch.IsValid())
	{
		return { -1, -1 };
	}

	const uint32_t contentKey = batch.GetHash();

	ITextureCache* atlas = GetTextureCache(batch);

	auto tcl = atlas->FindTexture(contentKey, -1);

	if (tcl._textureAtlas < 0)
	{
		ScopedFrameTimer timer{ FrameTimer::Upload };
		FrameMonitor::Instance().AddUpload(batch.GetTextureWidth() * batch.GetTextureHeight());
		tcl = atlas->InsertTexture(contentKey, batch, tmuData, tmuDataSize);
	}

	return tcl;
}

_Use_decl_annotations_
void RenderContext::UpdateViewport(
	Rect rect,
	int32_t viewportScale)
{
	/* The shaders keep working in the unscaled coordinates of rect; only the pixels covered are scaled. */
	const Size screenSize = rect.size;
	rect.offset.x *= viewportScale;
	rect.offset.y *= viewportScale;
	rect.size = rect.size * viewportScale;

	CD3D11_VIEWPORT viewport{ (float)rect.offset.x, (float)rect.offset.y, (float)rect.size.width, (float)rect.size.height };
	_deviceContext->RSSetViewports(1, &viewport);

	CD3D11_RECT scissorRect{ rect.offset.x, rect.offset.y, rect.size.width, rect.size.height };
	_deviceContext->RSSetScissorRects(1, &scissorRect);

	_constants.screenSize[0] = (float)screenSize.width;
	_constants.screenSize[1] = (float)screenSize.height;
	_constants.invScreenSize[0] = 1.0f / _constants.screenSize[0];
	_constants.invScreenSize[1] = 1.0f / _constants.screenSize[1];
	_constants.flags[0] = _d2dxContext->GetOptions().GetFlag(OptionsFlag::NoAntiAliasing) ? 0 : 1;
	_constants.flags[1] = _upscaleFactor * _textureScale;
	_constants.effects[0] = _d2dxContext->GetOptions().GetScanlines() / 100.0f;
	_constants.effects[1] = _d2dxContext->GetOptions().GetSharpness() / 100.0f;
	_constants.effects[2] = (float)GetInternalSize().width;
	_constants.effects[3] = (float)GetInternalSize().height;
	_constants.textureScale[0] = (float)_textureScale;
	{
		const float brightness = _d2dxContext->GetOptions().GetBrightness() / 100.0f;
		const float contrast = _d2dxContext->GetOptions().GetContrast() / 100.0f;
		memcpy(&_constants.flags[2], &brightness, sizeof(float));
		memcpy(&_constants.flags[3], &contrast, sizeof(float));
	}
	if (memcmp(&_constants, &_shadowState.constants, sizeof(Constants)) != 0)
	{
		D3D11_MAPPED_SUBRESOURCE mappedSubResource = { 0 };
		if (CheckDevice(_deviceContext->Map(_resources->GetConstantBuffer(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedSubResource), "Map"))
		{
			memcpy(mappedSubResource.pData, &_constants, sizeof(Constants));
			_deviceContext->Unmap(_resources->GetConstantBuffer(), 0);
			_shadowState.constants = _constants;
		}
	}
}

_Use_decl_annotations_
void RenderContext::SetPalette(
	int32_t paletteIndex,
	const uint32_t* palette)
{
	_deviceContext->UpdateSubresource(
		_resources->GetTexture1D(RenderContextTexture1D::Palette),
		paletteIndex,
		nullptr,
		palette,
		1024,
		0);
}

const Options& RenderContext::GetOptions() const
{
	return _d2dxContext->GetOptions();
}

static LRESULT CALLBACK d2dxSubclassWndProc(
	HWND hWnd,
	UINT uMsg,
	WPARAM wParam,
	LPARAM lParam,
	UINT_PTR uIdSubclass,
	DWORD_PTR dwRefData)
{
	RenderContext* renderContext = (RenderContext*)dwRefData;

	LRESULT overlayResult = 0;
	if (renderContext->HandleOverlayMessage(hWnd, uMsg, wParam, lParam, &overlayResult))
	{
		return overlayResult;
	}

	if (uMsg == WM_EXITSIZEMOVE)
	{
		renderContext->OnWindowMoved();
	}
	else if (uMsg == WM_APP + 0x2D2D)
	{
		renderContext->ApplyPendingWindowUpdate();
		return 0;
	}

	if (uMsg == WM_ACTIVATEAPP)
	{
		renderContext->SetHasFocus(wParam != 0);

		/* The single game window is served by one thread. */
		static bool deactivationHidden = false;

		if (wParam)
		{
			renderContext->ClipCursor();

			/* The keys and buttons released while the game was away would stay held down, and the music
			   muted: the game is told of the deactivation hidden from it, just before the activation. */
			if (deactivationHidden)
			{
				deactivationHidden = false;
				DefSubclassProc(hWnd, WM_ACTIVATEAPP, FALSE, 0);
			}
		}
		else
		{
			renderContext->UnclipCursor();
			deactivationHidden = true;

			/* Don't let the game see the deactivation: it would otherwise minimize the window
			   when the user clicks outside of it. This applies to the framed and borderless
			   windows as well as to fullscreen, since D2DX's fullscreen is a borderless window
			   covering the desktop (not exclusive mode), which stays a normal window for ALT-TAB. */
			return 0;
		}
	}
	else if (uMsg == WM_SYSKEYDOWN || uMsg == WM_KEYDOWN)
	{
		if (wParam == VK_RETURN && (HIWORD(lParam) & KF_ALTDOWN))
		{
			renderContext->ToggleFullscreen();
			return 0;
		}
	}
	else if (uMsg == WM_DESTROY)
	{
		RemoveWindowSubclass(hWnd, d2dxSubclassWndProc, 1234);
		D2DXContextFactory::DestroyInstance();
	}
	else if (uMsg == WM_NCMOUSEMOVE)
	{
		ShowCursor_Real(TRUE);
		return 0;
	}
	else if (uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST)
	{
#ifdef NDEBUG
		ShowCursor_Real(FALSE);
#endif
		Offset mousePos = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };

		/* Unlike the other mouse messages, the wheel gives its position on the screen. */
		const bool isWheel = uMsg == WM_MOUSEWHEEL || uMsg == WM_MOUSEHWHEEL;
		if (isWheel)
		{
			ScreenToClient(hWnd, reinterpret_cast<LPPOINT>(&mousePos));
		}

		Size gameSize;
		Rect renderRect;
		Size desktopSize;
		renderContext->GetCurrentMetrics(&gameSize, &renderRect, &desktopSize);

		/* Moving or clicking on the black bars is not for the game. A button released there still is,
		   or the game would believe that it is held down. */
		const bool isOutside =
			mousePos.x < renderRect.offset.x || mousePos.x >= renderRect.offset.x + renderRect.size.width ||
			mousePos.y < renderRect.offset.y || mousePos.y >= renderRect.offset.y + renderRect.size.height;
		const bool isRelease = uMsg == WM_LBUTTONUP || uMsg == WM_RBUTTONUP || uMsg == WM_MBUTTONUP || uMsg == WM_XBUTTONUP;

		if (isOutside && !isRelease && !isWheel)
		{
			return 0;
		}

		mousePos = Metrics::MapDisplayToGame(mousePos, gameSize, renderRect);
		lParam = ((uint32_t)mousePos.y << 16) | ((uint32_t)mousePos.x & 0xFFFF);
	}

	return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

_Use_decl_annotations_
void RenderContext::SetRenderTargets(
	ID3D11RenderTargetView* rtv0,
	ID3D11RenderTargetView* rtv1)
{
	if (rtv0 != _shadowState.rtv0 ||
		rtv1 != _shadowState.rtv1)
	{
		ID3D11RenderTargetView* rtvs[2] = { rtv0, rtv1 };
		_deviceContext->OMSetRenderTargets(2, rtvs, nullptr);
		_shadowState.rtv0 = rtv0;
		_shadowState.rtv1 = rtv1;
	}
}

_Use_decl_annotations_
void RenderContext::SetRasterizerState(
	ID3D11RasterizerState* rs)
{
	if (rs != _shadowState.rs)
	{
		_deviceContext->RSSetState(rs);
		_shadowState.rs = rs;
	}
}

_Use_decl_annotations_
void RenderContext::SetBlendState(
	ID3D11BlendState* blendState)
{
	if (blendState != _shadowState.bs)
	{
		float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		UINT sampleMask = 0xffffffff;
		_deviceContext->OMSetBlendState(blendState, blendFactor, sampleMask);
		_shadowState.bs = blendState;
	}
}

_Use_decl_annotations_
void RenderContext::SetShaderState(
	ID3D11VertexShader* vs,
	ID3D11PixelShader* ps,
	ID3D11ShaderResourceView* srv0,
	ID3D11ShaderResourceView* srv1)
{
	if (vs != _shadowState.vs)
	{
		_deviceContext->VSSetShader(vs, NULL, 0);
		_shadowState.vs = vs;
	}

	if (ps != _shadowState.ps)
	{
		_deviceContext->PSSetShader(ps, NULL, 0);
		_shadowState.ps = ps;
	}

	if (srv0 != _shadowState.psSrv0 ||
		srv1 != _shadowState.psSrv1)
	{
		ID3D11ShaderResourceView* srvs[2] = { srv0, srv1 };
		_deviceContext->PSSetShaderResources(0, 2, srvs);
		_shadowState.psSrv0 = srv0;
		_shadowState.psSrv1 = srv1;
	}
}

_Use_decl_annotations_
ITextureCache* RenderContext::GetTextureCache(
	const Batch& batch) const
{
	return _resources->GetTextureCache(batch.GetTextureWidth(), batch.GetTextureHeight());
}

void RenderContext::ResizeBackbuffer()
{
	if (_backbufferSizingStrategy == RenderContextBackbufferSizingStrategy::SetSourceSize)
	{
		D2DX_CHECK_HR(_swapChain2->SetSourceSize(
			_renderRect.offset.x * 2 + _renderRect.size.width,
			_renderRect.offset.y * 2 + _renderRect.size.height));
	}
	else if (_backbufferSizingStrategy == RenderContextBackbufferSizingStrategy::ResizeBuffers)
	{
		SetRenderTargets(nullptr, nullptr);
		_backbufferRtv = nullptr;

		if (!CheckDevice(_swapChain1->ResizeBuffers(0, 0, 0, DXGI_FORMAT_UNKNOWN, _swapChainCreateFlags), "ResizeBuffers"))
		{
			return;
		}

		ComPtr<ID3D11Texture2D> backbuffer;
		D2DX_CHECK_HR(_swapChain1->GetBuffer(0, IID_PPV_ARGS(&backbuffer)));
		D2DX_CHECK_HR(_device->CreateRenderTargetView(backbuffer.Get(), nullptr, &_backbufferRtv));
	}
}

bool RenderContext::IsFrameLatencyWaitableObjectSupported() const
{
	auto windowsVersion = GetWindowsVersion();
	return (windowsVersion.major == 6 && windowsVersion.minor >= 3) || windowsVersion.major > 6;
}

bool RenderContext::IsAllowTearingFlagSupported() const
{
	ComPtr<IDXGIFactory4> dxgiFactory4;

	if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&dxgiFactory4))))
	{
		return false;
	}

	ComPtr<IDXGIFactory5> dxgiFactory5;

	if (FAILED(dxgiFactory4.As(&dxgiFactory5)))
	{
		return false;
	}

	BOOL allowTearing = FALSE;

	if (SUCCEEDED(dxgiFactory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowTearing, sizeof(allowTearing))))
	{
		return allowTearing;
	}

	return false;
}

/* Cycles through: framed window -> borderless window -> fullscreen -> framed window. */
std::string RenderContext::GetDiagnosticText() const
{
	char adapterName[256] = "unknown";

	ComPtr<IDXGIDevice> dxgiDevice;
	if (_device && SUCCEEDED(_device.As(&dxgiDevice)))
	{
		ComPtr<IDXGIAdapter> adapter;
		if (SUCCEEDED(dxgiDevice->GetAdapter(&adapter)))
		{
			DXGI_ADAPTER_DESC adapterDesc;
			if (SUCCEEDED(adapter->GetDesc(&adapterDesc)))
			{
				WideCharToMultiByte(CP_UTF8, 0, adapterDesc.Description, -1, adapterName, sizeof(adapterName), nullptr, nullptr);
			}
		}
	}

	const WindowsVersion windowsVersion = GetWindowsVersion();

	char text[1600];
	sprintf_s(text,
		"D2DX %s\r\n"
		"Windows: %u.%u (build %u)\r\n"
		"GPU: %s\r\n"
		"Feature level: 0x%x\r\n"
		"Desktop (selected monitor): %ix%i at (%i,%i)\r\n"
		"Window mode: %i (0 framed, 1 borderless, 2 fullscreen)\r\n"
		"Window size: %ix%i\r\n"
		"Game size: %ix%i\r\n"
		"Render rect: %ix%i at (%i,%i)\r\n"
		"Swap strategy: %i\r\n"
		"Sync strategy: %i\r\n"
		"Tearing supported: %i\r\n",
		D2DX_VERSION_STR,
		windowsVersion.major, windowsVersion.minor, windowsVersion.build,
		adapterName,
		(uint32_t)_featureLevel,
		_desktopSize.width, _desktopSize.height, _desktopOrigin.x, _desktopOrigin.y,
		GetWindowMode(),
		_windowSize.width, _windowSize.height,
		_gameSize.width, _gameSize.height,
		_renderRect.size.width, _renderRect.size.height, _renderRect.offset.x, _renderRect.offset.y,
		(int32_t)_swapStrategy,
		(int32_t)_syncStrategy,
		_dxgiAllowTearingFlagSupported ? 1 : 0);

	return text;
}

void RenderContext::SetHasFocus(
	_In_ bool hasFocus)
{
	_hasFocus = hasFocus;
}

_Use_decl_annotations_
Rect RenderContext::ComputeRenderRect(
	Size gameSize,
	Size displaySize,
	bool wide) const
{
	return Metrics::GetRenderRectForMode(gameSize, displaySize, _d2dxContext->GetOptions().GetScaling(), wide);
}

/* Moves the display to another monitor: the swap chain buffers must match the size of the new monitor. */
void RenderContext::RequestScreenshot()
{
	_screenshotRequested = true;
}

void RenderContext::SaveScreenshot()
{
	char path[MAX_PATH] = { 0 };
	bool saved = false;

	ComPtr<ID3D11Texture2D> backbuffer;
	if (SUCCEEDED(_swapChain1->GetBuffer(0, IID_PPV_ARGS(&backbuffer))))
	{
		D3D11_TEXTURE2D_DESC desc;
		backbuffer->GetDesc(&desc);

		/* Only the game image, without the black bars. */
		const int32_t left = max(0, _renderRect.offset.x);
		const int32_t top = max(0, _renderRect.offset.y);
		const int32_t width = min((int32_t)desc.Width - left, _renderRect.size.width);
		const int32_t height = min((int32_t)desc.Height - top, _renderRect.size.height);

		D3D11_TEXTURE2D_DESC stagingDesc = desc;
		stagingDesc.Width = width;
		stagingDesc.Height = height;
		stagingDesc.MipLevels = 1;
		stagingDesc.ArraySize = 1;
		stagingDesc.SampleDesc = { 1, 0 };
		stagingDesc.Usage = D3D11_USAGE_STAGING;
		stagingDesc.BindFlags = 0;
		stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		stagingDesc.MiscFlags = 0;

		ComPtr<ID3D11Texture2D> staging;
		if (width > 0 && height > 0 && SUCCEEDED(_device->CreateTexture2D(&stagingDesc, nullptr, &staging)))
		{
			D3D11_BOX box = { (UINT)left, (UINT)top, 0, (UINT)(left + width), (UINT)(top + height), 1 };
			_deviceContext->CopySubresourceRegion(staging.Get(), 0, 0, 0, 0, backbuffer.Get(), 0, &box);

			D3D11_MAPPED_SUBRESOURCE mapped = { 0 };
			if (SUCCEEDED(_deviceContext->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
			{
				std::vector<uint8_t> pixels((size_t)width * height * 4);
				const bool isBgra = desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM;

				for (int32_t y = 0; y < height; ++y)
				{
					const uint8_t* src = (const uint8_t*)mapped.pData + (size_t)y * mapped.RowPitch;
					uint8_t* dst = pixels.data() + (size_t)y * width * 4;

					for (int32_t x = 0; x < width; ++x)
					{
						dst[x * 4 + 0] = src[x * 4 + (isBgra ? 2 : 0)];
						dst[x * 4 + 1] = src[x * 4 + 1];
						dst[x * 4 + 2] = src[x * 4 + (isBgra ? 0 : 2)];
						dst[x * 4 + 3] = 255;
					}
				}

				_deviceContext->Unmap(staging.Get(), 0);

				CreateDirectoryA("screenshots", nullptr);

				SYSTEMTIME t;
				GetLocalTime(&t);
				sprintf_s(path, "screenshots\\d2dx-%04u%02u%02u-%02u%02u%02u-%03u.png",
					t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);

				saved = stbi_write_png(path, width, height, 4, pixels.data(), width * 4) != 0;
			}
		}
	}

	if (_overlay)
	{
		_overlay->NotifyScreenshot(saved ? path : nullptr);
	}
}

/* Waits until the next frame is due, using a high resolution timer for most of the wait and a short spin for the rest. */
_Use_decl_annotations_
void RenderContext::LimitFrameRate(
	int32_t fps)
{
	LARGE_INTEGER frequency, now;
	QueryPerformanceFrequency(&frequency);
	QueryPerformanceCounter(&now);

	const int64_t period = frequency.QuadPart / fps;

	_limiterNextTicks = Metrics::GetNextFrameTicks(_limiterNextTicks, now.QuadPart, period);

	if (!_limiterTimer.IsValid())
	{
		_limiterTimer.Attach(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS));
	}

	for (;;)
	{
		QueryPerformanceCounter(&now);
		const int64_t remaining = _limiterNextTicks - now.QuadPart;

		if (remaining <= 0)
		{
			break;
		}

		const double remainingMs = remaining * 1000.0 / (double)frequency.QuadPart;

		if (remainingMs > 2.0)
		{
			if (_limiterTimer.IsValid())
			{
				LARGE_INTEGER due;
				due.QuadPart = -(int64_t)((remainingMs - 1.5) * 10000.0);
				SetWaitableTimer(_limiterTimer.Get(), &due, 0, nullptr, nullptr, FALSE);
				WaitForSingleObject(_limiterTimer.Get(), 100);
			}
			else
			{
				Sleep((DWORD)(remainingMs - 2.0));
			}
		}
		else
		{
			YieldProcessor();
		}
	}
}

int32_t RenderContext::GetAutoFpsLimit()
{
	/* The refresh rate is read at most once per second: EnumDisplaySettings is too slow to call every frame. */
	const double now = TimeEndMs(_timeStart);
	if (_autoFpsLimit == 0 || now - _autoFpsLimitCheckedMs > 1000.0)
	{
		_autoFpsLimitCheckedMs = now;

		MONITORINFOEXW monitorInfo = {};
		monitorInfo.cbSize = sizeof(monitorInfo);
		DEVMODEW mode = {};
		mode.dmSize = sizeof(mode);

		if (GetMonitorInfoW(MonitorFromWindow(_hWnd, MONITOR_DEFAULTTOPRIMARY), &monitorInfo) &&
			EnumDisplaySettingsW(monitorInfo.szDevice, ENUM_CURRENT_SETTINGS, &mode) &&
			mode.dmDisplayFrequency > 1)
		{
			_autoFpsLimit = Metrics::ComputeAutoFpsLimit((int32_t)mode.dmDisplayFrequency);
		}
		else
		{
			_autoFpsLimit = -1;
		}
	}

	return _autoFpsLimit;
}

_Use_decl_annotations_
bool RenderContext::HandleOverlayMessage(
	HWND hWnd,
	UINT uMsg,
	WPARAM wParam,
	LPARAM lParam,
	LRESULT* result)
{
	return _overlay && _overlay->HandleMessage(hWnd, uMsg, wParam, lParam, result);
}

float RenderContext::GetFrameTime() const
{
	return (float)(_frameTimeMs / 1000.0);
}

int32_t RenderContext::GetFrameTimeFp() const
{
	auto frameTimeMs = (int64_t)(_frameTimeMs * (65536.0 / 1000.0));
	return (int32_t)max(INT_MIN, min(INT_MAX, frameTimeMs));
}

ScreenMode RenderContext::GetScreenMode() const
{
	return _screenMode;
}
