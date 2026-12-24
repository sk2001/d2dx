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
#include "ID2DXContext.h"
#include "IRenderContext.h"

#include "../../thirdparty/imgui/imgui.h"
#include "../../thirdparty/imgui/imgui_impl_win32.h"
#include "../../thirdparty/imgui/imgui_impl_dx11.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

using namespace d2dx;

namespace
{
	const char* Bool(bool value)
	{
		return value ? "true" : "false";
	}
}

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

	ImGui::StyleColorsDark();

	ImGui_ImplWin32_Init(hWnd);
	ImGui_ImplDX11_Init(device, deviceContext);
}

Overlay::~Overlay() noexcept
{
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
}

bool Overlay::IsVisible() const
{
	return _visible;
}

void Overlay::Toggle()
{
	_visible = !_visible;

	if (_visible)
	{
		const Options& options = _d2dxContext->GetOptions();

		_mode = _renderContext->GetWindowMode();

		_positionCentered = options.GetWindowPosition().x < 0 || options.GetWindowPosition().y < 0;
		_position[0] = max(0, options.GetWindowPosition().x);
		_position[1] = max(0, options.GetWindowPosition().y);

		const Size gameSize = options.GetUserSpecifiedGameSize();
		_autoGameSize = gameSize.width <= 0 || gameSize.height <= 0;
		_gameSize[0] = _autoGameSize ? 960 : gameSize.width;
		_gameSize[1] = _autoGameSize ? 540 : gameSize.height;

		_status[0] = 0;
	}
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

	if ((uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN) &&
		wParam == VK_F1 &&
		(GetKeyState(VK_CONTROL) & 0x8000))
	{
		if (!(lParam & (1 << 30))) /* ignore auto-repeat */
		{
			Toggle();
		}

		return true;
	}

	if (!_visible)
	{
		return false;
	}

	if (uMsg == WM_KEYDOWN && wParam == VK_ESCAPE)
	{
		Toggle();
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
	if (!_visible)
	{
		return;
	}

	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	DrawUi();

	ImGui::Render();
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

void Overlay::DrawUi()
{
	Options& options = _d2dxContext->GetMutableOptions();
	ImGuiIO& io = ImGui::GetIO();

	const float uiScale = max(1.0f, floorf(io.DisplaySize.y / 540.0f * 2.0f) / 2.0f);
	ImGui::GetStyle().FontScaleMain = uiScale;

	ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(520.0f * uiScale, 0.0f), ImGuiCond_FirstUseEver);

	bool open = true;
	if (!ImGui::Begin("D2DX - Réglages (Ctrl+F1 pour fermer)", &open))
	{
		ImGui::End();
		if (!open)
		{
			Toggle();
		}
		return;
	}

	bool windowChanged = false;
	bool windowModeChanged = false;

	/* A setting marked with '*' can only be applied after restarting the game. */
	auto flag = [&](const char* label, OptionsFlag f, bool inverted, bool restart, bool* changedOut)
	{
		bool value = options.GetFlag(f) != inverted;
		char fullLabel[160];
		sprintf_s(fullLabel, "%s%s", label, restart ? " *" : "");
		if (ImGui::Checkbox(fullLabel, &value))
		{
			options.SetFlag(f, value != inverted);
			if (changedOut)
			{
				*changedOut = true;
			}
		}
	};

	if (ImGui::CollapsingHeader("Fenêtre", ImGuiTreeNodeFlags_DefaultOpen))
	{
		const char* modes[] = { "Fenêtre avec cadre", "Fenêtre sans bordure", "Plein écran" };
		if (ImGui::Combo("Mode (Alt+Entrée)", &_mode, modes, IM_ARRAYSIZE(modes)))
		{
			windowModeChanged = true;
		}

		int32_t scale = options.GetWindowScale();
		if (ImGui::SliderInt("Échelle de la fenêtre", &scale, 1, 3))
		{
			options.SetWindowScale(scale);
			windowChanged = true;
		}

		flag("Sans cadre (fenêtre avec cadre)", OptionsFlag::Frameless, false, false, &windowChanged);

		if (ImGui::Checkbox("Position centrée", &_positionCentered) ||
			(!_positionCentered && ImGui::InputInt2("Position (x, y)", _position)))
		{
			options.SetWindowPosition(_positionCentered ? Offset{ -1, -1 } : Offset{ _position[0], _position[1] });
			windowChanged = true;
		}

		int32_t monitor = options.GetMonitor();
		if (ImGui::InputInt("Moniteur (0 = principal) *", &monitor))
		{
			options.SetMonitor(monitor);
		}
	}

	if (ImGui::CollapsingHeader("Jeu", ImGuiTreeNodeFlags_DefaultOpen))
	{
		if (ImGui::Checkbox("Taille du jeu automatique *", &_autoGameSize) ||
			(!_autoGameSize && ImGui::InputInt2("Taille du jeu (l, h) *", _gameSize)))
		{
			options.SetUserSpecifiedGameSize(_autoGameSize ? Size{ -1, -1 } : Size{ _gameSize[0], _gameSize[1] });
		}

		flag("Taille du jeu au-delà du bureau (expérimental)", OptionsFlag::AllowOversize, false, true, nullptr);

		const char* filterings[] =
		{
			"Haute qualité (net)",
			"Bilinéaire (flou)",
			"Catmull-Rom (meilleure qualité)",
			"Automatique (net aux échelles entières, sinon Catmull-Rom)"
		};
		int32_t filtering = (int32_t)options.GetFiltering();
		if (ImGui::Combo("Filtrage", &filtering, filterings, IM_ARRAYSIZE(filterings)))
		{
			options.SetFiltering((FilteringOption)filtering);
		}
	}

	if (ImGui::CollapsingHeader("Options avancées", ImGuiTreeNodeFlags_DefaultOpen))
	{
		bool clipChanged = false;
		flag("Garder la souris dans la fenêtre", OptionsFlag::NoClipCursor, true, false, &clipChanged);
		if (clipChanged)
		{
			_renderContext->RefreshCursorClip();
		}

		flag("Anti-crénelage", OptionsFlag::NoAntiAliasing, true, false, nullptr);
		flag("Changer le titre de la fenêtre", OptionsFlag::NoTitleChange, true, false, &windowChanged);
		flag("Synchronisation verticale (VSync)", OptionsFlag::NoVSync, true, true, nullptr);
		flag("Correctif FPS", OptionsFlag::NoFpsFix, true, true, nullptr);
		flag("Mod de résolution intégré", OptionsFlag::NoResMod, true, true, nullptr);
		flag("Résolutions larges", OptionsFlag::NoWide, true, true, nullptr);
		flag("Logo D2DX", OptionsFlag::NoLogo, true, true, nullptr);
		flag("Prédiction de mouvement (FPS élevés)", OptionsFlag::NoMotionPrediction, true, true, nullptr);
		flag("Bloquer le mode de compatibilité Windows XP", OptionsFlag::NoCompatModeFix, true, true, nullptr);
	}

	bool restartNeeded =
		options.GetFlag(OptionsFlag::AllowOversize) != _initial.GetFlag(OptionsFlag::AllowOversize) ||
		options.GetFlag(OptionsFlag::NoVSync) != _initial.GetFlag(OptionsFlag::NoVSync) ||
		options.GetFlag(OptionsFlag::NoFpsFix) != _initial.GetFlag(OptionsFlag::NoFpsFix) ||
		options.GetFlag(OptionsFlag::NoResMod) != _initial.GetFlag(OptionsFlag::NoResMod) ||
		options.GetFlag(OptionsFlag::NoWide) != _initial.GetFlag(OptionsFlag::NoWide) ||
		options.GetFlag(OptionsFlag::NoLogo) != _initial.GetFlag(OptionsFlag::NoLogo) ||
		options.GetFlag(OptionsFlag::NoMotionPrediction) != _initial.GetFlag(OptionsFlag::NoMotionPrediction) ||
		options.GetFlag(OptionsFlag::NoCompatModeFix) != _initial.GetFlag(OptionsFlag::NoCompatModeFix) ||
		options.GetMonitor() != _initial.GetMonitor() ||
		options.GetUserSpecifiedGameSize().width != _initial.GetUserSpecifiedGameSize().width ||
		options.GetUserSpecifiedGameSize().height != _initial.GetUserSpecifiedGameSize().height;

	ImGui::Separator();

	if (restartNeeded)
	{
		ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "* Redémarrage du jeu nécessaire pour appliquer les changements.");
	}
	else
	{
		ImGui::TextDisabled("* = s'applique au prochain démarrage du jeu.");
	}

	if (ImGui::Button("Sauvegarder dans d2dx.cfg"))
	{
		if (SaveCfg())
		{
			strcpy_s(_status, "Réglages sauvegardés (ancienne version : d2dx.cfg.bak).");
		}
		else
		{
			strcpy_s(_status, "Échec de la sauvegarde de d2dx.cfg.");
		}
	}

	ImGui::SameLine();

	if (ImGui::Button("Fermer"))
	{
		open = false;
	}

	if (_status[0])
	{
		ImGui::TextWrapped("%s", _status);
	}

	ImGui::End();

	if (windowModeChanged)
	{
		_renderContext->RequestWindowUpdate(_mode);
	}
	else if (windowChanged)
	{
		_renderContext->RequestWindowUpdate(-1);
	}

	if (!open)
	{
		Toggle();
	}
}

