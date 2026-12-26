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
#include "RenderContextResources.h"
#include "Utils.h"
#include "Types.h"
#include "TextureCache.h"
#include "DisplayVS_cso.h"
#include "DisplayNonintegerScalePS_cso.h"
#include "DisplayIntegerScalePS_cso.h"
#include "DisplayBilinearScalePS_cso.h"
#include "DisplayCatmullRomScalePS_cso.h"
#include "DisplayXbrScalePS_cso.h"
#include "DisplayFsrEasuScalePS_cso.h"
#include "DisplayXbrzScalePS_cso.h"
#include "DisplayCrtScalePS_cso.h"
#include "SharpenCasPS_cso.h"
#include "TextOverlayPS_cso.h"
#include "SharpenRcasPS_cso.h"
#include "ScaleFxPass0PS_cso.h"
#include "ScaleFxPass1PS_cso.h"
#include "ScaleFxPass2PS_cso.h"
#include "ScaleFxPass3PS_cso.h"
#include "ScaleFxPass4PS_cso.h"
#include "Anime4kConv0PS_cso.h"
#include "Anime4kConv1PS_cso.h"
#include "Anime4kConv2PS_cso.h"
#include "Anime4kConv3PS_cso.h"
#include "Anime4kDepthToSpacePS_cso.h"
#include "SmaaBlendPS_cso.h"
#include "../../thirdparty/smaa/Textures/AreaTex.h"
#include "../../thirdparty/smaa/Textures/SearchTex.h"
#include "SmaaWeightPS_cso.h"
#include "SmaaEdgePS_cso.h"
#include "Nnedi3ComposePS_cso.h"
#include "Nnedi3CombineYPS_cso.h"
#include "Nnedi3XPS_cso.h"
#include "Nnedi3YPS_cso.h"
#include "ArtCnnDepthToSpacePS_cso.h"
#include "ArtCnnConv6PS_cso.h"
#include "ArtCnnConv5PS_cso.h"
#include "ArtCnnConv4PS_cso.h"
#include "ArtCnnConv3PS_cso.h"
#include "ArtCnnConv2PS_cso.h"
#include "ArtCnnConv1PS_cso.h"
#include "ArtCnnConv0PS_cso.h"
#include "Anime4kLDepthToSpacePS_cso.h"
#include "Anime4kLConv8PS_cso.h"
#include "Anime4kLConv7PS_cso.h"
#include "Anime4kLConv6PS_cso.h"
#include "Anime4kLConv5PS_cso.h"
#include "Anime4kLConv4PS_cso.h"
#include "Anime4kLConv3PS_cso.h"
#include "Anime4kLConv2PS_cso.h"
#include "Anime4kLConv1PS_cso.h"
#include "Anime4kLConv0PS_cso.h"
#include "GamePS_cso.h"
#include "GameVS_cso.h"
#include "VideoPS_cso.h"
#include "GammaPS_cso.h"
#include "Metrics.h"

using namespace d2dx;

_Use_decl_annotations_
RenderContextResources::RenderContextResources(
	uint32_t vbSizeBytes,
	uint32_t cbSizeBytes,
	Size framebufferSize,
	ID3D11Device* device)
{
	CreateTexture1Ds(device);
	CreateTextureCaches(device);
	CreateVideoTextures(device);
	CreateSmaaTextures(device);
	CreateShadersAndInputLayout(device);
	CreateRasterizerState(device);
	CreateSamplerStates(device);
	CreateBlendStates(device);
	CreateFramebuffers(framebufferSize, device);
	CreateVertexBuffer(vbSizeBytes, device);
	CreateConstantBuffer(cbSizeBytes, device);
}

