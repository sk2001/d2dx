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
#include "pch.h"
#include "Overlay.h"
#include "Utils.h"
#include "ID2DXContext.h"
#include "IRenderContext.h"
#include "Version.h"

#include <algorithm>

#include "../../thirdparty/imgui/imgui.h"
#include "../../thirdparty/imgui/backends/imgui_impl_win32.h"
#include "../../thirdparty/imgui/backends/imgui_impl_dx11.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

using namespace d2dx;

_Use_decl_annotations_
Overlay::Overlay(
	HWND hWnd,
	ID3D11Device* device,
	ID3D11DeviceContext* deviceContext,
	ID2DXContext* d2dxContext,
	IRenderContext* renderContext) :
	_hWnd{ hWnd },
	_d2dxContext{ d2dxContext },
	_renderContext{ renderContext },
	_initial{ d2dxContext->GetOptions() }
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.LogFilename = nullptr;
	io.MouseDrawCursor = true;

	io.Fonts->AddFontDefaultVector();

	ImGui_ImplWin32_Init(hWnd);
	ImGui_ImplDX11_Init(device, deviceContext);

	_activeProfile = _profiles.GetActive();
	_savedText = BuildCfgText();
}

Overlay::~Overlay() noexcept
{
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
}

_Use_decl_annotations_
const char* Overlay::Tr(
	TextId id) const
{
	return GetText(_d2dxContext->GetOptions().GetLanguage(), id);
}

_Use_decl_annotations_
std::string Overlay::Tr(
	TextId id,
	const std::string& argument) const
{
	return FormatText(_d2dxContext->GetOptions().GetLanguage(), id, argument);
}

_Use_decl_annotations_
bool Overlay::MatchesHotkey(
	HotkeyAction action,
	WPARAM wParam) const
{
	const Hotkey hotkey = _d2dxContext->GetOptions().GetHotkey(action);

	return
		(int32_t)wParam == hotkey.vk &&
		((GetKeyState(VK_CONTROL) & 0x8000) != 0) == hotkey.ctrl &&
		((GetKeyState(VK_MENU) & 0x8000) != 0) == hotkey.alt &&
		((GetKeyState(VK_SHIFT) & 0x8000) != 0) == hotkey.shift;
}

void Overlay::ToggleMouseLock()
{
	Options& options = _d2dxContext->GetMutableOptions();
	options.SetFlag(OptionsFlag::NoClipCursor, !options.GetFlag(OptionsFlag::NoClipCursor));
	_renderContext->RefreshCursorClip();

	ShowToast(options.GetFlag(OptionsFlag::NoClipCursor) ? Tr(TextId::MouseReleased) : Tr(TextId::MouseLocked));
}

_Use_decl_annotations_
void Overlay::CaptureHotkey(
	WPARAM wParam)
{
	if (wParam == VK_ESCAPE)
	{
		_capturingHotkey = -1;
		return;
	}

	Hotkey hotkey;
	hotkey.vk = (int32_t)wParam;
	hotkey.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
	hotkey.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
	hotkey.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

	switch (_d2dxContext->GetMutableOptions().AssignHotkey((HotkeyAction)_capturingHotkey, hotkey))
	{
	case HotkeyResult::Ok:
		_status = Tr(TextId::HotkeyChanged);
		_capturingHotkey = -1;
		break;
	case HotkeyResult::Unsupported:
		_status = Tr(TextId::HotkeyUnsupported);
		break;
	case HotkeyResult::NeedsModifier:
		_status = Tr(TextId::HotkeyNeedsModifier);
		break;
	case HotkeyResult::Conflict:
		_status = Tr(TextId::HotkeyConflict);
		break;
	}
}

void Overlay::ResetToDefaults()
{
	Options& options = _d2dxContext->GetMutableOptions();
	const Language language = options.GetLanguage();
	options = Options();
	options.SetLanguage(language);

	_mode = 2; /* the default is fullscreen */
	SyncUiStateFromOptions();

	_renderContext->RefreshCursorClip();
	_renderContext->RequestWindowUpdate(_mode);
}

bool Overlay::ExportDiagnostic()
{
	std::string text = "Game version: " + std::to_string((int32_t)_d2dxContext->GetGameVersion()) + "\r\n";
	text += "Profile: " + _activeProfile + "\r\n";
	text += _renderContext->GetDiagnosticText();
	text += "\r\n[cfg]\r\n";
	text += BuildCfgText();

	CreateDirectoryA(D2DX_LOG_DIRECTORY, nullptr);
	return WriteTextFile(D2DX_LOG_PATH("d2dx-diagnostic.txt"), text);
}

