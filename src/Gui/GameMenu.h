/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <SDL_scancode.h>

#include "BoxFades.h"
#include "Common/PlayerProfiles.h"
#include "Common/Zoomer.h"
#include "ControlBindings.h"
#include "Dialog.h"
#include "ECS/StatisticsRules.h"
#include "ModsPage.h"

namespace openblack::gui
{

class CheckBox;
class PreviewBox;
class GameFont;
class StatisticsBox;
class TextDatabase;

/// What the player sets in the game's menu
struct MenuSettings
{
	/// 0 to 1
	float sfxVolume {1.0f};
	float musicVolume {1.0f};
	/// HELP_TEXT_DIALOG_DETAIL_00 to _04, Minimum to Maximum Detail
	int detail {4};
	bool autoSave {true};
	bool pushScrolling {false};
	/// HELP_TEXT_DIALOG_NOHELP to ALLHELP
	int helpLevel {3};
	/// HELP_TEXT_DIALOG_NOTEXT to ALLTEXT
	int storyText {1};
	/// HELP_TEXT_DIALOG_NOTOOLTIPS to ALLTOOLTIPS
	int toolTips {2};
	bool leftHandedHand {false};
	bool creatureHelp {true};
	bool textFromBottom {false};
	/// The Advanced page's HELP_TEXT_DIALOG_HELPTEXTSPEED slider: the help's read speed, which takes effect as the
	/// options' box is left; Game fills it from the help system when it makes the menu, then from the profile
	float helpTextSpeed {0.5f};
	std::u16string creatureName;
	/// One of the 16 player symbols; without a profile the first, as a profile kept without one reads it
	int symbol {0};
};

/// What the Mods page shows: the user's choice of 2026-10-21, not the original's. The menu has the page only when it is
/// given this, which the game does only when the mod loader library is there and the mods folder is read
struct MenuMods
{
	/// A setting the mod's page shows (docs/wiki/sdk/mods.md#settings-d22)
	struct Setting
	{
		std::u16string label;
		/// k_ModSdkToggle, k_ModSdkSlider or k_ModSdkChoice
		int kind {0};
		int64_t least {0};
		int64_t most {1};
		int64_t step {1};
		std::vector<std::u16string> choices;
		int64_t value {0};
		/// it changes play, so a change counts from the next game
		bool play {false};
		/// its name as its mod declared it: a list's are `<list>.<item>.<field>` (gui::mods_page::PlanSettings)
		std::string name;
		/// a list's item's label, for its first field's row; empty for a setting alone
		std::u16string itemLabel;
		/// a list's own label, for its first item's first field; empty otherwise
		std::u16string listLabel;
		/// a preset: picking one of its values sets other settings, so the page shows them again (valuesOf)
		bool preset {false};
		/// a `play` setting's value the game plays with now; while `value` differs, its mod's row says it applies
		/// from the next land. None when not known
		std::optional<int64_t> running;
	};
	struct Mod
	{
		std::u16string label;
		bool enabled {false};
		/// why the load order refuses it, switched on, said in the game's language on the page (RefusalReasonOf); the row is
		/// greyed with it. None when it loads or is off
		ModRefusal refusal;
		/// its preview picture, none without one
		std::shared_ptr<const graphics::Texture2D> preview;
		/// the settings its page shows, the hidden ones left out
		std::vector<Setting> settings;
		/// its name alone, for the rows of the mods that require it
		std::u16string name;
		/// the mods of the list it requires, by index, in its manifest's order: its row has a stop sign while one is
		/// switched off or cannot run (docs/wiki/sdk/mods.md#the-mods-tab)
		std::vector<size_t> required;
		/// a library: switched on with a mod that requires it, and kept on while one does
		bool library {false};
		/// its list settings that name a preview, by the list's name: their page shows the item picked in it
		std::vector<std::string> previewLists;
		/// its lists shown as object panels: each item's group's label (empty for none), whether it has a picture,
		/// and the toggle field its group's switch sets (empty for none)
		struct Objects
		{
			std::string list;
			std::vector<std::u16string> groups;
			std::vector<bool> pictured;
			std::string switchField;
			/// each item's label as the mod gave it, empty for its own
			std::vector<std::u16string> labels;
			/// each item's strip of pictures (a land's exported textures): its file, its words, where they come from
			/// and whether the user changed it; empty without a strip
			struct StripPicture
			{
				std::u16string file;
				std::u16string words;
				std::u16string source;
				bool edited {false};
			};
			std::vector<std::vector<StripPicture>> strips;
		};
		std::vector<Objects> objects;
		/// what it changes that another switched-on mod changes too, on its row (gui::mods_page::ConflictLineOf)
		std::u16string conflict;
		/// what the panel shows of it besides: its version, its author, its description and its online role (0 every
		/// player needs it, 1 this computer's alone, 2 not in online games), said only when its mod.txt gives it
		std::u16string version;
		std::u16string author;
		std::u16string description;
		int online {0};
		bool onlineGiven {false};
		/// whether it runs in this game (switched on at the start and not refused): a switch differing from it waits
		/// for a restart
		bool active {false};
		/// the first error it said since the start, its row's stop sign's reason; empty when it said none
		std::u16string error;
		/// the line of one of its hooks stopped alone (an error of its own), its row's warning sign's reason; empty when none
		std::u16string hookStopped;
	};
	/// The line above the list: what the loader said about the mods folder
	std::u16string heading;
	std::vector<Mod> mods;
	/// Asked to keep a mod's switch (its index, on or off); when it answers false the switch goes back
	std::function<bool(size_t, bool)> onSwitch;
	/// Asked to keep a setting's value (the mod's index, the setting's, the value); when it answers false it goes back
	std::function<bool(size_t, size_t, int64_t)> onSetting;
	/// The game runs in debug mode: the tab's Debug button always shows (else only while a mod has an error or waits
	/// for a restart)
	bool debugMode {false};
	/// The lines a mod said (its index), or the loader's own (none), oldest first, for the debug panel
	std::function<std::vector<mod_log::Line>(std::optional<size_t>)> linesOf;
	/// Writes the profile's mods_report.txt now (the debug panel's Export), answering where; empty when it could not
	std::function<std::u16string()> onExport;
	/// The game's language (helptext::LanguageCode) the page's own words are in (gui::mods_page::WordsOf)
	std::string language {"en"};
	/// A mod's settings' values now, in its settings' order (after a preset set some); empty without them
	std::function<std::vector<int64_t>(size_t)> valuesOf;
	/// A mod's own panel of information (sdk.ui.info), one a line, as its page opens; empty without one
	std::function<std::u16string(size_t)> infoOf;
	/// A mod's cost and memory as the mods' report has them now, for the Mods tab's panel; empty without one
	std::function<std::u16string(size_t)> costOf;
	/// a mod's files the game left out (ModDetail::leftOut)
	std::function<std::vector<std::u16string>(size_t)> leftOutOf;
	/// A list's preview of an item, asked each frame its page is open (the mod's index, the list, the item, its fields'
	/// values by field name, the seconds the page has been open, the yaw the mouse gave it): the picture to show, the
	/// frame before's; none without one
	std::function<std::shared_ptr<const graphics::Texture2D>(size_t, const std::string&, const std::string&,
	                                                         std::span<const std::pair<std::string, int64_t>>, float, float)>
	    previewOf;
	/// An object panel's item's picture (the mod's index, the list, the item's index, the picture of its strip or none
	/// for its own) at a time since it showed, in thousandths of a second (a GIF's frame then); none without one
	std::function<std::shared_ptr<const graphics::Texture2D>(size_t, const std::string&, size_t, std::optional<size_t>,
	                                                         uint64_t)>
	    pictureOf;
};

/// A mod's line on the Mods page: its name, then its version and its author when it gives them
[[nodiscard]] std::u16string MenuModLabel(std::u16string_view name, std::u16string_view version, std::u16string_view author);

/// The options of the menu as the player's profile keeps them (the help text speed is the profile's read speed)
[[nodiscard]] player_profiles::Settings ToProfileSettings(const MenuSettings& settings);
/// The menu's options from the player's profile; the sound and the detail aren't kept with it. A tooltip level, story
/// text or help level out of the entries its selector shows is taken at its place on it (OptionsIndex)
void TakeProfileSettings(MenuSettings& settings, const player_profiles::Settings& kept);

/// The place a value kept with the profile takes on one of the options box's selectors of `count` entries: a negative
/// value `negativeOffset` up, then its size, wrapped round. Only the box wraps it: the game takes the value as it is
/// until the box is left
[[nodiscard]] constexpr int32_t OptionsIndex(int32_t value, int32_t count, int32_t negativeOffset)
{
	const int32_t raised = value < 0 ? value + negativeOffset : value;
	return (raised < 0 ? -raised : raised) % count;
}

/// What the game's pause does in a frame the menu opens or closes
struct MenuPauseChange
{
	/// The pause to set, if any
	std::optional<bool> pause;
	/// The menu closed this frame
	bool closed {false};
};

/// The menu pauses the game as it opens, unless inside the temple, whose own pause holds the game, and gives back only
/// the pause it took as it closes (Continue: hide and unpause, a plain flag). `menuPaused` keeps whether the open menu
/// took the pause
[[nodiscard]] constexpr MenuPauseChange StepMenuPause(bool open, bool wasOpen, bool insideCitadel, bool& menuPaused)
{
	MenuPauseChange change;
	if (open && !wasOpen)
	{
		menuPaused = !insideCitadel;
		if (menuPaused)
		{
			change.pause = true;
		}
	}
	else if (!open && wasOpen)
	{
		if (menuPaused)
		{
			change.pause = false;
		}
		change.closed = true;
	}
	return change;
}

/// A volume slider shows a main volume (0 to 127) times the float nearest 1/127, as the options box sets it. That is one
/// float step below the volume divided by 127 for eight volumes, which then read back one lower
inline constexpr float k_SliderPerVolume = 1.0f / 127.0f;
[[nodiscard]] constexpr float SliderOfVolume(uint32_t volume)
{
	return static_cast<float>(volume) * k_SliderPerVolume;
}
/// And a slider's place gives the volume times 127, truncated toward zero
[[nodiscard]] constexpr uint32_t VolumeOfSlider(float slider)
{
	return static_cast<uint32_t>(slider * 127.0f);
}

/// The menu Escape brings up during a game, and the options behind it.
///
/// The menu does not take Escape with Shift or Ctrl held (Alt does not count), over a full screen film, while a script
/// holds the wide screen or within 300 ms of the menu closing (a negative difference passes). An open menu always
/// takes it.
struct EscapeState
{
	bool shiftOrCtrl {false};
	bool filmPlaying {false};
	bool scriptWideScreen {false};
	bool menuOpen {false};
	int32_t msSinceMenuClosed {1000}; ///< Now less the time the menu last closed
};
[[nodiscard]] constexpr bool EscapeBlocked(const EscapeState& s)
{
	const bool debounce = s.msSinceMenuClosed >= 0 && s.msSinceMenuClosed <= 300;
	return (s.shiftOrCtrl || s.filmPlaying || s.scriptWideScreen || debounce) && !s.menuOpen;
}

/// What Escape, on its way to the menu, finds: a help script holding the dialogue is stopped first, and both advisors
/// cut short, whether the menu then opens or stays shut (within 300 ms of it closing)
struct EscapeHelpState
{
	bool helpScriptHasDialogue {false}; ///< The dialogue's owner is a task of a Help script
	bool shiftOrCtrl {false};
	bool filmPlaying {false};
	bool scriptWideScreen {false};
	bool boxUp {false}; ///< A box takes the keys, the menu included
	bool insideTemple {false};
	bool gameOver {false};
	bool playground {false}; ///< On the Gods' Playground, which takes Escape itself
};
/// Whether Escape stops the running help script and cuts the advisors: only where it would go on to open the menu
[[nodiscard]] constexpr bool EscapeStopsHelp(const EscapeHelpState& s)
{
	return s.helpScriptHasDialogue && !s.shiftOrCtrl && !s.filmPlaying && !s.scriptWideScreen && !s.boxUp && !s.insideTemple &&
	       !s.gameOver && !s.playground;
}

/// What Escape does over a question: a notice is answered by its «OK»; a Yes / No has no Escape button, so on the main
/// page Continue closes the menu and resumes the game, and on the other pages nothing happens
enum class EscapeOverQuestionResult
{
	Answer,
	Continue,
	Nothing,
};
[[nodiscard]] constexpr EscapeOverQuestionResult EscapeOverQuestion(bool notice, bool mainPage)
{
	if (notice)
	{
		return EscapeOverQuestionResult::Answer;
	}
	return mainPage ? EscapeOverQuestionResult::Continue : EscapeOverQuestionResult::Nothing;
}

/// The boxes that answer Escape, each its own way
enum class EscapeBox
{
	MainPage,     ///< the menu's first page
	OptionsPage,  ///< the Options page
	AdvancedPage, ///< the Advanced page, which shares the Options page's answer
	PlayersPage,
	OtherPage, ///< any other page of the menu
	SkipBox,
	NewPlayerBox,
	TattooEditor,
};
/// What Escape does on a box
enum class EscapeAnswer
{
	Nothing,          ///< the box stays
	BackOut,          ///< the box goes, back to the first page
	TellDetailChange, ///< the detail change is told first; the message's OK goes back to the first page
	OwnCancel,        ///< the box takes Escape as its own Cancel
};
/// Escape on a box: the first page and the SkipBox let nothing out; the Options and Advanced pages, with the detail
/// entry changed since the player was last told, tell the change first, as their Back arrow does; the Players page not
/// while leaving it would start the game again; the new player's box and the tattoo editor take it as their Cancel; any
/// other page backs out
[[nodiscard]] constexpr EscapeAnswer EscapeAnswerOf(EscapeBox box, bool detailChanged, bool restartPending)
{
	switch (box)
	{
	case EscapeBox::MainPage:
	case EscapeBox::SkipBox:
		return EscapeAnswer::Nothing;
	case EscapeBox::OptionsPage:
	case EscapeBox::AdvancedPage:
		return detailChanged ? EscapeAnswer::TellDetailChange : EscapeAnswer::BackOut;
	case EscapeBox::PlayersPage:
		return restartPending ? EscapeAnswer::Nothing : EscapeAnswer::BackOut;
	case EscapeBox::NewPlayerBox:
	case EscapeBox::TattooEditor:
		return EscapeAnswer::OwnCancel;
	case EscapeBox::OtherPage:
		break;
	}
	return EscapeAnswer::BackOut;
}

/// The first page greets the player above five buttons: Continue Game, Start Skirmish Game, Join Online Game,
/// Options and Quit Black & White, with a Main Menu and a Statistics tab. Options opens the options' pages, each a tab
/// of the same box: Options for sound, detail, autosave and push scrolling, Players for the player's profile, Advanced
/// for help, the hand and text and Controls for the keys and buttons of the game's actions. Their Main Menu tab, or
/// Back, goes back to the first page. Given the mods (MenuMods), the options' box has a sixth tab, Mods, after
/// Controls, its six tabs sharing the box's width.
///
/// The menu fades in over half a second and out over a fifth. Quitting first asks whether the player is sure, in a
/// smaller opaque box over the menu with a Yes and a No arrow.
class GameMenu
{
public:
	enum class Action
	{
		None,
		Continue,
		StartSkirmish,
		/// The player said yes to leaving the skirmish, from Leave Skirmish Game
		LeaveSkirmish,
		JoinOnline,
		/// Create New Player: the new player's box is to be shown
		CreatePlayer,
		/// The player picked another profile from the list (GetPickedPlayer), to be played from now on
		PickPlayer,
		/// The player said yes to deleting the profile picked (GetPlayerToDelete); the one to play next is
		/// GetPickedPlayer, none when no profile is left
		DeletePlayer,
		EditTattoo,
		/// The player said yes to starting a new game
		StartNewGame,
		/// The player said yes to the game starting again, as the profile now picked
		Restart,
		/// The OK of the Controls page's key binding box: an action bound anew (GetControlBindings), and those it took
		/// its key or button from
		RedefineControl,
		/// The player said yes to the Controls page's Load Defaults: every action gets its default key and button again
		LoadDefaultControls,
		/// The player said OK to loading a save made with other mods (AskToLoadDespiteMods)
		LoadDespiteMods,
		Quit,
	};

