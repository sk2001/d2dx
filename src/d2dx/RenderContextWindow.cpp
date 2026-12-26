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
#include "D2DXContextFactory.h"
#include "RenderContext.h"
#include "Metrics.h"
#include "Utils.h"

/* Window, monitor and cursor handling of RenderContext. */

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

_Use_decl_annotations_
void RenderContext::SetSizes(
	Size gameSize,
	Size windowSize)
{
	_gameSize = gameSize;
	_windowSize = windowSize;

	/* The game is rendered into images of its own size, so that any size can be chosen while it runs. */
	if (_resources && !(_resources->GetFramebufferSize() == GetInternalSize()))
	{
		SetShaderState(nullptr, nullptr, nullptr, nullptr);
		SetRenderTargets(nullptr, nullptr);
		_resources->SetFramebufferSize(GetInternalSize(), _device.Get());

		const float black[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		_deviceContext->ClearRenderTargetView(_resources->GetFramebufferRtv(RenderContextFramebuffer::Game), black);
		_deviceContext->ClearRenderTargetView(_resources->GetFramebufferRtv(RenderContextFramebuffer::SurfaceId), black);
		SetRenderTargets(
			_resources->GetFramebufferRtv(RenderContextFramebuffer::Game),
			_resources->GetFramebufferRtv(RenderContextFramebuffer::SurfaceId));
	}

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
		UpdateViewport({ 0,0,_gameSize.width, _gameSize.height }, _textureScale);
		Present();
	}
}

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

void RenderContext::ApplyMonitorChange()
{
	SelectMonitor();

	if (!_swapChain1 || !_resources)
	{
		return;
	}

	SetRenderTargets(nullptr, nullptr);
	_backbufferRtv = nullptr;

	if (!CheckDevice(_swapChain1->ResizeBuffers(0, _desktopSize.width, _desktopSize.height, DXGI_FORMAT_UNKNOWN, _swapChainCreateFlags), "ResizeBuffers"))
	{
		return;
	}

	ComPtr<ID3D11Texture2D> backbuffer;
	D2DX_CHECK_HR(_swapChain1->GetBuffer(0, IID_PPV_ARGS(&backbuffer)));
	D2DX_CHECK_HR(_device->CreateRenderTargetView(backbuffer.Get(), nullptr, &_backbufferRtv));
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
