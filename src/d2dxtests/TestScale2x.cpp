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
#include "CppUnitTest.h"

#include "Scale2xReference.h"
#include "../d2dx/Types.h"
#include "../d2dx/Vertex.h"
#include "../d2dx/GameVS_cso.h"
#include "../d2dx/GamePS_cso.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace d2dxtests
{
	TEST_CLASS(TestScale2x)
	{
	public:
		TEST_METHOD(SmoothsADiagonal)
		{
			const uint8_t src[4] = {
				1, 0,
				0, 1 };
			const uint8_t expected[16] = {
				1, 1, 0, 0,
				1, 0, 1, 0,
				0, 1, 0, 1,
				0, 0, 1, 1 };
			uint8_t dst[16] = {};

			d2dx::Scale2x(src, 2, 2, dst);

			for (int32_t i = 0; i < 16; ++i)
			{
				Assert::AreEqual((int32_t)expected[i], (int32_t)dst[i]);
			}
		}

		/* Draws textures with the game shaders on the software rasterizer of Windows. */
		TEST_METHOD(ShaderMatchesReference)
		{
			for (const auto& size : { d2dx::Size{ 8, 8 }, d2dx::Size{ 16, 8 }, d2dx::Size{ 8, 32 }, d2dx::Size{ 256, 128 } })
			{
				/* Few different values, so that there are many edges to smooth. */
				std::vector<uint8_t> src((size_t)size.width * size.height);
				uint32_t random = 12345;
				for (auto& pixel : src)
				{
					random = random * 1664525u + 1013904223u;
					pixel = (uint8_t)(1 + (random >> 24) % 3);
				}

				std::vector<uint8_t> smoothed(src.size() * 4);
				d2dx::Scale2x(src.data(), size.width, size.height, smoothed.data());

				std::vector<uint8_t> doubled(src.size() * 4);
				for (int32_t y = 0; y < size.height * 2; ++y)
				{
					for (int32_t x = 0; x < size.width * 2; ++x)
					{
						doubled[(size_t)y * size.width * 2 + x] = src[(size_t)(y / 2) * size.width + x / 2];
					}
				}

				Assert::IsTrue(Draw(src, size, true) == smoothed);
				Assert::IsTrue(Draw(src, size, false) == doubled);
			}
		}

	private:
		/* Returns the palette index drawn on each pixel, for a game image of the size of the texture. */
		static std::vector<uint8_t> Draw(const std::vector<uint8_t>& src, d2dx::Size size, bool smooth)
		{
			ComPtr<ID3D11Device> device;
			ComPtr<ID3D11DeviceContext> context;
			D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_10_1;
			Check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, &featureLevel, 1,
				D3D11_SDK_VERSION, &device, nullptr, &context));

			/* The texture is in the corner of a larger slice whose other pixels must not be read. */
			const int32_t slice = 256;
			std::vector<uint8_t> texels((size_t)slice * slice, 200);
			for (int32_t y = 0; y < size.height; ++y)
			{
				memcpy(&texels[(size_t)y * slice], &src[(size_t)y * size.width], size.width);
			}

			D3D11_SUBRESOURCE_DATA data{ texels.data(), slice, 0 };
			CD3D11_TEXTURE2D_DESC textureDesc(DXGI_FORMAT_R8_UINT, slice, slice, 1, 1);
			ComPtr<ID3D11Texture2D> texture;
			Check(device->CreateTexture2D(&textureDesc, &data, &texture));
			CD3D11_SHADER_RESOURCE_VIEW_DESC textureViewDesc(D3D11_SRV_DIMENSION_TEXTURE2DARRAY);
			ComPtr<ID3D11ShaderResourceView> textureSrv;
			Check(device->CreateShaderResourceView(texture.Get(), &textureViewDesc, &textureSrv));

			/* Palette entry i has the color (i, 0, 0). */
			uint32_t colors[256];
			for (uint32_t i = 0; i < 256; ++i)
			{
				colors[i] = 0xFF000000 | i;
			}

			D3D11_SUBRESOURCE_DATA paletteData{ colors, 0, 0 };
			CD3D11_TEXTURE1D_DESC paletteDesc(DXGI_FORMAT_R8G8B8A8_UNORM, 256, 1, 1);
			ComPtr<ID3D11Texture1D> palette;
			Check(device->CreateTexture1D(&paletteDesc, &paletteData, &palette));
			CD3D11_SHADER_RESOURCE_VIEW_DESC paletteViewDesc(D3D11_SRV_DIMENSION_TEXTURE1DARRAY);
			ComPtr<ID3D11ShaderResourceView> paletteSrv;
			Check(device->CreateShaderResourceView(palette.Get(), &paletteViewDesc, &paletteSrv));

			CD3D11_TEXTURE2D_DESC targetDesc(DXGI_FORMAT_R8G8B8A8_UNORM, size.width * 2, size.height * 2, 1, 1, D3D11_BIND_RENDER_TARGET);
			ComPtr<ID3D11Texture2D> target;
			Check(device->CreateTexture2D(&targetDesc, nullptr, &target));
			ComPtr<ID3D11RenderTargetView> rtv;
			Check(device->CreateRenderTargetView(target.Get(), nullptr, &rtv));

			const int32_t corners[6][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 0, 1 }, { 1, 0 }, { 1, 1 } };
			d2dx::Vertex vertices[6];
			for (int32_t i = 0; i < 6; ++i)
			{
				const int32_t x = corners[i][0] * size.width;
				const int32_t y = corners[i][1] * size.height;
				vertices[i] = d2dx::Vertex(x, y, x, y, 0xFFFFFFFF, false, 0, 0, 0);
				if (smooth)
				{
					vertices[i].SetSmoothedTextureSize(size.width, size.height);
				}
			}

			/* The layout of the constants of Constants.hlsli. */
			float constants[16] = {};
			constants[0] = (float)size.width;
			constants[1] = (float)size.height;
			constants[2] = 1.0f / size.width;
			constants[3] = 1.0f / size.height;
			constants[12] = 2.0f;

			ComPtr<ID3D11Buffer> vertexBuffer;
			ComPtr<ID3D11Buffer> constantBuffer;
			D3D11_SUBRESOURCE_DATA vertexData{ vertices, 0, 0 };
			D3D11_SUBRESOURCE_DATA constantData{ constants, 0, 0 };
			CD3D11_BUFFER_DESC vertexDesc(sizeof(vertices), D3D11_BIND_VERTEX_BUFFER);
			CD3D11_BUFFER_DESC constantDesc(sizeof(constants), D3D11_BIND_CONSTANT_BUFFER);
			Check(device->CreateBuffer(&vertexDesc, &vertexData, &vertexBuffer));
			Check(device->CreateBuffer(&constantDesc, &constantData, &constantBuffer));

			const D3D11_INPUT_ELEMENT_DESC elements[4] =
			{
				{ "POSITION", 0, DXGI_FORMAT_R16G16_SINT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
				{ "TEXCOORD", 0, DXGI_FORMAT_R16G16_SINT, 0, 4, D3D11_INPUT_PER_VERTEX_DATA, 0 },
				{ "COLOR", 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0 },
				{ "TEXCOORD", 1, DXGI_FORMAT_R16G16_UINT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 }
			};

			ComPtr<ID3D11InputLayout> inputLayout;
			ComPtr<ID3D11VertexShader> vertexShader;
			ComPtr<ID3D11PixelShader> pixelShader;
			Check(device->CreateInputLayout(elements, 4, GameVS_cso, ARRAYSIZE(GameVS_cso), &inputLayout));
			Check(device->CreateVertexShader(GameVS_cso, ARRAYSIZE(GameVS_cso), nullptr, &vertexShader));
			Check(device->CreatePixelShader(GamePS_cso, ARRAYSIZE(GamePS_cso), nullptr, &pixelShader));

			const UINT stride = sizeof(d2dx::Vertex);
			const UINT offset = 0;
			ID3D11ShaderResourceView* srvs[2] = { textureSrv.Get(), paletteSrv.Get() };
			CD3D11_VIEWPORT viewport(0.0f, 0.0f, size.width * 2.0f, size.height * 2.0f);

			context->IASetInputLayout(inputLayout.Get());
			context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			context->IASetVertexBuffers(0, 1, vertexBuffer.GetAddressOf(), &stride, &offset);
			context->VSSetShader(vertexShader.Get(), nullptr, 0);
			context->PSSetShader(pixelShader.Get(), nullptr, 0);
			context->VSSetConstantBuffers(0, 1, constantBuffer.GetAddressOf());
			context->PSSetConstantBuffers(0, 1, constantBuffer.GetAddressOf());
			context->PSSetShaderResources(0, 2, srvs);
			context->RSSetViewports(1, &viewport);

			CD3D11_RASTERIZER_DESC rasterizerDesc(D3D11_DEFAULT);
			rasterizerDesc.CullMode = D3D11_CULL_NONE;
			ComPtr<ID3D11RasterizerState> rasterizer;
			Check(device->CreateRasterizerState(&rasterizerDesc, &rasterizer));
			context->RSSetState(rasterizer.Get());

			context->OMSetRenderTargets(1, rtv.GetAddressOf(), nullptr);
			context->Draw(6, 0);

			targetDesc.BindFlags = 0;
			targetDesc.Usage = D3D11_USAGE_STAGING;
			targetDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
			ComPtr<ID3D11Texture2D> staging;
			Check(device->CreateTexture2D(&targetDesc, nullptr, &staging));
			context->CopyResource(staging.Get(), target.Get());

			D3D11_MAPPED_SUBRESOURCE mapped{};
			Check(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped));
			std::vector<uint8_t> result;
			for (int32_t y = 0; y < size.height * 2; ++y)
			{
				const uint8_t* row = (const uint8_t*)mapped.pData + (size_t)y * mapped.RowPitch;
				for (int32_t x = 0; x < size.width * 2; ++x)
				{
					result.push_back(row[x * 4]);
				}
			}
			context->Unmap(staging.Get(), 0);
			return result;
		}

		static void Check(HRESULT hr)
		{
			Assert::IsTrue(SUCCEEDED(hr));
		}

	public:
		TEST_METHOD(KeepsStraightEdgesAndSize)
		{
			const uint8_t src[4] = {
				7, 9,
				7, 9 };
			uint8_t dst[17] = {};
			dst[16] = 123;

			d2dx::Scale2x(src, 2, 2, dst);

			for (int32_t i = 0; i < 16; ++i)
			{
				Assert::AreEqual((i & 2) ? 9 : 7, (int32_t)dst[i]);
			}
			Assert::AreEqual(123, (int32_t)dst[16]);
		}
	};
}
