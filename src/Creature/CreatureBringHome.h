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
#include <vector>

#include <glm/vec2.hpp>

#include "Creature/CreatureIdleMind.h"
#include "Creature/CreatureTownHelp.h"

/// The actions with which a creature brings things to its home: a thing that is far from its home, food, and a handful
/// of wheat from a field. The creature puts the thing down at its home. The agendas and the rules here are pure, free
/// of the game.
namespace openblack::creature_bring_home
{
using creature_mind::Step;

/// The creature brings home only a thing that is more than this many metres from its home
constexpr float k_AwayFromHome = 50.0f;
/// When it brings a thing home, it stops within this many metres of its home, or nearer when its height is less
constexpr float k_NearestHome = 5.0f;

/// Whether the creature can bring a thing home: the thing is more than k_AwayFromHome from its home, the thing is not
/// alive, and the creature can pick the thing up
[[nodiscard]] bool CanBeBroughtHome(float metresFromHome, bool living, bool canPickUp);

/// Whether a field has food in it to take: it has grown at all, and food is left in it (both above nothing)
[[nodiscard]] bool HasFoodInIt(float growth, float food);

/// How near to its home the creature goes when it brings a thing home: its height, but not more than k_NearestHome
[[nodiscard]] float BringHomeWithin(float height);

/// The field that the creature takes wheat from, and where the field is
struct Field
{
	uint32_t field {0};
	glm::vec2 point {0.0f};
};

/// Bringing a thing home. When its hand is empty, the creature picks up the thing (pickUp), looking at it as it goes
/// to it. Then it walks home to within BringHomeWithin of its height, and puts the thing down there.
/// A living thing brought home (livingThing, by its entity's number) is stopped for good once it is put down
[[nodiscard]] std::vector<Step> BringHome(std::optional<uint32_t> pickUp, glm::vec2 home, float height,
                                          std::optional<uint32_t> livingThing = std::nullopt);

/// Bringing food home. When its hand does not hold food, the creature picks up the food (pickUp). Then it walks home to
/// within its height, and puts the food down there.
/// Living food it picks up is stopped for good at once, before it is carried home.
/// `homeAltitude`: the height the walk keeps for the save (the home's own over the land), none when not known
[[nodiscard]] std::vector<Step> BringFoodHome(std::optional<uint32_t> pickUp, glm::vec2 home, float height, bool living = false,
                                              std::optional<float> homeAltitude = std::nullopt);

/// Taking wheat from a field to its home. When its hand does not hold food, the creature walks to within its height of
/// the field, turns to face the field, lets go of the thing its plan acts on, and takes a handful of wheat from the
/// field, as when it eats from a field. After that, it walks home to within its height, and puts the wheat down there.
[[nodiscard]] std::vector<Step> TakeFoodFromFieldHome(const std::optional<Field>& take, glm::vec2 home, float height);

/// Taking fish home. Unless its hand holds food it can eat (no trip), the creature walks to the fish farm's shoal looking
/// where it goes and brings food out of the sea into its hand, as when it gives fish to a store. Then it walks home to
/// within its height, looking where it goes, and puts the food down there, the main step.
[[nodiscard]] std::vector<Step> TakeFishHome(const std::optional<creature_town_help::FishingTrip>& trip, glm::vec2 home,
                                             float height);

} // namespace openblack::creature_bring_home
