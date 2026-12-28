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
class TextDatabase;

/// The box in which the player chooses the connection of a network game, the first of the multiplayer screens after
/// Join Online Game.
///
/// A box of 780 by 500 with the frame of a box with tabs, in the middle of the dialog space. The title is across its
/// top, in the big text and centred, on a light grey band at half the opacity of the box. The list of the
/// connections is under it, in the big text. Back is an arrow at the bottom left and Continue an arrow at the bottom
/// right; Continue shows only while a connection is picked, and the local network is picked as the box opens. The box
/// fades in over half a second and out over a fifth. Wiki: docs/wiki/online/README.md#the-multiplayer-screens.
class ConnectionBox
{
public:
	enum class Choice : uint8_t
	{
		None,
		/// The player leaves the multiplayer screens
		Back,
		/// The player goes on with the connection picked
		Continue,
	};

	static constexpr DialogRect k_Box = TabbedBox({780, 500});
	static constexpr DialogRect k_Title {.min = {40, 70}, .max = {760, 110}};
	static constexpr DialogRect k_List {.min = {150, 200}, .max = {650, 440}};
	static constexpr glm::ivec2 k_BackPosition {30, 530};
	static constexpr glm::ivec2 k_ContinuePosition {730, 530};
	static constexpr int k_ArrowSize = 40;

	ConnectionBox(const TextDatabase& texts, const GameFont& font);
	ConnectionBox(const ConnectionBox&) = delete;
	ConnectionBox& operator=(const ConnectionBox&) = delete;
	ConnectionBox(ConnectionBox&&) = delete;
	ConnectionBox& operator=(ConnectionBox&&) = delete;
	~ConnectionBox();

	/// Brings the box up with the lines of the connections, the first picked
	void Show(std::vector<std::u16string> lines);
	/// Every dialog is put away: the box fades out as it does when it closes, with nothing chosen
	void PutAway();
	/// The box shows and takes the input
	[[nodiscard]] bool IsActive() const noexcept { return _active; }
	/// The box shows, or it fades out
	[[nodiscard]] bool IsVisible() const noexcept { return _active || _fade.GetValue() > 0.0f; }

	void MouseMove(glm::ivec2 point);
	void MouseDown(glm::ivec2 point);
	/// True when a control was let go over: the game clicks
	bool MouseUp(glm::ivec2 point);
	void KeyDown(int key);
	void Update(float deltaSeconds);
	void Draw(const DialogPainter& painter) const;

	/// What the player chose, and for Continue the line picked
	struct Answer
	{
		Choice choice {Choice::None};
		std::optional<size_t> connection;
	};
	/// What the player chose, once
	[[nodiscard]] Answer TakeAnswer() noexcept { return std::exchange(_answer, Answer {}); }
	[[nodiscard]] std::optional<size_t> GetSelection() const noexcept;
	/// Picks a line of the list, as a click on it does
	void Select(std::optional<size_t> selection);
	[[nodiscard]] bool ContinueShows() const noexcept;

private:
	void Hide();
	/// Continue shows only while a line is picked
	void FollowSelection();

	Dialog _dialog;
	List* _list {nullptr};
	BigButton* _continue {nullptr};
	Answer _answer;
	bool _active {false};
	Zoomer _fade;
};

} // namespace openblack::gui