	enum class Page
	{
		Main,
		Options,
		Players,
		Advanced,
		Controls,
		/// The Game Statistics box, from the main menu's Statistics tab
		Statistics,
		/// The mods and their switches, only with the mods given (MenuMods)
		Mods,
		/// One mod's settings, from its row on the Mods page
		ModSettings,
		_Count
	};

	/// The menu's alpha behind a question: fade - hold x 0.75, clamped to 0..1; hold is the question's fade-in (0 -> 1
	/// in 0.5 s)
	[[nodiscard]] static float AlphaBehindQuestion(float fade, float hold)
	{
		return std::clamp(fade - std::clamp(hold, 0.0f, 1.0f) * 0.75f, 0.0f, 1.0f);
	}

	/// Whether a page read the profile played again as it shows: the main page and the options' box (its Options and
	/// Advanced pages) take its help record and its push scrolling again
	[[nodiscard]] static constexpr bool PageReadsProfileAgain(Page page)
	{
		return page == Page::Main || page == Page::Options || page == Page::Advanced;
	}

	/// Whether a page shown gives the hand the side the profile played keeps: outside the temple every page, as a tab
	/// there shows the first page first, which takes the profile; inside it only the options' box (its Options and
	/// Advanced pages), as the Players and Controls pages show on their own and take nothing
	[[nodiscard]] static constexpr bool PageTakesHandSide(Page page, bool insideTemple)
	{
		return !insideTemple || page == Page::Options || page == Page::Advanced;
	}

