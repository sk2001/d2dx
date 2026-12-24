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
#include "../../thirdparty/stb_image/stb_image_write.h"
#include "Metrics.h"
#include "TextureCache.h"
#include "Vertex.h"
#include "Utils.h"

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
	ID2DXContext* d2dxContext,
	const std::shared_ptr<ISimd>& simd)
{
	HRESULT hr = S_OK;

	_screenMode = initialScreenMode;

	_timeStart = TimeStart();

	_hWnd = hWnd;
	_d2dxContext = d2dxContext;
	_simd = simd;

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

	const int32_t widthFromClientRect = clientRect.right - clientRect.left;
	const int32_t heightFromClientRect = clientRect.bottom - clientRect.top;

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

	Size renderTargetSize = _d2dxContext->GetSuggestedCustomResolution();
	renderTargetSize.width = max(1024, renderTargetSize.width);
	renderTargetSize.height = max(768, renderTargetSize.height);

	_vbCapacity = 4 * 1024 * 1024;

	SetSizes(_gameSize, _windowSize);

	SetCrashDiagnosticProvider(
		[](void* context, char* buffer, size_t bufferSize)
		{
			const std::string text = ((RenderContext*)context)->GetDiagnosticText();
			strncpy_s(buffer, bufferSize, text.c_str(), _TRUNCATE);
		},
		this);

	_overlay = std::make_unique<Overlay>(_hWnd, _device.Get(), _deviceContext.Get(), _d2dxContext, this);

	_resources = std::make_unique<RenderContextResources>(
			_vbCapacity * sizeof(Vertex),
			16 * sizeof(Constants),
			renderTargetSize,
			_device.Get(),
			simd);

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

HWND RenderContext::GetHWnd() const
{
	return _hWnd;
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
	float scaleX = ((float)_renderRect.size.width / _gameSize.width);
	float scaleY = ((float)_renderRect.size.height / _gameSize.height);

	return fabs(scaleX - floor(scaleX)) < 0.01 && fabs(scaleY - floor(scaleY)) < 0.01;
}

void RenderContext::Present()
{
	_deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	float color[] = { .0f, .0f, .0f, .0f };

	SetBlendState(AlphaBlend::Opaque);

	SetRenderTargets(
		_resources->GetFramebufferRtv(RenderContextFramebuffer::GammaCorrected),
		nullptr);

	_deviceContext->ClearRenderTargetView(_resources->GetFramebufferRtv(RenderContextFramebuffer::GammaCorrected), color);
	UpdateViewport({ 0,0,_gameSize.width, _gameSize.height });

	SetShaderState(
		_resources->GetVertexShader(RenderContextVertexShader::Display),
		_resources->GetPixelShader(RenderContextPixelShader::Gamma),
		_resources->GetFramebufferSrv(RenderContextFramebuffer::Game),
		_resources->GetTexture1DSrv(RenderContextTexture1D::GammaTable));

	auto startVertexLocation = _vbWriteIndex;
	uint32_t vertexCount = UpdateVerticesWithFullScreenTriangle(
		_gameSize,
		_resources->GetFramebufferSize(),
		{ 0,0,_gameSize.width, _gameSize.height });

	_deviceContext->Draw(vertexCount, startVertexLocation);

	if (!_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoAntiAliasing))
	{
		SetShaderState(
			nullptr,
			nullptr,
			nullptr,
			nullptr);

		SetRenderTargets(
			_resources->GetFramebufferRtv(RenderContextFramebuffer::Game),
			nullptr);

		_deviceContext->ClearRenderTargetView(_resources->GetFramebufferRtv(RenderContextFramebuffer::Game), color);
		UpdateViewport({ 0,0,_gameSize.width, _gameSize.height });

		SetShaderState(
			_resources->GetVertexShader(RenderContextVertexShader::Display),
			_resources->GetPixelShader(RenderContextPixelShader::ResolveAA),
			_resources->GetFramebufferSrv(RenderContextFramebuffer::GammaCorrected),
			_resources->GetFramebufferSrv(RenderContextFramebuffer::SurfaceId));

		startVertexLocation = _vbWriteIndex;
		vertexCount = UpdateVerticesWithFullScreenTriangle(
			_gameSize,
			_resources->GetFramebufferSize(),
			{ 0,0,_gameSize.width, _gameSize.height });

		_deviceContext->Draw(vertexCount, startVertexLocation);
	}

	SetRasterizerState(_resources->GetRasterizerState(false));

	SetRenderTargets(_backbufferRtv.Get(), nullptr);

	_deviceContext->ClearRenderTargetView(_backbufferRtv.Get(), color);
	UpdateViewport(_renderRect);

	RenderContextPixelShader pixelShader;
	
	switch (_d2dxContext->GetOptions().GetFiltering())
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
	case FilteringOption::Auto:
		pixelShader = IsIntegerScale() ?
			RenderContextPixelShader::DisplayIntegerScale :
			RenderContextPixelShader::DisplayCatmullRomScale;
		break;
	}

	SetShaderState(
		_resources->GetVertexShader(RenderContextVertexShader::Display),
		_resources->GetPixelShader(pixelShader),
		_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoAntiAliasing) ? _resources->GetFramebufferSrv(RenderContextFramebuffer::GammaCorrected) : _resources->GetFramebufferSrv(RenderContextFramebuffer::Game),
		nullptr);

	startVertexLocation = _vbWriteIndex;
	vertexCount = UpdateVerticesWithFullScreenTriangle(
		_gameSize,
		_resources->GetFramebufferSize(),
		_renderRect);

	_deviceContext->Draw(vertexCount, startVertexLocation);

	SetShaderState(
		nullptr,
		nullptr,
		nullptr,
		nullptr);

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

	switch (syncStrategy)
	{
	case RenderContextSyncStrategy::AllowTearing:
		D2DX_CHECK_HR(_swapChain1->Present(0, DXGI_PRESENT_ALLOW_TEARING));
		break;
	case RenderContextSyncStrategy::Interval0:
		D2DX_CHECK_HR(_swapChain1->Present(0, 0));
		break;
	case RenderContextSyncStrategy::FrameLatencyWaitableObject:
		D2DX_CHECK_HR(_swapChain1->Present(0, 0));
		::WaitForSingleObjectEx(_frameLatencyWaitableObject.Get(), 1000, true);
		break;
	case RenderContextSyncStrategy::Interval1:
		D2DX_CHECK_HR(_swapChain1->Present(1, 0));
		break;
	}

	{
		const Options& options = _d2dxContext->GetOptions();

		int32_t fpsLimit = options.GetFpsLimit();
		const int32_t backgroundFpsLimit = options.GetBackgroundFpsLimit();

		if (!_hasFocus && backgroundFpsLimit > 0)
		{
			fpsLimit = fpsLimit > 0 ? min(fpsLimit, backgroundFpsLimit) : backgroundFpsLimit;
		}

		if (fpsLimit > 0)
		{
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

	UpdateViewport({ 0,0,_gameSize.width, _gameSize.height });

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
	int32_t height)
{
	D3D11_MAPPED_SUBRESOURCE ms;
	D2DX_CHECK_HR(_deviceContext->Map(_resources->GetVideoTexture(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms));
	memcpy(ms.pData, pixels, width * height * 4);
	_deviceContext->Unmap(_resources->GetVideoTexture(), 0);

	SetBlendState(AlphaBlend::Opaque);

	SetShaderState(
		_resources->GetVertexShader(RenderContextVertexShader::Display),
		_resources->GetPixelShader(RenderContextPixelShader::Video),
		_resources->GetVideoSrv(),
		nullptr);

	uint32_t startVertexLocation = _vbWriteIndex;
	uint32_t vertexCount = UpdateVerticesWithFullScreenTriangle(_gameSize, _resources->GetVideoTextureSize(), { 0,0,_gameSize.width, _gameSize.height });
	UpdateViewport({ 0,0,_gameSize.width, _gameSize.height });
	_deviceContext->Draw(vertexCount, startVertexLocation);

	Present();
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
		assert(vertexCount <= _vbCapacity);
		vertexCount = min(vertexCount, _vbCapacity);
	}

	const uint32_t startVertexLocation = _vbWriteIndex;

	if (vertexCount > 0)
	{
		D3D11_MAPPED_SUBRESOURCE mappedSubResource = { 0 };
		D2DX_CHECK_HR(_deviceContext->Map(_resources->GetVertexBuffer(), 0, mapType, 0, &mappedSubResource));
		Vertex* pMappedVertices = (Vertex*)mappedSubResource.pData + _vbWriteIndex;
		memcpy(pMappedVertices, vertices, sizeof(Vertex) * vertexCount);
		_deviceContext->Unmap(_resources->GetVertexBuffer(), 0);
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
	}

	D3D11_MAPPED_SUBRESOURCE mappedSubResource = { 0 };
	D2DX_CHECK_HR(_deviceContext->Map(_resources->GetVertexBuffer(), 0, mapType, 0, &mappedSubResource));
	Vertex* pMappedVertices = (Vertex*)mappedSubResource.pData + _vbWriteIndex;
	memcpy(pMappedVertices, vertices, sizeof(Vertex) * ARRAYSIZE(vertices));
	_deviceContext->Unmap(_resources->GetVertexBuffer(), 0);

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
		tcl = atlas->InsertTexture(contentKey, batch, tmuData, tmuDataSize);
	}

	return tcl;
}

