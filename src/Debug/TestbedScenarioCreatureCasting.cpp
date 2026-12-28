/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The testbed's scenarios of creatures casting miracles: a spell at another creature, one on a leash, a spell to amuse
// another creature, a lightning bolt, a fireball, an explosion, a heal, wood into a storage pit or by a workshop, a
// shield, a shield about nothing that idles, a miracle to impress a villager, a forest by a villager, food into a
// storage pit, water on a field, a try that fizzles and one the creature is too tired for; the one-shot miracles that it
// picks up or holds; and a creature watching the player's hand pour water by it

#include <vector>

#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;

/// The game's action row of the spell a creature casts to amuse another creature (CastAmusingSpellOnCreature)
constexpr size_t k_CastAmusingSpellRow = 297;
/// The game's action row of the explore-and-cast-teleport action (ExploreAndCastTeleport)
constexpr size_t k_ExploreAndCastTeleportRow = 196;

Command Know(MagicType type)
{
	// Once its mind has set up what it knows, on its first turns
	return {.kind = Kind::KnowMiracle, .delaySeconds = 0.5f, .value = static_cast<size_t>(type)};
}

Command CastAtCreature(MagicType type, size_t target, float delay)
{
	return {.kind = Kind::CastMiracle, .delaySeconds = delay, .value = static_cast<size_t>(type), .atCreature = target};
}

Command CastAtObject(MagicType type, size_t object, float delay)
{
	return {.kind = Kind::CastMiracle, .delaySeconds = delay, .value = static_cast<size_t>(type), .object = object};
}

/// The game's table rows of the actions the scenarios have a script force on the creature
constexpr size_t k_CastImpressiveSpellRow = 40;
constexpr size_t k_CastMagicForestRow = 49;
constexpr size_t k_CastShieldRow = 54;
constexpr size_t k_CastMagicWoodRow = 104;
constexpr size_t k_CastMagicWoodByWorkshopRow = 302;
constexpr size_t k_HoldObjectRow = 64;
constexpr size_t k_CastOneOffSpellInHandAggressiveRow = 228;
constexpr size_t k_CastOneOffSpellInHandCompassionateRow = 229;
constexpr size_t k_CastOneOffSpellInHandPlayfulRow = 230;
constexpr size_t k_CastOneOffSpellInHandToRestoreHealthRow = 231;
constexpr size_t k_PickUpAndCastOneOffSpellCompassionateRow = 233;
constexpr size_t k_PickUpAndCastOneOffSpellToRestoreHealthRow = 235;

/// A script tells the creature to do an action of the game's table with one of the scenario's floating globes, or, with
/// `onGlobe`, to the globe
Command DoWithGlobe(size_t action, size_t object, size_t globe, float delay, bool onGlobe = false)
{
	return {.kind = Kind::ScriptDoAction,
	        .creature = 0,
	        .delaySeconds = delay,
	        .value = action,
	        .object = object,
	        .globe = globe,
	        .onGlobe = onGlobe};
}

/// A script tells the creature to do an action of the game's table, done to one of the scenario's objects
Command Do(size_t action, size_t object, float delay)
{
	return {.kind = Kind::ScriptDoAction, .creature = 0, .delaySeconds = delay, .value = action, .object = object};
}

CreatureSetup Caster(glm::vec2 offset, std::string_view label, float exhaustion = 0.0f)
{
	return {.label = label,
	        .species = CreatureType::Tiger,
	        .offset = offset,
	        .facingDegrees = 0.0f,
	        .needs = {.energy = 1.0f, .exhaustion = exhaustion, .dehydration = 0.0f, .poo = 0.0f, .life = 1.0f}};
}

/// The creature as the one its owner leads on the leash, or not
CreatureSetup Leadable(CreatureSetup setup, bool leadable)
{
	setup.leashable = leadable;
	return setup;
}

/// The Action (right) button
constexpr size_t k_ActionButton = 3;
/// How near the pointer's pick looks for the globe and the creature it aims at
constexpr float k_PickRadius = 4.0f;

CreatureSetup Other(glm::vec2 offset, std::string_view label)
{
	return {.label = label, .species = CreatureType::Cow, .offset = offset, .facingDegrees = 180.0f, .pauseMind = true};
}

/// Every desire gone but one, which is as strong as it gets
std::vector<DesireOverride> OnlyThisDesire(creature_desires::Desire wanted)
{
	std::vector<DesireOverride> overrides;
	for (size_t i = 0; i < creature_desires::k_DesireCount; ++i)
	{
		const auto desire = static_cast<creature_desires::Desire>(i);
		overrides.push_back({.desire = desire, .fraction = desire == wanted ? 1.0f : 0.0f});
	}
	return overrides;
}
} // namespace

