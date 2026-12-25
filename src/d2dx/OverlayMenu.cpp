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
/* The look and the content of the in-game settings menu. */
#include "pch.h"
#include "Overlay.h"
#include "ID2DXContext.h"
#include "IRenderContext.h"
#include "Version.h"

#include "../../thirdparty/imgui/imgui.h"

using namespace d2dx;

namespace
{
	const ImVec4 Gold(0.86f, 0.70f, 0.40f, 1.0f);
	const ImVec4 Warning(1.0f, 0.62f, 0.25f, 1.0f);

	ImVec4 GoldTint(float alpha)
	{
		return ImVec4(Gold.x, Gold.y, Gold.z, alpha);
	}

	/* Explains the previous widget when the mouse rests on it. */
	void Help(const char* text)
	{
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled) &&
			ImGui::BeginTooltip())
		{
			ImGui::PushTextWrapPos(ImGui::GetFontSize() * 22.0f);
			ImGui::TextUnformatted(text);
			ImGui::PopTextWrapPos();
			ImGui::EndTooltip();
		}
	}

	void RestartMark()
	{
		ImGui::SameLine();
		ImGui::TextColored(Warning, "(redémarrage)");
		Help("Ce réglage s'applique au prochain démarrage du jeu.");
	}

	/* A checkbox bound to a flag. 'inverted' is for the opt-out flags, so that every box reads positively. */
	bool FlagBox(
		Options& options,
		const char* label,
		OptionsFlag flag,
		bool inverted,
		const char* help,
		bool restart = false)
	{
		bool value = options.GetFlag(flag) != inverted;
		const bool changed = ImGui::Checkbox(label, &value);

		if (changed)
		{
			options.SetFlag(flag, value != inverted);
		}

		Help(help);

		if (restart)
		{
			RestartMark();
		}

		return changed;
	}
}

_Use_decl_annotations_
void Overlay::ApplyTheme(
	float uiScale)
{
	if (uiScale == _themeScale)
	{
		return;
	}
	_themeScale = uiScale;

	ImGuiStyle style;
	ImGui::StyleColorsDark(&style);

	style.WindowRounding = 8.0f;
	style.ChildRounding = 6.0f;
	style.FrameRounding = 4.0f;
	style.PopupRounding = 6.0f;
	style.GrabRounding = 4.0f;
	style.ScrollbarRounding = 6.0f;
	style.WindowBorderSize = 1.0f;
	style.WindowPadding = ImVec2(12.0f, 10.0f);
	style.FramePadding = ImVec2(8.0f, 4.0f);
	style.ItemSpacing = ImVec2(8.0f, 8.0f);
	style.ItemInnerSpacing = ImVec2(8.0f, 4.0f);
	style.WindowTitleAlign = ImVec2(0.5f, 0.5f);
	style.FontSizeBase = 15.0f;

	ImVec4* colors = style.Colors;
	colors[ImGuiCol_Text] = ImVec4(0.93f, 0.89f, 0.80f, 1.0f);
	colors[ImGuiCol_TextDisabled] = ImVec4(0.58f, 0.54f, 0.46f, 1.0f);
	colors[ImGuiCol_WindowBg] = ImVec4(0.07f, 0.06f, 0.05f, 0.96f);
	colors[ImGuiCol_PopupBg] = ImVec4(0.10f, 0.08f, 0.06f, 0.98f);
	colors[ImGuiCol_Border] = GoldTint(0.35f);
	colors[ImGuiCol_TitleBg] = ImVec4(0.16f, 0.10f, 0.06f, 1.0f);
	colors[ImGuiCol_TitleBgActive] = ImVec4(0.24f, 0.14f, 0.07f, 1.0f);
	colors[ImGuiCol_FrameBg] = ImVec4(0.18f, 0.15f, 0.11f, 1.0f);
	colors[ImGuiCol_FrameBgHovered] = GoldTint(0.25f);
	colors[ImGuiCol_FrameBgActive] = GoldTint(0.35f);
	colors[ImGuiCol_Button] = ImVec4(0.24f, 0.19f, 0.12f, 1.0f);
	colors[ImGuiCol_ButtonHovered] = GoldTint(0.40f);
	colors[ImGuiCol_ButtonActive] = GoldTint(0.55f);
	colors[ImGuiCol_Header] = GoldTint(0.25f);
	colors[ImGuiCol_HeaderHovered] = GoldTint(0.32f);
	colors[ImGuiCol_HeaderActive] = GoldTint(0.45f);
	colors[ImGuiCol_CheckMark] = Gold;
	colors[ImGuiCol_SliderGrab] = GoldTint(0.75f);
	colors[ImGuiCol_SliderGrabActive] = Gold;
	colors[ImGuiCol_Separator] = GoldTint(0.25f);
	colors[ImGuiCol_PlotLines] = Gold;

	style.ScaleAllSizes(uiScale);
	style.FontScaleMain = uiScale;
	/* ScaleAllSizes truncates the cursor scale, which made the cursor vanish below a menu size of 100 %. */
	style.MouseCursorScale = max(1.0f, uiScale);
	ImGui::GetStyle() = style;
}

