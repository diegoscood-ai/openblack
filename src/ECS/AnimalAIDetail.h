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

#include <utility>
#include <vector>

#include <entt/entity/fwd.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/MapCoords.h"
#include "Common/GameAngle.h"
#include "Common/GameDistance.h"
#include "ECS/AnimalAI.h"
#include "ECS/Map.h"
#include "ECS/Systems/AnimalSystemInterface.h"
#include "ECS/WalkStateOf.h"
#include "ECS/WallHugBookkeeping.h"
#include "Enums.h"

namespace openblack
{
struct GAnimalInfo;
}

namespace openblack::ecs::components
{
struct Animal;
struct AnimalBrain;
struct Flock;
struct Transform;
} // namespace openblack::ecs::components

namespace openblack::ecs::effects::reactions
{
struct Reaction;
}

/// The animal AI's internals shared by ECS/AnimalAI.cpp (the turn, the grazers, the hand and death) and
/// ECS/AnimalPredators.cpp (the predators' decisions and their hunting).
namespace openblack::ecs::animal_ai::detail
{

constexpr float k_MapCoordsPerMetre = map_coords::k_FixedPerMetre;
constexpr int32_t k_Circle = 2048;
/// the returns of the original's "did something" tests (ReactToAnimalNeeds, KeepLeaderWithinDomain...)
constexpr int k_Started = 0x23;
constexpr int k_Nothing = 0x24;
/// The walk at a target: arrived, closer than a turn's step (no step taken)
constexpr int k_TargetWithinAStep = 10;
/// The walk at a target: the target gone or no longer available
constexpr int k_TargetUnavailable = 38;
/// How many turns a living takes to die
constexpr int16_t k_TurnsToDieOver = 600;
/// An animal's scale written in place as it grows, given back: its row written again and the hand's pick told
/// (Registry::Redrawn); a write of the scale alone moves neither its drawn place nor its cell
[[nodiscard]] glm::vec3 Grown(entt::entity entity, glm::vec3 scale);

struct Context
{
	entt::entity entity;
	components::Animal& animal;
	components::AnimalBrain& brain;
	components::Transform& transform;
	const GAnimalInfo& info;
};

/// the predators' code: Tiger and Leopard run the Lion code (the tiger has its own lair), the Wolf its own decide,
/// needs and lair
enum class Hunter
{
	None,
	Cat,
	Tiger,
	Wolf,
};

/// What the game's animals share (the visual time, the death listeners, the species' own dying); stops with a message
/// when it is missing (before the game or after it has gone)
[[nodiscard]] systems::AnimalSystemInterface& Shared();
/// The visual time of day (hours) of this turn
[[nodiscard]] float VisualTime();
/// The game turn: the common clock of ECS/Effects/Reactions (Game's turn count, 0 at a land's load)
[[nodiscard]] uint32_t Turn();

[[nodiscard]] const GAnimalInfo& InfoOf(const components::Animal& animal);
/// The animal's row as its mind reads it: a mod's variant's row when the thing is one (components::ModVariant), its
/// kind's otherwise (src/ECS/AnimalVariantRow.cpp)
[[nodiscard]] const GAnimalInfo& InfoOf(entt::entity entity);
[[nodiscard]] bool IsGrazer(AnimalInfo type);
[[nodiscard]] Hunter HunterOf(AnimalInfo type);
/// Whether `at` is closer to `me` than a turn's step at `speed` (whole map units): the hunter then takes no step at it
[[nodiscard]] bool WithinAStep(glm::vec2 me, glm::vec2 at, uint32_t speed);
/// The prey search's "nearer than the stored candidate" (x, z in metres; no candidate stored at (0, 0)): 2 x the
/// Chebyshev distance of me and the prey in raw MapCoords against the Chebyshev distance of my CELL indices and the
/// stored candidate's raw MapCoords. The original mixes the units, so in practice a new prey is always nearer
[[nodiscard]] bool PreyNearerThanStored(glm::vec2 me, glm::vec2 prey, glm::vec2 stored);

/// A flock member keeping with its flock: it stays where it is while it is within its domain and within the flock
/// distance of the flock's position (distances in metres)
[[nodiscard]] bool IsWithinFlockArea(bool inDomain, float distanceToFlock, float flockDistance);
/// Otherwise a random point within the flock distance of the flock's position is drawn, and the member walks there when
/// that point is within its domain, or when the flock's position is not; else it stays, the point drawn for nothing
[[nodiscard]] bool MovesBackToFlock(bool pointInDomain, bool flockInDomain);
/// The flock's pull on a wanderer's new step, added to `out` within the speed's budget (the larger axis of the step):
/// a fifth of the speed towards the others' centre, then the nearest member's pull or push per axis, then three fifths
/// of its step; false with no flock or no other member, true once the budget is used up
bool FlockSteer(const Context& ctx, glm::ivec2& out);
/// A wanderer's new straight step, within its speed's budget: nine tenths of the speed towards `c` when it is farther
/// than rMax whole metres, or away from it when nearer than rMin; then the flock's pull (FlockSteer); and when that
/// leaves budget, its heading turned by GameRand(turnAngle) less half the turn angle. Its heading then follows the step
void SetNewWander(Context& ctx, glm::vec2 c, int32_t rMin, int32_t rMax);

/// The square spiral: every caller starts with dir 1, count 1, tests its own cell, then adds each step (whole
/// 10 m cells, the sub-cell offset kept): (-1, 0), (0, -1), (+1, 0) x2, (0, +1) x2, (-1, 0) x3...
struct Spiral
{
	map_coords::Spiral spiral;
	glm::ivec2 Next()
	{
		const auto& step = spiral.Next();
		return {step.x, step.z};
	}
	/// The way every caller of the spiral moves (the random position, the graze position and the flock search): the
	/// step is added to the high words only, so the sub-cell fraction never changes and the 16-bit add wraps at the
	/// map's edge
	void Advance(map_coords::MapCoords& coords) { map_coords::AddCells(coords, spiral.Next()); }
};

// MapCoords and angles (2048 per circle)
[[nodiscard]] glm::ivec2 Step(uint16_t angle, uint32_t speed);
/// game_math::GetAngleFromDXDZ on raw MapCoords / whole units. Two positions go
/// through game_math::GetAngleFromXZ, the difference / side of two angles through game_math::GetAngleDifference /
/// GetAngleSign
[[nodiscard]] uint16_t AngleOfMapCoords(int32_t dx, int32_t dz);
[[nodiscard]] float Metres(uint32_t speed);
[[nodiscard]] glm::vec2 Xz(const components::Transform& transform);
/// Where the walk has the animal, in whole map units: the units its own last step left it at while its Transform is
/// still where that step put it, else the Transform's place (map_coords::FromMetres)
[[nodiscard]] glm::ivec2 WalkUnitsOf(const Context& ctx);
/// The walk's goal in whole map units: the saved game's while the goal is still the one loaded, else its metres'
[[nodiscard]] glm::ivec2 GoalUnitsOf(const Context& ctx);
/// A thing's place in whole map units, as the original reads its Pos: an animal's walk units while its Transform is
/// where its own last step put it, else the Transform's place (map_coords::FromMetres)
[[nodiscard]] glm::ivec2 PlaceUnitsOf(entt::entity thing);
/// The walk's goal set to whole map units, as the original's callers that hand it a thing's Pos do: its metres for
/// the rest of the walk, and those units kept for the walk's own reads (GoalUnitsOf), with no height above the land
void SetGoalUnits(Context& ctx, glm::ivec2 units);
[[nodiscard]] MapInterface::CellId CellOf(glm::vec2 p);
void FaceAngle(components::Transform& transform, uint16_t angle);

// the land
[[nodiscard]] bool InBounds(glm::vec2 p);
/// Off the map collides with everything; type 1 with the water cells
[[nodiscard]] bool Collides(glm::vec2 p, uint32_t collideType);
[[nodiscard]] glm::vec2 SquarePos(glm::vec2 c, float size);
/// A random position around `c` (living::CalcRandomPos with the animal's own tests)
glm::vec2 CalcRandomPos(const Context& ctx, glm::vec2 c, float rMin, float rMax);
/// Outside both of its turning circles
[[nodiscard]] bool IsPosValidForTurnAngle(const Context& ctx, glm::vec2 p);
/// The flock's domain centre: also the leader's move goal
void SetDomainCentre(components::Flock& flock, glm::vec3 position);
[[nodiscard]] bool Available(entt::entity entity);

/// A food reaction's object as an animal's food test sees it
struct FoodObjectState
{
	bool available;
	bool inPhysics;
	bool inHand;
	bool hasFood;
	bool nearEnough;
};
/// Whether an animal goes to a food reaction's object: one available, neither in the physics nor in a hand, with some
/// food in it and near enough, for an animal whose kind has a hunger threshold (0 is none), its hunger at least that,
/// and whose kind eats the object's food type
[[nodiscard]] constexpr bool IsInterestedInFoodObject(const FoodObjectState& food, uint32_t hungerThreshold, int16_t hunger,
                                                      uint32_t foodType, uint32_t foodTypesEaten)
{
	return food.available && !food.inPhysics && !food.inHand && food.hasFood && food.nearEnough && hungerThreshold != 0 &&
	       static_cast<int32_t>(hunger) >= static_cast<int32_t>(hungerThreshold) && (foodType & foodTypesEaten) != 0;
}

// the flock
[[nodiscard]] components::Flock* FlockOf(const components::Animal& animal);
[[nodiscard]] entt::entity LeaderOf(const components::Flock& flock);
[[nodiscard]] glm::vec2 FlockPos(const Context& ctx);
[[nodiscard]] bool PosWithinDomain(const Context& ctx, glm::vec2 p);
[[nodiscard]] bool IsLeader(const Context& ctx);

// dying and the species' own (AnimalAI.h SetSpeciesDying)
void SetDying(entt::entity entity, components::AnimalBrain& brain);
/// The species' own SetDying, when it has one: true when it ran in place of the common one
bool SpeciesSetDying(entt::entity entity);
/// The common SetDying past its in-the-physics test: life 0, dying, and the turns to die over
void CommonSetDying(entt::entity entity, components::AnimalBrain& brain);
void Delete(entt::entity entity);

// states and moving
void SetTopState(entt::entity entity, components::AnimalBrain& brain, AnimalState state);
void SetTopState(Context& ctx, AnimalState state);
void PlayAnimThenSetState(Context& ctx, AnimalState state);
void SetSpeed(Context& ctx, uint32_t speed);
[[nodiscard]] uint32_t SpeedDefault(const Context& ctx);
void SetupMoveToPos(Context& ctx, glm::vec2 p, AnimalState final);
/// The same to a goal in whole map units, as the original's callers that hand it a MapCoords do
void SetupMoveToPos(Context& ctx, glm::ivec2 units, AnimalState final);
/// The current state = info.moveState, the destination `final`: false when the exit test refuses it
bool SetCurrentAndDestinationState(Context& ctx, AnimalState final);
/// The goal, InitStepsXZ, ARRIVED or STEP_THROUGH
void SetupMobileMoveToPos(Context& ctx, glm::vec2 p);
/// The same to a goal in whole map units
void SetupMobileMoveToPos(Context& ctx, glm::ivec2 units);
/// The walk at an object: it is the target, the goal is its working point in whole map units (on its rim facing the
/// walker, the two radii apart), InitStepsXZ, ARRIVED when already there, else a step rebuild next turn and
/// STEP_THROUGH; the circle hug's state is left as it was
void SetupMobileMoveToObject(Context& ctx, entt::entity object);
/// The wall-hugging move for ARRIVED / FINAL_STEP / STEP_THROUGH: 6 or 7 when it stepped (same / new map cell), 0xA
/// when it got there, 0 otherwise. One handed over to water, the land's edge or a fence waits for its trial of both
/// ways round
int MoveTo(Context& ctx);
/// Moves the animal to a place in whole map units, which its walk then holds (the original's MoveMapObject)
void PlaceAtUnits(Context& ctx, glm::ivec2 units);
/// The circle hug's reset of the trial of both ways round: it no longer waits for one, and may have another
void ForgetLookahead(Context& ctx);
/// What the trial of both ways round copies of the animal's walk to its stand-in villager
[[nodiscard]] wall_hug::TrialCopy TrialCopyOf(const Context& ctx);
/// Turned round after its trial (the original's swap): three steps on, the other way round, its step and game angle
/// turned as the game turns them; going round a circle it still holds, it looks along it the new way
void TurnRoundAfterTrial(Context& ctx);
/// Kept the way it goes after its trial: going round a circle, it faces along it afresh (wall_hug::HeadingWhenKept)
void FaceAlongCircleAfterTrial(Context& ctx);
/// A move state as the brain holds it (AnimalBrain::moveState): the walkers' shared numbers
[[nodiscard]] constexpr uint8_t MoveStateOf(wall_hug::WalkState state)
{
	return static_cast<uint8_t>(state);
}
constexpr uint8_t k_MoveArrived = MoveStateOf(wall_hug::WalkState::Arrived);
constexpr uint8_t k_MoveFinalStep = MoveStateOf(wall_hug::WalkState::FinalStep);
constexpr uint8_t k_MoveWander = MoveStateOf(wall_hug::WalkState::Wander);
constexpr uint8_t k_MoveStepThrough = MoveStateOf(wall_hug::WalkState::StepThrough);
bool MoveBy(Context& ctx, glm::ivec2 step);
/// The wander's pull of the flock on a member's new step `out`, within its speed's budget: a fifth of the speed towards
/// the others' centre, the nearest member per axis, three fifths of that member's step; true when the budget is used up
bool FlockSteer(const Context& ctx, glm::ivec2& out);
/// Arrival test and steps set-up: re-aim with the species' turn limit
bool AreWeThere(const Context& ctx);
void InitStepsXZ(Context& ctx);
void SetTowardsAngle(Context& ctx, uint16_t target, float distance);
int CheckNeeds(Context& ctx);
int KeepLeaderWithinDomain(Context& ctx);
int KeepFlockMemberWithinFlockArea(Context& ctx);
void StartWander(Context& ctx);
/// A straight line, re-steered in every new map cell, where it also looks for a flock to merge with when its kind's
/// flocks can merge
void Wander(Context& ctx);
/// With a flock LookForFlocksInSpiral(2 x domainRadius, merge), then StartWander (the species' own)
void InteractDecideWhatToDo(Context& ctx);
/// DECIDE_WHAT_TO_DO: the grazers' decision (breed, follow a shepherd, keep with the flock, react to needs, else wander),
/// the hunters', the birds' and the SpellWolf's their own
void DecideWhatToDo(Context& ctx);
/// START_TO_EAT: 15 to 24 mouthfuls (a grazer's then 20 to 34), at the default speed, EAT after the state's clip
void StartToEat(Context& ctx);
/// EAT: a mouthful a turn until they run out, then FINISH_EATING, fed; a hunter whose prey has gone (the spell wolf too)
/// stops and decides again
void Eat(Context& ctx);
/// With merge: the bigger flock of the same species and player keeps everyone
void LookForFlocksInSpiral(Context& ctx, float radius, bool merge);
/// (turn - birth) / 1500 turns per year
[[nodiscard]] uint32_t AgeOf(const components::AnimalBrain& brain);
/// A turn of the breeding (an adult only), hunger and sleep counters
void ProcessNeeds(Context& ctx);
/// The cow's reaction to its needs: breeding (an adult only), then hunger, then sleep
int CowReactToAnimalNeeds(Context& ctx);
/// AgeOf below grownUpAge
[[nodiscard]] bool IsChild(const Context& ctx);

// the reactions (ECS/AnimalFlee.cpp)
void ProcessReaction(Context& ctx);
/// the states whose exit function is ExitReaction
[[nodiscard]] bool IsReactionState(uint8_t state);
/// Leaving the reaction states the reaction is dropped (the state kept)
void ExitReaction(components::AnimalBrain& brain, uint8_t next);
void FleeingFromPredatorReaction(Context& ctx);
void GotoFoodReaction(Context& ctx);
void ArrivesAtFoodReaction(Context& ctx);
void FleeingFromObjectReaction(Context& ctx);
void FleeingAndLookingReaction(Context& ctx);
/// An animal that follows a reaction switches to `reaction`: the new type's record gets the turn, then the new one is
/// started with the old one still held, so the state it had before its first reaction stays the one it goes back to
void SwitchReaction(entt::entity entity, components::AnimalBrain& brain, const effects::reactions::Reaction& reaction);
[[nodiscard]] components::AnimalBrain* BrainOf(entt::entity entity);

// the birds (ECS/AnimalBirds.cpp)
[[nodiscard]] bool IsBird(AnimalInfo type);
void BirdDecideWhatToDo(Context& ctx);
void BirdStartWander(Context& ctx);
int BirdReactToAnimalNeeds(Context& ctx);
void SpecialMoveToPos(Context& ctx);
void FollowFlock(Context& ctx);
void BirdDying(Context& ctx);
/// One turn of the animal's state machine; true when the animal is to be deleted (ECS/AnimalAI.cpp)
bool ProcessState(Context& ctx);
/// The time to bank and the bank angle for a turn of `turn` (game angle units) at `speed` (MapCoords a turn): the birds
/// 0.5 rad over 2 s, the spell birds over 0.5 s; the spell wolf |speed x turn| x 0.5 / 20000, at most 0.5 rad, over
/// 1 s; the other ground animals none
[[nodiscard]] float TimeToBank(AnimalInfo type);
[[nodiscard]] float BankAngle(AnimalInfo type, float speed, float turn);

// the predators (ECS/AnimalPredators.cpp)
void SetRunToFinalDest(Context& ctx);
/// The spell wolf's move after the common one: the hunt when hungry, the end within 30 m
void SpellWolfMoveToPos(Context& ctx);
/// the villagers a predator caught: DOWNED, BEING_EATEN 300 turns, dead
void ProcessDownedVillagers();
void PredatorDecideWhatToDo(Context& ctx);
int PredatorReactToAnimalNeeds(Context& ctx);
void HuntingMoveToPos(Context& ctx);
/// A villager a predator reaches falls: the downed mark, life 0.05 through its life setter (its town counts it among
/// its injured) and the top state DOWNED
void DownVillager(entt::entity villager);
void TargetPounce(Context& ctx);
void BeingEaten(Context& ctx);
void HideInLair(Context& ctx);
/// the lair of a flock's leader (its flock's domain centre); it needs no brain, so a predator made alone gets it as it
/// is made
void CalculateLairPosition(entt::entity entity, const components::Animal& animal, const components::Transform& transform);
void CalculateLairPosition(Context& ctx);
/// test hook OPENBLACK_TEST_LAIRS: logs the forest list, then every predator flock leader recomputes its lair
void TestLairs();

} // namespace openblack::ecs::animal_ai::detail
