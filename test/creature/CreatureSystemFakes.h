/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <MindFile.h>
#include <entt/entity/entity.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Creature/CreatureTraining.h"
#include "ECS/Systems/CreatureAnimationSystemInterface.h"
#include "ECS/Systems/CreatureLocomotionSystemInterface.h"
#include "ECS/Systems/CreatureMindSystemInterface.h"
#include "ECS/Systems/CreatureObjectActionSystemInterface.h"
#include "ECS/Systems/CreatureSkinSystemInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/LeashSystemInterface.h"

/// Recording fakes of the creature systems and the hand, for the tests of the systems that call them. The tests put
/// them in the locator; they are never read back through it.
namespace openblack::test::creature_fakes
{
using namespace openblack::ecs::systems;

/// The player's hands: the left one's entity, where it is and the matrix it is drawn with, what it holds and what it is
/// over, how many times it was made to drop it, and how many times the action was pressed and released with a seed and
/// what each gave
class FakeHand final: public HandSystemInterface
{
public:
	using HandResult = MagicSystemInterface::HandResult;

	entt::entity left {entt::null};
	std::optional<glm::vec3> position;
	glm::mat4 matrix {1.0f};
	std::optional<entt::entity> held;
	/// the held object whose throw took its in-hand mark off
	std::optional<entt::entity> thrown;
	/// The land under the cursor this frame
	std::optional<glm::vec3> hoverLandPoint;
	std::optional<entt::entity> cursorObject;
	int forcedDrops {0};
	int seedPresses {0};
	int seedReleases {0};
	/// The interface's hand state of the last turn
	int32_t interfaceHandState {0};
	HandResult pressResult {HandResult::None};
	HandResult releaseResult {HandResult::None};
	uint32_t stillTurns {0};
	/// The synced hand's velocity, eased once a turn
	glm::vec3 turnVelocity {0.0f};
	std::optional<glm::vec3> actionPoint;
	map_coords::MapCoords syncedPlace {};
	/// The thing in the hand's locked select, if any
	std::optional<entt::entity> lockedSelect;
	/// The interface status a save reads, and the one a load put back
	std::optional<SavedHandStatus> savedStatus;
	std::optional<SavedHandStatus> restoredStatus;
	[[nodiscard]] std::optional<SavedHandStatus> GetSavedStatus() const noexcept override { return savedStatus; }
	void RestoreSavedStatus(const SavedHandStatus& status) noexcept override { restoredStatus = status; }
	/// The drawn hand a load put back
	std::optional<SavedDrawnHand> restoredDrawn;
	void RestoreSavedDrawnHand(const SavedDrawnHand& drawn) noexcept override { restoredDrawn = drawn; }
	/// The hand's place a load put back
	std::optional<glm::vec3> restoredPlace;
	void RestoreSavedHandPlace(glm::vec3 place) noexcept override { restoredPlace = place; }

