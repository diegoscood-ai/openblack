/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureOddAgendas.h"

#include "Creature/CreatureEmoteAgendas.h"
#include "Creature/CreatureLayers.h"

using namespace openblack;
using namespace openblack::creature_odd;
using creature_face::Cue;
using creature_mind::Effect;
using creature_mind::Eyes;
using creature_mind::Gaze;
using creature_mind::Movement;
namespace animations = openblack::creature_layers::animations;

std::vector<Step> creature_odd::ShowLearntLesson()
{
	return {{.kind = Step::Kind::Action, .animation = animations::k_Scratch, .face = Cue::Smile}};
}

std::vector<Step> creature_odd::LookConfused(std::optional<glm::vec2> camera)
{
	const Gaze atCamera {.camera = true};
	std::vector<Step> agenda;
	if (camera.has_value())
	{
		agenda.push_back(
		    {.kind = Step::Kind::Move, .movement = {.kind = Movement::Kind::TurnToFace, .point = *camera}, .gaze = atCamera});
	}
	agenda.push_back({.kind = Step::Kind::Action, .animation = animations::k_Scratch, .face = Cue::Puzzled, .gaze = atCamera});
	agenda.push_back({.kind = Step::Kind::Action, .animation = animations::k_Confused, .face = Cue::Puzzled, .gaze = atCamera});
	return agenda;
}

std::vector<Step> creature_odd::BehaveStrangely(float turnsPerSecond, const Random& random)
{
	std::vector<Step> agenda {
	    // The stare is the camera look's own five whole seconds (k_StrangeStareSeconds)
	    // the stare is the main step, unless the faint below follows, which then is
	    {.kind = Step::Kind::LookAtCamera,
	     .face = Cue::Curiosity,
	     .heldEyes = Eyes::Stoned,
	     .gaze = Gaze {.camera = true},
	     .main = true},
	    {.kind = Step::Kind::Action, .animation = animations::k_Happy, .heldEyes = Eyes::Stoned},
	};
	// One time in two it faints. The five to ten seconds that it was to lie, in whole turns, are drawn, but it gets up
	// as soon as it lies and never waits them
	if (random(2) == 0)
	{
		const float lie = k_StrangeFaintSeconds + creature_emote::FloatRandom(random, k_StrangeFaintExtraSeconds);
		agenda.push_back({.kind = Step::Kind::Static,
		                  .seconds = creature_emote::WholeTurnSeconds(lie, turnsPerSecond),
		                  .sequence = {animations::k_Faint, animations::k_Faint, animations::k_GetUp},
		                  .holdLoop = true,
		                  .mirrorAtRandom = true,
		                  .closedEyes = true,
		                  .heldEyes = Eyes::Stoned,
		                  .faint = true,
		                  .main = true});
		agenda.front().main = false;
	}
	agenda.push_back(
	    {.kind = Step::Kind::Action, .animation = animations::k_Confused, .sleepyEyes = true, .face = Cue::Grimace});
	agenda.push_back(
	    {.kind = Step::Kind::Action, .animation = animations::k_Confused, .face = Cue::Grimace, .heldEyes = Eyes::Stoned});
	return agenda;
}
