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

	/* A translated title with an identifier that stays the same in every language. */
	std::string Titled(const char* title, const char* id)
	{
		return std::string(title) + "###" + id;
	}

	void RestartMark(Language language)
	{
		ImGui::SameLine();
		ImGui::TextColored(Warning, GetText(language, TextId::RestartMark));
		Help(GetText(language, TextId::RestartMarkHelp));
	}

	/* A checkbox bound to a flag. 'inverted' is for the opt-out flags, so that every box reads positively. */
	bool FlagBox(
		Options& options,
		TextId label,
		OptionsFlag flag,
		bool inverted,
		TextId help,
		bool restart = false)
	{
		bool value = options.GetFlag(flag) != inverted;
		const bool changed = ImGui::Checkbox(GetText(options.GetLanguage(), label), &value);

		if (changed)
		{
			options.SetFlag(flag, value != inverted);
		}

		Help(GetText(options.GetLanguage(), help));

		if (restart)
		{
			RestartMark(options.GetLanguage());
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

	if (ImGui::Begin(Titled(Tr(TextId::MenuTitle), "d2dxmenu").c_str(), &open,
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
	const char* const tabs[] = {
		Tr(TextId::TabDisplay), Tr(TextId::TabImage), Tr(TextId::TabPerformance),
		Tr(TextId::TabCounter), Tr(TextId::TabControls), Tr(TextId::TabAdvanced),
	};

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

	const char* modes[] = { Tr(TextId::ModeFramed), Tr(TextId::ModeBorderless), Tr(TextId::ModeFullscreen) };
	if (ImGui::Combo(Tr(TextId::Mode), &_mode, modes, IM_ARRAYSIZE(modes)))
	{
		_renderContext->RequestWindowUpdate(_mode);
	}
	Help(Tr(TextId::ModeHelp));

	const char* scalings[] = {
		Tr(TextId::Automatic), Tr(TextId::ScalingInteger), Tr(TextId::ScalingProportional), Tr(TextId::ScalingStretched),
	};
	int32_t scaling = (int32_t)options.GetScaling();
	if (ImGui::Combo(Tr(TextId::Scaling), &scaling, scalings, IM_ARRAYSIZE(scalings)))
	{
		options.SetScaling((ScalingMode)scaling);
		windowChanged = true;
	}
	Help(Tr(TextId::ScalingHelp));

	int32_t monitor = options.GetMonitor();
	if (ImGui::InputInt(Tr(TextId::Monitor), &monitor))
	{
		options.SetMonitor(monitor);
		windowChanged = true;
	}
	Help(Tr(TextId::MonitorHelp));

	if (_mode == 2)
	{
		ImGui::TextDisabled(Tr(TextId::WindowedHint));
	}
	else
	{
		ImGui::SeparatorText(Tr(TextId::Window));

		if (_mode == 0)
		{
			int32_t scale = options.GetWindowScale();
			if (ImGui::SliderInt(Tr(TextId::WindowScale), &scale, 1, 3, "x%d"))
			{
				options.SetWindowScale(scale);
				windowChanged = true;
			}
			Help(Tr(TextId::WindowScaleHelp));

			windowChanged |= FlagBox(options, TextId::Frameless, OptionsFlag::Frameless, false, TextId::FramelessHelp);

			FlagBox(options, TextId::RememberPosition, OptionsFlag::RememberPosition, false,
				TextId::RememberPositionHelp);

			bool positionChanged = ImGui::Checkbox(Tr(TextId::CenteredPosition), &_positionCentered);
			if (!_positionCentered)
			{
				positionChanged |= ImGui::InputInt2(Tr(TextId::Position), _position);
			}
			if (positionChanged)
			{
				options.SetWindowPosition(_positionCentered ? Offset{ -1, -1 } : Offset{ _position[0], _position[1] });
				windowChanged = true;
			}
		}

		windowChanged |= FlagBox(options, TextId::AlwaysOnTop, OptionsFlag::AlwaysOnTop, false,
			TextId::AlwaysOnTopHelp);
	}

	ImGui::SeparatorText(Tr(TextId::GameSize));

	bool sizeChanged = ImGui::Checkbox(Tr(TextId::Automatic), &_autoGameSize);
	Help(Tr(TextId::GameSizeAutoHelp));
	RestartMark(options.GetLanguage());
	if (!_autoGameSize)
	{
		sizeChanged |= ImGui::InputInt2(Tr(TextId::WidthHeight), _gameSize);
		FlagBox(options, TextId::Oversize, OptionsFlag::AllowOversize, false,
			TextId::OversizeHelp, true);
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

	const char* filterings[] = { Tr(TextId::FilteringSharp), Tr(TextId::FilteringBilinear), "Catmull-Rom", Tr(TextId::Automatic), "xBR", "FSR 1", "xBRZ", "CRT", "ScaleFX", "Anime4K", "Anime4K L", "ArtCNN", "NNEDI3" };
	int32_t filtering = (int32_t)options.GetFiltering();
	if (ImGui::Combo(Tr(TextId::Filtering), &filtering, filterings, IM_ARRAYSIZE(filterings)))
	{
		options.SetFiltering((FilteringOption)filtering);
	}
	Help(Tr(TextId::FilteringHelp));

	int32_t sharpness = options.GetSharpness();
	if (ImGui::SliderInt(Tr(TextId::Sharpness), &sharpness, 0, 100, "%d %%"))
	{
		options.SetSharpness(sharpness);
	}
	Help(Tr(TextId::SharpnessHelp));

	int32_t brightness = options.GetBrightness();
	if (ImGui::SliderInt(Tr(TextId::Brightness), &brightness, -50, 50, "%d %%"))
	{
		options.SetBrightness(brightness);
	}

	int32_t contrast = options.GetContrast();
	if (ImGui::SliderInt(Tr(TextId::Contrast), &contrast, 50, 150, "%d %%"))
	{
		options.SetContrast(contrast);
	}

	if (options.GetBrightness() != 0 || options.GetContrast() != 100)
	{
		if (ImGui::SmallButton(Tr(TextId::ResetBrightness)))
		{
			options.SetBrightness(0);
			options.SetContrast(100);
		}
	}

	int32_t scanlines = options.GetScanlines();
	if (ImGui::SliderInt(Tr(TextId::Scanlines), &scanlines, 0, 100, scanlines == 0 ? Tr(TextId::ScanlinesOff) : "%d %%"))
	{
		options.SetScanlines(scanlines);
	}
	Help(Tr(TextId::ScanlinesHelp));

	FlagBox(options, TextId::AntiAliasing, OptionsFlag::NoAntiAliasing, true, TextId::AntiAliasingHelp);
	FlagBox(options, TextId::SmoothTextures, OptionsFlag::SmoothTextures, false, TextId::SmoothTexturesHelp, true);
}

void Overlay::DrawPerformanceTab()
{
	Options& options = _d2dxContext->GetMutableOptions();

	const char* limits[] = { Tr(TextId::LimitNone), Tr(TextId::Automatic), Tr(TextId::LimitManual) };
	int32_t limit = options.GetFlag(OptionsFlag::AutoFpsLimit) ? 1 : (options.GetFpsLimit() > 0 ? 2 : 0);
	if (ImGui::Combo(Tr(TextId::FpsLimit), &limit, limits, IM_ARRAYSIZE(limits)))
	{
		options.SetFlag(OptionsFlag::AutoFpsLimit, limit == 1);
		options.SetFpsLimit(limit == 2 ? (options.GetFpsLimit() > 0 ? options.GetFpsLimit() : 60) : 0);
	}
	Help(Tr(TextId::FpsLimitHelp));

	if (limit == 2)
	{
		int32_t fpsLimit = options.GetFpsLimit();
		if (ImGui::SliderInt(Tr(TextId::MaxFps), &fpsLimit, 25, 360, "%d", ImGuiSliderFlags_ClampOnInput))
		{
			options.SetFpsLimit(fpsLimit);
		}
	}
	else if (limit == 1 && options.GetFpsLimit() > 0)
	{
		ImGui::TextDisabled(Tr(TextId::ExtraFpsCap), options.GetFpsLimit());
	}

	FlagBox(options, TextId::VSync, OptionsFlag::NoVSync, true, TextId::VSyncHelp);

	bool limitBackground = options.GetBackgroundFpsLimit() > 0;
	if (ImGui::Checkbox(Tr(TextId::SlowInBackground), &limitBackground))
	{
		options.SetBackgroundFpsLimit(limitBackground ? 30 : 0);
	}
	Help(Tr(TextId::SlowInBackgroundHelp));

	if (limitBackground)
	{
		int32_t backgroundLimit = options.GetBackgroundFpsLimit();
		if (ImGui::SliderInt(Tr(TextId::BackgroundFps), &backgroundLimit, 30, 240, "%d", ImGuiSliderFlags_ClampOnInput))
		{
			options.SetBackgroundFpsLimit(backgroundLimit);
		}
	}

	FlagBox(options, TextId::Smoothness, OptionsFlag::NoMotionPrediction, true,
		TextId::SmoothnessHelp);
}

void Overlay::DrawCounterTab()
{
	Options& options = _d2dxContext->GetMutableOptions();

	FlagBox(options, TextId::ShowFps, OptionsFlag::ShowFps, false,
		TextId::ShowFpsHelp);

	if (options.GetFlag(OptionsFlag::ShowFps))
	{
		FlagBox(options, TextId::FpsGraph, OptionsFlag::FpsGraph, false, TextId::FpsGraphHelp);

		ImGui::TextDisabled(Tr(TextId::FpsDragHint));
		if (ImGui::Button(Tr(TextId::FpsResetPosition)))
		{
			options.SetFpsPosition({ -1, -1 });
			SaveFpsPosition();
		}
	}

	ImGui::SeparatorText(Tr(TextId::Interface));

	/* Applied when the slider is released, so that it does not resize under the mouse. */
	if (!_editingUiScale)
	{
		_uiScaleSetting = options.GetUiScale();
	}
	ImGui::SliderInt(Tr(TextId::MenuSize), &_uiScaleSetting, 0, 300, _uiScaleSetting == 0 ? "Auto" : "%d %%");
	_editingUiScale = ImGui::IsItemActive();
	if (ImGui::IsItemDeactivatedAfterEdit())
	{
		options.SetUiScale(_uiScaleSetting);
	}
	Help(Tr(TextId::MenuSizeHelp));
}

void Overlay::DrawControlsTab()
{
	Options& options = _d2dxContext->GetMutableOptions();
	const char* labels[] = { Tr(TextId::HotkeyMenu), Tr(TextId::HotkeyScreenshot), Tr(TextId::HotkeyMouseLock) };

	for (int32_t i = 0; i < (int32_t)HotkeyAction::Count; ++i)
	{
		const std::string text = _capturingHotkey == i ? std::string(Tr(TextId::PressKey)) : options.GetHotkeyText((HotkeyAction)i);

		ImGui::PushID(i);
		if (ImGui::Button(text.c_str(), ImVec2(ImGui::CalcItemWidth() * 0.8f, 0.0f)))
		{
			_capturingHotkey = _capturingHotkey == i ? -1 : i;
			_status.clear();
		}
		Help(Tr(TextId::HotkeyHelp));
		ImGui::SameLine();
		ImGui::TextUnformatted(labels[i]);
		ImGui::PopID();
	}

	ImGui::SeparatorText(Tr(TextId::Mouse));

	if (FlagBox(options, TextId::ClipCursor, OptionsFlag::NoClipCursor, true, TextId::ClipCursorHelp))
	{
		_renderContext->RefreshCursorClip();
	}
}

void Overlay::DrawAdvancedTab()
{
	Options& options = _d2dxContext->GetMutableOptions();

	ImGui::SeparatorText(Tr(TextId::Fixes));

	FlagBox(options, TextId::FpsFix, OptionsFlag::NoFpsFix, true, TextId::FpsFixHelp, true);
	FlagBox(options, TextId::ResMod, OptionsFlag::NoResMod, true, TextId::ResModHelp, true);
	if (!options.GetFlag(OptionsFlag::NoResMod))
	{
		FlagBox(options, TextId::Widescreen, OptionsFlag::NoWide, true, TextId::WidescreenHelp, true);
		FlagBox(options, TextId::TransparentPanels, OptionsFlag::TransparentPanels, false, TextId::TransparentPanelsHelp, true);
		FlagBox(options, TextId::LoadFarRooms, OptionsFlag::LoadFarRooms, false, TextId::LoadFarRoomsHelp, true);
	}
	FlagBox(options, TextId::CompatModeFix, OptionsFlag::NoCompatModeFix, true,
		TextId::CompatModeFixHelp, true);
	if (FlagBox(options, TextId::TitleChange, OptionsFlag::NoTitleChange, true, TextId::TitleChangeHelp))
	{
		_renderContext->RequestWindowUpdate(-1);
	}

	ImGui::SeparatorText(Tr(TextId::Maintenance));

	FlagBox(options, TextId::HitchLog, OptionsFlag::HitchLog, false, TextId::HitchLogHelp);
	FlagBox(options, TextId::StallLog, OptionsFlag::StallLog, false, TextId::StallLogHelp);

	if (ImGui::Button(Tr(TextId::ExportDiagnostic)))
	{
		_status = ExportDiagnostic() ? Tr(TextId::DiagnosticWritten) : Tr(TextId::DiagnosticFailed);
	}
	Help(Tr(TextId::ExportDiagnosticHelp));

	ImGui::SameLine();

	if (ImGui::Button(Tr(TextId::Defaults)))
	{
		ImGui::OpenPopup("###defaults");
	}

	if (Confirm(Titled(Tr(TextId::DefaultsTitle), "defaults").c_str(), Tr(TextId::DefaultsText)))
	{
		ResetToDefaults();
		_status = Tr(TextId::DefaultsRestored);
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

		if (ImGui::Button(Tr(TextId::Confirm)))
		{
			confirmed = true;
			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine();

		if (ImGui::Button(Tr(TextId::Back)) || _closePopup)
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
		ImGui::TextColored(Warning, Tr(TextId::Unsaved));
	}
	else
	{
		ImGui::TextDisabled(Tr(TextId::Saved));
	}

	if (RestartNeeded())
	{
		ImGui::SameLine();
		ImGui::TextColored(Warning, Tr(TextId::RestartNeeded));
	}

	ImGui::BeginDisabled(!unsaved);

	if (ImGui::Button(Tr(TextId::Save)))
	{
		_status = SaveProfile() ? Tr(TextId::ProfileSaved, _activeProfile) : Tr(TextId::ProfileSaveFailed);
	}

	Help(Tr(TextId::SaveHelp));

	ImGui::SameLine();

	if (ImGui::Button(Tr(TextId::Revert)))
	{
		RevertToSaved();
		_status = Tr(TextId::Reverted);
	}

	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::TextDisabled(Tr(TextId::FooterHint), D2DX_VERSION_STR);
}

bool Overlay::RestartNeeded() const
{
	const Options& options = _d2dxContext->GetOptions();

	const OptionsFlag restartFlags[] =
	{
		OptionsFlag::AllowOversize, OptionsFlag::NoFpsFix, OptionsFlag::NoResMod, OptionsFlag::NoWide,
		OptionsFlag::NoCompatModeFix, OptionsFlag::SmoothTextures,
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
	ImGui::TextColored(Gold, Tr(TextId::Profile));
	ImGui::SameLine();
	ImGui::SetNextItemWidth(180.0f * _themeScale);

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
					_status = SwitchProfile(name) ? Tr(TextId::ProfileLoaded, name) : Tr(TextId::ProfileLoadFailed);
				}
			}
		}
		ImGui::EndCombo();
	}
	Help(Tr(TextId::ProfileHelp));

	ImGui::SameLine();
	if (ImGui::Button(Tr(TextId::ProfileNew)))
	{
		_profileName[0] = 0;
		ImGui::OpenPopup("###newprofile");
	}
	Help(Tr(TextId::ProfileNewHelp));

	ImGui::SameLine();
	const bool isDefault = _activeProfile == ProfileStore::DefaultName;
	ImGui::BeginDisabled(isDefault);
	if (ImGui::Button(Tr(TextId::ProfileDelete)))
	{
		ImGui::OpenPopup("###deleteprofile");
	}
	ImGui::EndDisabled();
	Help(Tr(isDefault ? TextId::ProfileDeleteDefaultHelp : TextId::ProfileDeleteHelp));

	/* Opened here, outside the combo, so that the popup belongs to the menu window. */
	if (confirmSwitch)
	{
		ImGui::OpenPopup("###switchprofile");
	}

	if (Confirm(Titled(Tr(TextId::ProfileSwitchTitle), "switchprofile").c_str(), Tr(TextId::ProfileSwitchText)))
	{
		_status = SwitchProfile(_requestedProfile) ? Tr(TextId::ProfileLoaded, _requestedProfile) : Tr(TextId::ProfileLoadFailed);
	}

	if (!isDefault && Confirm(Titled(Tr(TextId::ProfileDeleteTitle), "deleteprofile").c_str(), Tr(TextId::ProfileDeleteText, _activeProfile).c_str()))
	{
		_status = DeleteActiveProfile() ? Tr(TextId::ProfileDeleted) : Tr(TextId::ProfileDeleteFailed);
	}

	DrawNewProfilePopup();
	DrawLanguageSelector();
	ImGui::Separator();
}

void Overlay::DrawLanguageSelector()
{
	Options& options = _d2dxContext->GetMutableOptions();
	const Language current = options.GetLanguage();
	const float width = 100.0f * _themeScale;

	ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - width);
	ImGui::SetNextItemWidth(width);

	if (ImGui::BeginCombo("##language", GetLanguageName(current)))
	{
		for (int32_t i = 0; i < (int32_t)Language::Count; ++i)
		{
			const Language language = (Language)i;
			if (ImGui::Selectable(GetLanguageName(language), language == current))
			{
				options.SetLanguage(language);
				_status.clear();
			}
		}
		ImGui::EndCombo();
	}
	Help(Tr(TextId::LanguageHelp));
}

void Overlay::DrawNewProfilePopup()
{
	if (!ImGui::BeginPopupModal(Titled(Tr(TextId::ProfileNewTitle), "newprofile").c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
	{
		return;
	}

	_popupOpen = true;
	ImGui::TextUnformatted(Tr(TextId::ProfileNewText));

	if (ImGui::IsWindowAppearing())
	{
		ImGui::SetKeyboardFocusHere();
	}
	const bool entered = ImGui::InputText(Tr(TextId::ProfileName), _profileName, IM_ARRAYSIZE(_profileName), ImGuiInputTextFlags_EnterReturnsTrue);

	const bool valid = ProfileStore::IsValidName(_profileName);
	const bool taken = valid && _profiles.Exists(_profileName);

	if (taken)
	{
		ImGui::TextColored(Warning, Tr(TextId::ProfileNameTaken));
	}
	else
	{
		ImGui::TextDisabled(Tr(TextId::ProfileNameRules));
	}

	ImGui::BeginDisabled(!valid || taken);
	const bool create = ImGui::Button(Tr(TextId::Create)) || (entered && valid && !taken);
	ImGui::EndDisabled();

	if (create)
	{
		const std::string name = _profileName;
		_status = CreateProfile(name) ? Tr(TextId::ProfileCreated, name) : Tr(TextId::ProfileCreateFailed);
		ImGui::CloseCurrentPopup();
	}

	ImGui::SameLine();
	if (ImGui::Button(Tr(TextId::Back)) || _closePopup)
	{
		ImGui::CloseCurrentPopup();
	}

	ImGui::EndPopup();
}