void RenderContextResources::CreateSmaaTextures(
	ID3D11Device* device)
{
	const auto create = [device](DXGI_FORMAT format, UINT width, UINT height, const void* bytes, UINT pitch, ID3D11ShaderResourceView** srv)
	{
		const D3D11_SUBRESOURCE_DATA data{ bytes, pitch, 0 };
		CD3D11_TEXTURE2D_DESC desc(format, width, height, 1, 1, D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_IMMUTABLE);
		ComPtr<ID3D11Texture2D> texture;
		D2DX_CHECK_HR(device->CreateTexture2D(&desc, &data, &texture));
		D2DX_CHECK_HR(device->CreateShaderResourceView(texture.Get(), nullptr, srv));
	};

	create(DXGI_FORMAT_R8G8_UNORM, AREATEX_WIDTH, AREATEX_HEIGHT, areaTexBytes, AREATEX_PITCH, _smaaAreaSrv.GetAddressOf());
	create(DXGI_FORMAT_R8_UNORM, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, searchTexBytes, SEARCHTEX_PITCH, _smaaSearchSrv.GetAddressOf());
}

void RenderContextResources::OnNewFrame()
{
	for (int32_t i = 0; i < ARRAYSIZE(_textureCaches); ++i)
	{
		_textureCaches[i]->OnNewFrame();
	}
}

ITextureCache* RenderContextResources::GetTextureCache(
	int32_t textureWidth,
	int32_t textureHeight) const
{
	if (textureWidth == 256 && textureHeight == 128)
	{
		return _textureCaches[6].get();
	}

	const int32_t longest = max(textureWidth, textureHeight);
	assert(longest >= 8);
	uint32_t log2Longest = 0;
	BitScanForward((DWORD*)&log2Longest, (DWORD)longest);
	log2Longest -= 3;
	assert(log2Longest <= 5);
	return _textureCaches[log2Longest].get();
}

