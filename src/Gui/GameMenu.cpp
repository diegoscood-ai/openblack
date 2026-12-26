/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "GameMenu.h"

#include <cmath>
#include <cstddef>

#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <SDL_keycode.h>

#include "ControlBindings.h"
#include "ControlRebind.h"
#include "DialogKeyRules.h"
#include "GameFont.h"
#include "Input/DirectInputKeys.h"
#include "ModsPage.h"
#include "ObjectPanel.h"
#include "StatisticsBox.h"
#include "TextDatabase.h"
#include "Visual/DetailLevel.h"

using namespace openblack::gui;

namespace
{
using Look = BigButton::Look;
/// The help texts whose first letters answer a question with a Yes and a No by the keyboard
constexpr uint32_t k_YesLetterText = 6642;
constexpr uint32_t k_NoLetterText = 6641;
using LabelSide = BigButton::LabelSide;
using Layout = StaticText::Layout;
constexpr auto k_Big = DialogPainter::k_BigTextSize;
/// The mid text size (22, one more when bigger text is needed): a call, the language is read once the file system exists
int Mid()
{
	return DialogPainter::MidTextSize();
}

// A question dims the box behind it over half a second
constexpr float k_FadeInSeconds = 0.5f;

// The first page's buttons
constexpr int k_ButtonLeft = 180;
constexpr int k_ButtonWidth = 440;
constexpr int k_ButtonHeight = 70;
constexpr int k_FirstButtonTop = 145;
constexpr int k_ButtonSpacing = 80;
// In a skirmish the first page's buttons are bigger and further apart
constexpr int k_SkirmishButtonHeight = 80;
constexpr int k_SkirmishFirstButtonTop = 150;
constexpr int k_SkirmishButtonSpacing = 100;

// The options' pages: Back at the bottom left, 40 pixel arrows
constexpr glm::ivec2 k_BackPosition {30, 530};
constexpr int k_BackSize = 40;
// The selectors: a 200 x 30 button at x 300 between a left and a right 32 pixel arrow at x 260 / 508, one higher
constexpr int k_SelectorLeft = 300;
constexpr int k_SelectorWidth = 200;
constexpr int k_SelectorHeight = 30;
constexpr int k_SelectorLeftArrow = 260;
constexpr int k_SelectorRightArrow = 508;
constexpr int k_ArrowSize = 32;
constexpr int k_CheckBoxTop = 450;
// The Mods page: a row a mod, its preview at x 60, its switch's square at x 104 and its line beside it, eight rows from
// y 120
constexpr int k_ModFirstTop = 120;
constexpr int k_ModRowSpacing = 48;
constexpr int k_ModPreviewLeft = 60;
constexpr int k_ModRowHeight = 32;
// the Mods tab's list: rows of 48 (the pictures half as big again as the settings' rows, the user's of 2026-12-15),
// 64 apart, six shown
constexpr size_t k_ModListRows = 6;
constexpr int k_ModListRowHeight = 48;
constexpr int k_ModListRowSpacing = 64;
constexpr int k_ModListBoxLeft = 116;
constexpr int k_ModListTextLeft = 152;
constexpr int k_ModBoxSide = 25;
// a row's status sign's side, at the row's right end; the Debug button at the bottom right of the list
constexpr int k_ModSignSide = 22;
constexpr DialogRect k_ModsDebugRect {.min = {300, 530}, .max = {430, 562}};
// A mod's settings page: a row a setting, its label at x 60 and its control at x 420; a set's kind (k_ModSdkSet) and
// a section's heading's (k_ModSdkHeading)
constexpr int k_SetKind = 3;
constexpr int k_HeadingKind = 5;
// A mod's settings' pages: Previous at the bottom, a third across, Next at the bottom right as the options' Quit
constexpr glm::ivec2 k_PreviousPagePosition {300, 530};
constexpr glm::ivec2 k_NextPagePosition {730, 530};
// the settings page's rows end above these buttons (gui::mods_page::k_SettingsBottom)
static_assert(k_BackPosition.y == openblack::gui::mods_page::k_PageButtonsTop &&
              k_PreviousPagePosition.y == openblack::gui::mods_page::k_PageButtonsTop &&
              k_NextPagePosition.y == openblack::gui::mods_page::k_PageButtonsTop);
static_assert(k_ModFirstTop == openblack::gui::mods_page::k_SettingsTop &&
              k_ModRowSpacing == openblack::gui::mods_page::k_SettingsRowSpacing);
constexpr int k_SettingLabelLeft = 60;
// a set's boxes start just past the labels' column
constexpr int k_SetLeft = k_SettingLabelLeft + openblack::gui::mods_page::k_SetIndent;
constexpr int k_SettingControlLeft = 420;
// The Mods tab's place among the main menu's tabs: the fourth, which the original draws without a label
constexpr size_t k_ModsTab = 3;

constexpr std::array k_DetailTexts = {"HELP_TEXT_DIALOG_DETAIL_00", "HELP_TEXT_DIALOG_DETAIL_01", "HELP_TEXT_DIALOG_DETAIL_02",
                                      "HELP_TEXT_DIALOG_DETAIL_03", "HELP_TEXT_DIALOG_DETAIL_04"};
constexpr std::array k_HelpTexts = {"HELP_TEXT_DIALOG_NOHELP", "HELP_TEXT_DIALOG_LOWHELP", "HELP_TEXT_DIALOG_MIDDLEHELP",
                                    "HELP_TEXT_DIALOG_HIGHHELP", "HELP_TEXT_DIALOG_ALLHELP"};
constexpr std::array k_StoryTexts = {"HELP_TEXT_DIALOG_NOTEXT", "HELP_TEXT_DIALOG_STORYTEXT", "HELP_TEXT_DIALOG_ALLTEXT"};
constexpr std::array k_ToolTipTexts = {"HELP_TEXT_DIALOG_NOTOOLTIPS", "HELP_TEXT_DIALOG_MINIMUMTOOLTIPS",
                                       "HELP_TEXT_DIALOG_INTELLIGENTNOTOOLTIPS", "HELP_TEXT_DIALOG_ALLTOOLTIPS"};

using control_bindings::k_Bindings;
using control_bindings::KeyText;
using control_bindings::Mouse;
using control_bindings::MouseTextName;

/// The mice pictures for a wheel mouse: the third row of data/textures/mousehelp.raw, the left button the mirrored
/// right one. The wheel turns over the fourth row.
constexpr int k_MouseRow = 2;
std::optional<std::pair<int, bool>> MouseCell(Mouse mouse)
{
	switch (mouse)
	{
	case Mouse::Left:
		return std::pair((k_MouseRow * 4) + 1, true);
	case Mouse::Right:
		return std::pair((k_MouseRow * 4) + 1, false);
	case Mouse::Both:
		return std::pair((k_MouseRow * 4) + 2, false);
	case Mouse::Middle:
		return std::pair((k_MouseRow * 4) + 3, false);
	case Mouse::WheelUp:
	case Mouse::WheelDown:
		return std::pair(11, false);
	default:
		return std::nullopt;
	}
}
} // namespace

openblack::player_profiles::Settings openblack::gui::ToProfileSettings(const MenuSettings& settings)
{
	return {.toolTips = settings.toolTips,
	        .storyText = settings.storyText,
	        .helpLevel = settings.helpLevel,
	        .creatureHelp = settings.creatureHelp,
	        .readSpeed = settings.helpTextSpeed,
	        .textFromBottom = settings.textFromBottom,
	        .leftHanded = settings.leftHandedHand,
	        .pushScrolling = settings.pushScrolling,
	        .autoSave = settings.autoSave};
}

void openblack::gui::TakeProfileSettings(MenuSettings& settings, const openblack::player_profiles::Settings& kept)
{
	// The tooltip level's selector: none, minimum, intelligent and all, a negative level 400 up
	constexpr int32_t k_ToolTipLevels = 4;
	constexpr int32_t k_ToolTipNegativeOffset = 400;
	settings.toolTips = OptionsIndex(kept.toolTips, k_ToolTipLevels, k_ToolTipNegativeOffset);
	// The story text's: no text, the important texts and all, a negative value 300 up
	constexpr int32_t k_StoryTextChoices = 3;
	constexpr int32_t k_StoryTextNegativeOffset = 300;
	settings.storyText = OptionsIndex(kept.storyText, k_StoryTextChoices, k_StoryTextNegativeOffset);
	// The help level's: no help up to all help, a negative level 500 up. Below -500 the original's own place is still
	// negative and its label is read from outside its list, which can't be reproduced: the place is wrapped as the
	// others are, so the selector always shows one of its five
	constexpr int32_t k_HelpLevels = 5;
	constexpr int32_t k_HelpLevelNegativeOffset = 500;
	settings.helpLevel = OptionsIndex(kept.helpLevel, k_HelpLevels, k_HelpLevelNegativeOffset);
	settings.creatureHelp = kept.creatureHelp;
	settings.helpTextSpeed = kept.readSpeed;
	settings.textFromBottom = kept.textFromBottom;
	settings.leftHandedHand = kept.leftHanded;
	settings.pushScrolling = kept.pushScrolling;
	settings.autoSave = kept.autoSave;
}

std::u16string openblack::gui::MenuModLabel(std::u16string_view name, std::u16string_view version, std::u16string_view author)
{
	std::u16string label(name);
	if (!version.empty())
	{
		label.append(u" ").append(version);
	}
	if (!author.empty())
	{
		label.append(u" (").append(author).append(u")");
	}
	return label;
}

GameMenu::GameMenu(const TextDatabase& texts, const GameFont& font, std::u16string_view playerName, MenuSettings settings,
                   std::optional<MenuMods> mods)
    : _texts(texts)
    , _font(font)
    , _playerName(playerName)
    , _leaveSkirmishLabel(texts.Get("HELP_TEXT_DIALOG_ADDITION_170"))
    , _leaveSkirmishQuestion(texts.Get("HELP_TEXT_DIALOG_ADDITION_167"))
    , _yes(texts.Get("HELP_TEXT_REQUESTER_BOXES_01"))
    , _no(texts.Get("HELP_TEXT_REQUESTER_BOXES_02"))
    , _quitQuestion(texts.Get("HELP_TEXT_DIALOG_QUIT_QUESTION"))
    , _quitGameQuestion(texts.Get("HELP_TEXT_DIALOG_AREYOUSUREQUIT"))
    , _accept(texts.Get("HELP_TEXT_REQUESTER_BOXES_04"))
    , _cancel(texts.Get("HELP_TEXT_REQUESTER_BOXES_03"))
    , _yesLetter(texts.GetHelpText(k_YesLetterText).text)
    , _noLetter(texts.GetHelpText(k_NoLetterText).text)
    , _videoChange(texts.Get("HELP_TEXT_DIALOG_VIDEOCHANGE"))
    , _back(texts.Get("HELP_TEXT_DIALOG_BACK"))
    , _restart(texts.Get("HELP_TEXT_FRONT_END_12"))
    , _restartQuestion(texts.Get("HELP_TEXT_DIALOG_RESTART_WARNING"))
    , _restartNotice(texts.Get("HELP_TEXT_DIALOG_RESTART"))
    , _deleteQuestion(texts.Get("HELP_TEXT_DIALOG_AERYOUSUREDELETE"))
    , _newGameQuestion(texts.Get("HELP_TEXT_DIALOG_ADDITION_20"))
    , _settings(std::move(settings))
    , _mods(std::move(mods))
{
	const auto read = [&texts](auto& labels, const auto& names) {
		for (size_t i = 0; i < labels.size(); ++i)
		{
			labels.at(i) = texts.Get(names.at(i));
		}
	};
	read(_detailLabels, k_DetailTexts);
	read(_helpLabels, k_HelpTexts);
	read(_storyLabels, k_StoryTexts);
	read(_toolTipLabels, k_ToolTipTexts);
	_settings.detail = std::clamp(_settings.detail, 0, static_cast<int>(_detailLabels.size()) - 1);
	_detailShown = _settings.detail;
	_detailApplied = _settings.detail;
	_settings.helpLevel = std::clamp(_settings.helpLevel, 0, static_cast<int>(_helpLabels.size()) - 1);
	_settings.storyText = std::clamp(_settings.storyText, 0, static_cast<int>(_storyLabels.size()) - 1);
	_settings.toolTips = std::clamp(_settings.toolTips, 0, static_cast<int>(_toolTipLabels.size()) - 1);
	if (_settings.creatureName.empty())
	{
		_settings.creatureName = _playerName;
	}
	_mainMenuTab = texts.Get("HELP_TEXT_DIALOG_ADDITION_88");
	_worldRoomTab = texts.Get("HELP_TEXT_ROOM_WORLD_TITLE");

	BuildMain(texts);
	BuildOptions(texts);
	BuildPlayers(texts);
	BuildAdvanced(texts);
	BuildControls(texts);
	if (_mods)
	{
		BuildMods(texts);
	}
	// The Game Statistics box's first tab and its Back arrow return to the main menu
	_statistics = std::make_unique<StatisticsBox>(texts, font, [this] { ShowPage(Page::Main, PageSwitch::CrossFade); });
}

GameMenu::~GameMenu() = default;

DialogRect GameMenu::GetButtonRect(size_t index)
{
	const auto top = k_FirstButtonTop + (k_ButtonSpacing * static_cast<int>(index));
	return {.min = {k_ButtonLeft, top}, .max = {k_ButtonLeft + k_ButtonWidth, top + k_ButtonHeight}};
}

std::vector<Dialog::Tab> GameMenu::OptionsTabs(const TextDatabase& texts, Page selected)
{
	// Main Menu, Options, Players, Advanced and Controls. Inside the temple the first is the World Room, which hides the
	// options without showing the main menu.
	(void)selected;
	return {
	    {.label = std::u16string(texts.Get("HELP_TEXT_DIALOG_ADDITION_88")),
	     .onSelect =
	         [this] {
		         if (_insideTemple)
		         {
			         if (!AskToRestartFirst(Page::Main))
			         {
				         Close();
			         }
		         }
		         else
		         {
			         SelectOptionsTab(Page::Main);
		         }
	         }},
	    {.label = std::u16string(texts.Get("HELP_TEXT_DIALOG_OPTIONS")),
	     .onSelect = [this] { SelectOptionsTab(Page::Options); }},
	    {.label = std::u16string(texts.Get("HELP_TEXT_DIALOG_PLAYERLIST")),
	     .onSelect = [this] { SelectOptionsTab(Page::Players); }},
	    {.label = std::u16string(texts.Get("HELP_TEXT_FRONT_END_06")),
	     .onSelect = [this] { SelectOptionsTab(Page::Advanced); }},
	    {.label = std::u16string(texts.Get("HELP_TEXT_DIALOG_CONTROLOPTIONS")),
	     .onSelect = [this] { SelectOptionsTab(Page::Controls); }},
	};
}

std::unique_ptr<Dialog> GameMenu::MakeOptionsPage(const TextDatabase& texts, Page page)
{
	return std::make_unique<Dialog>(OptionsTabs(texts, page), static_cast<size_t>(page));
}

std::vector<Dialog::Tab> GameMenu::MainTabs(const TextDatabase& texts)
{
	// 0 HELP_TEXT_DIALOG_ADDITION_88, 1 HELP_TEXT_PAUSE_STATS_151, 2 the conditions page's tab, 3 and 4 without a label.
	// The third tab is named (the multiplayer database's HELP_TEXT_MULTIPLAYER_MAIN_TAB) only in a network game, which
	// openblack does not play: as the game starts a land it empties the label and sets it only for a network game, and
	// the tab is drawn and taken without one. the third tab does nothing yet
	std::vector<Dialog::Tab> tabs {
	    {.label = std::u16string(texts.Get("HELP_TEXT_DIALOG_ADDITION_88")),
	     .onSelect = [this] { ShowPage(Page::Main, PageSwitch::CrossFade); }},
	    {.label = std::u16string(texts.Get("HELP_TEXT_PAUSE_STATS_151")), .onSelect = [this] { OpenStatistics(); }},
	    {.label = std::u16string(), .onSelect = {}},
	};
	// With the mods, the fourth tab, which the original draws without a label, is the Mods page's (the user's choice
	// of 2026-12-10; the game has no text for it)
	if (_mods)
	{
		tabs.push_back({.label = u"Mods", .onSelect = [this] { ShowPage(Page::Mods, PageSwitch::CrossFade); }});
	}
	return tabs;
}