void testbed_scenarios::AddCreatureCastingScenarios(std::vector<Scenario>& all)
{
	all.push_back({
	    .id = "miracles.creature_casts_itchy",
	    .name = "Creature casting: itchy at another creature",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the itchy spell is told to cast it at a cow a hundred metres away.",
	    .expected = "One time in five it pulls a playful face first. It walks until it is within five times its height "
	                "(about 75 metres) of the cow, backs off if nearer than twice its height, turns to face it and "
	                "holds still a tenth of a second, then raises its arms into the casting pose; as the pose loops the "
	                "spell is cast with the sound a creature's cast makes, wisps fly to the cow and flies gather round "
	                "its head; three seconds later the tiger lowers its arms. The cow starts scratching two seconds "
	                "after the cast. The tiger tires a little.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, 0.0f}, {20.0f, 110.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster"), Other({0.0f, 100.0f}, "target")},
	    .commands = {Know(MagicType::CreatureSpellItchy), CastAtCreature(MagicType::CreatureSpellItchy, 1, 0.5f)},
	});

	// The same spell at a creature that thinks for itself and is on a leash, so that what the spell does to its wants
	// and to the leash shows
	all.push_back({
	    .id = "miracles.creature_itchy_on_leashed_creature",
	    .name = "Creature casting: itchy at a creature on a leash",
	    .facet = Facet::Miracles,
	    .description =
	        "A tiger that knows the itchy spell is told to cast it at a second tiger sixty metres away, which "
	        "has its mind running and is the creature the player leads, put on the rope leash half a second in, the hand "
	        "held still between them.",
	    .expected = "The caster turns to the leashed tiger and casts without walking, as in the itchy cast at a cow. Once "
	                "the spell holds on it, the leash comes off the target every turn and stays off, and scratching is "
	                "what it wants above all else: it gives up what it was doing and scratches. The shot, after the "
	                "cast, shows no rope to its collar.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-15.0f, -5.0f}, {15.0f, 65.0f}}, .distance = 0.6f},
	    .creatures = {Leadable(Caster({0.0f, 0.0f}, "caster"), false), Leadable(Caster({0.0f, 60.0f}, "leashed target"), true)},
	    .commands = {{.kind = Kind::PutOnLeash, .creature = 1, .delaySeconds = 0.5f, .leash = LeashType::Rope},
	                 Know(MagicType::CreatureSpellItchy),
	                 CastAtCreature(MagicType::CreatureSpellItchy, 1, 0.5f),
	                 // Logged a few seconds after the cast has landed, and again just before the shot
	                 {.kind = Kind::LeashState, .creature = 1, .delaySeconds = 4.0f},
	                 {.kind = Kind::LeashState, .creature = 1, .delaySeconds = 8.0f}},
	    // The hand held still in view between them, so that the rope runs to it and holds the target in the shot
	    .hand = HandHold {.offset = {0.0f, 45.0f}, .height = 8.0f},
	});

	all.push_back({
	    .id = "miracles.creature_casts_amusing_spell",
	    .name = "Creature casting: a spell to amuse another creature",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the itchy and the fat spells is told by a script to amuse a cow a hundred "
	                   "metres away (the game's row CastAmusingSpellOnCreature).",
	    .expected = "It picks one of the two spells at random. One time in five it shows that it feels playful first. It "
	                "walks until it is within four times its height (about 60 metres) of the cow, backs off if nearer "
	                "than twice its height, turns to face it with a kind face and casts the spell from the casting pose. "
	                "The cow scratches or grows fat. The log says the tiger is under the script's control.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, 0.0f}, {20.0f, 110.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster"), Other({0.0f, 100.0f}, "target")},
	    .commands = {Know(MagicType::CreatureSpellItchy),
	                 {.kind = Kind::KnowMiracle,
	                  .delaySeconds = 0.5f,
	                  .value = static_cast<size_t>(MagicType::CreatureSpellFat)},
	                 {.kind = Kind::ScriptDoAction, .delaySeconds = 0.6f, .value = k_CastAmusingSpellRow, .atCreature = 1}},
	});

	// Far from its home, the creature leaves a teleport stone where it explores
	all.push_back({
	    .id = "miracles.creature_teleport_from_afar",
	    .name = "Creature casting: the teleport miracle far from its home",
	    .facet = Facet::Miracles,
	    .description = "A script puts the home of a tiger that knows the teleport miracle 200 metres away. Then a script "
	                   "tells it to explore and cast the teleport miracle.",
	    .expected = "One time in five it plays the action that shows that it feels nice. It walks a little to the east, "
	                "turns, raises its arms into the casting pose and casts the teleport miracle at itself. A teleport "
	                "stone with its vortex comes up near the tiger. The tiger tires a little.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, -30.0f}, {60.0f, 30.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "explorer")},
	    .commands = {Know(MagicType::Teleport),
	                 {.kind = Kind::ScriptSetHome, .creature = 0, .delaySeconds = 0.5f, .point = {-200.0f, 0.0f}},
	                 {.kind = Kind::ScriptDoAction,
	                  .creature = 0,
	                  .delaySeconds = 2.0f,
	                  .value = k_ExploreAndCastTeleportRow,
	                  .atCreature = 0}},
	});

	all.push_back({
	    .id = "miracles.creature_casts_lightning",
	    .name = "Creature casting: a lightning bolt at a rock",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the lightning bolt is told to cast it at a pillar of rock eighty metres away.",
	    .expected = "One time in five it shows its anger first. It walks up to within fifty metres of the rock, turns "
	                "to it, raises its arms and a bolt crackles from between its hands to the rock for three seconds, "
	                "then stops as it lowers its arms.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, 0.0f}, {20.0f, 90.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = FeatureInfo::FatPilarChalk, .offset = {0.0f, 80.0f}, .scale = 0.5f}},
	    .commands = {Know(MagicType::LightningBolt), CastAtObject(MagicType::LightningBolt, 0, 0.5f)},
	});

	all.push_back({
	    .id = "miracles.creature_casts_fireball",
	    .name = "Creature casting: a fireball at a cow",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the fireball is told to cast it at a cow sixty metres away.",
	    .expected = "It first walks to the middle of a clear area near where it stands, five times as wide as its "
	                "radius. One time in five it then shows its anger. As the cow is living, it backs off if it is "
	                "nearer than twice its height. It turns to the cow, raises its arms and a fireball flies from "
	                "between its hands to the cow.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 70.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster"), Other({0.0f, 60.0f}, "target")},
	    .commands = {Know(MagicType::Fireball), CastAtCreature(MagicType::Fireball, 1, 0.5f)},
	});
	all.push_back({
	    .id = "miracles.creature_casts_fireball_power_up",
	    .name = "Creature casting: a powered-up fireball at a cow",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the fireball's first power-up is told to cast it at a cow sixty metres away.",
	    .expected = "As the plain fireball's cast, but before it raises its arms it points and draws the power-up's "
	                "gesture in the air in front of its head, as its fire seed's table names it, then holds still a "
	                "moment and casts.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 70.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster"), Other({0.0f, 60.0f}, "target")},
	    .commands = {Know(MagicType::FireballPowerUpOne), CastAtCreature(MagicType::FireballPowerUpOne, 1, 0.5f)},
	});
	all.push_back({
	    .id = "miracles.creature_casts_explosion",
	    .name = "Creature casting: an explosion at a rock",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the explosion is told to cast it at a pillar of rock a hundred and forty "
	                   "metres away.",
	    .expected = "One time in three it shows its anger first. It walks up to within a hundred metres of the rock, "
	                "backs off if nearer than twice its height, turns to it, raises its arms and casts the explosion "
	                "at the rock.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, 0.0f}, {30.0f, 150.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = FeatureInfo::FatPilarChalk, .offset = {0.0f, 140.0f}, .scale = 0.5f}},
	    .commands = {Know(MagicType::ExplosionOne), CastAtObject(MagicType::ExplosionOne, 0, 0.5f)},
	});

	// The same cast, and the player's hand takes hold of the tiger while its bolt crackles. The bolt starts about 5.5
	// seconds in and runs three seconds; the Action button goes down on the tiger at 6.5 seconds. The camera stands
	// south-west of where the tiger stops to cast, 50 metres short of the rock, and looks at its chest, in the middle of
	// the shot, where the pointer goes
	all.push_back({
	    .id = "miracles.hand_grips_casting_creature",
	    .name = "Creature casting: the hand grips a creature mid-cast",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the lightning bolt is told to cast it at a pillar of rock eighty metres away, "
	                   "as in the lightning scenario. A second after its bolt starts, the pointer is on the tiger and "
	                   "the Action (right) button goes down on it; it is let go a second later.",
	    .expected = "The press takes hold of the tiger, and the bolt it is casting stops there, at the grip, rather than "
	                "running its three seconds: a bolt lasts only while it is held, and a creature the hand grips lets "
	                "go of the miracle it casts. Without that, the bolt runs to its normal end as the tiger lowers its "
	                "arms.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Placed, .eye = {-12.0f, 20.0f, 0.0f}, .look = {0.0f, 7.0f, 31.0f}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = FeatureInfo::FatPilarChalk, .offset = {0.0f, 80.0f}, .scale = 0.5f}},
	    .commands = {Know(MagicType::LightningBolt),
	                 CastAtObject(MagicType::LightningBolt, 0, 0.5f),
	                 {.kind = Kind::PointerTo, .delaySeconds = 4.5f, .point = {0.5f, 0.5f}},
	                 {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3},
	                 {.kind = Kind::PointerRelease, .delaySeconds = 1.0f, .value = 3}},
	});

	all.push_back({
	    .id = "miracles.creature_picks_up_one_shot",
	    .name = "Creature casting: a one-shot heal that it picks up",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the heal is told by a script to pick up a one-shot heal globe 25 metres ahead "
	                   "and cast it at a villager hurt to a third of its life, 90 metres ahead.",
	    .expected = "It walks to the globe and picks it up, walks to within 50 metres of the villager, kind, backs off "
	                "to twice its height and turns to the villager. The globe goes from its hand, it holds the casting "
	                "pose and the heal lights over the villager.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 95.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {0.0f, 90.0f}, .life = 0.33f}},
	    .dispensers = {{.type = MagicType::Heal, .offset = {0.0f, 25.0f}, .bubbleHeight = 0.0f}},
	    .commands = {Know(MagicType::Heal), DoWithGlobe(k_PickUpAndCastOneOffSpellCompassionateRow, 0, 0, 1.0f)},
	});
	all.push_back({
	    .id = "miracles.creature_casts_one_shot_in_hand",
	    .name = "Creature casting: a one-shot lightning bolt in its hand",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the lightning bolt is told by a script to hold a one-shot lightning globe "
	                   "floating 12 metres ahead. Then it is told to cast the globe in its hand at a pillar of rock 90 "
	                   "metres ahead.",
	    .expected = "It walks to within 50 metres of the pillar, kind, then backs off to twice its height and turns to "
	                "the pillar. The globe goes from its hand, it holds the casting pose and the bolt hits the pillar.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 95.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = FeatureInfo::FatPilarChalk, .offset = {0.0f, 90.0f}, .scale = 0.5f}},
	    .dispensers = {{.type = MagicType::LightningBolt, .offset = {0.0f, 12.0f}, .bubbleHeight = 0.0f}},
	    .commands = {Know(MagicType::LightningBolt), DoWithGlobe(k_HoldObjectRow, 0, 0, 1.0f, true),
	                 Do(k_CastOneOffSpellInHandAggressiveRow, 0, 10.0f)},
	});
	all.push_back({
	    .id = "miracles.creature_casts_kind_one_shot_in_hand",
	    .name = "Creature casting: a one-shot heal in its hand, to help",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the heal is told by a script to hold a one-shot heal globe floating 12 metres "
	                   "ahead. Then it is told to cast the globe in its hand to help a villager hurt to a third of its "
	                   "life, 90 metres ahead.",
	    .expected = "It walks to within 50 metres of the villager, kind, and turns to it without backing off. The globe "
	                "goes from its hand, it holds the casting pose and the heal lights over the villager.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 95.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {0.0f, 90.0f}, .life = 0.33f}},
	    .dispensers = {{.type = MagicType::Heal, .offset = {0.0f, 12.0f}, .bubbleHeight = 0.0f}},
	    .commands = {Know(MagicType::Heal), DoWithGlobe(k_HoldObjectRow, 0, 0, 1.0f, true),
	                 Do(k_CastOneOffSpellInHandCompassionateRow, 0, 10.0f)},
	});
	all.push_back({
	    .id = "miracles.creature_casts_playful_one_shot_in_hand",
	    .name = "Creature casting: a one-shot freeze in its hand, in play",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the freeze is told by a script to hold a one-shot freeze globe floating 12 "
	                   "metres ahead. Then it is told to cast the globe in its hand in play at a cow 90 metres ahead.",
	    .expected = "It walks to within 50 metres of the cow, playful, backs off to twice its height and turns to the "
	                "cow. The globe goes from its hand, it holds the casting pose and the cow freezes.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 95.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster"), Other({0.0f, 90.0f}, "target")},
	    .dispensers = {{.type = MagicType::CreatureSpellFreeze, .offset = {0.0f, 12.0f}, .bubbleHeight = 0.0f}},
	    .commands = {Know(MagicType::CreatureSpellFreeze),
	                 DoWithGlobe(k_HoldObjectRow, 0, 0, 1.0f, true),
	                 {.kind = Kind::ScriptDoAction,
	                  .creature = 0,
	                  .delaySeconds = 10.0f,
	                  .value = k_CastOneOffSpellInHandPlayfulRow,
	                  .atCreature = 1}},
	});
	{
		auto hurt = Caster({0.0f, 0.0f}, "caster");
		hurt.needs.life = 0.3f;
		all.push_back({
		    .id = "miracles.creature_restores_health_one_shot_in_hand",
		    .name = "Creature casting: a one-shot heal in its hand, for itself",
		    .facet = Facet::Miracles,
		    .description = "A tiger that knows the heal, hurt to three tenths of its life, is told by a script to hold a "
		                   "one-shot heal globe "
		                   "floating 12 metres ahead. Then it is told to cast the globe in its hand to restore its health.",
		    .expected = "It waits where it stands for 10 to 30 seconds. The globe goes from its hand and it casts the "
		                "heal at itself from the casting pose, grimacing. Run with 2400 frames or more.",
		    .environment = {.dispenserGrid = false},
		    .framing = {.shot = Shot::Overview, .include = {{-20.0f, -10.0f}, {20.0f, 25.0f}}},
		    .creatures = {hurt},
		    .dispensers = {{.type = MagicType::Heal, .offset = {0.0f, 12.0f}, .bubbleHeight = 0.0f}},
		    .commands = {Know(MagicType::Heal),
		                 DoWithGlobe(k_HoldObjectRow, 0, 0, 1.0f, true),
		                 {.kind = Kind::ScriptDoAction,
		                  .creature = 0,
		                  .delaySeconds = 10.0f,
		                  .value = k_CastOneOffSpellInHandToRestoreHealthRow,
		                  .atCreature = 0}},
		});
	}
	all.push_back({
	    .id = "miracles.creature_one_shot_full_hand",
	    .name = "Creature casting: a one-shot heal with a rock in its hand",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the heal is told by a script to hold a rock. Then it is told to pick up a "
	                   "one-shot heal globe and cast it at a hurt villager.",
	    .expected = "With its hand full it does not pick up the globe. It walks to the villager, backs off and turns. "
	                "The rock goes from its hand, it casts the heal, and the globe on the land goes after the cast.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 95.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {0.0f, 90.0f}, .life = 0.33f},
	                {.type = MobileStaticInfo::Rock, .offset = {0.0f, 12.0f}}},
	    .dispensers = {{.type = MagicType::Heal, .offset = {20.0f, 25.0f}, .bubbleHeight = 0.0f}},
	    .commands = {Know(MagicType::Heal), Do(k_HoldObjectRow, 1, 1.0f),
	                 DoWithGlobe(k_PickUpAndCastOneOffSpellCompassionateRow, 0, 0, 10.0f)},
	});

	{
		auto hurt = Caster({0.0f, 0.0f}, "caster");
		hurt.needs.life = 0.3f;
		all.push_back({
		    .id = "miracles.creature_restores_health_one_shot",
		    .name = "Creature casting: a one-shot heal it picks up for itself",
		    .facet = Facet::Miracles,
		    .description = "A tiger that knows the heal, hurt to three tenths of its life, is told by a script to pick up a "
		                   "one-shot heal globe "
		                   "15 metres ahead and cast it to restore its health.",
		    .expected = "It walks to the globe and picks it up, then waits where it stands for 10 to 30 seconds. The "
		                "globe goes from its hand and it casts the heal at itself from the casting pose, grimacing. Run "
		                "with 600 frames or more.",
		    .environment = {.dispenserGrid = false},
		    .framing = {.shot = Shot::Overview, .include = {{-20.0f, -10.0f}, {20.0f, 25.0f}}},
		    .creatures = {hurt},
		    .dispensers = {{.type = MagicType::Heal, .offset = {0.0f, 15.0f}, .bubbleHeight = 0.0f}},
		    // the action is about the creature itself
		    .commands = {Know(MagicType::Heal),
		                 {.kind = Kind::ScriptDoAction,
		                  .creature = 0,
		                  .delaySeconds = 1.0f,
		                  .value = k_PickUpAndCastOneOffSpellToRestoreHealthRow,
		                  .atCreature = 0,
		                  .globe = 0}},
		});
	}

	all.push_back({
	    .id = "miracles.creature_casts_heal",
	    .name = "Creature casting: a heal at a hurt villager",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the heal is told to cast it at a villager hurt to a third of its life, sixty "
	                   "metres away.",
	    .expected = "It walks up to within twice its height of the villager, backing off if nearer, faces it and casts: "
	                "the chakra lights over the villager, whose life fills up. The heal runs its own ten seconds.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, 0.0f}, {20.0f, 70.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {0.0f, 60.0f}, .life = 0.33f}},
	    .commands = {Know(MagicType::Heal), CastAtObject(MagicType::Heal, 0, 0.5f)},
	});

	all.push_back({
	    .id = "miracles.creature_casts_wood",
	    .name = "Creature casting: wood into a storage pit",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the wood miracle is told by a script to cast it into a storage pit sixty "
	                   "metres away.",
	    .expected = "One time in five it shows that it feels kind first. It walks up to within twice its height of the "
	                "pit, backs off if it is nearer, turns to the pit and casts wood into it from the casting pose.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 75.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = AbodeInfo::CelticStoragePit, .offset = {0.0f, 60.0f}}},
	    .commands = {Know(MagicType::Wood), Do(k_CastMagicWoodRow, 0, 1.0f)},
	});
	all.push_back({
	    .id = "miracles.creature_casts_wood_by_workshop",
	    .name = "Creature casting: wood by a workshop",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the wood miracle is told by a script to cast it by a workshop sixty metres "
	                   "away. The game's table gives this action no miracle, so a creature never chooses it itself.",
	    .expected = "One time in five it shows that it feels kind first. It walks up to within twice its height of the "
	                "workshop, backs off if it is nearer, turns to the workshop and casts wood from the casting pose.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 75.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = AbodeInfo::CelticWorkshop, .offset = {0.0f, 60.0f}}},
	    .commands = {Know(MagicType::Wood), Do(k_CastMagicWoodByWorkshopRow, 0, 1.0f)},
	});
	{
		constexpr size_t k_HelpBuildHouseRow = 34;
		all.push_back({
		    .id = "miracles.creature_helps_build_house",
		    .name = "Creature casting: helping to build a house",
		    .facet = Facet::Miracles,
		    .description = "A tiger that knows the wood miracle is told by a script to help build a hut sixty metres away, "
		                   "laid out as its town's plan with nothing of it built. Only the computer gods ask this of their "
		                   "creatures.",
		    .expected = "One time in five it shows that it feels kind first. It walks up to within twice its height of the "
		                "hut, turns to it and casts wood from the casting pose; then the wood its site holds is built "
		                "into the hut at once.",
		    .environment = {.dispenserGrid = false},
		    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 75.0f}}},
		    .creatures = {Caster({0.0f, 0.0f}, "caster")},
		    .objects = {{.type = AbodeInfo::CelticHut, .offset = {0.0f, 60.0f}, .underConstruction = true}},
		    .commands = {Know(MagicType::Wood), Do(k_HelpBuildHouseRow, 0, 1.0f)},
		    .logBuildingsEvery = 1.0f,
		});
	}
	all.push_back({
	    .id = "miracles.creature_casts_shield",
	    .name = "Creature casting: a shield at a villager",
	    .facet = Facet::Miracles,
	    .description = "The debug tools tell a tiger that knows the shield to cast it at a villager forty metres away.",
	    .expected = "It does not walk. It turns to face the villager and casts the shield from the casting pose, with a "
	                "strained face, and holds it three seconds.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 50.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {20.0f, 35.0f}}},
	    .commands = {Know(MagicType::Shield), CastAtObject(MagicType::Shield, 0, 1.0f)},
	});
	all.push_back({
	    .id = "miracles.creature_shield_idles",
	    .name = "Creature casting: a shield about nothing idles",
	    .facet = Facet::Miracles,
	    .description = "A script tells a tiger that knows the shield to cast it at a villager forty metres away. A plan "
	                   "a script forces is about nothing.",
	    .expected = "It does not cast the shield. It idles where it stands: two times it waits a second or two "
	                "looking about, then yawns.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 50.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {20.0f, 35.0f}}},
	    .commands = {Know(MagicType::Shield), Do(k_CastShieldRow, 0, 1.0f)},
	});
	all.push_back({
	    .id = "miracles.creature_casts_to_impress",
	    .name = "Creature casting: a miracle to impress a villager",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the heal is told by a script to impress a villager sixty metres away with a "
	                   "miracle.",
	    .expected = "It walks up to within four times its height of the villager and backs off to twice "
	                "its height. One time in two it points at the villager first, amazed, for a second. Two times in "
	                "three it beckons, playful. It turns to the villager and casts the heal from the casting pose. If it "
	                "did not point first, it points now, smiling.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 70.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {0.0f, 60.0f}}},
	    .commands = {Know(MagicType::Heal), Do(k_CastImpressiveSpellRow, 0, 1.0f)},
	});
	all.push_back({
	    .id = "miracles.creature_casts_flock_to_impress",
	    .name = "Creature casting: the flying flock to impress a villager",
	    .facet = Facet::Miracles,
	    .description = "As miracles.creature_casts_to_impress, but the tiger knows only the flying flock, the one flock a "
	                   "creature casts to impress.",
	    .expected = "It walks up to the villager, backs off and turns to it, then casts the flying flock from the casting "
	                "pose: doves or bats stream out from its hand the way it faces, towards the villager.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -10.0f}, {30.0f, 70.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {0.0f, 60.0f}}},
	    .commands = {Know(MagicType::FlockFlying), Do(k_CastImpressiveSpellRow, 0, 1.0f)},
	});
	all.push_back({
	    .id = "miracles.creature_casts_forest",
	    .name = "Creature casting: a forest by a villager",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the forest miracle is told by a script to cast a forest by a villager sixty "
	                   "metres away.",
	    .expected = "It walks up to within two and a half times its height of the villager and turns to it with a kind "
	                "face. It draws no gesture. It holds its arms out in the scattering pose for four seconds with a "
	                "strained face, and a forest grows at the place where the villager stood as it set off.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-40.0f, -10.0f}, {40.0f, 80.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {0.0f, 60.0f}}},
	    .commands = {Know(MagicType::Forest), Do(k_CastMagicForestRow, 0, 1.0f)},
	});

	all.push_back({
	    .id = "miracles.creature_casts_food_on_town",
	    .name = "Creature casting: food into a town's storage pit",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the food miracle is told to cast it into a storage pit sixty metres away, "
	                   "which is its town's, beside two huts of the same town.",
	    .expected = "It shows no feeling first. It walks up to within two metres of the pit, kind as it goes, turns to it "
	                "with a kind face and holds still a tenth of a second, then raises its arms into the scattering pose "
	                "(start_scatter, then scatter) with a strained face. As the pose loops two beams run from its hands "
	                "to a point above the pit, 10 m above it, or 1.3 x its height if that is more, and food falls from "
	                "that point into the pit for three seconds: the pit's food goes up with each grain that lands, as "
	                "the miracle's table gives it (200 for the first grain and 18 for each after, times the tribal "
	                "power). Then it lowers its arms (end_scatter) and the beams fade out, still following its hands. It "
	                "tires a little.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, 0.0f}, {20.0f, 75.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = AbodeInfo::CelticStoragePit, .offset = {0.0f, 60.0f}},
	                {.type = AbodeInfo::CelticHut, .offset = {-14.0f, 66.0f}},
	                {.type = AbodeInfo::CelticHut, .offset = {14.0f, 66.0f}}},
	    .commands = {Know(MagicType::Food), CastAtObject(MagicType::Food, 0, 0.5f)},
	});

	all.push_back({
	    .id = "miracles.creature_waters_field",
	    .name = "Creature casting: water on a dry field",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the water miracle is told to cast it on a newly sown wheat field, which has no "
	                   "food in it yet, sixty metres away.",
	    .expected = "It shows no feeling first and pulls no face as it walks up to within twice its height of the field, "
	                "then turns to it smiling and holds still a tenth of a second, and smiles as it raises its arms into "
	                "the scattering pose. As the pose loops two beams run from its hands to a point 10 m above the field "
	                "and the water falls from there onto the field for three seconds; then it lowers its arms and the "
	                "beams fade out, still following its hands.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, 0.0f}, {20.0f, 75.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = FieldTypeInfo::Wheat, .offset = {0.0f, 60.0f}}},
	    .commands = {Know(MagicType::Water), CastAtObject(MagicType::Water, 0, 0.5f)},
	});

	all.push_back({
	    .id = "miracles.creature_cast_fizzles",
	    .name = "Creature casting: a spell it hasn't learnt fizzles",
	    .facet = Facet::Miracles,
	    .description = "A tiger that has never seen the freeze spell is told to cast it at a cow.",
	    .expected = "It goes up to the cow and raises its arms, but nothing is cast: it lowers them at once, looks "
	                "embarrassed, and one time in two is sad as well. Its count of sightings of the freeze goes up by "
	                "one.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, 0.0f}, {20.0f, 60.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster"), Other({0.0f, 50.0f}, "target")},
	    .commands = {CastAtCreature(MagicType::CreatureSpellFreeze, 1, 1.0f)},
	});

	all.push_back({
	    .id = "miracles.creature_too_tired_to_cast",
	    .name = "Creature casting: too tired to cast",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the freeze spell but is all but exhausted is told to cast it at a cow.",
	    .expected = "It goes up to the cow and raises its arms, but can't pay for the spell: nothing is cast, and it "
	                "wants food above everything else.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, 0.0f}, {20.0f, 60.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster", 0.84f), Other({0.0f, 50.0f}, "target")},
	    .commands = {Know(MagicType::CreatureSpellFreeze), CastAtCreature(MagicType::CreatureSpellFreeze, 1, 0.5f)},
	});

	all.push_back({
	    .id = "miracles.creature_heals_by_itself",
	    .name = "Creature casting: a hurt villager of no town is not healed",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the heal, and wants nothing so much as to be kind, stands forty metres from a "
	                   "villager hurt to a third of its life, who belongs to no town. Nobody tells it to cast.",
	    .expected = "It does not heal the villager: a creature's compassion is always for a town it helps, which says "
	                "what it does, and this villager has none. It goes on with what it would do anyway. Run with 1800 "
	                "frames, so as to see that nothing comes of it.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, 0.0f}, {20.0f, 50.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {0.0f, 40.0f}, .life = 0.33f}},
	    .commands = {Know(MagicType::Heal),
	                 {.kind = Kind::SetDesire,
	                  .creature = 0,
	                  .delaySeconds = 0.5f,
	                  .value = static_cast<size_t>(creature_desires::Desire::Compassion),
	                  .amount = 1.0f}},
	});

	all.push_back({
	    .id = "miracles.creature_heals_town_villager",
	    .name = "Creature casting: compassion for a village with someone hurt",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the heal, and wants nothing so much as to be kind, stands forty metres from a "
	                   "hut whose farmer is hurt to a third of his life; his neighbour is well. Nobody tells it to cast.",
	    .expected = "Its compassion is for the village. Each time it plans for it, the hurt farmer may make it think of "
	                "healing first, on a coin's toss; it then goes up to the farmer and casts the heal, as when told. "
	                "Otherwise it helps with what the village wants most. Run with 450 frames, so that the shot catches "
	                "the heal on the farmer, cast some five seconds in.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, 0.0f}, {20.0f, 50.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = AbodeInfo::CelticHut, .offset = {0.0f, 46.0f}},
	                {.type = VillagerInfo::CelticFarmerMale, .offset = {0.0f, 40.0f}, .joinTown = true, .life = 0.33f},
	                {.type = VillagerInfo::CelticHousewifeFemale, .offset = {4.0f, 41.0f}, .joinTown = true}},
	    .commands = {Know(MagicType::Heal),
	                 {.kind = Kind::SetDesire,
	                  .creature = 0,
	                  .delaySeconds = 0.5f,
	                  .value = static_cast<size_t>(creature_desires::Desire::Compassion),
	                  .amount = 1.0f}},
	});

	all.push_back({
	    .id = "miracles.hand_itchy_seed",
	    .name = "Creature spells: the itchy spell held in the hand",
	    .facet = Facet::Miracles,
	    .description = "The player's hand is given the itchy creature spell and held still over the land.",
	    .expected = "Ten flies swarm round the hand's grasp point, circling a point that goes round it on a sphere of two "
	                "metres. The freeze and compassion spells would show nothing in the hand.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-10.0f, 20.0f}, {10.0f, 40.0f}}, .distance = 0.3f},
	    .commands = {{.kind = Kind::HoldSeed,
	                  .delaySeconds = 1.0f,
	                  .value = static_cast<size_t>(SpellSeedType::CreatureSpellItchy)}},
	    .hand = HandHold {.offset = {0.0f, 30.0f}, .height = 8.0f},
	});

	// A one-shot globe on the land, for the player's own hand to pick up and give to a grown creature: the scene drives no
	// pointer, so the real input path does the giving (tools/checks/realinput)
	all.push_back({
	    .id = "creature.one_shot_globe_in_hand",
	    .name = "A one-shot water globe on the land beside a grown creature, a village in its sight",
	    .facet = Facet::Miracles,
	    .description = "A grown tiger stands in the middle of the testbed, wanting nothing in particular, and a one-shot "
	                   "water globe lies on the land ten metres to its side, as a dispenser's orb lies, where the camera sees "
	                   "it past the tiger. Thirty-five metres behind it and to one side stands a small village believing in "
	                   "the player, a hut with a farmer and a housewife, so that the gift's compassionate cast has someone "
	                   "to be kind to. The scene moves no pointer: the player's mouse, replayed, picks the globe up with the "
	                   "hand, takes it over the tiger and gives it.",
	    .expected = "Given over the tiger, the tiger takes the globe from the hand and, being grown, casts it in kindness "
	                "towards the village, as a water globe's gift is cast. Run with 3000 frames.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Testbed},
	    .creatures = {Caster({0.0f, 0.0f}, "grown")},
	    .objects = {{.type = AbodeInfo::CelticHut, .offset = {-20.0f, 41.0f}},
	                {.type = VillagerInfo::CelticFarmerMale, .offset = {-20.0f, 35.0f}, .joinTown = true},
	                {.type = VillagerInfo::CelticHousewifeFemale, .offset = {-16.0f, 36.0f}, .joinTown = true}},
	    .dispensers = {{.type = MagicType::Water, .offset = {10.0f, 0.0f}, .bubbleHeight = 0.0f}},
	    .townBelief = 0.5f,
	});

	// A one-shot ground flock globe given by the player's hand to a grown creature that is angry, trees about it: an
	// aggressive gift, which it casts at the thing it knows of most useful to its anger, its wolves running from its hand
	// (docs/wiki/project/progress/miracles/flocks.md, "A creature can cast either flock")
	{
		// a globe lying on the land is found by the hand's pick as a mobile object, as the hand finds it
		const testbed_land_timeline::ThingNear globe {
		    .type = script::ObjectType::MobileObject, .point = {10.0f, 0.0f}, .radius = 5.0f};
		all.push_back({
		    .id = "creature.ground_flock_globe_given",
		    .name = "A one-shot ground flock globe given to an angry grown creature, trees about it",
		    .facet = Facet::Miracles,
		    .description = "A grown tiger stands in the middle of the testbed with four beeches 20 to 30 metres ahead of it, "
		                   "angry (its anger desire at its fullest, as a save would hold it), and a one-shot ground flock "
		                   "globe lies on the land ten metres to its side, as a dispenser's orb lies (both setup). The "
		                   "player's hand takes the globe and, held in front of the tiger, gives it. Run with "
		                   "OPENBLACK_ANIMAL_TRACE=1 and 3000 frames.",
		    .expected = "The hand takes the globe and gives it. A given globe is cast from its miracle's desire in the "
		                "creature's miracle table, compassion for the ground flock, not from the anger: no kind thing is "
		                "about, so it is no plan ('given a one-shot globe ... of miracle 25: no cast, CastOneOffSpellIn"
		                "HandCompassiona...'), and the tiger examines the globe in its hand as any other gift.",
		    .environment = {.dispenserGrid = false},
		    .framing = {.shot = Shot::Overview, .include = {{-20.0f, -20.0f}, {20.0f, 40.0f}}},
		    .creatures = {Caster({0.0f, 0.0f}, "grown")},
		    .objects = {{.type = TreeInfo::Beech, .offset = {-8.0f, 22.0f}},
		                {.type = TreeInfo::Beech, .offset = {6.0f, 25.0f}},
		                {.type = TreeInfo::Beech, .offset = {-3.0f, 30.0f}},
		                {.type = TreeInfo::Beech, .offset = {12.0f, 28.0f}}},
		    .dispensers = {{.type = MagicType::FlockGround, .offset = {10.0f, 0.0f}, .bubbleHeight = 0.0f}},
		    .commands = {{.kind = Kind::SetDesire,
		                  .creature = 0,
		                  .delaySeconds = 0.5f,
		                  .value = static_cast<size_t>(creature_desires::Desire::Anger),
		                  .amount = 1.0f},
		                 {.kind = Kind::HandTake, .delaySeconds = 2.0f, .thing = globe},
		                 {.kind = Kind::HandGive, .creature = 0, .delaySeconds = 1.5f}},
		    .hand = HandHold {.offset = {0.0f, 6.0f}, .height = 12.0f},
		});
	}

	all.push_back({
	    .id = "creature.compassion_empty_town",
	    .name = "Creature compassion: an empty town beside a village",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the heal, and wants nothing so much as to be kind, stands five metres from a town "
	                   "with nothing in it and thirty from the middle of a village, whose hut's farmer is hurt to a third "
	                   "of his life; his neighbour is well. Both towns believe in the player alike. Nobody tells it to "
	                   "cast.",
	    .expected = "An empty town is of no use to compassion: the tiger passes it over, its compassion is for the village, "
	                "and on a coin's toss it goes up to the farmer and casts the heal. Run with 450 frames.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-40.0f, 0.0f}, {20.0f, 70.0f}}},
	    .creatures = {Caster({-30.0f, 0.0f}, "caster")},
	    .objects = {{.type = AbodeInfo::CelticHut, .offset = {0.0f, 66.0f}},
	                {.type = VillagerInfo::CelticFarmerMale, .offset = {0.0f, 60.0f}, .joinTown = true, .life = 0.33f},
	                {.type = VillagerInfo::CelticHousewifeFemale, .offset = {4.0f, 61.0f}, .joinTown = true}},
	    .commands = {Know(MagicType::Heal),
	                 {.kind = Kind::SetDesire,
	                  .creature = 0,
	                  .delaySeconds = 0.5f,
	                  .value = static_cast<size_t>(creature_desires::Desire::Compassion),
	                  .amount = 1.0f}},
	    .townBelief = 0.5f,
	    .bareTowns = {{.offset = {-35.0f, 0.0f}, .belief = 0.5f}},
	});

	all.push_back({
	    .id = "creature.compassion_far_hurt_villager",
	    .name = "Creature compassion: a village's hurt farmer far from it",
	    .facet = Facet::Miracles,
	    .description = "A tiger that knows the heal, and wants nothing so much as to be kind, stands forty metres from a "
	                   "hut with one of its villagers well beside it; the village's other villager, a farmer hurt to a "
	                   "third of his life, is two hundred and fifty metres off. Nobody tells it to cast.",
	    .expected = "Its compassion is for the village, and what it does for it may be done to any of the village's own "
	                "people, however far: on a coin's toss it goes the long way to the farmer and casts the heal. Run "
	                "with 6000 frames.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, -20.0f}, {260.0f, 50.0f}}},
	    .creatures = {Caster({0.0f, 0.0f}, "caster")},
	    .objects = {{.type = AbodeInfo::CelticHut, .offset = {0.0f, 46.0f}},
	                {.type = VillagerInfo::CelticHousewifeFemale, .offset = {4.0f, 41.0f}, .joinTown = true},
	                {.type = VillagerInfo::CelticFarmerMale, .offset = {250.0f, 0.0f}, .joinTown = true, .life = 0.33f}},
	    .commands = {Know(MagicType::Heal),
	                 {.kind = Kind::SetDesire,
	                  .creature = 0,
	                  .delaySeconds = 0.5f,
	                  .value = static_cast<size_t>(creature_desires::Desire::Compassion),
	                  .amount = 1.0f}},
	});

	// A creature that knows no miracle and wants to be kind, beside a hurt villager of its own player's town, which the
	// player's hand then harms: a town wants mercy only after its own player's aggression, and the stroke is one of the
	// mercy it is shown, the creature's own choice (docs/wiki/project/progress/creature/town_actions.md, "Stroke a
	// villager")
	{
		constexpr glm::vec2 k_Rock {-20.0f, 30.0f};
		constexpr glm::vec2 k_Hut {0.0f, 46.0f};
		const testbed_land_timeline::ThingNear rock {.type = script::ObjectType::Rock, .point = k_Rock, .radius = k_PickRadius};
		all.push_back({
		    .id = "creature.compassion_strokes_hurt_villager",
		    .name = "Creature compassion: it strokes a hurt villager well",
		    .facet = Facet::Miracles,
		    .description =
		        "A tiger that knows no miracle and wants only to be kind, held so, stands twelve metres from "
		        "a farmer of the player's hut's village, hurt to a third of his life. Through the pointer and the "
		        "Action button, as a player does it, the hand takes a rock lying west of the hut and throws it at "
		        "the hut, the player's own harm of its town; then nobody tells the tiger anything. Run with "
		        "OPENBLACK_CREATURE_PLAN_TRACE=1 and 9000 frames: its kindness goes round the village's wants, half a "
		        "minute each, food, wood and buildings first, then mercy.",
		    .expected = "The town, struck by its own player, wants mercy; the tiger's compassion takes it, and it chooses to "
		                "stroke the hurt farmer: it walks to him, picks him up, strokes him, and his life is made full (the "
		                "log's \"strokes ... well\" line); it puts him down and he goes home.",
		    .environment = {.dispenserGrid = false},
		    .framing = {.shot = Shot::Overview, .include = {{-25.0f, -5.0f}, {15.0f, 50.0f}}, .distance = 0.6f},
		    .creatures = {CreatureSetup {
		        .label = "kind",
		        .species = CreatureType::Tiger,
		        .needs = {.energy = 1.0f, .exhaustion = 0.0f, .dehydration = 0.0f, .poo = 0.0f, .life = 1.0f},
		        .desires = OnlyThisDesire(creature_desires::Desire::Compassion),
		        .hold = true}},
		    .objects = {{.type = AbodeInfo::CelticHut, .offset = k_Hut},
		                {.type = VillagerInfo::CelticHousewifeFemale, .offset = {4.0f, 41.0f}, .joinTown = true},
		                {.type = VillagerInfo::CelticFarmerMale, .offset = {12.0f, 0.0f}, .joinTown = true, .life = 0.33f},
		                {.type = MobileStaticInfo::RockChalk, .offset = k_Rock}},
		    .commands = {{.kind = Kind::PointerTo, .delaySeconds = 1.0f, .thing = rock},
		                 {.kind = Kind::PointerPress,
		                  .delaySeconds = 0.5f,
		                  .waitUntilFree = true,
		                  .value = k_ActionButton,
		                  .thing = rock},
		                 {.kind = Kind::PointerRelease, .delaySeconds = 0.6f, .value = k_ActionButton},
		                 {.kind = Kind::HandThrowAt, .delaySeconds = 0.5f, .point = k_Hut}},
		    // the village believes in the player, so it is the player's own and the hand's harm is its own player's
		    .townBelief = 0.5f,
		});
	}

	// A hungry creature with only a poisoned villager to eat: the illness is what its own meal leaves it with
	// (docs/wiki/project/progress/creature/physiology.md, "Illness, from the ill spell or bad food")
	all.push_back({
	    .id = "creature.eats_poisoned_villager_sick",
	    .name = "A hungry creature eats a poisoned villager and is sick",
	    .facet = Facet::Miracles,
	    .description = "A starving tiger whose only wish is to eat stands ten metres from a farmer who has eaten poison, "
	                   "with nothing else to eat about. Nobody tells it what to do. Run with "
	                   "OPENBLACK_CREATURE_PLAN_TRACE=1 and 3000 frames.",
	    .expected = "It chooses to eat the farmer, and as its meal of poisoned food ends it wants to be sick at once (the "
	                "log's \"is to be sick\" line) and goes off to be sick.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, -20.0f}, {30.0f, 30.0f}}},
	    .creatures = {CreatureSetup {
	        .label = "hungry",
	        .species = CreatureType::Tiger,
	        .needs = {.energy = 0.2f, .exhaustion = 0.0f, .dehydration = 0.0f, .poo = 0.0f, .life = 1.0f},
	        .desires = {{.desire = creature_desires::Desire::Hunger, .fraction = 1.0f}}}},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {10.0f, 0.0f}, .poisoned = true}},
	});

	// The player's own hand, through the pointer and the buttons: a water globe floating on its own is tapped, which puts
	// its seed in the hand, and the water is poured over the tiger for four seconds. Pouring water makes the reaction of
	// a nice miracle at each of its events, which a creature that sees it takes up, goes to look at, and learns from
	{
		constexpr glm::vec2 k_Globe {-10.0f, 30.0f};
		constexpr glm::vec2 k_Watcher {0.0f, 40.0f};
		const testbed_land_timeline::ThingNear globe {
		    .type = script::ObjectType::MobileObject, .point = k_Globe, .radius = k_PickRadius};
		// the hand pours by the tiger, put at its feet rather than onto its body
		const testbed_land_timeline::ThingNear watcher {
		    .type = script::ObjectType::Creature, .point = k_Watcher, .radius = k_PickRadius, .aimShare = 0.0f};
		all.push_back({
		    .id = "creature.watches_hand_pour_water",
		    .name = "Learning by watching: the hand pours water by the creature",
		    .facet = Facet::Mind,
		    .description = "A water globe floats on its own ten metres south-west of the player's tiger. Through the "
		                   "pointer and the Action button, as a player does it, the globe is tapped, which puts its water "
		                   "seed in the hand; then the hand is put over the tiger and the button held for four seconds, "
		                   "pouring the water. The log gives what the tiger has seen of each miracle and skill, and the "
		                   "reaction it follows, each time they change.",
		    .expected = "The tap puts the water seed in the hand. While the water pours, the tiger takes up the nice "
		                "miracle's reaction (21) and goes to look at it, and its mind counts sightings of the water "
		                "miracle: the log's sightings line shows the water seen once, then once more at each event more "
		                "than five seconds after the last. Nine sightings teach it the water miracle; this run gives it the "
		                "first of them.",
		    .environment = {.dispenserGrid = false},
		    .framing = {.shot = Shot::Overview, .include = {{-15.0f, 25.0f}, {10.0f, 45.0f}}, .distance = 0.6f},
		    .creatures = {Caster(k_Watcher, "watcher")},
		    .dispensers = {{.type = MagicType::Water, .offset = k_Globe, .bubbleHeight = 3.0f}},
		    .commands = {{.kind = Kind::PointerTo, .delaySeconds = 1.0f, .thing = globe},
		                 {.kind = Kind::PointerPress,
		                  .delaySeconds = 0.5f,
		                  .waitUntilFree = true,
		                  .value = k_ActionButton,
		                  .thing = globe},
		                 {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = k_ActionButton},
		                 {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .thing = watcher},
		                 {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .value = k_ActionButton},
		                 {.kind = Kind::PointerRelease, .delaySeconds = 4.0f, .value = k_ActionButton}},
		    .logSightings = true,
		});
	}
}
