/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/
// Miracles under way kept in a saved game, as a land timeline on the game's own Land 1 with the SkipBox answered 3
// (docs/wiki/project/scenarios.md, "Playing a timeline on a land"): one seed after another given to the hand as a
// bubble's would be and poured on the field where the creatures are chosen, the quick save taken with them still
// running, so a load of the save shows what comes back. A forest, a teleport stone and a flock of birds are poured,
// and the game saved while the flock flies; a storm and a spiritual shield, which a pour does not cast, are sized by a
// circle drawn with the Action button held; then the game is saved again; then a lightning bolt is poured and the game
// saved a third time while it strikes; then food, wood, a heal (over two villagers made for it), a fireball and water
// are poured along a second row, the game saved as each is let go while it is under way, a physical shield and a
// tornado (the storm's second power-up) sized by circles, and a blast poured and saved at once. Each save takes the
// place of the one before in the quick save's slot, so a run cut just after a save leaves that one in it.
#include <cmath>
#include <cstddef>
#include <cstdint>

#include <array>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>

#include "Enums.h"
#include "Input/BindableActions.h"
#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;

/// The Action (right) button
constexpr size_t k_ActionButton = 3;
/// A point of the field where the creatures are chosen, inside the camera's fence at the land's start (a camera put
/// outside it is pushed back in, and the hand then misses the point), where the miracles are poured
constexpr glm::vec2 k_Field {2120.0f, 3090.0f};
/// How far apart along the field the miracles are poured
constexpr float k_Step = 15.0f;
/// How long the Action button pours a miracle
constexpr float k_PourSeconds = 3.5f;
/// How far south of the row the heal's villagers stand: inside the cells its search walks from the pour
constexpr float k_HealSearchShift = 6.0f;
/// The storm seed's power-up that makes a tornado (its base is the storm, its first the lightning storm)
constexpr int k_TornadoPowerUp = 1;

/// The hand lets go of what it holds and the timeline waits for it to hold nothing: a seed the hand keeps while its
/// chants last (the bolt, the water) stays in it until it is pressed or let go, and the hand takes no other seed
/// meanwhile
void EmptyTheHand(std::vector<Command>& all)
{
	all.push_back({.kind = Kind::HandDrop, .delaySeconds = 0.5f});
	all.push_back({.kind = Kind::WaitHandEmpty, .waitUntilFree = true});
}

/// The camera put 70 south of a point and 45 up, looking at it
Command CameraSouthOf(glm::vec2 at, float delay)
{
	return {.kind = Kind::CameraTo, .delaySeconds = delay, .eye = {at.x, 45.0f, at.y - 70.0f}, .look = {at.x, 5.0f, at.y}};
}

/// The quick save, as its keys ask for it
Command QuickSave(float delay)
{
	return {.kind = Kind::PressKey, .delaySeconds = delay, .value = static_cast<size_t>(input::BindableActionMap::QUICK_SAVE)};
}

/// A seed given to the hand as a bubble's would be, the hand held over the point, the Action button held while it
/// pours, then let go, quick saved at once if asked (with the miracle just under way); then the hand lets go of what it
/// still keeps and the timeline waits for it to be empty, so that the next seed, a circle's too, comes to an empty hand
void Pour(std::vector<Command>& all, SpellSeedType seed, glm::vec2 at, float delay, bool saveAtLetGo = false)
{
	all.push_back({.kind = Kind::HoldSeed, .delaySeconds = delay, .value = static_cast<size_t>(seed)});
	all.push_back(CameraSouthOf(at, 1.0f));
	all.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = at});
	all.push_back({.kind = Kind::PointerPress, .delaySeconds = 1.0f, .waitUntilFree = true, .value = k_ActionButton});
	all.push_back({.kind = Kind::PointerRelease, .delaySeconds = k_PourSeconds, .value = k_ActionButton});
	if (saveAtLetGo)
	{
		all.push_back(QuickSave(0.1f));
	}
	all.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
	EmptyTheHand(all);
}

