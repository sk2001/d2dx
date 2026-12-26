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

bool RenderContext::DrawSmaa()
{
	const Size size = _resources->GetFramebufferSize();

	if (!PrepareTexture(_smaaEdges, size, DXGI_FORMAT_R8G8_UNORM) ||
		!PrepareTexture(_smaaWeights, size, DXGI_FORMAT_R8G8B8A8_UNORM))
	{
		return false;
	}

	ID3D11ShaderResourceView* const scene = _resources->GetFramebufferSrv(RenderContextFramebuffer::GammaCorrected);
	ID3D11ShaderResourceView* const ids = _resources->GetFramebufferSrv(RenderContextFramebuffer::SurfaceId);
	const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

	const auto pass = [this](RenderContextPixelShader shader, ID3D11RenderTargetView* target,
		ID3D11ShaderResourceView* input0, ID3D11ShaderResourceView* input1, ID3D11ShaderResourceView* input2)
	{
		/* A texture cannot be read and written at once, so the inputs are released first. */
		SetShaderState(nullptr, nullptr, nullptr, nullptr);
		SetRenderTargets(target, nullptr);
		UpdateViewport({ 0, 0, GetInternalSize().width, GetInternalSize().height });

		SetShaderState(
			_resources->GetVertexShader(RenderContextVertexShader::Display),
			_resources->GetPixelShader(shader),
			input0,
			input1);
		_deviceContext->PSSetShaderResources(2, 1, &input2);

		const uint32_t startVertexLocation = _vbWriteIndex;
		const uint32_t vertexCount = UpdateVerticesWithFullScreenTriangle(
			GetInternalSize(),
			_resources->GetFramebufferSize(),
			{ 0, 0, GetInternalSize().width, GetInternalSize().height });
		_deviceContext->Draw(vertexCount, startVertexLocation);

		ID3D11ShaderResourceView* none = nullptr;
		_deviceContext->PSSetShaderResources(2, 1, &none);
		SetShaderState(nullptr, nullptr, nullptr, nullptr);
	};

	/* The edge and weight passes only write where there is something: the rest must be empty. */
	_deviceContext->ClearRenderTargetView(_smaaEdges.rtv.Get(), clear);
	pass(RenderContextPixelShader::SmaaEdge, _smaaEdges.rtv.Get(), scene, ids, nullptr);
	_deviceContext->ClearRenderTargetView(_smaaWeights.rtv.Get(), clear);
	pass(RenderContextPixelShader::SmaaWeight, _smaaWeights.rtv.Get(), _smaaEdges.srv.Get(), _resources->GetSmaaAreaSrv(), _resources->GetSmaaSearchSrv());
	pass(RenderContextPixelShader::SmaaBlend, _resources->GetFramebufferRtv(RenderContextFramebuffer::Game), scene, _smaaWeights.srv.Get(), ids);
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

	const int32_t factor = filtering == FilteringOption::ScaleFx ? 3 : (filtering == FilteringOption::Anime4k || filtering == FilteringOption::Anime4kL || filtering == FilteringOption::ArtCnn || filtering == FilteringOption::Nnedi3 ? 2 : 1);

	/* The display vertices carry the height of their source in 12 bits. */
	if (factor == 1 || GetInternalSize().height * factor > 4095)
	{
		return nullptr;
	}

	const int32_t passTextureCount = filtering == FilteringOption::Anime4kL ? 5 : (filtering == FilteringOption::ArtCnn ? 4 : (factor == 3 || filtering == FilteringOption::Nnedi3 ? 3 : 2));

	for (int32_t i = 0; i < passTextureCount; ++i)
	{
		/* ArtCNN keeps 16 features for each pixel in a block of 2x2 texels, except in its last pass. */
		Size size = filtering == FilteringOption::ArtCnn && i < 3 ? GetInternalSize() * 2 : GetInternalSize();

		/* NNEDI3 doubles the height first, then the width. */
		if (filtering == FilteringOption::Nnedi3 && i > 0)
		{
			size.height *= 2;
		}

		if (!PrepareTexture(_passTextures[i], size, DXGI_FORMAT_R16G16B16A16_FLOAT))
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
	else if (filtering == FilteringOption::Anime4kL)
	{
		DrawPass(RenderContextPixelShader::Anime4kLConv0, gameImage, nullptr, t[0]);
		DrawPass(RenderContextPixelShader::Anime4kLConv1, gameImage, nullptr, t[1]);
		DrawPass(RenderContextPixelShader::Anime4kLConv2, t[0].srv.Get(), t[1].srv.Get(), t[2]);
		DrawPass(RenderContextPixelShader::Anime4kLConv3, t[0].srv.Get(), t[1].srv.Get(), t[3]);
		DrawPass(RenderContextPixelShader::Anime4kLConv4, t[2].srv.Get(), t[3].srv.Get(), t[0]);
		DrawPass(RenderContextPixelShader::Anime4kLConv5, t[2].srv.Get(), t[3].srv.Get(), t[1]);
		DrawPass(RenderContextPixelShader::Anime4kLConv6, t[0].srv.Get(), t[1].srv.Get(), t[2]);
		DrawPass(RenderContextPixelShader::Anime4kLConv7, t[0].srv.Get(), t[1].srv.Get(), t[3]);
		DrawPass(RenderContextPixelShader::Anime4kLConv8, t[0].srv.Get(), t[1].srv.Get(), t[4]);

		ID3D11ShaderResourceView* more[2] = { t[4].srv.Get(), gameImage };
		_deviceContext->PSSetShaderResources(2, 2, more);
		DrawPass(RenderContextPixelShader::Anime4kLDepthToSpace, t[2].srv.Get(), t[3].srv.Get(), _upscaledImage);
		ID3D11ShaderResourceView* none[2] = { nullptr, nullptr };
		_deviceContext->PSSetShaderResources(2, 2, none);
	}
	else if (filtering == FilteringOption::ArtCnn)
	{
		DrawPass(RenderContextPixelShader::ArtCnnConv0, gameImage, nullptr, t[0]);
		DrawPass(RenderContextPixelShader::ArtCnnConv1, t[0].srv.Get(), nullptr, t[1]);
		DrawPass(RenderContextPixelShader::ArtCnnConv2, t[1].srv.Get(), nullptr, t[2]);
		DrawPass(RenderContextPixelShader::ArtCnnConv3, t[2].srv.Get(), nullptr, t[1]);
		DrawPass(RenderContextPixelShader::ArtCnnConv4, t[1].srv.Get(), nullptr, t[2]);
		DrawPass(RenderContextPixelShader::ArtCnnConv5, t[2].srv.Get(), nullptr, t[1]);
		DrawPass(RenderContextPixelShader::ArtCnnConv6, t[0].srv.Get(), t[1].srv.Get(), t[3]);
		DrawPass(RenderContextPixelShader::ArtCnnDepthToSpace, t[3].srv.Get(), gameImage, _upscaledImage);
	}
	else if (filtering == FilteringOption::Nnedi3)
	{
		DrawPass(RenderContextPixelShader::Nnedi3Y, gameImage, nullptr, t[0]);
		DrawPass(RenderContextPixelShader::Nnedi3CombineY, gameImage, t[0].srv.Get(), t[1]);
		DrawPass(RenderContextPixelShader::Nnedi3X, t[1].srv.Get(), nullptr, t[2]);

		ID3D11ShaderResourceView* more[1] = { gameImage };
		_deviceContext->PSSetShaderResources(2, 1, more);
		DrawPass(RenderContextPixelShader::Nnedi3Compose, t[1].srv.Get(), t[2].srv.Get(), _upscaledImage);
		ID3D11ShaderResourceView* none[1] = { nullptr };
		_deviceContext->PSSetShaderResources(2, 1, none);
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