const std::vector<MenuMods::Mod>& GameMenu::GetMods() const
{
	static const std::vector<MenuMods::Mod> k_None;
	return _mods ? _mods->mods : k_None;
}

std::u16string GameMenu::GetModsNotice() const
{
	return _modsNotice != nullptr ? _modsNotice->text : std::u16string {};
}

std::optional<std::pair<std::u16string, bool>> GameMenu::GetModRow(size_t mod) const
{
	if (mod >= _modRows.size() || _modRows.at(mod) == nullptr)
	{
		return std::nullopt;
	}
	return std::pair {_modRows.at(mod)->text, _modRows.at(mod)->greyed};
}

bool GameMenu::IsModRowShown(size_t mod) const
{
	return mod < _modBoxes.size() && _modBoxes.at(mod) != nullptr && _modBoxes.at(mod)->visible;
}

void GameMenu::PlaceModRows()
{
	const size_t count = _modListRows.size();
	_modsScroll = mods_page::ClampScroll(static_cast<int64_t>(_modsScroll), count, k_ModListRows);
	const auto range = mods_page::ShownRows(count, k_ModListRows, static_cast<int64_t>(_modsScroll));
	for (auto& row : _modListRows)
	{
		for (auto& [control, at] : row.controls)
		{
			control->visible = false;
		}
	}
	for (size_t place = range.first; place < range.end; ++place)
	{
		const int down = static_cast<int>(place - range.first) * k_ModListRowSpacing;
		auto& row = _modListRows.at(place);
		for (auto& [control, at] : row.controls)
		{
			control->rect = {.min = {at.min.x, at.min.y + down}, .max = {at.max.x, at.max.y + down}};
			control->visible = true;
		}
		// a switched-off mod's row has no sign
		if (place < _modRowMarks.size() && _modRowMarks[place] != nullptr)
		{
			_modRowMarks[place]->visible = _modRowMarks[place]->sign != ModBadge::Sign::None;
		}
	}
	if (_modsBar != nullptr)
	{
		_modsBar->SetRows(count, _modsScroll);
		_modsBar->visible = count > k_ModListRows;
	}
	// the line of what a switch did, under the rows shown
	if (_modsNotice != nullptr)
	{
		const int noticeTop = k_ModFirstTop + (static_cast<int>(range.end - range.first) * k_ModListRowSpacing);
		_modsNotice->rect = {.min = {k_ModPreviewLeft, noticeTop},
		                     .max = {mods_page::k_TabLayout.listRight, noticeTop + k_ModRowHeight}};
	}
}

void GameMenu::ScrollMods(int64_t first)
{
	_modsScroll = mods_page::ClampScroll(first, _modListRows.size(), k_ModListRows);
	PlaceModRows();
}

mods_page::RowStatus GameMenu::GetModStatus(size_t mod) const
{
	return mod < _modStatuses.size() ? _modStatuses[mod] : mods_page::RowStatus {};
}

void GameMenu::ShowModPanel(bool shown)
{
	for (auto* control : _modPanelControls)
	{
		control->visible = shown;
	}
	if (shown)
	{
		RefreshModPanel();
	}
}

void GameMenu::ToggleModsDebug(std::optional<size_t> mod)
{
	if (!_mods || _modDebugHeading == nullptr)
	{
		return;
	}
	// a sign's click opens it at its mod's lines, or keeps it open there
	_modsDebugOpen = !_modsDebugOpen || mod.has_value();
	_modDebugHeading->visible = _modsDebugOpen;
	_modDebugExport->visible = _modsDebugOpen;
	ShowModPanel(!_modsDebugOpen);
	if (!_modsDebugOpen)
	{
		for (auto* row : _modDebugRows)
		{
			row->visible = false;
		}
		_modDebugBar->visible = false;
		return;
	}
	FillModsDebug();
	size_t first = 0;
	if (mod.has_value() && *mod < _modDebugStarts.size() && _modDebugStarts[*mod].has_value())
	{
		first = *_modDebugStarts[*mod];
	}
	ScrollModsDebug(static_cast<int64_t>(first));
}

void GameMenu::FillModsDebug()
{
	// the groups: each mod's status and lines in the list's order, then the loader's own
	const auto& mods = _mods->mods;
	std::vector<mods_page::DebugGroup> groups;
	for (size_t i = 0; i < mods.size(); ++i)
	{
		groups.push_back({.name = mods[i].name,
		                  .status = GetModStatus(i),
		                  .lines = _mods->linesOf ? _mods->linesOf(i) : std::vector<mod_log::Line> {}});
	}
	groups.push_back(
	    {.name = u"ModLoader", .lines = _mods->linesOf ? _mods->linesOf(std::nullopt) : std::vector<mod_log::Line> {}});
	const auto entries = mods_page::DebugEntriesOf(groups);
	// each entry wrapped to the panel's width, a line's further rows indented
	const auto& layout = mods_page::k_TabLayout;
	_modDebugText.clear();
	_modDebugTints.clear();
	_modDebugStarts.assign(mods.size(), std::nullopt);
	if (entries.empty())
	{
		_modDebugText.emplace_back(mods_page::WordsOf(mods_page::Words::DebugNothing, _mods->language));
		_modDebugTints.emplace_back(std::nullopt);
	}
	for (const auto& entry : entries)
	{
		if (entry.heading && entry.group < mods.size())
		{
			_modDebugStarts[entry.group] = _modDebugText.size();
		}
		const auto tint = entry.heading                                ? std::optional<glm::vec4>()
		                  : entry.severity == mod_log::Severity::Error ? std::optional(glm::vec4(1.0f, 0.45f, 0.4f, 1.0f))
		                                                               : std::optional(glm::vec4(1.0f, 0.85f, 0.3f, 1.0f));
		// a line's rows indented under its mod's name, its further rows more
		bool firstRow = true;
		for (const auto row : _font.Wrap(entry.text, static_cast<float>(layout.textSize),
		                                 static_cast<float>(layout.panelRight - layout.panelLeft - 24)))
		{
			_modDebugText.push_back(std::u16string(entry.heading ? u"" : firstRow ? u"  " : u"      ").append(row));
			_modDebugTints.push_back(tint);
			firstRow = false;
		}
	}
}

void GameMenu::ScrollModsDebug(int64_t first)
{
	const size_t shown = _modDebugRows.size();
	_modDebugFirst = mods_page::ClampDescription(first, _modDebugText.size(), shown);
	for (size_t n = 0; n < shown; ++n)
	{
		auto& row = *_modDebugRows[n];
		const auto at = n + _modDebugFirst;
		row.visible = _modsDebugOpen && at < _modDebugText.size();
		row.text = row.visible ? _modDebugText[at] : std::u16string {};
		row.tint = row.visible ? _modDebugTints[at] : std::nullopt;
	}
	_modDebugBar->visible = _modsDebugOpen && _modDebugText.size() > shown;
	_modDebugBar->SetRows(_modDebugText.size(), _modDebugFirst);
}

void GameMenu::ExportModsReport()
{
	if (!_mods || !_mods->onExport)
	{
		return;
	}
	const auto written = _mods->onExport();
	_modsNotice->text = written.empty()
	                        ? std::u16string {}
	                        : std::u16string(mods_page::WordsOf(mods_page::Words::Exported, _mods->language)).append(written);
}

void GameMenu::Wheel(glm::ivec2 point, int steps)
{
	if (_open && _page == Page::ModSettings && _shownObjects && point.x < 270)
	{
		_shownObjects->scroll(static_cast<int64_t>(_objectPanels[_shownObjects->list].first) - steps);
		return;
	}
	if (_open && _page == Page::Mods && _mods)
	{
		// over the debug panel, it scrolls it; over the panel's description, the description
		const auto& layout = mods_page::k_TabLayout;
		if (_modsDebugOpen && point.x >= layout.panelLeft)
		{
			ScrollModsDebug(static_cast<int64_t>(_modDebugFirst) - steps);
			return;
		}
		if (point.x >= layout.panelLeft && point.y >= _modDescriptionTop && _modDescriptionShown > 0 &&
		    point.y < _modDescriptionTop + (static_cast<int>(_modDescriptionShown) * layout.lineSpacing))
		{
			ScrollModDescription(static_cast<int64_t>(_modDescriptionFirst) - steps);
			return;
		}
		ScrollMods(static_cast<int64_t>(_modsScroll) - steps);
	}
}

void GameMenu::SwitchMod(size_t index, bool on, CheckBox& box)
{
	auto& mods = _mods->mods;
	auto& entry = mods.at(index);
	_modsNotice->text.clear();
	// a library stays on while a mod switched on requires it
	if (!on && entry.library)
	{
		const auto needing = std::ranges::find_if(mods, [index](const MenuMods::Mod& other) {
			return other.enabled && std::ranges::find(other.required, index) != other.required.end();
		});
		if (needing != mods.end())
		{
			box.SetChecked(true);
			_modsNotice->text =
			    entry.name + std::u16string(mods_page::WordsOf(mods_page::Words::IsALibraryThat, _mods->language)) +
			    needing->name + std::u16string(mods_page::WordsOf(mods_page::Words::NeedsSwitchThatOff, _mods->language));
			return;
		}
	}
	if (!_mods->onSwitch || !_mods->onSwitch(index, on))
	{
		box.SetChecked(entry.enabled);
		return;
	}
	entry.enabled = on;
	// a mod switched on switches on the libraries it requires, and theirs
	if (on)
	{
		std::vector<std::u16string> also;
		std::vector<size_t> pending = entry.required;
		while (!pending.empty())
		{
			const auto next = pending.back();
			pending.pop_back();
			if (next >= mods.size() || mods.at(next).enabled || !mods.at(next).library)
			{
				continue;
			}
			if (_mods->onSwitch(next, true))
			{
				mods.at(next).enabled = true;
				if (_modBoxes.at(next) != nullptr)
				{
					_modBoxes.at(next)->SetChecked(true);
				}
				also.push_back(mods.at(next).name);
				pending.insert(pending.end(), mods.at(next).required.begin(), mods.at(next).required.end());
			}
		}
		if (!also.empty())
		{
			auto& text = _modsNotice->text;
			text = std::u16string(mods_page::WordsOf(mods_page::Words::AlsoSwitchedOn, _mods->language)) + entry.name + u": ";
			for (size_t i = 0; i < also.size(); ++i)
			{
				text.append(i == 0 ? u"" : u", ").append(also[i]);
			}
		}
	}
	// the mods that require it show their sign at once
	RefreshModRows();
}

void GameMenu::RefreshModRows()
{
	if (!_mods)
	{
		return;
	}
	const auto& mods = _mods->mods;
	std::vector<std::vector<size_t>> required;
	std::vector<bool> enabled;
	for (const auto& mod : mods)
	{
		required.push_back(mod.required);
		enabled.push_back(mod.enabled);
	}
	const auto blocked = mods_page::BlockedBy(required, enabled);
	for (size_t i = 0; i < mods.size() && i < _modRows.size(); ++i)
	{
		auto* row = _modRows.at(i);
		if (row == nullptr)
		{
			continue;
		}
		const auto& mod = mods.at(i);
		// its name alone, with a mark for a conflict; its status in its sign, why in the sign's tooltip; the rest is
		// in the panel (RefreshModPanel)
		const auto blocker = blocked.at(i);
		auto& status = _modStatuses.at(i);
		const bool playPending = std::ranges::any_of(mod.settings, [](const MenuMods::Setting& setting) {
			return setting.play && setting.running.has_value() && *setting.running != setting.value;
		});
		status = mods_page::RowStatusOf(mod.enabled, mod.active,
		                                blocker.has_value() ? std::optional<std::u16string_view>(mods.at(*blocker).name)
		                                                    : std::nullopt,
		                                mod.refused, mod.error, mod.hookStopped, playPending, _mods->language);
		row->text = mods_page::ListRowOf(mod.name, !mod.conflict.empty(), _mods->language);
		// the mod picked for the panel shows as a highlight behind its name
		row->highlight = i == _modSelected;
		// a switched-off mod dimmed; an error's row red, a restart's yellow, its name and a band behind it
		row->greyed = !mod.enabled;
		const auto colours = mods_page::RowColoursOf(status.status);
		row->tint = colours.text;
		row->band = colours.band;
		if (auto* sign = i < _modRowMarks.size() ? _modRowMarks[i] : nullptr; sign != nullptr)
		{
			sign->sign = status.status == mod_log::Status::Error ? ModBadge::Sign::Stop
			             : status.status == mod_log::Status::Restart || status.status == mod_log::Status::Warning
			                 ? ModBadge::Sign::Warning
			             : status.status == mod_log::Status::Ok ? ModBadge::Sign::Ok
			                                                    : ModBadge::Sign::None;
			sign->tooltip = status.reason;
			const bool troubled = sign->sign == ModBadge::Sign::Stop || sign->sign == ModBadge::Sign::Warning;
			sign->onClick = troubled ? std::function<void()>([this, i] { ToggleModsDebug(i); }) : nullptr;
		}
	}
	// the Debug button: always in debug mode, else while a mod has an error or waits for a restart
	if (_modsDebug != nullptr)
	{
		_modsDebug->visible = mods_page::ShowsDebugButton(_mods->debugMode, _modStatuses);
		if (!_modsDebug->visible && _modsDebugOpen)
		{
			ToggleModsDebug();
		}
	}
	PlaceModRows();
	RefreshModPanel();
}

void GameMenu::SelectMod(size_t mod)
{
	if (!_mods || mod >= _mods->mods.size())
	{
		return;
	}
	_modSelected = mod;
	RefreshModRows();
}

mods_page::DetailText GameMenu::GetModPanel() const
{
	return _modPanelText;
}

std::optional<DialogRect> GameMenu::GetModPanelIcon(bool neededBy, size_t n) const
{
	const auto& icons = neededBy ? _modPanelNeededBy : _modPanelNeeds;
	if (n >= icons.size() || !icons[n]->visible)
	{
		return std::nullopt;
	}
	return icons[n]->rect;
}

mods_page::ModDetail GameMenu::DetailFor(size_t index) const
{
	const auto& mods = _mods->mods;
	const auto& mod = mods.at(index);
	mods_page::ModDetail detail {.name = mod.name,
	                             .version = mod.version,
	                             .author = mod.author,
	                             .description = mod.description,
	                             .online = mod.online,
	                             .onlineGiven = mod.onlineGiven,
	                             .conflict = mod.conflict};
	for (const auto required : mod.required)
	{
		if (required < mods.size())
		{
			detail.needs.push_back(mods.at(required).name);
		}
	}
	for (size_t other = 0; other < mods.size(); ++other)
	{
		if (std::ranges::find(mods.at(other).required, index) != mods.at(other).required.end())
		{
			detail.neededBy.push_back(mods.at(other).name);
		}
	}
	return detail;
}

