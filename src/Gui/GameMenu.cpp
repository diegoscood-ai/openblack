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
constexpr size_t k_ModRows = 8;
constexpr int k_ModFirstTop = 120;
constexpr int k_ModRowSpacing = 48;
constexpr int k_ModPreviewLeft = 60;
constexpr int k_ModBoxLeft = 104;
constexpr int k_ModTextLeft = 154;
constexpr int k_ModRowHeight = 32;
constexpr int k_ModSettingsLeft = 610;
// A mod's settings page: a row a setting, its label at x 60 and its control at x 420
constexpr int k_SettingLabelLeft = 60;
constexpr int k_SettingControlLeft = 420;
constexpr int k_SettingControlRight = 700;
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

std::u16string openblack::gui::MenuModRoleLabel(std::u16string_view label, int online)
{
	std::u16string text(label);
	if (online == 1)
	{
		text.append(u" [client]");
	}
	else if (online == 2)
	{
		text.append(u" [offline]");
	}
	return text;
}

std::u16string openblack::gui::MenuModRowText(std::u16string_view label, std::u16string_view refused)
{
	std::u16string text(label);
	if (!refused.empty())
	{
		text.append(u": refused, ").append(refused);
	}
	return text;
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

void GameMenu::BuildMods(const TextDatabase& texts)
{
	// The mods of the mods folder, a preview and a switch each: the user's choice of 2026-10-21, a page of the main
	// menu's own since 2026-12-10, not a page of the original
	auto tabs = MainTabs(texts);
	tabs.at(k_ModsTab).onSelect = nullptr;
	auto& page = *(_pages[static_cast<size_t>(Page::Mods)] = std::make_unique<Dialog>(std::move(tabs), k_ModsTab));
	page.Add<StaticText>(DialogRect {.min = {50, 60}, .max = {750, 100}}, _mods->heading, Layout::Wrapped);
	const auto shown = std::min(_mods->mods.size(), k_ModRows);
	for (size_t i = 0; i < shown; ++i)
	{
		const int top = k_ModFirstTop + (static_cast<int>(i) * k_ModRowSpacing);
		const auto& mod = _mods->mods.at(i);
		page.Add<Picture>(
		    DialogRect {.min = {k_ModPreviewLeft, top}, .max = {k_ModPreviewLeft + k_ModRowHeight, top + k_ModRowHeight}},
		    mod.preview);
		auto& box = page.Add<CheckBox>(_font, glm::ivec2(k_ModBoxLeft, top), std::u16string {}, mod.enabled);
		box.onChange = [this, i, &box](bool checked) {
			auto& entry = _mods->mods.at(i);
			if (_mods->onSwitch && _mods->onSwitch(i, checked))
			{
				entry.enabled = checked;
			}
			else
			{
				box.SetChecked(entry.enabled);
			}
		};
		// a mod the load order refuses is greyed, with why after its name
		page.Add<StaticText>(DialogRect {.min = {k_ModTextLeft, top}, .max = {k_ModSettingsLeft - 10, top + k_ModRowHeight}},
		                     MenuModRowText(mod.label, mod.refused), Layout::Left, DialogPainter::MidTextSize())
		    .greyed = !mod.refused.empty();
		if (!mod.settings.empty())
		{
			page.Add<Button>(DialogRect {.min = {k_ModSettingsLeft, top}, .max = {750, top + k_ModRowHeight}}, u"Settings",
			                 DialogPainter::MidTextSize())
			    .onClick = [this, i] { OpenModSettings(i); };
		}
	}
	if (_mods->mods.size() > shown)
	{
		const int top = k_ModFirstTop + (static_cast<int>(shown) * k_ModRowSpacing);
		page.Add<StaticText>(DialogRect {.min = {k_ModTextLeft, top}, .max = {750, top + k_ModRowHeight}},
		                     u"+ " + ToUtf16(std::to_string(_mods->mods.size() - shown)), Layout::Left,
		                     DialogPainter::MidTextSize());
	}

	page.Add<BigButton>(_font, k_BackPosition, k_BackSize, std::u16string(texts.Get("HELP_TEXT_DIALOG_BACK")), LabelSide::Right,
	                    Look::LeftArrow)
	    .onClick = [this] { ShowPage(Page::Main, PageSwitch::CrossFade); };
}

void GameMenu::OpenModSettings(size_t index)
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
	const auto shown = std::min(mod.settings.size(), k_ModRows);
	for (size_t i = 0; i < shown; ++i)
	{
		const int top = k_ModFirstTop + (static_cast<int>(i) * k_ModRowSpacing);
		const auto& setting = mod.settings.at(i);
		const auto label = setting.play ? setting.label + u" (from the next game)" : setting.label;
		page.Add<StaticText>(
		    DialogRect {.min = {k_SettingLabelLeft, top}, .max = {k_SettingControlLeft - 10, top + k_ModRowHeight}}, label,
		    Layout::Left, DialogPainter::MidTextSize());
		// a change is kept only when the game takes it; else the control goes back
		const auto keep = [this, index, i](int64_t value) {
			auto& kept = _mods->mods.at(index).settings.at(i);
			if (_mods->onSetting && _mods->onSetting(index, i, value))
			{
				kept.value = value;
				return true;
			}
			return false;
		};
		switch (setting.kind)
		{
		case 0: // a toggle
		{
			auto& box = page.Add<CheckBox>(_font, glm::ivec2(k_SettingControlLeft, top), std::u16string {}, setting.value != 0);
			box.onChange = [keep, &box, this, index, i](bool checked) {
				if (!keep(checked ? 1 : 0))
				{
					box.SetChecked(_mods->mods.at(index).settings.at(i).value != 0);
				}
			};
			break;
		}
		case 2: // a choice: a button naming it, each click the next
		{
			auto& button = page.Add<Button>(
			    DialogRect {.min = {k_SettingControlLeft, top}, .max = {k_SettingControlRight, top + k_ModRowHeight}},
			    setting.choices.at(static_cast<size_t>(setting.value)), DialogPainter::MidTextSize());
			button.onClick = [keep, &button, this, index, i] {
				const auto& kept = _mods->mods.at(index).settings.at(i);
				const auto next = (kept.value + 1) % static_cast<int64_t>(kept.choices.size());
				if (keep(next))
				{
					button.label = kept.choices.at(static_cast<size_t>(next));
				}
			};
			break;
		}
		default: // a slider of whole numbers, its value beside it
		{
			const auto span = static_cast<float>(setting.most - setting.least);
			auto& slider = page.Add<Slider>(
			    DialogRect {.min = {k_SettingControlLeft, top}, .max = {k_SettingControlRight, top + k_ModRowHeight}},
			    std::u16string {}, static_cast<float>(setting.value - setting.least) / span);
			auto& shownValue =
			    page.Add<StaticText>(DialogRect {.min = {k_SettingControlRight + 10, top}, .max = {790, top + k_ModRowHeight}},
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
			break;
		}
		}
	}
	page.Add<BigButton>(_font, k_BackPosition, k_BackSize, std::u16string(_texts.Get("HELP_TEXT_DIALOG_BACK")),
	                    LabelSide::Right, Look::LeftArrow)
	    .onClick = [this] { ShowPage(Page::Mods, PageSwitch::CrossFade); };
	ShowPage(Page::ModSettings, PageSwitch::CrossFade);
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