float Overlay::GetUiScale() const
{
	const int32_t percent = _d2dxContext->GetOptions().GetUiScale();

	if (percent > 0)
	{
		return percent / 100.0f;
	}

	return max(1.0f, floorf(ImGui::GetIO().DisplaySize.y / 540.0f * 2.0f) / 2.0f);
}

void Overlay::Toggle()
{
	_visible = !_visible;

	if (_visible)
	{
		_mode = _renderContext->GetWindowMode();
		SyncUiStateFromOptions();
		RefreshProfiles();
		_status.clear();
	}

	_capturingHotkey = -1;
	_editingUiScale = false;
	_popupOpen = false;
	_closePopup = true;
}

void Overlay::SyncUiStateFromOptions()
{
	const Options& options = _d2dxContext->GetOptions();

	_positionCentered = options.GetWindowPosition().x < 0 || options.GetWindowPosition().y < 0;
	_position[0] = max(0, options.GetWindowPosition().x);
	_position[1] = max(0, options.GetWindowPosition().y);

	const Size gameSize = options.GetUserSpecifiedGameSize();
	_autoGameSize = gameSize.width <= 0 || gameSize.height <= 0;
	_gameSize[0] = _autoGameSize ? 960 : gameSize.width;
	_gameSize[1] = _autoGameSize ? 540 : gameSize.height;
}

_Use_decl_annotations_
void Overlay::OnWindowMoved(
	int32_t x,
	int32_t y)
{
	Options& options = _d2dxContext->GetMutableOptions();

	if (!options.GetFlag(OptionsFlag::RememberPosition))
	{
		return;
	}

	options.SetWindowPosition({ x, y });
	_positionCentered = false;
	_position[0] = max(0, x);
	_position[1] = max(0, y);
	PersistSetting([x, y](Options& saved) { saved.SetWindowPosition({ x, y }); });
}

_Use_decl_annotations_
bool Overlay::HandleMessage(
	HWND hWnd,
	UINT uMsg,
	WPARAM wParam,
	LPARAM lParam,
	LRESULT* result)
{
	*result = 0;

	/* While the menu waits for a new hotkey, the next key is that hotkey. Print Screen only sends a key up. */
	if (_visible && _capturingHotkey >= 0 &&
		(uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN || (uMsg == WM_KEYUP && wParam == VK_SNAPSHOT)) &&
		wParam != VK_CONTROL && wParam != VK_SHIFT && wParam != VK_MENU && wParam != VK_LWIN && wParam != VK_RWIN)
	{
		CaptureHotkey(wParam);
		return true;
	}

	if ((uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN) &&
		!(_visible && ImGui::GetIO().WantTextInput))
	{
		const bool repeat = (lParam & (1 << 30)) != 0;

		if (MatchesHotkey(HotkeyAction::Screenshot, wParam))
		{
			if (!repeat)
			{
				_renderContext->RequestScreenshot();
			}

			return true;
		}

		if (MatchesHotkey(HotkeyAction::Menu, wParam))
		{
			if (!repeat)
			{
				Toggle();
			}

			return true;
		}

		if (MatchesHotkey(HotkeyAction::MouseLock, wParam))
		{
			if (!repeat)
			{
				ToggleMouseLock();
			}

			return true;
		}
	}

	if (!_visible)
	{
		return false;
	}

	if (uMsg == WM_KEYDOWN && wParam == VK_ESCAPE)
	{
		if (_popupOpen)
		{
			_closePopup = true;
		}
		else
		{
			Toggle();
		}
		return true;
	}

	*result = ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam);

	const bool isMouse = uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST;
	const bool isKeyboard =
		uMsg == WM_KEYDOWN || uMsg == WM_KEYUP ||
		uMsg == WM_SYSKEYDOWN || uMsg == WM_SYSKEYUP ||
		uMsg == WM_CHAR || uMsg == WM_SYSCHAR;

	if (isMouse || isKeyboard)
	{
		*result = 0;
		return true;
	}

	return false;
}