void GameMenu::RefreshModPanel()
{
	if (!_mods || _modSelected >= _mods->mods.size())
	{
		return;
	}
	const auto& mods = _mods->mods;
	const auto& mod = mods.at(_modSelected);
	auto detail = DetailFor(_modSelected);
	// why it cannot run: a mod it needs that is off or cannot run, else the load order's refusal
	std::vector<std::vector<size_t>> required;
	std::vector<bool> enabled;
	for (const auto& one : mods)
	{
		required.push_back(one.required);
		enabled.push_back(one.enabled);
	}
	const auto blocked = mods_page::BlockedBy(required, enabled);
	if (const auto blocker = blocked.at(_modSelected); blocker.has_value())
	{
		detail.broken =
		    std::u16string(mods.at(*blocker).name)
		        .append(!mods.at(*blocker).enabled ? mods_page::WordsOf(mods_page::Words::SwitchedOff, _mods->language)
		                                           : mods_page::WordsOf(mods_page::Words::CannotRun, _mods->language));
	}
	else
	{
		detail.broken = mod.refused;
	}
	if (_mods->costOf)
	{
		detail.cost = _mods->costOf(_modSelected);
	}
	if (_mods->leftOutOf)
	{
		detail.leftOut = _mods->leftOutOf(_modSelected);
	}
	_modPanelText = mods_page::DetailOf(detail, _mods->language);
	if (_modPanelPicture == nullptr)
	{
		return;
	}
	const auto& layout = mods_page::k_TabLayout;
	// the mods it needs and that need it, by index, in the panel's order
	std::vector<size_t> needed(mod.required.begin(), mod.required.end());
	std::erase_if(needed, [&mods](size_t other) { return other >= mods.size(); });
	std::vector<size_t> neededBy;
	for (size_t other = 0; other < mods.size(); ++other)
	{
		if (std::ranges::find(mods.at(other).required, _modSelected) != mods.at(other).required.end())
		{
			neededBy.push_back(other);
		}
	}
	const auto plan = mods_page::PlanPanel(needed.size(), neededBy.size(), _modPanelText.lines.size());
	_modPanelTitle->text = _modPanelText.title;
	_modPanelByline->text = _modPanelText.byline;
	_modPanelByline->rect = {.min = {layout.panelLeft, plan.bylineTop},
	                         .max = {layout.panelRight, plan.bylineTop + layout.bylineSize}};
	_modPanelPicture->SetPicture(mod.preview);
	_modPanelPicture->rect = {.min = {plan.pictureLeft, plan.pictureTop},
	                          .max = {plan.pictureLeft + layout.pictureSide, plan.pictureTop + layout.pictureSide}};
	// the icons: each mod's picture, its name in the tooltip, crossed when it cannot run; a click picks it
	const auto placeIcons = [&](std::vector<ModBadge*>& icons, const std::vector<glm::ivec2>& places,
	                            const std::vector<size_t>& which, StaticText& label, std::optional<int> labelTop,
	                            const std::u16string& words) {
		label.visible = labelTop.has_value();
		label.text = words;
		if (labelTop.has_value())
		{
			label.rect = {.min = {layout.panelLeft, *labelTop},
			              .max = {layout.panelLeft + layout.iconLabelWidth - 4, *labelTop + layout.iconSide}};
		}
		for (size_t n = 0; n < icons.size(); ++n)
		{
			auto& icon = *icons[n];
			icon.visible = n < places.size() && n < which.size();
			if (!icon.visible)
			{
				icon.onClick = nullptr;
				continue;
			}
			const auto other = which[n];
			icon.rect = {.min = places[n], .max = places[n] + layout.iconSide};
			icon.picture = mods.at(other).preview;
			icon.colour = glm::vec4(0.3f, 0.3f, 0.3f, 1.0f);
			icon.crossed = blocked.at(other).has_value() || !mods.at(other).refused.empty() || !mods.at(other).enabled;
			icon.tooltip = mods.at(other).name;
			icon.onClick = [this, other] { SelectMod(other); };
		}
	};
	placeIcons(_modPanelNeeds, plan.needs, needed, *_modPanelNeedsLabel, plan.needsTop, _modPanelText.needsLabel);
	placeIcons(_modPanelNeededBy, plan.neededBy, neededBy, *_modPanelNeededByLabel, plan.neededByTop,
	           _modPanelText.neededByLabel);
	for (size_t n = 0; n < _modPanelLines.size(); ++n)
	{
		auto& line = *_modPanelLines[n];
		line.visible = n < plan.lineTops.size() && n < _modPanelText.lines.size();
		line.text = line.visible ? _modPanelText.lines[n] : std::u16string {};
		if (line.visible)
		{
			line.rect = {.min = {layout.panelLeft, plan.lineTops[n]},
			             .max = {layout.panelRight, plan.lineTops[n] + layout.lineSpacing - 2}};
		}
	}
	// the description wrapped to the panel's width at the text's size, the rows that fit shown, a scroll bar for more
	_modDescriptionRows.clear();
	for (const auto row : _font.Wrap(_modPanelText.description, static_cast<float>(layout.textSize),
	                                 static_cast<float>(layout.panelRight - layout.panelLeft)))
	{
		_modDescriptionRows.emplace_back(row);
	}
	_modDescriptionTop = plan.descriptionTop;
	_modDescriptionShown = std::min(plan.descriptionRows, _modPanelDescription.size());
	_modDescriptionBar->rect = {.min = {layout.panelRight + 4, plan.descriptionTop},
	                            .max = {layout.panelRight + 4 + List::GetScrollBarWidth(),
	                                    plan.descriptionTop + (static_cast<int>(_modDescriptionShown) * layout.lineSpacing)}};
	ScrollModDescription(0);
	_modPanelSettings->visible = !mod.settings.empty();
	if (_modsDebugOpen)
	{
		for (auto* control : _modPanelControls)
		{
			control->visible = false;
		}
	}
}

void GameMenu::ScrollModDescription(int64_t first)
{
	const auto& layout = mods_page::k_TabLayout;
	_modDescriptionFirst = mods_page::ClampDescription(first, _modDescriptionRows.size(), _modDescriptionShown);
	for (size_t n = 0; n < _modPanelDescription.size(); ++n)
	{
		auto& row = *_modPanelDescription[n];
		const auto shown = n + _modDescriptionFirst;
		row.visible = n < _modDescriptionShown && shown < _modDescriptionRows.size();
		row.text = row.visible ? _modDescriptionRows[shown] : std::u16string {};
		const int top = _modDescriptionTop + (static_cast<int>(n) * layout.lineSpacing);
		row.rect = {.min = {layout.panelLeft, top}, .max = {layout.panelRight, top + layout.lineSpacing}};
	}
	_modDescriptionBar->visible = _modDescriptionRows.size() > _modDescriptionShown && _modDescriptionShown > 0;
	_modDescriptionBar->SetRows(_modDescriptionRows.size(), _modDescriptionFirst);
}

void GameMenu::BuildMods(const TextDatabase& texts)
{
	// The mods of the mods folder, a preview and a switch each: the user's choice of 2026-10-21, a page of the main
	// menu's own since 2026-12-10, not a page of the original
	auto tabs = MainTabs(texts);
	tabs.at(k_ModsTab).onSelect = nullptr;
	auto& page = *(_pages[static_cast<size_t>(Page::Mods)] = std::make_unique<Dialog>(std::move(tabs), k_ModsTab));
	page.Add<StaticText>(DialogRect {.min = {50, 60}, .max = {750, 100}}, _mods->heading, Layout::Wrapped);
	// one flat list, a row a mod in the mods folder's order, never nested (docs/wiki/sdk/mods.md#the-mods-tab)
	_modRowMarks.assign(_mods->mods.size(), nullptr);
	_modRows.assign(_mods->mods.size(), nullptr);
	_modBoxes.assign(_mods->mods.size(), nullptr);
	_modStatuses.assign(_mods->mods.size(), {});
	_modListRows.clear();
	// every row made once at the first row's place, then moved to its own and shown as the list is scrolled
	// (PlaceModRows)
	const int top = k_ModFirstTop;
	for (size_t i = 0; i < _mods->mods.size(); ++i)
	{
		const auto& mod = _mods->mods.at(i);
		auto& shown = _modListRows.emplace_back();
		const auto keep = [&shown](Control& control) { shown.controls.emplace_back(&control, control.rect); };
		keep(page.Add<Picture>(DialogRect {.min = {k_ModPreviewLeft, top},
		                                   .max = {k_ModPreviewLeft + k_ModListRowHeight, top + k_ModListRowHeight}},
		                       mod.preview));
		auto& box = page.Add<CheckBox>(_font, glm::ivec2(k_ModListBoxLeft, top + ((k_ModListRowHeight - k_ModBoxSide) / 2)),
		                               std::u16string {}, mod.enabled);
		_modBoxes.at(i) = &box;
		box.onChange = [this, i, &box](bool checked) { SwitchMod(i, checked, box); };
		keep(box);
		// its name, which picks it for the panel, left of its status sign at the row's right end
		auto& name = page.Add<StaticText>(
		    DialogRect {.min = {k_ModListTextLeft, top},
		                .max = {mods_page::k_TabLayout.listRight - k_ModSignSide - 6, top + k_ModListRowHeight}},
		    std::u16string {}, Layout::Left, DialogPainter::MidTextSize());
		name.takesClicks = true;
		name.onClick = [this, i] { SelectMod(i); };
		_modRows.at(i) = &name;
		keep(name);
		const int signTop = top + ((k_ModListRowHeight - k_ModSignSide) / 2);
		auto& sign = page.Add<ModBadge>(DialogRect {.min = {mods_page::k_TabLayout.listRight - k_ModSignSide - 2, signTop},
		                                            .max = {mods_page::k_TabLayout.listRight - 2, signTop + k_ModSignSide}});
		_modRowMarks.at(i) = &sign;
		keep(sign);
	}
	// the panel of the mod picked, right of the list (docs/wiki/sdk/mods.md#the-mods-tab): its controls made once, placed
	// for the mod picked (RefreshModPanel)
	const auto& layout = mods_page::k_TabLayout;
	_modPanelTitle = &page.Add<StaticText>(
	    DialogRect {.min = {layout.panelLeft, layout.titleTop}, .max = {layout.panelRight, layout.titleTop + layout.titleSize}},
	    std::u16string {}, Layout::Centre, layout.titleSize);
	_modPanelByline = &page.Add<StaticText>(DialogRect {}, std::u16string {}, Layout::Centre, layout.bylineSize);
	_modPanelPicture = &page.Add<Picture>(DialogRect {}, nullptr);
	_modPanelNeedsLabel = &page.Add<StaticText>(DialogRect {}, std::u16string {}, Layout::Left, layout.textSize);
	_modPanelNeededByLabel = &page.Add<StaticText>(DialogRect {}, std::u16string {}, Layout::Left, layout.textSize);
	constexpr size_t k_PanelIcons = 8;
	_modPanelNeeds.clear();
	_modPanelNeededBy.clear();
	for (size_t n = 0; n < k_PanelIcons; ++n)
	{
		_modPanelNeeds.push_back(&page.Add<ModBadge>(DialogRect {}));
		_modPanelNeededBy.push_back(&page.Add<ModBadge>(DialogRect {}));
	}
	constexpr size_t k_PanelLines = 6;
	_modPanelLines.clear();
	for (size_t n = 0; n < k_PanelLines; ++n)
	{
		_modPanelLines.push_back(&page.Add<StaticText>(DialogRect {}, std::u16string {}, Layout::Left, layout.textSize));
	}
	constexpr size_t k_DescriptionRows = 12;
	_modPanelDescription.clear();
	for (size_t n = 0; n < k_DescriptionRows; ++n)
	{
		_modPanelDescription.push_back(&page.Add<StaticText>(DialogRect {}, std::u16string {}, Layout::Left, layout.textSize));
	}
	_modDescriptionBar = &page.Add<ScrollBar>(DialogRect {}, layout.lineSpacing, 1);
	_modDescriptionBar->onScroll = [this](int64_t first) { ScrollModDescription(first); };
	_modPanelSettings = &page.Add<Button>(DialogRect {.min = {layout.panelLeft, layout.settingsTop},
	                                                  .max = {layout.panelRight, layout.settingsTop + k_ModRowHeight}},
	                                      std::u16string(mods_page::WordsOf(mods_page::Words::Settings, _mods->language)),
	                                      DialogPainter::MidTextSize());
	_modPanelSettings->onClick = [this] { OpenModSettings(_modSelected); };
	_modSelected = 0;
	_modPanelControls = {_modPanelTitle,         _modPanelByline,    _modPanelPicture, _modPanelNeedsLabel,
	                     _modPanelNeededByLabel, _modDescriptionBar, _modPanelSettings};
	for (const auto& icons : {_modPanelNeeds, _modPanelNeededBy})
	{
		_modPanelControls.insert(_modPanelControls.end(), icons.begin(), icons.end());
	}
	for (const auto& texts : {_modPanelLines, _modPanelDescription})
	{
		_modPanelControls.insert(_modPanelControls.end(), texts.begin(), texts.end());
	}
	// the debug panel in the panel's place, hidden until the Debug button or a row's sign opens it: its heading, the
	// mods' errors and warnings grouped by mod with a scroll bar, and Export, which writes mods_report.txt now
	_modsDebugOpen = false;
	_modDebugHeading = &page.Add<StaticText>(
	    DialogRect {.min = {layout.panelLeft, layout.titleTop}, .max = {layout.panelRight, layout.titleTop + layout.titleSize}},
	    std::u16string(mods_page::WordsOf(mods_page::Words::DebugHeading, _mods->language)), Layout::Centre, layout.titleSize);
	_modDebugHeading->visible = false;
	constexpr size_t k_DebugRows = 14;
	const int debugTop = layout.titleTop + layout.titleSize + 8;
	_modDebugRows.clear();
	for (size_t n = 0; n < k_DebugRows; ++n)
	{
		const int rowTop = debugTop + (static_cast<int>(n) * layout.lineSpacing);
		auto& row = page.Add<StaticText>(
		    DialogRect {.min = {layout.panelLeft, rowTop}, .max = {layout.panelRight, rowTop + layout.lineSpacing}},
		    std::u16string {}, Layout::Left, layout.textSize);
		row.visible = false;
		_modDebugRows.push_back(&row);
	}
	_modDebugBar = &page.Add<ScrollBar>(DialogRect {.min = {layout.panelRight + 4, debugTop},
	                                                .max = {layout.panelRight + 4 + List::GetScrollBarWidth(),
	                                                        debugTop + (static_cast<int>(k_DebugRows) * layout.lineSpacing)}},
	                                    layout.lineSpacing, k_DebugRows);
	_modDebugBar->onScroll = [this](int64_t first) { ScrollModsDebug(first); };
	_modDebugBar->visible = false;
	_modDebugExport = &page.Add<Button>(DialogRect {.min = {layout.panelLeft, layout.settingsTop},
	                                                .max = {layout.panelRight, layout.settingsTop + k_ModRowHeight}},
	                                    std::u16string(mods_page::WordsOf(mods_page::Words::ExportButton, _mods->language)),
	                                    DialogPainter::MidTextSize());
	_modDebugExport->onClick = [this] { ExportModsReport(); };
	_modDebugExport->visible = false;
	_modsDebug =
	    &page.Add<Button>(k_ModsDebugRect, std::u16string(mods_page::WordsOf(mods_page::Words::DebugButton, _mods->language)),
	                      DialogPainter::MidTextSize());
	_modsDebug->onClick = [this] { ToggleModsDebug(); };
	_modsDebug->visible = false;
	RefreshModRows();
	// the list's scroll bar right of the rows, as a list's, once there are more rows than the page shows; the wheel
	// scrolls it too (Wheel)
	_modsBar = &page.Add<ScrollBar>(
	    DialogRect {.min = {mods_page::k_TabLayout.barLeft, k_ModFirstTop},
	                .max = {mods_page::k_TabLayout.barLeft + List::GetScrollBarWidth(),
	                        k_ModFirstTop + (static_cast<int>(k_ModListRows - 1) * k_ModListRowSpacing) + k_ModListRowHeight}},
	    k_ModListRowSpacing, k_ModListRows);
	_modsBar->onScroll = [this](int64_t first) { ScrollMods(first); };
	// what a switch did besides, under the rows
	_modsNotice = &page.Add<StaticText>(
	    DialogRect {.min = {k_ModPreviewLeft, 0}, .max = {mods_page::k_TabLayout.listRight, k_ModRowHeight}}, std::u16string {},
	    Layout::Left, DialogPainter::MidTextSize());
	PlaceModRows();

	page.Add<BigButton>(_font, k_BackPosition, k_BackSize, std::u16string(texts.Get("HELP_TEXT_DIALOG_BACK")), LabelSide::Right,
	                    Look::LeftArrow)
	    .onClick = [this] { ShowPage(Page::Main, PageSwitch::CrossFade); };
}

