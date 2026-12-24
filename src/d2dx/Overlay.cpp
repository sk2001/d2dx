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
#include "Version.h"

#include <algorithm>
#include <cctype>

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

	_savedText = BuildCfgText();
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

	ShowToast(options.GetFlag(OptionsFlag::NoClipCursor) ? "Souris libérée" : "Souris verrouillée dans la fenêtre");
}

void Overlay::ResetToDefaults()
{
	Options& options = _d2dxContext->GetMutableOptions();
	options = Options();

	_mode = 2; /* the default is fullscreen */
	SyncUiStateFromOptions();

	_renderContext->RefreshCursorClip();
	_renderContext->RequestWindowUpdate(_mode);
}

bool Overlay::ExportDiagnostic()
{
	std::string text = "Game version: " + std::to_string((int32_t)_d2dxContext->GetGameVersion()) + "\r\n";
	text += _renderContext->GetDiagnosticText();
	text += "\r\n[cfg]\r\n";
	text += BuildCfgText();

	return WriteTextFile("d2dx-diagnostic.txt", text);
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
		RefreshPresets();
		_status[0] = 0;
	}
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

	for (int32_t i = 0; i < (int32_t)HotkeyAction::Count; ++i)
	{
		strcpy_s(_hotkeyText[i], options.GetHotkeyText((HotkeyAction)i).c_str());
	}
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
	SaveCfg();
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
	const bool showFps = _d2dxContext->GetOptions().GetFlag(OptionsFlag::ShowFps);

	LARGE_INTEGER now, frequency;
	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&frequency);

	const bool showToast = _toastUntilTicks > now.QuadPart;

	if (!_visible && !showFps && !showToast)
	{
		_fpsStartTicks = 0;
		return;
	}

	/* Frames per second, averaged over about half a second. */
	if (_fpsStartTicks == 0)
	{
		_fpsStartTicks = now.QuadPart;
		_fpsFrames = 0;
	}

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
		char text[320];
		sprintf_s(text, "Capture enregistrée : %s", path);
		ShowToast(text);
	}
	else
	{
		ShowToast("Échec de la capture d'écran.");
	}
}