_Use_decl_annotations_
void RenderContext::UpdateViewport(
	Rect rect)
{
	CD3D11_VIEWPORT viewport{ (float)rect.offset.x, (float)rect.offset.y, (float)rect.size.width, (float)rect.size.height };
	_deviceContext->RSSetViewports(1, &viewport);

	CD3D11_RECT scissorRect{ rect.offset.x, rect.offset.y, rect.size.width, rect.size.height };
	_deviceContext->RSSetScissorRects(1, &scissorRect);

	_constants.screenSize[0] = (float)rect.size.width;
	_constants.screenSize[1] = (float)rect.size.height;
	_constants.invScreenSize[0] = 1.0f / _constants.screenSize[0];
	_constants.invScreenSize[1] = 1.0f / _constants.screenSize[1];
	_constants.flags[0] = _d2dxContext->GetOptions().GetFlag(OptionsFlag::NoAntiAliasing) ? 0 : 1;
	_constants.flags[1] = 0;
	_constants.effects[0] = _d2dxContext->GetOptions().GetScanlines() / 100.0f;
	{
		const float brightness = _d2dxContext->GetOptions().GetBrightness() / 100.0f;
		const float contrast = _d2dxContext->GetOptions().GetContrast() / 100.0f;
		memcpy(&_constants.flags[2], &brightness, sizeof(float));
		memcpy(&_constants.flags[3], &contrast, sizeof(float));
	}
	if (memcmp(&_constants, &_shadowState.constants, sizeof(Constants)) != 0)
	{
		D3D11_MAPPED_SUBRESOURCE mappedSubResource = { 0 };
		D2DX_CHECK_HR(_deviceContext->Map(_resources->GetConstantBuffer(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedSubResource));
		memcpy(mappedSubResource.pData, &_constants, sizeof(Constants));
		_deviceContext->Unmap(_resources->GetConstantBuffer(), 0);
		_shadowState.constants = _constants;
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

		if (wParam)
		{
			renderContext->ClipCursor();
		}
		else
		{
			renderContext->UnclipCursor();

			/* In windowed mode, don't let the game see the deactivation: it would otherwise
			   minimize the window when the user clicks outside of it. */
			if (renderContext->GetScreenMode() == ScreenMode::Windowed)
			{
				return 0;
			}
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
		Offset mousePos = { LOWORD(lParam), HIWORD(lParam) };

		Size gameSize;
		Rect renderRect;
		Size desktopSize;
		renderContext->GetCurrentMetrics(&gameSize, &renderRect, &desktopSize);
		const float scaleX = (float)renderRect.size.width / gameSize.width;
		const float scaleY = (float)renderRect.size.height / gameSize.height;

		mousePos.x = (int32_t)(max(0.0f, mousePos.x - (float)renderRect.offset.x) / scaleX);
		mousePos.y = (int32_t)(max(0.0f, mousePos.y - (float)renderRect.offset.y) / scaleY);

		lParam = mousePos.x;
		lParam |= mousePos.y << 16;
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

		D2DX_CHECK_HR(_swapChain1->ResizeBuffers(0, 0, 0, DXGI_FORMAT_UNKNOWN, _swapChainCreateFlags));

		ComPtr<ID3D11Texture2D> backbuffer;
		D2DX_CHECK_HR(_swapChain1->GetBuffer(0, IID_PPV_ARGS(&backbuffer)));
		D2DX_CHECK_HR(_device->CreateRenderTargetView(backbuffer.Get(), nullptr, &_backbufferRtv));
	}
}

_Use_decl_annotations_
void RenderContext::SetSizes(
	Size gameSize,
	Size windowSize)
{
	_gameSize = gameSize;
	_windowSize = windowSize;

	auto displaySize = _screenMode == ScreenMode::FullscreenDefault ? _desktopSize : _windowSize;

	_renderRect = ComputeRenderRect(
		_gameSize,
		displaySize,
		!_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoWide));

	bool centerOnCurrentPosition = _hasAdjustedWindowPlacement;
	_hasAdjustedWindowPlacement = true;

	const int32_t desktopCenterX = _desktopOrigin.x + _desktopSize.width / 2;
	const int32_t desktopCenterY = _desktopOrigin.y + (_screenMode == ScreenMode::FullscreenDefault ? _desktopSize.height / 2 : _desktopClientMaxHeight / 2);
	const Offset preferredPosition = _d2dxContext->GetOptions().GetWindowPosition();
	bool usePreferredPosition = preferredPosition.x >= 0 && preferredPosition.y >= 0;

	if (usePreferredPosition)
	{
		/* Ignore a saved position that would put the window out of reach (e.g. a monitor that is gone). */
		const int32_t virtualLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
		const int32_t virtualTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
		const int32_t virtualRight = virtualLeft + GetSystemMetrics(SM_CXVIRTUALSCREEN);
		const int32_t virtualBottom = virtualTop + GetSystemMetrics(SM_CYVIRTUALSCREEN);

		if (preferredPosition.x > virtualRight - 100 || preferredPosition.y > virtualBottom - 100 ||
			preferredPosition.x < virtualLeft - 4000 || preferredPosition.y < virtualTop - 4000)
		{
			usePreferredPosition = false;
		}
	}

	const bool wantTopmost = _screenMode == ScreenMode::Windowed && _d2dxContext->GetOptions().GetFlag(OptionsFlag::AlwaysOnTop);
	const bool isTopmost = (GetWindowLongPtr(_hWnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
	const HWND zOrder = wantTopmost ? HWND_TOPMOST : (isTopmost ? HWND_NOTOPMOST : HWND_TOP);

	if (_screenMode == ScreenMode::Windowed && _borderless)
	{
		/* Borderless window covering the work area of the monitor (the taskbar stays visible).
		   _windowSize is left untouched so that the framed window size is kept for later. */
		RECT workArea = { 0, 0, _desktopSize.width, _desktopSize.height };
		MONITORINFO monitorInfo = { sizeof(MONITORINFO) };

		if (_hasForcedMonitor)
		{
			workArea = _forcedMonitorWorkArea;
		}
		else if (GetMonitorInfo(MonitorFromWindow(_hWnd, MONITOR_DEFAULTTOPRIMARY), &monitorInfo))
		{
			workArea = monitorInfo.rcWork;
		}

		const Size borderlessSize{ workArea.right - workArea.left, workArea.bottom - workArea.top };

		_renderRect = ComputeRenderRect(
			_gameSize,
			borderlessSize,
			!_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoWide));

		SetWindowLongPtr(_hWnd, GWL_STYLE, WS_VISIBLE | WS_POPUP);
		SetWindowPos_Real(_hWnd, zOrder, workArea.left, workArea.top, borderlessSize.width, borderlessSize.height, SWP_SHOWWINDOW | SWP_NOSENDCHANGING | SWP_FRAMECHANGED);
	}
	else if (_screenMode == ScreenMode::Windowed)
	{
		Size maxWindowSize{ _desktopSize.width, _desktopClientMaxHeight };

		RECT oldWindowRect;
		GetWindowRect(_hWnd, &oldWindowRect);
		const int32_t oldWindowWidth = oldWindowRect.right - oldWindowRect.left;
		const int32_t oldWindowHeight = oldWindowRect.bottom - oldWindowRect.top;
		const int32_t oldWindowCenterX = (oldWindowRect.left + oldWindowRect.right) / 2;
		const int32_t oldWindowCenterY = (oldWindowRect.top + oldWindowRect.bottom) / 2;

		DWORD windowStyle = WS_VISIBLE;

		if (!_d2dxContext->GetOptions().GetFlag(OptionsFlag::Frameless))
		{
			windowStyle |= WS_CAPTION | WS_MINIMIZEBOX | WS_SYSMENU;
		}

		Size windowStylingSize{ 0,0 };
		RECT windowRect = { 0, 0, _windowSize.width, _windowSize.height };
		AdjustWindowRect(&windowRect, windowStyle, FALSE);
		windowStylingSize.width = (windowRect.right - windowRect.left) - _windowSize.width;
		windowStylingSize.height = (windowRect.bottom - windowRect.top) - _windowSize.height;

		if (_windowSize.height > maxWindowSize.height)
		{
			const float aspectRatio = (float)maxWindowSize.width / maxWindowSize.height;
			_windowSize.height = maxWindowSize.height;
			_windowSize.width = (int32_t)(_windowSize.height * aspectRatio);

			_renderRect = ComputeRenderRect(
				_gameSize,
				_windowSize,
				!_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoWide));

			windowRect = { 0, 0, _windowSize.width, _windowSize.height };
			AdjustWindowRect(&windowRect, windowStyle, FALSE);
		}

		const int32_t newWindowWidth = windowRect.right - windowRect.left;
		const int32_t newWindowHeight = windowRect.bottom - windowRect.top;
		const int32_t newWindowCenterX = centerOnCurrentPosition ? oldWindowCenterX : desktopCenterX;
		const int32_t newWindowCenterY = centerOnCurrentPosition ? oldWindowCenterY : desktopCenterY;
		const int32_t newWindowX = usePreferredPosition ? preferredPosition.x : (newWindowCenterX - newWindowWidth / 2);
		const int32_t newWindowY = max(_desktopOrigin.y, usePreferredPosition ? preferredPosition.y : (newWindowCenterY - newWindowHeight / 2));

		SetWindowLongPtr(_hWnd, GWL_STYLE, windowStyle);
		SetWindowPos_Real(_hWnd, zOrder, newWindowX, newWindowY, newWindowWidth, newWindowHeight, SWP_SHOWWINDOW | SWP_NOSENDCHANGING | SWP_FRAMECHANGED);

#ifndef NDEBUG
		RECT newWindowRect;
		GetWindowRect(_hWnd, &newWindowRect);
		assert(newWindowWidth == (newWindowRect.right - newWindowRect.left));
		assert(newWindowHeight == (newWindowRect.bottom - newWindowRect.top));
#endif
	}
	else if (_screenMode == ScreenMode::FullscreenDefault)
	{
		SetWindowLongPtr(_hWnd, GWL_STYLE, WS_VISIBLE | WS_POPUP);
		SetWindowPos_Real(_hWnd, zOrder, _desktopOrigin.x, _desktopOrigin.y, _desktopSize.width, _desktopSize.height, SWP_SHOWWINDOW | SWP_NOSENDCHANGING | SWP_FRAMECHANGED);
	}

	ClipCursor();

	if (!_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoTitleChange))
	{
		char newWindowText[256];
		sprintf_s(newWindowText, "Diablo II DX [%ix%i, scale %i%%]",
			_gameSize.width,
			_gameSize.height,
			(int)(((float)_renderRect.size.height / _gameSize.height) * 100.0f));
		::SetWindowTextA(_hWnd, newWindowText);
	}

	D2DX_LOG("Sizes: desktop %ix%i, window %ix%i, game %ix%i, render %ix%i",
		_desktopSize.width,
		_desktopSize.height,
		_windowSize.width,
		_windowSize.height,
		_gameSize.width,
		_gameSize.height,
		_renderRect.size.width,
		_renderRect.size.height);

	if (_resources)
	{
		ResizeBackbuffer();
		UpdateViewport({ 0,0,_gameSize.width, _gameSize.height });
		Present();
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
void RenderContext::ToggleFullscreen()
{
	if (_screenMode == ScreenMode::FullscreenDefault)
	{
		_screenMode = ScreenMode::Windowed;
		_borderless = false;
	}
	else if (!_borderless)
	{
		_screenMode = ScreenMode::Windowed;
		_borderless = true;
	}
	else
	{
		_screenMode = ScreenMode::FullscreenDefault;
	}

	SetSizes(_gameSize, _windowSize);
}

int32_t RenderContext::GetWindowMode() const
{
	return _screenMode == ScreenMode::FullscreenDefault ? 2 : (_borderless ? 1 : 0);
}

/* Window changes are applied from the message loop, never from inside Present(). */
void RenderContext::RequestWindowUpdate(
	_In_ int32_t mode)
{
	if (mode >= 0)
	{
		_pendingWindowMode = mode;
	}

	_pendingWindowUpdate = true;
	PostMessage(_hWnd, WM_APP + 0x2D2D, 0, 0);
}

void RenderContext::ApplyPendingWindowUpdate()
{
	if (!_pendingWindowUpdate)
	{
		return;
	}

	_pendingWindowUpdate = false;

	if (_pendingWindowMode >= 0)
	{
		_screenMode = _pendingWindowMode == 2 ? ScreenMode::FullscreenDefault : ScreenMode::Windowed;

		if (_pendingWindowMode != 2)
		{
			_borderless = _pendingWindowMode == 1;
		}

		_pendingWindowMode = -1;
	}

	if (_d2dxContext->GetOptions().GetMonitor() != _appliedMonitor)
	{
		ApplyMonitorChange();
	}

	const int32_t scale = _d2dxContext->GetOptions().GetWindowScale();
	Size baseWindowSize = (_gameSize.width == 640 && _gameSize.height == 480) ? Size{ 640, 480 } : _gameSize;

	SetSizes(_gameSize, baseWindowSize * scale);
}

void RenderContext::OnWindowMoved()
{
	if (!_overlay || GetWindowMode() != 0)
	{
		return;
	}

	RECT rect;
	if (GetWindowRect(_hWnd, &rect))
	{
		_overlay->OnWindowMoved(rect.left, rect.top);
	}
}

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
void RenderContext::ApplyMonitorChange()
{
	SelectMonitor();

	if (!_swapChain1 || !_resources)
	{
		return;
	}

	SetRenderTargets(nullptr, nullptr);
	_backbufferRtv = nullptr;

	D2DX_CHECK_HR(_swapChain1->ResizeBuffers(0, _desktopSize.width, _desktopSize.height, DXGI_FORMAT_UNKNOWN, _swapChainCreateFlags));

	ComPtr<ID3D11Texture2D> backbuffer;
	D2DX_CHECK_HR(_swapChain1->GetBuffer(0, IID_PPV_ARGS(&backbuffer)));
	D2DX_CHECK_HR(_device->CreateRenderTargetView(backbuffer.Get(), nullptr, &_backbufferRtv));
}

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

	if (_limiterNextTicks == 0 || now.QuadPart > _limiterNextTicks + period * 4)
	{
		_limiterNextTicks = now.QuadPart;
	}

	_limiterNextTicks += period;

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

void RenderContext::RefreshCursorClip()
{
	if (_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoClipCursor))
	{
		UnclipCursor();
	}
	else
	{
		ClipCursor();
	}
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

struct MonitorSearch final
{
	int32_t wanted = 0;
	int32_t index = 0;
	bool found = false;
	MONITORINFO info = { sizeof(MONITORINFO) };
};

static BOOL CALLBACK EnumMonitorsProc(HMONITOR hMonitor, HDC, LPRECT, LPARAM lParam)
{
	MonitorSearch* search = (MonitorSearch*)lParam;

	if (++search->index == search->wanted)
	{
		search->found = GetMonitorInfo(hMonitor, &search->info) != FALSE;
		return FALSE;
	}

	return TRUE;
}

/* Picks the monitor to use. With the 'monitor' option at 0 (or invalid), the primary
   monitor is used for fullscreen mode, as before. Otherwise the Nth monitor (in system enumeration order). */
void RenderContext::SelectMonitor()
{
	_desktopSize = { GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
	_desktopOrigin = { 0, 0 };
	_desktopClientMaxHeight = GetSystemMetrics(SM_CYFULLSCREEN);
	_hasForcedMonitor = false;

	const int32_t wantedMonitor = _d2dxContext->GetOptions().GetMonitor();
	_appliedMonitor = wantedMonitor;

	if (wantedMonitor <= 0)
	{
		return;
	}

	MonitorSearch search;
	search.wanted = wantedMonitor;
	EnumDisplayMonitors(NULL, NULL, EnumMonitorsProc, (LPARAM)&search);

	if (!search.found)
	{
		D2DX_LOG("Monitor %i not found, using the primary monitor.", wantedMonitor);
		return;
	}

	const RECT& rc = search.info.rcMonitor;
	const RECT& work = search.info.rcWork;

	_desktopSize = { rc.right - rc.left, rc.bottom - rc.top };
	_desktopOrigin = { rc.left, rc.top };
	_desktopClientMaxHeight = (work.bottom - work.top) - GetSystemMetrics(SM_CYCAPTION);
	_hasForcedMonitor = true;
	_forcedMonitorWorkArea = work;
}

_Use_decl_annotations_
void RenderContext::GetCurrentMetrics(
	Size* gameSize,
	Rect* renderRect,
	Size* desktopSize) const
{
	if (gameSize)
	{
		*gameSize = _gameSize;
	}

	if (renderRect)
	{
		*renderRect = _renderRect;
	}

	if (desktopSize)
	{
		*desktopSize = _desktopSize;
	}
}

void RenderContext::ClipCursor()
{
	if (_d2dxContext->GetOptions().GetFlag(OptionsFlag::NoClipCursor))
	{
		return;
	}

	RECT clipRect;
	::GetClientRect(_hWnd, &clipRect);
	::ClientToScreen(_hWnd, (LPPOINT)&clipRect.left);
	::ClientToScreen(_hWnd, (LPPOINT)&clipRect.right);
	::ClipCursor(&clipRect);
}

void RenderContext::UnclipCursor()
{
	::ClipCursor(NULL);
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
