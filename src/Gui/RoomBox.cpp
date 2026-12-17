/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "RoomBox.h"

#include <algorithm>
#include <iterator>
#include <string_view>

#include "Controls.h"
#include "TextDatabase.h"

using namespace openblack::gui;
using openblack::ecs::win_conditions::Type;

namespace
{
constexpr float k_FadeInSeconds = 0.5f;
constexpr float k_FadeOutSeconds = 0.2f;
constexpr int k_ValueTextSize = 40;

std::vector<List::Item> Items(const std::vector<std::u16string>& lines)
{
	std::vector<List::Item> items;
	items.reserve(lines.size());
	for (const auto& line : lines)
	{
		items.push_back({.text = line, .mouseCell = std::nullopt, .mouseMirrored = false});
	}
	return items;
}

std::u16string Number(int32_t value)
{
	const auto text = std::to_string(value);
	return {text.begin(), text.end()};
}

std::vector<Dialog::Tab> Tabs(const TextDatabase& texts, RoomBox& box)
{
	using openblack::gui::room_box::Tab;
	// On the local network the players' and the clans' tabs have no label and open nothing
	return {
	    {.label = std::u16string(texts.Get("HELP_TEXT_PAUSE_STATS_126")),
	     .onSelect = [&box] { box.OpenTab(Tab::Teams); },
	     .textSize = std::nullopt},
	    {.label = std::u16string(texts.Get("HELP_TEXT_PAUSE_STATS_127")),
	     .onSelect = [&box] { box.OpenTab(Tab::Lands); },
	     .textSize = std::nullopt},
	    {.label = {}, .onSelect = {}, .textSize = std::nullopt},
	    {.label = {}, .onSelect = {}, .textSize = std::nullopt},
	};
}
} // namespace

RoomBox::RoomBox(const TextDatabase& texts, const GameFont& font)
    : _dialog(Tabs(texts, *this), 0, k_Box)
    , _texts(texts)
{
	using Look = BigButton::Look;
	using LabelSide = BigButton::LabelSide;
	using Layout = StaticText::Layout;
	constexpr auto k_Mid = DialogPainter::k_MidTextSize;
	for (size_t i = 0; i < _conditionNames.size(); ++i)
	{
		_conditionNames.at(i) = std::u16string(texts.Get(room_box::k_ConditionTexts.at(i)));
	}
	_caption = &_dialog.Add<StaticText>(k_Caption, std::u16string(), Layout::Centre, k_Mid);
	_players = &_dialog.Add<List>(font, k_Players, k_Mid, false, true, false);

	auto& back =
	    _dialog.Add<BigButton>(font, k_BackPosition, k_ArrowSize, std::u16string(texts.Get("HELP_TEXT_DIALOG_TATOOBACK")),
	                           LabelSide::Right, Look::LeftArrow);
	back.SetLabelSize(DialogPainter::k_BigTextSize);
	back.onClick = [this] {
		if (room_box::BackLeaves(_tab))
		{
			_answer = Choice::Leave;
			Hide();
			return;
		}
		OpenTab(room_box::Tab::Teams);
	};
	_start = &_dialog.Add<BigButton>(font, k_StartPosition, k_ArrowSize, std::u16string(texts.Get("HELP_TEXT_PAUSE_STATS_132")),
	                                 LabelSide::Left, Look::RightArrow);
	_start->SetLabelSize(DialogPainter::k_BigTextSize);
	_start->onClick = [this] {
		if (StartShows())
		{
			_answer = Choice::Start;
		}
	};

	_conditions = &_dialog.Add<List>(font, k_Conditions, k_Mid, false, true, true);
	_conditions->onClick = [this] { SelectCondition(_conditions->GetSelection()); };
	_conditionTitle = &_dialog.Add<StaticText>(
	    k_ConditionTitle, std::u16string(texts.Get("HELP_TEXT_MULTIPLAYER_SELECT_CONDITION")), Layout::Centre, k_Mid);
	for (size_t i = 0; i < _conditionBoxes.size(); ++i)
	{
		auto& box = _dialog.Add<CheckBox>(font, glm::ivec2(k_ConditionBoxX, 0), k_ConditionBoxSize, std::u16string(),
		                                  LabelSide::Right, false);
		box.onChange = [this, i](bool ticked) {
			room_box::Tick(_choices, static_cast<Type>(i), ticked);
			_choicesChanged = true;
			_conditions->SetSelection(i);
			SelectCondition(i);
		};
		_conditionBoxes.at(i) = &box;
	}
	_valueLabel = &_dialog.Add<StaticText>(k_ValueLabel, std::u16string(texts.Get("HELP_TEXT_MULTIPLAYER_CONDITION_VALUE")),
	                                       Layout::Left, k_Mid);
	_value = &_dialog.Add<StaticText>(k_Value, std::u16string(), Layout::Centre, k_ValueTextSize);
	const auto step = [this](bool up) {
		if (const auto line = _conditions->GetSelection(); line.has_value())
		{
			room_box::StepTarget(_choices, static_cast<Type>(*line), false, up);
			_choicesChanged = true;
		}
	};
	_valueDown =
	    &_dialog.Add<BigButton>(font, k_ValueDown, k_StepArrowSize, std::u16string(), LabelSide::Right, Look::LeftArrow);
	_valueDown->onClick = [step] { step(false); };
	_valueUp = &_dialog.Add<BigButton>(font, k_ValueUp, k_StepArrowSize, std::u16string(), LabelSide::Right, Look::RightArrow);
	_valueUp->onClick = [step] { step(true); };
	_timeLabel = &_dialog.Add<StaticText>(k_TimeLabel, std::u16string(texts.Get("HELP_TEXT_MULTIPLAYER_TIMELIMIT")),
	                                      Layout::Left, k_Mid);
	_time = &_dialog.Add<StaticText>(k_Time, std::u16string(), Layout::Centre, k_ValueTextSize);
	_timeDown = &_dialog.Add<BigButton>(font, k_TimeDown, k_StepArrowSize, std::u16string(), LabelSide::Right, Look::LeftArrow);
	_timeDown->onClick = [this] {
		room_box::StepTimeLimit(_choices, false, false);
		_choicesChanged = true;
	};
	_timeUp = &_dialog.Add<BigButton>(font, k_TimeUp, k_StepArrowSize, std::u16string(), LabelSide::Right, Look::RightArrow);
	_timeUp->onClick = [this] {
		room_box::StepTimeLimit(_choices, false, true);
		_choicesChanged = true;
	};
	_lands = &_dialog.Add<List>(font, k_Lands, k_Mid, false, true, true);
	_selectLand = &_dialog.Add<Button>(k_SelectLand, std::u16string(texts.Get("HELP_TEXT_DIALOG_ADDITION_96")), k_Mid);
	_selectLand->onClick = [this] {
		if (const auto land = _lands->GetSelection(); land.has_value())
		{
			SelectLand(*land, _templates);
		}
	};
	_ready = &_dialog.Add<CheckBox>(font, k_ReadyPosition, k_ArrowSize,
	                                std::u16string(texts.Get("HELP_TEXT_MULTIPLAYER_READY")), LabelSide::Right, false);
	_ready->onChange = [this](bool ready) { _readyChange = ready; };
}