void GameMenu::OpenModSettings(size_t index, size_t pageNumber)
{
	if (!_mods || index >= _mods->mods.size())
	{
		return;
	}
	_settingsMod = index;
	auto tabs = MainTabs(_texts);
	tabs.at(k_ModsTab).onSelect = [this] { ShowPage(Page::Mods, PageSwitch::CrossFade); };
	auto& page = *(_pages[static_cast<size_t>(Page::ModSettings)] = std::make_unique<Dialog>(std::move(tabs), k_ModsTab));
	const auto& mod = _mods->mods.at(index);
	page.Add<StaticText>(DialogRect {.min = {50, 60}, .max = {750, 100}}, mod.label, Layout::Wrapped);
	std::vector<std::string> names;
	for (const auto& setting : mod.settings)
	{
		names.push_back(setting.name);
	}
	const auto plan = mods_page::PlanSettings(names);
	// a set's boxes on rows of their own under its label, from just past the labels' column to the controls' right
	// edge, as many a row as its widest value's name leaves room for (gui::mods_page::SetColumnsFor)
	const auto setColumnsOf = [this, &mod](size_t i, bool besidePreview) {
		const auto& setting = mod.settings.at(i);
		float widest = 0.0f;
		for (const auto& choice : setting.choices)
		{
			widest = std::max(widest, _font.GetWidth(choice, static_cast<float>(DialogPainter::MidTextSize())));
		}
		return mods_page::SetColumnsFor(mods_page::ColumnsOf(besidePreview).valueRight - k_SetLeft,
		                                static_cast<int>(std::ceil(widest)));
	};
	// a list that names a preview is drawn beside it, its fields' controls left of the box
	const auto listHasPreview = [this, &mod](const mods_page::SettingsList& list) {
		return _mods->previewOf && std::ranges::find(mod.previewLists, list.name) != mod.previewLists.end();
	};
	std::vector<bool> besidePreview(mod.settings.size(), false);
	for (const auto& list : plan.lists)
	{
		for (const auto& fields : list.fields)
		{
			for (const auto field : fields)
			{
				if (field < besidePreview.size() && listHasPreview(list))
				{
					besidePreview[field] = true;
				}
			}
		}
	}
	// each setting's height: a row, a set's label row and its boxes' rows, or a section's heading
	std::vector<int> heights;
	std::vector<bool> headings;
	for (size_t i = 0; i < mod.settings.size(); ++i)
	{
		const auto& setting = mod.settings.at(i);
		headings.push_back(setting.kind == k_HeadingKind);
		heights.push_back(setting.kind == k_SetKind
		                      ? mods_page::SetHeight(setting.choices.size(), setColumnsOf(i, besidePreview[i]))
		                      : (setting.kind == k_HeadingKind ? mods_page::k_SectionHeight : mods_page::k_SettingsRowSpacing));
	}
	// a mod that declares headings has its page in sections: each list a section too, headed by its label
	const int listHeading = std::ranges::find(headings, true) != headings.end() ? mods_page::k_SectionHeight : 0;
	// the settings in pages down to the page's buttons, a list on a page of its own, the fields past the page's end on
	// the next under its picker again (gui::mods_page::PagesOf)
	const auto pages = mods_page::PagesOf(plan, heights, mods_page::k_SettingsRowSpacing,
	                                      mods_page::k_SettingsBottom - mods_page::k_SettingsTop, headings, listHeading);
	_settingsPageCount = pages.size();
	_settingsPage = std::min(pageNumber, pages.size() - 1);
	const auto& shownPage = pages.at(_settingsPage);
	// the first list on this page that names a preview has it on the right, and the controls move left beside it
	_settingsPreview.reset();
	const auto previewed = std::ranges::find_if(plan.lists, [&mod, &plan, &shownPage](const mods_page::SettingsList& list) {
		const auto at = static_cast<size_t>(&list - plan.lists.data());
		return std::ranges::find(shownPage.lists, at) != shownPage.lists.end() &&
		       std::ranges::find(mod.previewLists, list.name) != mod.previewLists.end();
	});
	const bool hasPreview = previewed != plan.lists.end() && _mods->previewOf;
	// the columns beside the preview end before its box (gui::mods_page::ColumnsOf)
	const auto columns = mods_page::ColumnsOf(hasPreview);
	const int controlLeft = columns.controlLeft;
	const int controlRight = columns.controlRight;
	const int valueRight = columns.valueRight;
	if (hasPreview)
	{
		auto& box = page.Add<PreviewBox>(DialogRect {
		    .min = {mods_page::k_PreviewBoxLeft, k_ModFirstTop},
		    .max = {mods_page::k_PreviewBoxLeft + mods_page::k_PreviewBoxSide, k_ModFirstTop + mods_page::k_PreviewBoxSide}});
		_settingsPreview = SettingsPreview {.box = &box, .list = previewed->name, .items = previewed->items};
	}
	// where this page's rows go: a setting a row, a set its label's row and its boxes' rows; a list its picker's row,
	// then its item's fields, each item's controls in the same rows, only the picked one's shown
	// (gui::mods_page::LayOut)
	const auto layout =
	    mods_page::LayOut(plan, shownPage, heights, mods_page::k_SettingsRowSpacing, k_ModFirstTop, listHeading);
	const auto topOfSetting = [&layout](size_t i) {
		const auto found = std::ranges::find_if(layout.settingTops, [i](const auto& top) { return top.first == i; });
		return found != layout.settingTops.end() ? found->second : k_ModFirstTop;
	};
	// a setting's label and control at a row, each control made kept so a list's item can show or hide them
	// a setting's columns: the page's, or an object panel's fields' (FieldPlace)
	struct FieldPlace
	{
		int labelLeft {k_SettingLabelLeft};
		int controlLeft {0};
		int controlRight {0};
		int valueLeft {0};
		int valueRight {0};
	};
	const auto addSetting = [this, index, &page, &mod, &setColumnsOf, &besidePreview, pageControlLeft = controlLeft,
	                         pageControlRight = controlRight,
	                         pageValueRight = valueRight](size_t i, int top, bool visible, std::optional<FieldPlace> place) {
		const int labelLeft = place.has_value() ? place->labelLeft : k_SettingLabelLeft;
		const int controlLeft = place.has_value() ? place->controlLeft : pageControlLeft;
		const int controlRight = place.has_value() ? place->controlRight : pageControlRight;
		const int valueRight = place.has_value() ? place->valueRight : pageValueRight;
		const int valueLeft =
		    place.has_value() ? place->valueLeft : mods_page::ColumnsOf(controlLeft != k_SettingControlLeft).valueLeft;
		std::vector<Control*> made;
		const auto& setting = mod.settings.at(i);
		// a section's heading: its label across the row, larger, and no control
		if (setting.kind == k_HeadingKind)
		{
			made.push_back(&page.Add<StaticText>(
			    DialogRect {.min = {labelLeft, top}, .max = {valueRight, top + mods_page::k_SectionHeight}}, setting.label,
			    Layout::Left, DialogPainter::k_BigTextSize));
			made.back()->visible = visible;
			return made;
		}
		const auto label =
		    setting.play
		        ? setting.label + std::u16string(mods_page::WordsOf(mods_page::Words::FromTheNextGame, _mods->language))
		        : setting.label;
		made.push_back(
		    &page.Add<StaticText>(DialogRect {.min = {labelLeft, top}, .max = {controlLeft - 10, top + k_ModRowHeight}}, label,
		                          Layout::Left, DialogPainter::MidTextSize()));
		// a change is kept only when the game takes it; else the control goes back
		const auto keep = [this, index, i](int64_t value) {
			auto& kept = _mods->mods.at(index).settings.at(i);
			if (_mods->onSetting && _mods->onSetting(index, i, value))
			{
				kept.value = value;
				// a play setting's change shows on its mod's row at once
				if (kept.play)
				{
					RefreshModRows();
				}
				// a preset set others: the page is made again with their values, after this frame's input
				if (kept.preset && _mods->valuesOf)
				{
					auto& settings = _mods->mods.at(index).settings;
					const auto values = _mods->valuesOf(index);
					for (size_t n = 0; n < settings.size() && n < values.size(); ++n)
					{
						settings[n].value = values[n];
					}
					_settingsPageWanted = std::pair {index, _settingsPage};
				}
				return true;
			}
			return false;
		};
		switch (setting.kind)
		{
		case 0: // a toggle
		{
			auto& box = page.Add<CheckBox>(_font, glm::ivec2(controlLeft, top), std::u16string {}, setting.value != 0);
			box.onChange = [keep, &box, this, index, i](bool checked) {
				if (!keep(checked ? 1 : 0))
				{
					box.SetChecked(_mods->mods.at(index).settings.at(i).value != 0);
				}
			};
			made.push_back(&box);
			break;
		}
		case 2: // a choice: a button naming it, each click the next
		{
			auto& button =
			    page.Add<Button>(DialogRect {.min = {controlLeft, top}, .max = {controlRight, top + k_ModRowHeight}},
			                     setting.choices.at(static_cast<size_t>(setting.value)), DialogPainter::MidTextSize());
			button.onClick = [keep, &button, this, index, i] {
				const auto& kept = _mods->mods.at(index).settings.at(i);
				const auto next = (kept.value + 1) % static_cast<int64_t>(kept.choices.size());
				if (keep(next))
				{
					button.label = kept.choices.at(static_cast<size_t>(next));
				}
			};
			made.push_back(&button);
			break;
		}
		case k_SetKind: // a set: a box for each of its values on rows under its label, each value's name beside its box
		{
			const auto places =
			    mods_page::PlaceSet(setting.choices.size(), setColumnsOf(i, besidePreview.at(i)), k_SetLeft, valueRight, top);
			for (size_t v = 0; v < setting.choices.size(); ++v)
			{
				auto& box = page.Add<CheckBox>(_font, glm::ivec2(places[v].left, places[v].top), mods_page::k_SetBoxSide,
				                               setting.choices.at(v), LabelSide::Right, ((setting.value >> v) & 1) != 0);
				box.onChange = [keep, &box, this, index, i, v](bool checked) {
					const auto& kept = _mods->mods.at(index).settings.at(i);
					const int64_t bit = int64_t {1} << v;
					if (!keep(checked ? (kept.value | bit) : (kept.value & ~bit)))
					{
						box.SetChecked(((kept.value >> v) & 1) != 0);
					}
				};
				made.push_back(&box);
			}
			break;
		}
		default: // a slider of whole numbers, its value beside it
		{
			const auto span = static_cast<float>(setting.most - setting.least);
			auto& slider = page.Add<Slider>(DialogRect {.min = {controlLeft, top}, .max = {controlRight, top + k_ModRowHeight}},
			                                std::u16string {}, static_cast<float>(setting.value - setting.least) / span);
			auto& shownValue =
			    page.Add<StaticText>(DialogRect {.min = {valueLeft, top}, .max = {valueRight, top + k_ModRowHeight}},
			                         ToUtf16(std::to_string(setting.value)), Layout::Left, DialogPainter::MidTextSize());
			slider.onChange = [keep, &shownValue, this, index, i](float fraction) {
				const auto& kept = _mods->mods.at(index).settings.at(i);
				const auto steps = static_cast<int64_t>(
				    std::lround(fraction * static_cast<float>(kept.most - kept.least) / static_cast<float>(kept.step)));
				const auto value = std::clamp(kept.least + (steps * kept.step), kept.least, kept.most);
				if (value != kept.value && keep(value))
				{
					shownValue.text = ToUtf16(std::to_string(value));
				}
			};
			made.push_back(&slider);
			made.push_back(&shownValue);
			break;
		}
		}
		for (auto* control : made)
		{
			control->visible = visible;
		}
		return made;
	};
	for (const auto i : shownPage.alone)
	{
		addSetting(i, topOfSetting(i), true, std::nullopt);
	}
	_shownObjects.reset();
	for (size_t at = 0; at < shownPage.lists.size(); ++at)
	{
		const auto& list = plan.lists.at(shownPage.lists[at]);
		if (list.items.empty())
		{
			continue;
		}
		const auto range = shownPage.fields.at(at);
		const int pickerTop = layout.pickerTops.at(at).second;
		const auto& first = mod.settings.at(list.fields.front().front());
		auto& picked = _settingsListItems[list.name];
		picked = std::min(picked, list.items.size() - 1);
		// a list shown as an object panel (docs/wiki/sdk/mods.md#settings-d22): a search box over rows of its items,
		// each a thumbnail and its label under its group's header (folded by its box, all its items switched by its
		// own), scrolled by its bar and the wheel; the picked item's fields beside the rows, its preview right
		if (const auto objects = std::ranges::find(mod.objects, list.name, &MenuMods::Mod::Objects::list);
		    objects != mod.objects.end())
		{
			AddObjectPanel(page, index, list, *objects, pickerTop, [&](size_t field, int top, bool visible, bool right) {
				// beside the rows, or under a strip's preview on the right
				return addSetting(
				    field, top, visible,
				    right
				        ? FieldPlace {.labelLeft = 560,
				                      .controlLeft = 660,
				                      .controlRight = 790,
				                      .valueLeft = 740,
				                      .valueRight = 790}
				        : FieldPlace {
				              .labelLeft = 280, .controlLeft = 390, .controlRight = 490, .valueLeft = 495, .valueRight = 550});
			});
			continue;
		}
		// in sections the list's label is its heading over the picker; else it is beside the picker
		if (listHeading > 0)
		{
			const int headingTop = layout.listHeadingTops.at(at).second;
			page.Add<StaticText>(DialogRect {.min = {k_SettingLabelLeft, headingTop},
			                                 .max = {valueRight, headingTop + mods_page::k_SectionHeight}},
			                     first.listLabel, Layout::Left, DialogPainter::k_BigTextSize);
		}
		else
		{
			page.Add<StaticText>(
			    DialogRect {.min = {k_SettingLabelLeft, pickerTop}, .max = {controlLeft - 10, pickerTop + k_ModRowHeight}},
			    first.listLabel, Layout::Left, DialogPainter::MidTextSize());
		}
		// the item picked between the options pages' arrows, "Grass 1  3 / 42": each arrow the item before or after,
		// round from the last to the first, and the name itself the next as a selector's (gui::mods_page::StepItem)
		const int pickerRight = valueRight;
		auto& itemButton = page.Add<Button>(
		    DialogRect {.min = {controlLeft + k_ArrowSize + 8, pickerTop},
		                .max = {pickerRight - k_ArrowSize - 8, pickerTop + k_ModRowHeight}},
		    mods_page::PickerLabel(mod.settings.at(list.fields.at(picked).front()).itemLabel, picked, list.items.size()),
		    DialogPainter::MidTextSize());
		auto& previousItem =
		    page.Add<BigButton>(_font, glm::ivec2(controlLeft, pickerTop), k_ArrowSize, u"", LabelSide::Right, Look::LeftArrow);
		auto& nextItem = page.Add<BigButton>(_font, glm::ivec2(pickerRight - k_ArrowSize, pickerTop), k_ArrowSize, u"",
		                                     LabelSide::Right, Look::RightArrow);
		// the fields this page shows of each item, at their rows
		auto controls = std::make_shared<std::vector<std::vector<Control*>>>();
		for (size_t item = 0; item < list.items.size(); ++item)
		{
			auto& made = controls->emplace_back();
			const auto& fields = list.fields.at(item);
			for (size_t field = range.first; field < std::min(range.end, fields.size()); ++field)
			{
				const auto shownControls = addSetting(fields[field], topOfSetting(fields[field]), item == picked, std::nullopt);
				made.insert(made.end(), shownControls.begin(), shownControls.end());
			}
		}
		// each click the next item: its fields shown, the others' hidden
		const auto step = [this, index, controls, &itemButton, name = list.name, labels = list.fields](int by) {
			auto& kept = _settingsListItems[name];
			kept = mods_page::StepItem(kept, controls->size(), by);
			for (size_t item = 0; item < controls->size(); ++item)
			{
				for (auto* control : controls->at(item))
				{
					control->visible = item == kept;
				}
			}
			itemButton.label = mods_page::PickerLabel(_mods->mods.at(index).settings.at(labels.at(kept).front()).itemLabel,
			                                          kept, controls->size());
		};
		itemButton.onClick = [step] { step(1); };
		previousItem.onClick = [step] { step(-1); };
		nextItem.onClick = [step] { step(1); };
	}
	// the mod's own panel of information, below its settings, as it is when the page opens
	if (_mods->infoOf)
	{
		if (const auto info = _mods->infoOf(index); !info.empty())
		{
			const int top = layout.bottom;
			page.Add<StaticText>(DialogRect {.min = {k_SettingLabelLeft, top}, .max = {790, k_BackPosition.y - 10}}, info,
			                     Layout::Wrapped, DialogPainter::MidTextSize());
		}
	}
	page.Add<BigButton>(_font, k_BackPosition, k_BackSize, std::u16string(_texts.Get("HELP_TEXT_DIALOG_BACK")),
	                    LabelSide::Right, Look::LeftArrow)
	    .onClick = [this] { ShowPage(Page::Mods, PageSwitch::CrossFade); };
	// through the mod's settings' pages: the arrows of the options' pages, the page's number beside the next
	if (_settingsPage > 0)
	{
		page.Add<BigButton>(_font, k_PreviousPagePosition, k_BackSize,
		                    std::u16string(mods_page::WordsOf(mods_page::Words::Previous, _mods->language)), LabelSide::Right,
		                    Look::LeftArrow)
		    .onClick = [this, index] {
			_settingsPageWanted = std::pair {index, _settingsPage - 1};
		};
	}
	if (_settingsPage + 1 < pages.size())
	{
		page.Add<BigButton>(_font, k_NextPagePosition, k_BackSize,
		                    std::u16string(mods_page::WordsOf(mods_page::Words::Next, _mods->language)) + u" " +
		                        ToUtf16(std::to_string(_settingsPage + 2) + "/" + std::to_string(pages.size())),
		                    LabelSide::Left, Look::RightArrow)
		    .onClick = [this, index] {
			_settingsPageWanted = std::pair {index, _settingsPage + 1};
		};
	}
	ShowPage(Page::ModSettings, PageSwitch::CrossFade);
}

