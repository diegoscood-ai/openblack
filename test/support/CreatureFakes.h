/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <MindFile.h>
#include <entt/entity/entity.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "ECS/Systems/CreatureAnimationSystemInterface.h"
#include "ECS/Systems/CreatureAudioSystemInterface.h"
#include "ECS/Systems/CreatureFightSystemInterface.h"
#include "ECS/Systems/CreatureFizzSystemInterface.h"
#include "ECS/Systems/CreatureHairSystemInterface.h"
#include "ECS/Systems/CreatureLocomotionSystemInterface.h"
#include "ECS/Systems/CreatureMindSystemInterface.h"
#include "ECS/Systems/CreatureObjectActionSystemInterface.h"
#include "ECS/Systems/CreaturePhysiologySystemInterface.h"
#include "ECS/Systems/CreatureSkinSystemInterface.h"
#include "ECS/Systems/FootprintSystemInterface.h"
#include "ECS/Systems/LeashSystemInterface.h"

/// Fakes of the creature services that write each turn or frame call into one shared log, in the order they are made,
/// with the arguments they get. Every other method is a stub that does nothing. The tests hold the fakes and read their
/// log; the locator only takes them in.
namespace openblack::test::creature_loop_fakes
{
using namespace openblack::ecs::systems;

/// One call: the service and method, and the numbers it was given
struct Call
{
	std::string name;
	std::vector<float> args;

	bool operator==(const Call&) const = default;
};
using CallLog = std::vector<Call>;

/// Writes the calls of one fake into the shared log
class Recorder
{
public:
	explicit Recorder(CallLog& log)
	    : _log(&log)
	{
	}

protected:
	void Record(std::string name, std::vector<float> args = {}) const
	{
		_log->push_back({.name = std::move(name), .args = std::move(args)});
	}

private:
	CallLog* _log;
};

/// A frame's game time as the services take it, in milliseconds
inline float Ms(std::chrono::duration<float, std::milli> gameTime)
{
	return gameTime.count();
}

class FakePhysiology final: public CreaturePhysiologySystemInterface, Recorder
{
public:
	using Recorder::Recorder;
	void ProcessTurn() override { Record("physiology.ProcessTurn"); }
	void BeginCreatureTurns() override { Record("physiology.BeginCreatureTurns"); }
	void ProcessCreatureTurn(entt::entity creature) override
	{
		Record("physiology.ProcessCreatureTurn", {static_cast<float>(entt::to_integral(creature))});
	}
	void EndCreatureTurns() override { Record("physiology.EndCreatureTurns"); }
	void ProcessShownFatness() override { Record("physiology.ProcessShownFatness"); }
	void ProcessShownFatnessOf(entt::entity creature) override
	{
		Record("physiology.ProcessShownFatnessOf", {static_cast<float>(entt::to_integral(creature))});
	}
	void Eat(entt::entity, float) override {}
	/// The hunger a meal leaves: the one set here, else the hunger as it was
	[[nodiscard]] float HungerAfterMeal(entt::entity, float hunger, float) const override
	{
		return hungerAfterMeal.value_or(hunger);
	}
	std::optional<float> hungerAfterMeal;
	void Drink(entt::entity) override {}
	void Poo(entt::entity) override {}
	void WakeFromFaint(entt::entity creature) override { woken.push_back(creature); }
	/// The creatures woken from a faint, in order
	std::vector<entt::entity> woken;
	void Sit(entt::entity) override {}
	void FinishAction(entt::entity, std::string_view) override {}
	void ModifyStrength(entt::entity creature, float amount) override { strengthened.emplace_back(creature, amount); }
	/// The strength changes asked for, in order
	std::vector<std::pair<entt::entity, float>> strengthened;
	[[nodiscard]] std::optional<creature_physiology::Needs> NeedsOf(entt::entity creature) const override
	{
		const auto found = needs.find(creature);
		return found != needs.end() ? std::optional(found->second) : std::nullopt;
	}
	void SetNeeds(entt::entity creature, const creature_physiology::Needs& value) override
	{
		needs[creature] = value;
		++needsSet;
	}
	[[nodiscard]] std::optional<float> GrowthOf(entt::entity) const override { return std::nullopt; }
	void GrowNow(entt::entity) override {}
	[[nodiscard]] std::optional<float> LongEnoughAsleepOf(entt::entity) const override { return std::nullopt; }
	void SetTimeScale(float) override {}
	[[nodiscard]] float GetTimeScale() const override { return 1.0f; }
	void SetFaintingEnabled(bool) override {}
	[[nodiscard]] bool IsFaintingEnabled() const override { return true; }