RoomBox::~RoomBox() = default;

void RoomBox::Show(View view)
{
	_tab = room_box::Tab::Teams;
	_dialog.SelectTab(0);
	_choices = {};
	_choices.start = view.start;
	_conditions->SetSelection(std::nullopt);
	_lands->SetSelection(std::nullopt);
	_answer = Choice::None;
	_active = true;
	_dialog.Reset();
	Refresh(std::move(view));
	_fade.SetPosition(0.0f);
	_fade.SetDestinationWithSpeedAndTime(1.0f, 0.0f, k_FadeInSeconds);
}

void RoomBox::Refresh(View view)
{
	_view = std::move(view);
	// The host's own choices stay the host's; a player shows those the host sent
	if (!_view.host)
	{
		_choices.start = _view.start;
	}
	Follow();
}

void RoomBox::OpenTab(room_box::Tab tab)
{
	if (!room_box::TabOpens(tab, true))
	{
		return;
	}
	_tab = tab;
	_dialog.SelectTab(static_cast<size_t>(tab));
	Follow();
}

void RoomBox::SelectCondition(std::optional<size_t> line)
{
	_conditions->SetSelection(line.has_value() && *line < _conditions->GetItems().size() ? line : std::nullopt);
	Follow();
}

void RoomBox::SelectLand(size_t land, std::span<const ecs::win_conditions::MapTemplate> templates)
{
	if (!_view.host || land >= _view.maps.size())
	{
		return;
	}
	const auto& name = _view.maps.at(land);
	room_box::PickMap(_choices, templates, std::string(name.begin(), name.end()));
	_choicesChanged = true;
	Follow();
}

bool RoomBox::StartShows() const noexcept
{
	const bool othersReady =
	    std::ranges::all_of(_view.players, [](const View::Player& player) { return player.host || player.ready; });
	return room_box::StartShows(_tab, _view.host, _choices.start.map.has_value(), _view.players.size(), othersReady);
}