	bool Initialize() noexcept override { return true; }
	[[nodiscard]] std::array<entt::entity, static_cast<size_t>(Side::_Count)> GetPlayerHands() const noexcept override
	{
		return {left, entt::null};
	}
	[[nodiscard]] std::array<std::optional<glm::vec3>, static_cast<size_t>(Side::_Count)>
	GetPlayerHandPositions() const noexcept override
	{
		return {position, std::nullopt};
	}
	void UpdateAlignmentMorph(std::optional<map_coords::MapCoords>, bool) override {}
	void Place(std::optional<glm::vec3>, glm::vec3, bool, std::chrono::microseconds) noexcept override {}
	[[nodiscard]] std::optional<glm::vec3> ResolveCursorPoint(const glm::vec3&, const glm::vec3&, CursorLand, bool,
	                                                          std::chrono::microseconds) noexcept override
	{
		return std::nullopt;
	}
	void PrepareState() noexcept override {}
	void Update(std::chrono::microseconds, glm::vec2, bool, bool) noexcept override {}
	void ActionDoubleClick() noexcept override {}
	[[nodiscard]] HandResult PressSeedAction() noexcept override
	{
		++seedPresses;
		return pressResult;
	}
	[[nodiscard]] HandResult ReleaseSeedAction() noexcept override
	{
		++seedReleases;
		return releaseResult;
	}
	[[nodiscard]] std::optional<entt::entity> GetHeldObject() const noexcept override { return held; }
	bool ReleaseFromHand(entt::entity object) noexcept override
	{
		if (held != object)
		{
			return false;
		}
		held.reset();
		return true;
	}
	[[nodiscard]] bool IsInMagicHand(entt::entity object) const noexcept override { return held == object && thrown != object; }
	[[nodiscard]] std::optional<entt::entity> GetCursorObject() const noexcept override { return cursorObject; }
	[[nodiscard]] bool IsInLockedSelect(entt::entity object) const noexcept override { return lockedSelect == object; }
	void PlaceObjectInMagicHand(entt::entity) noexcept override {}
	[[nodiscard]] std::optional<PlayerNames> GetSourceOwner() const noexcept override { return std::nullopt; }
	[[nodiscard]] bool IsHandReadyForObject() const noexcept override { return false; }
	void ForceDropHeld() noexcept override { ++forcedDrops; }
	void EndAction() noexcept override {}
	// the physics of trees and pots: nothing happens to them here
	bool TreeReactToImpact(entt::entity /*entity*/, ecs::PhysicsEntry& /*po*/) override { return true; }
	entt::entity TreeEndPhysics(entt::entity entity, ecs::PhysicsEntry& /*po*/) override { return entity; }
	void TreeMoved(entt::entity /*entity*/) override {}
	void TreeDropSound(entt::entity /*entity*/) override {}
	bool PotReactToImpact(entt::entity /*entity*/, ecs::PhysicsEntry& /*po*/, const ecs::ImpactInfo& /*impact*/) override
	{
		return true;
	}
	/// Each PotEndPhysics asked: the pot and the player whose interface puts it down
	std::vector<std::pair<entt::entity, std::optional<PlayerNames>>> potEnds;
	/// PotEndPhysics puts the pot down as a pile (it is destroyed and none stays), as a hand pot on land
	bool potBecomesPile {false};
	entt::entity PotEndPhysics(entt::entity entity, std::optional<PlayerNames> throwerPlayer) override
	{
		potEnds.emplace_back(entity, throwerPlayer);
		return potBecomesPile ? entt::entity {entt::null} : entity;
	}
	void BoxTakesInput() noexcept override {}
	void TextTakesClick() noexcept override {}
	void GetSpellInfo(glm::vec3&, glm::vec3&, glm::vec3&, glm::vec3&) const noexcept override {}
	/// The hand's scale
	float handScale {1.0f};
	[[nodiscard]] float GetHandScale() const noexcept override { return handScale; }
	[[nodiscard]] glm::mat4 GetHandMatrix() const noexcept override { return matrix; }
	void SetHandReach(float) noexcept override {}
	[[nodiscard]] float GetHandReach() const noexcept override { return 0.0f; }
	[[nodiscard]] uint32_t GetStillTurns() const noexcept override { return stillTurns; }
	[[nodiscard]] entt::entity GetClickedObject() const noexcept override { return entt::null; }
	[[nodiscard]] std::optional<glm::vec3> GetActionPoint() const noexcept override { return actionPoint; }
	[[nodiscard]] map_coords::MapCoords GetSyncedPlace() const noexcept override { return syncedPlace; }
	void ProcessTurn() noexcept override {}
	void GameTurnUpdate() noexcept override {}
	/// What the drawn hand holds, and the seed whose effect plays in it
	std::optional<entt::entity> renderHeld;
	std::optional<entt::entity> spellInHand;
	[[nodiscard]] std::optional<entt::entity> GetRenderHandObject() const noexcept override { return renderHeld; }
	[[nodiscard]] std::optional<entt::entity> GetShadowCarriedObject() const noexcept override { return renderHeld; }
	[[nodiscard]] std::optional<entt::entity> GetSpellInHand() const noexcept override { return spellInHand; }
	/// The drawn hand a save reads
	std::optional<DrawnHandNow> drawnNow;
	[[nodiscard]] std::optional<DrawnHandNow> GetDrawnHandNow() const noexcept override { return drawnNow; }
	void SetThrowBlock(const std::array<float, 12>&) noexcept override {}
	void ResetTurnState(bool /*newGame*/) noexcept override {}
	[[nodiscard]] glm::vec3 GetTurnHandVelocity() const noexcept override { return turnVelocity; }
	/// The camera's eye the interface status keeps from the sync packets
	std::optional<glm::vec3> syncedCamera;
	[[nodiscard]] std::optional<glm::vec3> GetSyncedCameraPosition() const noexcept override { return syncedCamera; }
	/// Where the local player's new citadel was last looked at
	std::optional<glm::vec3> lookedAtCitadel;
	void LookAtCitadel(glm::vec3 focus) noexcept override { lookedAtCitadel = focus; }
	[[nodiscard]] int32_t GetInterfaceHandState() const noexcept override { return interfaceHandState; }
	void UpdateInterfaceHandState() noexcept override {}
	[[nodiscard]] bool OfferScreenObject(uint32_t, float) noexcept override { return false; }
	[[nodiscard]] std::optional<uint32_t> ScreenObjectUnderHand() const noexcept override { return std::nullopt; }
	[[nodiscard]] std::optional<uint32_t> DraggedScreenObject() const noexcept override { return std::nullopt; }
	[[nodiscard]] std::optional<glm::vec3> GetHoverLandPoint() const noexcept override { return hoverLandPoint; }
	[[nodiscard]] std::vector<entt::entity> GetThrownObjects() const noexcept override { return {}; }
	[[nodiscard]] const std::vector<glm::mat4>* GetBoneMatrices() const noexcept override { return nullptr; }
	/// The drawn hand's bones in the world, none before the hand is first drawn
	std::optional<std::vector<glm::mat4>> worldBones;
	[[nodiscard]] const std::vector<glm::mat4>* GetWorldBoneMatrices() const noexcept override
	{
		return worldBones.has_value() ? &*worldBones : nullptr;
	}
	[[nodiscard]] std::vector<std::string> GetAnimationNames() const noexcept override { return {}; }
	[[nodiscard]] const std::string& GetCurrentAnimation() const noexcept override { return _animation; }
	void SetAnimationOverride(const std::string&) noexcept override {}
	/// Each animation played at a fixed point, in order
	std::vector<std::pair<std::string, glm::vec3>> fixedPosAnimations;
	void StartFixedPosAnimation(const std::string& clip, glm::vec3 point) noexcept override
	{
		fixedPosAnimations.emplace_back(clip, point);
	}

private:
	std::string _animation;
};

/// Every animation lasts as long as set (nothing when unset), a bone is where it is set to be (in an animation set its
/// own way, where set for it), and so is a grasp, each grasp asked for kept
class FakeAnimation final: public CreatureAnimationSystemInterface
{
public:
	struct GraspAsked
	{
		size_t animation;
		float timeMs;
		uint32_t bone;
	};
	std::map<size_t, float> durations;
	std::optional<glm::vec3> bone;
	std::map<size_t, glm::vec3> bones;
	std::optional<glm::vec3> grasp;
	std::vector<GraspAsked> graspsAsked;
	/// Every creature's kissing points, if any
	std::optional<creature_kiss::KissPoints> kissPoints;