void Overlay::Render()
{
	const bool showFps = _d2dxContext->GetOptions().GetFlag(OptionsFlag::ShowFps);

	LARGE_INTEGER now, frequency;
	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&frequency);

	const bool showToast = _toastUntilTicks > now.QuadPart;

	if (!_visible && !showFps && !showToast)
	{
		_fpsStartTicks = 0;
		_fpsHistory.Reset();
		return;
	}

	/* Frames per second, averaged over about half a second. */
	if (_fpsStartTicks == 0)
	{
		_fpsStartTicks = now.QuadPart;
		_fpsFrames = 0;
	}

	_fpsHistory.AddFrame(now.QuadPart, frequency.QuadPart);

	++_fpsFrames;
	const double elapsed = (double)(now.QuadPart - _fpsStartTicks) / (double)frequency.QuadPart;
	if (elapsed >= 0.5)
	{
		_fps = (float)(_fpsFrames / elapsed);
		_frameMs = (float)(1000.0 * elapsed / _fpsFrames);
		_fpsStartTicks = now.QuadPart;
		_fpsFrames = 0;
	}

	ImGuiIO& io = ImGui::GetIO();
	io.MouseDrawCursor = _visible;
	if (_visible)
	{
		io.ConfigFlags &= ~(ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange);
	}
	else
	{
		io.ConfigFlags |= ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange;
	}

	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ApplyTheme(GetUiScale()); /* needs the display size, and must come before the frame starts */
	ImGui::NewFrame();

	if (showFps)
	{
		DrawFps();
	}

	if (showToast)
	{
		DrawToast(now.QuadPart);
	}

	if (_visible)
	{
		DrawUi();
	}

	ImGui::Render();
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

_Use_decl_annotations_
void Overlay::NotifyScreenshot(
	const char* path)
{
	if (path)
	{
		ShowToast(Tr(TextId::ScreenshotSaved, path).c_str());
	}
	else
	{
		ShowToast(Tr(TextId::ScreenshotFailed));
	}
}

_Use_decl_annotations_
void Overlay::ShowToast(
	const char* text)
{
	_toast = text;

	LARGE_INTEGER now, frequency;
	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&frequency);
	_toastUntilTicks = now.QuadPart + 3 * frequency.QuadPart;
}

