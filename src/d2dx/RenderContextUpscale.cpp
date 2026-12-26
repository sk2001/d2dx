#include "pch.h"
#include "RenderContext.h"
#include "RenderContextResources.h"

/* The filters made of several passes (ScaleFX, Anime4K), and the textures they draw into. */

using namespace d2dx;

_Use_decl_annotations_
bool RenderContext::PrepareTexture(
	RenderTexture& texture,
	Size size,
	DXGI_FORMAT format)
{
	if (size.width <= 0 || size.height <= 0)
	{
		return false;
	}

	if (texture.srv && texture.size.width == size.width && texture.size.height == size.height && texture.format == format)
	{
		return true;
	}

	/* The old views must not stay bound, or be remembered as bound. */
	SetRenderTargets(nullptr, nullptr);
	texture.rtv = nullptr;
	texture.srv = nullptr;

	CD3D11_TEXTURE2D_DESC desc(format, size.width, size.height, 1, 1,
		D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE);

	ComPtr<ID3D11Texture2D> resource;
	if (!CheckDevice(_device->CreateTexture2D(&desc, nullptr, &resource), "CreateTexture2D") ||
		!CheckDevice(_device->CreateRenderTargetView(resource.Get(), nullptr, &texture.rtv), "CreateRenderTargetView") ||
		!CheckDevice(_device->CreateShaderResourceView(resource.Get(), nullptr, &texture.srv), "CreateShaderResourceView"))
	{
		return false;
	}

	texture.size = size;
	texture.format = format;
	return true;
}

_Use_decl_annotations_
void RenderContext::DrawPass(
	RenderContextPixelShader pixelShader,
	ID3D11ShaderResourceView* input0,
	ID3D11ShaderResourceView* input1,
	const RenderTexture& target)
{
	/* A texture cannot be read and written at once, so the inputs are released first. */
	SetShaderState(nullptr, nullptr, nullptr, nullptr);
	SetRenderTargets(target.rtv.Get(), nullptr);
	UpdateViewport({ 0, 0, target.size.width, target.size.height });

	SetShaderState(
		_resources->GetVertexShader(RenderContextVertexShader::Display),
		_resources->GetPixelShader(pixelShader),
		input0,
		input1);

	const uint32_t startVertexLocation = _vbWriteIndex;
	const uint32_t vertexCount = UpdateVerticesWithFullScreenTriangle(
		GetInternalSize(),
		_resources->GetFramebufferSize(),
		{ 0, 0, target.size.width, target.size.height });

	_deviceContext->Draw(vertexCount, startVertexLocation);

	SetShaderState(nullptr, nullptr, nullptr, nullptr);
}

_Use_decl_annotations_
ID3D11ShaderResourceView* RenderContext::UpscaleGameImage(
	FilteringOption filtering,
	ID3D11ShaderResourceView* gameImage,
	Size* upscaledSize)
{
	_upscaleFactor = 1;
	*upscaledSize = { 0, 0 };

	const int32_t factor = filtering == FilteringOption::ScaleFx ? 3 : (filtering == FilteringOption::Anime4k ? 2 : 1);

	/* The display vertices carry the height of their source in 12 bits. */
	if (factor == 1 || GetInternalSize().height * factor > 4095)
	{
		return nullptr;
	}

	const int32_t passTextureCount = factor == 3 ? 3 : 2;

	for (int32_t i = 0; i < passTextureCount; ++i)
	{
		if (!PrepareTexture(_passTextures[i], GetInternalSize(), DXGI_FORMAT_R16G16B16A16_FLOAT))
		{
			return nullptr;
		}
	}

	if (!PrepareTexture(_upscaledImage, GetInternalSize() * factor, DXGI_FORMAT_R10G10B10A2_UNORM))
	{
		return nullptr;
	}

	RenderTexture* t = _passTextures;

	if (filtering == FilteringOption::ScaleFx)
	{
		DrawPass(RenderContextPixelShader::ScaleFxPass0, gameImage, nullptr, t[0]);
		DrawPass(RenderContextPixelShader::ScaleFxPass1, t[0].srv.Get(), nullptr, t[1]);
		DrawPass(RenderContextPixelShader::ScaleFxPass2, t[1].srv.Get(), t[0].srv.Get(), t[2]);
		DrawPass(RenderContextPixelShader::ScaleFxPass3, t[2].srv.Get(), nullptr, t[0]);
		DrawPass(RenderContextPixelShader::ScaleFxPass4, t[0].srv.Get(), gameImage, _upscaledImage);
	}
	else
	{
		DrawPass(RenderContextPixelShader::Anime4kConv0, gameImage, nullptr, t[0]);
		DrawPass(RenderContextPixelShader::Anime4kConv1, t[0].srv.Get(), nullptr, t[1]);
		DrawPass(RenderContextPixelShader::Anime4kConv2, t[1].srv.Get(), nullptr, t[0]);
		DrawPass(RenderContextPixelShader::Anime4kConv3, t[0].srv.Get(), nullptr, t[1]);
		DrawPass(RenderContextPixelShader::Anime4kDepthToSpace, t[1].srv.Get(), gameImage, _upscaledImage);
	}

	_upscaleFactor = factor;
	*upscaledSize = _upscaledImage.size;
	return _upscaledImage.srv.Get();
}
