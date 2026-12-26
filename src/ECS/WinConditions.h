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
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Enums.h"

// The winning conditions of a network game: the host picks some of fifteen conditions and a target for each, every
// player gets them at the start, each counts up from 0 as the player does the deed, and the first player with every
// condition done wins. A time limit ends the game too; then the highest share of the conditions wins. Only a network
// game sets conditions, so nothing here runs in a single player game. Wiki:
// docs/wiki/project/progress/multiplayer/multiplayer_rules.md.
namespace openblack::ecs::win_conditions
{

/// The fifteen conditions, in the order of the game's list and of its condition template
enum class Type : uint8_t
{
	KillVillagers,
	CreatureKillVillagers,
	VillagersBornInTown,
	HousesBuilt,
	WondersBuilt,
	FoodInStores,
	WoodInStores,
	TakeOverTowns,
	PrayerPowerGenerated,
	BuildingsPlayerSmashed,
	BuildingsCreatureSmashed,
	BeliefInWorld,
	BuildCompleteNewTown,
	VillagersConverted,
	GrowTrees,

	_Count
};

inline constexpr size_t k_TypeCount = static_cast<size_t>(Type::_Count);

/// The names of the conditions in the condition template, in the order of Type
inline constexpr std::array<std::string_view, k_TypeCount> k_TemplateNames {
    "WC_KILL_NUM_VILLAGERS",
    "WC_CREATURE_KILL_VILLAGERS",
    "WC_VILLAGERS_BORN_IN_TOWN",
    "WC_HOUSES_BUILT",
    "WC_WONDERS_BUILT",
    "WC_FOOD_IN_PITS",
    "WC_WOOD_IN_PITS",
    "WC_TAKEOVER_NUM_TOWNS",
    "WC_PRAYER_POWER_GENERATED",
    "WC_BUILDINGS_PLAYER_SMASHED",
    "WC_BUILDINGS_CREATURE_SMASHED",
    "WC_BELIEF_IN_WORLD",
    "WC_BUILD_COMPLETE_NEW_TOWN",
    "WC_VILLAGERS_CONVERTED",
    "WC_GROW_TREES",
};

/// A condition's limits when no template names it: a target from 1 to 101
inline constexpr int32_t k_DefaultMinTarget = 1;
inline constexpr int32_t k_DefaultMaxTarget = 101;
/// A default target that leaves the condition out of the host's list
inline constexpr int32_t k_TargetUnavailable = -1;

/// The game turns of one minute of a time limit
inline constexpr uint32_t k_TurnsPerMinute = 600;
/// The time limit of a network game, in minutes, before the host changes it
inline constexpr uint32_t k_DefaultTimeLimitMinutes = 30;
/// The host's time limit, from 10 minutes to 24 hours
inline constexpr uint32_t k_LeastTimeLimitMinutes = 10;
inline constexpr uint32_t k_MostTimeLimitMinutes = 1440;
/// The steps of the host's time limit buttons: a minute with the left button, an hour with the right
inline constexpr int32_t k_TimeLimitSmallStep = 1;
inline constexpr int32_t k_TimeLimitLargeStep = 60;

/// One condition of a player: the count so far and its target. Once the count reaches the target the condition stays
/// done, whatever the count does after
struct Condition
{
	Type type {Type::_Count};
	int32_t current {0};
	int32_t target {0};
	bool completed {false};

