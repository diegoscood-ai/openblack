/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The creatures in a saved game's world file: their own values after a living thing's parts
// (docs/wiki/engine/saved-games.md#openblack, the creature).

#include "WriteCreatures.h"

#include <cstdint>

#include <algorithm>
#include <array>
#include <bit>
#include <optional>
#include <string>
#include <utility>

#include <LHVM.h>
#include <fmt/format.h>

#include "3D/CreatureBody.h"
#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "Creature/CreatureLayers.h"
#include "Creature/CreatureMode.h"
#include "Creature/CreatureMorph.h"
#include "Creature/CreaturePlanner.h"
#include "Creature/CreatureRestAndHome.h"
#include "Creature/CreatureScriptPlay.h"
#include "Creature/CreatureSpells.h"
#include "Creature/LeashRules.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureAutoscale.h"
#include "ECS/Components/CreatureCasting.h"
#include "ECS/Components/CreatureDance.h"
#include "ECS/Components/CreatureFight.h"
#include "ECS/Components/CreatureFizz.h"
#include "ECS/Components/CreatureHandGlows.h"
#include "ECS/Components/CreatureLeash.h"
#include "ECS/Components/CreatureLocomotion.h"
#include "ECS/Components/CreatureMind.h"
#include "ECS/Components/CreaturePartner.h"
#include "ECS/Components/CreatureSizeLimits.h"
#include "ECS/Components/CreatureSpells.h"
#include "ECS/Components/CreatureSwap.h"
#include "ECS/Components/DrawPosition.h"
#include "ECS/Components/ScriptControl.h"
#include "ECS/PlayerCreature.h"
#include "ECS/Registry.h"
#include "ECS/SavedSlot.h"
#include "ECS/SavedWorld/GameWriters.h"
#include "ECS/SavedWorld/WriteArenas.h"
#include "ECS/SavedWorld/WriteLivingParts.h"
#include "ECS/SavedWorld/WriteObjectParts.h"
#include "ECS/ScriptHeld.h"
#include "ECS/Systems/CreatureLocomotionSystemInterface.h"
#include "GameClock.h"
#include "InfoConstants.h"
#include "Input/LocalPlayer.h"
#include "Locator.h"

using namespace openblack;
using namespace openblack::ecs::saved_world_write;
namespace components = openblack::ecs::components;