_Use_decl_annotations_
void Overlay::ShowToast(
	const char* text)
{
	strcpy_s(_toast, text);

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
	const float uiScale = GetUiScale();
	ImGui::GetStyle().FontScaleMain = uiScale;

	ImGui::SetNextWindowPos(ImVec2(8.0f * uiScale, io.DisplaySize.y - 8.0f * uiScale), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
	ImGui::SetNextWindowBgAlpha(0.6f);

	if (ImGui::Begin("##d2dxtoast", nullptr,
		ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs))
	{
		ImGui::TextUnformatted(_toast);
	}

	ImGui::End();
}

void Overlay::DrawFps()
{
	ImGuiIO& io = ImGui::GetIO();
	const float uiScale = GetUiScale();
	ImGui::GetStyle().FontScaleMain = uiScale;

	ImGui::SetNextWindowPos(ImVec2(8.0f * uiScale, 8.0f * uiScale));
	ImGui::SetNextWindowBgAlpha(0.45f);

	if (ImGui::Begin("##d2dxfps", nullptr,
		ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs))
	{
		ImGui::Text("%.0f FPS (%.1f ms)", _fps, _frameMs);
	}

	ImGui::End();
}

void Overlay::DrawUi()
{
	Options& options = _d2dxContext->GetMutableOptions();
	ImGuiIO& io = ImGui::GetIO();

	const float uiScale = GetUiScale();
	ImGui::GetStyle().FontScaleMain = uiScale;

	ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(520.0f * uiScale, 0.0f), ImGuiCond_FirstUseEver);

	bool open = true;
	if (!ImGui::Begin("D2DX - Réglages###d2dxmenu", &open))
	{
		ImGui::End();
		if (!open)
		{
			Toggle();
		}
		return;
	}

	ImGui::TextDisabled("Fermer : %s ou Échap", options.GetHotkeyText(HotkeyAction::Menu).c_str());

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
		flag("Toujours au premier plan", OptionsFlag::AlwaysOnTop, false, false, &windowChanged);
		flag("Mémoriser la position après déplacement", OptionsFlag::RememberPosition, false, false, nullptr);

		if (ImGui::Checkbox("Position centrée", &_positionCentered) ||
			(!_positionCentered && ImGui::InputInt2("Position (x, y)", _position)))
		{
			options.SetWindowPosition(_positionCentered ? Offset{ -1, -1 } : Offset{ _position[0], _position[1] });
			windowChanged = true;
		}

		int32_t monitor = options.GetMonitor();
		if (ImGui::InputInt("Moniteur (0 = principal)", &monitor))
		{
			options.SetMonitor(monitor);
			windowChanged = true;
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

		int32_t fpsLimit = options.GetFpsLimit();
		if (ImGui::SliderInt("Limite de FPS", &fpsLimit, 0, 360, fpsLimit == 0 ? "Illimité" : "%d"))
		{
			options.SetFpsLimit(fpsLimit);
		}

		int32_t backgroundFpsLimit = options.GetBackgroundFpsLimit();
		if (ImGui::SliderInt("Limite de FPS en arrière-plan", &backgroundFpsLimit, 0, 120, backgroundFpsLimit == 0 ? "Désactivée" : "%d"))
		{
			options.SetBackgroundFpsLimit(backgroundFpsLimit);
		}

		const char* scalings[] = { "Automatique", "Entière (bandes noires)", "Proportionnelle", "Étirée (déforme l'image)" };
		int32_t scaling = (int32_t)options.GetScaling();
		if (ImGui::Combo("Mise à l'échelle", &scaling, scalings, IM_ARRAYSIZE(scalings)))
		{
			options.SetScaling((ScalingMode)scaling);
			windowChanged = true;
		}

		int32_t scanlines = options.GetScanlines();
		if (ImGui::SliderInt("Scanlines (%)", &scanlines, 0, 100))
		{
			options.SetScanlines(scanlines);
		}

		int32_t brightness = options.GetBrightness();
		if (ImGui::SliderInt("Luminosité (%)", &brightness, -50, 50))
		{
			options.SetBrightness(brightness);
		}

		int32_t contrast = options.GetContrast();
		if (ImGui::SliderInt("Contraste (%)", &contrast, 50, 150))
		{
			options.SetContrast(contrast);
		}

		if (ImGui::SmallButton("Réinitialiser luminosité et contraste"))
		{
			options.SetBrightness(0);
			options.SetContrast(100);
		}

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
		int32_t uiScale = options.GetUiScale();
		if (ImGui::SliderInt("Taille du menu (%)", &uiScale, 0, 300, uiScale == 0 ? "Auto" : "%d"))
		{
			options.SetUiScale(uiScale);
		}

		bool clipChanged = false;
		flag("Garder la souris dans la fenêtre", OptionsFlag::NoClipCursor, true, false, &clipChanged);
		if (clipChanged)
		{
			_renderContext->RefreshCursorClip();
		}

		flag("Anti-crénelage", OptionsFlag::NoAntiAliasing, true, false, nullptr);
		flag("Changer le titre de la fenêtre", OptionsFlag::NoTitleChange, true, false, &windowChanged);
		flag("Synchronisation verticale (VSync)", OptionsFlag::NoVSync, true, false, nullptr);
		flag("Afficher les FPS", OptionsFlag::ShowFps, false, false, nullptr);
		flag("Correctif FPS", OptionsFlag::NoFpsFix, true, true, nullptr);
		flag("Mod de résolution intégré", OptionsFlag::NoResMod, true, true, nullptr);
		flag("Résolutions larges", OptionsFlag::NoWide, true, true, nullptr);
		flag("Logo D2DX", OptionsFlag::NoLogo, true, true, nullptr);
		flag("Prédiction de mouvement (FPS élevés)", OptionsFlag::NoMotionPrediction, true, true, nullptr);
		flag("Bloquer le mode de compatibilité Windows XP", OptionsFlag::NoCompatModeFix, true, true, nullptr);
	}

	bool restartNeeded =
		options.GetFlag(OptionsFlag::AllowOversize) != _initial.GetFlag(OptionsFlag::AllowOversize) ||
		options.GetFlag(OptionsFlag::NoFpsFix) != _initial.GetFlag(OptionsFlag::NoFpsFix) ||
		options.GetFlag(OptionsFlag::NoResMod) != _initial.GetFlag(OptionsFlag::NoResMod) ||
		options.GetFlag(OptionsFlag::NoWide) != _initial.GetFlag(OptionsFlag::NoWide) ||
		options.GetFlag(OptionsFlag::NoLogo) != _initial.GetFlag(OptionsFlag::NoLogo) ||
		options.GetFlag(OptionsFlag::NoMotionPrediction) != _initial.GetFlag(OptionsFlag::NoMotionPrediction) ||
		options.GetFlag(OptionsFlag::NoCompatModeFix) != _initial.GetFlag(OptionsFlag::NoCompatModeFix) ||
		options.GetUserSpecifiedGameSize().width != _initial.GetUserSpecifiedGameSize().width ||
		options.GetUserSpecifiedGameSize().height != _initial.GetUserSpecifiedGameSize().height;

	if (ImGui::CollapsingHeader("Raccourcis clavier"))
	{
		const char* labels[] = { "Ouvrir le menu", "Capture d'écran", "Verrouiller / libérer la souris" };

		for (int32_t i = 0; i < (int32_t)HotkeyAction::Count; ++i)
		{
			if (ImGui::InputText(labels[i], _hotkeyText[i], IM_ARRAYSIZE(_hotkeyText[i]), ImGuiInputTextFlags_EnterReturnsTrue))
			{
				if (options.SetHotkey((HotkeyAction)i, _hotkeyText[i]))
				{
					strcpy_s(_hotkeyText[i], options.GetHotkeyText((HotkeyAction)i).c_str());
					strcpy_s(_status, "Raccourci modifié.");
				}
				else
				{
					strcpy_s(_hotkeyText[i], options.GetHotkeyText((HotkeyAction)i).c_str());
					strcpy_s(_status, "Raccourci invalide (exemple : ctrl+f1).");
				}
			}
		}

		ImGui::TextDisabled("Modificateurs ctrl, alt, shift + une touche (f1-f24, a-z, 0-9, insert, home...). Entrée pour valider.");
	}

	DrawPresets();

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

	if (ImGui::Button("Valeurs par défaut"))
	{
		ResetToDefaults();
		strcpy_s(_status, "Valeurs par défaut rétablies (non sauvegardées).");
	}

	ImGui::SameLine();

	if (ImGui::Button("Diagnostic"))
	{
		strcpy_s(_status, ExportDiagnostic() ? "Diagnostic écrit dans d2dx-diagnostic.txt." : "Échec de l'écriture du diagnostic.");
	}

	ImGui::SameLine();

	if (ImGui::Button("Fermer"))
	{
		open = false;
	}

	if (BuildCfgText() != _savedText)
	{
		ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "Modifications non sauvegardées");
	}

	ImGui::TextDisabled("D2DX %s", D2DX_VERSION_STR);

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