/// A seed that a circle sizes (a storm, a tornado, a shield): given to the hand, at a power-up if asked, the pointer
/// put on the land at the middle of the screen, where the camera looks at the point, and the circle drawn round it with
/// the Action button held; letting go casts it there at the circle's size
void Circle(std::vector<Command>& all, SpellSeedType seed, glm::vec2 at, float delay, std::optional<int> powerUp = std::nullopt)
{
	all.push_back({.kind = Kind::HoldSeed, .delaySeconds = delay, .value = static_cast<size_t>(seed)});
	all.back().powerUp = powerUp;
	all.push_back(CameraSouthOf(at, 1.0f));
	all.push_back({.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = {0.5f, 0.5f}});
	all.push_back({.kind = Kind::DrawGesture, .delaySeconds = 1.0f, .value = static_cast<size_t>(GestureType::Circle)});
}

std::vector<Command> MiraclesKept()
{
	std::vector<Command> all;
	float along = 0.0f;
	for (const auto seed : {SpellSeedType::Nature, SpellSeedType::Teleport, SpellSeedType::FlockFlying})
	{
		Pour(all, seed, {k_Field.x + along, k_Field.y}, all.empty() ? 3.0f : 1.0f);
		along += k_Step;
		// the flock flies for 25 seconds only, so it is saved as soon as it is poured, before any other miracle
		if (seed == SpellSeedType::FlockFlying)
		{
			all.push_back(QuickSave(0.5f));
		}
	}
	for (const auto seed : {SpellSeedType::Storm, SpellSeedType::Shield})
	{
		// the seed is given once the drawing before it has ended
		Circle(all, seed, {k_Field.x + along, k_Field.y}, 3.0f);
		all.at(all.size() - 4).waitUntilFree = true;
		along += 2.0f * k_Step;
	}
	all.push_back(QuickSave(3.0f));
	all.back().waitUntilFree = true;
	// saved again with the bolt still striking, as soon as the pour is let go
	Pour(all, SpellSeedType::LightningBolt, {k_Field.x - k_Step, k_Field.y}, 3.0f, true);
	// the other miracles a hand pours, along a second row north of the first, each quick saved as soon as its pour is let
	// go, while it is under way (a later save finds none of them, as they end within seconds); a physical shield at the
	// row's east end and a tornado west of the bolt, each sized by a circle; the blast last, quick saved at its let go too
	const float row = k_Field.y + 2.0f * k_Step;
	along = 0.0f;
	for (const auto seed :
	     {SpellSeedType::Food, SpellSeedType::Wood, SpellSeedType::Heal, SpellSeedType::Fire, SpellSeedType::Water})
	{
		// a heal is only made with someone to heal under it: two villagers made there just before its seed, a little south
		// of the row, in the four cells the heal's search walks from where the pour lands (its spiral goes west and south)
		if (seed == SpellSeedType::Heal)
		{
			for (const float side : {-2.0f, 2.0f})
			{
				all.push_back({.kind = Kind::ScriptCreate,
				               .delaySeconds = 1.0f,
				               .point = {k_Field.x + along + side, row - k_HealSearchShift},
				               .value = static_cast<size_t>(script::ObjectType::Villager),
				               .subtype = static_cast<uint32_t>(VillagerInfo::CelticFarmerMale)});
			}
			// where each stands a second later, and whether the map's cells hold it, as the heal's search reads them
			for (const float side : {-2.0f, 2.0f})
			{
				all.push_back(
				    {.kind = Kind::LogThingPose,
				     .delaySeconds = 1.0f,
				     .thing = testbed_land_timeline::ThingNear {.type = script::ObjectType::Villager,
				                                                .point = {k_Field.x + along + side, row - k_HealSearchShift},
				                                                .radius = 1.5f}});
			}
		}
		Pour(all, seed, {k_Field.x + along, row}, 3.0f, true);
		along += k_Step;
	}
	Circle(all, SpellSeedType::PhysicalShield, {k_Field.x + along, row}, 3.0f);
	all.at(all.size() - 4).waitUntilFree = true;
	Circle(all, SpellSeedType::Storm, {k_Field.x - 2.0f * k_Step, k_Field.y}, 3.0f, k_TornadoPowerUp);
	all.at(all.size() - 4).waitUntilFree = true;
	// the blast's seed given once the circle's drawing has ended, poured at the row's west end as the bolt was
	const auto blast = all.size();
	Pour(all, SpellSeedType::BeamExplosion, {k_Field.x - k_Step, row}, 3.0f, true);
	all.at(blast).waitUntilFree = true;
	return all;
}

