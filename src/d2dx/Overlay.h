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

#include "Types.h"
#include "Options.h"

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace d2dx
{
	struct ID2DXContext;
	struct IRenderContext;

	/* In-game settings menu (Dear ImGui), toggled with Ctrl+F1. */
	class Overlay final
	{
	public:
		Overlay(
			_In_ HWND hWnd,
			_In_ ID3D11Device* device,
			_In_ ID3D11DeviceContext* deviceContext,
			_In_ ID2DXContext* d2dxContext,
			_In_ IRenderContext* renderContext);

		~Overlay() noexcept;

		bool IsVisible() const;

		/* Returns true if the message was consumed and must not reach the game. */
		bool HandleMessage(
			_In_ HWND hWnd,
			_In_ UINT uMsg,
			_In_ WPARAM wParam,
			_In_ LPARAM lParam,
			_Out_ LRESULT* result);

		void Render();

	private:
		void Toggle();
		void DrawUi();
		bool SaveCfg();

		bool _visible = false;
		HWND _hWnd;
		ID2DXContext* _d2dxContext;
		IRenderContext* _renderContext;
		Options _initial;

		int32_t _mode = 0;
		bool _positionCentered = true;
		int32_t _position[2] = { 0, 0 };
		bool _autoGameSize = true;
		int32_t _gameSize[2] = { 960, 540 };
		char _status[160] = { 0 };
	};
}