std::string Overlay::BuildCfgText() const
{
	const Options& options = _d2dxContext->GetOptions();

	const int32_t mode = _renderContext->GetWindowMode();
	const bool windowed = mode != 2;
	const bool borderless = mode == 1 ? true : (mode == 0 ? false : options.GetFlag(OptionsFlag::Borderless));
	const Offset position = options.GetWindowPosition();
	const Size gameSize = options.GetUserSpecifiedGameSize();

	char text[4096];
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
		"alwaysontop=%s\r\n"
		"rememberposition=%s\r\n"
		"\r\n"
		"[game]\r\n"
		"size=[%d,%d]\r\n"
		"filtering=%d\r\n"
		"oversize=%s\r\n"
		"fpslimit=%d\r\n"
		"backgroundfpslimit=%d\r\n"
		"scaling=%d\r\n"
		"scanlines=%d\r\n"
		"brightness=%d\r\n"
		"contrast=%d\r\n"
		"\r\n"
		"[keys]\r\n"
		"menu=\"%s\"\r\n"
		"screenshot=\"%s\"\r\n"
		"mouselock=\"%s\"\r\n"
		"\r\n"
		"[overlay]\r\n"
		"uiscale=%d\r\n"
		"showfps=%s\r\n"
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
		Bool(options.GetFlag(OptionsFlag::AlwaysOnTop)),
		Bool(options.GetFlag(OptionsFlag::RememberPosition)),
		gameSize.width, gameSize.height,
		(int32_t)options.GetFiltering(),
		Bool(options.GetFlag(OptionsFlag::AllowOversize)),
		options.GetFpsLimit(),
		options.GetBackgroundFpsLimit(),
		(int32_t)options.GetScaling(),
		options.GetScanlines(),
		options.GetBrightness(),
		options.GetContrast(),
		options.GetHotkeyText(HotkeyAction::Menu).c_str(),
		options.GetHotkeyText(HotkeyAction::Screenshot).c_str(),
		options.GetHotkeyText(HotkeyAction::MouseLock).c_str(),
		options.GetUiScale(),
		Bool(options.GetFlag(OptionsFlag::ShowFps)),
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

	return text;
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

bool Overlay::SaveCfg()
{
	CopyFileA("d2dx.cfg", "d2dx.cfg.bak", FALSE);

	const std::string text = BuildCfgText();
	if (!WriteTextFile("d2dx.cfg", text))
	{
		return false;
	}

	_savedText = text;
	return true;
}

static const char* PresetDirectory = "d2dx-presets";

void Overlay::RefreshPresets()
{
	_presets.clear();

	WIN32_FIND_DATAA findData;
	HANDLE handle = FindFirstFileA((std::string(PresetDirectory) + "\\*.cfg").c_str(), &findData);

	if (handle != INVALID_HANDLE_VALUE)
	{
		do
		{
			std::string name = findData.cFileName;
			name.resize(name.size() - 4); /* strip ".cfg" */
			_presets.push_back(name);
		} while (FindNextFileA(handle, &findData));

		FindClose(handle);
	}

	std::sort(_presets.begin(), _presets.end());
	_selectedPreset = _presets.empty() ? -1 : min(_selectedPreset, (int32_t)_presets.size() - 1);
}

_Use_decl_annotations_
bool Overlay::SavePreset(
	const std::string& name)
{
	if (name.empty())
	{
		return false;
	}

	/* Only simple names: letters, digits, space, '-' and '_'. */
	for (char c : name)
	{
		if (!isalnum((unsigned char)c) && c != ' ' && c != '-' && c != '_')
		{
			return false;
		}
	}

	CreateDirectoryA(PresetDirectory, nullptr);
	return WriteTextFile((std::string(PresetDirectory) + "\\" + name + ".cfg").c_str(), BuildCfgText());
}

_Use_decl_annotations_
bool Overlay::LoadPreset(
	const std::string& name)
{
	FILE* file = nullptr;
	if (fopen_s(&file, (std::string(PresetDirectory) + "\\" + name + ".cfg").c_str(), "rb") != 0 || !file)
	{
		return false;
	}

	std::string text;
	char buffer[1024];
	size_t read;
	while ((read = fread(buffer, 1, sizeof(buffer), file)) > 0 && text.size() < 65000)
	{
		text.append(buffer, read);
	}
	fclose(file);

	Options& options = _d2dxContext->GetMutableOptions();
	options.ApplyCfg(text.c_str());

	_mode = !options.GetFlag(OptionsFlag::Windowed) ? 2 : (options.GetFlag(OptionsFlag::Borderless) ? 1 : 0);
	SyncUiStateFromOptions();

	_renderContext->RefreshCursorClip();
	_renderContext->RequestWindowUpdate(_mode);
	return true;
}

void Overlay::DrawPresets()
{
	if (!ImGui::CollapsingHeader("Préréglages"))
	{
		return;
	}

	const char* current = (_selectedPreset >= 0 && _selectedPreset < (int32_t)_presets.size()) ? _presets[_selectedPreset].c_str() : "(aucun)";
	if (ImGui::BeginCombo("Préréglage", current))
	{
		for (int32_t i = 0; i < (int32_t)_presets.size(); ++i)
		{
			if (ImGui::Selectable(_presets[i].c_str(), i == _selectedPreset))
			{
				_selectedPreset = i;
			}
		}
		ImGui::EndCombo();
	}

	const bool hasSelection = _selectedPreset >= 0 && _selectedPreset < (int32_t)_presets.size();

	ImGui::BeginDisabled(!hasSelection);
	if (ImGui::Button("Charger"))
	{
		strcpy_s(_status, LoadPreset(_presets[_selectedPreset]) ? "Préréglage chargé (non sauvegardé dans d2dx.cfg)." : "Échec du chargement du préréglage.");
	}
	ImGui::SameLine();
	if (ImGui::Button("Supprimer"))
	{
		const std::string path = std::string(PresetDirectory) + "\\" + _presets[_selectedPreset] + ".cfg";
		strcpy_s(_status, DeleteFileA(path.c_str()) ? "Préréglage supprimé." : "Échec de la suppression.");
		RefreshPresets();
	}
	ImGui::EndDisabled();

	ImGui::InputText("Nom", _presetName, IM_ARRAYSIZE(_presetName));
	ImGui::SameLine();
	if (ImGui::Button("Enregistrer le préréglage"))
	{
		if (SavePreset(_presetName))
		{
			strcpy_s(_status, "Préréglage enregistré.");
			RefreshPresets();
		}
		else
		{
			strcpy_s(_status, "Nom invalide (lettres, chiffres, espace, - et _ seulement).");
		}
	}
}
