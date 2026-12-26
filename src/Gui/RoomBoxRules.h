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
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ECS/WinConditions.h"
#include "Online/StartData.h"

/// The rules of the game room of a network game, the box after joining a game: its lands tab, where the host ticks the
/// winning conditions, sets their targets and the time limit, and every player sees them. These rules keep no state, so
/// that the game and the tests use them both. Wiki: docs/wiki/online/README.md#the-multiplayer-screens.
namespace openblack::gui::room_box
{

/// The names of the conditions' texts, in the order of the conditions (the multiplayer texts' second to sixteenth
/// lines; the texts number 13 is not there)
inline constexpr std::array<std::string_view, ecs::win_conditions::k_TypeCount> k_ConditionTexts {
    "HELP_TEXT_MULTIPLAYER_01", "HELP_TEXT_MULTIPLAYER_02", "HELP_TEXT_MULTIPLAYER_03", "HELP_TEXT_MULTIPLAYER_04",
    "HELP_TEXT_MULTIPLAYER_05", "HELP_TEXT_MULTIPLAYER_06", "HELP_TEXT_MULTIPLAYER_07", "HELP_TEXT_MULTIPLAYER_08",
    "HELP_TEXT_MULTIPLAYER_09", "HELP_TEXT_MULTIPLAYER_10", "HELP_TEXT_MULTIPLAYER_11", "HELP_TEXT_MULTIPLAYER_12",
    "HELP_TEXT_MULTIPLAYER_14", "HELP_TEXT_MULTIPLAYER_15", "HELP_TEXT_MULTIPLAYER_16",
};

/// The time limit as the room shows it: the hours, a colon and the minutes in two figures
[[nodiscard]] std::u16string TimeLimitText(uint32_t minutes);

/// The conditions a player who is not the host sees: each ticked one as its name, a space and its target in brackets,
/// each put at the top of the list in the order of the conditions, so the last condition comes first
[[nodiscard]] std::vector<std::u16string>
PlayerConditionLines(const online::StartData& start, const std::array<std::u16string, ecs::win_conditions::k_TypeCount>& names);

/// The host's choices in the room: the lobby's start data, and the limits of the map picked
struct HostChoices
{
	online::StartData start;
	ecs::win_conditions::Limits limits = ecs::win_conditions::DefaultLimits();
	/// The host's target of each condition, ticked or not, which a tick gives the condition
	std::array<int32_t, ecs::win_conditions::k_TypeCount> targets {};
};

/// The host picks a map: its limits come from the condition template's blocks for it, and each target is the map's
/// default
void PickMap(HostChoices& choices, std::span<const ecs::win_conditions::MapTemplate> templates, std::string_view mapName);
/// The host ticks or clears a condition: a ticked one has the host's target for it
void Tick(HostChoices& choices, ecs::win_conditions::Type type, bool ticked);
/// The host's arrows on a condition's target: the left button's step or the right button's, down or up, within the
/// condition's limits; a ticked condition takes the new target
void StepTarget(HostChoices& choices, ecs::win_conditions::Type type, bool largeStep, bool up);
/// The host's arrows on the time limit: a minute with the left button, an hour with the right, from 10 to 1440
void StepTimeLimit(HostChoices& choices, bool largeStep, bool up);

/// The room's tabs, in their order along the top
enum class Tab : uint8_t
{
	Teams,
	Lands,
	Players,
	Clans,
};

/// A click on a tab opens it; on the local network the players' and the clans' tabs have no label and open nothing
[[nodiscard]] constexpr bool TabOpens(Tab tab, bool localNetwork) noexcept
{
	return tab == Tab::Teams || tab == Tab::Lands || !localNetwork;
}

/// Start shows only to the host, on the lands tab, once a map is picked, with more than one player and every other
/// player in a team ready
[[nodiscard]] constexpr bool StartShows(Tab tab, bool host, bool mapPicked, size_t players, bool othersReady) noexcept
{
	return tab == Tab::Lands && host && mapPicked && players > 1 && othersReady;
}

/// Ready shows only to a player who is not the host, in a team, once a map is picked
[[nodiscard]] constexpr bool ReadyShows(bool host, bool inTeam, bool mapPicked) noexcept
{
	return !host && inTeam && mapPicked;
}

/// Back on another tab goes back to the teams' tab; on the teams' tab it leaves the room
[[nodiscard]] constexpr bool BackLeaves(Tab tab) noexcept
{
	return tab == Tab::Teams;
}

/// The room's caption from its text, whose four directives take, in turn, the player's name, the room's name, the map's
/// name and the players: each directive, a percent sign and its letter, gives way to the next value
[[nodiscard]] std::u16string Caption(std::u16string_view format, std::u16string_view player, std::u16string_view room,
                                     std::u16string_view map, std::u16string_view players);

} // namespace openblack::gui::room_box