void Overlay::DrawUi()
{
	ImGuiIO& io = ImGui::GetIO();
	const float uiScale = _themeScale;

	/* Alt+Enter may have changed the mode while the menu is open. */
	_mode = _renderContext->GetWindowMode();

	const ImVec2 size(
		min(620.0f * uiScale, io.DisplaySize.x * 0.96f),
		min(460.0f * uiScale, io.DisplaySize.y * 0.94f));

	ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(size);

	bool open = true;
	_popupOpen = false;

	if (ImGui::Begin("D2DX - Réglages###d2dxmenu", &open,
		ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
	{
		const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;

		DrawProfileBar();
		DrawNavigation(footerHeight);
		ImGui::SameLine();

		/* One scroll position per tab. */
		ImGui::PushID(_tab);
		if (ImGui::BeginChild("page", ImVec2(0.0f, -footerHeight), ImGuiChildFlags_Borders))
		{
			ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.52f);
			switch (_tab)
			{
			case 0: DrawDisplayTab(); break;
			case 1: DrawImageTab(); break;
			case 2: DrawPerformanceTab(); break;
			case 3: DrawCounterTab(); break;
			case 4: DrawControlsTab(); break;
			default: DrawAdvancedTab(); break;
			}
			ImGui::PopItemWidth();
		}
		ImGui::EndChild();
		ImGui::PopID();

		DrawFooter();
	}

	ImGui::End();
	_closePopup = false;

	if (!open)
	{
		Toggle();
	}
}

_Use_decl_annotations_
void Overlay::DrawNavigation(
	float footerHeight)
{
	const char* const tabs[] = { "Affichage", "Image", "Performances", "Compteur", "Commandes", "Avancé" };

	if (ImGui::BeginChild("navigation", ImVec2(130.0f * _themeScale, -footerHeight)))
	{
		ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.08f, 0.5f));
		for (int32_t i = 0; i < IM_ARRAYSIZE(tabs); ++i)
		{
			if (ImGui::Selectable(tabs[i], _tab == i, ImGuiSelectableFlags_None, ImVec2(0.0f, ImGui::GetFrameHeight() * 1.2f)))
			{
				_tab = i;
				_capturingHotkey = -1;
				_status.clear();
			}
		}
		ImGui::PopStyleVar();
	}
	ImGui::EndChild();
}