	/// The page after a question is answered: the kept tab, else from the Options page the main page (the box hides),
	/// else the page stays
	[[nodiscard]] static std::optional<Page> PageAfterAnswer(std::optional<Page> kept, Page current)
	{
		if (kept.has_value())
		{
			return kept;
		}
		if (current == Page::Options)
		{
			return Page::Main;
		}
		return std::nullopt;
	}

	/// The texts are read as the menu is made, the font measures them. playerName fills in the welcome and is the
	/// player's profile.
	GameMenu(const TextDatabase& texts, const GameFont& font, std::u16string_view playerName, MenuSettings settings,
	         std::optional<MenuMods> mods = std::nullopt);
	~GameMenu();

	/// Starts fading in on the first page, if it isn't open already
	void Open();
	/// Starts fading out, closing the question about quitting too
	void Close();
	/// Open and taking the player's input, not fading out
	[[nodiscard]] bool IsOpen() const noexcept { return _open; }
	/// On the screen, fading out included
	[[nodiscard]] bool IsVisible() const noexcept { return _open || _fades.Leaving().has_value(); }
	[[nodiscard]] bool IsAskingToQuit() const noexcept { return _question.has_value(); }
	/// The menu opened on a notice with an OK, as after a load that found other mods than its save's
	void ShowNotice(std::u16string text);
	/// The menu opened on a question with a Cancel and an OK, before a load of a save made with other mods than run
	/// now: the OK settles on Action::LoadDespiteMods, Cancel on nothing
	void AskToLoadDespiteMods(std::u16string text);
	/// A tab's label on the main menu's page
	[[nodiscard]] std::u16string_view MainTabLabel(size_t index) const;
	/// The mod whose settings the ModSettings page shows
	[[nodiscard]] std::optional<size_t> GetSettingsMod() const noexcept { return _settingsMod; }
	/// The settings page shown of the mod's, from 0, and how many it has
	[[nodiscard]] size_t GetSettingsPageNumber() const noexcept { return _settingsPage; }
	[[nodiscard]] size_t GetSettingsPageCount() const noexcept { return _settingsPageCount; }
	/// The settings page's preview box, null when the page shows none
	[[nodiscard]] const PreviewBox* GetSettingsPreview() const { return _settingsPreview ? _settingsPreview->box : nullptr; }
	/// The item a list setting's page shows, by the list's name (0, its first, until one is picked)
	[[nodiscard]] size_t GetSettingsListItem(const std::string& list) const
	{
		const auto found = _settingsListItems.find(list);
		return found != _settingsListItems.end() ? found->second : 0;
	}
	/// Whether the options have the Mods page, and its mods as they are switched now
	[[nodiscard]] bool HasModsPage() const noexcept { return _mods.has_value(); }
	[[nodiscard]] const std::vector<MenuMods::Mod>& GetMods() const;
	/// A mod's row on the Mods page, its text and whether it is greyed (switched off); nothing for a mod not listed
	[[nodiscard]] std::optional<std::pair<std::u16string, bool>> GetModRow(size_t mod) const;
	/// The line under the Mods page's rows, empty when a switch said nothing
	[[nodiscard]] std::u16string GetModsNotice() const;
	/// The Mods page's list: the first of its rows shown, whether a mod's row shows now (scrolled to), and whether its
	/// scroll bar shows (more rows than the page's six)
	[[nodiscard]] size_t GetModsScroll() const noexcept { return _modsScroll; }
	[[nodiscard]] bool IsModRowShown(size_t mod) const;
	[[nodiscard]] bool IsModsBarShown() const noexcept { return _modsBar != nullptr && _modsBar->visible; }
	/// A mod's row's status sign and its reason, as its tooltip shows it
	[[nodiscard]] mods_page::RowStatus GetModStatus(size_t mod) const;
	/// The Mods tab's Debug button: whether it shows, and the debug panel in place of the mod's (`mod` scrolls it to
	/// that mod's lines), as a click on the button or on a row's sign opens it; a second click closes it
	[[nodiscard]] bool IsModsDebugShown() const noexcept { return _modsDebug != nullptr && _modsDebug->visible; }
	void ToggleModsDebug(std::optional<size_t> mod = std::nullopt);
	[[nodiscard]] bool IsModsDebugOpen() const noexcept { return _modsDebugOpen; }
	/// The settings page's object panel's rows as shown (a header's label with "+" or "-" before it, an item's label
	/// with "> " before the picked one); empty without a panel
	[[nodiscard]] std::vector<std::u16string> GetObjectRows() const;
	/// A strip's picked picture's lines (its file, its words, their source, edited or not); empty without a strip
	[[nodiscard]] std::vector<std::u16string> GetObjectPictureLines() const;
	/// The debug panel's rows (gui::mods_page::DebugEntriesOf, wrapped to the panel), the first shown, and the line its
	/// Export left
	[[nodiscard]] const std::vector<std::u16string>& GetModsDebugRows() const noexcept { return _modDebugText; }
	[[nodiscard]] size_t GetModsDebugFirst() const noexcept { return _modDebugFirst; }
	void ExportModsReport();
	/// Picks a mod in the Mods tab's list, as a click on its name does: the panel shows it
	void SelectMod(size_t mod);
	/// The mod the Mods tab's panel shows, and the panel's text as it shows it
	[[nodiscard]] size_t GetModSelected() const noexcept { return _modSelected; }
	[[nodiscard]] mods_page::DetailText GetModPanel() const;
	/// Where the panel's icon `n` of what the mod needs (`neededBy` false) or of what needs it stands, none past the last
	/// shown; a click on it picks that mod
	[[nodiscard]] std::optional<DialogRect> GetModPanelIcon(bool neededBy, size_t n) const;
	/// The description's rows as wrapped, and the first shown
	[[nodiscard]] const std::vector<std::u16string>& GetModDescriptionRows() const noexcept { return _modDescriptionRows; }
	[[nodiscard]] size_t GetModDescriptionFirst() const noexcept { return _modDescriptionFirst; }
	/// Whether the panel's Settings button shows (the mod picked has settings)
	[[nodiscard]] bool IsModSettingsShown() const noexcept
	{
		return _modPanelSettings != nullptr && _modPanelSettings->visible;
	}
	/// The mouse wheel turned at a point of the dialog space, `steps` notches up (a negative count down): on the Mods
	/// page it scrolls the list a row a notch, or the panel's description over it; elsewhere the menu's lists take no
	/// wheel, as the original's
	void Wheel(glm::ivec2 point, int steps);
	[[nodiscard]] Page GetPage() const noexcept { return _page; }
	/// The page shown and the one fading out under it, with their alphas
	[[nodiscard]] const BoxFades<Page>& GetFades() const noexcept { return _fades; }
	/// Inside the temple the options are shown on their own, by the options room: their first tab is the World Room
	/// rather than the Main Menu, going back to the main menu (that tab, Back, Escape) closes them instead, and the
	/// options page has no Quit arrow
	void SetInsideTemple(bool inside);
	[[nodiscard]] bool IsInsideTemple() const noexcept { return _insideTemple; }
	/// How a page replaces the one shown: fading out under it (Show, Back, Escape) or gone at once (a tab)
	using PageSwitch = BoxFades<Page>::Switch;
	void ShowPage(Page page, PageSwitch how);
	/// What the Game Statistics box shows as it opens: the figures now and the player at this machine
	using StatisticsSource = std::function<std::pair<statistics::BoxFigures, PlayerNames>()>;
	void SetStatisticsSource(StatisticsSource source) { _statisticsSource = std::move(source); }
	/// The main volumes (0 to 127), the effects' then the music's, which the volume sliders are set from each time the
	/// Options or the Advanced page shows. It is asked with whether the options' box was left just before (a tab from
	/// one of its pages, its own too), whose volumes are to be kept before the shown page's are read
	using VolumeSource = std::function<std::pair<uint32_t, uint32_t>(bool boxLeft)>;
	void SetVolumeSource(VolumeSource source) { _volumeSource = std::move(source); }
	/// The options kept with the player's profile, which the Options and the Advanced pages take again each time either
	/// shows; none without a profile, when the pages keep the menu's own
	using ProfileSource = std::function<std::optional<player_profiles::Settings>()>;
	void SetProfileSource(ProfileSource source) { _profileSource = std::move(source); }
	/// Opens the Game Statistics box with the figures as they are now
	void OpenStatistics();
	/// In a skirmish the main menu's second button is Leave Skirmish Game, which asks first; Join Online Game does not
	/// show, and the buttons that show are bigger and further apart
	void SetSkirmish(bool skirmish);
	[[nodiscard]] bool IsSkirmish() const noexcept { return _skirmish; }
	[[nodiscard]] const StatisticsBox& GetStatistics() const noexcept { return *_statistics; }