namespace
{
/// The player number of a creature with no player
constexpr uint8_t k_NoPlayer = 0xFF;

std::string NameOf(entt::entity creature)
{
	return "creature " + std::to_string(entt::to_integral(creature));
}

/// The creature rows: the first, the Giant Ape's, numbered 2517, the species following it downwards in the order of
/// the game's creature tables
constexpr uint32_t k_FirstCreatureRow = 2517;

/// A place in the map coordinates a record keeps: as kept while it is still the place the kept coordinates name, as
/// openblack holds places in metres and the original in map coordinates
gamesave::MapCoords KeptOrSaved(glm::vec3 point, const gamesave::MapCoords* kept)
{
	if (kept != nullptr && map_coords::ToWorld({.x = kept->x, .z = kept->z, .altitude = kept->altitude}) == point)
	{
		return *kept;
	}
	const auto coords = map_coords::FromWorld(point);
	return {.x = coords.x, .z = coords.z, .altitude = coords.altitude};
}

/// Whether the creature's invisible spell is off, as the save tests it before it writes the fizz
bool InvisibleOff(const components::CreatureSpells* spells)
{
	return spells == nullptr || spells->spells[creature_spells::Spell::Invisible].phase == creature_spells::Phase::Off;
}
/// The steps of the game's agenda a script's play is made of: an individual animation, a static one held for its
/// seconds, and the wait until the body is free
constexpr uint32_t k_PlayIndividualStep = 10;
constexpr uint32_t k_PlayStaticStep = 4;
constexpr uint32_t k_WaitUntilFreeStep = 0x85;
/// The other steps of a forced action's agenda: picking a thing up, playing with what it holds, turning to face a
/// thing, walking to a point, going where it can throw, going near a thing, throwing, fainting, setting down what it holds,
/// looking at the hand, taking in what a thing is, sleeping, waiting, turning to face the camera, looking at the camera, facing
/// down the slope, pointing at a point and at a thing
constexpr uint32_t k_PickUpStep = 0;
constexpr uint32_t k_DiscardStep = 1;
/// The clip a set-down a script forces plays
constexpr uint32_t k_PutDownClip = 0x61;
constexpr uint32_t k_HeldObjectActionStep = 3;
constexpr uint32_t k_LookAtHandStep = 0x12;
constexpr uint32_t k_ThrowStep = 5;
/// Starting a dance, and the dance itself for its turns
constexpr uint32_t k_StartTheDanceStep = 0x2C;
constexpr uint32_t k_DanceStep = 0x17;
/// Making a villager a breeder, the disciple kind it is made
constexpr uint32_t k_MakeDiscipleStep = 0x7D;
constexpr uint32_t k_BreederDisciple = 5;
/// Pulling a face, its clip
constexpr uint32_t k_FacialAnimationStep = 0x0D;
/// Stopping a living thing it holds for good
constexpr uint32_t k_RenderImmobileStep = 0x13;
/// Throwing what it holds at a point on the land, and watching a thing fly
constexpr uint32_t k_ThrowAtPosStep = 0x38;
constexpr uint32_t k_LookAtFlyingObjectStep = 0x41;
constexpr uint32_t k_FaintStep = 0xE;
constexpr uint32_t k_MoveToThrowPosStep = 0x10;
constexpr uint32_t k_TurnToFaceObjectStep = 6;
/// Turning to face a point, as a script's focus on a point has it do
constexpr uint32_t k_TurnToFacePosStep = 7;
constexpr uint32_t k_GoNearObjectStep = 0x3D;
/// Running away from a thing, the thing as it was when the run was planned
constexpr uint32_t k_RunAwayStep = 9;
/// Healing the thing it holds
constexpr uint32_t k_HealStep = 0x1B;
constexpr uint32_t k_ObserveObjectStep = 0x3E;
constexpr uint32_t k_SleepStep = 0x84;
constexpr uint32_t k_MoveToPosStep = 8;
constexpr uint32_t k_WaitStep = 0x18;
constexpr uint32_t k_TurnToFaceCameraStep = 0x1F;
constexpr uint32_t k_LookAtCameraStep = 0x42;
constexpr uint32_t k_FaceDownSlopeStep = 0x44;
constexpr uint32_t k_PointAtPointStep = 0x50;
constexpr uint32_t k_PointAtObjectStep = 0x51;
/// Talking, its eyelids fluttering, at the thing the plan is done to
constexpr uint32_t k_TalkStep = 0x89;
/// Following the camera's point of focus, no argument: its reach is the creature's own
constexpr uint32_t k_FollowCameraStep = 0x1E;
/// Telling the player what it feels, no argument
constexpr uint32_t k_CommunicateToPlayerStep = 0x20;
/// Turning its back on a thing, and the poo itself once squatted
constexpr uint32_t k_TurnAwayFromObjectStep = 0x16;
constexpr uint32_t k_PooStep = 0xF;
/// Making a portion of food from a thing and picking it up, then eating what it made
constexpr uint32_t k_MakePortionStep = 0x8A;
constexpr uint32_t k_EatMadeStep = 0x80;
/// From this step on, the plan acts on the creature itself
constexpr uint32_t k_ClearObjectToActOnStep = 0x6C;
/// The drink itself, after the drinking clip
constexpr uint32_t k_DrinkStep = 0x33;
/// Eating a thing, and stomping on it first
constexpr uint32_t k_EatStep = 2;
/// The action of eating a thing alive
constexpr uint32_t k_EatAliveAction = 11;
constexpr uint32_t k_StompStep = 0x11;
/// Raising a totem pole
constexpr uint32_t k_RaiseTotemStep = 0x31;
/// The Die action every faint is: its row, the clip of its faint, the carry home, the wait at home, the wait for the
/// spells to wear off and the rest to get better
constexpr uint32_t k_DieAction = 9;
constexpr uint32_t k_DieFaintClip = 0x6A;
constexpr uint32_t k_TransportHomeStep = 0x70;
constexpr float k_DieHomeWaitSeconds = 3.0f;
constexpr uint32_t k_WaitForSpellsStep = 0x8B;
constexpr uint32_t k_RestStep = 0x82;
/// Backing off from a thing, the miracle's gesture, and casting a miracle at a thing
constexpr uint32_t k_GetAwayFromObjectStep = 0x87;
constexpr uint32_t k_GestureStep = 0x58;
constexpr uint32_t k_CastAtObjectStep = 0x27;
constexpr uint32_t k_CastAtPosStep = 0x28;
constexpr uint32_t k_HealHimselfStep = 0x34;
constexpr uint32_t k_StopBeingOnFireStep = 0x86;
/// How long the game's look at the camera lasts, in seconds
constexpr float k_LookAtCameraSeconds = 5.0f;

/// An action row a script may force whose agenda openblack builds as the game does: its steps and the place of its main
/// step
struct ForcedRow
{
	uint32_t action;
	/// Its steps, none for an agenda whose steps the game draws or chooses as it makes it (its main step is then the
	/// one openblack marks)
	std::optional<size_t> steps;
	uint32_t main;
	/// Its main step is its last, the cast, whatever steps come before it
	bool mainIsLast {false};
	/// Its main step is the one openblack marks, and with none marked its last, as the game takes an agenda that named
	/// no main step
	bool lastWhenNoneMarked {false};
};
/// Sitting down at a thing (walk there, face it, face down the slope, sit), looking at the camera, pointing at a thing,
/// pointing at the camera (turn to it, point), looking at a thing for a while or for ever (turn to it, wait), waving
/// at the player (turn to the camera, wave) and being idle (twice a wait and a yawn, the last yawn the main step);
/// the creature guide's: being frightened on the spot (frightened, a wait, frightened again), waving at a thing (go near
/// it, face it, wave), smiling at a friend (go near, face it, and a happy clip at random) and holding a thing (pick it
/// up unless the hand is full, face the camera, play with it while the creature has done so less than twice, a wait)
/// looking a thing over (go near it, face it, watch its foot, take in what it is) and sleeping at home (a yawn at
/// random, the walk home, face down the slope, the main sleep, a dazed wake); hurling a thing (angry at random, pick it
/// up unless the hand is full, go where it can throw, the main throw), dying for good (the main faint, a long wait),
/// looking at the hand, setting down what it holds (with no main step) and sleeping by a thing (the walk to a clear
/// place by it, a yawn at random, face down the slope, the main sleep, a dazed wake); a poo and a fart by a thing (the
/// need-a-poo clip at random, go right up to it, turn its back on it, the main squat, the poo itself) and eating from a
/// food pile (the walk to it, face it, make a portion and pick it up, the main eat); eating a thing alive (hungry at
/// random and the pick-up, unless it holds a thing it can eat, then the main eat) and stomping on it and eating it (the
/// stomp and the pick-up unless it holds a thing it can eat, the main eat) and raising a totem pole (go near it, face it,
/// the summoning clip, the main raise); casting a fireball, a lightning bolt, a healing miracle's power-ups and the itch
/// on a creature (angry, kind or playful at random, the walk near it or to a clear place, the back-off, the turn to it,
/// the miracle's gesture and the main cast); showing off at a thing, as a fight's winner does (go near it, face it, the
/// impressive pose and one of two more, the last the main step); running home in fear (frightened at random, then the
/// main run home); the other casts at a thing openblack plays, with the power-ups' cast agenda (the cast its last
/// and main step); pooing at home (the walk home, then the poo's steps) and resting on the spot (the main wait); pointing at
/// the hand (the turn to the camera, the main point at the hand's place); going home to recover (the walk home, the
/// face down the slope, the main rest until better, the dazed wake); stroking a cuddly toy (the pick-up, the main stroke
/// in the hand); wood cast by a workshop or a building site, the shields, the explosion's power-ups, water on crops, a
/// tree, a field or a fire and on the tree a town uses, the power-ups' too, with the power-ups' cast agenda (the cast its
/// last and main step); getting high on a mushroom (its pick-up unless it held one, the main eat); taking a toy home
/// (its pick-up, the walk home, the put-down or toss, the last step the main one as the game has no other); throwing a
/// die (its pick-up unless the hand was full, the throw at the land beside it, the main watch of its flight, the happy or
/// sad clip); looking at its temple (the turn to the part, the watch of its top, a point at it or not, the watches of its
/// foot and top, the last the main one); bringing food home (its pick-up and the stop of living food unless it held food,
/// the walk home, the main put-down); playing with a villager (the walk near it, the turn to it, a playful clip or not,
/// a face pulled, the main point at it, another face); a sacrifice (the pick-up unless it held a living thing, the walk to
/// the altar, the turn to it, the put-down, the last the main one); making a breeder (the pick-up of the villager, the
/// main stroke in the hand, the making, the put-down); a goal cheered or regretted (its one clip); a deed noticed (the
/// point at it unless the hand was full, the turn to the camera, the looks at it, the last the main one, the clips); a
/// friend howled at (the turn to it, the howl), pined for (the turn, the point, the main sad clip) and looked for (the
/// point, the main sad clip, the walk near it); a creature shown it is hated (the walk near it, the turn, a point or not,
/// the angry clip, a last one or not, the last the main one) or how nice it is reckoned (the turn, the main face or clip);
/// a shield cast round a town, with the power-ups' cast agenda (the cast its last and main step); a dance outside the
/// temple or round a thing (the walk near it, the dance's start, the turn to the temple, the dance, the last the main
/// one); healing itself (the heal cast at where it stands, the main heal); putting out its own fire with water
/// (the walk to a clear place, the cast at itself, the main stop of its fire); being silly with the player (four times
/// the turn to the camera, the talk, the playful clip three times in four, the last of them the main step, the laugh
/// and the talk again one time in two, a face pulled; with no playful clip drawn the last face the main step); going to
/// the middle of the screen (following the camera's point of focus, the main turn to the camera) and being pathetic to
/// the player (the follow, the turn to the camera, the main pathetic clip); being cross with the player (the follow,
/// the turn to the camera, the main rude sign one time in two, else the main taunt); following the player, as its own
/// plan rather than a script's play (the follow, the turn to the camera, the main clip asking to be looked at); howling
/// at the player (the turn to the camera, the howl, with no main step named, so the howl); showing the player what it
/// feels (the turn to the camera, the main telling of its state, both with the face of its attitude to the player)
constexpr std::array<ForcedRow, 123> k_ForcedRows {{
    {.action = 58, .steps = 2, .main = 1},
    {.action = 240, .steps = 3, .main = 2},
    {.action = 20, .steps = 4, .main = 3},
    {.action = 17, .steps = std::nullopt, .main = 0},
    {.action = 78, .steps = std::nullopt, .main = 0},
    {.action = 15, .steps = std::nullopt, .main = 0},
    {.action = 8, .steps = 1, .main = 0},
    {.action = 67, .steps = 1, .main = 0xFFFFFFFF},
    {.action = 217, .steps = 2, .main = 0},
    {.action = 261, .steps = 2, .main = 0},
    {.action = 174, .steps = 3, .main = 2},
    {.action = 91, .steps = 3, .main = 2},
    {.action = 60, .steps = std::nullopt, .main = 1},
    {.action = 64, .steps = std::nullopt, .main = 0},
    {.action = 81, .steps = 4, .main = 3},
    {.action = 90, .steps = 2, .main = 1},
    {.action = 161, .steps = 4, .main = 3},
    {.action = 82, .steps = 1, .main = 0},
    {.action = 163, .steps = 1, .main = 0},
    {.action = 168, .steps = 2, .main = 1},
    // throwing a thing at the camera: its pick-up unless the hand was full, then the main throw at the camera's place
    {.action = 69, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    // throwing a toy to the player's hand: its pick-up, the main throw at the hand unless the hand was full, the happy
    // clip; with no throw the game's agenda takes its last step as the main one
    {.action = 171, .steps = std::nullopt, .main = 0, .lastWhenNoneMarked = true},
    {.action = 188, .steps = 2, .main = 1},
    {.action = 189, .steps = 2, .main = 1},
    {.action = 19, .steps = std::nullopt, .main = 0},
    {.action = 177, .steps = std::nullopt, .main = 0},
    {.action = 158, .steps = 4, .main = 3},
    // eating from a storage pit's food pile and from a field: the walk to it, face it, the plan then on the creature
    // itself, make a portion and pick it up, the main eat
    {.action = 65, .steps = 5, .main = 4},
    {.action = 66, .steps = 5, .main = 4},
    // sitting down on the beach: the walk to a clear place by the sea, the turn to the sea, the main sit
    {.action = 218, .steps = 3, .main = 2},
    // drinking from the sea: the walk to the water point or the coast unless it stands in the water, the turn to the sea
    // at a coast, the main drinking clip and the drink
    {.action = 55, .steps = std::nullopt, .main = 0},
    {.action = 11, .steps = std::nullopt, .main = 0},
    {.action = 13, .steps = std::nullopt, .main = 0},
    {.action = 56, .steps = 4, .main = 3},
    {.action = 96, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 99, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 102, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 120, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 39, .steps = 4, .main = 3},
    {.action = 170, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 12, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 16, .steps = std::nullopt, .main = 0},
    {.action = 38, .steps = std::nullopt, .main = 0},
    {.action = 59, .steps = 3, .main = 1},
    {.action = 71, .steps = 1, .main = 0},
    {.action = 72, .steps = 1, .main = 0},
    {.action = 74, .steps = 1, .main = 0},
    {.action = 75, .steps = 1, .main = 0},
    {.action = 92, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 18, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 47, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 95, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 103, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 105, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 106, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 107, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 108, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 109, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 110, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 111, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 112, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 113, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 114, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 115, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 116, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 117, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 118, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 119, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 98, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 101, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 104, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 46, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 97, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 45, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 100, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 175, .steps = std::nullopt, .main = 0},
    {.action = 178, .steps = 1, .main = 0},
    {.action = 169, .steps = 2, .main = 1},
    {.action = 179, .steps = 4, .main = 2},
    {.action = 323, .steps = 2, .main = 1},
    {.action = 302, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 326, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 327, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 183, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 184, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 248, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 185, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 186, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 238, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 239, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 304, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 305, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 325, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 181, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 322, .steps = 3, .main = 2},
    {.action = 324, .steps = std::nullopt, .main = 0},
    {.action = 190, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 164, .steps = std::nullopt, .main = 0},
    {.action = 299, .steps = std::nullopt, .main = 0},
    {.action = 282, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 287, .steps = 4, .main = 1},
    {.action = 226, .steps = 1, .main = 0},
    {.action = 227, .steps = 1, .main = 0},
    {.action = 242, .steps = std::nullopt, .main = 0},
    {.action = 243, .steps = std::nullopt, .main = 0},
    {.action = 244, .steps = std::nullopt, .main = 0},
    {.action = 267, .steps = std::nullopt, .main = 0},
    {.action = 268, .steps = std::nullopt, .main = 0},
    {.action = 315, .steps = 2, .main = 1},
    {.action = 214, .steps = 3, .main = 2},
    {.action = 215, .steps = 3, .main = 1},
    {.action = 219, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 173, .steps = 2, .main = 1},
    {.action = 286, .steps = std::nullopt, .main = 0, .mainIsLast = true},
    {.action = 250, .steps = 4, .main = 3},
    {.action = 251, .steps = 3, .main = 2},
    {.action = 172, .steps = std::nullopt, .main = 0, .lastWhenNoneMarked = true},
    {.action = 88, .steps = 2, .main = 1},
    {.action = 206, .steps = 3, .main = 2},
    {.action = 207, .steps = 3, .main = 2},
    {.action = 22, .steps = 3, .main = 2},
    {.action = 316, .steps = 2, .main = 1},
    {.action = 23, .steps = 2, .main = 1},
}};
/// The desire a plan has once a finished one is cleared: none of the forty
constexpr uint32_t k_NoDesire = 40;

/// A thing by its number, or none
gamesave::Ref RefOf(const std::optional<uint32_t>& thing, const std::function<gamesave::Ref(uint32_t)>& refOf)
{
	return thing.has_value() ? refOf(*thing) : gamesave::Ref {};
}

/// Seconds as the game's whole turns
uint32_t TurnsOf(float seconds)
{
	return static_cast<uint32_t>(game_clock::TicksForSeconds(seconds));
}

/// A step of a forced action's agenda as the game keeps it, by the sub-action it is and its argument; none for a step
/// openblack does not build as the game does, with the reason
std::optional<gamesave::AgendaStep> ForcedStepOf(const creature_mind::Step& step, const components::CreatureMindState& mind,
                                                 const std::function<gamesave::Ref(uint32_t)>& refOf,
                                                 const gamesave::Ref& actOn, bool eatsMade, std::string& why,
                                                 const std::function<float(glm::vec2)>* clearAreaGround = nullptr,
                                                 const std::function<float(glm::vec2)>* facePosGround = nullptr)
{
	using Kind = creature_mind::Step::Kind;
	using Movement = creature_mind::Movement::Kind;
	if (step.kind == Kind::Static && step.faint)
	{
		// fainting, its clip the faint's
		return gamesave::AgendaStep {.action = k_FaintStep, .integer = static_cast<uint32_t>(step.sequence[0])};
	}
	if (step.kind == Kind::Static && step.untilBetter)
	{
		// resting until it is better
		return gamesave::AgendaStep {.action = k_RestStep};
	}
	if (step.kind == Kind::Static && step.untilRested)
	{
		// sleeping until rested
		return gamesave::AgendaStep {.action = k_SleepStep};
	}
	if (step.kind == Kind::Static)
	{
		return gamesave::AgendaStep {
		    .action = k_PlayStaticStep, .integer = static_cast<uint32_t>(step.animation), .real = step.seconds};
	}
	if (step.kind == Kind::Action)
	{
		return gamesave::AgendaStep {.action = k_PlayIndividualStep, .integer = static_cast<uint32_t>(step.animation)};
	}
	if (step.kind == Kind::CommunicateToPlayer)
	{
		return gamesave::AgendaStep {.action = k_CommunicateToPlayerStep};
	}
	if (step.kind == Kind::FollowCamera)
	{
		return gamesave::AgendaStep {.action = k_FollowCameraStep};
	}
	if (step.kind == Kind::Overlay && step.flutterEyelids)
	{
		// talking at the thing the plan is done to
		return gamesave::AgendaStep {.action = k_TalkStep, .object = actOn};
	}
	if (step.kind == Kind::Observe && step.object.has_value())
	{
		// taking in what a thing is: the kind of the creature's belief about it
		const auto* belief = mind.beliefs.Find(static_cast<entt::entity>(*step.object));
		if (belief == nullptr)
		{
			why = "a forced look over a thing it holds no belief about";
			return std::nullopt;
		}
		return gamesave::AgendaStep {.action = k_ObserveObjectStep, .integer = belief->kind};
	}
	if (step.kind == Kind::Wait)
	{
		return gamesave::AgendaStep {.action = k_WaitStep, .integer = TurnsOf(step.seconds)};
	}
	if (step.kind == Kind::LookAtCamera)
	{
		// for its turns, else its seconds, else the plain look's
		return gamesave::AgendaStep {
		    .action = k_LookAtCameraStep,
		    .integer = step.turns.value_or(TurnsOf(step.seconds > 0.0f ? step.seconds : k_LookAtCameraSeconds))};
	}
	if (step.kind == Kind::Move && step.movement.kind == Movement::TurnToFaceObject)
	{
		return gamesave::AgendaStep {
		    .action = k_TurnToFaceObjectStep, .object = RefOf(step.movement.object, refOf), .real = step.seconds};
	}
	if (step.kind == Kind::Move && step.movement.kind == Movement::TurnToFace && step.gaze.has_value() && step.gaze->camera)
	{
		return gamesave::AgendaStep {.action = k_TurnToFaceCameraStep};
	}
	if (step.kind == Kind::Move && step.movement.kind == Movement::TurnToFace && step.movement.pointHeight.has_value())
	{
		// turning to face a point with its height
		const auto at = step.movement.point;
		return gamesave::AgendaStep {.action = k_TurnToFacePosStep, .point = {at.x, *step.movement.pointHeight, at.y}};
	}
	// turning to face a place the action found as a map position with no height of its own: a point on the land there
	if (step.kind == Kind::Move && step.movement.kind == Movement::TurnToFace && facePosGround != nullptr)
	{
		const auto at = step.movement.point;
		return gamesave::AgendaStep {.action = k_TurnToFacePosStep, .point = {at.x, (*facePosGround)(at), at.y}};
	}
	if (step.kind == Kind::Move && step.movement.kind == Movement::TurnAwayFromObject)
	{
		return gamesave::AgendaStep {.action = k_TurnAwayFromObjectStep, .object = RefOf(step.movement.object, refOf)};
	}
	if (step.kind == Kind::ClearObjectToActOn)
	{
		return gamesave::AgendaStep {.action = k_ClearObjectToActOnStep};
	}
	if (step.kind == Kind::Object && step.order.kind == creature_mind::ObjectOrder::Kind::PickUpPortion)
	{
		return gamesave::AgendaStep {.action = k_MakePortionStep,
		                             .object = RefOf(step.order.object, refOf),
		                             .integer = static_cast<uint32_t>(step.order.portion)};
	}
	if (step.kind == Kind::Object && step.order.kind == creature_mind::ObjectOrder::Kind::Eat)
	{
		// eating the portion it made, else the thing the plan is done to
		if (eatsMade)
		{
			return gamesave::AgendaStep {.action = k_EatMadeStep};
		}
		return gamesave::AgendaStep {.action = k_EatStep, .object = actOn};
	}
	if (step.kind == Kind::Move && step.movement.kind == Movement::GetAwayFromObject)
	{
		return gamesave::AgendaStep {
		    .action = k_GetAwayFromObjectStep, .object = RefOf(step.movement.object, refOf), .real = step.movement.maxDistance};
	}
	if (step.kind == Kind::Gesture)
	{
		return gamesave::AgendaStep {.action = k_GestureStep, .integer = static_cast<uint32_t>(step.animation)};
	}
	if (step.kind == Kind::Cast && step.cast.object.has_value())
	{
		// cast from its pose at the thing and held for its seconds
		return gamesave::AgendaStep {.action = k_CastAtObjectStep,
		                             .object = RefOf(step.cast.object, refOf),
		                             .integer = static_cast<uint32_t>(step.animation),
		                             .real = step.seconds,
		                             .spell = step.cast.magicType};
	}
	if (step.kind == Kind::Cast && step.cast.place.has_value())
	{
		// cast from its pose at a place, held for its seconds: healing itself, at where its body stands
		const auto& place = *step.cast.place;
		return gamesave::AgendaStep {.action = k_CastAtPosStep,
		                             .integer = static_cast<uint32_t>(step.animation),
		                             .point = {place.x, place.y, place.z},
		                             .real = step.seconds,
		                             .spell = step.cast.magicType};
	}
	if (step.kind == Kind::HealItself)
	{
		return gamesave::AgendaStep {.action = k_HealHimselfStep};
	}
	if (step.kind == Kind::CoolDown)
	{
		// its own fire stops, after the water it cast at itself
		return gamesave::AgendaStep {.action = k_StopBeingOnFireStep};
	}
	if (step.kind == Kind::RaiseTotem)
	{
		return gamesave::AgendaStep {.action = k_RaiseTotemStep, .object = RefOf(step.object, refOf)};
	}
	if (step.kind == Kind::Object && step.order.kind == creature_mind::ObjectOrder::Kind::Destroy)
	{
		return gamesave::AgendaStep {.action = k_StompStep, .object = RefOf(step.order.object, refOf)};
	}
	if (step.kind == Kind::Apply && step.effect == creature_mind::Effect::Poo)
	{
		return gamesave::AgendaStep {.action = k_PooStep};
	}
	if (step.kind == Kind::Apply && step.effect == creature_mind::Effect::Drink)
	{
		return gamesave::AgendaStep {.action = k_DrinkStep};
	}
	if (step.kind == Kind::Move && step.movement.kind == Movement::GoNearObject)
	{
		return gamesave::AgendaStep {
		    .action = k_GoNearObjectStep, .object = RefOf(step.movement.object, refOf), .real = step.movement.maxDistance};
	}
	if (step.kind == Kind::Object && step.order.kind == creature_mind::ObjectOrder::Kind::PickUp)
	{
		return gamesave::AgendaStep {.action = k_PickUpStep, .object = RefOf(step.order.object, refOf)};
	}
	if (step.kind == Kind::HealThing && step.object.has_value())
	{
		// healing the thing it holds
		return gamesave::AgendaStep {.action = k_HealStep, .object = RefOf(step.object, refOf)};
	}
	if (step.kind == Kind::Object && step.order.kind == creature_mind::ObjectOrder::Kind::Discard)
	{
		// letting go of what it holds, with its clip
		return gamesave::AgendaStep {.action = k_DiscardStep, .integer = static_cast<uint32_t>(step.order.animation)};
	}
	if (step.kind == Kind::Move && step.movement.kind == Movement::FleeFrom && step.movement.object.has_value())
	{
		// running away from the thing
		return gamesave::AgendaStep {.action = k_RunAwayStep, .object = RefOf(step.movement.object, refOf)};
	}
	if (step.kind == Kind::Object && step.order.kind == creature_mind::ObjectOrder::Kind::PutDown)
	{
		// setting down what it holds, with the put-down's clip
		return gamesave::AgendaStep {.action = k_DiscardStep, .integer = k_PutDownClip};
	}
	if (step.kind == Kind::WatchHand)
	{
		return gamesave::AgendaStep {.action = k_LookAtHandStep};
	}
	if (step.kind == Kind::Object && step.order.kind == creature_mind::ObjectOrder::Kind::Throw &&
	    !step.order.object.has_value() && clearAreaGround != nullptr)
	{
		// thrown at a point on the land there
		const auto at = step.order.point;
		return gamesave::AgendaStep {.action = k_ThrowAtPosStep,
		                             .point = {at.x, step.order.pointHeight.value_or((*clearAreaGround)(at)), at.y}};
	}
	if (step.kind == Kind::Face)
	{
		return gamesave::AgendaStep {.action = k_FacialAnimationStep, .integer = static_cast<uint32_t>(step.animation)};
	}
	if (step.kind == Kind::Dance && step.dance.kind == creature_mind::DanceOrder::Kind::Start)
	{
		return gamesave::AgendaStep {.action = k_StartTheDanceStep};
	}
	if (step.kind == Kind::Dance && step.dance.kind == creature_mind::DanceOrder::Kind::Dance)
	{
		return gamesave::AgendaStep {.action = k_DanceStep, .integer = step.dance.count};
	}
	if (step.kind == Kind::MakeDisciple)
	{
		return gamesave::AgendaStep {
		    .action = k_MakeDiscipleStep, .object = RefOf(step.object, refOf), .integer = k_BreederDisciple};
	}
	if (step.kind == Kind::RenderImmobile)
	{
		return gamesave::AgendaStep {.action = k_RenderImmobileStep, .object = RefOf(step.object, refOf)};
	}
	if (step.kind == Kind::WatchFlying)
	{
		return gamesave::AgendaStep {.action = k_LookAtFlyingObjectStep, .object = RefOf(step.object, refOf)};
	}
	if (step.kind == Kind::Object && step.order.kind == creature_mind::ObjectOrder::Kind::Throw)
	{
		return gamesave::AgendaStep {.action = k_ThrowStep, .object = RefOf(step.order.object, refOf)};
	}
	if (step.kind == Kind::Move && step.movement.kind == Movement::ToThrowPosition)
	{
		return gamesave::AgendaStep {
		    .action = k_MoveToThrowPosStep, .object = RefOf(step.movement.object, refOf), .real = step.movement.maxDistance};
	}
	if (step.kind == Kind::Object && step.order.kind == creature_mind::ObjectOrder::Kind::Keep)
	{
		return gamesave::AgendaStep {.action = k_HeldObjectActionStep, .integer = static_cast<uint32_t>(step.order.animation)};
	}
	if (step.kind == Kind::Move && step.movement.kind == Movement::FaceDownSlope)
	{
		return gamesave::AgendaStep {.action = k_FaceDownSlopeStep};
	}
	if (step.kind == Kind::Object && step.order.kind == creature_mind::ObjectOrder::Kind::PointAt)
	{
		const float seconds = step.order.seconds.value_or(0.0f);
		if (step.order.object.has_value())
		{
			return gamesave::AgendaStep {
			    .action = k_PointAtObjectStep, .object = RefOf(step.order.object, refOf), .real = seconds};
		}
		return gamesave::AgendaStep {.action = k_PointAtPointStep,
		                             .point = {step.order.point.x, step.order.pointHeight.value_or(0.0f), step.order.point.y},
		                             .real = seconds};
	}
	if (step.kind == Kind::Move && step.movement.kind == Movement::ToPoint && step.movement.pointHeight.has_value())
	{
		// a walk to a point, within the step's distance of it
		return gamesave::AgendaStep {.action = k_MoveToPosStep,
		                             .point = {step.movement.point.x, *step.movement.pointHeight, step.movement.point.y},
		                             .real = step.movement.maxDistance};
	}
	// a walk to the middle of a clear area the action found: the game's area is a map position with no height of its
	// own, so its point is on the land there
	if (step.kind == Kind::Move && step.movement.kind == Movement::ToPoint && clearAreaGround != nullptr)
	{
		const auto at = step.movement.point;
		return gamesave::AgendaStep {
		    .action = k_MoveToPosStep, .point = {at.x, (*clearAreaGround)(at), at.y}, .real = step.movement.maxDistance};
	}
	// a walk to a point whose height is not held
	why = step.kind == Kind::Move ? "a forced action still walking to its place" : "a step of a forced action not written yet";
	return std::nullopt;
}

std::optional<gamesave::KeptCreaturePlan> StarterPlanOf(const components::CreatureMindState* mind, gamesave::Ref self,
                                                        gamesave::Ref opponent, uint32_t current, uint32_t state,
                                                        bool otherRude, bool ownRude, std::string& why);

/// A fight a script forces before the fight has it: at the request to the other creature or waiting for it to stand
/// still, the fight's agenda from that step, with the taunts the agenda drew as it was made. None at any other step, or
/// with no taunts drawn
std::optional<gamesave::KeptCreaturePlan> ForcedFightPlanOf(const components::CreatureMindState& mind,
                                                            const creature_planner::Plan& current, gamesave::Ref self,
                                                            const std::function<gamesave::Ref(uint32_t)>& refOf,
                                                            std::string& why)
{
	using Kind = creature_mind::Step::Kind;
	const auto& idle = mind.idle;
	const auto fight = std::ranges::find(idle.agenda, Kind::Fight, &creature_mind::Step::kind);
	if (!current.object.has_value() || fight == idle.agenda.end() || !fight->taunts.has_value() || idle.step > 1 ||
	    idle.agenda.size() < 2 || idle.agenda[0].kind != Kind::RequestPartner || idle.agenda[1].kind != Kind::Demobilise)
	{
		why = "a fight a script forces, not at its request or the other's stand-still, or with no taunts drawn";
		return std::nullopt;
	}
	return StarterPlanOf(&mind, self, refOf(*current.object), static_cast<uint32_t>(idle.step), idle.stepStarted ? 1U : 0U,
	                     fight->taunts->otherRude, fight->taunts->ownRude, why);
}

/// An action a script forces, as the game's agenda keeps it: its plan of obeying its player with the action's row, what
/// it is done for, to and with, and its agenda from the step it is at, for the rows openblack builds as the game does.
/// `desire`: the plan's own desire for an action of these rows the creature took up itself while a script holds it
/// (the game's save writes whatever agenda a creature is on); obeying its player for a forced one
std::optional<gamesave::KeptCreaturePlan> ForcedPlanOf(const components::CreatureMindState& mind,
                                                       const creature_planner::Plan& current, gamesave::Ref self,
                                                       const std::function<gamesave::Ref(uint32_t)>& refOf, std::string& why,
                                                       creature_desires::Desire desire = creature_desires::Desire::ObeyPlayer)
{
	const auto row = std::ranges::find(k_ForcedRows, current.action, &ForcedRow::action);
	const auto& idle = mind.idle;
	// A fight a script forces is written by its fight once the fight has started; before, at the request or the other's
	// stand-still, as the fight's agenda at that step, with the two taunts the agenda drew as it was built
	constexpr uint32_t k_FightAction = 21;
	if (current.action == k_FightAction)
	{
		return ForcedFightPlanOf(mind, current, self, refOf, why);
	}
	// A dance with villagers a script forces is written as the game's fourteen dance steps, as a creature's own one
	const std::function<float(glm::vec2)> danceGround = [](glm::vec2 at) {
		return Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetHeightAt(at) : 0.0f;
	};
	if (auto steps = DanceStepsOf(idle.agenda, idle.step, danceGround, refOf); steps.has_value())
	{
		// the last of its main steps the point at the place
		constexpr uint32_t k_LastMainDanceStep = 8;
		return gamesave::KeptCreaturePlan {
		    .desire = static_cast<uint32_t>(desire),
		    .action = current.action,
		    .objects = {RefOf(current.activityObject, refOf), RefOf(current.object, refOf), RefOf(current.instrument, refOf)},
		    .firstWord = idle.stepStarted ? 0U : 1U,
		    .current = static_cast<uint32_t>(idle.step),
		    .state = idle.stepStarted ? 1U : 0U,
		    .count = static_cast<uint32_t>(idle.agenda.size()),
		    .words = {0, k_LastMainDanceStep, 0},
		    .steps = std::move(*steps),
		    .creature = self};
	}
	if (row == k_ForcedRows.end())
	{
		why = fmt::format("a forced action of row {}, whose agenda is not written yet", current.action);
		return std::nullopt;
	}
	if ((row->steps.has_value() && idle.agenda.size() != *row->steps) || idle.step >= idle.agenda.size())
	{
		// sitting where it stands, say, openblack keeps fewer steps than the game's
		why = fmt::format("a forced action of row {} of {} steps, not the game's {}", current.action, idle.agenda.size(),
		                  row->steps.value_or(0));
		return std::nullopt;
	}
	// the main step: the last one openblack marks, as the game's last main step added, else the row's
	const auto marked =
	    std::ranges::find_last_if(idle.agenda, [](const creature_mind::Step& step) { return step.main; }).begin();
	if (!row->steps.has_value() && !row->mainIsLast && !row->lastWhenNoneMarked && marked == idle.agenda.end())
	{
		why = fmt::format("a forced action of row {} with no main step", current.action);
		return std::nullopt;
	}
	const auto main = row->mainIsLast               ? static_cast<uint32_t>(idle.agenda.size() - 1)
	                  : marked != idle.agenda.end() ? static_cast<uint32_t>(marked - idle.agenda.begin())
	                  : row->lastWhenNoneMarked     ? static_cast<uint32_t>(idle.agenda.size() - 1)
	                                                : row->main;
	// the game saves a creature dead for ever from its agenda's first step
	constexpr uint32_t k_DeadForeverAction = 261;
	const size_t first = current.action == k_DeadForeverAction ? 0 : idle.step;
	gamesave::KeptCreaturePlan plan {
	    .desire = static_cast<uint32_t>(desire),
	    .action = current.action,
	    .objects = {RefOf(current.activityObject, refOf), RefOf(current.object, refOf), RefOf(current.instrument, refOf)},
	    .firstWord = idle.stepStarted ? 0U : 1U,
	    .current = static_cast<uint32_t>(first),
	    .state = idle.stepStarted ? 1U : 0U,
	    .count = static_cast<uint32_t>(idle.agenda.size()),
	    .words = {0, main, 0},
	    .creature = self};
	const auto actOn = RefOf(current.object, refOf);
	const bool eatsMade = std::ranges::any_of(idle.agenda, [](const creature_mind::Step& step) {
		return step.kind == creature_mind::Step::Kind::Object &&
		       step.order.kind == creature_mind::ObjectOrder::Kind::PickUpPortion;
	});
	// A fireball's power-up walks first to the middle of a clear area it found, and so do water cast at itself and a
	// sleep by a thing (the game's MapCoords of the area, its altitude zeroed, taken as a point on the land there); a
	// sleep by a thing that found none walks home, whose altitude is zeroed too; a die is thrown at the land beside the
	// creature
	constexpr uint32_t k_CastFireballPowerUp = 96;
	constexpr uint32_t k_CastFireball = 46;
	constexpr uint32_t k_CastFireballSecondPowerUp = 97;
	constexpr uint32_t k_SleepByObject = 78;
	constexpr uint32_t k_ThrowDie = 324;
	constexpr uint32_t k_CastWaterOnItself = 240;
	constexpr uint32_t k_ThrowAtCamera = 69;
	constexpr uint32_t k_PlayThrowingGameWithPlayer = 171;
	// sitting on the beach walks to the middle of a clear area by the sea and turns to the sea's place, both map
	// positions taken as points on the land there
	constexpr uint32_t k_SitDownOnBeach = 218;
	const std::function<float(glm::vec2)> groundAt = [](glm::vec2 at) {
		return Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetHeightAt(at) : 0.0f;
	};
	const auto* clearAreaGround = current.action == k_CastFireballPowerUp || current.action == k_CastFireball ||
	                                      current.action == k_CastFireballSecondPowerUp || current.action == k_SleepByObject ||
	                                      current.action == k_ThrowDie || current.action == k_CastWaterOnItself ||
	                                      current.action == k_ThrowAtCamera || current.action == k_PlayThrowingGameWithPlayer ||
	                                      current.action == k_SitDownOnBeach
	                                  ? &groundAt
	                                  : nullptr;
	const auto* facePosGround = current.action == k_SitDownOnBeach ? &groundAt : nullptr;
	for (size_t i = first; i < idle.agenda.size(); ++i)
	{
		const auto step = ForcedStepOf(idle.agenda[i], mind, refOf, actOn, eatsMade, why, clearAreaGround, facePosGround);
		if (!step.has_value())
		{
			return std::nullopt;
		}
		plan.steps.push_back(*step);
	}
	return plan;
}

/// A creature's own plan of sleeping on the spot that found no clear place, the game's plain sleep its agenda (a yawn
/// or not, the walk home, the face down the slope, the sleep, the main step, and the wake): its plan as the game keeps
/// it, the walk's point on the land at its place, as the game's walk home takes it; none for any other agenda
std::optional<gamesave::KeptCreaturePlan> OwnSleepPlanOf(const components::CreatureMindState& mind,
                                                         const creature_planner::Plan& current, gamesave::Ref self,
                                                         const std::function<gamesave::Ref(uint32_t)>& refOf,
                                                         const std::function<float(glm::vec2)>& groundAt, std::string& why)
{
	constexpr uint32_t k_SleepOnTheSpot = 313;
	using Kind = creature_mind::Step::Kind;
	using Movement = creature_mind::Movement::Kind;
	const auto& idle = mind.idle;
	const auto& agenda = idle.agenda;
	// a yawn or not, then the walk home, the face down the slope, the sleep and the wake
	const size_t from = agenda.size() == 5 ? 1 : 0;
	const bool plainSleep = current.action == k_SleepOnTheSpot && (agenda.size() == 4 || agenda.size() == 5) &&
	                        (from == 0 || agenda[0].kind == Kind::Action) && agenda[from].kind == Kind::Move &&
	                        agenda[from].movement.kind == Movement::ToPoint && agenda[from + 1].kind == Kind::Move &&
	                        agenda[from + 1].movement.kind == Movement::FaceDownSlope &&
	                        agenda[from + 2].kind == Kind::Static && agenda[from + 2].untilRested &&
	                        agenda[from + 3].kind == Kind::Action;
	if (!plainSleep || idle.step >= agenda.size())
	{
		return std::nullopt;
	}
	gamesave::KeptCreaturePlan plan {
	    .desire = static_cast<uint32_t>(current.desire),
	    .action = current.action,
	    .objects = {RefOf(current.activityObject, refOf), RefOf(current.object, refOf), RefOf(current.instrument, refOf)},
	    .firstWord = idle.stepStarted ? 0U : 1U,
	    .current = static_cast<uint32_t>(idle.step),
	    .state = idle.stepStarted ? 1U : 0U,
	    .count = static_cast<uint32_t>(agenda.size()),
	    .words = {0, static_cast<uint32_t>(from + 2), 0},
	    .creature = self};
	const auto actOn = RefOf(current.object, refOf);
	for (size_t i = idle.step; i < agenda.size(); ++i)
	{
		auto step = agenda[i];
		if (step.kind == Kind::Move && step.movement.kind == Movement::ToPoint && !step.movement.pointHeight.has_value())
		{
			step.movement.pointHeight = groundAt(step.movement.point);
		}
		const auto saved = ForcedStepOf(step, mind, refOf, actOn, false, why);
		if (!saved.has_value())
		{
			return std::nullopt;
		}
		plan.steps.push_back(*saved);
	}
	return plan;
}
/// A creature's own plan of fishing and eating the catch, as the game keeps it: the walk to the shoal, the food made from
/// the sea, its pick-up and the eat of it, the main step, each the game's own. None for any other agenda
std::optional<gamesave::KeptCreaturePlan> FishAndEatPlanOf(const components::CreatureMindState& mind,
                                                           const creature_planner::Plan& current, gamesave::Ref self,
                                                           const std::function<gamesave::Ref(uint32_t)>& refOf)
{
	constexpr uint32_t k_FishAndEat = 155;
	constexpr uint32_t k_FishFromSeaStep = 0x5C;
	constexpr uint32_t k_PickUpMadeStep = 0x37;
	constexpr uint32_t k_GameSteps = 4;
	constexpr uint32_t k_MainStep = 3;
	using Kind = creature_mind::Step::Kind;
	using Order = creature_mind::ObjectOrder::Kind;
	const auto& idle = mind.idle;
	const auto& agenda = idle.agenda;
	const bool fishing =
	    current.action == k_FishAndEat && agenda.size() == k_GameSteps && agenda[0].kind == Kind::Move &&
	    agenda[0].movement.kind == creature_mind::Movement::Kind::ToPoint && agenda[0].movement.pointHeight.has_value() &&
	    agenda[1].kind == Kind::Object && agenda[1].order.kind == Order::FishFromSea && agenda[2].kind == Kind::Object &&
	    agenda[2].order.kind == Order::PickUpMade && agenda[3].kind == Kind::Object && agenda[3].order.kind == Order::Eat;
	if (!fishing || idle.step >= agenda.size())
	{
		return std::nullopt;
	}
	const auto gameStep = static_cast<uint32_t>(idle.step);
	gamesave::KeptCreaturePlan plan {
	    .desire = static_cast<uint32_t>(current.desire),
	    .action = current.action,
	    .objects = {RefOf(current.activityObject, refOf), RefOf(current.object, refOf), RefOf(current.instrument, refOf)},
	    .firstWord = idle.stepStarted ? 0U : 1U,
	    .current = gameStep,
	    .state = idle.stepStarted ? 1U : 0U,
	    .count = k_GameSteps,
	    .words = {0, k_MainStep, 0},
	    .creature = self};
	const std::array<gamesave::AgendaStep, k_GameSteps> steps {
	    gamesave::AgendaStep {
	        .action = k_MoveToPosStep,
	        .point = {agenda[0].movement.point.x, *agenda[0].movement.pointHeight, agenda[0].movement.point.y},
	        .real = agenda[0].movement.maxDistance},
	    gamesave::AgendaStep {.action = k_FishFromSeaStep}, gamesave::AgendaStep {.action = k_PickUpMadeStep},
	    gamesave::AgendaStep {.action = k_EatMadeStep}};
	plan.steps.assign(steps.begin() + gameStep, steps.end());
	return plan;
}
/// A creature's plan of eating a thing alive, as the game keeps it: the hungry clip or not and the pick-up of the thing
/// unless it already holds something to eat, then the eat of it, the main step. None for any other agenda
std::optional<gamesave::KeptCreaturePlan> EatAlivePlanOf(const components::CreatureMindState& mind,
                                                         const creature_planner::Plan& current, gamesave::Ref self,
                                                         const std::function<gamesave::Ref(uint32_t)>& refOf, std::string& why)
{
	using Kind = creature_mind::Step::Kind;
	using Order = creature_mind::ObjectOrder::Kind;
	const auto& idle = mind.idle;
	const auto& agenda = idle.agenda;
	const auto isPickUp = [](const creature_mind::Step& step) {
		return step.kind == Kind::Object && step.order.kind == Order::PickUp;
	};
	const bool eatsAlive =
	    current.action == k_EatAliveAction && !agenda.empty() && agenda.size() <= 3 && agenda.back().kind == Kind::Object &&
	    agenda.back().order.kind == Order::Eat && agenda.back().main &&
	    (agenda.size() < 2 || isPickUp(agenda[agenda.size() - 2])) &&
	    (agenda.size() < 3 || (agenda[0].kind == Kind::Action && agenda[0].animation == creature_layers::animations::k_Hungry));
	if (!eatsAlive || idle.step >= agenda.size())
	{
		return std::nullopt;
	}
	gamesave::KeptCreaturePlan plan {
	    .desire = static_cast<uint32_t>(current.desire),
	    .action = current.action,
	    .objects = {RefOf(current.activityObject, refOf), RefOf(current.object, refOf), RefOf(current.instrument, refOf)},
	    .firstWord = idle.stepStarted ? 0U : 1U,
	    .current = static_cast<uint32_t>(idle.step),
	    .state = idle.stepStarted ? 1U : 0U,
	    .count = static_cast<uint32_t>(agenda.size()),
	    .words = {0, static_cast<uint32_t>(agenda.size() - 1), 0},
	    .creature = self};
	const auto actOn = RefOf(current.object, refOf);
	for (size_t i = idle.step; i < agenda.size(); ++i)
	{
		const auto saved = ForcedStepOf(agenda[i], mind, refOf, actOn, false, why);
		if (!saved.has_value())
		{
			return std::nullopt;
		}
		plan.steps.push_back(*saved);
	}
	return plan;
}
/// A creature's plan of praying at its temple, as the game keeps it: the walk home to within its height, its point on the
/// land at the home's place, the main step, then the prayer's clip. None for any other agenda
std::optional<gamesave::KeptCreaturePlan> PrayAtTemplePlanOf(const components::CreatureMindState& mind,
                                                             const creature_planner::Plan& current, gamesave::Ref self,
                                                             const std::function<gamesave::Ref(uint32_t)>& refOf,
                                                             const std::function<float(glm::vec2)>& groundAt, std::string& why)
{
	constexpr uint32_t k_PrayAtCitadel = 319;
	using Kind = creature_mind::Step::Kind;
	const auto& idle = mind.idle;
	const auto& agenda = idle.agenda;
	const bool prays = current.action == k_PrayAtCitadel && agenda.size() == 2 && agenda[0].kind == Kind::Move &&
	                   agenda[0].movement.kind == creature_mind::Movement::Kind::ToPoint && agenda[1].kind == Kind::Action &&
	                   agenda[1].animation == creature_mind::k_PrayAnimation;
	if (!prays || idle.step >= agenda.size())
	{
		return std::nullopt;
	}
	gamesave::KeptCreaturePlan plan {
	    .desire = static_cast<uint32_t>(current.desire),
	    .action = current.action,
	    .objects = {RefOf(current.activityObject, refOf), RefOf(current.object, refOf), RefOf(current.instrument, refOf)},
	    .firstWord = idle.stepStarted ? 0U : 1U,
	    .current = static_cast<uint32_t>(idle.step),
	    .state = idle.stepStarted ? 1U : 0U,
	    .count = static_cast<uint32_t>(agenda.size()),
	    .words = {0, 0, 0},
	    .creature = self};
	const auto actOn = RefOf(current.object, refOf);
	for (size_t i = idle.step; i < agenda.size(); ++i)
	{
		auto step = agenda[i];
		if (step.kind == Kind::Move && !step.movement.pointHeight.has_value())
		{
			// the home's point on the land, as the game's walk home takes it
			step.movement.pointHeight = groundAt(step.movement.point);
		}
		const auto saved = ForcedStepOf(step, mind, refOf, actOn, false, why);
		if (!saved.has_value())
		{
			return std::nullopt;
		}
		plan.steps.push_back(*saved);
	}
	return plan;
}
/// A creature's own plan of looking over the place of a miracle, as the game keeps it: pointing first or not, the walk
/// to within five heights, the turn to the place, then the puzzled wait or the point, the last the main step; each
/// step's point the place on the land. None for any other agenda
std::optional<gamesave::KeptCreaturePlan> ExaminePlacePlanOf(const components::CreatureMindState& mind,
                                                             const creature_planner::Plan& current, gamesave::Ref self,
                                                             const std::function<gamesave::Ref(uint32_t)>& refOf,
                                                             const std::function<float(glm::vec2)>& groundAt)
{
	constexpr uint32_t k_ExaminePos = 157;
	// the point held a second when pointing first, two when pointing last
	constexpr float k_FirstPointSeconds = 1.0f;
	constexpr float k_LastPointSeconds = 2.0f;
	using Kind = creature_mind::Step::Kind;
	using Movement = creature_mind::Movement::Kind;
	const auto& idle = mind.idle;
	const auto& agenda = idle.agenda;
	const auto isTurn = [](const creature_mind::Step& step) {
		return step.kind == Kind::Move && step.movement.kind == Movement::TurnToFace;
	};
	const auto isPoint = [](const creature_mind::Step& step) {
		return step.kind == Kind::Object && step.order.kind == creature_mind::ObjectOrder::Kind::PointAt;
	};
	const bool pointedFirst = agenda.size() == 5;
	const size_t walk = pointedFirst ? 2 : 0;
	const bool examining = current.action == k_ExaminePos && (agenda.size() == 3 || pointedFirst) &&
	                       (!pointedFirst || (isTurn(agenda[0]) && isPoint(agenda[1]))) && agenda[walk].kind == Kind::Move &&
	                       agenda[walk].movement.kind == Movement::ToPoint && isTurn(agenda[walk + 1]) &&
	                       (pointedFirst ? agenda[walk + 2].kind == Kind::Wait : isPoint(agenda[walk + 2]));
	if (!examining || idle.step >= agenda.size())
	{
		return std::nullopt;
	}
	const auto place = agenda[walk].movement.point;
	const gamesave::Point at {place.x, groundAt(place), place.y};
	std::vector<gamesave::AgendaStep> steps;
	if (pointedFirst)
	{
		steps.push_back({.action = k_TurnToFacePosStep, .point = at});
		steps.push_back({.action = k_PointAtPointStep, .point = at, .real = k_FirstPointSeconds});
	}
	steps.push_back({.action = k_MoveToPosStep, .point = at, .real = agenda[walk].movement.maxDistance});
	steps.push_back({.action = k_TurnToFacePosStep, .point = at});
	if (pointedFirst)
	{
		steps.push_back({.action = k_WaitStep, .integer = TurnsOf(agenda[walk + 2].seconds)});
	}
	else
	{
		steps.push_back({.action = k_PointAtPointStep, .point = at, .real = k_LastPointSeconds});
	}
	gamesave::KeptCreaturePlan plan {
	    .desire = static_cast<uint32_t>(current.desire),
	    .action = current.action,
	    .objects = {RefOf(current.activityObject, refOf), RefOf(current.object, refOf), RefOf(current.instrument, refOf)},
	    .firstWord = idle.stepStarted ? 0U : 1U,
	    .current = static_cast<uint32_t>(idle.step),
	    .state = idle.stepStarted ? 1U : 0U,
	    .count = static_cast<uint32_t>(agenda.size()),
	    .words = {0, static_cast<uint32_t>(agenda.size() - 1), 0},
	    .creature = self};
	plan.steps.assign(steps.begin() + static_cast<std::ptrdiff_t>(idle.step), steps.end());
	return plan;
}
} // namespace

bool openblack::ecs::saved_world_write::ScriptIsRunning(const std::map<uint32_t, lhvm::VMTask>& tasks, std::string_view script)
{
	return std::ranges::any_of(tasks, [script](const auto& task) { return task.second.name == script; });
}

float openblack::ecs::saved_world_write::GlobalAsFloat(std::span<const lhvm::VMVar> globals, std::string_view name)
{
	const auto found = std::ranges::find_if(globals, [name](const lhvm::VMVar& global) { return global.name == name; });
	return found != globals.end() ? found->value.floatVal : 0.0f;
}

float openblack::ecs::saved_world_write::SavedAlignment(float alignment, bool localPlayers,
                                                        const std::map<uint32_t, lhvm::VMTask>* tasks,
                                                        std::span<const lhvm::VMVar> globals)
{
	if (!localPlayers || tasks == nullptr || !ScriptIsRunning(*tasks, k_CurseScript))
	{
		return alignment;
	}
	return GlobalAsFloat(globals, k_CurseAlignmentGlobal);
}

std::optional<gamesave::CreatureFields>
openblack::ecs::saved_world_write::CreatureFieldsOf(WriteContext& context, entt::entity creature,
                                                    const gamesave::CreatureFields* kept)
{
	const auto& registry = context.GetRegistry();
	const auto& body = registry.Get<const components::Creature>(creature);
	gamesave::CreatureFields fields = kept != nullptr ? *kept : gamesave::CreatureFields {};
	fields.version = gamesave::k_CreatureVersion;
	fields.savedInTemple = game_clock::IsInsideCitadel() ? 1 : 0;

	// its place in the game's list of creatures, which names its mind file, and its player
	const auto list = saved_slot::CreaturesInListOrder(registry);
	const auto place = std::ranges::find(list, creature);
	fields.index = place != list.end() ? static_cast<uint8_t>(place - list.begin()) : k_NoPlayer;
	fields.owner = body.owner != PlayerNames::_COUNT ? static_cast<uint8_t>(body.owner) : k_NoPlayer;

	// the creature spells: each slot's phase, its turns left, the value it found, its hold and its miracle
	const auto* spells = registry.TryGet<const components::CreatureSpells>(creature);
	const creature_spells::Spells none {};
	const auto& held = spells != nullptr ? spells->spells : none;
	for (size_t i = 0; i < gamesave::k_CreatureSpellCount; ++i)
	{
		const auto& slot = held.slots.at(i);
		auto& saved = fields.spells.at(i);
		// the slot's own spell, as the slots are made: each the spell of its place in the list (the game reads its
		// miracle's info by it as the spell starts, and finds none for anything past the sixteen)
		if (kept == nullptr)
		{
			saved.spell = static_cast<uint32_t>(i);
		}
		saved.phase = static_cast<uint32_t>(slot.phase);
		saved.turnsLeft = slot.turnsLeft;
		saved.found = slot.before;
		saved.holdTurns = slot.holdTurns;
		saved.miracle = {slot.miracle != entt::null && registry.Valid(slot.miracle) ? context.Reference(slot.miracle) : 0};
	}
	// the spells waiting, in the order they came: each spell, the seconds it was cast for and its miracle
	fields.queued.clear();
	for (const auto& waiting : held.waiting)
	{
		fields.queued.push_back(gamesave::QueuedCreatureSpell {
		    .spell = static_cast<uint32_t>(waiting.spell),
		    .seconds = waiting.seconds,
		    .miracle = {waiting.miracle != entt::null && registry.Valid(waiting.miracle) ? context.Reference(waiting.miracle)
		                                                                                 : 0}});
	}

	// the mind holds still while a freeze is on it
	const auto* mind = registry.TryGet<const components::CreatureMindState>(creature);
	fields.mindProcessing = mind != nullptr && mind->paused ? 0 : 1;

	// the sizes the size spells take it to
	const auto* limits = registry.TryGet<const components::CreatureSizeLimits>(creature);
	const creature_spells::SizeLimits defaults {};
	fields.largestSize = limits != nullptr ? limits->limits.largest : defaults.largest;
	fields.smallestSize = limits != nullptr ? limits->limits.smallest : defaults.smallest;
	fields.mayGoThroughVortex = body.mayGoThroughVortex ? 1 : 0;

	// its fizz, none while its invisible spell is off, as the save sets it
	const auto* fizz = registry.TryGet<const components::CreatureFizz>(creature);
	const creature_fizz::Fizz noFizz {};
	const auto& fizzed = fizz != nullptr ? fizz->fizz : noFizz;
	fields.fizzedForGood = fizzed.goesForGood ? 1 : 0;
	const bool zeroed = InvisibleOff(spells);
	fields.fizz = zeroed ? 0.0f : fizzed.now;
	fields.fizzTarget = zeroed ? 0.0f : fizzed.target;
	fields.fizzPerSecond = zeroed ? 0.0f : fizzed.perSecond;
	fields.freeze = spells != nullptr ? spells->freeze : 0.0f;
	// IgnoredByVillagers: only the constructor (0) and the load write it, so a creature made in play writes 0
	if (kept == nullptr)
	{
		fields.word = 0;
	}

	// the miracle it holds while it casts, then a visual nothing sets in play (only the constructor, the load and the
	// clears write it, so as made, 0, or as kept), then the beam of its last mind swap while it is up, and the beams of
	// a cast from above at its hands, the mirror hand's first, while their spot visuals are there
	const auto* casting = registry.TryGet<const components::CreatureCasting>(creature);
	const auto heldMiracle = casting != nullptr ? casting->held : entt::entity {entt::null};
	fields.spellVisuals[0] = {heldMiracle != entt::null && registry.Valid(heldMiracle) ? context.Reference(heldMiracle) : 0};
	if (kept == nullptr)
	{
		fields.spellVisuals[1] = {0};
	}
	const auto* swap = registry.TryGet<const components::CreatureSwap>(creature);
	fields.spellVisuals[2] = {swap != nullptr ? SpotVisualObject(context, swap->beam) : 0};
	for (size_t i = 0; i < fields.handParticles.size(); ++i)
	{
		fields.handParticles.at(i) = {casting != nullptr ? SpotVisualObject(context, casting->beams.at(i)) : 0};
	}

	// where the leash last sent it: the point above its target, the mark shown there while it is, the thing, and
	// whether it has a target
	const auto* leash = registry.TryGet<const components::CreatureLeash>(creature);
	fields.targetPoint = leash != nullptr ? gamesave::Point {leash->targetPoint.x, leash->targetPoint.y, leash->targetPoint.z}
	                                      : gamesave::Point {};
	fields.targetParticles = {leash != nullptr ? SpotVisualObject(context, leash->targetMarker) : 0};
	fields.targetObject = {leash != nullptr && leash->targetThing != entt::null && registry.Valid(leash->targetThing)
	                           ? context.Reference(leash->targetThing)
	                           : 0};
	fields.hasTarget = leash != nullptr && leash->hasTarget ? 1 : 0;

	// its fight: in a duel, the arena its maker names, its fight health and who fights for it; out of a fight, no
	// arena, and its fight health as it left its last fight
	const auto* fighting = registry.TryGet<const components::CreatureFighting>(creature);
	fields.arena = {0};
	// a fight called off, or left with no response, is over in the game: its plan failed, which deleted the arena, and
	// the body's last move, which openblack still plays out, is not saved
	const auto* starterFighting = fighting != nullptr && !fighting->madeArena && registry.Valid(fighting->opponent)
	                                  ? registry.TryGet<const components::CreatureFighting>(fighting->opponent)
	                                  : nullptr;
	// and one only asked to fight, not yet ordered, still carries out its own plan in the game
	const bool calledOff =
	    fighting != nullptr &&
	    (FightCalledOff(*fighting) || (starterFighting != nullptr && AskedAndNotOrdered(*fighting, *starterFighting)));
	if (fighting != nullptr && calledOff)
	{
		fields.fightHealth = fighting->fighter.health;
		fields.autoFight = AutoFightOf(fighting->fighter);
	}
	else if (fighting != nullptr)
	{
		// a winner no longer names its arena: the win's forced plan failed the fight's, which deleted it
		const auto* mindOfIt = registry.TryGet<const components::CreatureMindState>(creature);
		if (const auto arena = ArenaKeyOf(registry, creature); arena.has_value() && !WrittenByItsWin(*fighting, mindOfIt))
		{
			fields.arena = {context.Reference(*arena)};
		}
		fields.fightHealth = fighting->fighter.health;
		fields.autoFight = AutoFightOf(fighting->fighter);
	}
	else
	{
		const auto* fightHealth = registry.TryGet<const components::CreatureFightHealth>(creature);
		fields.fightHealth = fightHealth != nullptr ? fightHealth->health : components::CreatureFightHealth {}.health;
		// whether the computer fights for it: openblack keeps it only within a fight, so out of one it is the
		// constructor's 0 (a script's setting out of a fight is not kept yet)
		if (kept == nullptr)
		{
			fields.autoFight = 0;
		}
	}

	// its home: its player's temple's pen while there is one, else the home the leash keeps it at; none, as kept
	const auto* keptHome = kept != nullptr ? &kept->home : nullptr;
	if (const auto pen = player_creature::TemplePenOf(body.owner); pen.has_value())
	{
		fields.home = KeptOrSaved(*pen, keptHome);
	}
	else if (leash != nullptr && leash->home.has_value())
	{
		fields.home = KeptOrSaved(*leash->home, keptHome);
	}

	// the villagers it called to dance with it, the last called first, and the dance it made last while there is one
	fields.dancePartners.numbers.clear();
	fields.dance = {0};
	if (const auto* dance = registry.TryGet<const components::CreatureDance>(creature))
	{
		for (const auto dancer : dance->dancers)
		{
			if (dancer != entt::null && registry.Valid(dancer))
			{
				fields.dancePartners.numbers.push_back(context.Reference(dancer));
			}
		}
		if (dance->dance != entt::null && registry.Valid(dance->dance))
		{
			fields.dance = {context.Reference(dance->dance)};
		}
	}

	fields.canDie = body.canDie ? 1 : 0;
	fields.strength = body.strength;
	fields.size = body.size;
	const auto* vm = Locator::vm::has_value() ? &Locator::vm::value() : nullptr;
	fields.alignment =
	    SavedAlignment(body.alignment, body.owner == creature::LocalPlayer(), vm != nullptr ? &vm->GetTasks() : nullptr,
	                   vm != nullptr ? std::span<const lhvm::VMVar>(vm->GetVariables()) : std::span<const lhvm::VMVar> {});
	// the animation's pace: 1 less the freeze, as the freeze eases it
	fields.animationPace = 1.0f - fields.freeze;

	// its scale as a script sets it going with its size
	const auto* autoscale = registry.TryGet<const components::CreatureAutoscale>(creature);
	fields.autoScale = autoscale != nullptr && autoscale->enabled ? 1 : 0;
	fields.autoScaleShare = autoscale != nullptr ? autoscale->factor : 0.0f;

	// a fight called off is no longer one
	const auto* inFight = calledOff ? nullptr : fighting;
	// its plan follows while a script controls it, it fights, it keeps villagers it called to dance with it or it lies
	// knocked out, the Die action every faint is still on once a script has let it go
	const auto* lyingOut = registry.TryGet<const components::CreatureKnockedOut>(creature);
	if (script_held::IsControlledByScript(creature) || inFight != nullptr || !fields.dancePartners.numbers.empty() ||
	    (lyingOut != nullptr && !lyingOut->permanent))
	{
		const auto* mind = registry.TryGet<const components::CreatureMindState>(creature);
		std::string why = "it has no mind";
		const auto refOf = [&context](uint32_t thing) {
			return gamesave::Ref {context.Reference(static_cast<entt::entity>(thing))};
		};
		const auto opponent = inFight != nullptr && inFight->opponent != entt::null && registry.Valid(inFight->opponent)
		                          ? std::optional(gamesave::Ref {context.Reference(inFight->opponent)})
		                          : std::nullopt;
		// a fight with nobody to fight has no plan to write
		if (inFight != nullptr && !opponent.has_value())
		{
			context.Fail(NameOf(creature) + " keeps its plan (it fights): its plan is not written from openblack yet " +
			             "(no opponent)");
			return std::nullopt;
		}
		// knocked out, its plan is the Die action every faint is
		const auto* knockedOut = registry.TryGet<const components::CreatureKnockedOut>(creature);
		const gamesave::Ref self {context.Reference(creature)};
		const auto* opponentFighting =
		    opponent.has_value() ? registry.TryGet<const components::CreatureFighting>(inFight->opponent) : nullptr;
		if (inFight != nullptr && opponent.has_value() && opponentFighting == nullptr)
		{
			why = "its opponent is not in the fight";
		}
		// The winner of a fight finishing its last move: the win's plan already took the place of the fight's, as the
		// game forces it at the knock-out, so it is written as any forced plan
		const bool won = inFight != nullptr && WrittenByItsWin(*inFight, mind);
		const auto plan =
		    won ? ScriptHeldPlanOf(*mind, self, refOf, why)
		    : inFight != nullptr
		        ? (opponentFighting != nullptr ? FightPlanOf(mind, *inFight, *opponentFighting, self, *opponent, why)
		                                       : std::optional<gamesave::KeptCreaturePlan> {})
		    : knockedOut != nullptr && !knockedOut->permanent
		        ? KnockedOutPlanOf(*knockedOut, self,
		                           knockedOut->actedOn.has_value() ? gamesave::Ref {context.Reference(*knockedOut->actedOn)}
		                                                           : self,
		                           body.owner != PlayerNames::NEUTRAL, why)
		    : mind != nullptr && LeashWalkUnderWay(*mind, registry.TryGet<const components::CreatureLeash>(creature))
		        ? std::optional(LeashWalkPlanOf(LeashWalkOf(registry, creature, body.size), self))
		    : mind != nullptr
		        ? ScriptHeldPlanOf(FinishedLeashWalk(*mind, registry.TryGet<const components::CreatureLeash>(creature))
		                               ? WithoutPlan(*mind)
		                               : *mind,
		                           self, refOf, why)
		        : std::nullopt;
		if (!plan.has_value())
		{
			context.Fail(NameOf(creature) + " keeps its plan (a script controls it, it fights or it keeps dancers): its " +
			             "plan is not written from openblack yet (" +
			             (opponent.has_value() || inFight == nullptr ? why : "no opponent") + ")");
			return std::nullopt;
		}
		fields.keepsPlan = 1;
		fields.plan = *plan;
		// one only asked to fight already has the asker as its partner, as the request's answer made it: the
		// asker's orders to come read the arena through it
		if (fighting != nullptr && starterFighting != nullptr && AskedAndNotOrdered(*fighting, *starterFighting))
		{
			fields.plan.other = {context.Reference(fighting->opponent)};
		}
		// so any creature whose request to act together has been answered yes, the fight a script forces among them:
		// each of the two is the other's partner from that answer, which the plan's agenda keeps
		else if (const auto* link = registry.TryGet<const components::CreaturePartner>(creature);
		         fields.plan.other.number == 0 && link != nullptr && registry.Valid(link->partner))
		{
			fields.plan.other = {context.Reference(link->partner)};
		}
	}
	else
	{
		fields.keepsPlan = 0;
		fields.plan = {};
	}

	// the glows of its creed powers: each slot's scale and power, none without a glow
	const auto* glows = registry.TryGet<const components::CreatureHandGlows>(creature);
	for (size_t i = 0; i < gamesave::k_CreedPowerCount; ++i)
	{
		const auto& glow = glows != nullptr && i < glows->glows.size() ? glows->glows.at(i) : std::nullopt;
		fields.creedPowers.at(i) =
		    glow.has_value() ? gamesave::CreedPower {.scale = glow->scale, .power = glow->power} : gamesave::CreedPower {};
	}
	return fields;
}

uint32_t openblack::ecs::saved_world_write::AutoFightOf(const creature_fight::Fighter& fighter)
{
	// nobody, the player with the computer waiting to take over, or the computer
	constexpr uint32_t k_Nobody = 0;
	constexpr uint32_t k_PlayerThenComputer = 1;
	constexpr uint32_t k_Computer = 2;
	if (fighter.autoFight || fighter.control == creature_fight::Control::Computer)
	{
		return k_Computer;
	}
	return fighter.control == creature_fight::Control::Player ? k_PlayerThenComputer : k_Nobody;
}

namespace
{
// The fight's sub-actions, by the codes the save writes them with
constexpr uint32_t k_RequestPartnerStep = 0x59;
constexpr uint32_t k_DemobiliseStep = 0x4C;
constexpr uint32_t k_OrderStep = 0x4A;
constexpr uint32_t k_TurnToFaceStep = 0x06;
constexpr uint32_t k_IndividualActionStep = 0x0A;
constexpr uint32_t k_CreateArenaStep = 0x62;
constexpr uint32_t k_PointAtArenaStep = 0x81;
constexpr uint32_t k_MoveToArenaStep = 0x63;
constexpr uint32_t k_WaitForObjectStep = 0x46;
constexpr uint32_t k_FightStep = 0x1C;
constexpr uint32_t k_RespondStep = 0x48;
constexpr uint32_t k_RemobiliseStep = 0x4D;
constexpr uint32_t k_WaitForeverStep = 0x4E;
/// The fight's agenda: its twelve own steps and the six orders to the partner between them, the fight the main one
constexpr uint32_t k_FightSteps = 18;
constexpr uint32_t k_DuelStep = 14;
constexpr uint32_t k_RespondOwnStep = 16;
/// The individual actions a fighter plays before the duel: the rude gesture and the taunt
constexpr uint32_t k_RudeGestureAction = 0xDE;
constexpr uint32_t k_TauntAction = 0x46;
/// How long each holds its turn to face the other
constexpr float k_FaceHoldSeconds = 0.1f;
/// The request to the partner is the game's request of a fight
constexpr uint32_t k_FightRequest = 2;
constexpr uint32_t k_FightAction = 21;
/// Telling another creature to go away, whose agenda is the fight's one time in two
constexpr uint32_t k_TellToGoAwayAction = 256;
constexpr uint32_t k_ObeyCreature = 26;
constexpr uint32_t k_ObeyCreatureAction = 124;
constexpr uint32_t k_NoMainStep = 0xFFFFFFFF;

uint32_t IndividualActionOf(bool rude)
{
	return rude ? k_RudeGestureAction : k_TauntAction;
}

/// The fight's eighteen steps as its agenda is built: the request, the partner stood still, the orders and the
/// creature's own turns to face, taunts, the arena, the point, the walks, the wait, the fight, the responses and the
/// partner let go. Each order carries the ordered step's own arguments, the creature it is about the other's belief of
/// the one that started it
std::array<gamesave::AgendaStep, k_FightSteps> FightAgendaOf(gamesave::Ref self, gamesave::Ref opponent, bool otherRude,
                                                             bool ownRude)
{
	const auto order = [self, opponent](uint32_t ordered) {
		return gamesave::AgendaStep {.action = k_OrderStep, .object = self, .other = opponent, .orderKind = ordered};
	};
	auto orderTurn = order(k_TurnToFaceStep);
	orderTurn.real = k_FaceHoldSeconds;
	auto orderTaunt = order(k_IndividualActionStep);
	orderTaunt.object = {};
	orderTaunt.integer = IndividualActionOf(otherRude);
	auto orderWalk = order(k_MoveToArenaStep);
	orderWalk.object = {};
	const gamesave::AgendaStep ownTurn {.action = k_TurnToFaceStep, .object = opponent, .real = k_FaceHoldSeconds};
	return {
	    gamesave::AgendaStep {.action = k_RequestPartnerStep, .object = opponent, .integer = k_FightRequest},
	    gamesave::AgendaStep {.action = k_DemobiliseStep, .object = opponent},
	    orderTurn,
	    ownTurn,
	    orderTaunt,
	    gamesave::AgendaStep {.action = k_IndividualActionStep, .integer = IndividualActionOf(ownRude)},
	    gamesave::AgendaStep {.action = k_CreateArenaStep},
	    gamesave::AgendaStep {.action = k_PointAtArenaStep},
	    orderWalk,
	    gamesave::AgendaStep {.action = k_MoveToArenaStep},
	    gamesave::AgendaStep {.action = k_WaitForObjectStep, .object = opponent},
	    orderTurn,
	    ownTurn,
	    order(k_FightStep),
	    gamesave::AgendaStep {.action = k_FightStep, .object = opponent},
	    order(k_RespondStep),
	    gamesave::AgendaStep {.action = k_RespondStep, .object = opponent},
	    gamesave::AgendaStep {.action = k_RemobiliseStep, .object = opponent},
	};
}

/// The plan of the creature that started the fight at a step of its agenda, under the plan that made the agenda, a
/// fight or telling the opponent to go away. A step not started has the agenda's first word set, as the game's step
/// change leaves it
std::optional<gamesave::KeptCreaturePlan> StarterPlanOf(const components::CreatureMindState* mind, gamesave::Ref self,
                                                        gamesave::Ref opponent, uint32_t current, uint32_t state,
                                                        bool otherRude, bool ownRude, std::string& why)
{
	const auto& plan = mind != nullptr ? mind->planner.current : std::nullopt;
	if (!plan.has_value() || (plan->action != k_FightAction && plan->action != k_TellToGoAwayAction))
	{
		why = plan.has_value() ? fmt::format("a fight its mind's plan is not of (desire {}, action {}{})",
		                                     static_cast<uint32_t>(plan->desire), plan->action, plan->forced ? ", forced" : "")
		                       : "a fight its mind's plan is not of (no plan)";
		return std::nullopt;
	}
	const auto agenda = FightAgendaOf(self, opponent, otherRude, ownRude);
	return gamesave::KeptCreaturePlan {.desire = static_cast<uint32_t>(plan->desire),
	                                   .action = plan->action,
	                                   .objects = {gamesave::Ref {}, opponent, gamesave::Ref {}},
	                                   .firstWord = state == 0 ? 1u : 0u,
	                                   .current = current,
	                                   .state = state,
	                                   .count = k_FightSteps,
	                                   .words = {0, k_DuelStep, 0},
	                                   .steps = {agenda.begin() + current, agenda.end()},
	                                   .creature = self,
	                                   .other = opponent};
}

/// The plan of the other creature, obeying the one that started the fight: the step its last order gave it, then a wait
/// for ever for its next order; past the ordered step, at the wait. `starter` names the one that started it
gamesave::KeptCreaturePlan OpponentPlanOf(gamesave::Ref self, gamesave::Ref starter, const FightPlace& place, bool rude)
{
	gamesave::KeptCreaturePlan kept {.desire = k_ObeyCreature,
	                                 .action = k_ObeyCreatureAction,
	                                 .objects = {starter, starter, gamesave::Ref {}},
	                                 .firstWord = place.state == 0 ? 1u : 0u,
	                                 .current = place.ordered.has_value() ? 0u : 1u,
	                                 .state = place.state,
	                                 .count = 2,
	                                 .words = {0, k_NoMainStep, 0},
	                                 .steps = {},
	                                 .creature = self,
	                                 .other = starter};
	if (place.ordered.has_value())
	{
		gamesave::AgendaStep ordered {.action = *place.ordered};
		switch (*place.ordered)
		{
		case k_TurnToFaceStep:
			ordered.object = starter;
			ordered.real = k_FaceHoldSeconds;
			break;
		case k_IndividualActionStep:
			ordered.integer = IndividualActionOf(rude);
			break;
		case k_FightStep:
		case k_RespondStep:
			ordered.object = starter;
			break;
		default:
			break;
		}
		kept.steps.push_back(ordered);
	}
	kept.steps.push_back({.action = k_WaitForeverStep, .object = starter});
	return kept;
}
} // namespace

std::optional<gamesave::KeptCreaturePlan>
openblack::ecs::saved_world_write::DuelPlanOf(const components::CreatureMindState* mind, bool madeTheArena, gamesave::Ref self,
                                              gamesave::Ref opponent, std::string& why)
{
	// the fight under way, past its start: the creature that started it at its main step, the fight with the opponent,
	// then the order of the response after it, its own response and the opponent let go; the opponent as its order to
	// fight left it, the fight, then waiting for ever for its next order
	constexpr uint32_t k_UnderWay = 1;
	if (madeTheArena)
	{
		return StarterPlanOf(mind, self, opponent, k_DuelStep, k_UnderWay, false, false, why);
	}
	return OpponentPlanOf(self, opponent, FightPlace {.current = 0, .state = k_UnderWay, .ordered = k_FightStep}, false);
}

std::optional<openblack::ecs::saved_world_write::FightPlace>
openblack::ecs::saved_world_write::FightPlaceOf(const components::CreatureFighting& self,
                                                const components::CreatureFighting& other, std::string& why)
{
	using Stage = components::CreatureFighting::Stage;
	using Phase = creature_turn_to_face::Turn::Phase;
	constexpr uint32_t k_NotStarted = 0;
	constexpr uint32_t k_UnderWay = 1;
	const auto startedOrNot = [](bool started) { return started ? k_UnderWay : k_NotStarted; };
	// After the duel: still finishing its last move, it is in the fight's step; its response shown, in the response.
	// A fight called off, or left with no response, is not written yet
	const bool finishing = self.fighter.state != creature_fight::State::Idle && !self.fighter.stopping;
	if (self.stage == Stage::Celebrate)
	{
		why = "it won its fight and its mind holds no plan its win forced";
		return std::nullopt;
	}
	if (self.stage == Stage::Respond && !finishing && !self.responded)
	{
		why = "its fight was called off or left with no response";
		return std::nullopt;
	}
	if (self.madeArena)
	{
		// the creature that started the fight, at its step of the eighteen: each turn of the face-off is one of its
		// first steps, and each stage one or two more
		const auto turns = self.faceOffTurns;
		const bool turned = self.faceTurn.phase == Phase::Done;
		switch (self.stage)
		{
		case Stage::FaceOff:
			if (turns < creature_fight::k_FaceOffOwnTurn)
			{
				return FightPlace {.current = turns, .state = k_NotStarted};
			}
			return turned ? FightPlace {.current = 4, .state = k_NotStarted} : FightPlace {.current = 3, .state = k_UnderWay};
		case Stage::Taunt:
			return FightPlace {.current = 5, .state = startedOrNot(self.played)};
		case Stage::Point:
			return FightPlace {.current = 7, .state = startedOrNot(self.played)};
		case Stage::Approach:
			return FightPlace {.current = 9, .state = startedOrNot(self.played)};
		case Stage::Ready:
			return FightPlace {.current = 10, .state = startedOrNot(self.played)};
		case Stage::Square:
			if (self.played)
			{
				return FightPlace {.current = k_DuelStep, .state = k_NotStarted};
			}
			if (turns == 0)
			{
				return FightPlace {.current = 11, .state = k_NotStarted};
			}
			if (turned)
			{
				return FightPlace {.current = 13, .state = k_NotStarted};
			}
			return FightPlace {.current = 12, .state = startedOrNot(turns >= creature_fight::k_SquareOwnTurn)};
		case Stage::Duel:
			return FightPlace {.current = k_DuelStep, .state = k_UnderWay};
		case Stage::Respond:
			return finishing ? FightPlace {.current = k_DuelStep, .state = k_UnderWay}
			                 : FightPlace {.current = k_RespondOwnStep, .state = k_UnderWay};
		case Stage::Celebrate:
			break;
		}
		return std::nullopt;
	}
	// The other creature: before the first creature's order to turn, it still carries out its own plan in the game,
	// which openblack stopped as the fight started
	if (other.stage == Stage::FaceOff && other.faceOffTurns < creature_fight::k_FaceOffOrderTurn)
	{
		why = "it is asked to fight and not yet ordered: its own plan then is not kept";
		return std::nullopt;
	}
	const auto turning = [&self, &startedOrNot]() -> FightPlace {
		if (self.faceTurn.phase == Phase::Done)
		{
			return FightPlace {.current = 1, .state = k_UnderWay};
		}
		return FightPlace {
		    .current = 0, .state = startedOrNot(self.faceTurn.phase != Phase::Start), .ordered = k_TurnToFaceStep};
	};
	switch (self.stage)
	{
	case Stage::FaceOff:
		return turning();
	case Stage::Taunt:
		return FightPlace {.current = 0, .state = startedOrNot(self.played), .ordered = k_IndividualActionStep};
	case Stage::Ready:
		return FightPlace {.current = 1, .state = k_UnderWay};
	case Stage::Approach:
		return FightPlace {.current = 0, .state = startedOrNot(self.played), .ordered = k_MoveToArenaStep};
	case Stage::Square:
		if (self.played)
		{
			return FightPlace {.current = 0, .state = k_NotStarted, .ordered = k_FightStep};
		}
		return turning();
	case Stage::Duel:
		return FightPlace {.current = 0, .state = k_UnderWay, .ordered = k_FightStep};
	case Stage::Respond:
		return FightPlace {.current = 0, .state = k_UnderWay, .ordered = finishing ? k_FightStep : k_RespondStep};
	case Stage::Point:
	case Stage::Celebrate:
		break;
	}
	why = "it is at a step of the fight the other creature has none of";
	return std::nullopt;
}

std::optional<gamesave::KeptCreaturePlan> openblack::ecs::saved_world_write::FightPlanOf(
    const components::CreatureMindState* mind, const components::CreatureFighting& self,
    const components::CreatureFighting& other, gamesave::Ref selfRef, gamesave::Ref opponent, std::string& why)
{
	const auto place = FightPlaceOf(self, other, why);
	if (!place.has_value())
	{
		return std::nullopt;
	}
	if (self.madeArena)
	{
		return StarterPlanOf(mind, selfRef, opponent, place->current, place->state, other.rude, self.rude, why);
	}
	return OpponentPlanOf(selfRef, opponent, *place, self.rude);
}

std::optional<std::vector<gamesave::AgendaStep>>
openblack::ecs::saved_world_write::DanceStepsOf(std::span<const creature_mind::Step> agenda, size_t from,
                                                const std::function<float(glm::vec2)>& groundAt,
                                                const std::function<gamesave::Ref(uint32_t)>& refOf)
{
	using Kind = creature_mind::Step::Kind;
	using Order = creature_mind::DanceOrder::Kind;
	constexpr size_t k_DanceSteps = 14;
	// the dance's own steps from its fifth, none at the walk and the point
	constexpr std::array<std::optional<Order>, 10> k_Orders {
	    Order::Set,          Order::Summon,         Order::StopLooking, std::nullopt,       std::nullopt,
	    Order::SendToPlaces, Order::WaitUntilStill, Order::Start,       Order::TellToDance, Order::Dance};
	// the dance's sub-actions in its agenda's order
	constexpr std::array<uint32_t, k_DanceSteps> k_Codes {0x1D, 0x3D, 0x06, 0x0A, 0x7E, 0x0C, 0x30,
	                                                      0x08, 0x50, 0x83, 0x19, 0x2C, 0x2E, 0x17};
	if (agenda.size() != k_DanceSteps || from >= agenda.size() || agenda[0].kind != Kind::StopMoving ||
	    agenda[3].kind != Kind::Action || agenda[8].kind != Kind::Object)
	{
		return std::nullopt;
	}
	for (size_t i = 4; i < k_DanceSteps; ++i)
	{
		const auto order = k_Orders.at(i - 4);
		if (order.has_value() && (agenda[i].kind != Kind::Dance || agenda[i].dance.kind != *order))
		{
			return std::nullopt;
		}
	}
	const auto villagerRef = [&refOf](const std::optional<uint32_t>& villager) {
		return villager.has_value() ? refOf(*villager) : gamesave::Ref {};
	};
	const auto pointAt = [&groundAt](glm::vec2 at) { return gamesave::Point {at.x, groundAt(at), at.y}; };
	std::vector<gamesave::AgendaStep> steps;
	for (size_t i = from; i < k_DanceSteps; ++i)
	{
		const auto& step = agenda[i];
		gamesave::AgendaStep saved {.action = k_Codes.at(i)};
		switch (i)
		{
		case 1:
		case 2:
			saved.object = villagerRef(step.movement.object);
			saved.real = i == 1 ? step.movement.maxDistance : step.seconds;
			break;
		case 3:
			saved.integer = static_cast<uint32_t>(step.animation);
			break;
		case 4:
			saved.point = pointAt(step.dance.point);
			saved.integer = step.dance.type;
			break;
		case 5:
			saved.object = villagerRef(step.dance.villager);
			saved.integer = step.dance.count;
			break;
		case 7:
			saved.point = pointAt(step.movement.point);
			break;
		case 8:
			saved.point = pointAt(step.order.point);
			saved.real = step.order.seconds.value_or(0.0f);
			break;
		case 13:
			saved.integer = step.dance.count;
			break;
		default:
			break;
		}
		steps.push_back(saved);
	}
	return steps;
}

std::optional<gamesave::KeptCreaturePlan>
openblack::ecs::saved_world_write::KnockedOutPlanOf(const components::CreatureKnockedOut& knockedOut, gamesave::Ref self,
                                                    gamesave::Ref actedOn, bool hasPlayer, std::string& why)
{
	using Stage = components::CreatureKnockedOut::Stage;
	if (!knockedOut.lieTurns.has_value() || !knockedOut.rests.has_value())
	{
		why = "a knock-out with no Die action's steps laid";
		return std::nullopt;
	}
	// Getting up with no rest, the game's Die action is over: its last step, the wait for the spells, is done, and the
	// plan it leaves is a finished one's, cleared, its desire the one for none
	if (knockedOut.stage == Stage::GettingUp && !*knockedOut.rests)
	{
		constexpr uint32_t k_NoMainStep = 0xFFFFFFFF;
		return gamesave::KeptCreaturePlan {
		    .desire = k_NoDesire, .firstWord = 1, .words = {0, k_NoMainStep, 0}, .creature = self};
	}
	// the Die action's agenda: the main faint, the lie's wait, the carry home for a player's creature, three seconds'
	// wait, the wait for the spells and the rest it decided on
	std::vector<gamesave::AgendaStep> agenda;
	agenda.push_back({.action = k_FaintStep, .integer = k_DieFaintClip});
	agenda.push_back({.action = k_WaitStep, .integer = static_cast<uint32_t>(*knockedOut.lieTurns)});
	if (hasPlayer)
	{
		agenda.push_back({.action = k_TransportHomeStep});
	}
	agenda.push_back({.action = k_WaitStep, .integer = TurnsOf(k_DieHomeWaitSeconds)});
	agenda.push_back({.action = k_WaitForSpellsStep});
	if (*knockedOut.rests)
	{
		agenda.push_back({.action = k_RestStep});
	}
	// one stage a turn: the faint's start the turn it faints, its second once it is seen lying; the wait's turns count
	// down from the next, and the turn they are out the carry home is next, not yet started
	const uint32_t carry = 2;
	const uint32_t homeWait = hasPlayer ? 3 : 2;
	const uint32_t rest = homeWait + 2;
	uint32_t current = 0;
	uint32_t stage = knockedOut.seenLying ? 2 : 1;
	bool started = true;
	switch (knockedOut.stage)
	{
	case Stage::Lying:
		if (knockedOut.lieCounting)
		{
			current = 1;
			stage = 1;
			if (*knockedOut.lieTurns <= 0)
			{
				current = 2;
				stage = 0;
				started = false;
			}
		}
		break;
	case Stage::FadingOut:
	case Stage::FadingIn:
		// the carry home: fading out at its running stage, faded in at home at its last, each counting the creature's
		// turns to its next stage (written with the creature)
		if (!hasPlayer)
		{
			why = "a knock-out carried home with no player, which the Die action has no carry for";
			return std::nullopt;
		}
		current = carry;
		stage = knockedOut.stage == Stage::FadingOut ? 1 : 2;
		break;
	case Stage::Waiting:
	{
		// the three seconds' wait at its running stage, its turns left; once it is over, the wait for the spells
		const auto turnsLeft = knockedOut.homeWaitTurns.value_or(static_cast<int32_t>(TurnsOf(k_DieHomeWaitSeconds)));
		current = knockedOut.homeWaited ? homeWait + 1 : homeWait;
		stage = 1;
		if (!knockedOut.homeWaited)
		{
			agenda[homeWait].integer = static_cast<uint32_t>(turnsLeft);
		}
		break;
	}
	case Stage::Resting:
	case Stage::GettingUp:
		// the rest: lying down in the sleep pose, tried each turn until it starts; healing in it; then its end, getting up
		if (!*knockedOut.rests)
		{
			why = "a knock-out resting with no rest decided";
			return std::nullopt;
		}
		current = rest;
		stage = knockedOut.stage == Stage::GettingUp ? 2 : knockedOut.restPosed ? 1 : 0;
		started = stage != 0 || knockedOut.restTurns != 0;
		break;
	}
	gamesave::KeptCreaturePlan plan {.desire = static_cast<uint32_t>(creature_desires::Desire::ObeyPlayer),
	                                 .action = k_DieAction,
	                                 .objects = {gamesave::Ref {}, actedOn, gamesave::Ref {}},
	                                 .firstWord = started ? 0U : 1U,
	                                 .current = current,
	                                 .state = stage,
	                                 .count = static_cast<uint32_t>(agenda.size()),
	                                 .words = {0, 0, 0},
	                                 .creature = self};
	plan.steps.assign(agenda.begin() + current, agenda.end());
	return plan;
}

bool openblack::ecs::saved_world_write::AskedAndNotOrdered(const components::CreatureFighting& self,
                                                           const components::CreatureFighting& starter)
{
	return !self.madeArena && !self.ordered && starter.madeArena &&
	       starter.stage == components::CreatureFighting::Stage::FaceOff &&
	       starter.faceOffTurns < creature_fight::k_FaceOffOrderTurn;
}

bool openblack::ecs::saved_world_write::FightCalledOff(const components::CreatureFighting& fighting)
{
	// called off or left with no response: past the duel, not finishing a move it plays to its end, and no response
	// shown or to come
	const bool finishing = fighting.fighter.state != creature_fight::State::Idle && !fighting.fighter.stopping;
	return fighting.stage == components::CreatureFighting::Stage::Respond && !finishing && !fighting.responded &&
	       fighting.played;
}

bool openblack::ecs::saved_world_write::FinishedLeashWalk(const components::CreatureMindState& mind,
                                                          const components::CreatureLeash* leash)
{
	const auto& current = mind.planner.current;
	const bool walkPlan = current.has_value() && current->desire == creature_desires::Desire::ObeyPlayer &&
	                      current->action == creature_leash::k_WalkToPointAction;
	const bool nothingLeft = mind.idle.step >= mind.idle.agenda.size();
	const bool walkOver = leash == nullptr || (!leash->returning && !leash->waitAfterWalk.has_value() &&
	                                           leash->putDownAfterWalk == components::CreatureLeash::PutDownAfterWalk::None);
	return walkPlan && nothingLeft && walkOver;
}

bool openblack::ecs::saved_world_write::LeashWalkUnderWay(const components::CreatureMindState& mind,
                                                          const components::CreatureLeash* leash)
{
	const auto& current = mind.planner.current;
	return current.has_value() && current->desire == creature_desires::Desire::ObeyPlayer &&
	       current->action == creature_leash::k_WalkToPointAction && mind.idle.step >= mind.idle.agenda.size() &&
	       leash != nullptr &&
	       ((leash->returning && !leash->throwAt.has_value() &&
	         leash->putDownAfterWalk == components::CreatureLeash::PutDownAfterWalk::None) ||
	        leash->putDownAfterWalk == components::CreatureLeash::PutDownAfterWalk::Due);
}

gamesave::KeptCreaturePlan openblack::ecs::saved_world_write::LeashWalkPlanOf(const LeashWalk& walk, gamesave::Ref self)
{
	constexpr uint32_t k_NoMainStep = 0xFFFFFFFF;
	// carrying a thing to put down or throw: the walk, then the put-down or the main throw, as the game's agenda
	if (walk.putDown || walk.throwAt.has_value())
	{
		constexpr uint32_t k_DiscardClip = 0x61;
		constexpr uint32_t k_ThrowIsMain = 1;
		const bool throws = walk.throwAt.has_value();
		gamesave::KeptCreaturePlan carry {.desire = static_cast<uint32_t>(creature_desires::Desire::ObeyPlayer),
		                                  .action = creature_leash::k_WalkToPointAction,
		                                  .objects = {gamesave::Ref {}, self, gamesave::Ref {}},
		                                  .firstWord = 0,
		                                  .current = walk.moving ? 0U : 1U,
		                                  .state = 1,
		                                  .count = 2,
		                                  .words = {0, throws ? k_ThrowIsMain : k_NoMainStep, 0},
		                                  .creature = self};
		if (throws)
		{
			const auto at = *walk.throwAt;
			if (walk.moving)
			{
				carry.steps.push_back({.action = k_MoveToThrowPosStep, .point = {at.x, at.y, at.z}, .real = walk.throwReach});
			}
			carry.steps.push_back({.action = k_ThrowAtPosStep, .point = {at.x, at.y, at.z}});
			return carry;
		}
		if (walk.moving)
		{
			carry.steps.push_back(
			    {.action = k_MoveToPosStep, .point = {walk.point.x, walk.point.y, walk.point.z}, .real = walk.arrival});
		}
		carry.steps.push_back({.action = k_DiscardStep, .integer = k_DiscardClip});
		return carry;
	}
	const bool walking = walk.moving || !walk.waitLeft.has_value();
	gamesave::KeptCreaturePlan plan {.desire = static_cast<uint32_t>(creature_desires::Desire::ObeyPlayer),
	                                 .action = creature_leash::k_WalkToPointAction,
	                                 .objects = {gamesave::Ref {}, self, gamesave::Ref {}},
	                                 .firstWord = 0,
	                                 .current = walking ? 0U : 1U,
	                                 .state = 1,
	                                 .count = walk.waitLeft.has_value() ? 2U : 1U,
	                                 .words = {0, k_NoMainStep, 0},
	                                 .creature = self};
	if (walking)
	{
		plan.steps.push_back(
		    {.action = k_MoveToPosStep, .point = {walk.point.x, walk.point.y, walk.point.z}, .real = walk.arrival});
	}
	if (walk.waitLeft.has_value())
	{
		plan.steps.push_back({.action = k_WaitStep, .integer = static_cast<uint32_t>(*walk.waitLeft)});
	}
	return plan;
}

openblack::ecs::saved_world_write::LeashWalk openblack::ecs::saved_world_write::LeashWalkOf(const Registry& registry,
                                                                                            entt::entity creature, float size)
{
	const auto& leash = registry.Get<const components::CreatureLeash>(creature);
	const auto* locomotion = registry.TryGet<const components::CreatureLocomotion>(creature);
	// where it walks to: the place it set off to, on the land there
	const auto to = locomotion != nullptr ? map_coords::ToWorld(locomotion->lastDestination) : leash.returningTo;
	const float ground =
	    Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetHeightAt(glm::vec2(to.x, to.z)) : 0.0f;
	const float height = creature_mode::CreatureHeight(size);
	// sent to a point, within its height of it, at most 8; walked back, within its height or the radius
	const bool sent = leash.control == components::CreatureLeash::Control::Sent;
	return {.point = glm::vec3(to.x, ground, to.z),
	        .arrival = sent ? creature_leash::PointOrderArrival(height)
	                        : creature_leash::WalkBackArrival(height, leash.confinementRadius),
	        .moving =
	            Locator::creatureLocomotionSystem::has_value() && Locator::creatureLocomotionSystem::value().IsMoving(creature),
	        .waitLeft = leash.waitAfterWalk,
	        .putDown = leash.putDownAfterWalk == components::CreatureLeash::PutDownAfterWalk::Due,
	        .throwAt = leash.throwAt,
	        // the game's reach for a throw the leash sends it to make: eight times its height
	        .throwReach = height * creature_leash::k_ThrowFromHeights};
}

components::CreatureMindState openblack::ecs::saved_world_write::WithoutPlan(components::CreatureMindState mind)
{
	mind.planner.current.reset();
	return mind;
}

bool openblack::ecs::saved_world_write::WrittenByItsWin(const components::CreatureFighting& fighting,
                                                        const components::CreatureMindState* mind)
{
	return fighting.stage == components::CreatureFighting::Stage::Celebrate && mind != nullptr &&
	       mind->planner.current.has_value() && mind->planner.current->forced &&
	       mind->planner.current->desire == creature_desires::Desire::ObeyPlayer;
}

std::optional<gamesave::KeptCreaturePlan>
openblack::ecs::saved_world_write::ScriptHeldPlanOf(const components::CreatureMindState& mind, gamesave::Ref self,
                                                    const std::function<gamesave::Ref(uint32_t)>& refOf, std::string& why)
{
	// the agenda as the game clears it: a step still to start, no step, no main step
	constexpr uint32_t k_NoMainStep = 0xFFFFFFFF;
	gamesave::KeptCreaturePlan plan {.firstWord = 1, .words = {0, k_NoMainStep, 0}, .creature = self};
	const auto& idle = mind.idle;
	const auto left = idle.step < idle.agenda.size() ? idle.agenda.size() - idle.step : 0;
	// no plan and nothing left to do: the plan a finished one leaves, its desire the one for none
	if (!mind.planner.current.has_value() && left == 0)
	{
		plan.desire = k_NoDesire;
		return plan;
	}
	const auto& current = mind.planner.current;
	if (current.has_value() && current->desire == creature_desires::Desire::ObeyPlayer && current->forced &&
	    current->action != creature_planner::k_FollowPlayerAction)
	{
		return ForcedPlanOf(mind, *current, self, refOf, why);
	}
	const auto groundAt = [](glm::vec2 at) {
		return Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetHeightAt(at) : 0.0f;
	};
	// its own plan of sleeping on the spot, done as the game's plain sleep at home
	if (current.has_value() && !current->forced && left != 0)
	{
		if (auto own = OwnSleepPlanOf(mind, *current, self, refOf, groundAt, why); own.has_value())
		{
			return own;
		}
	}
	// its own plan of fishing and eating the catch
	if (current.has_value() && !current->forced && left != 0)
	{
		if (auto own = FishAndEatPlanOf(mind, *current, self, refOf); own.has_value())
		{
			return own;
		}
	}
	// its plan of praying at its temple
	if (current.has_value() && left != 0)
	{
		if (auto pray = PrayAtTemplePlanOf(mind, *current, self, refOf, groundAt, why); pray.has_value())
		{
			return pray;
		}
	}
	// its plan of eating a thing alive, its own or the one learning to eat what it holds forces on it
	if (current.has_value() && left != 0)
	{
		if (auto eat = EatAlivePlanOf(mind, *current, self, refOf, why); eat.has_value())
		{
			return eat;
		}
	}
	// its plan of looking over a miracle's place, its own or the one a nice miracle forces on it
	if (current.has_value() && left != 0)
	{
		if (auto own = ExaminePlacePlanOf(mind, *current, self, refOf, groundAt); own.has_value())
		{
			return own;
		}
	}
	// a dance with villagers it carries out, its own plan's: the dance's agenda, the last of its main steps the point at
	// the place
	if (current.has_value() && left != 0)
	{
		if (auto steps = DanceStepsOf(idle.agenda, idle.step, groundAt, refOf); steps.has_value())
		{
			constexpr uint32_t k_LastMainDanceStep = 8;
			plan.desire = static_cast<uint32_t>(current->desire);
			plan.action = current->action;
			plan.objects = {RefOf(current->activityObject, refOf), RefOf(current->object, refOf),
			                RefOf(current->instrument, refOf)};
			plan.count = static_cast<uint32_t>(idle.agenda.size());
			plan.current = static_cast<uint32_t>(idle.step);
			plan.state = idle.stepStarted ? 1 : 0;
			plan.firstWord = idle.stepStarted ? 0 : 1;
			plan.words = {0, k_LastMainDanceStep, 0};
			plan.steps = std::move(*steps);
			return plan;
		}
	}
	// a script's play ends waiting until the body is free; a script's move is its walks to the point
	const auto isMoveLeg = [](const creature_mind::Step& step) {
		return step.kind == creature_mind::Step::Kind::Move && step.movement.kind == creature_mind::Movement::Kind::ToPoint &&
		       step.movement.pointHeight.has_value();
	};
	const bool play = left != 0 && idle.agenda.back().kind == creature_mind::Step::Kind::WaitUntilFree;
	const bool move = left != 0 && std::ranges::all_of(idle.agenda, isMoveLeg);
	// a script's focus turns it to face its point, or the thing it focuses on, in one step
	const bool focus = left == 1 && (idle.agenda[idle.step].kind == creature_mind::Step::Kind::TurnToFacePoint ||
	                                 (idle.agenda[idle.step].kind == creature_mind::Step::Kind::Move &&
	                                  idle.agenda[idle.step].movement.kind == creature_mind::Movement::Kind::TurnToFaceObject));
	if (!current.has_value() || current->desire != creature_desires::Desire::ObeyPlayer ||
	    current->action != creature_planner::k_FollowPlayerAction || idle.activity != creature_mind::Activity::Told ||
	    (!play && !move && !focus))
	{
		// the kinds of the steps left, and of their movements, so that the refusal says what the script had it do
		std::string kinds;
		for (size_t i = idle.step; i < idle.agenda.size(); ++i)
		{
			kinds += fmt::format("{}{}/{}", kinds.empty() ? "" : " ", static_cast<int>(idle.agenda[i].kind),
			                     static_cast<int>(idle.agenda[i].movement.kind));
		}
		// a plan of its own of a row openblack builds as the game does, taken up while the script holds it: written as
		// any agenda, with its own desire
		if (current.has_value() && std::ranges::contains(k_ForcedRows, current->action, &ForcedRow::action))
		{
			std::string own;
			if (auto written = ForcedPlanOf(mind, *current, self, refOf, own, current->desire); written.has_value())
			{
				return written;
			}
			why = own;
			return std::nullopt;
		}
		why = current.has_value() ? fmt::format("not a script's play (desire {}, action {}, activity {}, {} steps left: {})",
		                                        static_cast<uint32_t>(current->desire), current->action,
		                                        static_cast<int>(idle.activity), left, kinds)
		                          : fmt::format("not a script's play (no plan, {} steps left: {})", left, kinds);
		return std::nullopt;
	}
	// its plan of obeying its player, about itself
	plan.desire = static_cast<uint32_t>(creature_desires::Desire::ObeyPlayer);
	plan.action = creature_planner::k_FollowPlayerAction;
	plan.objects = {gamesave::Ref {}, self, gamesave::Ref {}};
	plan.count = static_cast<uint32_t>(idle.agenda.size());
	plan.current = static_cast<uint32_t>(idle.step);
	// a step under way is past its start
	plan.state = idle.stepStarted ? 1 : 0;
	plan.firstWord = idle.stepStarted ? 0 : 1;
	for (size_t i = idle.step; i < idle.agenda.size(); ++i)
	{
		const auto& step = idle.agenda[i];
		switch (step.kind)
		{
		case creature_mind::Step::Kind::Action:
			plan.steps.push_back({.action = k_PlayIndividualStep, .integer = static_cast<uint32_t>(step.animation)});
			break;
		case creature_mind::Step::Kind::Static:
			plan.steps.push_back({.action = k_PlayStaticStep,
			                      .integer = static_cast<uint32_t>(step.animation),
			                      .real = creature_script_play::k_StaticActionSeconds});
			break;
		case creature_mind::Step::Kind::WaitUntilFree:
			plan.steps.push_back({.action = k_WaitUntilFreeStep});
			break;
		case creature_mind::Step::Kind::TurnToFacePoint:
			// the turn a script's focus on a point makes, to the point it focuses on (its height as the script gave it)
			plan.steps.push_back({.action = k_TurnToFacePosStep,
			                      .point = mind.scriptFocus.has_value()
			                                   ? gamesave::Point {mind.scriptFocus->x, mind.scriptFocus->y, mind.scriptFocus->z}
			                                   : gamesave::Point {step.movement.point.x, 0.0f, step.movement.point.y}});
			break;
		case creature_mind::Step::Kind::Move:
			if (step.movement.kind == creature_mind::Movement::Kind::TurnToFaceObject)
			{
				// the turn a script's focus on a thing makes, held its seconds
				plan.steps.push_back(
				    {.action = k_TurnToFaceObjectStep, .object = RefOf(step.movement.object, refOf), .real = step.seconds});
				break;
			}
			// a leg of the script's move: a walk to within its distance of the point
			plan.steps.push_back(
			    {.action = k_MoveToPosStep,
			     .point = {step.movement.point.x, step.movement.pointHeight.value_or(0.0f), step.movement.point.y},
			     .real = step.movement.maxDistance});
			break;
		default:
			why = "a step of its play is not one the script's play makes";
			return std::nullopt;
		}
	}
	return plan;
}

namespace
{
/// The creature record its load kept on it, if any
std::optional<gamesave::CreatureRecord> KeptCreatureOf(const WriteContext& context, entt::entity creature)
{
	if (auto kept = context.KeptRecordOf(creature, gamesave::CreatureRecord::k_Type); kept.has_value())
	{
		if (auto* record = std::get_if<gamesave::CreatureRecord>(&*kept); record != nullptr)
		{
			return std::move(*record);
		}
	}
	return std::nullopt;
}

/// The species' row of the game's creature table, none without the game's tables
const GCreatureInfo* SpeciesRowOf(CreatureType species)
{
	if (!Locator::infoConstants::has_value())
	{
		return nullptr;
	}
	const auto& rows = Locator::infoConstants::value().creature;
	const auto row = creature::InfoRow(species);
	return row < rows.size() ? &rows.at(row) : nullptr;
}

/// A creature: the parts every object writes, a living thing's, then its own values
std::optional<gamesave::SavedRecord> WriteCreature(WriteContext& context, entt::entity entity)
{
	const auto& registry = context.GetRegistry();
	const auto& body = registry.Get<const components::Creature>(entity);
	const auto* row = SpeciesRowOf(body.species);
	if (row == nullptr)
	{
		context.Fail(NameOf(entity) + " has no row of its species in the game's creature table");
		return std::nullopt;
	}
	const auto kept = KeptCreatureOf(context, entity);
	gamesave::CreatureRecord record = kept.value_or(gamesave::CreatureRecord {});

	// its thing's flags: as kept, none on a creature made in play (openblack does not hold a script's taking it yet)

	// its place, in the physics too: its object's part then writes its body there, as any object the physics moves
	record.position = PositionPartOf(context, entity, kept.has_value() ? &kept->position : nullptr);
	// its object's place is where it stood as its turn began, as every living thing copies it then; one that has had
	// no turn yet stands where it was made
	gamesave::MapCoords target = kept.has_value() ? kept->object.coords : record.position.position;
	if (const auto* drawn = registry.TryGet<const components::DrawPosition>(entity); drawn != nullptr && drawn->started)
	{
		const auto keptAt =
		    kept.has_value() ? map_coords::ToWorld({.x = kept->object.coords.x, .z = kept->object.coords.z, .altitude = 0.0f})
		                     : glm::vec3(0.0f);
		if (!kept.has_value() || keptAt.x != drawn->turnStart.x || keptAt.z != drawn->turnStart.z)
		{
			target.x = map_coords::ToFixed(drawn->turnStart.x);
			target.z = map_coords::ToFixed(drawn->turnStart.z);
		}
	}
	const auto info = k_FirstCreatureRow - static_cast<uint32_t>(creature::InfoRow(body.species));
	record.object = ObjectPartOf(context, entity, kept.has_value() ? &kept->object : nullptr, target, info);
	// its object's scale is the size its body had as it was made (the species' start size, kept within the body's
	// limits), and its object's angle is the one a script last set (0 as made): the creature's size and its body's
	// turns are not its object's
	record.object.scale = kept.has_value() ? kept->object.scale : creature_morph::ClampScale(row->startScale);
	record.object.heading = body.scriptYAngle;

	// the moving thing's, the walk's and the living thing's parts, else as its constructor leaves them
	LivingParts keptParts;
	if (kept.has_value())
	{
		keptParts = {.mobile = kept->mobile, .move = kept->move, .living = kept->living};
	}
	auto parts = LivingPartsOf(context, entity, kept.has_value() ? &keptParts : nullptr, LivingConstructorParts(*row));
	if (!parts.has_value())
	{
		return std::nullopt;
	}
	record.mobile = parts->mobile;
	record.move = std::move(parts->move);
	record.living = std::move(parts->living);
	// the flock it is kept in, none once that flock has gone: a deleted flock takes itself off each of its members
	record.living.flock.number = context.UnlessGone(record.living.flock.number);

	auto fields = CreatureFieldsOf(context, entity, kept.has_value() ? &kept->creature : nullptr);
	if (!fields.has_value())
	{
		return std::nullopt;
	}
	record.creature = std::move(*fields);
	return record;
}
} // namespace

void openblack::ecs::saved_world_write::RegisterCreatureWriters(ClassWriters& writers)
{
	writers.Register(
	    gamesave::CreatureRecord::k_Type,
	    [](const Registry& registry, entt::entity entity) { return registry.AllOf<components::Creature>(entity); },
	    MarkedWhenUnavailable(WriteCreature));
}

void openblack::ecs::saved_world_write::ZeroFizzForSave(Registry& registry, entt::entity creature)
{
	auto* fizz = registry.TryGet<components::CreatureFizz>(creature);
	if (fizz != nullptr && InvisibleOff(registry.TryGet<const components::CreatureSpells>(creature)))
	{
		fizz->fizz.now = 0.0f;
		fizz->fizz.target = 0.0f;
		fizz->fizz.perSecond = 0.0f;
	}
}