	/// The count goes up by an amount
	void Add(int32_t amount) noexcept;
	/// The count takes a value
	void Set(int32_t value) noexcept;
	bool operator==(const Condition&) const = default;
};

/// One line of the condition template: a condition's default target, its limits and the steps of the host's buttons
struct Settings
{
	int32_t target {0};
	int32_t least {0};
	int32_t most {0};
	/// The step of the left button, and of the right button (none when the line does not give it)
	int32_t leftStep {0};
	int32_t rightStep {-1};
	bool operator==(const Settings&) const = default;
};

/// The template's block for one map: the map's name as the line after FORMAP gives it, and the lines of its conditions
/// by type (a line with an unknown name is kept as no type)
struct MapTemplate
{
	std::string mapName;
	std::map<std::optional<Type>, Settings> conditions;
};

/// The condition template's text (ConditionTemplate.txt): a block for each line that has FORMAP, then a condition for
/// each line that has WC_. A line that has "//" anywhere is skipped. A condition line before the first FORMAP is
/// dropped
[[nodiscard]] std::vector<MapTemplate> ParseTemplate(std::string_view text);
/// One condition line from its WC_ on: the name up to the colon, then the target, the least, the most and the two
/// steps, as numbers separated by white space; numbers that are missing or unreadable read as 0, the right step as -1
[[nodiscard]] std::pair<std::optional<Type>, Settings> ParseConditionLine(std::string_view line);

/// The limits and default targets that the host's box uses for a map
struct Limits
{
	std::array<int32_t, k_TypeCount> targets {};
	std::array<int32_t, k_TypeCount> least {};
	std::array<int32_t, k_TypeCount> most {};
	std::array<int32_t, k_TypeCount> leftSteps {};
	std::array<int32_t, k_TypeCount> rightSteps {};
};

/// The limits with no template: each condition from 1 to 101, default targets and steps at 0
[[nodiscard]] Limits DefaultLimits() noexcept;
/// The limits after the host picks a map: every template block whose map name holds the map's file name, in the
/// template's order, sets the conditions it names. The game never resets the default targets and steps between maps:
/// they start from the limits given
[[nodiscard]] Limits LimitsForMap(std::span<const MapTemplate> templates, std::string_view mapFileName, Limits limits);
/// The host's button on a target: the target moves by the step when the result stays within the limits, else stays
[[nodiscard]] int32_t AdjustTarget(int32_t target, int32_t step, int32_t least, int32_t most) noexcept;
/// The host's button on the time limit: the minutes move by the step when the result stays from 10 to 1440
[[nodiscard]] uint32_t AdjustTimeLimit(uint32_t minutes, int32_t step) noexcept;
/// The turn at which the time limit ends the game
[[nodiscard]] constexpr uint32_t TimeLimitTurn(uint32_t minutes) noexcept
{
	return minutes * k_TurnsPerMinute;
}

/// A player of the game's end, as the check reads it
struct Standing
{
	PlayerNames player {PlayerNames::PLAYER_ONE};
	std::map<Type, Condition> conditions;
	/// The four players of a network game count; later players are left out of the scores
	bool counts {true};
	bool hasCitadel {true};
	bool hasLost {false};
	/// The player's share of the influence, which breaks a tie
	float relativeInfluence {0.0f};
};

/// What the check of a turn finds
struct TurnResult
{
	/// Whether the check ran this turn: the player of this computer has conditions, or the time limit is now in a game
	/// that is not a skirmish
	bool ran {false};
	/// Each player's score in the order given (0 for one that does not count): the share of its conditions done, each
	/// condition counting as its count over its target until it is done
	std::vector<float> scores;
	/// A player did every condition, or the time limit is now
	bool gameOver {false};
	/// From the winner to the last, when the game is over
	std::vector<PlayerNames> ranking;
	/// A counting player with no citadel that has not lost yet: the game then checks who lost
	bool checkLosers {false};
};

/// A player's conditions, by type: none for one it does not have
using Conditions = std::array<std::optional<Condition>, k_TypeCount>;
/// At the start of a network game the player gets each condition the host picked, its target the host's, counting from 0
void GiveConditions(Conditions& conditions, std::span<const std::pair<Type, int32_t>> picks);
/// A condition of the player goes up by an amount, when the player has it
void AddToCondition(Conditions& conditions, Type type, int32_t amount);
/// A condition of the player takes a value, when the player has it
void SetCondition(Conditions& conditions, Type type, int32_t value);
/// Whether the player has the condition
[[nodiscard]] bool HasCondition(const Conditions& conditions, Type type);
/// The check of a network game's end at a turn, as every computer makes it after its players' turns. The weight of a
/// condition is one over the number of conditions of the player of this computer (myConditionCount)
[[nodiscard]] TurnResult CheckTurn(std::span<const Standing> standings, size_t myConditionCount, uint32_t turn,
                                   uint32_t timeLimitTurn, bool skirmish);

/// Whether a villager's death counts as killed for its killer's winning condition: every reason but none, starving, an
/// animal, a chant, exhaustion and old age
[[nodiscard]] constexpr bool CountsAsKilled(DeathReason reason) noexcept
{
	switch (reason)
	{
	case DeathReason::None:
	case DeathReason::Starving:
	case DeathReason::Animal:
	case DeathReason::Chant:
	case DeathReason::Exhaustion:
	case DeathReason::OldAge:
		return false;
	default:
		return true;
	}
}

/// The player that counts a villager converted, as a disciple that changes house moves: the villager's player after the
/// move when it differs from the one before (none when it is the same, or the villager has no player after it)
[[nodiscard]] constexpr std::optional<PlayerNames> ConvertingPlayer(std::optional<PlayerNames> before,
                                                                    std::optional<PlayerNames> after) noexcept
{
	return after != before ? after : std::nullopt;
}

} // namespace openblack::ecs::win_conditions