void Overlay::DrawDisplayTab()
{
	Options& options = _d2dxContext->GetMutableOptions();
	bool windowChanged = false;

	const char* modes[] = { "Fenêtre avec cadre", "Fenêtre sans bordure", "Plein écran" };
	if (ImGui::Combo("Mode", &_mode, modes, IM_ARRAYSIZE(modes)))
	{
		_renderContext->RequestWindowUpdate(_mode);
	}
	Help("Alt+Entrée change aussi de mode.");

	const char* scalings[] = { "Automatique", "Entière (bandes noires)", "Proportionnelle", "Étirée (déforme l'image)" };
	int32_t scaling = (int32_t)options.GetScaling();
	if (ImGui::Combo("Mise à l'échelle", &scaling, scalings, IM_ARRAYSIZE(scalings)))
	{
		options.SetScaling((ScalingMode)scaling);
		windowChanged = true;
	}
	Help("Manière dont l'image du jeu remplit l'écran ou la fenêtre.");

	int32_t monitor = options.GetMonitor();
	if (ImGui::InputInt("Moniteur", &monitor))
	{
		options.SetMonitor(monitor);
		windowChanged = true;
	}
	Help("0 = écran principal.");

	if (_mode == 2)
	{
		ImGui::TextDisabled("D'autres réglages apparaissent en mode fenêtré.");
	}
	else
	{
		ImGui::SeparatorText("Fenêtre");

		if (_mode == 0)
		{
			int32_t scale = options.GetWindowScale();
			if (ImGui::SliderInt("Échelle", &scale, 1, 3, "x%d"))
			{
				options.SetWindowScale(scale);
				windowChanged = true;
			}
			Help("Agrandit la fenêtre d'un facteur entier.");

			windowChanged |= FlagBox(options, "Sans cadre", OptionsFlag::Frameless, false, "Retire la barre de titre et la bordure.");

			FlagBox(options, "Mémoriser la position", OptionsFlag::RememberPosition, false,
				"La position est enregistrée après un déplacement de la fenêtre.");

			bool positionChanged = ImGui::Checkbox("Position centrée", &_positionCentered);
			if (!_positionCentered)
			{
				positionChanged |= ImGui::InputInt2("Position (x, y)", _position);
			}
			if (positionChanged)
			{
				options.SetWindowPosition(_positionCentered ? Offset{ -1, -1 } : Offset{ _position[0], _position[1] });
				windowChanged = true;
			}
		}

		windowChanged |= FlagBox(options, "Toujours au premier plan", OptionsFlag::AlwaysOnTop, false,
			"La fenêtre reste au-dessus des autres.");
	}

	ImGui::SeparatorText("Taille du jeu");

	bool sizeChanged = ImGui::Checkbox("Automatique", &_autoGameSize);
	Help("D2DX choisit la taille adaptée à votre écran (recommandé).");
	RestartMark();
	if (!_autoGameSize)
	{
		sizeChanged |= ImGui::InputInt2("Largeur, hauteur", _gameSize);
		FlagBox(options, "Autoriser une taille supérieure au bureau", OptionsFlag::AllowOversize, false,
			"Expérimental : l'image est réduite à l'affichage.", true);
	}
	if (sizeChanged)
	{
		options.SetUserSpecifiedGameSize(_autoGameSize ? Size{ -1, -1 } : Size{ _gameSize[0], _gameSize[1] });
	}

	if (windowChanged)
	{
		_renderContext->RequestWindowUpdate(-1);
	}
}

void Overlay::DrawImageTab()
{
	Options& options = _d2dxContext->GetMutableOptions();

	const char* filterings[] = { "Net", "Bilinéaire (flou)", "Catmull-Rom", "Automatique" };
	int32_t filtering = (int32_t)options.GetFiltering();
	if (ImGui::Combo("Filtrage", &filtering, filterings, IM_ARRAYSIZE(filterings)))
	{
		options.SetFiltering((FilteringOption)filtering);
	}
	Help("Automatique : net aux échelles entières, Catmull-Rom sinon.");

	int32_t brightness = options.GetBrightness();
	if (ImGui::SliderInt("Luminosité", &brightness, -50, 50, "%d %%"))
	{
		options.SetBrightness(brightness);
	}

	int32_t contrast = options.GetContrast();
	if (ImGui::SliderInt("Contraste", &contrast, 50, 150, "%d %%"))
	{
		options.SetContrast(contrast);
	}

	if (options.GetBrightness() != 0 || options.GetContrast() != 100)
	{
		if (ImGui::SmallButton("Réinitialiser luminosité et contraste"))
		{
			options.SetBrightness(0);
			options.SetContrast(100);
		}
	}

	int32_t scanlines = options.GetScanlines();
	if (ImGui::SliderInt("Scanlines", &scanlines, 0, 100, scanlines == 0 ? "Désactivées" : "%d %%"))
	{
		options.SetScanlines(scanlines);
	}
	Help("Effet d'écran cathodique, visible à partir d'une échelle x2.");

	FlagBox(options, "Anti-crénelage", OptionsFlag::NoAntiAliasing, true, "Adoucit les contours en escalier.");
}