/// Where the player's creature is put for the lightning: on the field, inside the camera's fence
constexpr glm::vec2 k_StruckCreature = k_Field;
/// Where the bolt is poured: 25 south of the creature, so that it stands well ahead of the hand and within the bolt's
/// search radius
constexpr glm::vec2 k_PourBelow {k_StruckCreature.x, k_StruckCreature.y - 25.0f};
/// The camera's turn for the second bolt: the creature 0.3 off the camera's heading, outside the hand bolt's cone of 0.2
constexpr float k_OffTheLine = 0.3f;

/// A lightning bolt poured at the point with the camera 70 back and 45 up, its line turned by `turn` from the north:
/// the seed given to the hand, the hand held over the point, the Action button held while it pours, then let go
void PourLightning(std::vector<Command>& all, float turn, float delay)
{
	constexpr float k_Back = 70.0f;
	const glm::vec2 eye = k_PourBelow - k_Back * glm::vec2(std::sin(turn), std::cos(turn));
	all.push_back({.kind = Kind::HoldSeed, .delaySeconds = delay, .value = static_cast<size_t>(SpellSeedType::LightningBolt)});
	all.push_back({.kind = Kind::CameraTo,
	               .delaySeconds = 1.0f,
	               .eye = {eye.x, 45.0f, eye.y},
	               .look = {k_PourBelow.x, 5.0f, k_PourBelow.y}});
	all.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_PourBelow});
	all.push_back({.kind = Kind::PointerPress, .delaySeconds = 1.0f, .waitUntilFree = true, .value = k_ActionButton});
	all.push_back({.kind = Kind::PointerRelease, .delaySeconds = k_PourSeconds, .value = k_ActionButton});
	all.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
	EmptyTheHand(all);
}

/// The creature at its pen at the punishment lesson (refs/story/natural_saves/land1_after_eating), and the point 25 south
/// of it where the bolts are poured: the creature stays at the pen, so the casts need no move
constexpr glm::vec2 k_PenCreature {1896.68f, 2524.78f};
constexpr glm::vec2 k_PenPour {k_PenCreature.x, k_PenCreature.y - 25.0f};
/// The run's clock is the land's from its start; the save is loaded at frame 300, so the first cast waits for it
constexpr float k_AfterTheLoad = 15.0f;

/// A lightning bolt poured at the pen's point with the camera 45 back and 58 up looking at it, its line turned by `turn`
/// from the north, as the original's shots of the same save: the seed given to the hand, the hand over the point, the
/// Action button held while it pours, then let go
void PourLightningAtThePen(std::vector<Command>& all, float turn, float delay)
{
	constexpr float k_Back = 45.0f;
	const glm::vec2 eye = k_PenPour - k_Back * glm::vec2(std::sin(turn), std::cos(turn));
	all.push_back({.kind = Kind::HoldSeed, .delaySeconds = delay, .value = static_cast<size_t>(SpellSeedType::LightningBolt)});
	all.push_back({.kind = Kind::CameraTo,
	               .delaySeconds = 1.0f,
	               .eye = {eye.x, 58.0f, eye.y},
	               .look = {k_PenPour.x, 29.0f, k_PenPour.y}});
	all.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_PenPour});
	all.push_back({.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = k_ActionButton});
	all.push_back({.kind = Kind::PointerRelease, .delaySeconds = k_PourSeconds, .value = k_ActionButton});
	all.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
	EmptyTheHand(all);
}

std::vector<Command> LightningAtThePen(float turn)
{
	std::vector<Command> all;
	PourLightningAtThePen(all, turn, k_AfterTheLoad);
	return all;
}

std::vector<Command> LightningAtTheCreature()
{
	std::vector<Command> all {{.kind = Kind::ClickTexts, .value = 1}};
	// [shortcut] the player's creature put on the field, where a player would lead it
	all.push_back({.kind = Kind::MoveThing, .delaySeconds = 3.0f, .point = k_StruckCreature});
	// [real] the bolt poured with the creature straight ahead along the camera's line, then with the camera turned so
	// that the creature lies 0.3 off it
	PourLightning(all, 0.0f, 2.0f);
	PourLightning(all, k_OffTheLine, 5.0f);
	return all;
}
/// Land 5's Aztec town, Nemesis's own (the land's town 2), whose wonder is the one the lands' scripts make built, and a
/// place on the open land west of it for a blast
constexpr glm::vec2 k_NemesisTown {3151.21f, 2608.81f};
constexpr glm::vec2 k_BlastPoint {3080.0f, 2560.0f};
/// More belief in the player than any god holds there, as impressing the town would give, and the time its next fold takes
constexpr float k_TownWinningBelief = 100.0f;
constexpr float k_TownFoldSeconds = 20.0f;
// the library save is loaded by a quick load at frame 300, after the timeline's clock has started: the first step waits
// past it, so that it reaches the save's town and not the land's start
constexpr float k_AfterTheLoadSeconds = 8.0f;

