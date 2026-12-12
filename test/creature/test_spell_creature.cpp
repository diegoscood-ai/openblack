/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The creature miracles in the spell class tree: what each turn's event does to a creature (pure), a creature taking a
// miracle on, extending it and queueing one of the same kind, the close-down that lets a creature's spell go, the
// class's operations against the plain spell's, a turn of the spells on a creature with fake services, and the
// script native that turns a creature's spell reversion off, and the nice and nasty spells' change of a worn leash

#define LOCATOR_IMPLEMENTATIONS

#include <algorithm>
#include <iterator>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <LHVM.h>
#include <gtest/gtest.h>
#include <spdlog/sinks/null_sink.h>
#include <spdlog/spdlog.h>

#include "Audio/AudioManagerNoOp.h"
#include "Audio/Game/Banks.h"
#include "CHLApi.h"
#include "Creature/CreatureDesires.h"
#include "Creature/CreatureSpells.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureBody.h"
#include "ECS/Components/CreatureLeash.h"
#include "ECS/Components/CreatureMind.h"
#include "ECS/Components/CreatureSizeLimits.h"
#include "ECS/Components/CreatureSpells.h"
#include "ECS/Components/Player.h"
#include "ECS/Components/PlayerMagic.h"
#include "ECS/Components/Spell.h"
#include "ECS/Systems/GestureSystemInterface.h"
#include "Input/LocalPlayer.h"
#include "Magic/Core/Spell.h"
#include "Magic/MagicTables.h"
#include "Magic/Spells/SpellCreature.h"
#include "creature/CreatureSystemFakes.h"
#include "creature/CreatureSystemWorld.h"
#include "support/CreatureFakes.h"
#include "support/RestoreService.h"
#include "support/WorldSystems.h"

using namespace openblack;
using namespace openblack::creature_spells;
namespace fakes = openblack::test::creature_fakes;
using openblack::ecs::components::Creature;
using openblack::ecs::components::CreatureAnimation;
using openblack::ecs::components::CreatureMindState;
using SpellComponent = openblack::ecs::components::Spell;
using CreatureSpellsComponent = openblack::ecs::components::CreatureSpells;