void Overlay::DrawPerformanceTab()
{
	Options& options = _d2dxContext->GetMutableOptions();

	const char* limits[] = { "Illimitée", "Automatique", "Manuelle" };
	int32_t limit = options.GetFlag(OptionsFlag::AutoFpsLimit) ? 1 : (options.GetFpsLimit() > 0 ? 2 : 0);
	if (ImGui::Combo("Limite de FPS", &limit, limits, IM_ARRAYSIZE(limits)))
	{
		options.SetFlag(OptionsFlag::AutoFpsLimit, limit == 1);
		options.SetFpsLimit(limit == 2 ? (options.GetFpsLimit() > 0 ? options.GetFpsLimit() : 60) : 0);
	}
	Help("Automatique : fréquence de l'écran moins 3, ce qui conserve le rafraîchissement variable (VRR).");

	if (limit == 2)
	{
		int32_t fpsLimit = options.GetFpsLimit();
		if (ImGui::SliderInt("FPS maximum", &fpsLimit, 25, 360, "%d", ImGuiSliderFlags_ClampOnInput))
		{
			options.SetFpsLimit(fpsLimit);
		}
	}
	else if (limit == 1 && options.GetFpsLimit() > 0)
	{
		ImGui::TextDisabled("Plafond supplémentaire de %d FPS (défini dans le profil).", options.GetFpsLimit());
	}

	FlagBox(options, "Synchronisation verticale (VSync)", OptionsFlag::NoVSync, true, "Évite les déchirures de l'image.");

	bool limitBackground = options.GetBackgroundFpsLimit() > 0;
	if (ImGui::Checkbox("Ralentir en arrière-plan", &limitBackground))
	{
		options.SetBackgroundFpsLimit(limitBackground ? 30 : 0);
	}
	Help("Limite l'affichage quand la fenêtre n'est pas active. La logique du jeu n'est pas ralentie.");

	if (limitBackground)
	{
		int32_t backgroundLimit = options.GetBackgroundFpsLimit();
		if (ImGui::SliderInt("FPS en arrière-plan", &backgroundLimit, 30, 240, "%d", ImGuiSliderFlags_ClampOnInput))
		{
			options.SetBackgroundFpsLimit(backgroundLimit);
		}
	}

	FlagBox(options, "Fluidité à FPS élevés", OptionsFlag::NoMotionPrediction, true,
		"Prédiction de mouvement : le jeu s'anime au-delà de 25 images par seconde.", true);
}

void Overlay::DrawCounterTab()
{
	Options& options = _d2dxContext->GetMutableOptions();

	FlagBox(options, "Afficher les FPS", OptionsFlag::ShowFps, false,
		"Tant que ce menu est ouvert, le compteur se déplace à la souris.");

	if (options.GetFlag(OptionsFlag::ShowFps))
	{
		FlagBox(options, "Graphique", OptionsFlag::FpsGraph, false, "Courbe des 10 dernières secondes, avec le minimum et le maximum.");

		ImGui::TextDisabled("Glissez le compteur à la souris pour le déplacer.");
		if (ImGui::Button("Replacer en haut à gauche"))
		{
			options.SetFpsPosition({ -1, -1 });
			SaveFpsPosition();
		}
	}

	ImGui::SeparatorText("Interface");

	/* Applied when the slider is released, so that it does not resize under the mouse. */
	if (!_editingUiScale)
	{
		_uiScaleSetting = options.GetUiScale();
	}
	ImGui::SliderInt("Taille du menu", &_uiScaleSetting, 0, 300, _uiScaleSetting == 0 ? "Auto" : "%d %%");
	_editingUiScale = ImGui::IsItemActive();
	if (ImGui::IsItemDeactivatedAfterEdit())
	{
		options.SetUiScale(_uiScaleSetting);
	}
	Help("Agrandit le menu et le compteur.");
}

void Overlay::DrawControlsTab()
{
	Options& options = _d2dxContext->GetMutableOptions();
	const char* labels[] = { "Ouvrir le menu", "Capture d'écran", "Verrouiller / libérer la souris" };

	for (int32_t i = 0; i < (int32_t)HotkeyAction::Count; ++i)
	{
		const std::string text = _capturingHotkey == i ? std::string("Appuyez sur une touche...") : options.GetHotkeyText((HotkeyAction)i);

		ImGui::PushID(i);
		if (ImGui::Button(text.c_str(), ImVec2(ImGui::CalcItemWidth() * 0.8f, 0.0f)))
		{
			_capturingHotkey = _capturingHotkey == i ? -1 : i;
			_status.clear();
		}
		Help("Cliquez, puis appuyez sur la nouvelle combinaison. Échap pour annuler.");
		ImGui::SameLine();
		ImGui::TextUnformatted(labels[i]);
		ImGui::PopID();
	}

	ImGui::SeparatorText("Souris");

	if (FlagBox(options, "Garder la souris dans la fenêtre", OptionsFlag::NoClipCursor, true, "Empêche le curseur de sortir du jeu."))
	{
		_renderContext->RefreshCursorClip();
	}
}