/// The land's three other towns the land's script names, whose taking makes the wonders active: until all three are the
/// player's, the script takes back any belief in the player Nemesis's town gains
constexpr std::array<glm::vec2, 3> k_TownsBeforeNemesis {
    {{2637.484f, 3747.7695f}, {2220.5083f, 2633.8025f}, {1678.1516f, 2322.4634f}}};
/// The time a town's taking gives the land's script for its scene of texts and camera moves, before the next town
constexpr float k_TakenSceneSeconds = 45.0f;

/// [shortcut] a town given more belief in the player than in anyone, as impressing it would give; its fold hands it to
/// the player, and the owner is read after it
void WinTown(std::vector<Command>& all, glm::vec2 point, float delaySeconds)
{
	using testbed_land_timeline::ThingNear;
	const auto town = ThingNear {.type = script::ObjectType::Town, .point = point, .radius = 100.0f};
	all.push_back({.kind = Kind::TownGainsBelief,
	               .player = PlayerNames::PLAYER_ONE,
	               .delaySeconds = delaySeconds,
	               .amount = k_TownWinningBelief,
	               .thing = town});
	all.push_back({.kind = Kind::TownOwner,
	               .player = PlayerNames::PLAYER_ONE,
	               .delaySeconds = k_TownFoldSeconds,
	               .value = k_TownOwnerReadOnly,
	               .thing = town});
}

std::vector<Command> BlastAfterTheWonder()
{
	std::vector<Command> all {{.kind = Kind::ClickTexts, .value = 1}};
	// the three other towns first, each with the time its scene takes, so that the land's script makes the wonders
	// active; then Nemesis's town, whose fold hands it and its Aztec wonder to the player
	float delay = k_AfterTheLoadSeconds;
	for (const auto& point : k_TownsBeforeNemesis)
	{
		WinTown(all, point, delay);
		delay = k_TakenSceneSeconds;
	}
	WinTown(all, k_NemesisTown, k_TakenSceneSeconds);
	// [real] then a blast poured by the pointer on the open land beside it, at the player's Aztec power the wonder gives
	// the land's scenes that the town's taking starts (its reward and the big fight's opening) hold the camera behind
	// their cinema bars: the pour waits until no script holds them, so that its camera and pointer are its own
	all.push_back({.kind = Kind::WaitNoWideScreen, .delaySeconds = k_TownFoldSeconds, .waitUntilFree = true});
	Pour(all, SpellSeedType::BeamExplosion, k_BlastPoint, 1.0f);
	return all;
}
} // namespace

