/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ChannelSelectorBox.h"

#include <algorithm>
#include <string_view>

#include "ChannelSelectorRules.h"
#include "Controls.h"
#include "TextDatabase.h"

using namespace openblack::gui;

namespace
{
constexpr float k_FadeInSeconds = 0.5f;
constexpr float k_FadeOutSeconds = 0.2f;
/// The bands under the title and the instructions: light grey at half the opacity of the box
constexpr glm::vec4 k_BandColour {224.0f / 255.0f, 224.0f / 255.0f, 224.0f / 255.0f, 0.5f};

constexpr std::string_view k_TitleText = "HELP_TEXT_DIALOG_ADDITION_55";
constexpr std::string_view k_InstructionsText = "HELP_TEXT_DIALOG_ADDITION_12";
constexpr std::string_view k_GamesTitleText = "HELP_TEXT_DIALOG_ADDITION_47";
constexpr std::string_view k_PlayersTitleText = "HELP_TEXT_DIALOG_ADDITION_112";
constexpr std::string_view k_BackText = "HELP_TEXT_DIALOG_BACK";
constexpr std::string_view k_JoinText = "HELP_TEXT_DIALOG_ADDITION_76";

std::vector<List::Item> Items(std::vector<std::u16string> lines)
{
	std::vector<List::Item> items;
	items.reserve(lines.size());
	for (auto& line : lines)
	{
		items.push_back({.text = std::move(line), .mouseCell = std::nullopt, .mouseMirrored = false});
	}
	return items;
}

void DrawBand(const openblack::gui::DialogPainter& painter, const DialogRect& band)
{
	painter.DrawShape(
	    {glm::vec2(band.min), glm::vec2(band.max.x, band.min.y), glm::vec2(band.max), glm::vec2(band.min.x, band.max.y)},
	    {k_BandColour, k_BandColour, k_BandColour, k_BandColour});
}
} // namespace

ChannelSelectorBox::ChannelSelectorBox(const TextDatabase& texts, const GameFont& font)
{
	using Look = BigButton::Look;
	using LabelSide = BigButton::LabelSide;
	using Layout = StaticText::Layout;
	constexpr auto k_Mid = DialogPainter::k_MidTextSize;
	auto& back = _dialog.Add<BigButton>(font, k_BackPosition, k_ArrowSize, std::u16string(texts.Get(k_BackText)),
	                                    LabelSide::Right, Look::LeftArrow);
	back.onClick = [this] {
		_answer = {.choice = Choice::Back, .game = std::nullopt};
		Hide();
	};
	_next = &_dialog.Add<BigButton>(font, k_NextPosition, k_ArrowSize, std::u16string(texts.Get(k_JoinText)), LabelSide::Left,
	                                Look::RightArrow);
	_next->onClick = [this] {
		if (!NextShows())
		{
			return;
		}
		_answer = {.choice = Choice::Join, .game = _games->GetSelection()};
		Hide();
	};
	_dialog.Add<StaticText>(k_Title, std::u16string(texts.Get(k_TitleText)), Layout::Centre);
	_instructions = &_dialog.Add<StaticText>(k_Instructions, std::u16string(texts.Get(k_InstructionsText)), Layout::Wrapped);
	_dialog.Add<StaticText>(k_GamesTitle, std::u16string(texts.Get(k_GamesTitleText)), Layout::Left, k_Mid);
	_games = &_dialog.Add<List>(font, k_Games, k_Mid, false, true, true);
	_playersTitle =
	    &_dialog.Add<StaticText>(k_PlayersTitle, std::u16string(texts.Get(k_PlayersTitleText)), Layout::Right, k_Mid);
	// The players' list lights up no line
	_players = &_dialog.Add<List>(font, k_Players, k_Mid, false, true, false);
	_next->visible = false;
}

ChannelSelectorBox::~ChannelSelectorBox() = default;

void ChannelSelectorBox::Show(std::vector<std::u16string> games, PlayersOf playersOf)
{
	_playersOf = std::move(playersOf);
	_games->SetItems(Items(std::move(games)));
	_games->SetSelection(std::nullopt);
	_shownFor.reset();
	_answer = {};
	_active = true;
	_dialog.Reset();
	FollowSelection();
	_fade.SetPosition(0.0f);
	_fade.SetDestinationWithSpeedAndTime(1.0f, 0.0f, k_FadeInSeconds);
}

void ChannelSelectorBox::PutAway()
{
	if (_active)
	{
		Hide();
	}
}

void ChannelSelectorBox::Hide()
{
	_active = false;
	_dialog.Reset();
	_fade.SetDestinationWithSpeedAndTime(0.0f, 0.0f, k_FadeOutSeconds);
}

std::optional<size_t> ChannelSelectorBox::GetSelection() const noexcept
{
	return _games->GetSelection();
}

void ChannelSelectorBox::Select(std::optional<size_t> selection)
{
	_games->SetSelection(selection.has_value() && *selection < _games->GetItems().size() ? selection : std::nullopt);
	FollowSelection();
}

bool ChannelSelectorBox::NextShows() const noexcept
{
	return channel_selector::NextShows(_games->GetSelection(), _games->GetItems().size());
}

bool ChannelSelectorBox::InstructionsShow() const noexcept
{
	return _instructions->visible;
}

void ChannelSelectorBox::FollowSelection()
{
	const bool picked = NextShows();
	_next->visible = picked;
	_instructions->visible = !picked;
	_playersTitle->visible = picked;
	_players->visible = picked;
	// A new pick lists the players of its game
	const auto pick = picked ? _games->GetSelection() : std::nullopt;
	if (pick != _shownFor)
	{
		_shownFor = pick;
		_players->SetItems(pick.has_value() && _playersOf ? Items(_playersOf(*pick)) : std::vector<List::Item> {});
	}
}

void ChannelSelectorBox::MouseMove(glm::ivec2 point)
{
	if (_active)
	{
		_dialog.MouseMove(point);
	}
}

void ChannelSelectorBox::MouseDown(glm::ivec2 point)
{
	if (_active)
	{
		_dialog.MouseDown(point);
		FollowSelection();
	}
}

bool ChannelSelectorBox::MouseUp(glm::ivec2 point)
{
	if (!_active)
	{
		return false;
	}
	const bool acted = _dialog.MouseUp(point);
	FollowSelection();
	return acted;
}

void ChannelSelectorBox::KeyDown(int key)
{
	if (_active)
	{
		_dialog.KeyDown(key);
		FollowSelection();
	}
}

void ChannelSelectorBox::Update(float deltaSeconds)
{
	_fade.Update(deltaSeconds);
	if (_active)
	{
		_dialog.Update(deltaSeconds);
		FollowSelection();
	}
}

void ChannelSelectorBox::Draw(const DialogPainter& painter) const
{
	if (!IsVisible())
	{
		return;
	}
	const auto alpha = std::clamp(_fade.GetValue(), 0.0f, 1.0f);
	painter.SetAlpha(alpha);
	DrawBand(painter, k_Title);
	if (_instructions->visible)
	{
		DrawBand(painter, k_Instructions);
	}
	painter.DrawBackground(k_Box, glm::vec3(1.0f), false, DialogPainter::Edges::All);
	painter.SetAlpha(alpha);
	_dialog.Draw(painter, _active);
	painter.SetAlpha(1.0f);
}