void Overlay::DrawAdvancedTab()
{
	Options& options = _d2dxContext->GetMutableOptions();

	ImGui::SeparatorText("Correctifs et compatibilité");

	FlagBox(options, "Correctif FPS", OptionsFlag::NoFpsFix, true, "Régularise les images et le curseur. Nécessaire aux FPS élevés.", true);
	FlagBox(options, "Mod de résolution intégré", OptionsFlag::NoResMod, true, "Nécessaire au format large.", true);
	if (!options.GetFlag(OptionsFlag::NoResMod))
	{
		FlagBox(options, "Résolutions larges", OptionsFlag::NoWide, true, "Choisit une résolution au format de l'écran.", true);
	}
	FlagBox(options, "Bloquer la compatibilité Windows XP", OptionsFlag::NoCompatModeFix, true,
		"Ce mode de compatibilité de Windows gêne D2DX.", true);
	if (FlagBox(options, "Changer le titre de la fenêtre", OptionsFlag::NoTitleChange, true, "Indique D2DX dans le titre."))
	{
		_renderContext->RequestWindowUpdate(-1);
	}

	ImGui::SeparatorText("Maintenance");

	if (ImGui::Button("Exporter un diagnostic"))
	{
		_status = ExportDiagnostic() ? "Diagnostic écrit dans d2dx-diagnostic.txt." : "Échec de l'écriture du diagnostic.";
	}
	Help("Fichier à joindre quand vous signalez un problème.");

	ImGui::SameLine();

	if (ImGui::Button("Valeurs par défaut..."))
	{
		ImGui::OpenPopup("Rétablir les valeurs par défaut ?");
	}

	if (Confirm("Rétablir les valeurs par défaut ?", "Tous les réglages affichés seront remplacés.\nLe profil ne change qu'à l'enregistrement."))
	{
		ResetToDefaults();
		_status = "Valeurs par défaut rétablies (non enregistrées).";
	}
}