void testbed_scenarios::AddLandMiraclesKeptScenarios(std::vector<Scenario>& all)
{
	all.push_back({
	    .id = "story.blast_after_the_wonder_land5",
	    .name = "Land 5: a blast poured once Nemesis's town and its Aztec wonder are the player's",
	    .facet = Facet::Story,
	    .description = "Played from refs/story/natural_saves/land5_curse_after_first_night through nat_load.sh with "
	                   "NAT_TIMELINE=story.blast_after_the_wonder_land5 and OPENBLACK_SPELL_TRACE. The land's three other "
	                   "towns the script names are given the player's belief one by one, as impressing them would, so that "
	                   "the script makes the wonders active; then Nemesis's own town, the "
	                   "land's Aztec town with the one wonder the lands' scripts make built, is given the player's belief "
	                   "as impressing it would, and its owner read; then a blast seed is given to the hand and poured "
	                   "beside the town by the pointer.",
	    .expected = "The town's fold hands it to the player, and the log says its wonder's power is given to player 0 for "
	                "the Aztec tribe; the blast, which only the Aztec power multiplies, is cast at that power: its "
	                "strength and its shock wave's reach grow with it. Winning the town also starts the big fight.",
	    .commands = BlastAfterTheWonder(),
	    .onLand = true,
	});
	all.push_back({
	    .id = "story.miracles_kept_land1",
	    .name = "Land 1: miracles under way kept in a quick save",
	    .facet = Facet::Story,
	    .description = "Played on Land 1 with the SkipBox answered 3, as land:Land1.txt:<frames>:skip=3/30:"
	                   "timeline=story.miracles_kept_land1, in a run that keeps the player's profile. Pours a forest, a "
	                   "teleport stone and a flock of birds along the field where the creatures are chosen, quick saving "
	                   "while the flock flies, then sizes a storm and a spiritual shield there with a circle, each seed "
	                   "given to the hand as a bubble's would be, and quick saves; then pours a lightning bolt and quick "
	                   "saves again while it strikes; then pours food, wood, a heal (over two villagers made for it), a "
	                   "fireball and water along a second row, sizes a physical shield there and a tornado (the storm "
	                   "at its second power-up) west of the bolt with circles, pours a blast; it quick saves as each of "
	                   "the second row's pours and the blast's is let go.",
	    .expected = "Each seed comes into the hand and its miracle starts where it is poured; each quick save is "
	                "written into slot 19 with its miracles running, the first with the flock flying, the third with "
	                "the bolt under way, each of the second row's with its own miracle just under way, the last with the "
	                "blast, the physical shield and the tornado. A load of any of them has them running again.",
	    .commands = MiraclesKept(),
	    .onLand = true,
	});
	all.push_back({
	    .id = "story.lightning_at_the_creature_land1",
	    .name = "Land 1: a lightning bolt poured with the player's creature ahead, then 0.3 off the camera's line",
	    .facet = Facet::Story,
	    .description = "Played on Land 1 with the SkipBox answered 3, as land:Land1.txt:<frames>:skip=3/30:"
	                   "timeline=story.lightning_at_the_creature_land1, with OPENBLACK_LIGHTNING_AIM_TRACE. The player's "
	                   "creature is put on the field where the creatures are chosen; a lightning bolt is given to the hand "
	                   "and poured 25 south of it with the camera looking north along the line to it, then a second with "
	                   "the camera turned so that the creature lies 0.3 off the camera's heading.",
	    .expected = "As the original's hand bolt aims along the camera's heading in a cone of 0.2: the first bolt finds "
	                "the creature in the cone and every fork goes to it; the second finds it outside the cone and "
	                "strikes the ground ahead instead.",
	    .commands = LightningAtTheCreature(),
	    .onLand = true,
	});
	all.push_back({
	    .id = "story.lightning_at_the_pen_land1",
	    .name = "Land 1, at the pen: a lightning bolt poured with the creature straight ahead",
	    .facet = Facet::Story,
	    .description =
	        "Played from refs/story/natural_saves/land1_after_eating through nat_load.sh with "
	        "NAT_TIMELINE=story.lightning_at_the_pen_land1 and OPENBLACK_LIGHTNING_AIM_TRACE. Once the save is loaded, a "
	        "lightning bolt is given to the hand and poured 25 south of the creature at its pen, the camera 45 "
	        "back looking at the point, its line to the north, as the original's shots of the same save.",
	    .expected = "As the original's hand bolt aims along the camera's heading in a cone of 0.2: straight ahead, the "
	                "bolt finds the creature in the cone; turned, it finds it outside the cone and strikes ahead.",
	    .commands = LightningAtThePen(0.0f),
	    .onLand = true,
	});
	all.push_back({
	    .id = "story.lightning_at_the_pen_off_land1",
	    .name = "Land 1, at the pen: a lightning bolt poured with the camera turned 0.3",
	    .facet = Facet::Story,
	    .description =
	        "Played from refs/story/natural_saves/land1_after_eating through nat_load.sh with "
	        "NAT_TIMELINE=story.lightning_at_the_pen_off_land1 and OPENBLACK_LIGHTNING_AIM_TRACE. Once the save is loaded, a "
	        "lightning bolt is given to the hand and poured 25 south of the creature at its pen, the camera 45 "
	        "back looking at the point, its line turned 0.3 from the north, as the original's shots of the same save.",
	    .expected = "As the original's hand bolt aims along the camera's heading in a cone of 0.2: straight ahead, the "
	                "bolt finds the creature in the cone; turned, it finds it outside the cone and strikes ahead.",
	    .commands = LightningAtThePen(k_OffTheLine),
	    .onLand = true,
	});
}