std::vector<std::u16string> GameMenu::GetObjectRows() const
{
	return _shownObjects ? _shownObjects->rowTexts : std::vector<std::u16string> {};
}

std::vector<std::u16string> GameMenu::GetObjectPictureLines() const
{
	return _shownObjects ? _shownObjects->lines : std::vector<std::u16string> {};
}

void GameMenu::AddObjectPanel(Dialog& page, size_t index, const mods_page::SettingsList& list,
                              const MenuMods::Mod::Objects& objects, int top,
                              const std::function<std::vector<Control*>(size_t, int, bool, bool)>& addField)
{
	const auto& mod = _mods->mods.at(index);
	// a strip (a land's exported textures): a row an item of its label and its pictures across, the picture picked
	// large on the right with its lines, the item's fields under them
	const bool strip = !objects.strips.empty();
	std::vector<object_panel::Item> items;
	for (size_t item = 0; item < list.items.size(); ++item)
	{
		const bool labelled = item < objects.labels.size() && !objects.labels[item].empty();
		items.push_back({.label = labelled ? objects.labels[item] : mod.settings.at(list.fields.at(item).front()).itemLabel,
		                 .group = item < objects.groups.size() ? objects.groups[item] : std::u16string {}});
	}
	const auto groups = object_panel::GroupsOf(items);
	auto& state = _objectPanels[list.name];
	state.folded.resize(groups.size(), false);
	auto shown = std::make_shared<ShownObjectPanel>();
	shown->list = list.name;
	shown->strip = strip;
	_shownObjects = shown;
	// the left column: the search box, then the rows down to the page's buttons, the bar beside them
	constexpr int k_Left = 60;
	const int rowsRight = strip ? 540 : 250;
	constexpr int k_SearchHeight = 28;
	const int rowsTop = top + k_SearchHeight + 8;
	const int rowsBottom = mods_page::k_SettingsBottom;
	auto& search = page.Add<EditBox>(_font, DialogRect {.min = {k_Left, top}, .max = {rowsRight, top + k_SearchHeight}},
	                                 state.search, 40, DialogPainter::MidTextSize());
	// each row's controls made once, placed and filled as the rows change (object_panel::RowsOf, Place)
	struct Slot
	{
		Button* fold {nullptr};
		CheckBox* groupSwitch {nullptr};
		StaticText* header {nullptr};
		Picture* thumbnail {nullptr};
		StaticText* label {nullptr};
		/// a strip's pictures across the row, each with its edited mark, and how many more there are
		std::vector<ModBadge*> pictures;
		std::vector<ModBadge*> marks;
		StaticText* more {nullptr};
	};
	constexpr size_t k_StripShown = 5;
	constexpr int k_StripLeft = 176;
	constexpr int k_StripSpacing = object_panel::k_ThumbnailSide + 6;
	constexpr size_t k_Slots = (mods_page::k_SettingsBottom - k_ModFirstTop) / object_panel::k_HeaderHeight;
	auto slots = std::make_shared<std::vector<Slot>>();
	for (size_t n = 0; n < k_Slots; ++n)
	{
		auto& slot = slots->emplace_back();
		slot.fold = &page.Add<Button>(DialogRect {}, std::u16string {}, DialogPainter::MidTextSize());
		slot.groupSwitch = &page.Add<CheckBox>(_font, glm::ivec2(0, 0), std::u16string {}, false);
		slot.header = &page.Add<StaticText>(DialogRect {}, std::u16string {}, Layout::Left, DialogPainter::MidTextSize());
		slot.thumbnail = &page.Add<Picture>(DialogRect {}, nullptr);
		slot.label = &page.Add<StaticText>(DialogRect {}, std::u16string {}, Layout::Left, DialogPainter::MidTextSize());
		slot.label->takesClicks = true;
		for (size_t k = 0; strip && k < k_StripShown; ++k)
		{
			slot.pictures.push_back(&page.Add<ModBadge>(DialogRect {}));
			slot.marks.push_back(&page.Add<ModBadge>(DialogRect {}));
			slot.marks.back()->colour = glm::vec4(0.95f, 0.78f, 0.1f, 1.0f);
		}
		slot.more = &page.Add<StaticText>(DialogRect {}, std::u16string {}, Layout::Left, DialogPainter::SmallTextSize());
	}
	auto& bar = page.Add<ScrollBar>(
	    DialogRect {.min = {rowsRight + 4, rowsTop}, .max = {rowsRight + 4 + List::GetScrollBarWidth(), rowsBottom}},
	    object_panel::k_ItemHeight, static_cast<size_t>((rowsBottom - rowsTop) / object_panel::k_ItemHeight));
	// the picked item's fields, at rows from the top beside the rows; each item's made once, the picked one's shown
	auto fieldControls = std::make_shared<std::vector<std::vector<Control*>>>();
	const auto picked = std::min(GetSettingsListItem(list.name), list.items.size() - 1);
	// a strip's picture's lines under its preview, and the fields under them
	constexpr size_t k_PictureLines = 4;
	const int linesTop = top + mods_page::k_PreviewBoxSide + 6;
	const int stripFieldsTop = linesTop + (static_cast<int>(k_PictureLines) * 22) + 6;
	for (size_t item = 0; item < list.items.size(); ++item)
	{
		auto& made = fieldControls->emplace_back();
		const auto& fields = list.fields.at(item);
		for (size_t field = 0; field < fields.size(); ++field)
		{
			const auto controls =
			    addField(fields[field], (strip ? stripFieldsTop : top) + (static_cast<int>(field) * k_ModRowSpacing),
			             item == picked, strip);
			made.insert(made.end(), controls.begin(), controls.end());
		}
	}
	auto pictureLines = std::make_shared<std::vector<StaticText*>>();
	for (size_t n = 0; strip && n < k_PictureLines; ++n)
	{
		const int lineTop = linesTop + (static_cast<int>(n) * 22);
		pictureLines->push_back(
		    &page.Add<StaticText>(DialogRect {.min = {mods_page::k_PreviewBoxLeft, lineTop}, .max = {790, lineTop + 22}},
		                          std::u16string {}, Layout::Left, DialogPainter::SmallTextSize()));
	}
	// a flat picture in the preview's place when the list has no 3D preview, played (Update)
	if (!_settingsPreview.has_value() || _settingsPreview->list != list.name)
	{
		const auto stripPicture = strip ? std::optional(state.picture) : std::nullopt;
		shown->picture = &page.Add<Picture>(
		    DialogRect {.min = {mods_page::k_PreviewBoxLeft, top},
		                .max = {mods_page::k_PreviewBoxLeft + mods_page::k_PreviewBoxSide, top + mods_page::k_PreviewBoxSide}},
		    _mods->pictureOf ? _mods->pictureOf(index, list.name, picked, stripPicture, 0) : nullptr);
	}
	// the index of an item's switch field among its fields' settings, none without one
	const auto switchOf = [this, index, fields = list.fields, suffix = "." + objects.switchField,
	                       given = !objects.switchField.empty()](size_t item) -> std::optional<size_t> {
		if (!given)
		{
			return std::nullopt;
		}
		for (const auto field : fields.at(item))
		{
			if (_mods->mods.at(index).settings.at(field).name.ends_with(suffix))
			{
				return field;
			}
		}
		return std::nullopt;
	};
	// the panel's own controls call it again through the panel shown, so nothing holds itself
	const auto again = [this] {
		if (_shownObjects && _shownObjects->refresh)
		{
			_shownObjects->refresh();
		}
	};
	auto refresh = std::make_shared<std::function<void()>>();
	*refresh = [this, index, items, groups, slots, &bar, rowsTop, rowsBottom, shown = shown.get(), switchOf, fieldControls,
	            listName = list.name, again, strips = objects.strips, pictureLines, rowsRight]() {
		auto& kept = _objectPanels[listName];
		const auto rows = object_panel::RowsOf(items, kept.folded, kept.search);
		kept.first = std::min(kept.first, object_panel::LastFirst(rows, rowsTop, rowsBottom));
		const auto placed = object_panel::Place(rows, kept.first, rowsTop, rowsBottom);
		const auto picked = GetSettingsListItem(listName);
		shown->rowTexts.clear();
		for (size_t n = 0; n < slots->size(); ++n)
		{
			auto& slot = slots->at(n);
			slot.fold->visible = slot.groupSwitch->visible = slot.header->visible = false;
			slot.thumbnail->visible = slot.label->visible = slot.more->visible = false;
			for (size_t k = 0; k < slot.pictures.size(); ++k)
			{
				slot.pictures[k]->visible = slot.marks[k]->visible = false;
			}
			if (n >= placed.size())
			{
				continue;
			}
			const auto& row = rows.at(placed[n].row);
			const int y = placed[n].top;
			if (row.header)
			{
				const auto group = row.index;
				const bool open = !kept.search.empty() || group >= kept.folded.size() || !kept.folded[group];
				slot.fold->rect = {.min = {60, y + 3}, .max = {84, y + 27}};
				slot.fold->label = open ? u"-" : u"+";
				slot.fold->onClick = [this, listName, group, again] {
					auto& folds = _objectPanels[listName].folded;
					if (group < folds.size())
					{
						folds[group] = !folds[group];
					}
					again();
				};
				// the group's switch: on while all its items' switches are, a click sets them all
				std::vector<size_t> members;
				std::vector<bool> on;
				for (size_t item = 0; item < items.size(); ++item)
				{
					if (items[item].group == groups.at(group))
					{
						members.push_back(item);
						const auto field = switchOf(item);
						on.push_back(field.has_value() && _mods->mods.at(index).settings.at(*field).value != 0);
					}
				}
				const auto state = object_panel::GroupSwitchOf(on);
				const bool hasSwitch = switchOf(members.front()).has_value();
				slot.groupSwitch->visible = hasSwitch;
				slot.groupSwitch->rect = {.min = {88, y + 2}, .max = {88 + k_ModBoxSide, y + 2 + k_ModBoxSide}};
				slot.groupSwitch->SetChecked(state == object_panel::GroupSwitch::On);
				slot.groupSwitch->onChange = [this, index, members, switchOf](bool checked) {
					for (const auto item : members)
					{
						if (const auto field = switchOf(item);
						    field.has_value() && _mods->onSetting && _mods->onSetting(index, *field, checked ? 1 : 0))
						{
							_mods->mods.at(index).settings.at(*field).value = checked ? 1 : 0;
						}
					}
					// the items' own boxes show it: the page made again, the panel's state kept
					_settingsPageWanted = std::pair {index, _settingsPage};
				};
				slot.header->rect = {.min = {hasSwitch ? 118 : 90, y}, .max = {rowsRight, y + object_panel::k_HeaderHeight}};
				slot.header->text =
				    groups.at(group) + (state == object_panel::GroupSwitch::Mixed && hasSwitch ? std::u16string(u" ~") : u"");
				slot.fold->visible = slot.header->visible = true;
				shown->rowTexts.push_back(std::u16string(open ? u"- " : u"+ ") + groups.at(group));
				continue;
			}
			const auto item = row.index;
			if (!strips.empty())
			{
				// the item's label, then its pictures across, each edited one marked at its corner; a click picks it
				const auto& pictures =
				    item < strips.size() ? strips[item] : std::vector<MenuMods::Mod::Objects::StripPicture> {};
				slot.label->rect = {.min = {60, y}, .max = {k_StripLeft - 6, y + object_panel::k_ThumbnailSide}};
				for (size_t k = 0; k < slot.pictures.size() && k < pictures.size(); ++k)
				{
					const int left = k_StripLeft + (static_cast<int>(k) * k_StripSpacing);
					auto& picture = *slot.pictures[k];
					picture.rect = {.min = {left, y},
					                .max = {left + object_panel::k_ThumbnailSide, y + object_panel::k_ThumbnailSide}};
					picture.picture = _mods->pictureOf ? _mods->pictureOf(index, listName, item, k, 0) : nullptr;
					picture.tooltip = pictures[k].words;
					picture.onClick = [this, listName, item, k, fieldControls, shown, again] {
						_settingsListItems[listName] = item;
						_objectPanels[listName].picture = k;
						for (size_t other = 0; other < fieldControls->size(); ++other)
						{
							for (auto* control : fieldControls->at(other))
							{
								control->visible = other == item;
							}
						}
						shown->seconds = 0.0f;
						again();
					};
					picture.visible = true;
					auto& mark = *slot.marks[k];
					mark.rect = {.min = {left + object_panel::k_ThumbnailSide - 12, y + 2},
					             .max = {left + object_panel::k_ThumbnailSide - 2, y + 12}};
					mark.visible = pictures[k].edited;
				}
				if (pictures.size() > slot.pictures.size())
				{
					const int left = k_StripLeft + (static_cast<int>(slot.pictures.size()) * k_StripSpacing);
					slot.more->rect = {.min = {left, y}, .max = {left + 40, y + object_panel::k_ThumbnailSide}};
					slot.more->text = u"+" + ToUtf16(std::to_string(pictures.size() - slot.pictures.size()));
					slot.more->visible = true;
				}
				slot.label->text = items[item].label;
				slot.label->highlight = item == picked;
				slot.label->onClick = [this, listName, item, fieldControls, shown, again] {
					_settingsListItems[listName] = item;
					_objectPanels[listName].picture = 0;
					for (size_t other = 0; other < fieldControls->size(); ++other)
					{
						for (auto* control : fieldControls->at(other))
						{
							control->visible = other == item;
						}
					}
					shown->seconds = 0.0f;
					again();
				};
				slot.label->visible = true;
				shown->rowTexts.push_back(slot.label->text);
				continue;
			}
			slot.thumbnail->rect = {.min = {60, y},
			                        .max = {60 + object_panel::k_ThumbnailSide, y + object_panel::k_ThumbnailSide}};
			slot.thumbnail->SetPicture(_mods->pictureOf ? _mods->pictureOf(index, listName, item, std::nullopt, 0) : nullptr);
			slot.label->rect = {.min = {60 + object_panel::k_ThumbnailSide + 6, y},
			                    .max = {250, y + object_panel::k_ThumbnailSide}};
			slot.label->text = items[item].label;
			slot.label->highlight = item == picked;
			slot.label->onClick = [this, listName, item, fieldControls, shown, again] {
				_settingsListItems[listName] = item;
				for (size_t other = 0; other < fieldControls->size(); ++other)
				{
					for (auto* control : fieldControls->at(other))
					{
						control->visible = other == item;
					}
				}
				shown->seconds = 0.0f;
				again();
			};
			slot.thumbnail->visible = slot.label->visible = true;
			shown->rowTexts.push_back(slot.label->text);
		}
		bar.SetRows(rows.size(), kept.first);
		bar.visible = kept.first > 0 || placed.size() < rows.size();
		// a strip's picked picture: its lines under the preview
		shown->lines.clear();
		if (!strips.empty() && picked < strips.size())
		{
			const auto& pictures = strips[picked];
			kept.picture = pictures.empty() ? 0 : std::min(kept.picture, pictures.size() - 1);
			if (!pictures.empty())
			{
				const auto& picture = pictures[kept.picture];
				const auto file = picture.file.substr(picture.file.find_last_of(u'/') + 1);
				shown->lines = {file, picture.words.empty() ? u"-" : picture.words, picture.source,
				                std::u16string(mods_page::WordsOf(
				                    picture.edited ? mods_page::Words::Edited : mods_page::Words::NotEdited, _mods->language))};
			}
		}
		for (size_t n = 0; n < pictureLines->size(); ++n)
		{
			pictureLines->at(n)->text = n < shown->lines.size() ? shown->lines[n] : std::u16string {};
		}
	};
	shown->refresh = *refresh;
	shown->scroll = [this, listName = list.name, again](int64_t first) {
		_objectPanels[listName].first = static_cast<size_t>(std::max<int64_t>(first, 0));
		again();
	};
	bar.onScroll = shown->scroll;
	search.onChange = [this, listName = list.name, again](const std::u16string& text) {
		auto& kept = _objectPanels[listName];
		kept.search = text;
		kept.first = 0;
		again();
	};
	shown->refresh();
}