	void Update(float deltaSeconds);

	// Input at points of the dialog space
	void MouseMove(glm::ivec2 point);
	/// The mouse's left button down; a second press of a double click on the Controls page's action picked starts
	/// binding it anew
	void MouseDown(glm::ivec2 point, bool doubleClick = false);
	/// A key pressed while an action is being bound anew: one the box takes, with the modifier held, is the action's
	/// new key, shown in the box (the Shift, Ctrl and Alt held as the key's event says)
	void BindingKey(SDL_Scancode key, bool shift, bool ctrl, bool alt);
	/// A mouse button pressed, or the wheel turned, while an action is being bound anew: away from the box's OK and
	/// Cancel, the action's new button, shown in the box
	void BindingMouse(glm::ivec2 point, control_bindings::Mouse mouse);
	/// The Controls page's actions with their keys and buttons as they are bound now
	[[nodiscard]] std::span<const control_bindings::Binding> GetControlBindings() const noexcept { return _bindings; }
	/// The Controls page's bindings given anew (a profile's, as it is picked)
	void SetControlBindings(std::span<const control_bindings::Binding> bindings);
	/// Whether the Controls page was left since last asked, which keeps its bindings with the profile
	bool TakeControlsLeft() noexcept { return std::exchange(_controlsLeft, false); }
	/// What the player chose by letting go of the button, Quit only once they have said yes
	Action MouseUp(glm::ivec2 point);
	/// Typing; over a question with a Yes and a No, the first letter of either answers it
	Action TextInput(std::u16string_view text);
	/// A key pressed while the menu is open and asks nothing. Tab, or Shift and Tab, moves the focus over the page's
	/// controls; the arrows, Home and End move the slider or the list that has the focus. Over a question, Return
	/// answers its OK when it has one, as the game's message boxes do
	Action KeyDown(int key, bool shift = false);
	/// Escape backs out of the question, then out of the options to the first page, which Escape does not leave
	Action Escape();