namespace
{
constexpr float k_Epsilon = 1e-5f;

BodyValues Body()
{
	return {.size = 1.0f, .strength = 0.5f, .fatness = 0.5f, .alignment = 0.0f};
}

TEST(CreatureSpellApply, SizeStartsEasesHoldsAndIsPutBack)
{
	Slot slot;
	auto body = Body();
	SpellLook look;
	const auto start = Apply({.spell = Spell::Big, .event = Event::Start, .ratio = 0.0f}, slot, body, look, nullptr);
	EXPECT_FLOAT_EQ(slot.before, 1.0f);
	EXPECT_EQ(start.sound, EffectOf(Spell::Big).soundAction);
	EXPECT_FALSE(start.stopLocomotion);

	// half way to big: towards its largest, 2.4 by default
	std::ignore = Apply({.spell = Spell::Big, .event = Event::Ease, .ratio = 0.5f}, slot, body, look, nullptr);
	EXPECT_NEAR(body.size, Ease(1.0f, 2.4f, 0.5f), k_Epsilon);
	const auto hold = Apply({.spell = Spell::Big, .event = Event::Hold, .ratio = 1.0f}, slot, body, look, nullptr);
	EXPECT_EQ(hold.sound, 0);
	EXPECT_FALSE(hold.leashWorks.has_value());

	std::ignore = Apply({.spell = Spell::Big, .event = Event::Finish, .ratio = 0.0f}, slot, body, look, nullptr);
	EXPECT_FLOAT_EQ(body.size, 1.0f);
	EXPECT_FLOAT_EQ(body.strength, 0.5f);
}

TEST(CreatureSpellApply, TheSizeSpellsTakeItToItsOwnSmallestAndLargest)
{
	Slot slot;
	auto body = Body();
	body.sizeLimits = {.smallest = 0.5f, .largest = 1.5f};
	SpellLook look;
	std::ignore = Apply({.spell = Spell::Small, .event = Event::Start, .ratio = 0.0f}, slot, body, look, nullptr);
	std::ignore = Apply({.spell = Spell::Small, .event = Event::Ease, .ratio = 1.0f}, slot, body, look, nullptr);
	EXPECT_FLOAT_EQ(body.size, 0.5f);
	std::ignore = Apply({.spell = Spell::Small, .event = Event::Finish, .ratio = 0.0f}, slot, body, look, nullptr);
	EXPECT_FLOAT_EQ(body.size, 1.0f);
	std::ignore = Apply({.spell = Spell::Big, .event = Event::Start, .ratio = 0.0f}, slot, body, look, nullptr);
	std::ignore = Apply({.spell = Spell::Big, .event = Event::Ease, .ratio = 0.5f}, slot, body, look, nullptr);
	EXPECT_FLOAT_EQ(body.size, 1.25f);
}

TEST(CreatureSpellApply, FreezeStopsTheCreatureAndPausesItsMindUntilItThaws)
{
	Slot slot;
	auto body = Body();
	SpellLook look;
	DesireView mind {.desires = nullptr, .paused = false};
	const auto start = Apply({.spell = Spell::Freeze, .event = Event::Start, .ratio = 0.0f}, slot, body, look, &mind);
	EXPECT_TRUE(start.stopLocomotion);
	EXPECT_EQ(start.pauseMind, std::optional(true));
	EXPECT_TRUE(mind.paused);

	const auto ease = Apply({.spell = Spell::Freeze, .event = Event::Ease, .ratio = 0.25f}, slot, body, look, &mind);
	EXPECT_FLOAT_EQ(look.freeze, 0.25f);
	EXPECT_EQ(ease.playbackScale, std::optional(0.75f));

	const auto finish = Apply({.spell = Spell::Freeze, .event = Event::Finish, .ratio = 0.0f}, slot, body, look, &mind);
	EXPECT_FLOAT_EQ(look.freeze, 0.0f);
	EXPECT_EQ(finish.playbackScale, std::optional(1.0f));
	EXPECT_EQ(finish.pauseMind, std::optional(false));
	EXPECT_FALSE(mind.paused);
	// the body values are no freeze's
	EXPECT_FLOAT_EQ(body.size, 1.0f);
}

TEST(CreatureSpellApply, AFreezePausesAMindPausedAlreadyAndItsThawStartsItAgain)
{
	Slot slot;
	auto body = Body();
	SpellLook look;
	DesireView mind {.desires = nullptr, .paused = true};
	const auto start = Apply({.spell = Spell::Freeze, .event = Event::Start, .ratio = 0.0f}, slot, body, look, &mind);
	EXPECT_EQ(start.pauseMind, std::optional(true));
	EXPECT_TRUE(mind.paused);
	const auto finish = Apply({.spell = Spell::Freeze, .event = Event::Finish, .ratio = 0.0f}, slot, body, look, &mind);
	EXPECT_EQ(finish.pauseMind, std::optional(false));
	EXPECT_FALSE(mind.paused);
}

TEST(CreatureSpellApply, AFreezeOnACreatureWithoutAMindStillStopsIt)
{
	Slot slot;
	auto body = Body();
	SpellLook look;
	const auto start = Apply({.spell = Spell::Freeze, .event = Event::Start, .ratio = 0.0f}, slot, body, look, nullptr);
	EXPECT_TRUE(start.stopLocomotion);
	EXPECT_FALSE(start.pauseMind.has_value());
	const auto finish = Apply({.spell = Spell::Freeze, .event = Event::Finish, .ratio = 0.0f}, slot, body, look, nullptr);
	EXPECT_FALSE(finish.pauseMind.has_value());
}

TEST(CreatureSpellApply, InvisibleFizzesOutAndBack)
{
	Slot slot;
	auto body = Body();
	SpellLook look;
	std::ignore = Apply({.spell = Spell::Invisible, .event = Event::Start, .ratio = 0.0f}, slot, body, look, nullptr);
	EXPECT_TRUE(look.invisible);
	std::ignore = Apply({.spell = Spell::Invisible, .event = Event::Ease, .ratio = 1.0f}, slot, body, look, nullptr);
	EXPECT_FLOAT_EQ(look.fizz, k_InvisibleFizz);
	std::ignore = Apply({.spell = Spell::Invisible, .event = Event::Finish, .ratio = 0.0f}, slot, body, look, nullptr);
	EXPECT_FALSE(look.invisible);
	EXPECT_FLOAT_EQ(look.fizz, 0.0f);
}

TEST(CreatureSpellApply, ItchyShakesTheLeashOffAndWantsOnlyToScratchEveryTurnItHolds)
{
	Slot slot;
	auto body = Body();
	SpellLook look;
	const auto hold = Apply({.spell = Spell::Itchy, .event = Event::Hold, .ratio = 1.0f}, slot, body, look, nullptr);
	EXPECT_TRUE(hold.leashOff);
	EXPECT_EQ(hold.dominant, std::optional(creature_desires::Desire::Scratch));
	EXPECT_FALSE(hold.leashWorks.has_value());
	const auto finish = Apply({.spell = Spell::Itchy, .event = Event::Finish, .ratio = 0.0f}, slot, body, look, nullptr);
	EXPECT_FALSE(finish.leashWorks.has_value());
}

TEST(CreatureSpellApply, FreezingOrAMoodStartingStopsWhatItWasDoingOnlyAMoodNotUnderAScript)
{
	using creature_spells::Abandon;
	const auto start = [](Spell spell) {
		Slot slot;
		auto body = Body();
		SpellLook look;
		return Apply({.spell = spell, .event = Event::Start, .ratio = 0.0f}, slot, body, look, nullptr).abandon;
	};
	EXPECT_EQ(start(Spell::Freeze), Abandon::Always);
	EXPECT_EQ(start(Spell::Nice), Abandon::UnlessScripted);
	EXPECT_EQ(start(Spell::Nasty), Abandon::UnlessScripted);
	EXPECT_EQ(start(Spell::Itchy), Abandon::UnlessScripted);
	// the need spells, the body's and the others go on with what it does
	EXPECT_EQ(start(Spell::Hungry), Abandon::Never);
	EXPECT_EQ(start(Spell::Big), Abandon::Never);
	EXPECT_EQ(start(Spell::Invisible), Abandon::Never);
}

TEST(CreatureSpellApply, AMoodSpellsDesireIsWantedMostThenLeast)
{
	creature_desires::Desires desires;
	for (auto& desire : desires.desires)
	{
		desire.activated = false;
	}
	auto& compassion = desires[creature_desires::Desire::Compassion];
	compassion.max = 0.9f;
	auto& other = desires[creature_desires::Desire::Hunger];
	other.activated = true;
	other.value = 0.39f;
	DesireView mind {.desires = &desires, .paused = false};
	Slot slot;
	auto body = Body();
	SpellLook look;

	// It starts: the desire is activated and asked to be dominant, and a leash becomes the leash of compassion
	const auto start = Apply({.spell = Spell::Nice, .event = Event::Start, .ratio = 0.0f}, slot, body, look, &mind);
	EXPECT_TRUE(compassion.activated);
	EXPECT_EQ(start.dominant, std::optional(creature_desires::Desire::Compassion));
	EXPECT_EQ(start.leashType, std::optional(LeashType::Good));
	EXPECT_FLOAT_EQ(slot.before, 0.0f);
	EXPECT_EQ(Apply({.spell = Spell::Nasty, .event = Event::Start, .ratio = 0.0f}, slot, body, look, &mind).leashType,
	          std::optional(LeashType::Evil));
	slot.before = 0.0f;
	// the nasty spell's anger, activated at nothing, is let go of again, so that it is not the weakest desire
	desires[creature_desires::Desire::Anger].activated = false;

	// Holding, it no longer tops the desire up
	compassion.value = 0.2f;
	const auto hold = Apply({.spell = Spell::Nice, .event = Event::Hold, .ratio = 1.0f}, slot, body, look, &mind);
	EXPECT_FLOAT_EQ(compassion.value, 0.2f);
	EXPECT_FALSE(hold.dominant.has_value());

	std::ignore = Apply({.spell = Spell::Nice, .event = Event::Ease, .ratio = 0.5f}, slot, body, look, &mind);
	EXPECT_NEAR(body.alignment, 0.5f * k_NiceAlignment, k_Epsilon);

	// Finishing, it wants the desire below the weakest active one, itself included
	std::ignore = Apply({.spell = Spell::Nice, .event = Event::Finish, .ratio = 0.0f}, slot, body, look, &mind);
	EXPECT_FLOAT_EQ(body.alignment, 0.0f);
	EXPECT_FLOAT_EQ(compassion.value, 0.2f / k_LeastDominantFactor);
}

/// A recording audio service: the creature spells' sounds
class RecordingAudio final: public audio::AudioManagerNoOp
{
public:
	struct Played
	{
		audio::Owner owner;
		audio::AnimKey key;
		audio::BankId bank;
		float distance;
		bool track;
	};
	std::vector<Played> played;