void GameMenu::ShowNotice(std::u16string text)
{
	Open();
	Tell(std::move(text));
}

void GameMenu::AskToLoadDespiteMods(std::u16string text)
{
	Open();
	AskOkOrCancel(std::move(text), Action::LoadDespiteMods);
}

std::u16string_view GameMenu::MainTabLabel(size_t index) const
{
	return DialogOf(Page::Main).GetTabLabel(index);
}

void GameMenu::BuildMain(const TextDatabase& texts)
{
	auto tabs = MainTabs(texts);
	// the main page's own tab does nothing
	tabs.at(0).onSelect = {};
	auto& page = *(_pages[static_cast<size_t>(Page::Main)] = std::make_unique<Dialog>(std::move(tabs), 0));

	_welcome = texts.Get("HELP_TEXT_DIALOG_WELCOME");
	if (const auto found = _welcome.find(u"%s"); found != std::u16string::npos)
	{
		_welcome.replace(found, 2, _playerName);
	}
	page.Add<StaticText>(DialogRect {.min = {50, 65}, .max = {750, 155}}, _welcome, Layout::Wrapped);

	// "Leave Skirmish Game" (HELP_TEXT_DIALOG_ADDITION_170) during a skirmish (SetSkirmish), which asks first; (pending)
	// "Exit Online Game." (HELP_TEXT_FRONT_END_03) during a multiplayer game
	const std::array<std::pair<const char*, std::function<void()>>, k_ButtonCount> buttons = {{
	    {"HELP_TEXT_DIALOG_CONTINUEGAME", [this] { Settle(Action::Continue); }},
	    {"HELP_TEXT_DIALOG_ADDITION_169",
	     [this] {
		     if (_skirmish)
		     {
			     Ask(_leaveSkirmishQuestion, Action::LeaveSkirmish);
			     return;
		     }
		     Settle(Action::StartSkirmish);
	     }},
	    {"HELP_TEXT_DIALOG_JOINGONLINE", [this] { Settle(Action::JoinOnline); }},
	    {"HELP_TEXT_DIALOG_OPTIONS", [this] { ShowPage(Page::Options, PageSwitch::CrossFade); }},
	    {"HELP_TEXT_DIALOG_QUIT", [this] { Ask(_quitQuestion); }},
	}};
	for (size_t i = 0; i < k_ButtonCount; ++i)
	{
		_buttonLabels.at(i) = texts.Get(buttons.at(i).first);
		_mainButtons.at(i) = &page.Add<Button>(GetButtonRect(i), _buttonLabels.at(i));
		_mainButtons.at(i)->onClick = buttons.at(i).second;
	}
}

void GameMenu::SetSkirmish(bool skirmish)
{
	_skirmish = skirmish;
	_mainButtons.at(1)->label = skirmish ? _leaveSkirmishLabel : _buttonLabels.at(1);
	// Join Online Game does not show in a skirmish
	_mainButtons.at(2)->visible = !skirmish;
	// The buttons that show are placed from the top, each a step lower; in a skirmish they are bigger and further
	// apart
	const auto height = skirmish ? k_SkirmishButtonHeight : k_ButtonHeight;
	const auto spacing = skirmish ? k_SkirmishButtonSpacing : k_ButtonSpacing;
	auto top = skirmish ? k_SkirmishFirstButtonTop : k_FirstButtonTop;
	for (auto* button : _mainButtons)
	{
		button->rect = {.min = {k_ButtonLeft, top}, .max = {k_ButtonLeft + k_ButtonWidth, top + height}};
		if (button->visible)
		{
			top += spacing;
		}
	}
}

void GameMenu::BuildOptions(const TextDatabase& texts)
{
	// Sound, detail, autosave and push scrolling
	auto& page = *(_pages[static_cast<size_t>(Page::Options)] = MakeOptionsPage(texts, Page::Options));
	_showOptionsChoices.clear();
	page.Add<StaticText>(DialogRect {.min = {50, 60}, .max = {750, 100}},
	                     std::u16string(texts.Get("HELP_TEXT_DIALOG_SOUNDANDVIDEOCONTROL")), Layout::Wrapped);

	auto& sfx = page.Add<Slider>(DialogRect {.min = {250, 140}, .max = {550, 170}},
	                             std::u16string(texts.Get("HELP_TEXT_DIALOG_MASTERVOLUME")), _settings.sfxVolume);
	sfx.onChange = [this](float value) {
		_settings.sfxVolume = value;
		SettingsChanged();
	};
	auto& music = page.Add<Slider>(DialogRect {.min = {250, 200}, .max = {550, 230}},
	                               std::u16string(texts.Get("HELP_TEXT_DIALOG_MUSICVOLUME")), _settings.musicVolume);
	music.onChange = [this](float value) {
		_settings.musicVolume = value;
		SettingsChanged();
	};
	_sfxSlider = &sfx;
	_musicSlider = &music;

	page.Add<StaticText>(DialogRect {.min = {50, 280}, .max = {750, 320}},
	                     std::u16string(texts.Get("HELP_TEXT_DIALOG_VIDEOCONTROL")), Layout::Centre);
	// The detail: the button and the right arrow step it on, the left arrow back. The original says a changed detail only
	// takes effect the next time the game starts (HELP_TEXT_DIALOG_VIDEOCHANGE); openblack keeps no settings for a next
	// start, so the game takes it as the page is left (TakeDetailChange)
	auto& detail = page.Add<Button>(
	    DialogRect {.min = {k_SelectorLeft, 350}, .max = {k_SelectorLeft + k_SelectorWidth, 350 + k_SelectorHeight}},
	    _detailLabels.at(static_cast<size_t>(_settings.detail)), Mid());
	const auto stepDetail = [this, &detail](int step) {
		const auto count = static_cast<int>(_detailLabels.size());
		_settings.detail = (_settings.detail + step + count) % count;
		detail.label = _detailLabels.at(static_cast<size_t>(_settings.detail));
		SettingsChanged();
	};
	detail.onClick = [stepDetail] { stepDetail(1); };
	page.Add<BigButton>(_font, glm::ivec2(k_SelectorLeftArrow, 349), k_ArrowSize, u"", LabelSide::Right, Look::LeftArrow)
	    .onClick = [stepDetail] { stepDetail(-1); };
	page.Add<BigButton>(_font, glm::ivec2(k_SelectorRightArrow, 349), k_ArrowSize, u"", LabelSide::Right, Look::RightArrow)
	    .onClick = [stepDetail] { stepDetail(1); };

	auto& autoSave = page.Add<CheckBox>(_font, glm::ivec2(285, k_CheckBoxTop),
	                                    std::u16string(texts.Get("HELP_TEXT_DIALOG_AUTOSAVE")), _settings.autoSave);
	autoSave.onChange = [this](bool checked) {
		_settings.autoSave = checked;
		SettingsChanged();
	};
	auto& pushScrolling =
	    page.Add<CheckBox>(_font, glm::ivec2(485, k_CheckBoxTop), std::u16string(texts.Get("HELP_TEXT_DIALOG_ADDITION_116")),
	                       _settings.pushScrolling);
	pushScrolling.onChange = [this](bool checked) {
		_settings.pushScrolling = checked;
		_pushScrollChanged = true;
		SettingsChanged();
	};
	_showOptionsChoices.emplace_back([this, &autoSave, &pushScrolling] {
		autoSave.SetChecked(_settings.autoSave);
		pushScrolling.SetChecked(_settings.pushScrolling);
	});

	page.Add<BigButton>(_font, k_BackPosition, k_BackSize, std::u16string(texts.Get("HELP_TEXT_DIALOG_BACK")), LabelSide::Right,
	                    Look::LeftArrow)
	    .onClick = [this] {
		// A changed detail is told about first; the tell keeps no tab, so its answer hides the box: the main page
		if (!TellVideoChange(Page::Main, PageSwitch::CrossFade))
		{
			ShowPage(Page::Main, PageSwitch::CrossFade);
		}
	};
	// Inside the temple the options page has no Quit arrow (SetInsideTemple)
	_optionsQuit = &page.Add<BigButton>(_font, glm::ivec2(730, 530), k_BackSize,
	                                    std::u16string(texts.Get("HELP_TEXT_DIALOG_QUIT")), LabelSide::Left, Look::RightArrow);
	_optionsQuit->onClick = [this] { Ask(_quitGameQuestion); };
}

void GameMenu::BuildPlayers(const TextDatabase& texts)
{
	// The player's profile
	auto& page = *(_pages[static_cast<size_t>(Page::Players)] = MakeOptionsPage(texts, Page::Players));
	page.Add<StaticText>(DialogRect {.min = {100, 60}, .max = {700, 120}},
	                     std::u16string(texts.Get("HELP_TEXT_DIALOG_SELECT_A_PLAYER")), Layout::Wrapped);

	// The profiles, the one played picked; picking another plays as it from now on. Until the game gives the list, the
	// player is the only one. Its bar shows once the profiles don't fit
	auto& players = page.Add<List>(_font, DialogRect {.min = {200, 120}, .max = {600, 280}}, Mid(), true, true, true);
	players.SetItems({{.text = _playerName, .mouseCell = std::nullopt, .mouseMirrored = false}});
	players.SetSelection(0);
	players.onClick = [this, &players] {
		if (const auto picked = players.GetSelection(); picked.has_value())
		{
			PickPlayer(*picked);
		}
	};
	_players = &players;
	_playerNames = {_playerName};
	_currentPlayer = 0;
	_originalPlayer = 0;
	_originalName = _playerName;

	page.Add<StaticText>(DialogRect {.min = {170, 295}, .max = {360, 359}},
	                     std::u16string(texts.Get("HELP_TEXT_DIALOG_PLAYER")), Layout::Right);
	page.Add<StaticText>(DialogRect {.min = {440, 295}, .max = {630, 359}},
	                     std::u16string(texts.Get("HELP_TEXT_DIALOG_SYMBOL")), Layout::Left);
	auto& symbol = page.Add<SymbolPicture>(DialogRect {.min = {368, 295}, .max = {432, 359}}, _settings.symbol);
	_symbolPicture = &symbol;
	symbol.onChange = [this](int value) {
		_settings.symbol = value;
		SettingsChanged();
	};

	page.Add<StaticText>(DialogRect {.min = {0, 370}, .max = {190, 410}},
	                     std::u16string(texts.Get("HELP_TEXT_DIALOG_CREATURENAME")), Layout::Right, Mid());
	// The edit box takes 29 characters
	auto& name = page.Add<EditBox>(_font, DialogRect {.min = {200, 370}, .max = {600, 410}}, _settings.creatureName, 29);
	_creatureNameBox = &name;
	name.onChange = [this](const std::u16string& text) {
		_settings.creatureName = text;
		SettingsChanged();
	};

	// The square buttons; UpdatePlayersPage spreads them out
	const std::array<std::pair<const char*, std::function<void()>>, 4> buttons = {{
	    {"HELP_TEXT_DIALOG_CREATENEWPLAYER",
	     [this] {
		     KeepPlayerEdits();
		     Settle(Action::CreatePlayer);
	     }},
	    {"HELP_TEXT_DIALOG_DELETEPLAYER",
	     [this] {
		     // Asks about the profile picked, by its name
		     if (!_currentPlayer.has_value())
		     {
			     return;
		     }
		     auto question = _deleteQuestion;
		     if (const auto found = question.find(u"%s"); found != std::u16string::npos)
		     {
			     question.replace(found, 2, _playerNames.at(*_currentPlayer));
		     }
		     Ask(std::move(question), Action::DeletePlayer);
	     }},
	    {"HELP_TEXT_DIALOG_EDITTATOO",
	     [this] {
		     KeepPlayerEdits();
		     Settle(Action::EditTattoo);
	     }},
	    {"HELP_TEXT_DIALOG_STARTGAME", [this] { Ask(_newGameQuestion, Action::StartNewGame); }},
	}};
	for (size_t i = 0; i < buttons.size(); ++i)
	{
		auto& button = page.Add<BigButton>(_font, glm::ivec2(0, k_CheckBoxTop), 25,
		                                   std::u16string(texts.Get(buttons.at(i).first)), LabelSide::Below, Look::Square);
		button.onClick = buttons.at(i).second;
		_playerButtons.at(i) = &button;
	}

	_playersBack = &page.Add<BigButton>(_font, k_BackPosition, k_BackSize, _back, LabelSide::Right, Look::LeftArrow);
	_playersBack->onClick = [this] { PlayersBack(); };
	UpdatePlayersPage();
}

void GameMenu::UpdatePlayersPage()
{
	// Back becomes Restart once leaving the page starts the game again, and Edit Tattoo hides then too
	const bool restart = IsRestartPending();
	_playersBack->label = restart ? _restart : _back;
	const bool tattoo = _tattooAvailable && !restart;
	_playerButtons.at(2)->visible = tattoo;
	// The square buttons spread out over the page, three or four of them
	constexpr std::array k_ThreeLefts = {188, 388, 0, 588};
	constexpr std::array k_FourLefts = {138, 305, 471, 638};
	for (size_t i = 0; i < _playerButtons.size(); ++i)
	{
		const auto left = tattoo ? k_FourLefts.at(i) : k_ThreeLefts.at(i);
		auto& rect = _playerButtons.at(i)->rect;
		rect = {.min = {left, rect.min.y}, .max = {left + rect.Width(), rect.max.y}};
	}
}

void GameMenu::SetPlayers(std::vector<std::u16string> names, std::optional<size_t> current)
{
	std::vector<List::Item> items;
	items.reserve(names.size());
	for (const auto& name : names)
	{
		items.push_back({.text = name, .mouseCell = std::nullopt, .mouseMirrored = false});
	}
	_players->SetItems(std::move(items));
	_playerNames = std::move(names);
	_currentPlayer = current.has_value() && *current < _playerNames.size() ? current : std::nullopt;
	_players->SetSelection(_currentPlayer);
	// The profile the game was started as may have gone: leaving the page then starts the game again
	const auto original = std::ranges::find(_playerNames, _originalName);
	_originalPlayer = original != _playerNames.end() && !_originalName.empty()
	                      ? std::optional(static_cast<size_t>(original - _playerNames.begin()))
	                      : std::nullopt;
	if (_page != Page::Players)
	{
		// Shown afresh, the page starts from the profile played
		_originalPlayer = _currentPlayer;
		_originalName = _currentPlayer.has_value() ? _playerNames.at(*_currentPlayer) : std::u16string {};
		_mustRestart = false;
	}
	UpdatePlayersPage();
}