	/// Whether a control was clicked since last asked, which the box answers with the menu button sound
	bool TakeClicked() noexcept { return std::exchange(_clicked, false); }
	/// Whether the settings changed since last asked
	bool TakeSettingsChanged() noexcept { return std::exchange(_settingsChanged, false); }
	/// Whether the Push Scroll box was clicked since last asked: the profile keeps it at once, not at the box's leave
	bool TakePushScrollChanged() noexcept { return std::exchange(_pushScrollChanged, false); }
	/// A detail entry chosen on the Options page, once, after the page is left (another page or the menu closed): the
	/// entry it showed before and the one it shows now (graphics::detail_level::LevelAfterOptions)
	struct DetailChange
	{
		int from;
		int to;
	};
	std::optional<DetailChange> TakeDetailChange() noexcept { return std::exchange(_detailChange, std::nullopt); }
	/// Whether the options' box was left since last asked: the Options or the Advanced page left for another page, for
	/// its own tab again, by Escape or by the menu closing. The Advanced page's choices are kept with the profile and
	/// take effect then
	bool TakeOptionsLeft() noexcept { return std::exchange(_optionsLeft, false); }
	/// Whether a page showed since last asked, the first page as the menu opens included. Each of the original's page
	/// shows takes the profile played again (the first page's and the options pages' own, and a tab's through the first
	/// page), and with it the side of the hand the left-handed box keeps there as the options' box is left
	bool TakeProfileShown() noexcept { return std::exchange(_profileShown, false); }
	[[nodiscard]] const MenuSettings& GetSettings() const noexcept { return _settings; }
	/// The creature help box shows the switch as the game holds it (a script may set it); not a change of the player's
	void ShowCreatureHelp(bool on) noexcept;