	/// The bodies' needs, by creature: a creature without an entry has no body
	std::map<entt::entity, creature_physiology::Needs> needs;
	/// How many times the needs were set
	int needsSet {0};
};

class FakeAnimation final: public CreatureAnimationSystemInterface, Recorder
{
public:
	using Recorder::Recorder;
	void ProcessTurn() override { Record("animation.ProcessTurn"); }
	void BeginCreatureTurns() override { Record("animation.BeginCreatureTurns"); }
	void ProcessCreatureTurn(entt::entity creature) override
	{
		Record("animation.ProcessCreatureTurn", {static_cast<float>(entt::to_integral(creature))});
	}
	void EndCreatureTurns() override { Record("animation.EndCreatureTurns"); }
	void Update(float turnFraction, std::chrono::duration<float, std::milli> gameTime) override
	{
		Record("animation.Update", {turnFraction, Ms(gameTime)});
	}
	TurnMoments AdvanceTurn() override
	{
		Record("animation.AdvanceTurn");
		return {};
	}
	/// The number of creatures it is given what they play for
	void PoseTurn(const TurnInputs& inputs) override { Record("animation.PoseTurn", {static_cast<float>(inputs.size())}); }
	std::optional<creature_layers::TurnPassed> AdvanceTurnOf(entt::entity creature) override
	{
		Record("animation.AdvanceTurnOf", {static_cast<float>(entt::to_integral(creature))});
		return std::nullopt;
	}
	/// The creatures in the order it is given them, then the number of creatures it is given what they play for
	void PoseCreature(entt::entity creature, const TurnInputs& /*inputs*/) override
	{
		Record("animation.PoseCreature", {static_cast<float>(entt::to_integral(creature))});
	}
	void PoseTurnShared() override { Record("animation.PoseTurnShared"); }
	void PoseTurnOf(std::span<const entt::entity> creatures, const TurnInputs& inputs) override
	{
		std::vector<float> args;
		for (const auto creature : creatures)
		{
			args.push_back(static_cast<float>(entt::to_integral(creature)));
		}
		args.push_back(static_cast<float>(inputs.size()));
		Record("animation.PoseTurnOf", std::move(args));
	}
	[[nodiscard]] std::optional<glm::vec3> BoneInAnimation(entt::entity, size_t, float, uint32_t, bool) override
	{
		return std::nullopt;
	}
	/// The animations' lengths it knows, by animation, for every creature
	[[nodiscard]] std::optional<float> AnimationDuration(entt::entity, size_t animation) override
	{
		const auto length = durations.find(animation);
		return length != durations.end() ? std::optional(length->second) : std::nullopt;
	}
	bool EnsurePosed(entt::entity) override { return false; }
	void UpdateCopies(uint32_t) override {}
	[[nodiscard]] bool AreSparklesShown() const override { return true; }
	void SetSparklesShown(bool) override {}