	void ProcessTurn() override {}
	void Update(float, std::chrono::duration<float, std::milli>) override {}
	TurnMoments AdvanceTurn() override { return {}; }
	void PoseTurn(const TurnInputs&) override {}
	[[nodiscard]] std::optional<glm::vec3> BoneInAnimation(entt::entity, size_t animation, float, uint32_t, bool) override
	{
		const auto found = bones.find(animation);
		return found != bones.end() ? std::optional(found->second) : bone;
	}
	[[nodiscard]] std::optional<float> AnimationDuration(entt::entity, size_t animation) override
	{
		const auto found = durations.find(animation);
		return found != durations.end() ? std::optional(found->second) : std::nullopt;
	}
	[[nodiscard]] std::optional<glm::vec3> GraspInAnimation(entt::entity, size_t animation, float timeMs,
	                                                        uint32_t hand) override
	{
		graspsAsked.push_back({.animation = animation, .timeMs = timeMs, .bone = hand});
		return grasp;
	}
	[[nodiscard]] std::optional<creature_kiss::KissPoints> KissPointsOf(entt::entity) override { return kissPoints; }
	/// Whether a body counts as posed when it is asked to be (off: never, as most tests want)
	bool posed {false};
	bool EnsurePosed(entt::entity) override { return posed; }
	void UpdateCopies(uint32_t) override {}
	[[nodiscard]] bool AreSparklesShown() const override { return true; }
	void SetSparklesShown(bool) override {}
};

/// The moves asked for
class FakeLocomotion final: public CreatureLocomotionSystemInterface
{
public:
	struct Asked
	{
		entt::entity creature;
		glm::vec2 point;
		float value;
		/// A walk to a point: how near it may stop
		float minimum {0.0f};
		/// A walk back into the area it is kept within: how much faster than walking, and how near counts as back
		bool walkBack {false};
		float hurry {0.0f};
		/// Asked to run there rather than walk, and the pace asked for
		bool run {false};
		Pace pace {Pace::Walk};
	};
	std::vector<Asked> moves;
	std::vector<entt::entity> stopped;
	/// The stops on its way (each also counted as a stop)
	std::vector<entt::entity> braked;
	bool moving {false};
	/// What a walk back answers: refused where the creature can't stand; and what a walk to a point answers
	MoveResult walkBackResult {MoveResult::Started};
	MoveResult moveToResult {MoveResult::Started};
	/// The creatures whose walks to a point are refused (Busy) whatever moveToResult says
	std::vector<entt::entity> refusing;
	/// Where a run away is picked to go (none: it can't run), and each place and draw it was picked for
	std::optional<glm::vec2> runAwayPoint;
	std::vector<std::pair<glm::vec2, uint32_t>> runAwayPicks;

