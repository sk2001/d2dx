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
/* Every text of the menu and of its notices: identifier, English, French.
   A "{}" stands for a name or a path. printf formats must be the same in both languages.
   This file is UTF-8: compile what expands the texts with /utf-8. */

#define D2DX_TEXTS(X) \
	/* Window, tabs and profiles */ \
	X(MenuTitle, "D2DX - Settings", "D2DX - Réglages") \
	X(TabDisplay, "Display", "Affichage") \
	X(TabImage, "Image", "Image") \
	X(TabPerformance, "Performance", "Performances") \
	X(TabCounter, "Counter", "Compteur") \
	X(TabControls, "Controls", "Commandes") \
	X(TabAdvanced, "Advanced", "Avancé") \
	X(Profile, "Profile", "Profil") \
	X(ProfileHelp, "The chosen profile is also loaded at the next start.", "Le profil choisi sera aussi chargé au prochain démarrage.") \
	X(ProfileNew, "New...", "Nouveau...") \
	X(ProfileNewHelp, "Creates a profile from the settings on screen.", "Crée un profil à partir des réglages affichés.") \
	X(ProfileNewTitle, "New profile", "Nouveau profil") \
	X(ProfileNewText, "The new profile takes the settings on screen.", "Le nouveau profil reprend les réglages affichés.") \
	X(ProfileName, "Name", "Nom") \
	X(ProfileNameTaken, "This name is already used.", "Ce nom est déjà utilisé.") \
	X(ProfileNameRules, "Unaccented letters, digits, space, - and _.", "Lettres sans accent, chiffres, espace, - et _.") \
	X(Create, "Create", "Créer") \
	X(ProfileDelete, "Delete...", "Supprimer...") \
	X(ProfileDeleteHelp, "Deletes the profile in use.", "Supprime le profil utilisé.") \
	X(ProfileDeleteDefaultHelp, "The Default profile cannot be deleted.", "Le profil Default ne peut pas être supprimé.") \
	X(ProfileDeleteTitle, "Delete the profile?", "Supprimer le profil ?") \
	X(ProfileDeleteText, "The profile \"{}\" will be deleted permanently.", "Le profil « {} » sera supprimé définitivement.") \
	X(ProfileSwitchTitle, "Change profile?", "Changer de profil ?") \
	X(ProfileSwitchText, "Unsaved changes will be lost.", "Les modifications non enregistrées seront perdues.") \
	X(ProfileLoaded, "Profile \"{}\" loaded.", "Profil « {} » chargé.") \
	X(ProfileLoadFailed, "Could not load the profile.", "Échec du chargement du profil.") \
	X(ProfileCreated, "Profile \"{}\" created.", "Profil « {} » créé.") \
	X(ProfileCreateFailed, "Could not create the profile.", "Échec de la création du profil.") \
	X(ProfileSaved, "Profile \"{}\" saved.", "Profil « {} » enregistré.") \
	X(ProfileSaveFailed, "Could not save the profile.", "Échec de l'enregistrement du profil.") \
	X(ProfileDeleted, "Profile deleted, back to the Default profile.", "Profil supprimé, retour au profil Default.") \
	X(ProfileDeleteFailed, "Could not delete the profile.", "Échec de la suppression.") \
	X(LanguageHelp, "Language of the menu, saved in the profile.", "Langue du menu, enregistrée dans le profil.") \
	/* Common */ \
	X(Automatic, "Automatic", "Automatique") \
	X(Confirm, "Confirm", "Confirmer") \
	X(Back, "Back", "Retour") \
	X(RestartMark, "(restart)", "(redémarrage)") \
	X(RestartMarkHelp, "This setting applies the next time the game starts.", "Ce réglage s'applique au prochain démarrage du jeu.") \
	/* Display */ \
	X(ModeFramed, "Framed window", "Fenêtre avec cadre") \
	X(ModeBorderless, "Borderless window", "Fenêtre sans bordure") \
	X(ModeFullscreen, "Fullscreen", "Plein écran") \
	X(Mode, "Mode", "Mode") \
	X(ModeHelp, "Alt+Enter also changes the mode.", "Alt+Entrée change aussi de mode.") \
	X(ScalingInteger, "Integer (black borders)", "Entière (bandes noires)") \
	X(ScalingProportional, "Proportional", "Proportionnelle") \
	X(ScalingStretched, "Stretched (distorts the image)", "Étirée (déforme l'image)") \
	X(Scaling, "Scaling", "Mise à l'échelle") \
	X(ScalingHelp, "How the game image fills the screen or the window.", "Manière dont l'image du jeu remplit l'écran ou la fenêtre.") \
	X(Monitor, "Monitor", "Moniteur") \
	X(MonitorHelp, "0 = primary screen.", "0 = écran principal.") \
	X(WindowedHint, "More settings appear in windowed mode.", "D'autres réglages apparaissent en mode fenêtré.") \
	X(Window, "Window", "Fenêtre") \
	X(WindowScale, "Scale", "Échelle") \
	X(WindowScaleHelp, "Enlarges the window by a whole factor.", "Agrandit la fenêtre d'un facteur entier.") \
	X(Frameless, "No frame", "Sans cadre") \
	X(FramelessHelp, "Removes the title bar and the border.", "Retire la barre de titre et la bordure.") \
	X(RememberPosition, "Remember the position", "Mémoriser la position") \
	X(RememberPositionHelp, "The position is saved after the window is moved.", "La position est enregistrée après un déplacement de la fenêtre.") \
	X(CenteredPosition, "Centered position", "Position centrée") \
	X(Position, "Position (x, y)", "Position (x, y)") \
	X(AlwaysOnTop, "Always on top", "Toujours au premier plan") \
	X(AlwaysOnTopHelp, "The window stays above the others.", "La fenêtre reste au-dessus des autres.") \
	X(GameSize, "Game size", "Taille du jeu") \
	X(GameSizeAutoHelp, "D2DX chooses the size that suits your screen (recommended).", "D2DX choisit la taille adaptée à votre écran (recommandé).") \
	X(WidthHeight, "Width, height", "Largeur, hauteur") \
	X(Oversize, "Allow a size larger than the desktop", "Autoriser une taille supérieure au bureau") \
	X(OversizeHelp, "Experimental: the image is scaled down on display.", "Expérimental : l'image est réduite à l'affichage.") \
	/* Image */ \
	X(FilteringSharp, "Sharp", "Net") \
	X(FilteringBilinear, "Bilinear (blurry)", "Bilinéaire (flou)") \
	X(Filtering, "Filtering", "Filtrage") \
	X(FilteringHelp, "Automatic: sharp at integer scales, Catmull-Rom otherwise. xBR, xBRZ, ScaleFX: smooth the jagged edges. Anime4K: neural network made for cartoons. FSR 1: AMD upscaling. CRT: old screen.", "Automatique : net aux échelles entières, Catmull-Rom sinon. xBR, xBRZ, ScaleFX : lissent les contours en escalier. Anime4K : réseau de neurones conçu pour le dessin animé. FSR 1 : mise à l'échelle AMD. CRT : ancien écran.") \
	X(Sharpness, "Sharpness", "Netteté") \
	X(SharpnessHelp, "Sharpens the displayed image. FSR 1 always sharpens, this makes it stronger.", "Renforce la netteté de l'image affichée. FSR 1 en applique toujours, ce réglage l'augmente.") \
	X(Brightness, "Brightness", "Luminosité") \
	X(Contrast, "Contrast", "Contraste") \
	X(ResetBrightness, "Reset brightness and contrast", "Réinitialiser luminosité et contraste") \
	X(Scanlines, "Scanlines", "Scanlines") \
	X(ScanlinesOff, "Off", "Désactivées") \
	X(ScanlinesHelp, "CRT screen effect, visible from a x2 scale.", "Effet d'écran cathodique, visible à partir d'une échelle x2.") \
	X(AntiAliasing, "Anti-aliasing", "Anti-crénelage") \
	X(AntiAliasingHelp, "Smooths jagged edges.", "Adoucit les contours en escalier.") \
	X(SmoothTextures, "Smoothed textures (Scale2x)", "Textures lissées (Scale2x)") \
	X(SmoothTexturesHelp, "Smooths sprites and scenery, not in-game text. Uses more memory and graphics power.", "Lisse les personnages et les décors, pas le texte en jeu. Demande plus de mémoire et de puissance graphique.") \
	/* Performance */ \
	X(LimitNone, "Unlimited", "Illimitée") \
	X(LimitManual, "Manual", "Manuelle") \
	X(FpsLimit, "FPS limit", "Limite de FPS") \
	X(FpsLimitHelp, "Automatic: screen refresh rate minus 3, which keeps variable refresh rate (VRR) working.", "Automatique : fréquence de l'écran moins 3, ce qui conserve le rafraîchissement variable (VRR).") \
	X(MaxFps, "Maximum FPS", "FPS maximum") \
	X(ExtraFpsCap, "Additional cap of %d FPS (set in the profile).", "Plafond supplémentaire de %d FPS (défini dans le profil).") \
	X(VSync, "Vertical sync (VSync)", "Synchronisation verticale (VSync)") \
	X(VSyncHelp, "Prevents image tearing.", "Évite les déchirures de l'image.") \
	X(SlowInBackground, "Slow down in the background", "Ralentir en arrière-plan") \
	X(SlowInBackgroundHelp, "Limits the display when the window is not active. The game logic is not slowed down.", "Limite l'affichage quand la fenêtre n'est pas active. La logique du jeu n'est pas ralentie.") \
	X(BackgroundFps, "Background FPS", "FPS en arrière-plan") \
	X(Smoothness, "Smooth motion at high FPS", "Fluidité à FPS élevés") \
	X(SmoothnessHelp, "Motion prediction: the game animates beyond 25 frames per second.", "Prédiction de mouvement : le jeu s'anime au-delà de 25 images par seconde.") \
	/* Counter */ \
	X(ShowFps, "Show FPS", "Afficher les FPS") \
	X(ShowFpsHelp, "While this menu is open, the counter can be moved with the mouse.", "Tant que ce menu est ouvert, le compteur se déplace à la souris.") \
	X(FpsGraph, "Graph", "Graphique") \
	X(FpsGraphHelp, "Curve of the last 10 seconds, with the minimum and the maximum.", "Courbe des 10 dernières secondes, avec le minimum et le maximum.") \
	X(FpsDragHint, "Drag the counter with the mouse to move it.", "Glissez le compteur à la souris pour le déplacer.") \
	X(FpsResetPosition, "Move back to the top left", "Replacer en haut à gauche") \
	X(Interface, "Interface", "Interface") \
	X(MenuSize, "Menu size", "Taille du menu") \
	X(MenuSizeHelp, "Enlarges the menu and the counter.", "Agrandit le menu et le compteur.") \
	/* Controls */ \
	X(HotkeyMenu, "Open the menu", "Ouvrir le menu") \
	X(HotkeyScreenshot, "Screenshot", "Capture d'écran") \
	X(HotkeyMouseLock, "Lock / release the mouse", "Verrouiller / libérer la souris") \
	X(PressKey, "Press a key...", "Appuyez sur une touche...") \
	X(HotkeyHelp, "Click, then press the new combination. Esc to cancel.", "Cliquez, puis appuyez sur la nouvelle combinaison. Échap pour annuler.") \
	X(Mouse, "Mouse", "Souris") \
	X(ClipCursor, "Keep the mouse in the window", "Garder la souris dans la fenêtre") \
	X(ClipCursorHelp, "Prevents the cursor from leaving the game.", "Empêche le curseur de sortir du jeu.") \
	X(HotkeyChanged, "Hotkey changed.", "Raccourci modifié.") \
	X(HotkeyUnsupported, "Key not supported, try another one.", "Touche non prise en charge, essayez-en une autre.") \
	X(HotkeyNeedsModifier, "Add Ctrl or Alt: the game uses this key.", "Ajoutez Ctrl ou Alt : cette touche sert au jeu.") \
	X(HotkeyConflict, "This hotkey is already used.", "Ce raccourci est déjà utilisé.") \
	X(MouseReleased, "Mouse released", "Souris libérée") \
	X(MouseLocked, "Mouse locked in the window", "Souris verrouillée dans la fenêtre") \
	X(ScreenshotSaved, "Screenshot saved: {}", "Capture enregistrée : {}") \
	X(ScreenshotFailed, "Could not take the screenshot.", "Échec de la capture d'écran.") \
	/* Advanced */ \
	X(HitchLog, "Log stutters", "Journal des saccades") \
	X(HitchLogHelp, "Writes each slow frame of a game to logs\\d2dx_hitches.txt, with where the time went.", "Écrit chaque image lente d'une partie dans logs\\d2dx_hitches.txt, avec la répartition du temps.") \
	X(StallLog, "Locate long pauses", "Localiser les longues pauses") \
	X(StallLogHelp, "Diagnostic, needs the stutter log: notes where the game is when a frame lasts over 100 ms.", "Diagnostic, avec le journal des saccades : note où se trouve le jeu quand une image dure plus de 100 ms.") \
	X(Fixes, "Fixes and compatibility", "Correctifs et compatibilité") \
	X(FpsFix, "FPS fix", "Correctif FPS") \
	X(FpsFixHelp, "Evens out frames and the cursor. Needed for high FPS.", "Régularise les images et le curseur. Nécessaire aux FPS élevés.") \
	X(ResMod, "Built-in resolution mod", "Mod de résolution intégré") \
	X(ResModHelp, "Needed for widescreen.", "Nécessaire au format large.") \
	X(LoadFarRooms, "Draw the map further", "Dessiner la carte plus loin") \
	X(LoadFarRoomsHelp, "For game sizes taller than 600 lines: fills the black corners. Monsters still only appear near you. 1.14d only.", "Pour les tailles de jeu de plus de 600 lignes de haut : remplit les coins noirs. Les monstres n'apparaissent toujours que près de vous. 1.14d seulement.") \
	X(TransparentPanels, "World visible around the panels", "Monde visible autour des panneaux") \
	X(TransparentPanelsHelp, "Removes the stone background of the inventory, character and stash screens. 1.14d only.", "Retire le fond de pierre de l'inventaire, du personnage et du coffre. 1.14d seulement.") \
	X(Widescreen, "Widescreen resolutions", "Résolutions larges") \
	X(WidescreenHelp, "Chooses a resolution with the shape of the screen.", "Choisit une résolution au format de l'écran.") \
	X(CompatModeFix, "Block Windows XP compatibility", "Bloquer la compatibilité Windows XP") \
	X(CompatModeFixHelp, "This Windows compatibility mode gets in the way of D2DX.", "Ce mode de compatibilité de Windows gêne D2DX.") \
	X(TitleChange, "Change the window title", "Changer le titre de la fenêtre") \
	X(TitleChangeHelp, "Shows D2DX in the title.", "Indique D2DX dans le titre.") \
	X(Maintenance, "Maintenance", "Maintenance") \
	X(ExportDiagnostic, "Export a diagnostic", "Exporter un diagnostic") \
	X(DiagnosticWritten, "Diagnostic written to logs\\d2dx-diagnostic.txt.", "Diagnostic écrit dans logs\\d2dx-diagnostic.txt.") \
	X(DiagnosticFailed, "Could not write the diagnostic.", "Échec de l'écriture du diagnostic.") \
	X(ExportDiagnosticHelp, "File to attach when you report a problem.", "Fichier à joindre quand vous signalez un problème.") \
	X(Defaults, "Default values...", "Valeurs par défaut...") \
	X(DefaultsTitle, "Restore the default values?", "Rétablir les valeurs par défaut ?") \
	X(DefaultsText, "All the settings on screen will be replaced.\nThe profile only changes when you save.", "Tous les réglages affichés seront remplacés.\nLe profil ne change qu'à l'enregistrement.") \
	X(DefaultsRestored, "Default values restored (not saved).", "Valeurs par défaut rétablies (non enregistrées).") \
	/* Footer */ \
	X(Unsaved, "Unsaved changes", "Modifications non enregistrées") \
	X(Saved, "Settings saved", "Réglages enregistrés") \
	X(RestartNeeded, "- the game must be restarted", "- redémarrage du jeu nécessaire") \
	X(Save, "Save", "Enregistrer") \
	X(SaveHelp, "Saves the settings in the profile in use.", "Enregistre les réglages dans le profil utilisé.") \
	X(Revert, "Undo changes", "Annuler les modifications") \
	X(Reverted, "Changes undone.", "Modifications annulées.") \
	X(FooterHint, "Esc: close   D2DX %s", "Échap : fermer   D2DX %s")