	/// What the player gave on the Players page for the profile played: its creature's name and its symbol
	struct PlayerEdits
	{
		std::u16string creatureName;
		int symbol {0};
	};
	/// The Players page's edits, once they are to be kept: as the page is left, before what its buttons do, and on
	/// Return or Escape
	std::optional<PlayerEdits> TakePlayerEdits() noexcept { return std::exchange(_playerEdits, std::nullopt); }
	/// The profiles' names in the list's order and the one played. The first time the Players page is shown after
	/// being left, the one played is the one the game was started as: picking another makes Back the Restart arrow.
	void SetPlayers(std::vector<std::u16string> names, std::optional<size_t> current);
	/// The profile picked shows its creature's name, its symbol and its options
	void ShowPlayer(std::u16string_view creatureName, int symbol, const player_profiles::Settings& settings);
	/// Edit Tattoo shows only while the creature can have its tattoo edited
	void SetTattooAvailable(bool available);
	[[nodiscard]] std::optional<size_t> GetPickedPlayer() const noexcept { return _pickedPlayer; }
	[[nodiscard]] const std::u16string& GetPlayerToDelete() const noexcept { return _playerToDelete; }
	/// The player has picked another profile or lost the one played, so leaving the page starts the game again
	[[nodiscard]] bool IsRestartPending() const noexcept { return _mustRestart || _currentPlayer != _originalPlayer; }
	[[nodiscard]] const List& GetPlayers() const noexcept { return *_players; }
	/// The Players page's arrow: Back, or Restart once leaving the page starts the game again
	[[nodiscard]] const std::u16string& GetPlayersBackLabel() const noexcept { return _playersBack->label; }
	/// Where the Players page's square buttons are: Create New Player, Delete Player, Edit Tattoo and Start a New Game
	[[nodiscard]] DialogRect GetPlayerButtonRect(size_t index) const { return _playerButtons.at(index)->rect; }
	[[nodiscard]] bool IsPlayerButtonVisible(size_t index) const { return _playerButtons.at(index)->visible; }
	/// The question or the message up over the menu, empty without one
	[[nodiscard]] const std::u16string& GetQuestionText() const;

	void Draw(const DialogPainter& painter) const;

	// The layout of the first page, for hit tests
	static constexpr size_t k_ButtonCount = 5;
	[[nodiscard]] static DialogRect GetButtonRect(size_t index);
	[[nodiscard]] static constexpr DialogRect GetQuestionRect() { return {.min = {150, 200}, .max = {650, 400}}; }
	[[nodiscard]] const std::u16string& GetWelcome() const noexcept { return _welcome; }
	[[nodiscard]] const std::u16string& GetButtonLabel(size_t index) const { return _buttonLabels.at(index); }
	/// A button of the first page as it is now: its place, its label and whether it shows
	[[nodiscard]] const Button& GetMainButton(size_t index) const { return *_mainButtons.at(index); }
	/// The lines of the Controls page
	[[nodiscard]] const List& GetControls() const noexcept { return *_controls; }

private:
	struct Question
	{
		std::u16string text;
		std::unique_ptr<Dialog> answers;
		Zoomer fade;
		/// Its answers' controls, those it has: an OK and a Cancel, or a Yes and a No. A press on the OK or the Cancel
		/// is not taken by a key binding's box
		Control* ok {nullptr};
		Control* cancel {nullptr};
		Control* yes {nullptr};
		Control* no {nullptr};
		/// Its text's control, which a key binding's box writes again as a key or a button is pressed
		StaticText* message {nullptr};
	};
	/// The Controls page's list written again from the bindings (the page's InitControls)
	void RefreshControls();
	/// An action of the Controls page bound anew: the box asking for its key or button
	void StartRedefine(size_t action);
	/// The binding box's text with the key or button pressed under it
	void ShowRedefineInput(std::u16string_view input);

	void BuildMain(const TextDatabase& texts);
	void BuildOptions(const TextDatabase& texts);
	void BuildPlayers(const TextDatabase& texts);
	void BuildAdvanced(const TextDatabase& texts);
	void BuildControls(const TextDatabase& texts);
	void BuildMods(const TextDatabase& texts);
	/// Each shown mod row's text and grey from the mods' switches as they are now
	void RefreshModRows();
	/// A mod's switch clicked: kept through the game, with the libraries it requires switched on too, and a library a
	/// mod switched on requires kept on, the box going back (the page's notice says why)
	void SwitchMod(size_t index, bool on, CheckBox& box);
	/// The ModSettings page made for one mod, then shown
	/// A mod's settings page, its `page`-th of them (gui::mods_page::PagesOf; the last for one past them)
	void OpenModSettings(size_t mod, size_t page = 0);
	/// The tabs of the options' pages, with selected open
	std::vector<Dialog::Tab> OptionsTabs(const TextDatabase& texts, Page selected);
	/// The main menu's tabs, the Mods page's among them with the mods
	std::vector<Dialog::Tab> MainTabs(const TextDatabase& texts);
	/// An options' page: the original's five tabs, or six with the Mods page, `page`'s open
	std::unique_ptr<Dialog> MakeOptionsPage(const TextDatabase& texts, Page page);
	/// A question with a Yes, which settles on the action, and a No
	void Ask(std::u16string text, Action yes = Action::Quit);
	/// A notice: the text and one «OK», which settles on the action
	void Tell(std::u16string text, Action ok = Action::None);
	/// A question in the box of a Cancel, where a Yes would be, and an OK, where a No would be, which settles on the
	/// action
	void AskOkOrCancel(std::u16string text, Action ok);
	/// With the detail changed since the Options page opened, HELP_TEXT_DIALOG_VIDEOCHANGE is told, the shown detail
	/// updated and `after` kept for the message's answer, with how it is shown; false when the detail did not change
	bool TellVideoChange(Page after, PageSwitch how);
	/// An options tab: on the Options page, VIDEOCHANGE first when the detail changed
	void SelectOptionsTab(Page page);
	void Settle(Action action);
	/// The question answered goes, the box comes back and the page after the answer is shown; what was chosen
	Action FinishAnswer();
	/// Leaving the Players page for another while leaving it starts the game again: the player is asked first; true when
	/// they are
	bool AskToRestartFirst(Page page);
	/// The Players page's arrow: Back, or the game starting again
	void PlayersBack();
	void PickPlayer(size_t index);
	/// Yes to deleting the profile picked: which is deleted and which is played after it
	void PrepareDeletion();
	/// The Players page's edits are to be kept
	void KeepPlayerEdits();
	/// Back or Restart, and Edit Tattoo shown or not, the square buttons spread out over the space
	void UpdatePlayersPage();
	void SettingsChanged() { _settingsChanged = true; }
	/// Leaving the Options page: a detail entry other than the one applied last becomes the change to take
	void LeaveOptions();
	/// The Options or the Advanced page shown, its own tab again too: the choices are taken again from the profile and
	/// the volumes, and the controls set to them
	void ShowOptionsBox();
	[[nodiscard]] Dialog& CurrentDialog() const { return DialogOf(_page); }
	[[nodiscard]] Dialog& DialogOf(Page page) const;