	std::map<size_t, float> durations;
};

class FakeSkin final: public CreatureSkinSystemInterface, Recorder
{
public:
	using Recorder::Recorder;
	void Update() override { Record("skin.Update"); }
	void ProcessTurn() override { Record("skin.ProcessTurn"); }
	void BeginCreatureTurns() override { Record("skin.BeginCreatureTurns"); }
	void ProcessCreatureTurn(entt::entity creature) override
	{
		Record("skin.ProcessCreatureTurn", {static_cast<float>(entt::to_integral(creature))});
	}
	void EndCreatureTurns() override { Record("skin.EndCreatureTurns"); }
	void SetTattoo(entt::entity, size_t, const creature_tattoo::Slot&) override {}
	void AddWound(entt::entity, const creature_marks::Mark&) override {}
	void AddBlood(entt::entity, const creature_marks::Mark&) override {}
	void Heal(entt::entity, uint32_t) override {}
};

class FakeHair final: public CreatureHairSystemInterface, Recorder
{
public:
	using Recorder::Recorder;
	void Update(std::chrono::duration<float, std::milli> gameTime) override { Record("hair.Update", {Ms(gameTime)}); }
	[[nodiscard]] bool IsShown() const override { return true; }
	void SetShown(bool) override {}
};

class FakeAudio final: public CreatureAudioSystemInterface, Recorder
{
public:
	using Recorder::Recorder;
	void Update(float turnFraction, std::chrono::duration<float, std::milli> gameTime) override
	{
		Record("audio.Update", {turnFraction, Ms(gameTime)});
	}
	void PlayQueued() override { Record("audio.PlayQueued"); }
	/// The number of creatures it is given what they passed for, and what they play at the turn's end for
	void QueueTurn(const CreatureAnimationSystemInterface::TurnMoments& passed,
	               const CreatureAnimationSystemInterface::TurnInputs& atEnd) override
	{
		Record("audio.QueueTurn", {static_cast<float>(passed.size()), static_cast<float>(atEnd.size())});
	}
	void QueueTurnOf(entt::entity creature, const CreatureAnimationSystemInterface::TurnMoments& /*passed*/,
	                 const CreatureAnimationSystemInterface::TurnInputs& /*atEnd*/) override
	{
		Record("audio.QueueTurnOf", {static_cast<float>(entt::to_integral(creature))});
	}
	[[nodiscard]] bool IsMuted() const override { return false; }
	void SetMuted(bool) override {}
	[[nodiscard]] bool AreOtherVoicesEnabled() const override { return true; }
	void SetOtherVoicesEnabled(bool) override {}
	void Play(entt::entity, const creature_audio::SoundEvent&) override {}
};

class FakeFootprints final: public FootprintSystemInterface, Recorder
{
public:
	using Recorder::Recorder;
	void Update(std::chrono::duration<float, std::milli> gameTime) override { Record("footprints.Update", {Ms(gameTime)}); }
	void Step(entt::entity) override {}
	void Reset() override { Record("footprints.Reset"); }
	[[nodiscard]] std::span<const creature_footprints::Footprint> GetPrints() const override { return {}; }
	[[nodiscard]] std::span<const creature_footprints::Footprint> GetDrawnPrints() const override { return {}; }
	[[nodiscard]] size_t GetDroppedCount() const override { return 0; }
	[[nodiscard]] bool IsShown() const override { return true; }
	void SetShown(bool) override {}
	[[nodiscard]] std::optional<bool> GetAprilFoolsOverride() const override { return std::nullopt; }
	void SetAprilFoolsOverride(std::optional<bool>) override {}
	[[nodiscard]] bool IsAprilFools() const override { return false; }
};

class FakeLocomotion final: public CreatureLocomotionSystemInterface, Recorder
{
public:
	using Recorder::Recorder;
	void ProcessTurn() override { Record("locomotion.ProcessTurn"); }
	void BeginCreatureTurns() override { Record("locomotion.BeginCreatureTurns"); }
	void ProcessCreatureTurn(entt::entity creature) override
	{
		Record("locomotion.ProcessCreatureTurn", {static_cast<float>(entt::to_integral(creature))});
	}
	void EndCreatureTurns() override { Record("locomotion.EndCreatureTurns"); }
	void Update(float turnFraction) override { Record("locomotion.Update", {turnFraction}); }
	/// The creature and the share of the turn; the slots set, when there are any
	void AnimationAt(entt::entity creature, float turnFraction, ecs::components::CreatureAnimationInputs& inputs) const override
	{
		Record("locomotion.AnimationAt", {static_cast<float>(entt::to_integral(creature)), turnFraction});
		if (slots.has_value())
		{
			inputs.slots = *slots;
		}
	}
	std::optional<std::vector<ecs::components::CreatureAnimation::Slot>> slots;
	MoveResult MoveTo(entt::entity, glm::vec2, Pace, float, float) override { return MoveResult::Busy; }
	MoveResult WalkBack(entt::entity, glm::vec2, float, float) override { return MoveResult::Busy; }
	MoveResult MoveToObject(entt::entity, entt::entity, Pace, float) override { return MoveResult::Busy; }
	MoveResult Follow(entt::entity, entt::entity, float, Pace) override { return MoveResult::Busy; }
	MoveResult FleeFrom(entt::entity, glm::vec2, Pace) override { return MoveResult::Busy; }
	bool TurnToFace(entt::entity, glm::vec2) override { return false; }
	void Place(entt::entity, glm::vec3) override {}
	void Stop(entt::entity) override {}
	[[nodiscard]] bool IsMoving(entt::entity) const override { return false; }
	[[nodiscard]] bool IsValidPosition(glm::vec2, float) const override { return false; }
};

class FakeMind final: public CreatureMindSystemInterface, Recorder
{
public:
	using Recorder::Recorder;
	/// The one creature whose mind plans to fight (none unless a test sets it)
	std::optional<entt::entity> plansFight;
	[[nodiscard]] bool PlansAction(entt::entity creature, std::string_view action) override
	{
		return action == "Fight" && plansFight.has_value() && *plansFight == creature;
	}
	void ProcessTurn() override { Record("mind.ProcessTurn"); }
	void PlanTurn() override { Record("mind.PlanTurn"); }
	void LearnTurn() override { Record("mind.LearnTurn"); }
	void BeginCreatureTurns() override { Record("mind.BeginCreatureTurns"); }
	void ProcessCreatureTurn(entt::entity creature) override
	{
		Record("mind.ProcessCreatureTurn", {static_cast<float>(entt::to_integral(creature))});
	}
	void EndCreatureTurns() override { Record("mind.EndCreatureTurns"); }
	void ProcessCheatDesire(entt::entity creature) override
	{
		Record("mind.ProcessCheatDesire", {static_cast<float>(entt::to_integral(creature))});
	}
	void ProcessReaction(entt::entity creature) override
	{
		Record("mind.ProcessReaction", {static_cast<float>(entt::to_integral(creature))});
	}
	void LoadMind(entt::entity, std::shared_ptr<const creaturemind::MindFileData>) override {}
	[[nodiscard]] std::optional<creaturemind::MindFileData> SaveMind(entt::entity) const override { return std::nullopt; }
	void ClearLearning(entt::entity) override {}
	void FocusByScript(entt::entity, const glm::vec3&) override {}
	void ReleasedByScript(entt::entity) override {}
	void AbandonAction(entt::entity) override {}
	void GiveUpPlan(entt::entity) override {}
	void SetAgendaPriority(entt::entity, float) override {}
	void SeeSkill(const glm::vec3&, size_t) override {}
	void SeeMiracle(const glm::vec3&, size_t) override {}
	void WatchSkill(entt::entity creature, size_t skill) override
	{
		Record("mind.WatchSkill", {static_cast<float>(entt::to_integral(creature)), static_cast<float>(skill)});
	}
	/// The player, the deed, the point and the object (-1 for none)
	void PlayerDid(PlayerNames player, size_t deed, const glm::vec3& point, std::optional<entt::entity> object) override
	{
		Record("mind.PlayerDid", {static_cast<float>(player), static_cast<float>(deed), point.x, point.y, point.z,
		                          object.has_value() ? static_cast<float>(entt::to_integral(*object)) : -1.0f});
	}
	/// The player, the desire, the weight and the point
	void EmpathiseWithPlayer(PlayerNames player, CreatureDesires desire, float weight, const glm::vec3& point) override
	{
		Record("mind.EmpathiseWithPlayer",
		       {static_cast<float>(player), static_cast<float>(desire), weight, point.x, point.y, point.z});
	}
	void EmpathiseWithTownDesire(PlayerNames player, TownDesireInfo desire, float weight, const glm::vec3& point) override
	{
		Record("mind.EmpathiseWithTownDesire",
		       {static_cast<float>(player), static_cast<float>(desire), weight, point.x, point.y, point.z});
	}
	bool SetKnowsAction(entt::entity, uint32_t, uint32_t, bool) override { return false; }
	/// The creature, the point and the miracle learnt (-1 for none)
	void ReactToNastyMagic(entt::entity creature, const glm::vec3& point, std::optional<size_t> learn) override
	{
		Record("mind.ReactToNastyMagic", {static_cast<float>(entt::to_integral(creature)), point.x, point.y, point.z,
		                                  learn.has_value() ? static_cast<float>(*learn) : -1.0f});
	}
	void ReactToNiceMagic(entt::entity creature, const glm::vec3& point, std::optional<size_t> learn) override
	{
		Record("mind.ReactToNiceMagic", {static_cast<float>(entt::to_integral(creature)), point.x, point.y, point.z,
		                                 learn.has_value() ? static_cast<float>(*learn) : -1.0f});
	}
	/// The creature and the burning thing
	void ReactToFire(entt::entity creature, entt::entity burning) override
	{
		Record("mind.ReactToFire",
		       {static_cast<float>(entt::to_integral(creature)), static_cast<float>(entt::to_integral(burning))});
	}
	[[nodiscard]] const creature_mind_tables::Tables* GetTables() override { return nullptr; }
	bool PlayAction(entt::entity, size_t, std::optional<bool>) override { return false; }
	bool PlayGesture(entt::entity, size_t) override { return false; }
	void PullFace(entt::entity, size_t) override {}
	std::optional<creature_face::Request> ShowFeeling(entt::entity, creature_face::Cue) override { return std::nullopt; }
	bool SitDown(entt::entity) override { return false; }
	void StandUp(entt::entity) override {}
	void ReceiveFeedback(entt::entity, float) override {}
	bool ForceAction(entt::entity, size_t, bool, std::optional<creature_face::Request>, double) override { return false; }
	bool Sleep(entt::entity) override { return false; }
	bool Eat(entt::entity, std::optional<entt::entity>) override { return false; }
	bool Drink(entt::entity) override { return false; }
	bool Poo(entt::entity) override { return false; }
	bool Puke(entt::entity) override { return false; }
	void EndMeal(entt::entity, uint32_t objectType, float foodValue, creature_eating::MealEnd end) override
	{
		Record("mind.EndMeal", {static_cast<float>(objectType), foodValue, static_cast<float>(end)});
	}
	bool Faint(entt::entity) override { return false; }
	void Wake(entt::entity) override {}
	void FoughtFight(entt::entity, bool) override {}
	/// Each plan forced on a creature, by the creature, in order; none is carried out
	bool ForceActivity(entt::entity creature, const ForcedActivity& plan) override
	{
		forced.emplace_back(creature, plan);
		return false;
	}
	std::vector<std::pair<entt::entity, ForcedActivity>> forced;
};

class FakeObjectAction final: public CreatureObjectActionSystemInterface, Recorder
{
public:
	using Recorder::Recorder;
	void ProcessApproach() override { Record("objectAction.ProcessApproach"); }
	void ProcessTurn() override { Record("objectAction.ProcessTurn"); }
	void ProcessCreatureApproach(entt::entity creature) override
	{
		Record("objectAction.ProcessCreatureApproach", {static_cast<float>(entt::to_integral(creature))});
	}
	void ProcessCreatureTurn(entt::entity creature) override
	{
		Record("objectAction.ProcessCreatureTurn", {static_cast<float>(entt::to_integral(creature))});
	}
	void EndCreatureTurns() override { Record("objectAction.EndCreatureTurns"); }
	void FinishCreatureTurn(entt::entity creature) override
	{
		Record("objectAction.FinishCreatureTurn", {static_cast<float>(entt::to_integral(creature))});
	}
	void UpdateDraw(float turnFraction) override { Record("objectAction.UpdateDraw", {turnFraction}); }
	/// The creature and the share of the turn; the slots set, when there are any
	void AnimationAt(entt::entity creature, float turnFraction, ecs::components::CreatureAnimationInputs& inputs) const override
	{
		Record("objectAction.AnimationAt", {static_cast<float>(entt::to_integral(creature)), turnFraction});
		if (slots.has_value())
		{
			inputs.slots = *slots;
		}
	}
	std::optional<std::vector<ecs::components::CreatureAnimation::Slot>> slots;
	void UpdateHeldDraw() override { Record("objectAction.UpdateHeldDraw"); }
	bool PickUp(entt::entity, entt::entity) override { return false; }
	bool PickUpPortion(entt::entity, entt::entity, PotInfo) override { return false; }
	bool MakeFishFromSea(entt::entity) override { return false; }
	bool PickUpMade(entt::entity) override { return false; }
	bool PutDown(entt::entity) override { return false; }
	bool Discard(entt::entity) override { return false; }
	bool Lob(entt::entity) override { return false; }
	bool EatHeld(entt::entity) override { return false; }
	bool Keep(entt::entity, size_t) override { return false; }
	bool Throw(entt::entity, const glm::vec3&) override { return false; }
	bool Destroy(entt::entity, entt::entity) override { return false; }
	bool PointAt(entt::entity creature, const glm::vec3& point) override
	{
		Record("objectAction.PointAt", {static_cast<float>(entt::to_integral(creature)), point.x, point.y, point.z});
		return false;
	}
	bool PointAtFor(entt::entity creature, const glm::vec3& point, float seconds, std::optional<entt::entity> thing) override
	{
		Record("objectAction.PointAtFor", {static_cast<float>(entt::to_integral(creature)), point.x, point.y, point.z, seconds,
		                                   thing.has_value() ? static_cast<float>(entt::to_integral(*thing)) : -1.0f});
		return false;
	}
	void Cancel(entt::entity) override {}
	void Drop(entt::entity) override {}
	[[nodiscard]] State GetState(entt::entity) const override { return State::Idle; }
	/// How far through the animations on a thing every creature is, none while it plays none
	std::optional<float> progress;
	[[nodiscard]] std::optional<float> GetProgress(entt::entity) const override { return progress; }
	[[nodiscard]] std::optional<entt::entity> GetHeld(entt::entity) const override { return std::nullopt; }
	[[nodiscard]] std::optional<float> FoodValueOf(entt::entity) const override { return std::nullopt; }
	[[nodiscard]] bool CanPickUp(entt::entity, entt::entity) const override { return false; }
	[[nodiscard]] bool CanDestroy(entt::entity) const override { return false; }
};

class FakeFight final: public CreatureFightSystemInterface, Recorder
{
public:
	using Recorder::Recorder;
	void ProcessTurn() override { Record("fight.ProcessTurn"); }
	void BeginCreatureTurns() override { Record("fight.BeginCreatureTurns"); }
	void ProcessCreatureTurn(entt::entity creature) override
	{
		Record("fight.ProcessCreatureTurn", {static_cast<float>(entt::to_integral(creature))});
	}
	void EndCreatureTurns() override { Record("fight.EndCreatureTurns"); }
	void ProcessCreatureSubAction(entt::entity creature) override
	{
		Record("fight.ProcessCreatureSubAction", {static_cast<float>(entt::to_integral(creature))});
	}
	void ProcessCreatureBody(entt::entity creature) override
	{
		Record("fight.ProcessCreatureBody", {static_cast<float>(entt::to_integral(creature))});
	}
	void Update(float turnFraction, float frameMs) override { Record("fight.Update", {turnFraction, frameMs}); }
	/// The creature and the share of the turn; the body set in place of any slots, when there is one
	void AnimationAt(entt::entity creature, float turnFraction, ecs::components::CreatureAnimationInputs& inputs) const override
	{
		Record("fight.AnimationAt", {static_cast<float>(entt::to_integral(creature)), turnFraction});
		if (body.has_value())
		{
			inputs.body = *body;
			inputs.slots.clear();
		}
	}
	std::optional<creature_layers::BodyAction> body;
	StartResult StartFight(entt::entity, entt::entity, std::optional<creature_fight::Taunts>) override
	{
		return StartResult::NoOpponent;
	}
	void AbortFight(entt::entity) override {}
	void CallOff(entt::entity creature) override { Record("fight.CallOff", {static_cast<float>(entt::to_integral(creature))}); }
	void EndOwnFight(entt::entity creature) override
	{
		Record("fight.EndOwnFight", {static_cast<float>(entt::to_integral(creature))});
	}
	void PartnerStops(entt::entity creature) override
	{
		Record("fight.PartnerStops", {static_cast<float>(entt::to_integral(creature))});
	}
	void FailsWhileDueling(entt::entity creature) override
	{
		Record("fight.FailsWhileDueling", {static_cast<float>(entt::to_integral(creature))});
	}
	[[nodiscard]] bool IsFighting(entt::entity) const override { return false; }
	/// The creature in a duel, if any
	std::optional<entt::entity> duelling;
	[[nodiscard]] bool IsDuelling(entt::entity creature) const override { return duelling == creature; }
	[[nodiscard]] std::optional<entt::entity> OpponentOf(entt::entity) const override { return std::nullopt; }
	[[nodiscard]] std::vector<ArenaView> GetArenas() const override { return {}; }
	[[nodiscard]] std::optional<ArenaView> ArenaOf(entt::entity) const override { return std::nullopt; }
	bool QueueMove(entt::entity, const creature_fight::Move&, bool) override { return false; }
	void ReleaseCharge(entt::entity, float) override {}
	void SetAutoFighting(entt::entity, bool) override {}
	[[nodiscard]] bool IsAutoFighting(entt::entity) const override { return false; }
	void KnockOut(entt::entity) override {}
	void KillPermanently(entt::entity) override {}
	void Resurrect(entt::entity) override {}
	[[nodiscard]] bool IsKnockedOut(entt::entity) const override { return false; }
	/// The fighters' action animations, by creature: a creature without an entry is not in a fight
	[[nodiscard]] std::optional<size_t> ActionAnimation(entt::entity creature) const override
	{
		const auto fighter = actionAnimations.find(creature);
		return fighter != actionAnimations.end() ? std::optional(fighter->second) : std::nullopt;
	}
	std::map<entt::entity, size_t> actionAnimations;
	[[nodiscard]] std::optional<creature_fight_hud::Values> GetPanel() const override { return std::nullopt; }
	void SetAngerStartsFights(bool) override {}
	[[nodiscard]] bool GetAngerStartsFights() const override { return false; }
	void SetCameraWatches(bool) override {}
	[[nodiscard]] bool GetCameraWatches() const override { return false; }
	[[nodiscard]] bool IsCameraOnFight() const override { return false; }
};

/// The fizz service: the turn and frame calls are logged; each fizz set is kept, in order
class FakeFizz final: public CreatureFizzSystemInterface, Recorder
{
public:
	using Recorder::Recorder;