bool Overlay::SaveCfg()
{
	const Options& options = _d2dxContext->GetOptions();

	const bool windowed = _mode != 2;
	const bool borderless = _mode == 1 ? true : (_mode == 0 ? false : options.GetFlag(OptionsFlag::Borderless));
	const Offset position = options.GetWindowPosition();
	const Size gameSize = options.GetUserSpecifiedGameSize();

	char text[2048];
	sprintf_s(text,
		"#\r\n"
		"# D2DX configuration, saved from the in-game settings menu (Ctrl+F1).\r\n"
		"#\r\n"
		"\r\n"
		"[window]\r\n"
		"scale=%d\r\n"
		"position=[%d,%d]\r\n"
		"frameless=%s\r\n"
		"windowed=%s\r\n"
		"borderless=%s\r\n"
		"monitor=%d\r\n"
		"\r\n"
		"[game]\r\n"
		"size=[%d,%d]\r\n"
		"filtering=%d\r\n"
		"oversize=%s\r\n"
		"\r\n"
		"[optouts]\r\n"
		"noclipcursor=%s\r\n"
		"nofpsfix=%s\r\n"
		"noresmod=%s\r\n"
		"nowide=%s\r\n"
		"nologo=%s\r\n"
		"novsync=%s\r\n"
		"noaa=%s\r\n"
		"nocompatmodefix=%s\r\n"
		"notitlechange=%s\r\n"
		"nomotionprediction=%s\r\n",
		options.GetWindowScale(),
		position.x, position.y,
		Bool(options.GetFlag(OptionsFlag::Frameless)),
		Bool(windowed),
		Bool(borderless),
		options.GetMonitor(),
		gameSize.width, gameSize.height,
		(int32_t)options.GetFiltering(),
		Bool(options.GetFlag(OptionsFlag::AllowOversize)),
		Bool(options.GetFlag(OptionsFlag::NoClipCursor)),
		Bool(options.GetFlag(OptionsFlag::NoFpsFix)),
		Bool(options.GetFlag(OptionsFlag::NoResMod)),
		Bool(options.GetFlag(OptionsFlag::NoWide)),
		Bool(options.GetFlag(OptionsFlag::NoLogo)),
		Bool(options.GetFlag(OptionsFlag::NoVSync)),
		Bool(options.GetFlag(OptionsFlag::NoAntiAliasing)),
		Bool(options.GetFlag(OptionsFlag::NoCompatModeFix)),
		Bool(options.GetFlag(OptionsFlag::NoTitleChange)),
		Bool(options.GetFlag(OptionsFlag::NoMotionPrediction)));

	CopyFileA("d2dx.cfg", "d2dx.cfg.bak", FALSE);

	FILE* file = nullptr;
	if (fopen_s(&file, "d2dx.cfg", "wb") != 0 || !file)
	{
		return false;
	}

	const size_t length = strlen(text);
	const bool ok = fwrite(text, 1, length, file) == length;
	fclose(file);
	return ok;
}