void GameMenu::ShowPlayer(std::u16string_view creatureName, int symbol, const player_profiles::Settings& settings)
{
	_settings.creatureName = creatureName;
	_settings.symbol = symbol;
	_creatureNameBox->SetText(creatureName);
	_symbolPicture->SetSymbol(symbol);
	TakeProfileSettings(_settings, settings);
	// The other pages show the profile's options: they are made again, inside the temple with its first tab
	const auto page = _page;
	BuildOptions(_texts);
	BuildAdvanced(_texts);
	if (_insideTemple)
	{
		for (const auto rebuilt : {Page::Options, Page::Advanced})
		{
			_pages.at(static_cast<size_t>(rebuilt))->SetTabLabel(0, _worldRoomTab);
		}
	}
	_page = page;
}

void GameMenu::SetTattooAvailable(bool available)
{
	_tattooAvailable = available;
	UpdatePlayersPage();
}

void GameMenu::PickPlayer(size_t index)
{
	if (index >= _playerNames.size())
	{
		return;
	}
	// The edits are kept with the profile played before another is
	KeepPlayerEdits();
	const bool changed = _currentPlayer != index;
	_currentPlayer = index;
	UpdatePlayersPage();
	if (changed)
	{
		_pickedPlayer = index;
		Settle(Action::PickPlayer);
	}
}

void GameMenu::PrepareDeletion()
{
	if (!_currentPlayer.has_value())
	{
		return;
	}
	_playerToDelete = _playerNames.at(*_currentPlayer);
	auto remaining = _playerNames;
	remaining.erase(remaining.begin() + static_cast<std::ptrdiff_t>(*_currentPlayer));
	// Deleting the profile the game was started as forgets it: the first left is played, and leaving the page then
	// starts the game again. With none left the new player's box asks for one.
	if (_playerToDelete == _originalName)
	{
		_originalName.clear();
		_mustRestart = !remaining.empty();
	}
	const auto original = std::ranges::find(remaining, _originalName);
	if (original != remaining.end() && !_originalName.empty())
	{
		_pickedPlayer = static_cast<size_t>(original - remaining.begin());
	}
	else
	{
		_pickedPlayer = remaining.empty() ? std::nullopt : std::optional<size_t>(0);
	}
}

void GameMenu::KeepPlayerEdits()
{
	_playerEdits = PlayerEdits {.creatureName = _settings.creatureName, .symbol = _settings.symbol};
}

void GameMenu::PlayersBack()
{
	KeepPlayerEdits();
	if (_mustRestart)
	{
		Tell(_restartNotice, Action::Restart);
	}
	else if (IsRestartPending())
	{
		Ask(_restartQuestion, Action::Restart);
	}
	else
	{
		ShowPage(Page::Main, PageSwitch::CrossFade);
	}
}

bool GameMenu::AskToRestartFirst(Page page)
{
	if (_page != Page::Players || page == Page::Players || !IsRestartPending())
	{
		return false;
	}
	KeepPlayerEdits();
	Ask(_restartQuestion, Action::Restart);
	return true;
}

const std::u16string& GameMenu::GetQuestionText() const
{
	static const std::u16string k_None;
	return _question.has_value() ? _question->text : k_None;
}

void GameMenu::BuildAdvanced(const TextDatabase& texts)
{
	// Help, the hand and text
	auto& page = *(_pages[static_cast<size_t>(Page::Advanced)] = MakeOptionsPage(texts, Page::Advanced));
	_showAdvancedChoices.clear();
	page.Add<StaticText>(DialogRect {.min = {50, 60}, .max = {750, 100}},
	                     std::u16string(texts.Get("HELP_TEXT_DIALOG_HELPCONTROLS")), Layout::Wrapped);

	// Three selectors, the button and the right arrow stepping them on and the left arrow back
	// Each steps the page's own choice; the choices are kept with the player's profile and take effect as the options'
	// box is left (TakeOptionsLeft, Game::ApplyPlayerSettings)
	const auto addSelector = [this, &page](int top, int& value, auto& labels) {
		auto& button = page.Add<Button>(
		    DialogRect {.min = {k_SelectorLeft, top}, .max = {k_SelectorLeft + k_SelectorWidth, top + k_SelectorHeight}},
		    labels.at(static_cast<size_t>(value)), Mid());
		const auto step = [this, &button, &value, &labels](int by) {
			const auto count = static_cast<int>(labels.size());
			value = (value + by + count) % count;
			button.label = labels.at(static_cast<size_t>(value));
			SettingsChanged();
		};
		button.onClick = [step] { step(1); };
		page.Add<BigButton>(_font, glm::ivec2(k_SelectorLeftArrow, top - 1), k_ArrowSize, u"", LabelSide::Right,
		                    Look::LeftArrow)
		    .onClick = [step] { step(-1); };
		page.Add<BigButton>(_font, glm::ivec2(k_SelectorRightArrow, top - 1), k_ArrowSize, u"", LabelSide::Right,
		                    Look::RightArrow)
		    .onClick = [step] { step(1); };
		_showAdvancedChoices.emplace_back([&button, &value, &labels] { button.label = labels.at(static_cast<size_t>(value)); });
	};
	addSelector(150, _settings.helpLevel, _helpLabels);
	addSelector(215, _settings.storyText, _storyLabels);
	addSelector(280, _settings.toolTips, _toolTipLabels);
	// The help text speed slider
	auto& speed = page.Add<Slider>(DialogRect {.min = {250, 365}, .max = {550, 395}},
	                               std::u16string(texts.Get("HELP_TEXT_DIALOG_HELPTEXTSPEED")), _settings.helpTextSpeed);
	speed.onChange = [this](float value) {
		_settings.helpTextSpeed = value;
		SettingsChanged();
	};
	_showAdvancedChoices.emplace_back([this, &speed] { speed.SetValue(_settings.helpTextSpeed); });

	const std::array<std::tuple<int, const char*, bool*>, 3> boxes = {{
	    {385, "HELP_TEXT_DIALOG_CREATUREHELP", &_settings.creatureHelp},
	    {185, "HELP_TEXT_DIALOG_LEFTHANDED", &_settings.leftHandedHand},
	    {585, "HELP_TEXT_DIALOG_ADDITION_126", &_settings.textFromBottom},
	}};
	for (const auto& [x, label, setting] : boxes)
	{
		auto& box = page.Add<CheckBox>(_font, glm::ivec2(x, k_CheckBoxTop), std::u16string(texts.Get(label)), *setting);
		// Apple's clang can't capture a structured binding: it is captured through a copy of its own
		box.onChange = [this, setting = setting](bool checked) {
			*setting = checked;
			SettingsChanged();
		};
		_showAdvancedChoices.emplace_back([&box, setting = setting] { box.SetChecked(*setting); });
		if (setting == &_settings.creatureHelp)
		{
			_creatureHelpBox = &box;
		}
	}

	page.Add<BigButton>(_font, k_BackPosition, k_BackSize, std::u16string(texts.Get("HELP_TEXT_DIALOG_BACK")), LabelSide::Right,
	                    Look::LeftArrow)
	    .onClick = [this] { ShowPage(Page::Main, PageSwitch::CrossFade); };
}

void GameMenu::BuildControls(const TextDatabase& texts)
{
	// The keys and buttons of the game's actions
	auto& page = *(_pages[static_cast<size_t>(Page::Controls)] = MakeOptionsPage(texts, Page::Controls));
	page.Add<StaticText>(DialogRect {.min = {100, 60}, .max = {700, 160}},
	                     std::u16string(texts.Get("HELP_TEXT_DIALOG_CONTROLTITLE")), Layout::Wrapped);

	// Halfway between the big and the mid text size
	auto& list =
	    page.Add<List>(_font, DialogRect {.min = {100, 120}, .max = {700, 440}}, (k_Big + Mid()) / 2, true, true, false);
	// a click picks the action a double click then binds anew
	list.onClick = [this, &list] {
		if (const auto picked = list.GetSelection(); picked.has_value())
		{
			_pickedControl = *picked;
		}
	};
	_controls = &list;
	RefreshControls();

	// Load Defaults asks first, with its own label as the question, in the box of a Cancel and an OK, and the OK puts
	// every binding back
	auto loadDefaults = std::u16string(texts.Get("HELP_TEXT_DIALOG_LOADDEFAULTS"));
	page.Add<Button>(DialogRect {.min = {260, 530}, .max = {540, 570}}, loadDefaults, Mid()).onClick =
	    [this, question = loadDefaults] { AskOkOrCancel(question, Action::LoadDefaultControls); };

	page.Add<BigButton>(_font, k_BackPosition, k_BackSize, std::u16string(texts.Get("HELP_TEXT_DIALOG_BACK")), LabelSide::Right,
	                    Look::LeftArrow)
	    .onClick = [this] { ShowPage(Page::Main, PageSwitch::CrossFade); };
}

void GameMenu::Ask(std::u16string text, Action yes)
{
	// A question with a Yes and a No: the question in the middle of a 500 by 200 box
	auto answers = std::make_unique<Dialog>();
	// The big text size (36 stored, decremented before the first measure), made smaller while the wrapped text is 125
	// or more high
	answers->Add<StaticText>(DialogRect {.min = {200, 220}, .max = {600, 350}}, text, Layout::Wrapped, k_Big).messageBox = true;
	// Yes (10002, the quit) at (200, 338) with a left arrow and No (10003) at (568, 338) with a right arrow, both 32.
	// Label sides: 2 the label centred under the button, 1 / 3 beside it on the left (right-justified at x0), 0 on the
	// right
	auto& yesButton =
	    answers->Add<BigButton>(_font, glm::ivec2(200, 338), k_ArrowSize, _yes, LabelSide::Right, Look::LeftArrow);
	yesButton.onClick = [this, yes] { Settle(yes); };
	auto& noButton = answers->Add<BigButton>(_font, glm::ivec2(568, 338), k_ArrowSize, _no, LabelSide::Left, Look::RightArrow);
	noButton.onClick = [this] { Settle(Action::None); };
	_question =
	    Question {.text = std::move(text), .answers = std::move(answers), .fade = Zoomer(), .yes = &yesButton, .no = &noButton};
	_question->fade.SetDestinationWithSpeedAndTime(1.0f, 0.0f, k_FadeInSeconds);
	CurrentDialog().Reset();
}

void GameMenu::Tell(std::u16string text, Action ok)
{
	auto answers = std::make_unique<Dialog>();
	// The big text size (36 stored, decremented before the first measure), made smaller while the wrapped text is 125
	// or more high
	answers->Add<StaticText>(DialogRect {.min = {200, 220}, .max = {600, 350}}, text, Layout::Wrapped, k_Big).messageBox = true;
	// One 150 x 32 "OK" button
	auto& okButton = answers->Add<Button>(DialogRect {.min = {325, 338}, .max = {475, 370}}, _accept, Mid());
	okButton.onClick = [this, ok] { Settle(ok); };
	_question = Question {.text = std::move(text), .answers = std::move(answers), .fade = Zoomer(), .ok = &okButton};
	_question->fade.SetDestinationWithSpeedAndTime(1.0f, 0.0f, k_FadeInSeconds);
	CurrentDialog().Reset();
}

void GameMenu::AskOkOrCancel(std::u16string text, Action ok)
{
	// The message box of a Cancel and an OK: Cancel where a question's Yes is, with its left arrow, and OK where its No
	// is, with its right arrow
	auto answers = std::make_unique<Dialog>();
	auto& message = answers->Add<StaticText>(DialogRect {.min = {200, 220}, .max = {600, 350}}, text, Layout::Wrapped, k_Big);
	message.messageBox = true;
	auto& cancelButton =
	    answers->Add<BigButton>(_font, glm::ivec2(200, 338), k_ArrowSize, _cancel, LabelSide::Right, Look::LeftArrow);
	cancelButton.onClick = [this] { Settle(Action::None); };
	auto& okButton =
	    answers->Add<BigButton>(_font, glm::ivec2(568, 338), k_ArrowSize, _accept, LabelSide::Left, Look::RightArrow);
	okButton.onClick = [this, ok] { Settle(ok); };
	_question = Question {.text = std::move(text),
	                      .answers = std::move(answers),
	                      .fade = Zoomer(),
	                      .ok = &okButton,
	                      .cancel = &cancelButton,
	                      .message = &message};
	_question->fade.SetDestinationWithSpeedAndTime(1.0f, 0.0f, k_FadeInSeconds);
	CurrentDialog().Reset();
}

void GameMenu::SetControlBindings(std::span<const control_bindings::Binding> bindings)
{
	std::ranges::copy(bindings.first(std::min(bindings.size(), _bindings.size())), _bindings.begin());
	RefreshControls();
}

void GameMenu::RefreshControls()
{
	// "<action> : <key> <mouse>", the mouse's name after a gap of five spaces for its picture
	std::vector<List::Item> items;
	_wheelMice.clear();
	for (size_t i = 0; i < _bindings.size(); ++i)
	{
		const auto& binding = _bindings.at(i);
		std::u16string text(_texts.Get(binding.name));
		text += u" : ";
		text += KeyText(binding);
		text += u" ";
		const auto mouseName = MouseTextName(binding.mouse);
		if (!mouseName.empty())
		{
			text += u"     (" + std::u16string(_texts.Get(mouseName)) + u")";
		}
		const auto cell = MouseCell(control_bindings::PictureOf(_bindings, i));
		items.push_back({.text = std::move(text),
		                 .mouseCell = cell ? std::optional(cell->first) : std::nullopt,
		                 .mouseMirrored = cell && cell->second});
		if (binding.mouse == Mouse::WheelUp || binding.mouse == Mouse::WheelDown)
		{
			_wheelMice.emplace_back(i, binding.mouse == Mouse::WheelUp);
		}
	}
	if (_controls != nullptr)
	{
		_controls->SetItems(std::move(items));
	}
}

void GameMenu::StartRedefine(size_t action)
{
	// The game's box of a Cancel and an OK, "<HELP_TEXT_DIALOG_KEYREMINDER> <action>:", with no key nor button yet
	_redefine = Redefine {.action = action};
	AskOkOrCancel(std::u16string(_texts.Get("HELP_TEXT_DIALOG_KEYREMINDER")) + u" " +
	                  std::u16string(_texts.Get(_bindings.at(action).name)) + u":",
	              Action::RedefineControl);
}

void GameMenu::ShowRedefineInput(std::u16string_view input)
{
	if (!_redefine || !_question)
	{
		return;
	}
	auto text = std::u16string(_texts.Get("HELP_TEXT_DIALOG_KEYREMINDER")) + u" " +
	            std::u16string(_texts.Get(_bindings.at(_redefine->action).name)) + u":\n" + std::u16string(input);
	if (_question->message != nullptr)
	{
		_question->message->text = text;
	}
	_question->text = std::move(text);
}

void GameMenu::BindingKey(SDL_Scancode key, bool shift, bool ctrl, bool alt)
{
	if (!_open || !_redefine || !_question)
	{
		return;
	}
	const auto code = input::direct_input::CodeOf(key);
	if (!code || !control_rebind::IsBindableKey(*code))
	{
		return;
	}
	_redefine->key = *code;
	_redefine->modifier = control_rebind::ModifierWith(*code, shift, ctrl, alt);
	_redefineByMouse = false;
	ShowRedefineInput(KeyText({.name = {}, .key = _redefine->key, .modifier = _redefine->modifier, .mouse = Mouse::None}));
}

void GameMenu::BindingMouse(glm::ivec2 point, Mouse mouse)
{
	if (!_open || !_redefine || !_question || mouse == Mouse::None)
	{
		return;
	}
	// not a press on the box's own OK or Cancel
	if ((_question->ok != nullptr && _question->ok->HitTest(point)) ||
	    (_question->cancel != nullptr && _question->cancel->HitTest(point)))
	{
		return;
	}
	_redefine->mouse = mouse;
	_redefineByMouse = true;
	ShowRedefineInput(u"     (" + std::u16string(_texts.Get(MouseTextName(mouse))) + u")");
}