	struct Set
	{
		entt::entity creature;
		float target;
		float seconds;
		bool goesForGood;

		bool operator==(const Set&) const = default;
	};
	std::vector<Set> sets;

	void SetFizz(entt::entity creature, float target, float seconds, bool goesForGood) override
	{
		sets.push_back({.creature = creature, .target = target, .seconds = seconds, .goesForGood = goesForGood});
	}
	void ProcessTurn() override { Record("fizz.ProcessTurn"); }
	void BeginCreatureTurns() override { Record("fizz.BeginCreatureTurns"); }
	void ProcessCreatureTurn(entt::entity creature) override
	{
		Record("fizz.ProcessCreatureTurn", {static_cast<float>(entt::to_integral(creature))});
	}
	void EndCreatureTurns() override { Record("fizz.EndCreatureTurns"); }
	void UpdateFrame(float seconds) override { Record("fizz.UpdateFrame", {seconds}); }
	[[nodiscard]] glm::vec2 EyeStaticScroll() const override { return glm::vec2(0.0f); }
	[[nodiscard]] float FizzOf(entt::entity) const override { return 0.0f; }
};

/// An entity as a logged number
inline float Id(entt::entity entity)
{
	return static_cast<float>(entt::to_integral(entity));
}

/// The leash service: the turn and frame calls and the leash commands are logged with their arguments; the player's
/// creature and its leash state are what the test sets
class FakeLeash final: public LeashSystemInterface, Recorder
{
public:
	using Recorder::Recorder;

