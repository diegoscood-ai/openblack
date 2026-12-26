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

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <glm/vec2.hpp>

#include "Common/Zoomer.h"
#include "Dialog.h"

namespace openblack::gui
{
class CheckBox;
class GameFont;
class TextDatabase;

/// The box in which the player chooses where to find a network game, after the connection box: the local network or
/// the internet.
///
/// A box of 780 by 500 with the frame of a box with tabs. The title is across its top, in the big text and centred, on
/// a light grey band at half the opacity of the box. Two check boxes of 40, labelled on their right in the big text:
/// the local network above, the internet below; a click on one ticks it and clears the other, and the box keeps the
/// choice between its openings, the local network at first. Back is an arrow at the bottom left and Next an arrow at
/// the bottom right. The internet's lobby is gone, so Next with the internet ticked shows the message that the game has
/// no internet connection, an opaque box with OK, over the box dimmed to a quarter. Wiki:
/// docs/wiki/online/README.md#the-multiplayer-screens.
class FindGameBox
{
public:
	enum class Choice : uint8_t
	{
		None,
		/// The player goes back to the connection box
		Back,
		/// The player looks for the games of the local network
		LocalNetwork,
	};

	static constexpr DialogRect k_Box = TabbedBox({780, 500});
	static constexpr DialogRect k_Title {.min = {40, 70}, .max = {760, 110}};
	static constexpr glm::ivec2 k_LanPosition {260, 250};
	static constexpr glm::ivec2 k_InternetPosition {260, 370};
	static constexpr glm::ivec2 k_BackPosition {30, 530};
	static constexpr glm::ivec2 k_NextPosition {730, 530};
	static constexpr int k_ArrowSize = 40;
	static constexpr DialogRect k_MessageBox {.min = {150, 200}, .max = {650, 400}};
	static constexpr DialogRect k_MessageText {.min = {200, 220}, .max = {600, 350}};
	static constexpr DialogRect k_MessageOk {.min = {325, 338}, .max = {475, 370}};

	FindGameBox(const TextDatabase& texts, const GameFont& font);
	FindGameBox(const FindGameBox&) = delete;
	FindGameBox& operator=(const FindGameBox&) = delete;
	FindGameBox(FindGameBox&&) = delete;
	FindGameBox& operator=(FindGameBox&&) = delete;
	~FindGameBox();

	/// Brings the box up, with the choice it kept
	void Show();
	void PutAway();
	[[nodiscard]] bool IsActive() const noexcept { return _active; }
	[[nodiscard]] bool IsVisible() const noexcept { return _active || _fade.GetValue() > 0.0f; }
	/// The message of no internet connection shows over the box
	[[nodiscard]] bool IsMessageShown() const noexcept { return _messageShown; }

	void MouseMove(glm::ivec2 point);
	void MouseDown(glm::ivec2 point);
	bool MouseUp(glm::ivec2 point);
	void KeyDown(int key);
	void Update(float deltaSeconds);
	void Draw(const DialogPainter& painter) const;

	/// What the player chose, once
	[[nodiscard]] Choice TakeAnswer() noexcept { return std::exchange(_answer, Choice::None); }
	/// The local network is ticked, else the internet is
	[[nodiscard]] bool LocalNetworkTicked() const noexcept { return _localNetwork; }

private:
	void Hide();
	void Tick(bool localNetwork);
	/// The dialog that takes the input: the message's while it shows
	[[nodiscard]] Dialog& Current() noexcept { return _messageShown ? *_message : _dialog; }

	Dialog _dialog;
	std::unique_ptr<Dialog> _message;
	CheckBox* _lan {nullptr};
	CheckBox* _internet {nullptr};
	Choice _answer {Choice::None};
	bool _localNetwork {true};
	bool _messageShown {false};
	bool _active {false};
	Zoomer _fade;
	Zoomer _messageFade;
};

} // namespace openblack::gui
