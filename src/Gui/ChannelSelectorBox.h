/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>

#include "Common/Zoomer.h"
#include "Dialog.h"

namespace openblack::gui
{
class BigButton;
class GameFont;
class List;
class StaticText;
class TextDatabase;

/// The box that lists the games of the local network, after where to find a game.
///
/// A box of 780 by 500 with the frame of a box with tabs. The title is across its top, in the big text and centred, on
/// a light grey band at half the opacity of the box. The list of the games is on the left under its title in the mid
/// text; on the right, while no game is picked, the instructions in the big text on the same band, else the list of the
/// players of the game picked under its title. Back is an arrow at the bottom left and Join an arrow at the bottom
/// right, which shows only while a game is picked. Wiki: docs/wiki/online/README.md#the-multiplayer-screens.
class ChannelSelectorBox
{
public:
	enum class Choice : uint8_t
	{
		None,
		/// The player goes back to where to find a game
		Back,
		/// The player joins the game picked
		Join,
	};

	static constexpr DialogRect k_Box = TabbedBox({780, 500});
	static constexpr DialogRect k_Title {.min = {40, 70}, .max = {760, 110}};
	static constexpr DialogRect k_Instructions {.min = {420, 175}, .max = {690, 485}};
	static constexpr DialogRect k_GamesTitle {.min = {110, 130}, .max = {380, 170}};
	static constexpr DialogRect k_Games {.min = {110, 175}, .max = {380, 485}};
	static constexpr DialogRect k_PlayersTitle {.min = {420, 130}, .max = {690, 170}};
	static constexpr DialogRect k_Players {.min = {420, 175}, .max = {690, 485}};
	static constexpr glm::ivec2 k_BackPosition {30, 530};
	static constexpr glm::ivec2 k_NextPosition {730, 530};
	static constexpr int k_ArrowSize = 40;

	/// The players of the game at a place of the list
	using PlayersOf = std::function<std::vector<std::u16string>(size_t game)>;

	ChannelSelectorBox(const TextDatabase& texts, const GameFont& font);
	ChannelSelectorBox(const ChannelSelectorBox&) = delete;
	ChannelSelectorBox& operator=(const ChannelSelectorBox&) = delete;
	ChannelSelectorBox(ChannelSelectorBox&&) = delete;
	ChannelSelectorBox& operator=(ChannelSelectorBox&&) = delete;
	~ChannelSelectorBox();

	/// Brings the box up with the lines of the games, none picked
	void Show(std::vector<std::u16string> games, PlayersOf playersOf);
	void PutAway();
	[[nodiscard]] bool IsActive() const noexcept { return _active; }
	[[nodiscard]] bool IsVisible() const noexcept { return _active || _fade.GetValue() > 0.0f; }

	void MouseMove(glm::ivec2 point);
	void MouseDown(glm::ivec2 point);
	bool MouseUp(glm::ivec2 point);
	void KeyDown(int key);
	void Update(float deltaSeconds);
	void Draw(const DialogPainter& painter) const;

	struct Answer
	{
		Choice choice {Choice::None};
		std::optional<size_t> game;
	};
	[[nodiscard]] Answer TakeAnswer() noexcept { return std::exchange(_answer, Answer {}); }
	[[nodiscard]] std::optional<size_t> GetSelection() const noexcept;
	/// Picks a game of the list, as a click on it does
	void Select(std::optional<size_t> selection);
	[[nodiscard]] bool NextShows() const noexcept;
	/// The players listed, those of the game picked
	[[nodiscard]] const List& GetPlayers() const noexcept { return *_players; }
	[[nodiscard]] bool InstructionsShow() const noexcept;

private:
	void Hide();
	/// The right side and Join follow the pick
	void FollowSelection();

	Dialog _dialog;
	List* _games {nullptr};
	List* _players {nullptr};
	StaticText* _instructions {nullptr};
	StaticText* _playersTitle {nullptr};
	BigButton* _next {nullptr};
	PlayersOf _playersOf;
	std::optional<size_t> _shownFor;
	Answer _answer;
	bool _active {false};
	Zoomer _fade;
};

} // namespace openblack::gui