	std::optional<entt::entity> playersCreature;
	/// Whether a plan forced on a creature, giving up its order, is recorded (most tests leave it out of their logs)
	bool recordOrderGivenUp {false};
	bool leashable {false};
	bool leashed {false};
	/// Whether the worn leash works
	bool works {true};
	std::optional<entt::entity> tiedTo;
	/// Whether a tie takes
	bool tieTakes {true};
	LeashType type {LeashType::None};
	LeashType picked {LeashType::None};
	/// The leashes the player's creature knows
	std::vector<LeashType> known;

	void ProcessTurn() override { Record("leash.ProcessTurn"); }
	void BeginCreatureTurns() override { Record("leash.BeginCreatureTurns"); }
	void ProcessCreatureTurn(entt::entity creature) override
	{
		Record("leash.ProcessCreatureTurn", {static_cast<float>(entt::to_integral(creature))});
	}
	void EndCreatureTurns() override { Record("leash.EndCreatureTurns"); }
	void Update(float seconds) override { Record("leash.Update", {seconds}); }
	[[nodiscard]] bool Knows(entt::entity, LeashType leash) const override
	{
		return std::ranges::find(known, leash) != known.end();
	}
	void SetKnown(entt::entity, LeashType, bool) override {}
	[[nodiscard]] bool IsLeashable(entt::entity) const override { return leashable; }
	bool SetLeashable(entt::entity, bool) override { return false; }
	void SetOwner(entt::entity, PlayerNames) override {}
	void ClaimOnArrival(entt::entity) override {}
	[[nodiscard]] creature_leash::Refusal WhyNot(PlayerNames, entt::entity, LeashType) const override
	{
		return creature_leash::Refusal::None;
	}
	[[nodiscard]] std::optional<Refused> LastRefusal(PlayerNames /*player*/) const override { return std::nullopt; }
	bool PutOn(entt::entity, LeashType) override { return false; }
	void TakeOff(entt::entity creature) override { Record("leash.TakeOff", {Id(creature)}); }
	bool Toggle(entt::entity creature) override
	{
		Record("leash.Toggle", {Id(creature)});
		return true;
	}
	/// Records the change and takes it as the picked leash; whether the creature knows it
	bool ChangeType(entt::entity creature, LeashType leash) override
	{
		Record("leash.ChangeType", {Id(creature), static_cast<float>(leash)});
		picked = leash;
		return Knows(creature, leash);
	}
	/// Records the change and takes it as the picked leash, known or not
	void SetType(entt::entity creature, LeashType leash) override
	{
		Record("leash.SetType", {Id(creature), static_cast<float>(leash)});
		picked = leash;
	}
	bool TieTo(entt::entity creature, entt::entity object) override
	{
		Record("leash.TieTo", {Id(creature), Id(object)});
		return tieTakes;
	}
	void UntieToHand(entt::entity creature) override { Record("leash.UntieToHand", {Id(creature)}); }
	void ReturnToHand(entt::entity creature) override { Record("leash.ReturnToHand", {Id(creature)}); }
	void PutInHand(entt::entity creature) override { Record("leash.PutInHand", {Id(creature)}); }
	void SwitchAtLoad(entt::entity creature, bool on) override
	{
		Record("leash.SwitchAtLoad", {Id(creature), on ? 1.0f : 0.0f});
	}
	void SetWorks(entt::entity creature, bool value) override { Record("leash.SetWorks", {Id(creature), value ? 1.0f : 0.0f}); }
	[[nodiscard]] bool Works(entt::entity) const override { return works; }
	void PullAwayFromAction(entt::entity creature) override { Record("leash.PullAwayFromAction", {Id(creature)}); }
	void WalkFoundNoWay(entt::entity creature) override { Record("leash.WalkFoundNoWay", {Id(creature)}); }
	void OrderGivenUp(entt::entity creature) override
	{
		if (recordOrderGivenUp)
		{
			Record("leash.OrderGivenUp", {Id(creature)});
		}
	}
	void ActOn(entt::entity creature, entt::entity object) override { Record("leash.ActOn", {Id(creature), Id(object)}); }
	void ActOnAndPlan(entt::entity creature, entt::entity object) override
	{
		Record("leash.ActOnAndPlan", {Id(creature), Id(object)});
	}
	void ActOnPoint(entt::entity creature, const glm::vec3& point) override
	{
		Record("leash.ActOnPoint", {Id(creature), point.x, point.y, point.z});
	}
	void SetPulledLength(entt::entity creature, float full) override { Record("leash.SetPulledLength", {Id(creature), full}); }
	void StartPull(entt::entity creature) override { Record("leash.StartPull", {Id(creature)}); }
	void EndPull(entt::entity creature) override { Record("leash.EndPull", {Id(creature)}); }
	void ConfineToHome(entt::entity, float) override {}
	void ClearConfinement(entt::entity) override {}
	void ReleaseFromHome(entt::entity, uint32_t) override {}
	void ReleaseUnleashed(entt::entity creature) override { Record("leash.ReleaseUnleashed", {Id(creature)}); }
	void SetHome(entt::entity, const glm::vec3&) override {}
	[[nodiscard]] bool FreeOfHome(entt::entity) const override { return true; }
	[[nodiscard]] creature_leash::HomeKeeping HomeKeepingOf(entt::entity) const override { return {}; }
	[[nodiscard]] bool IsLeashed(entt::entity) const override { return leashed; }
	[[nodiscard]] std::optional<entt::entity> TiedTo(entt::entity) const override { return tiedTo; }
	[[nodiscard]] LeashType TypeOf(entt::entity) const override { return type; }
	[[nodiscard]] LeashType Picked(entt::entity) const override { return picked; }
	[[nodiscard]] std::optional<entt::entity> PlayersCreature(PlayerNames) const override { return playersCreature; }
	bool PressKey(PlayerNames player, creature_leash::LeashKey key) override
	{
		Record("leash.PressKey", {static_cast<float>(player), static_cast<float>(key)});
		return true;
	}
	bool TapCreature(PlayerNames, entt::entity) override { return false; }
	bool Shake(PlayerNames player) override
	{
		Record("leash.Shake", {static_cast<float>(player)});
		return true;
	}
};
} // namespace openblack::test::creature_loop_fakes
