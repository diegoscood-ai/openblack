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

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>

#include "Common/Zoomer.h"
#include "Dialog.h"
#include "RoomBoxRules.h"

namespace openblack::gui
{
class BigButton;
class Button;
class CheckBox;
class GameFont;
class List;
class StaticText;
class TextDatabase;

/// The game room of a network game, after joining a game of the local network: a box with four tabs along its top,
/// the teams' and the lands' (the players' and the clans' have no label on the local network and open nothing).
///
/// The caption is across the top. The teams' tab lists the room's players. The lands' tab lists the winning
/// conditions: the host's list names all of them, each with a check box, and under it the picked condition's target
/// with its arrows and the time limit with its arrows; a player's list holds the ticked conditions and their targets.
/// Under them the lands, with Select Land for the host. Back goes back to the teams' tab or, on it, leaves the room;
/// Start shows to the host once everyone is ready, and Ready to the others. Wiki:
/// docs/wiki/online/README.md#the-multiplayer-screens.
class RoomBox
{
public:
	enum class Choice : uint8_t
	{
		None,
		/// The player leaves the room
		Leave,
		/// The host starts the game
		Start,
	};

	/// What the room shows, as its host sends it
	struct View
	{
		std::u16string playerName;
		std::u16string roomName;
		bool host {false};
		/// A player of the room
		struct Player
		{
			std::u16string name;
			bool host {false};
			bool ready {false};
		};
		/// The room's players, in the order they came in
		std::vector<Player> players;
		/// The maps of the Online Maps folder, by name
		std::vector<std::u16string> maps;
		/// The lobby's choices, the host's own while it is the host
		online::StartData start;
		/// This computer's player is ready
		bool ready {false};
	};

	static constexpr DialogRect k_Box = TabbedBox({780, 500});
	static constexpr DialogRect k_Caption {.min = {40, 60}, .max = {760, 88}};
	static constexpr DialogRect k_Players {.min = {140, 120}, .max = {660, 370}};
	static constexpr DialogRect k_Conditions {.min = {100, 120}, .max = {700, 320}};
	static constexpr DialogRect k_ConditionTitle {.min = {100, 200}, .max = {700, 260}};
	static constexpr DialogRect k_ValueLabel {.min = {98, 340}, .max = {218, 370}};
	static constexpr DialogRect k_Value {.min = {260, 320}, .max = {340, 380}};
	static constexpr glm::ivec2 k_ValueDown {218, 340};
	static constexpr glm::ivec2 k_ValueUp {350, 340};
	static constexpr DialogRect k_TimeLabel {.min = {400, 340}, .max = {560, 370}};
	static constexpr DialogRect k_Time {.min = {600, 320}, .max = {680, 380}};
	static constexpr glm::ivec2 k_TimeDown {568, 340};
	static constexpr glm::ivec2 k_TimeUp {690, 340};
	static constexpr int k_StepArrowSize = 32;
	static constexpr DialogRect k_Lands {.min = {140, 410}, .max = {330, 530}};
	static constexpr DialogRect k_SelectLand {.min = {250, 540}, .max = {550, 565}};
	static constexpr glm::ivec2 k_ReadyPosition {65, 460};
	static constexpr glm::ivec2 k_BackPosition {20, 530};
	static constexpr glm::ivec2 k_StartPosition {740, 530};
	static constexpr int k_ArrowSize = 40;
	/// The host's check box of each condition: 20 square, at the right of its line
	static constexpr int k_ConditionBoxX = 645;
	static constexpr int k_ConditionBoxSize = 20;

	RoomBox(const TextDatabase& texts, const GameFont& font);
	RoomBox(const RoomBox&) = delete;
	RoomBox& operator=(const RoomBox&) = delete;
	RoomBox(RoomBox&&) = delete;
	RoomBox& operator=(RoomBox&&) = delete;
	~RoomBox();

	/// Brings the box up on the teams' tab
	void Show(View view);
	/// The room changed: the host's message, a player in or out, a player ready
	void Refresh(View view);
	void PutAway();
	[[nodiscard]] bool IsActive() const noexcept { return _active; }
	[[nodiscard]] bool IsVisible() const noexcept { return _active || _fade.GetValue() > 0.0f; }

	void MouseMove(glm::ivec2 point);
	void MouseDown(glm::ivec2 point);
	bool MouseUp(glm::ivec2 point);
	void KeyDown(int key);
	void Update(float deltaSeconds);
	void Draw(const DialogPainter& painter) const;

	[[nodiscard]] Choice TakeAnswer() noexcept { return std::exchange(_answer, Choice::None); }
	/// The host's choices, as the host's arrows, ticks and land left them
	[[nodiscard]] const room_box::HostChoices& GetHostChoices() const noexcept { return _choices; }
	/// The host changed its choices since last asked: the players must hear them
	[[nodiscard]] bool TakeChoicesChanged() noexcept { return std::exchange(_choicesChanged, false); }
	/// This computer's player ticked or cleared Ready since last asked
	[[nodiscard]] std::optional<bool> TakeReady() noexcept { return std::exchange(_readyChange, std::nullopt); }
	/// The tab open
	[[nodiscard]] room_box::Tab GetTab() const noexcept { return _tab; }
	void OpenTab(room_box::Tab tab);
	/// Picks a line of the conditions' list, as a click on it does
	void SelectCondition(std::optional<size_t> line);
	/// Picks a land of the list and selects it, as the host's click and Select Land do
	void SelectLand(size_t land, std::span<const ecs::win_conditions::MapTemplate> templates);
	[[nodiscard]] bool StartShows() const noexcept;
	[[nodiscard]] bool ReadyShows() const noexcept;
	[[nodiscard]] const List& GetConditions() const noexcept { return *_conditions; }
	/// The room's players
	[[nodiscard]] size_t GetPlayerCount() const noexcept { return _view.players.size(); }

	/// The condition templates the host's land picks read
	void SetTemplates(std::vector<ecs::win_conditions::MapTemplate> templates) { _templates = std::move(templates); }

private:
	void Hide();
	/// The controls each tab shows, and the lists from the view
	void Follow();

	Dialog _dialog;
	const TextDatabase& _texts;
	View _view;
	room_box::Tab _tab {room_box::Tab::Teams};
	room_box::HostChoices _choices;
	std::vector<ecs::win_conditions::MapTemplate> _templates;
	std::array<std::u16string, ecs::win_conditions::k_TypeCount> _conditionNames;
	StaticText* _caption {nullptr};
	List* _players {nullptr};
	List* _conditions {nullptr};
	StaticText* _conditionTitle {nullptr};
	std::array<CheckBox*, ecs::win_conditions::k_TypeCount> _conditionBoxes {};
	StaticText* _valueLabel {nullptr};
	StaticText* _value {nullptr};
	BigButton* _valueDown {nullptr};
	BigButton* _valueUp {nullptr};
	StaticText* _timeLabel {nullptr};
	StaticText* _time {nullptr};
	BigButton* _timeDown {nullptr};
	BigButton* _timeUp {nullptr};
	List* _lands {nullptr};
	Button* _selectLand {nullptr};
	CheckBox* _ready {nullptr};
	BigButton* _start {nullptr};
	Choice _answer {Choice::None};
	bool _choicesChanged {false};
	std::optional<bool> _readyChange;
	bool _active {false};
	Zoomer _fade;
};

} // namespace openblack::gui
