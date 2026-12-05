/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "EndGameBox.h"

#include <algorithm>
#include <vector>

#include <spdlog/spdlog.h>

#include "Controls.h"
#include "GameFont.h"
#include "TextDatabase.h"

using namespace openblack::gui;

namespace
{
// The box fades in when it opens and out when it closes, as the other boxes of the game
constexpr float k_FadeInSeconds = 0.5f;
constexpr float k_FadeOutSeconds = 0.2f;

// The tabs: Game Over, Multiplayer, Statistics and four empty tabs, labelled in small text
constexpr size_t k_TabCount = 7;
constexpr size_t k_StatisticsTab = 2;
constexpr int k_TabTextSize = DialogPainter::k_SmallTextSize;

// The title's text size
constexpr int k_TitleTextSize = 49;

// The band under the title is drawn at half the opacity of the box
constexpr float k_BandOpacity = 0.5f;
} // namespace

EndGameBox::EndGameBox(const TextDatabase& texts, const GameFont& font)
{
	// (pending) the Multiplayer tab opens the box of the winning conditions, which openblack does not have
	std::vector<Dialog::Tab> tabs {
	    {.label = std::u16string(texts.Get("HELP_TEXT_GAME_OVER")), .onSelect = {}, .textSize = std::nullopt},
	    {.label = std::u16string(texts.Get("HELP_TEXT_MULTIPLAYER_MAIN_TAB")), .onSelect = {}, .textSize = std::nullopt},
	    {.label = std::u16string(texts.Get("HELP_TEXT_PAUSE_STATS_151")),
	     .onSelect = [this] { OpenStatistics(); },
	     .textSize = std::nullopt},
	};
	tabs.resize(k_TabCount);
	for (auto& tab : tabs)
	{
		tab.textSize = k_TabTextSize;
	}
	_dialog = std::make_unique<Dialog>(std::move(tabs), 0, k_Box);
	auto& dialog = *_dialog;

	// The band of the colour of the player's god under the title, at half opacity
	dialog.drawUnder = [this](const DialogPainter& painter) {
		auto colour = _contents.colour;
		colour.a *= k_BandOpacity;
		const auto& rect = k_TitleRect;
		painter.DrawShape(
		    {glm::vec2(rect.min), glm::vec2(rect.max.x, rect.min.y), glm::vec2(rect.max), glm::vec2(rect.min.x, rect.max.y)},
		    {colour, colour, colour, colour});
	};
	_title = &dialog.Add<StaticText>(k_TitleRect, std::u16string(), StaticText::Layout::Wrapped, k_TitleTextSize);

	using Look = BigButton::Look;
	using LabelSide = BigButton::LabelSide;
	_watchButton =
	    &dialog.Add<BigButton>(font, k_LeftArrow, k_ArrowSize, std::u16string(texts.Get("HELP_TEXT_DIALOG_ADDITION_147")),
	                           LabelSide::Right, Look::LeftArrow);
	_watchButton->onClick = [this] {
		// (readout) the player chose to watch the other gods: the box closes and play goes on
		if (const auto log = spdlog::get("game"); log != nullptr)
		{
			SPDLOG_LOGGER_INFO(log, "The end box: Watch Game closes it and play goes on");
		}
		Close();
	};
	_leaveButton =
	    &dialog.Add<BigButton>(font, k_RightArrow, k_ArrowSize, std::u16string(texts.Get("HELP_TEXT_DIALOG_LEAVE_GAME")),
	                           LabelSide::Left, Look::RightArrow);
	_leaveButton->onClick = [this] {
		_action = Action::Leave;
		Close();
	};

	// The Game Statistics box comes back to the end box by its first tab and by Back
	_statistics = std::make_unique<StatisticsBox>(texts, font, [this] { BackFromTab(); });
}

EndGameBox::~EndGameBox() = default;

bool EndGameBox::ShowsWatchGame() const noexcept
{
	return _watchButton->visible;
}

void EndGameBox::Open(Contents contents)
{
	_contents = std::move(contents);
	_title->text = _contents.title;
	// Watch Game shows only while the player can watch
	_watchButton->visible = _contents.box.kind == end_game_box::Kind::Lost && _contents.box.watch;
	_leaveButton->visible = true;
	_showsStatistics = false;
	_dialog->SelectTab(0);
	_dialog->Reset();
	if (!_open)
	{
		_open = true;
		_fade.SetDestinationWithSpeedAndTime(1.0f, 0.0f, k_FadeInSeconds);
	}
	Shown();
}

void EndGameBox::Shown() const
{
	// The box sets itself up each time it becomes the shown box, and that set-up asks for the advisors' remark
	if (_shownListener)
	{
		_shownListener(_contents.box);
	}
}

void EndGameBox::Close()
{
	if (!_open)
	{
		return;
	}
	_open = false;
	_fade.SetDestinationWithSpeedAndTime(0.0f, 0.0f, k_FadeOutSeconds);
}

void EndGameBox::OpenStatistics()
{
	auto [figures, local] =
	    _statisticsSource ? _statisticsSource() : std::pair<statistics::BoxFigures, PlayerNames> {{}, PlayerNames::PLAYER_ONE};
	_dialog->SelectTab(k_StatisticsTab);
	_statistics->Open(std::move(figures), local, true);
	_showsStatistics = true;
	// (openblack, a readout at debug) the end box's Statistics tab clicked
	if (const auto logger = spdlog::get("game"); logger != nullptr)
	{
		logger->debug("End box: its Statistics tab opens the Game Statistics box in its place");
	}
}

void EndGameBox::BackFromTab()
{
	// The end box shows again as it opened, on its Game Over tab
	_showsStatistics = false;
	_dialog->SelectTab(0);
	_dialog->Reset();
	Shown();
	// (openblack, a readout at debug) the Game Statistics box's first tab or Back clicked
	if (const auto logger = spdlog::get("game"); logger != nullptr)
	{
		logger->debug("End box: shows again on its Game Over tab, back from the Game Statistics box");
	}
}

Dialog& EndGameBox::CurrentDialog() const
{
	return _showsStatistics ? _statistics->GetDialog() : *_dialog;
}

void EndGameBox::Update(float deltaSeconds)
{
	_fade.Update(deltaSeconds);
	if (_showsStatistics)
	{
		_statistics->Update(deltaSeconds);
	}
	if (_open)
	{
		CurrentDialog().Update(deltaSeconds);
	}
}

void EndGameBox::MouseMove(glm::ivec2 point)
{
	if (_open)
	{
		CurrentDialog().MouseMove(point);
	}
}

void EndGameBox::MouseDown(glm::ivec2 point)
{
	if (_open)
	{
		CurrentDialog().MouseDown(point);
	}
}

bool EndGameBox::MouseUp(glm::ivec2 point)
{
	return _open && CurrentDialog().MouseUp(point);
}

void EndGameBox::Draw(const DialogPainter& painter) const
{
	const auto fade = std::clamp(_fade.GetValue(), 0.0f, 1.0f);
	if (fade <= 0.0f)
	{
		return;
	}
	painter.SetAlpha(fade);
	CurrentDialog().Draw(painter, _open);
	painter.SetAlpha(1.0f);
}
