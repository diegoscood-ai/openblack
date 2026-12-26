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
#include <optional>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Creature/CreatureFight.h"
#include "Creature/CreatureLayers.h"
#include "Creature/CreatureTurnToFace.h"
#include "Creature/FightMarks.h"
#include "ECS/Components/KeptKnockOut.h"

namespace openblack::ecs::components
{

/// A creature in a fight, from the face-off with its opponent until it has finished showing off or walked off. Its mind
/// leaves it alone meanwhile.
///
/// The creature that starts the fight leads the steps before the duel, and tells the other creature when to do each one:
/// 1. On its first turn it asks the other creature, on its second it tells the mind of the other creature to stand
///    still, on its third it tells the other creature to turn to face it, and from its fourth it turns to face the other
///    creature itself.
/// 2. Both taunt or make the rude gesture.
/// 3. The arena appears and the first creature points at it.
/// 4. Both walk to their places, and the first creature waits for the other.
/// 5. Both turn to face each other again. Then the other creature starts its duel, and the first creature starts its
///    duel when its body lets it.
struct CreatureFighting
{
	enum class Stage : uint8_t
	{
		/// Turning to face the opponent
		FaceOff,
		/// Taunting the opponent or making the rude gesture at it
		Taunt,
		/// The creature that started the fight points at the arena that appeared
		Point,
		/// Walking to its place in the arena
		Approach,
		/// Waiting for the other creature
		Ready,
		/// Turning to face the opponent again in the arena
		Square,
		Duel,
		/// Having won: finishing, then leaving the fight, its mind made to show off at the loser or to have a poo on it
		Celebrate,
		/// After a fight that ended otherwise: finishing, then happy or sad
		Respond,
	};
	Stage stage {Stage::FaceOff};
	entt::entity opponent {entt::null};
	creature_fight::Arena arena {};
	/// Whether this creature started the fight and made the arena, taking its place to the east of the middle
	bool madeArena {false};
	/// Whether the creature has had its first order of the fight. The first creature has, from the start; the other
	/// carries on with what it did, its walk and its hands its own, until it is told to turn to face the first
	bool ordered {false};
	/// Whether the fight still waits for its arena, which appears at the end of the first creature's taunt. Until then the
	/// fight has no arena on the game's list
	bool awaitsArena {false};
	/// The arena the fight took was already there: a land's (its entity) or another fight's (the creature that made it);
	/// none when the fight made its own
	entt::entity tookArenaOf {entt::null};
	/// The arena as a thing of the game's list, whose fight reaction villagers take up to watch the fight: the land's arena
	/// it took, or the thing its own fight made (components::CreatureFightArena)
	entt::entity arenaThing {entt::null};
	/// The fights are counted as their arenas appear, from 1: the arena a later fight takes holds that fight's two
	/// creatures
	uint32_t startCount {0};
	creature_fight::Fighter fighter {};
	/// How far each of its blows reaches and where it lands, measured as the fight starts, and when in each blow it
	/// lands, by the blow's place from the first
	std::vector<creature_fight::Reach> reaches;
	std::array<float, creature_fight::animations::k_AttackCount> hitTimesMs {};
	/// How each blow's striking bone moves into its moment, in the creature's own body, which picks the way its victim
	/// reels (creature_fight::RecoilDirectionOf); none for a blow not measured
	std::array<glm::vec3, creature_fight::animations::k_AttackCount> hitMoves {};
	bool measured {false};
	/// Seconds in the stage, and until it next shows its anger in its face
	float stageSeconds {0.0f};
	float faceSeconds {0.0f};
	/// Whether it has been told what to do in this stage yet, and has taunted its opponent
	bool played {false};
	bool taunted {false};
	/// Whether the step that the creature does now shows anger in its face
	bool angerShown {false};
	/// Its turn to face the opponent in the face-off or in the arena, and the game turns of that stage so far
	creature_turn_to_face::Turn faceTurn {};
	uint32_t faceOffTurns {0};
	/// The game turns left of the first creature's point at the arena
	uint32_t pointTurns {0};
	/// Whether its taunt before the fight is the rude gesture, drawn as the fight starts
	bool rude {false};
	/// Whether its life has paid for the fight and its mind learnt from it
	bool ended {false};
	/// Whether it has shown how it feels after a fight that ended otherwise, happy or sad: left with no more life than its
	/// opponent, it is then made afraid of it
	bool responded {false};
	/// Where it stood as the fight started, the home it is taken to when it has no other
	glm::vec3 startPosition {0.0f};
	/// The fighter's animation time at the start of this turn, which frames are drawn on from
	float drawFromMs {0.0f};
	/// What of its animation's time the fight moved on this turn, the stretches its sounds are played over as the
	/// game's body passes its animation's sound moments; none for a turn it did not move
	std::optional<creature_layers::TimeAdvance> soundAdvance;
	/// The marks of the player's presses for this fighter's queued moves
	creature_fight_marks::Marks marks {};
};
/// Whether a fighter is in one of the steps before the duel
[[nodiscard]] constexpr bool IsLeadIn(CreatureFighting::Stage stage)
{
	return stage < CreatureFighting::Stage::Duel;
}

/// What a creature has learnt of fighting, kept between fights
struct CreatureFightRecord
{
	/// How it leans in fights, from -1 (defensive) to 1 (aggressive), which the temple's belts show: what it has learnt,
	/// changed as each move is looked at in its queue
	float tendency {0.0f};
	/// The lean it chooses its moves by in a fight: what it had learnt as it last started a fight itself (none before);
	/// a fight it is asked into leaves it as it was
	float choosingTendency {0.0f};
	//// Battles fought: one more at each of its duels' start
	uint32_t fights {0};
	uint32_t wins {0};
	/// Seconds since its last fight ended
	float secondsSinceFight {creature_fight::k_SecondsBetweenFights};
	/// The game turn a blow in a fight last landed on it, blocked or not; 0 before any. Villagers watching its fights cheer
	/// or despair by it
	uint32_t struckTurn {0};
};

/// The arena a creature fight made, as a thing of the game's list: it starts its fight reaction as it is made, which
/// villagers take up to watch, and goes with its reaction once its maker has left that fight
struct CreatureFightArena
{
	/// The creature whose fight made it
	entt::entity maker {entt::null};
	/// Its middle in map units (x, z) and its radius
	glm::ivec2 place {0};
	float radius {0.0f};
};

/// A creature's fight health outside a fight: its fighter's health as it left its last fight (ended or not), or what a
/// script set since. Made by the first of those; a creature without it has full fight health. A fight starts from the
/// creature's life instead, and its fighter's health is the one in play until it leaves the fight
struct CreatureFightHealth
{
	float health {1.0f};
};

/// A creature knocked out: lying where it fell, then taken home, resting there until better, and getting up again
struct CreatureKnockedOut
{
	enum class Stage : uint8_t
	{
		Lying,
		/// Fading out where it lies and back in at home
		FadingOut,
		FadingIn,
		/// Lying at home a few seconds
		Waiting,
		Resting,
		GettingUp,
	};
	Stage stage {Stage::Lying};
	float seconds {0.0f};
	/// Only a script kills a creature for good: it never gets up
	bool permanent {false};
	/// Where it is taken, if it is taken home
	std::optional<glm::vec3> home;
	/// Game turns left of fizzing out of sight, or back in at home
	uint16_t fizzTurns {0};
	/// A faint goes as its Die action's steps were laid: it lies this many whole turns once it is first seen lying, the
	/// turns by the size it is drawn at; a knock-out with none lies the seconds of its own size from the faint
	std::optional<int32_t> lieTurns;
	bool seenLying {false};
	/// Whether its lie's turns have started to count down, from the turn after it was first seen lying
	bool lieCounting {false};
	/// Whether it rests at home, decided as its steps were laid: as it fainted, or as a Die action was forced on it
	std::optional<bool> rests;
	/// The turns left of its wait at home, counted only while its body is free or lies dead (none until the wait
	/// starts), and whether the wait is over: the spells are then waited for, from the turn after
	std::optional<int32_t> homeWaitTurns;
	bool homeWaited {false};
	/// Whether its faint starts again on its next turn, as a load at the faint's step leaves it: the side it falls to
	/// drawn then, the fall played from its start and those near it reacting as to a death
	bool restartFaint {false};
	/// The turns it has rested at home so far, the tries to lie down in the sleep pose included
	uint32_t restTurns {0};
	/// Whether its rest has started the sleep pose: until its body is free to start it, it tries again each turn and does
	/// not heal
	bool restPosed {false};
	/// At home, before it rests or gets up, the spells on it and on the thing the action is done to are brought to their
	/// end, until neither has any left; done to a thing that is not a creature, it never gets past this. None: the
	/// creature itself, as a faint is done to
	std::optional<entt::entity> actedOn;
};

} // namespace openblack::ecs::components
