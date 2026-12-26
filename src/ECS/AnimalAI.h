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
#include <source_location>
#include <span>

#include <entt/entity/fwd.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/MapCoords.h"
#include "Enums.h"

namespace openblack
{
class EventManager;
struct GAnimalInfo;
} // namespace openblack

namespace openblack::ecs::components
{
struct AnimalBrain;
} // namespace openblack::ecs::components

namespace openblack::ecs::wall_hug
{
struct TrialCopy;
} // namespace openblack::ecs::wall_hug

namespace openblack::ecs::animal_ai
{

/// The animals' per-turn AI like the original (docs/wiki/beings/animals.md#turn): the animal state machine and its state
/// table. The grazing
/// species (sheep, tortoise, cow, horse, pig) wander in their herd, graze, sleep and breed; the predators (lion, tiger,
/// leopard, wolf; ECS/AnimalPredators.cpp) also stalk, chase, pounce on and eat other animals; the hand, the physics and
/// death work for every ground species; the birds (ECS/AnimalBirds.cpp) fly in flocks and never land.

/// the state table's states: 0..30 are the living states, 31..52 the animal ones
enum class AnimalState : uint8_t
{
	Invalid = 0,
	MoveToPos = 1,
	InScript = 4,
	/// In a script's dance
	InDance = 5,
	FleeingFromObjectReaction = 6,
	GotoFoodReaction = 19,
	ArrivesAtFoodReaction = 20,
	LookingAtObjectReaction = 7,
	Flying = 10,
	Landed = 11,
	SetDying = 13,
	Dying = 14,
	Dead = 15,
	Drowning = 16,
	Downed = 17,
	BeingEaten = 18,
	WaitForAnimation = 23,
	FleeingAndLookingAtObjectReaction = 30,
	InHand = 24,
	MoveInFlock = 27,
	StartWander = 31,
	Wander = 32,
	Eat = 33,
	SeekSleep = 34,
	Sleeps = 35,
	SeekEnvironment = 36,
	StandardAction = 37,
	StartToEat = 38,
	FinishEating = 39,
	TargetPounce = 40,
	HuntingMoveToPos = 41,
	MoveToPosAndLookAround = 42,
	DecideWhatToDo = 43,
	SpecialMoveToPos = 44,
	FollowFlock = 45,
	LandOnObject = 46,
	LandAtPos = 47,
	InteractDecideWhatToDo = 48,
	FleeingFromPredatorReaction = 49,
	GivesBirth = 50,
	HideInLair = 51,
	SeekFood = 52,
};

/// The animals' part of the living turn, in the one living list with the villagers (living_turn::
/// ProcessLiving, ECS/LivingTurn.h). BeginAnimalsTurn: false without info.dat or the land (the animals take no turn);
/// `visualTime`: the visual time of day in hours (the big cats go to bed after 22:00, wolves hunt after 23:00)
[[nodiscard]] bool BeginAnimalsTurn(float visualTime);
/// One animal's turn when the list reaches it (its reactions, then its state): the brain made on its first turn, a
/// lone predator's lair, then its state. One that vanishes is deleted at once
void ProcessAnimal(entt::entity entity);
/// After the list: the villagers a predator holds, and the test hooks
void EndAnimalsTurn();

/// The moment the collide data of `thing` goes: the animals going round a thing it overlaps (a thing of many cells:
/// `overlapping`, itself among them) are told to leave at their next chance, then every animal hugging a circle of
/// `thing` lets go of it at once
void OnCollideDataReleased(entt::entity thing, std::span<const entt::entity> overlapping = {});
/// The animals' handlers of the map's events
void AddAnimalEventHandlers(EventManager& manager);

/// a pot's reaction (food 7: the hungry grazers within 35 m come and eat 50 of it), once until RemovePotReaction
/// (picked up, emptied, deleted). Called for the map's CREATE_POT, a pot the hand puts
/// down and every new pile a put-down or a script's store makes (pot_resource::AddResourceToPos, CREATE of a store).
void SetupPotReaction(entt::entity pot);
void RemovePotReaction(entt::entity pot);
/// The Animal handler of the reactions: set once the game's reactions exist (before any map load) and again by
/// ClearReactions
void RegisterReactionHandler();
/// the map is unloaded
void ClearReactions();
/// Reaction 9: anything the hand throws or drops offers itself to the predators within 25 m, which flee when it comes
/// fast enough; when it is made, and again while it flies whenever the turn's walk over the reactions comes to it
void SpreadFlyingObjectReaction(entt::entity object, PlayerNames thrower);

/// the flee-from-predator reaction, made when a predator is created: spread then to the animals within 25 m, and again
/// whenever the turn's walk over the reactions comes to it (reactions::ProcessTurn)
void SpreadPredatorReaction(entt::entity predator);
/// (openblack, mods) The animal takes up the original's flight from a frightening thing, with `thing` as the thing,
/// through a reaction of the thing's offered to it alone (as a mod's trait asks, a villager as the thing): when it is
/// free to react, its row reacts to frightening things and the thing is near enough for the original's table. True
/// when it now runs
bool FleeFromThing(entt::entity animal, entt::entity thing);
/// How fast an animal goes now, in metres a second
[[nodiscard]] float SpeedInMetresPerSecond(entt::entity animal);
/// Its kind's walking speed, as the info table holds it (a whole distance a turn); 0 for anything not an animal
[[nodiscard]] int32_t WalkingSpeed(entt::entity animal);
/// The way it is going: in the physics by its velocity, else its last step in whole map units, level, also when it
/// stands still
[[nodiscard]] glm::vec3 MovementDirection(entt::entity animal);

/// The brain an animal has as it is made, before its first turn takes it on: its default speed, the heading 0, the
/// birth turn of its age, a bird's height over the land, its flock's domain centre as its sleeping place and
/// DECIDE_WHAT_TO_DO, a predator made without a flock heading for its lair; its needs and every counter 0
[[nodiscard]] components::AnimalBrain BrainAsMade(entt::entity entity);
/// The top state (DECIDE_WHAT_TO_DO before the animal's first turn)
[[nodiscard]] AnimalState TopState(entt::entity entity);
/// The state it ends up in: the top state if that is a final one, else the state it is heading for
/// (DECIDE_WHAT_TO_DO before the animal's first turn)
[[nodiscard]] AnimalState FinalState(entt::entity entity);
/// how it lay after its last landing (0 on its feet, 1 on its right side, 2 on its left, 3 none)
[[nodiscard]] uint16_t LandType(entt::entity entity);

/// whether the hand may pick it up: GAnimalInfo.playerCanPickUp
[[nodiscard]] bool ValidForPlaceInHand(entt::entity entity);
/// keeps its state as its previous one, leaves its flock for one of its own, IN_HAND
void PlaceInHand(entt::entity entity);
/// caught by a creature: keeps its state as its previous one, then IN_HAND, staying in its flock
void PlaceInCreaturesHand(entt::entity entity);
/// every drop and throw is physics, FLYING
void InitialisePhysics(entt::entity entity);
/// the Living's part of a start from a hand, before the object's: a dancer leaves its dance, then unless IN_HAND its
/// state is kept as its previous one
void BeforeFlightFromHand(entt::entity entity);
/// the physics without a body (a particle system takes the animal): already FLYING -> true, nothing; else its previous
/// state is stored unless IN_HAND, then SetTopState(FLYING) must take, else false (refused)
[[nodiscard]] bool InitialisePhysicsWithoutBody(entt::entity entity);
/// the end of the physics, after its SetYAngle: the landType kept (physics::living::AnimalLandType, 3 without a physics
/// object), the altitude 0, LANDED or dying / dead.
/// The heading is not touched here (physics::living::AnimalLandingYaw -> SetYAngle, Physics/LivingRules)
void EndPhysics(entt::entity entity, uint16_t landType);
/// the drawn rotation and the game angle of the heading
void SetYAngle(entt::entity entity, float angle);
/// the object's own reactions end (the animals reacting to it stop, their state kept)
void EndReactionsOf(entt::entity object);
/// SetDying when an effect took its last life. Nothing
/// while it flies: EndPhysics does it at rest.
void DestroyedByEffect(entt::entity entity);
/// off its town's list and its town, then off its flock: what a deletion does first, and what a way out of a land
/// does to an animal it takes
void DeleteDependencies(entt::entity entity, std::source_location caller = std::source_location::current());
/// at deletion (sunk, deleted): off its town and its flock (DeleteDependencies); an animal following a reaction stops
/// following it (StopReactingAsItGoes); and (inferred: a deleted living leaves the living list) no walk tags and no
/// DownedVillager left
void Forget(entt::entity entity);
/// A living's deletion stops the reaction it follows, as the original's living deletion does: off the reaction, the
/// record of the reaction's type refreshed, no reaction and no object of it left (an animal's; nothing without one)
void StopReactingAsItGoes(entt::entity animal);
/// the animal's town; with a town (and an animal), at the head of the town's animal list. Literal: it does not take
/// the animal off the list of the town it had (only Forget unlinks), so a second call can list it twice
void SetTown(entt::entity animal, entt::entity town, std::source_location caller = std::source_location::current());
/// a predator made without a flock works out its lair (its own flock's domain centre) as it is made, from the forests
/// there are then; the other species keep the centre where they stand
void CalculateLairOnCreation(entt::entity entity);

// ---- for the spells and scripts (ECS/AnimalApi.cpp; the Flock miracle) ----

/// AnimalArchetype::Create (with or without a flock; age 0 = the random one) and the player
/// that owns it (Animal::player; -1 none). entt::null for the species the original doesn't make.
entt::entity CreateAnimal(const glm::vec3& position, AnimalInfo type, entt::entity flock, uint32_t age, int32_t player);
/// SetupMoveToPos: the info's move state towards the point (the birds at that altitude over the land), then
/// `final`
void MoveTo(entt::entity entity, glm::vec2 position, float altitude, AnimalState final);
/// SetTopState: the state with its clip
void SetState(entt::entity entity, AnimalState state);
/// The trial of both ways round (PathfindingSystemInterface::TryBothWaysRound): what it copies of the animal's walk to
/// its stand-in villager; none for an entity that is no animal
[[nodiscard]] std::optional<wall_hug::TrialCopy> TrialCopyOf(entt::entity animal);
/// The animal turned round after its trial did better that way (the original's swap)
void TurnRoundAfterTrial(entt::entity animal);
/// The animal kept the way it goes after its trial: going round a circle, it faces along it afresh
void FaceAlongCircleAfterTrial(entt::entity animal);
/// the top state only, the clip stays
void SetStateRaw(entt::entity entity, AnimalState state);
/// the SpellWolf's final destination: it runs there (SetRunToFinalDest) and dies
void SetFinalDestination(entt::entity entity, glm::vec2 position);
/// the final state's goal: where its move ends, x / altitude over the land / z
[[nodiscard]] std::optional<glm::vec3> Destination(entt::entity entity);
/// The walk's goal in whole map units (the saved or set units while the goal is still theirs), with its altitude
[[nodiscard]] std::optional<map_coords::MapCoords> DestinationUnits(entt::entity entity);
/// a species' own SetDying (e.g. the SpellDove / SpellWolf: a fade instead of the common one): called instead of the
/// whole SetDying, before the flying check; one slot
/// per species (empty: the common SetDying again)
using SpeciesDying = std::function<void(entt::entity)>;
void SetSpeciesDying(AnimalInfo type, SpeciesDying dying);
/// killed (SetDying: its dying and dead clips, the corpse) or gone at once (off its flock, out of the physics, deleted)
void Kill(entt::entity entity);
void Remove(entt::entity entity);
/// the last script reference of a script-controlled
/// animal has gone (ECS/ScriptHeld.h): a flock of its own if it has none, then dying if dead, else
/// INTERACT_DECIDE_WHAT_TO_DO (ECS/AnimalScript.cpp)
void ReleaseFromScript(entt::entity entity);
/// a script's state for an animal still in the game and in the map's cells (dying or not): the previous state kept, the
/// exit function, the state with its clip, the counter 0; else nothing
void SetScriptState(entt::entity entity, AnimalState state);
/// The script's MOVE_GAME_THING on an animal: nothing unless it is in the map's cells and not drowning; there already
/// (within its speed in whole map units, strictly) -> SetScriptState(IN_SCRIPT), else SetupMoveToPos(pos, IN_SCRIPT)
void ScriptMoveTo(entt::entity entity, glm::vec2 position, float goalAltitude = 0.0f);
/// A shepherd takes the animal for food: its counter to 0, then a walk to the shepherd's place (in whole map units, its Pos)
/// that ends in DEAD, where with no turns left on the counter it goes at once
void WalkToSlaughter(entt::entity entity, glm::ivec2 units);
/// per-instance opacity (components::Alpha, the alpha-blended pass); 1 takes it off
void SetAlpha(entt::entity entity, float alpha);

/// a young one (age < grownUpAge) ageToScale[age - 1] (at age 0 the value just before the table), an adult 0.9
[[nodiscard]] float InitialScaleForAge(const GAnimalInfo& info, uint32_t age);
/// from the scale `current`: a young one current + GameFloatRand(float(ageToScale[age +
/// 1] - current) x 0.75); an adult t = (0.05 - GameFloatRand(0.1)) + 1, current < t ? (0.05 -
/// GameFloatRand(0.1)) + 1 : current. The game's synced GameFloatRand
[[nodiscard]] float ScaleForAge(const GAnimalInfo& info, uint32_t age, float current);
/// the script's SET_PROPERTY Age: InitialScaleForAge, ScaleForAge, then
/// the birth turn (turn - age x 1500)
void SetAge(entt::entity entity, uint32_t age);
/// (turn - birth turn) / 1500; 0 for a thing that is not an animal
[[nodiscard]] uint32_t GetAge(entt::entity entity);
/// SetSpeed of the metres in whole MapCoords
void SetSpeedInMetres(entt::entity entity, float metres);
/// the speed in metres
[[nodiscard]] float GetSpeedInMetres(entt::entity entity);
/// SetSpeedInMetresPerSecond: the speed of the metres a second's tenth (a turn) takes, in whole MapCoords
void SetSpeedInMetresPerSecond(entt::entity entity, float metresPerSecond);
/// The game angle it faces (2048 to the circle)
[[nodiscard]] uint16_t GameAngle(entt::entity entity);
/// SetTowardsAngle: it turns towards the game angle by at most its species' turn a turn (less inside its turning circle
/// round its target, or else its goal), and faces the way it now heads
void TurnTowards(entt::entity entity, uint16_t angle);
/// AreWeThere: within its speed plus `extra` (map units) of its goal, strictly, in map units
[[nodiscard]] bool AreWeThere(entt::entity entity, float extra);
/// How far above the land it is, in metres: a bird's height, 0 on the ground; before its first turn, the height its
/// first turn starts it at
[[nodiscard]] float Altitude(entt::entity entity);
/// dying, or the top state DEAD, or not functional (available and life != 0)
[[nodiscard]] bool IsDead(entt::entity entity);

/// the birds (crows, doves, swallows, pigeons, seagulls, bats and the spell ones)
[[nodiscard]] bool IsFlyingSpecies(AnimalInfo type);
/// the original's Dove class: every flying species and the Vulture, which IsFlyingSpecies leaves out. The Vulture is
/// taken by its class's name and the citadel dove and bat are left out, as neither is made by the original's animal
/// factory (see docs/wiki/creature/mind.md#pending)
[[nodiscard]] bool IsDoveClass(AnimalInfo type);

/// Test hooks, once per turn (ECS/AnimalDebugHooks.cpp)
void RunDebugHooks(uint32_t turn);

} // namespace openblack::ecs::animal_ai