void GameMenu::Settle(Action action)
{
	// The binding box's OK binds the key or the button pressed last, taken off the other actions; either answer ends it
	if (action == Action::RedefineControl && _redefine)
	{
		if (_redefineByMouse)
		{
			control_rebind::AssignMouse(_bindings, _redefine->action, _redefine->mouse);
		}
		else
		{
			control_rebind::AssignKey(_bindings, _redefine->action, _redefine->key, _redefine->modifier);
		}
		RefreshControls();
	}
	if (action == Action::LoadDefaultControls)
	{
		_bindings = k_Bindings;
		RefreshControls();
	}
	_redefine.reset();
	switch (action)
	{
	case Action::DeletePlayer:
		PrepareDeletion();
		[[fallthrough]];
	case Action::StartNewGame:
	case Action::Restart:
		KeepPlayerEdits();
		break;
	default:
		break;
	}
	_action = action;
	// The question goes once the click on its answer is over
	_answered = _question.has_value();
}

bool GameMenu::TellVideoChange(Page after, PageSwitch how)
{
	if (_settings.detail == _detailShown)
	{
		return false;
	}
	_detailShown = _settings.detail;
	_pageAfterTell = after;
	_switchAfterTell = how;
	Tell(_videoChange);
	return true;
}

void GameMenu::SelectOptionsTab(Page page)
{
	// On the Players page another tab, while leaving it starts the game again, asks first
	if (AskToRestartFirst(page))
	{
		return;
	}
	// On the Options page another tab than its own tells VIDEOCHANGE first, the tab kept. A tab hides every box before
	// it shows its page, so the page left goes at once, and the page fades in anew, its own tab too
	if (_page == Page::Options && page != Page::Options && TellVideoChange(page, PageSwitch::Replace))
	{
		return;
	}
	ShowPage(page, PageSwitch::Replace);
}

void GameMenu::LeaveOptions()
{
	// Maximum Detail is reported even when unchanged, since it sets the top level from the default 4
	if (_settings.detail != _detailApplied || _settings.detail >= graphics::detail_level::k_MenuTopEntry)
	{
		_detailChange = DetailChange {.from = _detailApplied, .to = _settings.detail};
		_detailApplied = _settings.detail;
	}
}

void GameMenu::ShowPage(Page page, PageSwitch how)
{
	// Inside the temple the options room shows the options on their own and the main menu never shows: going back to it,
	// by an options page's Back arrow, Escape or a notice's answer, closes the options, and the room then goes back to
	// the temple's main hall
	if (_insideTemple && page == Page::Main)
	{
		Close();
		return;
	}
	// Leaving the options' box, for its own tab again too: a tab hides every box before it shows its page
	if (_page == Page::Options || _page == Page::Advanced)
	{
		_optionsLeft = true;
	}
	CurrentDialog().Reset();
	if (_page == Page::Options && page != Page::Options)
	{
		LeaveOptions();
	}
	if (_page == Page::Players && page != Page::Players)
	{
		KeepPlayerEdits();
	}
	if (page == Page::Players && _page != Page::Players)
	{
		// Shown afresh, the page starts from the profile played
		_originalPlayer = _currentPlayer;
		_originalName = _currentPlayer.has_value() ? _playerNames.at(*_currentPlayer) : std::u16string {};
		_mustRestart = false;
		UpdatePlayersPage();
	}
	// Leaving the Controls page, by its Back or another tab, keeps its bindings with the profile
	if (_page == Page::Controls && page != Page::Controls)
	{
		_controlsLeft = true;
	}
	if (page == Page::Controls && _page != Page::Controls)
	{
		// Shown, the page picks its first action and binds none
		_pickedControl = 0;
		_redefine.reset();
	}
	_page = page;
	if (page == Page::Options)
	{
		_detailShown = _settings.detail; // each time it opens
		_pageAfterTell.reset();
	}
	if (page == Page::Options || page == Page::Advanced)
	{
		ShowOptionsBox();
	}
	CurrentDialog().Reset();
	_fades.Show(page, how);
	_profileShown = true;
}

void GameMenu::ShowOptionsBox()
{
	// The volume sliders are set again from the main volumes, so a slider dragged between two of its steps shows the
	// step the volume took. A leave just before keeps the volumes first, as the box left is done with before this one
	// shows
	if (_volumeSource)
	{
		const auto [sfx, music] = _volumeSource(_optionsLeft);
		_settings.sfxVolume = SliderOfVolume(sfx);
		_settings.musicVolume = SliderOfVolume(music);
		_sfxSlider->SetValue(_settings.sfxVolume);
		_musicSlider->SetValue(_settings.musicVolume);
	}
	// And the choices are taken again from the player's profile; the left-handed box stays as the hand is drawn. When the
	// box was just left, from one of its pages or its own tab, that leave keeps these very choices with the profile
	// first, so they stay
	if (_profileSource && !_optionsLeft)
	{
		if (const auto kept = _profileSource(); kept.has_value())
		{
			const bool leftHanded = _settings.leftHandedHand;
			TakeProfileSettings(_settings, *kept);
			_settings.leftHandedHand = leftHanded;
		}
	}
	for (const auto& show : _showOptionsChoices)
	{
		show();
	}
	for (const auto& show : _showAdvancedChoices)
	{
		show();
	}
}

void GameMenu::SetInsideTemple(bool inside)
{
	if (_insideTemple == inside)
	{
		return;
	}
	_insideTemple = inside;
	_optionsQuit->visible = !inside;
	for (const auto page : {Page::Options, Page::Players, Page::Advanced, Page::Controls})
	{
		if (const auto& dialog = _pages.at(static_cast<size_t>(page)); dialog != nullptr)
		{
			dialog->SetTabLabel(0, inside ? _worldRoomTab : _mainMenuTab);
		}
	}
}

void GameMenu::ShowCreatureHelp(bool on) noexcept
{
	_settings.creatureHelp = on;
	if (_creatureHelpBox != nullptr)
	{
		_creatureHelpBox->SetChecked(on);
	}
}

void GameMenu::Open()
{
	if (_open)
	{
		return;
	}
	_open = true;
	_question.reset();
	_page = Page::Main;
	CurrentDialog().Reset();
	// Over the game no box was shown: the first page fades in from nothing
	_fades.Show(Page::Main, PageSwitch::Replace);
	_profileShown = true;
}

void GameMenu::Close()
{
	if (_page == Page::Players)
	{
		KeepPlayerEdits();
	}
	if (_page == Page::Options)
	{
		LeaveOptions();
	}
	// The menu closing over the options' box leaves it
	if (_open && (_page == Page::Options || _page == Page::Advanced))
	{
		_optionsLeft = true;
	}
	// The menu closing, over any page, keeps the bindings with the profile, as the original's main menu does as it closes
	if (_open)
	{
		_controlsLeft = true;
	}
	_open = false;
	_question.reset();
	CurrentDialog().Reset();
	_fades.Hide();
}

Dialog& GameMenu::DialogOf(Page page) const
{
	return page == Page::Statistics ? _statistics->GetDialog() : *_pages.at(static_cast<size_t>(page));
}

void GameMenu::OpenStatistics()
{
	auto [figures, local] =
	    _statisticsSource ? _statisticsSource() : std::pair<statistics::BoxFigures, PlayerNames> {{}, PlayerNames::PLAYER_ONE};
	_statistics->Open(std::move(figures), local, false);
	// The main page's tab: every box hidden, then the statistics shown
	ShowPage(Page::Statistics, PageSwitch::Replace);
}

void GameMenu::Update(float deltaSeconds)
{
	_fades.Update(deltaSeconds);
	_statistics->Update(deltaSeconds);
	if (_question)
	{
		_question->fade.Update(deltaSeconds);
	}
	if (_open)
	{
		CurrentDialog().Update(_question ? 0.0f : deltaSeconds);
		if (_question)
		{
			_question->answers->Update(deltaSeconds);
		}
	}

	// a settings page turned: made again here, not inside its own button's click
	if (const auto wanted = std::exchange(_settingsPageWanted, std::nullopt); wanted.has_value())
	{
		OpenModSettings(wanted->first, wanted->second);
	}
	// an object panel's flat picture of the item picked, a GIF played
	if (_open && _page == Page::ModSettings && _shownObjects && _shownObjects->picture != nullptr && _settingsMod && _mods &&
	    _mods->pictureOf)
	{
		_shownObjects->seconds += deltaSeconds;
		const auto strip = _shownObjects->strip ? std::optional(_objectPanels[_shownObjects->list].picture) : std::nullopt;
		_shownObjects->picture->SetPicture(_mods->pictureOf(*_settingsMod, _shownObjects->list,
		                                                    GetSettingsListItem(_shownObjects->list), strip,
		                                                    static_cast<uint64_t>(_shownObjects->seconds * 1000.0f)));
	}
	// a mod's settings page's preview of the item picked, drawn this frame and shown the next
	if (_open && _page == Page::ModSettings && _settingsPreview && _settingsMod && _mods && _mods->previewOf &&
	    !_settingsPreview->items.empty())
	{
		auto& preview = *_settingsPreview;
		preview.seconds += deltaSeconds;
		const auto picked = std::min(GetSettingsListItem(preview.list), preview.items.size() - 1);
		const auto& item = preview.items.at(picked);
		const auto prefix = preview.list + "." + item + ".";
		std::vector<std::pair<std::string, int64_t>> values;
		for (const auto& setting : _mods->mods.at(*_settingsMod).settings)
		{
			if (setting.name.starts_with(prefix))
			{
				values.emplace_back(setting.name.substr(prefix.size()), setting.value);
			}
		}
		preview.box->picture = _mods->previewOf(*_settingsMod, preview.list, item, values, preview.seconds, preview.box->yaw);
	}

	// The wheel turns over a picture every tenth of a second, resting one in five
	_wheelTime += deltaSeconds;
	const auto frame = static_cast<int>(_wheelTime * 10.0f) % 5;
	for (const auto& [index, up] : _wheelMice)
	{
		// The wheel turns the four frames one way scrolling up and the other scrolling down, then rests
		auto cell = 11;
		if (frame < 4)
		{
			cell = up ? 12 + frame : 15 - frame;
		}
		_controls->SetMouseCell(index, cell);
	}
}

void GameMenu::MouseMove(glm::ivec2 point)
{
	if (_open)
	{
		(_question ? *_question->answers : CurrentDialog()).MouseMove(point);
	}
}

void GameMenu::MouseDown(glm::ivec2 point, bool doubleClick)
{
	if (!_open)
	{
		return;
	}
	(_question ? *_question->answers : CurrentDialog()).MouseDown(point);
	// A double click on the Controls page's list, on the action its last click picked, binds that action anew; it
	// clicks as it does
	if (doubleClick && !_question && _page == Page::Controls && _controls != nullptr &&
	    CurrentDialog().GetFocus() == _controls && _controls->GetSelection() == std::optional(_pickedControl))
	{
		_clicked = true;
		StartRedefine(_pickedControl);
	}
}

GameMenu::Action GameMenu::MouseUp(glm::ivec2 point)
{
	if (!_open)
	{
		return Action::None;
	}
	if ((_question ? *_question->answers : CurrentDialog()).MouseUp(point))
	{
		_clicked = true;
	}
	return FinishAnswer();
}

GameMenu::Action GameMenu::FinishAnswer()
{
	if (std::exchange(_answered, false))
	{
		// the box back at once whole, as the question goes
		_question.reset();
		_fades.SnapShown();
		// the box's return: the kept tab, or from Options the main page (the options box hides)
		const auto how = _pageAfterTell.has_value() ? _switchAfterTell : PageSwitch::CrossFade;
		if (const auto page = PageAfterAnswer(std::exchange(_pageAfterTell, std::nullopt), _page); page.has_value())
		{
			ShowPage(*page, how);
		}
	}
	return std::exchange(_action, Action::None);
}

GameMenu::Action GameMenu::TextInput(std::u16string_view text)
{
	if (!_open)
	{
		return Action::None;
	}
	if (!_question)
	{
		CurrentDialog().TextInput(text);
		return Action::None;
	}
	// A question's Yes or No by its first letter, as the game's message boxes take a character
	for (const auto letter : text)
	{
		const auto answer = dialog_keys::AnswerOfLetter(letter, _yesLetter, _noLetter);
		auto* const button = answer == dialog_keys::Answer::Yes  ? _question->yes
		                     : answer == dialog_keys::Answer::No ? _question->no
		                                                         : nullptr;
		if (button != nullptr)
		{
			button->Activate(glm::ivec2(0));
			return FinishAnswer();
		}
	}
	return Action::None;
}

GameMenu::Action GameMenu::KeyDown(int key, bool shift)
{
	if (!_open)
	{
		return Action::None;
	}
	if (_question)
	{
		// Return answers a box's OK, as the game's message boxes do; a question with a Yes and a No has none
		if (dialog_keys::IsReturn(key) && _question->ok != nullptr)
		{
			_question->ok->Activate(glm::ivec2(0));
			return FinishAnswer();
		}
		return Action::None;
	}
	if (_page == Page::Players && dialog_keys::IsReturn(key))
	{
		KeepPlayerEdits();
	}
	CurrentDialog().KeyDown(key, shift);
	return Action::None;
}

GameMenu::Action GameMenu::Escape()
{
	if (!_open)
	{
		return Action::None;
	}
	if (_question)
	{
		// A box with a Cancel takes Escape as its Cancel
		if (_question->cancel != nullptr)
		{
			_question->cancel->Activate(glm::ivec2(0));
			return FinishAnswer();
		}
		switch (EscapeOverQuestion(_pageAfterTell.has_value(), _page == Page::Main))
		{
		case EscapeOverQuestionResult::Answer: // the notice's «OK»
			_question.reset();
			_fades.SnapShown();
			ShowPage(*std::exchange(_pageAfterTell, std::nullopt), _switchAfterTell);
			return Action::None;
		case EscapeOverQuestionResult::Continue: // Continue: the menu closes and the game goes on
			_question.reset();
			return Action::Continue;
		case EscapeOverQuestionResult::Nothing:
			break;
		}
		return Action::None;
	}
	if (_page == Page::Players)
	{
		KeepPlayerEdits();
	}
	// Each page answers Escape its own way (EscapeAnswerOf): the first page does not let Escape out of it, the menu
	// staying open until its Continue; the Players page not while leaving it would start the game again; the Options
	// and Advanced pages tell a changed detail first; any other hides the box shown, back to the first page
	const auto box = _page == Page::Main       ? EscapeBox::MainPage
	                 : _page == Page::Options  ? EscapeBox::OptionsPage
	                 : _page == Page::Advanced ? EscapeBox::AdvancedPage
	                 : _page == Page::Players  ? EscapeBox::PlayersPage
	                                           : EscapeBox::OtherPage;
	switch (EscapeAnswerOf(box, _settings.detail != _detailShown, _page == Page::Players && IsRestartPending()))
	{
	case EscapeAnswer::TellDetailChange:
		static_cast<void>(TellVideoChange(Page::Main, PageSwitch::CrossFade));
		break;
	case EscapeAnswer::BackOut:
		ShowPage(Page::Main, PageSwitch::CrossFade);
		break;
	case EscapeAnswer::Nothing:
	case EscapeAnswer::OwnCancel:
		break;
	}
	return Action::None;
}

void GameMenu::Draw(const DialogPainter& painter) const
{
	// The page left fades out under the one shown, taking no input
	if (const auto leaving = _fades.Leaving(); leaving.has_value() && leaving->second > 0.0f)
	{
		painter.SetAlpha(leaving->second);
		DialogOf(leaving->first).Draw(painter, false);
	}
	const auto shown = _fades.Shown();
	const auto fade = shown.has_value() ? shown->second : 0.0f;
	if (fade <= 0.0f)
	{
		painter.SetAlpha(1.0f);
		return;
	}
	// The menu dims to a quarter while a question holds it
	painter.SetAlpha(_question ? AlphaBehindQuestion(fade, _question->fade.value) : fade);
	CurrentDialog().Draw(painter, _open && !_question);
	if (_question)
	{
		// An opaque box over the menu, fading in by itself, whatever the menu's own fade
		painter.SetAlpha(std::clamp(_question->fade.value, 0.0f, 1.0f));
		painter.DrawBackground(GetQuestionRect(), glm::vec3(1.0f), true, DialogPainter::Edges::All);
		_question->answers->Draw(painter, _open);
	}
	painter.SetAlpha(1.0f);
}