	const TextDatabase& _texts;
	const GameFont& _font;
	std::u16string _playerName;
	std::u16string _welcome;
	std::array<std::u16string, k_ButtonCount> _buttonLabels;
	/// The buttons of the first page
	std::array<Button*, k_ButtonCount> _mainButtons {};
	/// A skirmish is played: Leave Skirmish Game (HELP_TEXT_DIALOG_ADDITION_170) and its question
	/// (HELP_TEXT_DIALOG_ADDITION_167)
	bool _skirmish {false};
	std::u16string _leaveSkirmishLabel;
	std::u16string _leaveSkirmishQuestion;
	std::u16string _yes;
	std::u16string _no;
	/// HELP_TEXT_DIALOG_QUIT_QUESTION, asked by the first page, and HELP_TEXT_DIALOG_AREYOUSUREQUIT by the options
	std::u16string _quitQuestion;
	std::u16string _quitGameQuestion;
	std::u16string _accept;      ///< HELP_TEXT_REQUESTER_BOXES_04
	std::u16string _cancel;      ///< HELP_TEXT_REQUESTER_BOXES_03
	/// The texts whose first letters answer a question with a Yes and a No by the keyboard, Yes then No
	std::u16string _yesLetter;
	std::u16string _noLetter;
	std::u16string _videoChange; ///< HELP_TEXT_DIALOG_VIDEOCHANGE
	std::u16string _back;
	std::u16string _restart;
	/// HELP_TEXT_DIALOG_RESTART_WARNING, asked before the game starts again, and HELP_TEXT_DIALOG_RESTART, told when it
	/// must
	std::u16string _restartQuestion;
	std::u16string _restartNotice;
	/// HELP_TEXT_DIALOG_AERYOUSUREDELETE, with the player's name for its %s
	std::u16string _deleteQuestion;
	std::u16string _newGameQuestion;
	/// The detail when the page opened or the player was last told (the current one is _settings.detail)
	int _detailShown {0};
	/// The detail entry the game runs with, and the change the player made to it, until the game takes it
	int _detailApplied {0};
	std::optional<DetailChange> _detailChange;
	std::array<std::u16string, 5> _detailLabels;
	std::array<std::u16string, 5> _helpLabels;
	std::array<std::u16string, 3> _storyLabels;
	std::array<std::u16string, 4> _toolTipLabels;
	MenuSettings _settings;
	std::optional<MenuMods> _mods;
	/// The Mods page's row texts, by mod (null for a mod past the rows shown), and its switches
	std::vector<StaticText*> _modRows;
	std::vector<CheckBox*> _modBoxes;
	/// The Mods page's list, a row a mod in the folder's order: each row's controls with their tops at row 0, the
	/// first row shown and the list's bar
	struct ModRowControls
	{
		std::vector<std::pair<Control*, DialogRect>> controls;
	};
	std::vector<ModRowControls> _modListRows;
	size_t _modsScroll {0};
	ScrollBar* _modsBar {nullptr};
	/// Shows the list's rows from the first scrolled to, each at its place, the others hidden
	void PlaceModRows();
	void ScrollMods(int64_t first);
	/// The line under the Mods page's rows: what a switch did besides (libraries switched on with a mod, or why a
	/// library stays on)
	StaticText* _modsNotice {nullptr};
	/// The Mods tab's panel: the mod picked, its title and byline, its big picture, its rows of icons,
	/// its lines, its description with its scroll bar and its Settings button (gui::mods_page::DetailOf, PlanPanel)
	size_t _modSelected {0};
	Picture* _modPanelPicture {nullptr};
	StaticText* _modPanelTitle {nullptr};
	StaticText* _modPanelByline {nullptr};
	StaticText* _modPanelNeedsLabel {nullptr};
	StaticText* _modPanelNeededByLabel {nullptr};
	std::vector<ModBadge*> _modPanelNeeds;
	std::vector<ModBadge*> _modPanelNeededBy;
	std::vector<StaticText*> _modPanelLines;
	std::vector<StaticText*> _modPanelDescription;
	ScrollBar* _modDescriptionBar {nullptr};
	std::vector<std::u16string> _modDescriptionRows;
	size_t _modDescriptionFirst {0};
	size_t _modDescriptionShown {0};
	int _modDescriptionTop {0};
	/// each mod's row's status (RefreshModRows) and its sign
	std::vector<mods_page::RowStatus> _modStatuses;
	std::vector<ModBadge*> _modRowMarks;
	/// the panel's controls, hidden while the debug panel shows in their place
	std::vector<Control*> _modPanelControls;
	/// the Debug button, the debug panel's heading, rows, scroll bar and Export button, its rows as wrapped with
	/// their colours, the first shown, and the row each mod's lines start at
	Button* _modsDebug {nullptr};
	bool _modsDebugOpen {false};
	StaticText* _modDebugHeading {nullptr};
	std::vector<StaticText*> _modDebugRows;
	ScrollBar* _modDebugBar {nullptr};
	Button* _modDebugExport {nullptr};
	std::vector<std::u16string> _modDebugText;
	std::vector<std::optional<glm::vec4>> _modDebugTints;
	std::vector<std::optional<size_t>> _modDebugStarts;
	size_t _modDebugFirst {0};
	void FillModsDebug();
	void ScrollModsDebug(int64_t first);
	void ShowModPanel(bool shown);
	/// What the panel shows of a mod, as it is now
	[[nodiscard]] mods_page::ModDetail DetailFor(size_t mod) const;
	/// Shows the description's rows from `first`
	void ScrollModDescription(int64_t first);
	Button* _modPanelSettings {nullptr};
	mods_page::DetailText _modPanelText;
	/// The panel made again for the mod picked, as it is now
	void RefreshModPanel();
	std::array<std::unique_ptr<Dialog>, static_cast<size_t>(Page::_Count)> _pages;
	/// The Game Statistics box, its own page's dialog
	std::unique_ptr<StatisticsBox> _statistics;
	StatisticsSource _statisticsSource;
	VolumeSource _volumeSource;
	Slider* _sfxSlider {nullptr};
	Slider* _musicSlider {nullptr};
	ProfileSource _profileSource;
	/// Set the Options and the Advanced pages' boxes, selectors and slider to show the menu's choices
	std::vector<std::function<void()>> _showOptionsChoices;
	std::vector<std::function<void()>> _showAdvancedChoices;
	/// The options' first tab, outside the temple and inside it
	std::u16string _mainMenuTab;
	std::u16string _worldRoomTab;
	bool _insideTemple {false};
	/// The options page's Quit arrow, hidden inside the temple
	BigButton* _optionsQuit {nullptr};
	List* _controls {nullptr};
	/// The Controls page's actions as they are bound now: the game's control map, the defaults until changed
	std::array<control_bindings::Binding, control_bindings::k_Bindings.size()> _bindings {control_bindings::k_Bindings};
	/// The Controls page's action last clicked, the first as the page shows
	size_t _pickedControl {0};
	/// The action being bound anew, while its box is up, and the key and the button pressed for it so far
	struct Redefine
	{
		size_t action {0};
		uint8_t key {0};
		uint8_t modifier {0};
		control_bindings::Mouse mouse {control_bindings::Mouse::None};
	};
	std::optional<Redefine> _redefine;
	/// Whether the last input taken for a binding was a mouse button, which the box's OK binds, rather than a key; kept
	/// from one binding to the next, as the game keeps it
	bool _redefineByMouse {false};
	CheckBox* _creatureHelpBox {nullptr};
	List* _players {nullptr};
	EditBox* _creatureNameBox {nullptr};
	SymbolPicture* _symbolPicture {nullptr};
	BigButton* _playersBack {nullptr};
	std::array<BigButton*, 4> _playerButtons {};
	std::vector<std::u16string> _playerNames;
	std::optional<size_t> _currentPlayer;
	/// The profile the game was started as, by its name, and its place in the list
	std::u16string _originalName;
	std::optional<size_t> _originalPlayer;
	/// The profile the game was started as was deleted: leaving the page starts the game again
	bool _mustRestart {false};
	bool _tattooAvailable {false};
	std::optional<size_t> _pickedPlayer;
	std::u16string _playerToDelete;
	std::optional<PlayerEdits> _playerEdits;
	/// The wheel's mice on the Controls page turn over
	std::vector<std::pair<size_t, bool>> _wheelMice;
	float _wheelTime {0.0f};