_Use_decl_annotations_
void RenderContextResources::CreateShadersAndInputLayout(
	ID3D11Device* device)
{
	D2DX_CHECK_HR(
		device->CreateVertexShader(GameVS_cso, ARRAYSIZE(GameVS_cso), NULL, &_vertexShaders[(int32_t)RenderContextVertexShader::Game]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(GamePS_cso, ARRAYSIZE(GamePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Game]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(VideoPS_cso, ARRAYSIZE(VideoPS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Video]));

	D2DX_CHECK_HR(
		device->CreateVertexShader(DisplayVS_cso, ARRAYSIZE(DisplayVS_cso), NULL, &_vertexShaders[(int32_t)RenderContextVertexShader::Display]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(DisplayIntegerScalePS_cso, ARRAYSIZE(DisplayIntegerScalePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::DisplayIntegerScale]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(DisplayNonintegerScalePS_cso, ARRAYSIZE(DisplayNonintegerScalePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::DisplayNonintegerScale]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(DisplayBilinearScalePS_cso, ARRAYSIZE(DisplayBilinearScalePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::DisplayBilinearScale]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(DisplayCatmullRomScalePS_cso, ARRAYSIZE(DisplayCatmullRomScalePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::DisplayCatmullRomScale]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(DisplayXbrScalePS_cso, ARRAYSIZE(DisplayXbrScalePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::DisplayXbrScale]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(DisplayFsrEasuScalePS_cso, ARRAYSIZE(DisplayFsrEasuScalePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::DisplayFsrEasuScale]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(DisplayXbrzScalePS_cso, ARRAYSIZE(DisplayXbrzScalePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::DisplayXbrzScale]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(DisplayCrtScalePS_cso, ARRAYSIZE(DisplayCrtScalePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::DisplayCrtScale]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(SharpenCasPS_cso, ARRAYSIZE(SharpenCasPS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::SharpenCas]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(SharpenRcasPS_cso, ARRAYSIZE(SharpenRcasPS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::SharpenRcas]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ScaleFxPass0PS_cso, ARRAYSIZE(ScaleFxPass0PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ScaleFxPass0]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ScaleFxPass1PS_cso, ARRAYSIZE(ScaleFxPass1PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ScaleFxPass1]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ScaleFxPass2PS_cso, ARRAYSIZE(ScaleFxPass2PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ScaleFxPass2]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ScaleFxPass3PS_cso, ARRAYSIZE(ScaleFxPass3PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ScaleFxPass3]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ScaleFxPass4PS_cso, ARRAYSIZE(ScaleFxPass4PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ScaleFxPass4]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kConv0PS_cso, ARRAYSIZE(Anime4kConv0PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kConv0]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kConv1PS_cso, ARRAYSIZE(Anime4kConv1PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kConv1]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kConv2PS_cso, ARRAYSIZE(Anime4kConv2PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kConv2]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kConv3PS_cso, ARRAYSIZE(Anime4kConv3PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kConv3]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kLConv0PS_cso, ARRAYSIZE(Anime4kLConv0PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kLConv0]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kLConv1PS_cso, ARRAYSIZE(Anime4kLConv1PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kLConv1]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kLConv2PS_cso, ARRAYSIZE(Anime4kLConv2PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kLConv2]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kLConv3PS_cso, ARRAYSIZE(Anime4kLConv3PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kLConv3]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kLConv4PS_cso, ARRAYSIZE(Anime4kLConv4PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kLConv4]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kLConv5PS_cso, ARRAYSIZE(Anime4kLConv5PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kLConv5]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kLConv6PS_cso, ARRAYSIZE(Anime4kLConv6PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kLConv6]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kLConv7PS_cso, ARRAYSIZE(Anime4kLConv7PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kLConv7]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kLConv8PS_cso, ARRAYSIZE(Anime4kLConv8PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kLConv8]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kLDepthToSpacePS_cso, ARRAYSIZE(Anime4kLDepthToSpacePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kLDepthToSpace]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ArtCnnConv0PS_cso, ARRAYSIZE(ArtCnnConv0PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ArtCnnConv0]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ArtCnnConv1PS_cso, ARRAYSIZE(ArtCnnConv1PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ArtCnnConv1]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ArtCnnConv2PS_cso, ARRAYSIZE(ArtCnnConv2PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ArtCnnConv2]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ArtCnnConv3PS_cso, ARRAYSIZE(ArtCnnConv3PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ArtCnnConv3]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ArtCnnConv4PS_cso, ARRAYSIZE(ArtCnnConv4PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ArtCnnConv4]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ArtCnnConv5PS_cso, ARRAYSIZE(ArtCnnConv5PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ArtCnnConv5]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ArtCnnConv6PS_cso, ARRAYSIZE(ArtCnnConv6PS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ArtCnnConv6]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(ArtCnnDepthToSpacePS_cso, ARRAYSIZE(ArtCnnDepthToSpacePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::ArtCnnDepthToSpace]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Nnedi3YPS_cso, ARRAYSIZE(Nnedi3YPS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Nnedi3Y]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Nnedi3XPS_cso, ARRAYSIZE(Nnedi3XPS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Nnedi3X]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Nnedi3CombineYPS_cso, ARRAYSIZE(Nnedi3CombineYPS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Nnedi3CombineY]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Nnedi3ComposePS_cso, ARRAYSIZE(Nnedi3ComposePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Nnedi3Compose]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(SmaaEdgePS_cso, ARRAYSIZE(SmaaEdgePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::SmaaEdge]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(SmaaWeightPS_cso, ARRAYSIZE(SmaaWeightPS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::SmaaWeight]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(SmaaBlendPS_cso, ARRAYSIZE(SmaaBlendPS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::SmaaBlend]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(Anime4kDepthToSpacePS_cso, ARRAYSIZE(Anime4kDepthToSpacePS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Anime4kDepthToSpace]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(TextOverlayPS_cso, ARRAYSIZE(TextOverlayPS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::TextOverlay]));

	D2DX_CHECK_HR(
		device->CreatePixelShader(GammaPS_cso, ARRAYSIZE(GammaPS_cso), NULL, &_pixelShaders[(int32_t)RenderContextPixelShader::Gamma]));

	D3D11_INPUT_ELEMENT_DESC inputElementDescs[4] =
	{
		{ "POSITION", 0, DXGI_FORMAT_R16G16_SINT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 0, DXGI_FORMAT_R16G16_SINT, 0, 4, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "COLOR", 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 1, DXGI_FORMAT_R16G16_UINT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 }
	};

	D2DX_CHECK_HR(
		device->CreateInputLayout(inputElementDescs, ARRAYSIZE(inputElementDescs), GameVS_cso, ARRAYSIZE(GameVS_cso), &_inputLayout));
}

_Use_decl_annotations_
void RenderContextResources::CreateTexture1Ds(
	ID3D11Device* device)
{
	CD3D11_TEXTURE1D_DESC desc{
		DXGI_FORMAT_B8G8R8A8_UNORM,
		(UINT)256,
		D2DX_MAX_PALETTES,
		1U,
		D3D11_BIND_SHADER_RESOURCE,
		D3D11_USAGE_DEFAULT
	};

	Buffer<uint32_t> initialPalettes(D2DX_MAX_PALETTES * 256, true, 0xFFFFFFFF);

	D3D11_SUBRESOURCE_DATA subResourceData[D2DX_MAX_PALETTES];
	for (int32_t i = 0; i < D2DX_MAX_PALETTES; ++i)
	{
		subResourceData[i].pSysMem = initialPalettes.items + 256 * i;
		subResourceData[i].SysMemPitch = 0;
		subResourceData[i].SysMemSlicePitch = 0;
	}

	D2DX_CHECK_HR(
		device->CreateTexture1D(
			&desc,
			&subResourceData[0],
			&_texture1Ds[(int32_t)RenderContextTexture1D::Palette].texture));

	D2DX_CHECK_HR(
		device->CreateShaderResourceView(
			_texture1Ds[(int32_t)RenderContextTexture1D::Palette].texture.Get(),
			nullptr,
			&_texture1Ds[(int32_t)RenderContextTexture1D::Palette].srv));

	desc.ArraySize = 1;

	D2DX_CHECK_HR(
		device->CreateTexture1D(
			&desc,
			nullptr,
			&_texture1Ds[(int32_t)RenderContextTexture1D::GammaTable].texture));

	D2DX_CHECK_HR(
		device->CreateShaderResourceView(
			_texture1Ds[(int32_t)RenderContextTexture1D::GammaTable].texture.Get(),
			nullptr,
			&_texture1Ds[(int32_t)RenderContextTexture1D::GammaTable].srv));
}

_Use_decl_annotations_
void RenderContextResources::CreateTextureCaches(
	ID3D11Device* device)
{
	static const uint32_t capacities[7] = { 512, 1024, 2048, 2048, 1024, 512, 1024 };

	const uint32_t texturesPerAtlas = DetermineMaxTextureArraySize(device);
	D2DX_LOG("The device supports %u textures per atlas.", texturesPerAtlas);

	uint32_t totalSize = 0;
	for (int32_t i = 0; i < ARRAYSIZE(_textureCaches); ++i)
	{
		int32_t width = 1U << (i + 3);
		int32_t height = 1U << (i + 3);

		if (i == 6)
		{
			width = 256;
			height = 128;
		}

		_textureCaches[i] = std::make_unique<TextureCache>(width, height, capacities[i], texturesPerAtlas, device);

		D2DX_DEBUG_LOG("Creating texture cache for %i x %i with capacity %u (%u kB).", width, height, capacities[i], _textureCaches[i]->GetMemoryFootprint() / 1024);

		totalSize += _textureCaches[i]->GetMemoryFootprint();
	}

	D2DX_LOG("Total size of texture caches is %u kB.", totalSize / 1024);
}

_Use_decl_annotations_
uint32_t RenderContextResources::DetermineMaxTextureArraySize(
	ID3D11Device* device)
{
	for (uint32_t arraySize = 2048; arraySize > 512; arraySize /= 2)
	{
		CD3D11_TEXTURE2D_DESC desc{
			DXGI_FORMAT_R8G8B8A8_UNORM,
			16U,
			16U,
			arraySize,
			1U,
			D3D11_BIND_SHADER_RESOURCE,
			D3D11_USAGE_DEFAULT
		};

		ComPtr<ID3D11Texture2D> tempTexture;
		HRESULT hr = device->CreateTexture2D(&desc, nullptr, &tempTexture);

		if (SUCCEEDED(hr))
		{
			return arraySize;
		}
	}

	return 512;
}

_Use_decl_annotations_
void RenderContextResources::CreateVideoTextures(
	ID3D11Device* device)
{
	CD3D11_TEXTURE2D_DESC desc
	{
		DXGI_FORMAT_B8G8R8A8_UNORM,
		640,
		480,
		1U,
		1U,
		D3D11_BIND_SHADER_RESOURCE,
		D3D11_USAGE_DYNAMIC,
		D3D11_CPU_ACCESS_WRITE
	};

	_videoTextureSize = { 640, 480 };

	D2DX_CHECK_HR(
		device->CreateTexture2D(&desc, NULL, &_videoTexture));

	D2DX_CHECK_HR(
		device->CreateShaderResourceView(_videoTexture.Get(), NULL, &_videoTextureSrv));

	desc.Height = GetCinematicTextureSize().height;

	D2DX_CHECK_HR(
		device->CreateTexture2D(&desc, NULL, &_cinematicTexture));

	D2DX_CHECK_HR(
		device->CreateShaderResourceView(_cinematicTexture.Get(), NULL, &_cinematicTextureSrv));
}

_Use_decl_annotations_
void RenderContextResources::CreateFramebuffers(
	Size framebufferSize,
	ID3D11Device* device)
{
	DXGI_FORMAT renderTargetFormat = DXGI_FORMAT_R8G8B8A8_UNORM;

	UINT formatSupport = 0;
	HRESULT hr = device->CheckFormatSupport(DXGI_FORMAT_R10G10B10A2_UNORM, &formatSupport);
	if (SUCCEEDED(hr) &&
		(formatSupport & D3D11_FORMAT_SUPPORT_TEXTURE2D) &&
		(formatSupport & D3D11_FORMAT_SUPPORT_SHADER_LOAD) &&
		(formatSupport & D3D11_FORMAT_SUPPORT_RENDER_TARGET))
	{
		D2DX_LOG("Using DXGI_FORMAT_R10G10B10A2_UNORM for the render buffer.");
		renderTargetFormat = DXGI_FORMAT_R10G10B10A2_UNORM;
	}
	else
	{
		D2DX_LOG("Using DXGI_FORMAT_R8G8B8A8_UNORM for the render buffer.");
		hr = S_OK;
	}

	_framebufferSize = framebufferSize;

	CD3D11_TEXTURE2D_DESC desc
	{
		renderTargetFormat,
		(UINT)framebufferSize.width,
		(UINT)framebufferSize.height,
		1U,
		1U,
		D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET,
		D3D11_USAGE_DEFAULT
	};

	CD3D11_SHADER_RESOURCE_VIEW_DESC srvDesc
	{
		D3D11_SRV_DIMENSION_TEXTURE2D,
		renderTargetFormat
	};

	D2DX_CHECK_HR(
		device->CreateTexture2D(
			&desc,
			NULL,
			&_framebuffers[(int32_t)RenderContextFramebuffer::Game].texture));

	D2DX_CHECK_HR(
		device->CreateShaderResourceView(
			_framebuffers[(int32_t)RenderContextFramebuffer::Game].texture.Get(),
			&srvDesc,
			&_framebuffers[(int32_t)RenderContextFramebuffer::Game].srv));

	CD3D11_RENDER_TARGET_VIEW_DESC rtvDesc{
		D3D11_RTV_DIMENSION_TEXTURE2D,
		renderTargetFormat
	};

	D2DX_CHECK_HR(
		device->CreateRenderTargetView(
			_framebuffers[(int32_t)RenderContextFramebuffer::Game].texture.Get(),
			&rtvDesc,
			&_framebuffers[(int32_t)RenderContextFramebuffer::Game].rtv));

	desc.Format = DXGI_FORMAT_R8G8B8A8_TYPELESS;
	D2DX_CHECK_HR(
		device->CreateTexture2D(
			&desc,
			NULL,
			&_framebuffers[(int32_t)RenderContextFramebuffer::GammaCorrected].texture));

	srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	D2DX_CHECK_HR(
		device->CreateShaderResourceView(
			_framebuffers[(int32_t)RenderContextFramebuffer::GammaCorrected].texture.Get(),
			&srvDesc,
			&_framebuffers[(int32_t)RenderContextFramebuffer::GammaCorrected].srv));

	rtvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	D2DX_CHECK_HR(
		device->CreateRenderTargetView(
			_framebuffers[(int32_t)RenderContextFramebuffer::GammaCorrected].texture.Get(),
			&rtvDesc,
			&_framebuffers[(int32_t)RenderContextFramebuffer::GammaCorrected].rtv));

	desc.Format = DXGI_FORMAT_R16_TYPELESS;
	D2DX_CHECK_HR(
		device->CreateTexture2D(
			&desc,
			NULL,
			&_framebuffers[(int32_t)RenderContextFramebuffer::SurfaceId].texture));

	srvDesc.Format = DXGI_FORMAT_R16_UNORM;
	D2DX_CHECK_HR(
		device->CreateShaderResourceView(
			_framebuffers[(int32_t)RenderContextFramebuffer::SurfaceId].texture.Get(),
			&srvDesc,
			&_framebuffers[(int32_t)RenderContextFramebuffer::SurfaceId].srv));

	rtvDesc.Format = DXGI_FORMAT_R16_UNORM;
	D2DX_CHECK_HR(
		device->CreateRenderTargetView(
			_framebuffers[(int32_t)RenderContextFramebuffer::SurfaceId].texture.Get(),
			&rtvDesc,
			&_framebuffers[(int32_t)RenderContextFramebuffer::SurfaceId].rtv));
}

void RenderContextResources::SetFramebufferSize(
	Size framebufferSize,
	ID3D11Device* device)
{
	for (auto& framebuffer : _framebuffers)
	{
		framebuffer.srv = nullptr;
		framebuffer.rtv = nullptr;
		framebuffer.texture = nullptr;
	}

	CreateFramebuffers(framebufferSize, device);
}

_Use_decl_annotations_
void RenderContextResources::CreateRasterizerState(
	ID3D11Device* device)
{
	CD3D11_RASTERIZER_DESC rasterizerDesc{ CD3D11_DEFAULT() };

	rasterizerDesc.CullMode = D3D11_CULL_NONE;
	rasterizerDesc.DepthClipEnable = false;
	rasterizerDesc.FillMode = D3D11_FILL_SOLID;
	rasterizerDesc.ScissorEnable = FALSE;
	D2DX_CHECK_HR(
		device->CreateRasterizerState(&rasterizerDesc, &_rasterizerStateNoScissor));

	rasterizerDesc.ScissorEnable = TRUE;
	D2DX_CHECK_HR(
		device->CreateRasterizerState(&rasterizerDesc, &_rasterizerState));
}

_Use_decl_annotations_
void RenderContextResources::CreateSamplerStates(
	ID3D11Device* device)
{
	CD3D11_SAMPLER_DESC samplerDesc{ CD3D11_DEFAULT() };

	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
	D2DX_CHECK_HR(
		device->CreateSamplerState(&samplerDesc, _samplerState[0].GetAddressOf()));

	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
	D2DX_CHECK_HR(
		device->CreateSamplerState(&samplerDesc, _samplerState[1].GetAddressOf()));
}

_Use_decl_annotations_
void RenderContextResources::CreateBlendStates(
	ID3D11Device* device)
{
	for (int32_t i = 0; i < (int32_t)AlphaBlend::Count; ++i)
	{
		AlphaBlend alphaBlend = (AlphaBlend)i;

		D3D11_BLEND_DESC blendDesc;
		ZeroMemory(&blendDesc, sizeof(D3D11_BLEND_DESC));
		blendDesc.IndependentBlendEnable = TRUE;

		if (alphaBlend == AlphaBlend::Opaque)
		{
			blendDesc.RenderTarget[0].BlendEnable = TRUE;
			blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;

			blendDesc.RenderTarget[1].BlendEnable = TRUE;
			blendDesc.RenderTarget[1].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			blendDesc.RenderTarget[1].SrcBlend = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[1].DestBlend = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].SrcBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].DestBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].BlendOp = D3D11_BLEND_OP_MAX;
			blendDesc.RenderTarget[1].BlendOpAlpha = D3D11_BLEND_OP_ADD;
		}
		else if (alphaBlend == AlphaBlend::Additive)
		{
			blendDesc.RenderTarget[0].BlendEnable = TRUE;
			blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;

			blendDesc.RenderTarget[1].BlendEnable = TRUE;
			blendDesc.RenderTarget[1].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			blendDesc.RenderTarget[1].SrcBlend = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].DestBlend = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[1].SrcBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].DestBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].BlendOp = D3D11_BLEND_OP_ADD;
			blendDesc.RenderTarget[1].BlendOpAlpha = D3D11_BLEND_OP_ADD;
		}
		else if (alphaBlend == AlphaBlend::Multiplicative)
		{
			blendDesc.RenderTarget[0].BlendEnable = TRUE;
			blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_SRC_COLOR;
			blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;

			blendDesc.RenderTarget[1].BlendEnable = TRUE;
			blendDesc.RenderTarget[1].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			blendDesc.RenderTarget[1].SrcBlend = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].DestBlend = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[1].SrcBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].DestBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].BlendOp = D3D11_BLEND_OP_ADD;
			blendDesc.RenderTarget[1].BlendOpAlpha = D3D11_BLEND_OP_ADD;
		}
		else if (alphaBlend == AlphaBlend::SrcAlphaInvSrcAlpha)
		{
			blendDesc.RenderTarget[0].BlendEnable = TRUE;
			blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
			blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
			blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;

			blendDesc.RenderTarget[1].BlendEnable = TRUE;
			blendDesc.RenderTarget[1].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			blendDesc.RenderTarget[1].SrcBlend = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[1].DestBlend = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].SrcBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].DestBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[1].BlendOp = D3D11_BLEND_OP_MAX;
			blendDesc.RenderTarget[1].BlendOpAlpha = D3D11_BLEND_OP_ADD;
		}
		else
		{
			assert(false && "Unhandled alphablend.");
		}

		D2DX_CHECK_HR(
			device->CreateBlendState(&blendDesc, &_blendStates[i]));
	}
}

_Use_decl_annotations_
void RenderContextResources::CreateVertexBuffer(
	uint32_t vbSizeBytes,
	ID3D11Device* device)
{
	const CD3D11_BUFFER_DESC vbDesc
	{
		vbSizeBytes,
		D3D11_BIND_VERTEX_BUFFER,
		D3D11_USAGE_DYNAMIC,
		D3D11_CPU_ACCESS_WRITE
	};

	D2DX_CHECK_HR(
		device->CreateBuffer(&vbDesc, NULL, &_vb));
}

_Use_decl_annotations_
void RenderContextResources::CreateConstantBuffer(
	uint32_t cbSizeBytes,
	ID3D11Device* device)
{
	CD3D11_BUFFER_DESC desc
	{
		cbSizeBytes,
		D3D11_BIND_CONSTANT_BUFFER,
		D3D11_USAGE_DYNAMIC,
		D3D11_CPU_ACCESS_WRITE
	};

	D2DX_CHECK_HR(
		device->CreateBuffer(&desc, NULL, _cb.GetAddressOf()));
}
