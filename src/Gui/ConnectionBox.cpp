/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ConnectionBox.h"

#include <algorithm>
#include <string_view>

#include "ConnectionBoxRules.h"
#include "Controls.h"
#include "TextDatabase.h"

using namespace openblack::gui;

namespace
{
constexpr float k_FadeInSeconds = 0.5f;
constexpr float k_FadeOutSeconds = 0.2f;
/// The band under the title: light grey at half the opacity of the box
constexpr glm::vec4 k_BandColour {224.0f / 255.0f, 224.0f / 255.0f, 224.0f / 255.0f, 0.5f};

constexpr std::string_view k_TitleText = "HELP_TEXT_MPFE_TITLE_CHOOSE_CONNECTION";
constexpr std::string_view k_BackText = "HELP_TEXT_DIALOG_BACK";
constexpr std::string_view k_ContinueText = "HELP_TEXT_DIALOG_ADDITION_96";
} // namespace

ConnectionBox::ConnectionBox(const TextDatabase& texts, const GameFont& font)
{
	using Look = BigButton::Look;
	using LabelSide = BigButton::LabelSide;
	// The controls in the order of the game: the two arrows, the title and the list
	auto& back = _dialog.Add<BigButton>(font, k_BackPosition, k_ArrowSize, std::u16string(texts.Get(k_BackText)),
	                                    LabelSide::Right, Look::LeftArrow);
	back.onClick = [this] {
		_answer = {.choice = Choice::Back, .connection = std::nullopt};
		Hide();
	};

	_continue = &_dialog.Add<BigButton>(font, k_ContinuePosition, k_ArrowSize, std::u16string(texts.Get(k_ContinueText)),
	                                    LabelSide::Left, Look::RightArrow);
	_continue->onClick = [this] {
		if (!ContinueShows())
		{
			return;
		}
		_answer = {.choice = Choice::Continue, .connection = _list->GetSelection()};
		Hide();
	};

	_dialog.Add<StaticText>(k_Title, std::u16string(texts.Get(k_TitleText)), StaticText::Layout::Centre);
	_list = &_dialog.Add<List>(font, k_List, DialogPainter::k_BigTextSize, false, true, true);
	_continue->visible = false;
}

ConnectionBox::~ConnectionBox() = default;

void ConnectionBox::Show(std::vector<std::u16string> lines)
{
	std::vector<List::Item> items;
	items.reserve(lines.size());
	for (auto& line : lines)
	{
		items.push_back({.text = std::move(line), .mouseCell = std::nullopt, .mouseMirrored = false});
	}
	const auto count = items.size();
	_list->SetItems(std::move(items));
	_list->SetSelection(connection_box::FirstPick(count));
	_answer = {};
	_active = true;
	_dialog.Reset();
	FollowSelection();
	_fade.SetPosition(0.0f);
	_fade.SetDestinationWithSpeedAndTime(1.0f, 0.0f, k_FadeInSeconds);
}

void ConnectionBox::PutAway()
{
	if (_active)
	{
		Hide();
	}
}

void ConnectionBox::Hide()
{
	_active = false;
	_dialog.Reset();
	_fade.SetDestinationWithSpeedAndTime(0.0f, 0.0f, k_FadeOutSeconds);
}

std::optional<size_t> ConnectionBox::GetSelection() const noexcept
{
	return _list->GetSelection();
}

void ConnectionBox::Select(std::optional<size_t> selection)
{
	_list->SetSelection(selection.has_value() && *selection < _list->GetItems().size() ? selection : std::nullopt);
	FollowSelection();
}

bool ConnectionBox::ContinueShows() const noexcept
{
	return connection_box::ContinueShows(_list->GetSelection(), _list->GetItems().size());
}

void ConnectionBox::FollowSelection()
{
	_continue->visible = ContinueShows();
}

void ConnectionBox::MouseMove(glm::ivec2 point)
{
	if (_active)
	{
		_dialog.MouseMove(point);
	}
}

void ConnectionBox::MouseDown(glm::ivec2 point)
{
	if (_active)
	{
		_dialog.MouseDown(point);
		FollowSelection();
	}
}

bool ConnectionBox::MouseUp(glm::ivec2 point)
{
	if (!_active)
	{
		return false;
	}
	const bool acted = _dialog.MouseUp(point);
	FollowSelection();
	return acted;
}

void ConnectionBox::KeyDown(int key)
{
	if (_active)
	{
		_dialog.KeyDown(key);
		FollowSelection();
	}
}

void ConnectionBox::Update(float deltaSeconds)
{
	_fade.Update(deltaSeconds);
	if (_active)
	{
		_dialog.Update(deltaSeconds);
		FollowSelection();
	}
}

void ConnectionBox::Draw(const DialogPainter& painter) const
{
	if (!IsVisible())
	{
		return;
	}
	const auto alpha = std::clamp(_fade.GetValue(), 0.0f, 1.0f);
	painter.SetAlpha(alpha);
	// The band under the title comes first, under the box, as the skirmish box's does
	const auto& band = k_Title;
	painter.DrawShape(
	    {glm::vec2(band.min), glm::vec2(band.max.x, band.min.y), glm::vec2(band.max), glm::vec2(band.min.x, band.max.y)},
	    {k_BandColour, k_BandColour, k_BandColour, k_BandColour});
	painter.DrawBackground(k_Box, glm::vec3(1.0f), false, DialogPainter::Edges::All);
	painter.SetAlpha(alpha);
	// While the box fades out, no control lights up
	_dialog.Draw(painter, _active);
	painter.SetAlpha(1.0f);
}