	audio::Channel PlayAnimationEffect(audio::Owner owner, float distance, const audio::AnimKey& key, audio::AnimAction,
	                                   audio::BankId bank, bool track, float, float) override
	{
		played.push_back({owner, key, bank, distance, track});
		return 1;
	}
};

/// The gestures: each wipe of the hand's path notes the desire the creature then has dominant
class DominantAtWipe final: public ecs::systems::GestureSystemInterface
{
public:
	entt::entity creature {entt::null};
	std::vector<std::optional<creature_desires::Desire>> wipes;
	std::vector<ecs::systems::GestureEvent> TakeEvents() override { return {}; }
	void Inject(const ecs::systems::GestureEvent& /*event*/) override {}
	void Reset() override {}
	void Update(const Frame& /*frame*/) override {}
	void ForgetPath() override
	{
		const auto& registry = std::as_const(test::creature_world::World::Registry());
		wipes.push_back(registry.Get<const CreatureMindState>(creature).dominantDesire.desire);
	}
	[[nodiscard]] float GetScreenAspect() const override { return 1.0f; }
	[[nodiscard]] float GetCircleSecondsLeft() const override { return 0.0f; }
	[[nodiscard]] bool IsGesturing() const override { return false; }
	[[nodiscard]] bool IsLeashPickerOpen() const override { return false; }
};

class SpellCreatureTest: public ::testing::Test
{
protected:
	/// A creature miracle entity, as AllocSpell makes one, of a creature spell class
	static entt::entity Miracle(MagicType type, float duration)
	{
		auto& registry = test::creature_world::World::Registry();
		const auto spell = registry.Create();
		registry.Assign<SpellComponent>(
		    spell, SpellComponent {.magicType = type, .spellClass = magic::SpellClass::Creature, .duration = duration});
		return spell;
	}