	void ProcessTurn() override {}
	void Update(float) override {}
	void AnimationAt(entt::entity, float, ecs::components::CreatureAnimationInputs&) const override {}
	MoveResult MoveTo(entt::entity creature, glm::vec2 point, Pace pace, float minDistance, float maxDistance) override
	{
		moves.push_back({.creature = creature,
		                 .point = point,
		                 .value = maxDistance,
		                 .minimum = minDistance,
		                 .run = pace == Pace::Run,
		                 .pace = pace});
		if (std::ranges::find(refusing, creature) != refusing.end())
		{
			return MoveResult::Busy;
		}
		return moveToResult;
	}
	MoveResult WalkBack(entt::entity creature, glm::vec2 point, float hurry, float maxDistance) override
	{
		moves.push_back({.creature = creature, .point = point, .value = maxDistance, .walkBack = true, .hurry = hurry});
		return walkBackResult;
	}
	MoveResult MoveToObject(entt::entity, entt::entity, Pace, float) override { return MoveResult::Started; }
	MoveResult Follow(entt::entity, entt::entity, float, Pace) override { return MoveResult::Started; }
	MoveResult FleeFrom(entt::entity, glm::vec2, Pace) override { return MoveResult::Started; }
	std::optional<glm::vec2> RunAwayPointFrom(entt::entity, glm::vec2 threat, uint32_t extra) override
	{
		runAwayPicks.emplace_back(threat, extra);
		return runAwayPoint;
	}
	bool TurnToFace(entt::entity, glm::vec2) override { return true; }
	void Place(entt::entity, glm::vec3) override {}
	void Stop(entt::entity creature) override { stopped.push_back(creature); }
	void BrakeToStop(entt::entity creature) override
	{
		braked.push_back(creature);
		Stop(creature);
	}
	[[nodiscard]] bool IsMoving(entt::entity) const override { return moving; }
	[[nodiscard]] bool IsValidPosition(glm::vec2, float) const override { return true; }
};

/// The marks put on the skins
class FakeSkin final: public CreatureSkinSystemInterface
{
public:
	std::vector<creature_marks::Mark> wounds;
	std::vector<creature_marks::Mark> blood;