_Use_decl_annotations_
void Overlay::DrawToast(
	int64_t nowTicks)
{
	ImGuiIO& io = ImGui::GetIO();
	const float uiScale = _themeScale;

	ImGui::SetNextWindowPos(ImVec2(8.0f * uiScale, io.DisplaySize.y - 8.0f * uiScale), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
	ImGui::SetNextWindowBgAlpha(0.6f);

	if (ImGui::Begin("##d2dxtoast", nullptr,
		ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs))
	{
		ImGui::TextUnformatted(_toast.c_str());
	}

	ImGui::End();
}

void Overlay::DrawFps()
{
	const float uiScale = _themeScale;

	ImGuiIO& io = ImGui::GetIO();
	const Offset saved = _d2dxContext->GetOptions().GetFpsPosition();

	/* The room the counter can move in. Its size is the one of the previous frame. */
	const float freeWidth = max(0.0f, io.DisplaySize.x - _fpsWindowSize[0]);
	const float freeHeight = max(0.0f, io.DisplaySize.y - _fpsWindowSize[1]);

	ImVec2 position(
		saved.x < 0 ? 8.0f * uiScale : freeWidth * saved.x / 1000.0f,
		saved.y < 0 ? 8.0f * uiScale : freeHeight * saved.y / 1000.0f);

	if (_fpsDragging && _visible)
	{
		_fpsDragged = _fpsDragged || ImGui::IsMouseDragging(ImGuiMouseButton_Left);

		if (_fpsDragged)
		{
			position.x = min(freeWidth, max(0.0f, io.MousePos.x - _fpsDragOffset[0]));
			position.y = min(freeHeight, max(0.0f, io.MousePos.y - _fpsDragOffset[1]));

			_d2dxContext->GetMutableOptions().SetFpsPosition({
				freeWidth > 0.0f ? (int32_t)(position.x * 1000.0f / freeWidth + 0.5f) : 0,
				freeHeight > 0.0f ? (int32_t)(position.y * 1000.0f / freeHeight + 0.5f) : 0 });
		}
	}

	/* The drag ends when the button is released or the menu is closed. */
	if (_fpsDragging && (!_visible || !ImGui::IsMouseDown(ImGuiMouseButton_Left)))
	{
		_fpsDragging = false;

		if (_fpsDragged)
		{
			SaveFpsPosition();
		}
	}

	ImGui::SetNextWindowPos(position);
	ImGui::SetNextWindowBgAlpha(0.45f);

	/* The counter only reacts to the mouse while the menu is open. */
	const ImGuiWindowFlags inputFlags = _visible ? ImGuiWindowFlags_None : ImGuiWindowFlags_NoInputs;

	if (ImGui::Begin("##d2dxfps", nullptr,
		ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | inputFlags))
	{
		_fpsWindowSize[0] = ImGui::GetWindowSize().x;
		_fpsWindowSize[1] = ImGui::GetWindowSize().y;

		/* Dragging is handled here because the graph would otherwise keep ImGui from moving the window. */
		if (_visible && ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
		{
			_fpsDragging = true;
			_fpsDragged = false;
			_fpsDragOffset[0] = io.MousePos.x - ImGui::GetWindowPos().x;
			_fpsDragOffset[1] = io.MousePos.y - ImGui::GetWindowPos().y;
		}

		ImGui::Text("%.0f FPS (%.1f ms)", _fps, _frameMs);

		if (_d2dxContext->GetOptions().GetFlag(OptionsFlag::FpsGraph) && _fpsHistory.GetCount() > 0)
		{
			/* The scale starts at 0 so that the height of a drop shows how large it is. */
			const float scaleMax = max(60.0f, _fpsHistory.GetMax() * 1.15f);
			ImGui::PlotLines("##fpsgraph", _fpsHistory.GetSamples(), _fpsHistory.GetCount(), _fpsHistory.GetOffset(),
				nullptr, 0.0f, scaleMax, ImVec2(160.0f * uiScale, 40.0f * uiScale));
			ImGui::Text("min %.0f / max %.0f", _fpsHistory.GetMin(), _fpsHistory.GetMax());
		}
	}

	ImGui::End();
}

std::string Overlay::BuildCfgText() const
{
	return _d2dxContext->GetOptions().ToCfgText(_renderContext->GetWindowMode());
}

_Use_decl_annotations_
bool Overlay::WriteTextFile(
	const char* path,
	const std::string& text) const
{
	FILE* file = nullptr;
	if (fopen_s(&file, path, "wb") != 0 || !file)
	{
		return false;
	}

	const bool ok = fwrite(text.data(), 1, text.size(), file) == text.size();
	fclose(file);
	return ok;
}

void Overlay::SaveFpsPosition()
{
	const Offset position = _d2dxContext->GetOptions().GetFpsPosition();
	PersistSetting([position](Options& saved) { saved.SetFpsPosition(position); });
}

_Use_decl_annotations_
void Overlay::PersistSetting(
	const std::function<void(Options&)>& change)
{
	Options saved;
	saved.ApplyCfg(_savedText.c_str());
	change(saved);

	const std::string text = saved.ToCfgText();

	if (_profiles.Save(_activeProfile, text))
	{
		_savedText = text;
	}
	else
	{
		ShowToast(Tr(TextId::ProfileSaveFailed));
	}
}

bool Overlay::SaveProfile()
{
	const std::string text = BuildCfgText();
	if (!_profiles.Save(_activeProfile, text))
	{
		return false;
	}

	_savedText = text;
	return true;
}

void Overlay::RefreshProfiles()
{
	_profileNames = _profiles.List();
}

_Use_decl_annotations_
bool Overlay::SwitchProfile(
	const std::string& name)
{
	std::string text;
	if (!_profiles.Load(name, text))
	{
		return false;
	}

	/* A setting missing from the profile takes its default, not the value of the previous profile. */
	LoadOptions(text);
	_activeProfile = name;
	_savedText = _d2dxContext->GetOptions().ToCfgText(_mode);
	_profiles.SetActive(name);
	return true;
}

_Use_decl_annotations_
bool Overlay::CreateProfile(
	const std::string& name)
{
	const std::string text = BuildCfgText();
	if (!_profiles.Create(name, text))
	{
		return false;
	}

	_activeProfile = name;
	_savedText = text;
	_profiles.SetActive(name);
	RefreshProfiles();
	return true;
}

bool Overlay::DeleteActiveProfile()
{
	if (!_profiles.Delete(_activeProfile))
	{
		return false;
	}

	RefreshProfiles();
	return SwitchProfile(ProfileStore::DefaultName);
}

void Overlay::RevertToSaved()
{
	LoadOptions(_savedText);
}

_Use_decl_annotations_
void Overlay::LoadOptions(
	const std::string& text)
{
	Options& options = _d2dxContext->GetMutableOptions();
	const bool dumpTextures = options.GetFlag(OptionsFlag::DbgDumpTextures);

	options = Options();
	options.SetFlag(OptionsFlag::DbgDumpTextures, dumpTextures); /* not stored in profiles */
	options.ApplyCfg(text.c_str());

	_mode = !options.GetFlag(OptionsFlag::Windowed) ? 2 : (options.GetFlag(OptionsFlag::Borderless) ? 1 : 0);
	SyncUiStateFromOptions();

	_renderContext->RefreshCursorClip();
	_renderContext->RequestWindowUpdate(_mode);
}