	Page _page {Page::Main};
	bool _open {false};
	/// The page shown and the one fading out under it
	BoxFades<Page> _fades;
	std::optional<size_t> _settingsMod;
	/// The item each list setting's page shows, by the list's name, kept while the menu lives
	std::map<std::string, size_t, std::less<>> _settingsListItems;
	/// The settings page's preview: its box, its list and its items' names, and how long it has been shown
	struct SettingsPreview
	{
		PreviewBox* box {nullptr};
		std::string list;
		std::vector<std::string> items;
		float seconds {0.0f};
	};
	std::optional<SettingsPreview> _settingsPreview;
	/// The object panels' search, folded groups and first row by list, kept while the page is made again; the panel
	/// shown, its rows' refresh and scroll, and its picked item's flat picture played
	struct ObjectPanelState
	{
		std::u16string search;
		std::vector<bool> folded;
		size_t first {0};
		/// a strip's picture picked, of the item picked
		size_t picture {0};
	};
	std::map<std::string, ObjectPanelState, std::less<>> _objectPanels;
	struct ShownObjectPanel
	{
		std::string list;
		std::function<void()> refresh;
		std::function<void(int64_t)> scroll;
		std::vector<std::u16string> rowTexts;
		Picture* picture {nullptr};
		float seconds {0.0f};
		bool strip {false};
		/// a strip's picked picture's lines: its file, its words, where they come from, whether it was edited
		std::vector<std::u16string> lines;
	};
	std::shared_ptr<ShownObjectPanel> _shownObjects;
	/// Makes a list's object panel on its settings page from `top` (the list's picker's row), its fields by `addField`
	void AddObjectPanel(Dialog& page, size_t index, const mods_page::SettingsList& list, const MenuMods::Mod::Objects& objects,
	                    int top, const std::function<std::vector<Control*>(size_t, int, bool, bool)>& addField);
	/// The mod's settings page shown and its count
	size_t _settingsPage {0};
	size_t _settingsPageCount {1};
	/// A settings page asked for by Previous or Next: the mod and the page, made at the next Update
	std::optional<std::pair<size_t, size_t>> _settingsPageWanted;
	std::optional<Question> _question;
	Action _action {Action::None};
	bool _clicked {false};
	bool _answered {false};
	std::optional<Page> _pageAfterTell;                  ///< The page the VIDEOCHANGE answer goes to (or Back's hide)
	PageSwitch _switchAfterTell {PageSwitch::CrossFade}; ///< How: a kept tab replaces, Back's hide fades
	bool _settingsChanged {false};
	bool _pushScrollChanged {false};
	bool _optionsLeft {false};
	bool _profileShown {false};
	bool _controlsLeft {false};
};

} // namespace openblack::gui
