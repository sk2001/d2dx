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
#include "FpsHistory.h"
#include "ProfileStore.h"
#include "Localization.h"

#include <functional>
#include <string>
#include <vector>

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

		/* Returns true if the message was consumed and must not reach the game. */
		bool HandleMessage(
			_In_ HWND hWnd,
			_In_ UINT uMsg,
			_In_ WPARAM wParam,
			_In_ LPARAM lParam,
			_Out_ LRESULT* result);

		void Render();

		/* Shows a short notice after a screenshot. A null path means the capture failed. */
		void NotifyScreenshot(
			_In_opt_z_ const char* path);

		/* Called when the user finished dragging the framed window. */
		void OnWindowMoved(
			_In_ int32_t x,
			_In_ int32_t y);

	private:
		/* The text in the language of the settings. */
		const char* Tr(
			_In_ TextId id) const;
		std::string Tr(
			_In_ TextId id,
			_In_ const std::string& argument) const;
		void Toggle();
		float GetUiScale() const;
		bool MatchesHotkey(
			_In_ HotkeyAction action,
			_In_ WPARAM wParam) const;
		void ToggleMouseLock();
		void ResetToDefaults();
		bool ExportDiagnostic();
		void ShowToast(
			_In_z_ const char* text);
		void SyncUiStateFromOptions();
		void DrawFps();
		/* Writes the position of the FPS counter to the profile, without the other unsaved settings. */
		void SaveFpsPosition();
		void DrawToast(
			_In_ int64_t nowTicks);
		void ApplyTheme(
			_In_ float uiScale);
		/* The menu, in OverlayMenu.cpp. */
		void DrawUi();
		void DrawNavigation(
			_In_ float footerHeight);
		void DrawDisplayTab();
		void DrawImageTab();
		void DrawPerformanceTab();
		void DrawCounterTab();
		void DrawControlsTab();
		void DrawAdvancedTab();
		void DrawProfileBar();
		void DrawLanguageSelector();
		void DrawNewProfilePopup();
		void DrawFooter();
		bool Confirm(
			_In_z_ const char* title,
			_In_z_ const char* text);
		bool RestartNeeded() const;
		void CaptureHotkey(
			_In_ WPARAM wParam);
		/* Writes one change to the profile in use, without the other unsaved settings. */
		void PersistSetting(
			_In_ const std::function<void(Options&)>& change);
		bool SaveProfile();
		void RefreshProfiles();
		/* Unsaved changes are lost. */
		bool SwitchProfile(
			_In_ const std::string& name);
		/* A new profile with the current settings, which becomes the one in use. */
		bool CreateProfile(
			_In_ const std::string& name);
		bool DeleteActiveProfile();
		void RevertToSaved();
		void LoadOptions(
			_In_ const std::string& text);
		std::string BuildCfgText() const;
		bool WriteTextFile(
			_In_z_ const char* path,
			_In_ const std::string& text) const;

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
		std::string _status;
		std::string _shownStatus;
		double _statusUntil = 0.0;
		std::string _savedText;
		float _themeScale = 0.0f;
		int32_t _tab = 0; /* kept while the game runs */
		int32_t _capturingHotkey = -1;
		int32_t _uiScaleSetting = 0;
		bool _editingUiScale = false;
		bool _popupOpen = false;
		bool _closePopup = false;

		ProfileStore _profiles;
		std::vector<std::string> _profileNames;
		std::string _activeProfile;
		std::string _requestedProfile; /* waiting for the confirmation to lose unsaved changes */
		char _profileName[49] = { 0 };

		int64_t _fpsStartTicks = 0;
		int32_t _fpsFrames = 0;
		float _fps = 0.0f;
		float _frameMs = 0.0f;
		FpsHistory _fpsHistory;
		float _fpsWindowSize[2] = { 0.0f, 0.0f };
		float _fpsDragOffset[2] = { 0.0f, 0.0f };
		bool _fpsDragging = false;
		bool _fpsDragged = false;

		std::string _toast;
		int64_t _toastUntilTicks = 0;
	};
}