	void Update() override {}
	void ProcessTurn() override {}
	void SetTattoo(entt::entity, size_t, const creature_tattoo::Slot&) override {}
	void AddWound(entt::entity, const creature_marks::Mark& wound) override { wounds.push_back(wound); }
	void AddBlood(entt::entity, const creature_marks::Mark& drop) override { blood.push_back(drop); }
	void Heal(entt::entity, uint32_t) override {}
};

/// What the minds were told
class FakeMind final: public CreatureMindSystemInterface
{
public:
	std::vector<std::pair<entt::entity, float>> feedback;
	std::vector<size_t> forced;
	std::vector<std::pair<entt::entity, bool>> fought;
	/// The meals ended: the creature, the object's type, its food value and how it ended
	std::vector<std::tuple<entt::entity, uint32_t, float, creature_eating::MealEnd>> meals;
	/// The creatures that gave up what they were doing
	std::vector<entt::entity> abandoned;
	/// The things the player's hand gave: the creature, the thing, its left hand, and the camera's point on the ground
	std::vector<std::tuple<entt::entity, entt::entity, bool, glm::vec2>> given;
	bool forceResult {true};
	/// The plans forced on the creatures, and whether each is carried out: as onForce answers when it is set
	std::vector<std::pair<entt::entity, ForcedActivity>> activities;
	bool activityResult {false};
	std::function<bool(entt::entity, const ForcedActivity&)> onForce;
	/// The gestures asked for, by the creature and the animation; each plays
	std::vector<std::pair<entt::entity, size_t>> gestures;
	/// The action every creature's mind carries out
	std::optional<uint32_t> action;
	/// Whether every creature's take from the hand is still ahead of it or under way
	bool takingFromHand {false};
	/// How strongly each creature was last rewarded or punished (none listed: 0)
	std::map<entt::entity, float> interactionMagnitudes;
	/// The game's tables it gives, none unless a test sets some
	const creature_mind_tables::Tables* tables {nullptr};
	/// The creatures told to play what a script gave them; none of them could
	std::vector<entt::entity> playedForScript;
	/// The action every creature's mind plans, by its table's name (none unless a test sets one)
	std::optional<std::string> plansAction;
	/// How many times each creature has carried out each action, by the game's numbering; each fight performed adds one
	/// to the fight's
	std::map<std::pair<entt::entity, uint32_t>, uint32_t> actionCounts;