bool RoomBox::ReadyShows() const noexcept
{
	return room_box::ReadyShows(_view.host, true, _choices.start.map.has_value());
}

void RoomBox::Follow()
{
	const bool lands = _tab == room_box::Tab::Lands;
	const bool host = _view.host;
	const auto& start = _choices.start;
	const auto map = start.map.has_value() ? std::u16string(start.map->begin(), start.map->end())
	                                       : std::u16string(_texts.Get("HELP_TEXT_DIALOG_ADDITION_14"));
	_caption->text = room_box::Caption(_texts.Get("HELP_TEXT_DIALOG_ADDITION_10"), _view.playerName, _view.roomName, map,
	                                   Number(static_cast<int32_t>(_view.players.size())));

	std::vector<std::u16string> players;
	std::ranges::transform(_view.players, std::back_inserter(players), &View::Player::name);
	_players->SetItems(Items(players));
	_players->visible = !lands;

	// The host's list names every condition, a player's the ticked ones with their targets
	const auto selection = _conditions->GetSelection();
	_conditions->SetItems(Items(host ? std::vector<std::u16string>(_conditionNames.begin(), _conditionNames.end())
	                                 : room_box::PlayerConditionLines(start, _conditionNames)));
	_conditions->SetSelection(selection);
	_conditions->visible = lands && start.map.has_value();
	_conditionTitle->visible = lands && !start.map.has_value();
	for (size_t i = 0; i < _conditionBoxes.size(); ++i)
	{
		auto& box = *_conditionBoxes.at(i);
		box.visible = _conditions->visible && host;
		box.SetChecked(start.targets.at(i).has_value());
		for (int y = k_Conditions.min.y; y < k_Conditions.max.y; ++y)
		{
			if (_conditions->ItemAt(y) == i)
			{
				box.rect = {.min = {k_ConditionBoxX, y + 4},
				            .max = {k_ConditionBoxX + k_ConditionBoxSize, y + 4 + k_ConditionBoxSize}};
				break;
			}
			box.visible = box.visible && y + 1 < k_Conditions.max.y;
		}
	}
	// The picked condition's target shows to the host while it is ticked
	const auto picked = _conditions->GetSelection();
	const bool stepping = lands && host && picked.has_value() && start.targets.at(*picked).has_value();
	_value->text = picked.has_value() ? Number(_choices.targets.at(*picked)) : std::u16string();
	_value->visible = stepping;
	_valueDown->visible = stepping;
	_valueUp->visible = stepping;
	_valueLabel->visible = lands && host && start.map.has_value();
	_time->text = room_box::TimeLimitText(start.timeLimitMinutes);
	_time->visible = lands;
	_timeLabel->visible = lands;
	_timeDown->visible = lands && host;
	_timeUp->visible = lands && host;

	_lands->SetItems(Items(_view.maps));
	_lands->visible = lands;
	_selectLand->visible = lands && host;
	_ready->visible = ReadyShows();
	_ready->SetChecked(_view.ready);
	_start->visible = StartShows();
}

void RoomBox::PutAway()
{
	if (_active)
	{
		Hide();
	}
}

void RoomBox::Hide()
{
	_active = false;
	_dialog.Reset();
	_fade.SetDestinationWithSpeedAndTime(0.0f, 0.0f, k_FadeOutSeconds);
}

void RoomBox::MouseMove(glm::ivec2 point)
{
	if (_active)
	{
		_dialog.MouseMove(point);
	}
}

void RoomBox::MouseDown(glm::ivec2 point)
{
	if (_active)
	{
		_dialog.MouseDown(point);
	}
}

bool RoomBox::MouseUp(glm::ivec2 point)
{
	if (!_active)
	{
		return false;
	}
	const bool acted = _dialog.MouseUp(point);
	Follow();
	return acted;
}

void RoomBox::KeyDown(int key)
{
	if (_active)
	{
		_dialog.KeyDown(key);
		Follow();
	}
}

void RoomBox::Update(float deltaSeconds)
{
	_fade.Update(deltaSeconds);
	if (_active)
	{
		_dialog.Update(deltaSeconds);
	}
}

void RoomBox::Draw(const DialogPainter& painter) const
{
	if (!IsVisible())
	{
		return;
	}
	painter.SetAlpha(std::clamp(_fade.GetValue(), 0.0f, 1.0f));
	_dialog.Draw(painter, _active);
	painter.SetAlpha(1.0f);
}