	// the world lists the spell classes reach (the flock miracles' species dying needs the animals' shared state),
	// reset after the registry as the game's shutdown does
	const test::ScopedWorldSystems _worldSystems;
	test::creature_world::World _world;
};

TEST_F(SpellCreatureTest, TheClassRunsAsThePlainSpellButForItsTurnTheCastOnAnObjectItsSeedAndTheCloseDown)
{
	const auto& creature = magic::OpsOf(magic::SpellClass::Creature);
	const auto& general = magic::OpsOf(magic::SpellClass::General);
	EXPECT_EQ(creature.initWithPos, general.initWithPos);
	// its turn is the plain one, then the hand's pour onto its creature
	EXPECT_NE(creature.process, general.process);
	EXPECT_EQ(creature.spellEvent, general.spellEvent);
	EXPECT_EQ(creature.costToMaintain, general.costToMaintain);
	EXPECT_EQ(creature.toBeDeleted, general.toBeDeleted);
	EXPECT_EQ(creature.hasEnoughChantsForRecast, general.hasEnoughChantsForRecast);
	EXPECT_EQ(creature.particleType, general.particleType);
	EXPECT_EQ(creature.maxObjectsToCreate, general.maxObjectsToCreate);
	EXPECT_NE(creature.initWithObject, general.initWithObject);
	EXPECT_EQ(general.processSpellSeed, nullptr);
	EXPECT_NE(creature.processSpellSeed, nullptr);
	EXPECT_NE(creature.closeDown, general.closeDown);
}

TEST(SpellCreatureSeed, TheHandLetsGoOfTheSeedOnlyOnceTheMiracleIsOlderThanFourSeconds)
{
	using magic::spell_creature::LetsGoOfSeed;
	EXPECT_FALSE(LetsGoOfSeed(true, 0.0f, true));
	EXPECT_FALSE(LetsGoOfSeed(true, magic::spell_creature::k_SeedInHandSeconds, true));
	EXPECT_TRUE(LetsGoOfSeed(true, 4.1f, true));
	// no seed, or a seed the hand no longer holds
	EXPECT_FALSE(LetsGoOfSeed(false, 4.1f, true));
	EXPECT_FALSE(LetsGoOfSeed(true, 4.1f, false));
}

TEST(SpellCreatureSeed, TheCastersHandPoursOntoTheCreatureOnceRaisedByFourTenthsOfItsHeightAndTippedOneRadian)
{
	using magic::spell_creature::HandPourOnto;
	// a creature 30 tall (size 2): four seconds, raised by 12, tipped by one radian, not again
	const auto pour = HandPourOnto(false, true, true, true, true, 30.0f);
	ASSERT_TRUE(pour.has_value());
	EXPECT_FLOAT_EQ(pour->totalTime, 4.0f);
	EXPECT_FLOAT_EQ(pour->heightToRaise, 30.0f * 0.4f);
	EXPECT_FLOAT_EQ(pour->angleToRaise, 1.0f);
	EXPECT_FALSE(pour->loops);
	// once only; not cast on a creature, no seed, another player's cast, or a seed the hand no longer holds: none
	EXPECT_FALSE(HandPourOnto(true, true, true, true, true, 30.0f).has_value());
	EXPECT_FALSE(HandPourOnto(false, false, true, true, true, 30.0f).has_value());
	EXPECT_FALSE(HandPourOnto(false, true, false, true, true, 30.0f).has_value());
	EXPECT_FALSE(HandPourOnto(false, true, true, false, true, 30.0f).has_value());
	EXPECT_FALSE(HandPourOnto(false, true, true, true, false, 30.0f).has_value());
}

TEST_F(SpellCreatureTest, TheHandLetsGoOfTheMiraclesSeedOnceTheMiracleIsOlderThanFourSeconds)
{
	const test::RestoreService<Locator::handSystem> restoreHand;
	auto& hand = static_cast<fakes::FakeHand&>(Locator::handSystem::emplace<fakes::FakeHand>());
	auto& registry = test::creature_world::World::Registry();
	const auto seed = registry.Create();
	const auto spell = Miracle(MagicType::CreatureSpellBig, 30.0f);
	hand.held = seed;
	const auto& step = magic::OpsOf(magic::SpellClass::Creature).processSpellSeed;
	ASSERT_NE(step, nullptr);

	// four seconds old: the seed stays in the hand
	registry.Get<SpellComponent>(spell).seed = seed;
	registry.Get<SpellComponent>(spell).age = magic::spell_creature::k_SeedInHandSeconds;
	EXPECT_EQ(step(spell), 1);
	EXPECT_EQ(hand.held, std::optional(seed));

	// older: the hand lets go of it
	registry.Get<SpellComponent>(spell).seed = seed;
	registry.Get<SpellComponent>(spell).age = 4.1f;
	EXPECT_EQ(step(spell), 1);
	EXPECT_FALSE(hand.held.has_value());

	// a seed the hand no longer holds is not let go of again, and another held thing stays
	const auto other = registry.Create();
	hand.held = other;
	registry.Get<SpellComponent>(spell).seed = seed;
	EXPECT_EQ(step(spell), 1);
	EXPECT_EQ(hand.held, std::optional(other));
}

TEST_F(SpellCreatureTest, ACreatureTakesTheMiracleOnForItsTimeAndTheMiracleNoLongerRunsOut)
{
	const auto creature = test::creature_world::World::MakeCreature();
	const auto miracle = Miracle(MagicType::CreatureSpellFreeze, 2.0f);
	auto& registry = test::creature_world::World::Registry();

	magic::spell_creature::Receive(creature, miracle);

	ASSERT_TRUE(std::as_const(registry).AllOf<CreatureSpellsComponent>(creature));
	const auto& slot = registry.Get<CreatureSpellsComponent>(creature).spells[Spell::Freeze];
	EXPECT_EQ(slot.phase, Phase::Waiting);
	// no player: a tribal power of 1, 2 s of 10 turns each
	EXPECT_EQ(slot.holdTurns, TurnsOf(2.0f * magic::GetTribalPower(miracle), 10.0f));
	EXPECT_EQ(slot.miracle, miracle);
	EXPECT_LT(registry.Get<SpellComponent>(miracle).duration, 0.0f);
}

TEST_F(SpellCreatureTest, ACreatureTakesTheMiracleOnForItsTimeTimesItsCastersPowerOfTheMiraclesTribes)
{
	// the caster's Japanese power is three, its Greek power two; freeze draws on the Japanese only
	const auto player = test::creature_world::World::Registry().Create();
	auto& registry = test::creature_world::World::Registry();
	registry.Assign<ecs::components::Player>(player, PlayerNames::PLAYER_ONE);
	auto& powers = registry.Assign<ecs::components::PlayerMagic>(player).tribalPower;
	powers.at(static_cast<size_t>(Tribe::JAPANESE)) = 3.0f;
	powers.at(static_cast<size_t>(Tribe::GREEK)) = 2.0f;
	auto& row = _world.Info().magicEffect.at(static_cast<size_t>(MagicType::CreatureSpellFreeze));
	row.useTribalPowerMultiplier.fill(0);
	row.useTribalPowerMultiplier.at(static_cast<size_t>(Tribe::JAPANESE)) = 1;
	const auto creature = test::creature_world::World::MakeCreature();
	const auto miracle = Miracle(MagicType::CreatureSpellFreeze, 2.0f);
	auto& cast = registry.Get<SpellComponent>(miracle);
	cast.player = PlayerNames::PLAYER_ONE;
	cast.hasPlayer = true;

	magic::spell_creature::Receive(creature, miracle);

	// 2 s times three, of 10 turns each
	EXPECT_EQ(registry.Get<CreatureSpellsComponent>(creature).spells[Spell::Freeze].holdTurns, TurnsOf(6.0f, 10.0f));
}

TEST_F(SpellCreatureTest, AnythingButACreatureOrACreatureMiracleTakesNothing)
{
	auto& registry = test::creature_world::World::Registry();
	const auto rock = registry.Create();
	const auto miracle = Miracle(MagicType::CreatureSpellFreeze, 2.0f);
	magic::spell_creature::Receive(rock, miracle);
	EXPECT_FALSE(std::as_const(registry).AllOf<CreatureSpellsComponent>(rock));
	EXPECT_FLOAT_EQ(registry.Get<SpellComponent>(miracle).duration, 2.0f);

	const auto creature = test::creature_world::World::MakeCreature();
	const auto fireball = Miracle(MagicType::Fireball, 2.0f);
	magic::spell_creature::Receive(creature, fireball);
	EXPECT_FALSE(std::as_const(registry).AllOf<CreatureSpellsComponent>(creature));
}

TEST_F(SpellCreatureTest, CastAtAnythingButACreatureTheMiracleFails)
{
	auto& registry = test::creature_world::World::Registry();
	const auto creature = test::creature_world::World::MakeCreature();
	EXPECT_TRUE(magic::spell_creature::TakesCastOnObject(creature));
	const auto rock = registry.Create();
	EXPECT_FALSE(magic::spell_creature::TakesCastOnObject(rock));
	registry.Destroy(rock);
	EXPECT_FALSE(magic::spell_creature::TakesCastOnObject(rock));
	EXPECT_FALSE(magic::spell_creature::TakesCastOnObject(entt::null));
}

TEST_F(SpellCreatureTest, AScriptTurnsReversionOffForACreatureOnly)
{
	auto& registry = test::creature_world::World::Registry();
	const auto rock = registry.Create();
	EXPECT_FALSE(magic::spell_creature::SetReversion(rock, false));
	EXPECT_FALSE(std::as_const(registry).AllOf<CreatureSpellsComponent>(rock));

	// A creature with no spell on it yet keeps the flag for those to come
	const auto creature = test::creature_world::World::MakeCreature();
	EXPECT_TRUE(magic::spell_creature::SetReversion(creature, false));
	ASSERT_TRUE(std::as_const(registry).AllOf<CreatureSpellsComponent>(creature));
	EXPECT_FALSE(registry.Get<CreatureSpellsComponent>(creature).spells.reversion);
	const auto miracle = Miracle(MagicType::CreatureSpellFreeze, 2.0f);
	magic::spell_creature::Receive(creature, miracle);
	EXPECT_FALSE(registry.Get<CreatureSpellsComponent>(creature).spells.reversion);

	EXPECT_TRUE(magic::spell_creature::SetReversion(creature, true));
	EXPECT_TRUE(registry.Get<CreatureSpellsComponent>(creature).spells.reversion);
}

TEST_F(SpellCreatureTest, TheReversionNativePopsTheCreatureThenTheFlag)
{
	// the native logs its errors to the scripts' logger: a null sink, as the other script tests
	if (!spdlog::get("scripting"))
	{
		spdlog::create<spdlog::sinks::null_sink_mt>("scripting");
	}
	const test::RestoreService<Locator::vm> restoreVm;
	auto& vm = Locator::vm::emplace<lhvm::LHVM>();
	chlapi::CHLApi api;
	const auto& table = api.GetFunctionsTable();
	const auto native = std::ranges::find_if(
	    table, [](const lhvm::NativeFunction& f) { return std::string_view(f.name) == "CREATURE_SPELL_REVERSION"; });
	ASSERT_NE(native, table.end());
	EXPECT_EQ(native->stackIn, 2);
	EXPECT_EQ(native->stackOut, 0u);
	// a value under the native's two, which it must leave there
	vm.Pushi(77);
	const auto call = [&vm, &native](uint32_t object, int32_t flag) {
		// the script pushes the flag first, so the creature is on top
		vm.Pushi(flag);
		vm.Pusho(object);
		native->impl();
	};

	auto& registry = test::creature_world::World::Registry();
	const auto& lookup = std::as_const(registry);
	// a script's object 0 is no thing, so the first entity is not one the test names
	std::ignore = registry.Create();
	const auto rock = registry.Create();
	const auto creature = test::creature_world::World::MakeCreature();
	const auto id = static_cast<uint32_t>(entt::to_integral(creature));
	const auto rockId = static_cast<uint32_t>(entt::to_integral(rock));
	ASSERT_NE(id, 0u);
	ASSERT_NE(rockId, 0u);

	// popped the other way round, the flag 0 would be read as no thing and nothing would change
	call(id, 0);
	ASSERT_TRUE(lookup.AllOf<CreatureSpellsComponent>(creature));
	EXPECT_FALSE(registry.Get<CreatureSpellsComponent>(creature).spells.reversion);
	// any flag but 0 turns it back on
	call(id, 2);
	EXPECT_TRUE(registry.Get<CreatureSpellsComponent>(creature).spells.reversion);

	// no thing, or anything but a creature: nothing changes, and both values are popped
	call(id, 0);
	call(0, 1);
	EXPECT_FALSE(registry.Get<CreatureSpellsComponent>(creature).spells.reversion);
	call(rockId, 1);
	EXPECT_FALSE(lookup.AllOf<CreatureSpellsComponent>(rock));
	EXPECT_FALSE(registry.Get<CreatureSpellsComponent>(creature).spells.reversion);
	EXPECT_EQ(vm.Pop().intVal, 77);
}

TEST_F(SpellCreatureTest, CastAgainItIsExtendedAndTheFirstMiracleIsClosedDown)
{
	const auto creature = test::creature_world::World::MakeCreature();
	const auto first = Miracle(MagicType::CreatureSpellFreeze, 1.0f);
	const auto second = Miracle(MagicType::CreatureSpellFreeze, 1.0f);
	auto& registry = test::creature_world::World::Registry();
	magic::spell_creature::Receive(creature, first);
	magic::spell_creature::Receive(creature, second);

	const auto& slot = registry.Get<CreatureSpellsComponent>(creature).spells[Spell::Freeze];
	EXPECT_EQ(slot.holdTurns, 20);
	EXPECT_EQ(slot.miracle, second);
	EXPECT_TRUE(registry.Get<SpellComponent>(first).closedDown);
	EXPECT_FALSE(registry.Get<SpellComponent>(second).closedDown);
}

TEST_F(SpellCreatureTest, OneOfTheSameKindWaitsForTheFirstToFinish)
{
	const auto creature = test::creature_world::World::MakeCreature();
	const auto small = Miracle(MagicType::CreatureSpellSmall, 1.0f);
	const auto big = Miracle(MagicType::CreatureSpellBig, 1.0f);
	auto& registry = test::creature_world::World::Registry();
	magic::spell_creature::Receive(creature, small);
	magic::spell_creature::Receive(creature, big);

	const auto& spells = registry.Get<CreatureSpellsComponent>(creature).spells;
	ASSERT_EQ(spells.waiting.size(), 1u);
	EXPECT_EQ(spells.waiting.front().spell, Spell::Big);
	EXPECT_EQ(spells.waiting.front().miracle, big);
	EXPECT_EQ(spells[Spell::Big].phase, Phase::Off);
	EXPECT_FALSE(registry.Get<SpellComponent>(small).closedDown);
}

TEST_F(SpellCreatureTest, ClosingTheMiracleDownLetsTheCreaturesSpellGoOfIt)
{
	const auto creature = test::creature_world::World::MakeCreature();
	const auto small = Miracle(MagicType::CreatureSpellSmall, 1.0f);
	const auto big = Miracle(MagicType::CreatureSpellBig, 1.0f);
	auto& registry = test::creature_world::World::Registry();
	magic::spell_creature::Receive(creature, small);
	magic::spell_creature::Receive(creature, big);

	magic::OpsOf(magic::SpellClass::Creature).closeDown(small);
	magic::OpsOf(magic::SpellClass::Creature).closeDown(big);

	EXPECT_TRUE(registry.Get<SpellComponent>(small).closedDown);
	const auto& spells = registry.Get<CreatureSpellsComponent>(creature).spells;
	EXPECT_EQ(spells[Spell::Small].miracle, entt::entity {entt::null});
	ASSERT_EQ(spells.waiting.size(), 1u);
	EXPECT_EQ(spells.waiting.front().miracle, entt::entity {entt::null});
	// the spell itself runs its course
	EXPECT_NE(spells[Spell::Small].phase, Phase::Off);
}

TEST_F(SpellCreatureTest, ATurnOfAFreezeStopsTheCreaturePausesItsMindAndSoundsFromTheSpellsBank)
{
	const test::RestoreService<Locator::creatureLocomotionSystem> restoreLocomotion;
	auto& locomotion = static_cast<fakes::FakeLocomotion&>(Locator::creatureLocomotionSystem::emplace<fakes::FakeLocomotion>());
	const test::RestoreService<Locator::creatureMindSystem> restoreMind;
	auto& minds = static_cast<fakes::FakeMind&>(Locator::creatureMindSystem::emplace<fakes::FakeMind>());
	const test::RestoreService<Locator::audio> restoreAudio;
	auto& audio = static_cast<RecordingAudio&>(Locator::audio::emplace<RecordingAudio>());
	const auto creature = test::creature_world::World::MakeCreature();
	auto& registry = test::creature_world::World::Registry();
	ASSERT_TRUE(std::as_const(registry).AllOf<CreatureMindState>(creature));
	magic::spell_creature::Receive(creature, Miracle(MagicType::CreatureSpellFreeze, 2.0f));

	// it waits two seconds, ten turns each, before it starts
	for (int turn = 0; turn < creature_spells::StartDelayTurns(10.0f); ++turn)
	{
		magic::spell_creature::ProcessTurn();
	}
	EXPECT_TRUE(locomotion.stopped.empty());
	EXPECT_TRUE(minds.abandoned.empty());
	EXPECT_FALSE(registry.Get<CreatureMindState>(creature).paused);
	EXPECT_TRUE(audio.played.empty());
	magic::spell_creature::ProcessTurn();

	// what it was doing is given up as it starts
	ASSERT_EQ(minds.abandoned.size(), 1u);
	EXPECT_EQ(minds.abandoned.front(), creature);

	const auto& stopped = locomotion.stopped;
	ASSERT_EQ(stopped.size(), 1u);
	EXPECT_EQ(stopped.front(), creature);
	// a walk braking to a stop, as the freeze's start stops it
	EXPECT_EQ(locomotion.braked, (std::vector<entt::entity> {creature}));
	EXPECT_TRUE(registry.Get<CreatureMindState>(creature).paused);
	ASSERT_EQ(audio.played.size(), 1u);
	EXPECT_EQ(audio.played.front().owner.thing, creature);
	EXPECT_EQ(audio.played.front().key[4], EffectOf(Spell::Freeze).soundAction);
	// from the spells' bank, at no distance, wherever the listener is
	EXPECT_EQ(audio.played.front().bank, audio::Bank(audio::SfxBank::Spells));
	EXPECT_FLOAT_EQ(audio.played.front().distance, 0.0f);
	// following the creature, so the audio's turn stops it once the camera is at or past its hearing range
	EXPECT_TRUE(audio.played.front().track);
}

TEST_F(SpellCreatureTest, BigTakesTheCreatureToTheLargestAScriptGaveIt)
{
	const auto creature = test::creature_world::World::MakeCreature();
	auto& registry = test::creature_world::World::Registry();
	registry.Get<Creature>(creature).size = 1.0f;
	registry.Assign<ecs::components::CreatureSizeLimits>(
	    creature, ecs::components::CreatureSizeLimits {.limits = {.smallest = 0.2f, .largest = 1.5f}});
	// big eases in over a second
	auto& row = _world.Info().magicCreatureSpell.at(static_cast<size_t>(Spell::Big));
	row.startTransitionDuration = 1.0f;
	ASSERT_EQ(magic::GetMagicInfoAs<GMagicCreatureSpellInfo>(_world.Info(), MagicType::CreatureSpellBig), &row);
	magic::spell_creature::Receive(creature, Miracle(MagicType::CreatureSpellBig, 2.0f));

	// two seconds' wait and its start, then the second of easing in, at ten turns a second
	const int toStart = creature_spells::StartDelayTurns(10.0f) + 1;
	for (int turn = 0; turn < toStart; ++turn)
	{
		magic::spell_creature::ProcessTurn();
	}
	EXPECT_FLOAT_EQ(registry.Get<Creature>(creature).size, 1.0f);
	for (int turn = 0; turn < 10; ++turn)
	{
		magic::spell_creature::ProcessTurn();
	}
	EXPECT_FLOAT_EQ(registry.Get<Creature>(creature).size, 1.5f);
	EXPECT_EQ(registry.Get<CreatureSpellsComponent>(creature).spells[Spell::Big].before, 1.0f);
}

TEST_F(SpellCreatureTest, InvisibleSetsTheOneFizzACreatureIsCarriedHomeInToo)
{
	test::creature_loop_fakes::CallLog log;
	const test::RestoreService<Locator::creatureFizzSystem> restoreFizz;
	auto& fizz = static_cast<test::creature_loop_fakes::FakeFizz&>(
	    Locator::creatureFizzSystem::emplace<test::creature_loop_fakes::FakeFizz>(log));
	const auto creature = test::creature_world::World::MakeCreature();
	auto& registry = test::creature_world::World::Registry();
	// it eases in over a second
	auto& row = _world.Info().magicCreatureSpell.at(static_cast<size_t>(Spell::Invisible));
	row.startTransitionDuration = 1.0f;
	ASSERT_EQ(magic::GetMagicInfoAs<GMagicCreatureSpellInfo>(_world.Info(), MagicType::CreatureSpellInvisible), &row);
	magic::spell_creature::Receive(creature, Miracle(MagicType::CreatureSpellInvisible, 2.0f));

	// its start sets the fizz to full sight at once, which cuts a fade it is in short
	const int toStart = creature_spells::StartDelayTurns(10.0f) + 1;
	for (int turn = 0; turn < toStart; ++turn)
	{
		magic::spell_creature::ProcessTurn();
	}
	using Set = test::creature_loop_fakes::FakeFizz::Set;
	ASSERT_EQ(fizz.sets.size(), 1u);
	EXPECT_EQ(fizz.sets.back(), (Set {.creature = creature, .target = 0.0f, .seconds = 0.0f, .goesForGood = false}));
	// each turn of its ease, three quarters of the way out by how far it has eased, at once
	for (int turn = 0; turn < 10; ++turn)
	{
		magic::spell_creature::ProcessTurn();
	}
	ASSERT_GT(fizz.sets.size(), 1u);
	for (const auto& set : fizz.sets)
	{
		EXPECT_EQ(set.creature, creature);
		EXPECT_EQ(set.seconds, 0.0f);
		EXPECT_FALSE(set.goesForGood);
	}
	EXPECT_FLOAT_EQ(fizz.sets.back().target, k_InvisibleFizz);
	// the fizz service draws it: the spell no longer writes the drawn fizz itself
	EXPECT_EQ(registry.Get<CreatureSpellsComponent>(creature).fizz, 0.0f);
}

TEST_F(SpellCreatureTest, OnALeashNiceAndNastySetTheLeashKnownOrNotAfterTheirMoodWipingTheLocalPath)
{
	test::creature_loop_fakes::CallLog log;
	const test::RestoreService<Locator::leashSystem> restoreLeash;
	auto& leash = static_cast<test::creature_loop_fakes::FakeLeash&>(
	    Locator::leashSystem::emplace<test::creature_loop_fakes::FakeLeash>(log));
	const test::RestoreService<Locator::gestureSystem> restoreGestures;
	auto& gestures = static_cast<DominantAtWipe&>(Locator::gestureSystem::emplace<DominantAtWipe>());
	// both creatures wear a leash and know none
	leash.leashed = true;
	const auto local = creature::LocalPlayer();
	const auto other = local == PlayerNames::PLAYER_ONE ? PlayerNames::PLAYER_TWO : PlayerNames::PLAYER_ONE;
	const auto nice = test::creature_world::World::MakeCreature(glm::vec3(100.0f, 0.0f, 100.0f), local);
	const auto nasty = test::creature_world::World::MakeCreature(glm::vec3(200.0f, 0.0f, 100.0f), other);
	auto& registry = test::creature_world::World::Registry();
	ASSERT_TRUE(registry.Get<const CreatureMindState>(nice).desires.has_value());
	gestures.creature = nice;
	magic::spell_creature::Receive(nice, Miracle(MagicType::CreatureSpellCompassion, 2.0f));
	magic::spell_creature::Receive(nasty, Miracle(MagicType::CreatureSpellAngry, 2.0f));

	const int toStart = creature_spells::StartDelayTurns(10.0f) + 1;
	for (int turn = 0; turn < toStart; ++turn)
	{
		magic::spell_creature::ProcessTurn();
	}
	// the leash becomes the compassion leash for the nice spell and the aggression leash for the nasty one, with no test
	// that the creature knows it
	std::vector<test::creature_loop_fakes::Call> changes;
	std::ranges::copy_if(log, std::back_inserter(changes),
	                     [](const auto& call) { return call.name == "leash.SetType" || call.name == "leash.ChangeType"; });
	ASSERT_EQ(changes.size(), 2u);
	const auto changeOf = [&changes](entt::entity creature) {
		return std::ranges::find_if(
		    changes, [creature](const auto& call) { return call.args.at(0) == test::creature_loop_fakes::Id(creature); });
	};
	ASSERT_NE(changeOf(nice), changes.end());
	EXPECT_EQ(changeOf(nice)->name, "leash.SetType");
	EXPECT_EQ(changeOf(nice)->args.at(1), static_cast<float>(LeashType::Good));
	ASSERT_NE(changeOf(nasty), changes.end());
	EXPECT_EQ(changeOf(nasty)->name, "leash.SetType");
	EXPECT_EQ(changeOf(nasty)->args.at(1), static_cast<float>(LeashType::Evil));
	// only the local player's creature wipes the hand's path, and only once the spell's own mood is set, so the leash's
	// mood comes last
	ASSERT_EQ(gestures.wipes.size(), 1u);
	EXPECT_EQ(gestures.wipes.front(), creature_desires::Desire::Compassion);
}
TEST_F(SpellCreatureTest, AMoodOrANeedSpellStartingHoldsDownEveryOtherDesireAndTheBodysNeedsForTwentyThousandSeconds)
{
	const auto kind = test::creature_world::World::MakeCreature(glm::vec3(100.0f, 0.0f, 100.0f));
	const auto hungry = test::creature_world::World::MakeCreature(glm::vec3(200.0f, 0.0f, 100.0f));
	auto& registry = test::creature_world::World::Registry();
	ASSERT_TRUE(registry.Get<const CreatureMindState>(kind).desires.has_value());
	ASSERT_TRUE(registry.Get<const CreatureMindState>(hungry).desires.has_value());
	magic::spell_creature::Receive(kind, Miracle(MagicType::CreatureSpellCompassion, 2.0f));
	magic::spell_creature::Receive(hungry, Miracle(MagicType::CreatureSpellHungry, 2.0f));

	const int toStart = creature_spells::StartDelayTurns(10.0f) + 1;
	for (int turn = 0; turn < toStart; ++turn)
	{
		magic::spell_creature::ProcessTurn();
	}
	using creature_desires::Desire;
	for (const auto& [creature, desire] : {std::pair {kind, Desire::Compassion}, std::pair {hungry, Desire::Hunger}})
	{
		const auto& mind = registry.Get<const CreatureMindState>(creature);
		ASSERT_TRUE(mind.dominantDesire.desire.has_value());
		EXPECT_EQ(*mind.dominantDesire.desire, desire);
		EXPECT_EQ(mind.dominantDesire.seconds, 20000u);
		// the body's needs are held down too
		EXPECT_TRUE(mind.dominantDesire.needsToo);
		const auto& desires = *mind.desires;
		EXPECT_EQ(desires[desire].value, desires[desire].max);
		EXPECT_EQ(desires[desire].suppressedTurns, 0u);
		EXPECT_GT(desires[Desire::Curiosity].suppressedTurns, 0u);
		EXPECT_GT(desires[Desire::Water].suppressedTurns, 0u);
	}
	EXPECT_GT((*registry.Get<const CreatureMindState>(kind).desires)[Desire::Hunger].suppressedTurns, 0u);
}

TEST(CreatureSpellApply, OnlyTheMoodsAndTheItchLetGoOfTheirHoldAsTheyEnd)
{
	const auto finish = [](Spell spell) {
		Slot slot;
		auto body = Body();
		SpellLook look;
		return Apply({.spell = spell, .event = Event::Finish, .ratio = 0.0f}, slot, body, look, nullptr).releaseDominant;
	};
	EXPECT_TRUE(finish(Spell::Nice));
	EXPECT_TRUE(finish(Spell::Nasty));
	EXPECT_TRUE(finish(Spell::Itchy));
	// the need spells' hold stays until its time runs out
	for (const auto spell : {Spell::Hungry, Spell::Frightened, Spell::Tired, Spell::Ill, Spell::Thirsty, Spell::Big})
	{
		EXPECT_FALSE(finish(spell));
	}
	// nor does a mood's start or hold let go
	Slot slot;
	auto body = Body();
	SpellLook look;
	EXPECT_FALSE(
	    Apply({.spell = Spell::Nice, .event = Event::Start, .ratio = 0.0f}, slot, body, look, nullptr).releaseDominant);
	EXPECT_FALSE(
	    Apply({.spell = Spell::Itchy, .event = Event::Hold, .ratio = 1.0f}, slot, body, look, nullptr).releaseDominant);
}

TEST_F(SpellCreatureTest, AMoodsEndLetsTheOtherDesiresGoOnlyWithNoPlayerOrOnTheLearningLeash)
{
	using creature_desires::Desire;
	using ecs::components::CreatureLeash;
	auto& registry = test::creature_world::World::Registry();
	// no player; a player's creature with no leash on and the learning leash last picked; one wearing the compassion
	// leash; one with none on and the aggression leash last picked
	const auto wild = test::creature_world::World::MakeCreature(glm::vec3(100.0f, 0.0f, 100.0f), PlayerNames::NEUTRAL);
	const auto learning = test::creature_world::World::MakeCreature(glm::vec3(200.0f, 0.0f, 100.0f));
	const auto led = test::creature_world::World::MakeCreature(glm::vec3(300.0f, 0.0f, 100.0f));
	const auto picked = test::creature_world::World::MakeCreature(glm::vec3(400.0f, 0.0f, 100.0f));
	registry.AssignOrReplace<CreatureLeash>(learning).selected = LeashType::Rope;
	auto& worn = registry.AssignOrReplace<CreatureLeash>(led);
	worn.worn.emplace();
	worn.worn->type = LeashType::Good;
	registry.AssignOrReplace<CreatureLeash>(picked).selected = LeashType::Evil;
	for (const auto creature : {wild, learning, led, picked})
	{
		ASSERT_TRUE(registry.Get<const CreatureMindState>(creature).desires.has_value());
		magic::spell_creature::Receive(creature, Miracle(MagicType::CreatureSpellCompassion, 2.0f));
	}

	const auto phase = [&registry, wild] { return registry.Get<CreatureSpellsComponent>(wild).spells[Spell::Nice].phase; };
	const int toStart = creature_spells::StartDelayTurns(10.0f) + 1;
	for (int turn = 0; turn < toStart; ++turn)
	{
		magic::spell_creature::ProcessTurn();
	}
	ASSERT_NE(phase(), Phase::Off);
	// it runs on until it has worn off
	for (int turn = 0; turn < 10000 && phase() != Phase::Off; ++turn)
	{
		magic::spell_creature::ProcessTurn();
	}
	ASSERT_EQ(phase(), Phase::Off);

	for (const auto creature : {wild, learning})
	{
		const auto& mind = registry.Get<const CreatureMindState>(creature);
		EXPECT_FALSE(mind.dominantDesire.desire.has_value());
		EXPECT_EQ((*mind.desires)[Desire::Curiosity].suppressedTurns, 0u);
		EXPECT_EQ((*mind.desires)[Desire::Water].suppressedTurns, 0u);
	}
	// a creature led on another leash, or with another leash picked, keeps them held down
	for (const auto creature : {led, picked})
	{
		const auto& mind = registry.Get<const CreatureMindState>(creature);
		ASSERT_TRUE(mind.dominantDesire.desire.has_value());
		EXPECT_EQ(*mind.dominantDesire.desire, Desire::Compassion);
		EXPECT_GT((*mind.desires)[Desire::Curiosity].suppressedTurns, 0u);
	}
}

} // namespace