	void ProcessTurn() override {}
	void PlanTurn() override {}
	void LearnTurn() override {}
	void LoadMind(entt::entity, std::shared_ptr<const creaturemind::MindFileData>) override {}
	[[nodiscard]] std::optional<creaturemind::MindFileData> SaveMind(entt::entity) const override { return std::nullopt; }
	void ClearLearning(entt::entity) override {}
	void FocusByScript(entt::entity, const glm::vec3&) override {}
	void ReleasedByScript(entt::entity) override {}
	bool PlayForScript(entt::entity creature) override
	{
		playedForScript.push_back(creature);
		return false;
	}
	void AbandonAction(entt::entity creature) override { abandoned.push_back(creature); }
	struct KeptHelp
	{
		entt::entity creature;
		entt::entity sign;
		bool always;
		bool operator==(const KeptHelp&) const = default;
	};
	std::vector<KeptHelp> keptHelp;
	void KeepToHelpWorshippers(entt::entity creature, entt::entity sign, bool always) override
	{
		keptHelp.push_back({.creature = creature, .sign = sign, .always = always});
	}
	bool ForceActivity(entt::entity creature, const ForcedActivity& plan) override
	{
		activities.emplace_back(creature, plan);
		return onForce ? onForce(creature, plan) : activityResult;
	}
	/// The desires forced on the creatures for a thing, each planned at once: the creature, the desire and the thing
	std::vector<std::tuple<entt::entity, creature_desires::Desire, entt::entity>> desiresForced;
	bool ForceDesireOn(entt::entity creature, creature_desires::Desire desire, entt::entity thing) override
	{
		desiresForced.emplace_back(creature, desire, thing);
		return true;
	}
	void GiveUpPlan(entt::entity) override {}
	void SetAgendaPriority(entt::entity, float) override {}
	void SeeSkill(const glm::vec3&, size_t) override {}
	void SeeMiracle(const glm::vec3&, size_t) override {}
	void PlayerDid(PlayerNames, size_t, const glm::vec3&, std::optional<entt::entity>) override {}
	void EmpathiseWithPlayer(PlayerNames, CreatureDesires, float, const glm::vec3&) override {}
	void EmpathiseWithTownDesire(PlayerNames, TownDesireInfo, float, const glm::vec3&) override {}
	bool SetKnowsAction(entt::entity, uint32_t, uint32_t, bool) override { return true; }
	[[nodiscard]] const creature_mind_tables::Tables* GetTables() override { return tables; }
	[[nodiscard]] std::optional<uint32_t> CurrentActionOf(entt::entity) override { return action; }
	bool PlayAction(entt::entity, size_t, std::optional<bool>) override { return true; }
	bool PlayGesture(entt::entity creature, size_t animation) override
	{
		gestures.emplace_back(creature, animation);
		return true;
	}
	void PullFace(entt::entity, size_t) override {}
	std::optional<creature_face::Request> ShowFeeling(entt::entity, creature_face::Cue) override { return std::nullopt; }
	bool SitDown(entt::entity) override { return true; }
	void StandUp(entt::entity) override {}
	void ReceiveFeedback(entt::entity creature, float value) override { feedback.emplace_back(creature, value); }
	bool ForceAction(entt::entity, size_t animation, bool, std::optional<creature_face::Request>, double) override
	{
		forced.push_back(animation);
		return forceResult;
	}
	bool Sleep(entt::entity) override { return true; }
	bool Eat(entt::entity, std::optional<entt::entity>) override { return true; }
	bool Drink(entt::entity) override { return true; }
	bool Poo(entt::entity) override { return true; }
	bool Puke(entt::entity) override { return true; }
	void EndMeal(entt::entity creature, uint32_t objectType, float foodValue, creature_eating::MealEnd end) override
	{
		meals.emplace_back(creature, objectType, foodValue, end);
	}
	bool Faint(entt::entity) override { return true; }
	void Wake(entt::entity) override {}
	void FoughtFight(entt::entity creature, bool won) override { fought.emplace_back(creature, won); }
	bool TakeFromHand(entt::entity creature, entt::entity object, bool leftHand, glm::vec2 camera) override
	{
		given.emplace_back(creature, object, leftHand, camera);
		return true;
	}
	[[nodiscard]] bool IsTakingFromHand(entt::entity) const override { return takingFromHand; }
	[[nodiscard]] float GetInteractionMagnitude(entt::entity creature) const override
	{
		const auto found = interactionMagnitudes.find(creature);
		return found != interactionMagnitudes.end() ? found->second : 0.0f;
	}
	[[nodiscard]] bool PlansAction(entt::entity, std::string_view name) override
	{
		return plansAction.has_value() && *plansAction == name;
	}
	[[nodiscard]] uint32_t GetActionCount(entt::entity creature, uint32_t counted) const override
	{
		const auto found = actionCounts.find({creature, counted});
		return found != actionCounts.end() ? found->second : 0;
	}
	void PerformedFight(entt::entity creature) override { ++actionCounts[{creature, creature_training::k_FightAction}]; }
};

/// Hands that do nothing
class FakeObjectAction final: public CreatureObjectActionSystemInterface
{
public:
	std::vector<entt::entity> cancelled;
	/// The creatures whose take from the hand was called off
	std::vector<entt::entity> calledOff;
	/// What every creature reaches for from the player's hand, if anything
	std::optional<TakingFromHand> taking;
	/// Whether every creature's hands are set on taking from the player's hand
	bool setOnTaking {false};
	/// What every creature holds in its hand, if anything
	std::optional<entt::entity> held;
	/// The creatures told to put down what they hold, whether such a put-down starts, and every creature's hands' state
	std::vector<entt::entity> putDown;
	bool putDownStarts {false};
	/// The throws asked for, at a point, and whether such a throw starts
	std::vector<std::pair<entt::entity, glm::vec3>> thrown;
	bool throwStarts {false};
	State state {State::Idle};