_Use_decl_annotations_
bool Overlay::Confirm(
	const char* title,
	const char* text)
{
	bool confirmed = false;

	if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
	{
		_popupOpen = true;
		ImGui::TextUnformatted(text);

		if (ImGui::Button("Confirmer"))
		{
			confirmed = true;
			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine();

		if (ImGui::Button("Retour") || _closePopup)
		{
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}

	return confirmed;
}

void Overlay::DrawFooter()
{
	const bool unsaved = BuildCfgText() != _savedText;

	/* A message stays for a few seconds, then the state of the settings shows again. */
	if (_status != _shownStatus)
	{
		_shownStatus = _status;
		_statusUntil = ImGui::GetTime() + 4.0;
	}
	else if (!_status.empty() && ImGui::GetTime() > _statusUntil)
	{
		_status.clear();
	}

	ImGui::Separator();

	if (!_status.empty())
	{
		ImGui::TextUnformatted(_status.c_str());
	}
	else if (unsaved)
	{
		ImGui::TextColored(Warning, "Modifications non enregistrées");
	}
	else
	{
		ImGui::TextDisabled("Réglages enregistrés");
	}

	if (RestartNeeded())
	{
		ImGui::SameLine();
		ImGui::TextColored(Warning, "- redémarrage du jeu nécessaire");
	}

	ImGui::BeginDisabled(!unsaved);

	if (ImGui::Button("Enregistrer"))
	{
		_status = SaveProfile() ? "Profil « " + _activeProfile + " » enregistré." : "Échec de l'enregistrement du profil.";
	}

	Help("Enregistre les réglages dans le profil utilisé.");

	ImGui::SameLine();

	if (ImGui::Button("Annuler les modifications"))
	{
		RevertToSaved();
		_status = "Modifications annulées.";
	}

	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::TextDisabled("Échap : fermer   D2DX %s", D2DX_VERSION_STR);
}

bool Overlay::RestartNeeded() const
{
	const Options& options = _d2dxContext->GetOptions();

	const OptionsFlag restartFlags[] =
	{
		OptionsFlag::AllowOversize, OptionsFlag::NoFpsFix, OptionsFlag::NoResMod, OptionsFlag::NoWide,
		OptionsFlag::NoMotionPrediction, OptionsFlag::NoCompatModeFix,
	};

	for (OptionsFlag flag : restartFlags)
	{
		if (options.GetFlag(flag) != _initial.GetFlag(flag))
		{
			return true;
		}
	}

	return
		options.GetUserSpecifiedGameSize().width != _initial.GetUserSpecifiedGameSize().width ||
		options.GetUserSpecifiedGameSize().height != _initial.GetUserSpecifiedGameSize().height;
}

void Overlay::DrawProfileBar()
{
	const bool unsaved = BuildCfgText() != _savedText;
	bool confirmSwitch = false;

	ImGui::AlignTextToFramePadding();
	ImGui::TextColored(Gold, "Profil");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(220.0f * _themeScale);

	if (ImGui::BeginCombo("##profile", _activeProfile.c_str()))
	{
		for (const std::string& name : _profileNames)
		{
			if (ImGui::Selectable(name.c_str(), name == _activeProfile) && name != _activeProfile)
			{
				_requestedProfile = name;
				confirmSwitch = unsaved;
				if (!unsaved)
				{
					_status = SwitchProfile(name) ? "Profil « " + name + " » chargé." : "Échec du chargement du profil.";
				}
			}
		}
		ImGui::EndCombo();
	}
	Help("Le profil choisi sera aussi chargé au prochain démarrage.");

	ImGui::SameLine();
	if (ImGui::Button("Nouveau..."))
	{
		_profileName[0] = 0;
		ImGui::OpenPopup("Nouveau profil");
	}
	Help("Crée un profil à partir des réglages affichés.");

	ImGui::SameLine();
	const bool isDefault = _activeProfile == ProfileStore::DefaultName;
	ImGui::BeginDisabled(isDefault);
	if (ImGui::Button("Supprimer..."))
	{
		ImGui::OpenPopup("Supprimer le profil ?");
	}
	ImGui::EndDisabled();
	Help(isDefault ? "Le profil Default ne peut pas être supprimé." : "Supprime le profil utilisé.");

	/* Opened here, outside the combo, so that the popup belongs to the menu window. */
	if (confirmSwitch)
	{
		ImGui::OpenPopup("Changer de profil ?");
	}

	if (Confirm("Changer de profil ?", "Les modifications non enregistrées seront perdues."))
	{
		_status = SwitchProfile(_requestedProfile) ? "Profil « " + _requestedProfile + " » chargé." : "Échec du chargement du profil.";
	}

	if (!isDefault && Confirm("Supprimer le profil ?", ("Le profil « " + _activeProfile + " » sera supprimé définitivement.").c_str()))
	{
		_status = DeleteActiveProfile() ? "Profil supprimé, retour au profil Default." : "Échec de la suppression.";
	}

	DrawNewProfilePopup();
	ImGui::Separator();
}

void Overlay::DrawNewProfilePopup()
{
	if (!ImGui::BeginPopupModal("Nouveau profil", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
	{
		return;
	}

	_popupOpen = true;
	ImGui::TextUnformatted("Le nouveau profil reprend les réglages affichés.");

	if (ImGui::IsWindowAppearing())
	{
		ImGui::SetKeyboardFocusHere();
	}
	const bool entered = ImGui::InputText("Nom", _profileName, IM_ARRAYSIZE(_profileName), ImGuiInputTextFlags_EnterReturnsTrue);

	const bool valid = ProfileStore::IsValidName(_profileName);
	const bool taken = valid && _profiles.Exists(_profileName);

	if (taken)
	{
		ImGui::TextColored(Warning, "Ce nom est déjà utilisé.");
	}
	else
	{
		ImGui::TextDisabled("Lettres sans accent, chiffres, espace, - et _.");
	}

	ImGui::BeginDisabled(!valid || taken);
	const bool create = ImGui::Button("Créer") || (entered && valid && !taken);
	ImGui::EndDisabled();

	if (create)
	{
		const std::string name = _profileName;
		_status = CreateProfile(name) ? "Profil « " + name + " » créé." : "Échec de la création du profil.";
		ImGui::CloseCurrentPopup();
	}

	ImGui::SameLine();
	if (ImGui::Button("Retour") || _closePopup)
	{
		ImGui::CloseCurrentPopup();
	}

	ImGui::EndPopup();
}