	void ProcessApproach() override {}
	void ProcessTurn() override {}
	void UpdateDraw(float) override {}
	void AnimationAt(entt::entity, float, ecs::components::CreatureAnimationInputs&) const override {}
	void UpdateHeldDraw() override {}
	bool PickUp(entt::entity, entt::entity) override { return false; }
	bool PickUpPortion(entt::entity, entt::entity, PotInfo) override { return false; }
	bool PutDown(entt::entity creature) override
	{
		putDown.push_back(creature);
		return putDownStarts;
	}
	bool Discard(entt::entity) override { return false; }
	bool Lob(entt::entity) override { return false; }
	bool EatHeld(entt::entity) override { return false; }
	bool Keep(entt::entity, size_t) override { return false; }
	bool Throw(entt::entity creature, const glm::vec3& target) override
	{
		thrown.emplace_back(creature, target);
		return throwStarts;
	}
	bool Destroy(entt::entity, entt::entity) override { return false; }
	bool PointAt(entt::entity, const glm::vec3&) override { return false; }
	void Cancel(entt::entity creature) override { cancelled.push_back(creature); }
	void Drop(entt::entity) override {}
	[[nodiscard]] State GetState(entt::entity) const override { return state; }
	[[nodiscard]] std::optional<float> GetProgress(entt::entity) const override { return std::nullopt; }
	[[nodiscard]] std::optional<entt::entity> GetHeld(entt::entity) const override { return held; }
	[[nodiscard]] std::optional<float> FoodValueOf(entt::entity) const override { return std::nullopt; }
	/// Whether every creature can pick up every thing
	bool canPickUp {false};
	[[nodiscard]] bool CanPickUp(entt::entity, entt::entity) const override { return canPickUp; }
	/// Whether every creature could pick up every thing wherever it is, off the map (as from the player's hand)
	bool canPickUpIgnoringMap {false};
	[[nodiscard]] bool CanPickUpIgnoringMap(entt::entity, entt::entity) const override { return canPickUpIgnoringMap; }
	[[nodiscard]] bool CanDestroy(entt::entity) const override { return false; }
	[[nodiscard]] std::optional<TakingFromHand> GetTakingFromHand(entt::entity) const override { return taking; }
	void CallOffTake(entt::entity creature) override { calledOff.push_back(creature); }
	[[nodiscard]] bool IsSetOnTakingFromHand(entt::entity) const override { return setOnTaking; }
};
} // namespace openblack::test::creature_fakes
