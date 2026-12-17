/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>
#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <array>
#include <bit>
#include <limits>
#include <numbers>
#include <optional>
#include <string_view>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <gtest/gtest.h>

#include "3D/MapCoords.h"
#include "Common/GameDistance.h"
#include "Creature/CreatureCastAgenda.h"
#include "Creature/CreatureCastMoves.h"
#include "Creature/CreatureDesires.h"
#include "Creature/CreatureIdleMind.h"
#include "Creature/CreatureKindAgendas.h"
#include "Creature/CreatureLayers.h"
#include "Creature/CreaturePlanActions.h"
#include "Enums.h"

using namespace openblack;
using namespace openblack::creature_mind;
namespace cast_moves = openblack::creature_cast_moves;

namespace
{
Random Always(uint32_t value)
{
	return [value](uint32_t range) { return std::min(value, range - 1); };
}

/// A stand of one keyframe that turns every bone by `angles` (x, y, z) and moves it by its translation
skeletal_animation::Animation StandOf(const std::vector<glm::vec3>& translations, const std::vector<glm::vec3>& angles)
{
	skeletal_animation::Animation stand {.duration = 1000, .looping = true};
	for (uint32_t bone = 0; bone < translations.size(); ++bone)
	{
		stand.rotatedJoints.push_back(bone);
		stand.translatedJoints.push_back(bone);
	}
	stand.frames.push_back({.eulerAngles = angles, .translations = translations});
	return stand;
}

/// A root and a bone under it, both at rest where their parents are
const std::vector<uint32_t> k_TwoBones {skeletal_animation::k_NoParent, 0};

/// The bits of 5 times ModelInverseSquareRoot(1): a turn by nothing comes out of the normalisation of its rows a little
/// short, so a bone 5 out under a parent reaches out a little less
constexpr uint32_t k_FiveNormalised = 0x409FFFC4u;
} // namespace

TEST(CreatureCastAgenda, LightningFromFiftyBackingOffToTenMoreThanItsHeight)
{
	const auto agenda = CastAt(CastStyle::Lightning, 4, 0, 7, 15.0f, Always(1));
	ASSERT_EQ(agenda.size(), 4u);
	EXPECT_EQ(agenda[0].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_FLOAT_EQ(agenda[0].movement.maxDistance, 50.0f);
	EXPECT_EQ(agenda[0].face, creature_face::Cue::Anger);
	EXPECT_EQ(agenda[1].movement.kind, Movement::Kind::GetAwayFromObject);
	EXPECT_FLOAT_EQ(agenda[1].movement.maxDistance, 25.0f);
	EXPECT_EQ(agenda[2].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_FLOAT_EQ(agenda[2].seconds, 0.1f);
	EXPECT_EQ(agenda[3].kind, Step::Kind::Cast);
	EXPECT_EQ(agenda[3].cast.magicType, 4u);
	EXPECT_EQ(*agenda[3].cast.object, 7u);
	EXPECT_EQ(agenda[3].sequence, (std::array<size_t, 3> {40, 41, 42}));
	EXPECT_FLOAT_EQ(agenda[3].seconds, 3.0f);
}

TEST(CreatureCastAgenda, OneTimeInFiveItShowsHowItFeelsFirst)
{
	const auto playful = CastAt(CastStyle::Playful, 26, 0, 7, 10.0f, Always(0));
	ASSERT_EQ(playful.size(), 5u);
	EXPECT_EQ(playful[0].kind, Step::Kind::Action);
	EXPECT_EQ(playful[0].animation, 67u);
	EXPECT_FLOAT_EQ(playful[1].movement.maxDistance, 50.0f);
	EXPECT_FLOAT_EQ(playful[2].movement.maxDistance, 20.0f);
	EXPECT_EQ(playful[3].face, creature_face::Cue::Compassion);
	const auto helpful = CastAt(CastStyle::Helpful, 10, 0, 7, 10.0f, Always(0));
	EXPECT_EQ(helpful[0].animation, 64u);
	EXPECT_FLOAT_EQ(helpful[1].movement.maxDistance, 20.0f);
	// A power-up draws its gesture before casting
	const auto powered = CastAt(CastStyle::Helpful, 11, 1, 7, 10.0f, Always(1));
	ASSERT_EQ(powered.size(), 5u);
	EXPECT_EQ(powered[3].kind, Step::Kind::Gesture);
	EXPECT_EQ(powered[3].animation, 1u);
}

TEST(CreatureCastAgenda, TheMiracleIsCastAsThePoseLoopsAndHeldThirtyTurns)
{
	IdleMind mind;
	Plan(mind, Activity::Planned, {CastAt(CastStyle::Lightning, 4, 0, 7, 15.0f, Always(1)).back()});
	Senses senses {.seconds = 0.1f, .turnsPerSecond = 10};
	auto commands = Think(mind, senses, Always(0));
	ASSERT_TRUE(commands.startSequence.has_value());
	EXPECT_FALSE(commands.cast.has_value());
	senses.bodyBusy = true;
	commands = Think(mind, senses, Always(0));
	EXPECT_FALSE(commands.cast.has_value());
	senses.bodyLooping = true;
	commands = Think(mind, senses, Always(0));
	ASSERT_TRUE(commands.cast.has_value());
	EXPECT_EQ(commands.cast->magicType, 4u);
	for (int turn = 0; turn < 30; ++turn)
	{
		commands = Think(mind, senses, Always(0));
		EXPECT_FALSE(commands.releaseCast) << turn;
		// the pose's loop is held while the miracle is
		EXPECT_FALSE(commands.endSit) << turn;
	}
	commands = Think(mind, senses, Always(0));
	EXPECT_TRUE(commands.releaseCast);
	EXPECT_TRUE(commands.endSit);
	senses.bodyBusy = false;
	senses.bodyLooping = false;
	commands = Think(mind, senses, Always(0));
	EXPECT_FALSE(commands.releaseCast);
	EXPECT_EQ(mind.step, 1u);
	EXPECT_FALSE(mind.gaveUp);
}

TEST(CreatureCastAgenda, TheHoldIsTheStepsSecondsInTheGamesWholeTurns)
{
	const auto heldTurns = [](uint32_t turnsPerSecond) {
		IdleMind mind;
		Plan(mind, Activity::Planned, {CastAt(CastStyle::Lightning, 4, 0, 7, 15.0f, Always(1)).back()});
		Senses senses {.seconds = 0.1f, .turnsPerSecond = turnsPerSecond};
		Think(mind, senses, Always(0));
		senses.bodyBusy = true;
		senses.bodyLooping = true;
		const auto commands = Think(mind, senses, Always(0));
		EXPECT_TRUE(commands.cast.has_value());
		uint32_t turns = 0;
		while (!Think(mind, senses, Always(0)).releaseCast && turns < 1000)
		{
			++turns;
		}
		return turns;
	};
	EXPECT_EQ(heldTurns(10), 30u);
	// at 16 ms a turn the game has 62 whole turns a second, not 62.5
	EXPECT_EQ(heldTurns(1000 / 16), 186u);
	// with no turns a second it lets go on the next turn
	EXPECT_EQ(heldTurns(0), 0u);
}

TEST(CreatureCastAgenda, TheCastGrimacesAndItsPoseDrawsAVariantAsItStarts)
{
	const auto agenda = CastAt(CastStyle::Lightning, 4, 0, 7, 15.0f, Always(1));
	EXPECT_EQ(agenda.back().face, creature_face::Cue::Grimace);
	IdleMind mind;
	Plan(mind, Activity::Planned, {agenda.back()});
	std::vector<uint32_t> draws;
	const auto commands = Think(mind, Senses {.seconds = 0.1f, .turnsPerSecond = 10}, [&draws](uint32_t range) {
		draws.push_back(range);
		return 0u;
	});
	ASSERT_TRUE(commands.startSequence.has_value());
	ASSERT_TRUE(commands.face.has_value());
	// the grimace draws only the variety's step, then the pose's variant
	ASSERT_GE(draws.size(), 2u);
	EXPECT_EQ(draws[draws.size() - 2], k_FaceVarietyStep);
	EXPECT_EQ(draws.back(), 2u);
	EXPECT_EQ(std::ranges::count(draws, creature_face::k_IdleFaceCount), 0);
}

// The pose's start draws its variant on every turn it tries to start: each turn the body is still busy and refuses it
// takes one draw of two, and nothing else, before the turn it starts
TEST(CreatureCastAgenda, ThePoseDrawsItsVariantOnEveryTryToStart)
{
	IdleMind mind;
	Plan(mind, Activity::Planned, {CastAt(CastStyle::Lightning, 4, 0, 7, 15.0f, Always(1)).back()});
	std::vector<uint32_t> draws;
	const auto record = [&draws](uint32_t range) {
		draws.push_back(range);
		return 0u;
	};
	Senses senses {.seconds = 0.1f, .turnsPerSecond = 10, .bodyBusy = true};
	for (size_t turn = 1; turn <= 3; ++turn)
	{
		const auto commands = Think(mind, senses, record);
		EXPECT_FALSE(commands.startSequence.has_value());
		EXPECT_FALSE(mind.stepStarted);
		EXPECT_EQ(draws, std::vector<uint32_t>(turn, 2u));
	}
	senses.bodyBusy = false;
	ASSERT_TRUE(Think(mind, senses, record).startSequence.has_value());
	EXPECT_EQ(draws.back(), 2u);
}

TEST(CreatureCastAgenda, AMoveTheBodySaysFailedGivesUpTheRest)
{
	IdleMind mind;
	Plan(mind, Activity::Planned, CastAt(CastStyle::Playful, 30, 0, 7, 15.0f, Always(1)));
	Senses senses {.seconds = 0.1f};
	auto commands = Think(mind, senses, Always(0));
	ASSERT_TRUE(commands.move.has_value());
	EXPECT_EQ(commands.move->kind, Movement::Kind::GoNearObject);
	senses.subMove = SubMove::Running;
	(void)Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, 0u);
	senses.subMove = SubMove::Done;
	(void)Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, 1u);
	senses.subMove = SubMove::Running;
	(void)Think(mind, senses, Always(0));
	senses.subMove = SubMove::Failed;
	(void)Think(mind, senses, Always(0));
	EXPECT_TRUE(mind.gaveUp);
	EXPECT_EQ(mind.step, mind.agenda.size());
}

TEST(CreatureCastAgenda, FoodIsCastKindlyFromTwoAwayInTheScatteringPose)
{
	const auto agenda = CastFoodAt(0, 7, k_FoodGoNear);
	ASSERT_EQ(agenda.size(), 3u);
	// no feeling shown first and no backing off: it goes near, kind, then turns to it, kind, and holds still
	EXPECT_EQ(agenda[0].kind, Step::Kind::Move);
	EXPECT_EQ(agenda[0].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_EQ(*agenda[0].movement.object, 7u);
	EXPECT_FLOAT_EQ(agenda[0].movement.maxDistance, 2.0f);
	EXPECT_EQ(agenda[0].face, creature_face::Cue::Compassion);
	EXPECT_EQ(agenda[1].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(*agenda[1].movement.object, 7u);
	EXPECT_FLOAT_EQ(agenda[1].seconds, 0.1f);
	EXPECT_EQ(agenda[1].face, creature_face::Cue::Compassion);
	// food, in the scattering pose, held three seconds, grimacing
	EXPECT_EQ(agenda[2].kind, Step::Kind::Cast);
	EXPECT_EQ(agenda[2].cast.magicType, static_cast<uint32_t>(MagicType::Food));
	EXPECT_EQ(*agenda[2].cast.object, 7u);
	EXPECT_EQ(agenda[2].animation, 47u);
	EXPECT_EQ(agenda[2].sequence, (std::array<size_t, 3> {46, 47, 48}));
	EXPECT_FLOAT_EQ(agenda[2].seconds, 3.0f);
	EXPECT_EQ(agenda[2].face, creature_face::Cue::Grimace);
	// from twenty away at a sign that shows a need
	EXPECT_FLOAT_EQ(CastFoodAt(0, 7, k_FoodGoNearSign)[0].movement.maxDistance, 20.0f);
}

TEST(CreatureCastAgenda, FoodDrawsItsGestureOnlyWhenItHasOne)
{
	const auto agenda = CastFoodAt(3, 7, k_FoodGoNear);
	ASSERT_EQ(agenda.size(), 4u);
	EXPECT_EQ(agenda[2].kind, Step::Kind::Gesture);
	EXPECT_EQ(agenda[2].animation, 3u);
	EXPECT_EQ(agenda[3].kind, Step::Kind::Cast);
	for (const auto& step : CastFoodAt(0, 7, k_FoodGoNear))
	{
		EXPECT_NE(step.kind, Step::Kind::Gesture);
	}
}

TEST(CreatureCastAgenda, WaterIsCastFromTwiceItsHeightSmilingInTheScatteringPose)
{
	const auto agenda = CastWaterAt(7, 15.0f);
	ASSERT_EQ(agenda.size(), 3u);
	// going near it pulls no face
	EXPECT_EQ(agenda[0].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_FLOAT_EQ(agenda[0].movement.maxDistance, 30.0f);
	EXPECT_EQ(agenda[0].face, creature_face::Cue::None);
	EXPECT_EQ(agenda[1].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_FLOAT_EQ(agenda[1].seconds, 0.1f);
	EXPECT_EQ(agenda[1].face, creature_face::Cue::Smile);
	EXPECT_EQ(agenda[2].kind, Step::Kind::Cast);
	EXPECT_EQ(agenda[2].cast.magicType, static_cast<uint32_t>(MagicType::Water));
	EXPECT_EQ(*agenda[2].cast.object, 7u);
	EXPECT_EQ(agenda[2].sequence, k_ScatterPose);
	EXPECT_FLOAT_EQ(agenda[2].seconds, 3.0f);
	EXPECT_EQ(agenda[2].face, creature_face::Cue::Smile);
}

TEST(CreatureCastAgenda, TheScatteringPoseStartsAsTheCastStepStarts)
{
	for (const auto& cast : {CastFoodAt(0, 7, k_FoodGoNear).back(), CastWaterAt(7, 15.0f).back()})
	{
		IdleMind mind;
		Plan(mind, Activity::Planned, {cast});
		const auto commands = Think(mind, Senses {.seconds = 0.1f, .turnsPerSecond = 10}, Always(0));
		ASSERT_TRUE(commands.startSequence.has_value());
		EXPECT_EQ(*commands.startSequence, (std::array<size_t, 3> {46, 47, 48}));
		EXPECT_FALSE(commands.cast.has_value());
	}
}

TEST(CreatureCastAgenda, WaterOnItselfIsCastFromAClearSpotItGoesToFirst)
{
	const auto agenda = CastWaterOnItself(glm::vec2(5.0f, 6.0f), 3, 15.0f);
	ASSERT_EQ(agenda.size(), 3u);
	// to within twice its height of the spot, pulling no face
	EXPECT_EQ(agenda[0].kind, Step::Kind::Move);
	EXPECT_EQ(agenda[0].movement.kind, Movement::Kind::ToPoint);
	EXPECT_EQ(agenda[0].movement.point, glm::vec2(5.0f, 6.0f));
	EXPECT_FLOAT_EQ(agenda[0].movement.maxDistance, 30.0f);
	EXPECT_EQ(agenda[0].face, creature_face::Cue::None);
	// then water on itself in the scattering pose, smiling
	EXPECT_EQ(agenda[1].kind, Step::Kind::Cast);
	EXPECT_EQ(agenda[1].cast.magicType, static_cast<uint32_t>(MagicType::Water));
	EXPECT_EQ(*agenda[1].cast.object, 3u);
	EXPECT_EQ(agenda[1].sequence, k_ScatterPose);
	EXPECT_FLOAT_EQ(agenda[1].seconds, 3.0f);
	EXPECT_EQ(agenda[1].face, creature_face::Cue::Smile);
	// then its own fire stops
	EXPECT_EQ(agenda[2].kind, Step::Kind::CoolDown);
	EXPECT_FLOAT_EQ(k_WaterOnItselfClearWidth, 1.7f);
}

TEST(CreatureCastAgenda, AttacksFromFiveTimesItsHeightBackingOffToTwice)
{
	// A tornado, the lightning storm and the power-ups of the explosion
	const auto agenda = CastAt(CastStyle::Aggressive, 18, 0, 7, 10.0f, Always(0));
	ASSERT_EQ(agenda.size(), 5u);
	EXPECT_EQ(agenda[0].animation, 53u);
	EXPECT_EQ(agenda[0].face, creature_face::Cue::Anger);
	EXPECT_EQ(agenda[1].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_FLOAT_EQ(agenda[1].movement.maxDistance, 50.0f);
	EXPECT_EQ(agenda[2].movement.kind, Movement::Kind::GetAwayFromObject);
	EXPECT_FLOAT_EQ(agenda[2].movement.maxDistance, 20.0f);
	EXPECT_EQ(agenda[3].face, creature_face::Cue::Anger);
	EXPECT_EQ(agenda[4].cast.magicType, 18u);
	EXPECT_EQ(agenda[4].face, creature_face::Cue::Grimace);
}

TEST(CreatureCastAgenda, AnExplosionFromAHundredAngryOneTimeInThreeShownAmazed)
{
	uint32_t asked = 0;
	const auto agenda = CastAt(CastStyle::Explosion, 7, 0, 7, 10.0f, [&asked](uint32_t range) {
		asked = range;
		return 0u;
	});
	EXPECT_EQ(asked, 3u);
	ASSERT_EQ(agenda.size(), 5u);
	EXPECT_EQ(agenda[0].animation, 53u);
	EXPECT_EQ(agenda[0].face, creature_face::Cue::Amazed);
	EXPECT_FLOAT_EQ(agenda[1].movement.maxDistance, 100.0f);
	EXPECT_EQ(agenda[1].face, creature_face::Cue::Anger);
	EXPECT_FLOAT_EQ(agenda[2].movement.maxDistance, 20.0f);
	EXPECT_EQ(agenda[4].cast.magicType, 7u);
	EXPECT_EQ(agenda[4].face, creature_face::Cue::Grimace);
}

TEST(CreatureCastAgenda, AFireballFromAClearAreaNearItGettingAwayOnlyFromTheLiving)
{
	// At a living thing, angry: to the clear area, the anger (with an amazed face), away from the thing, the turn and the
	// cast
	const auto living = CastFireballAt(1, 0, 7, true, {30.0f, 40.0f}, 10.0f, Always(0));
	ASSERT_EQ(living.size(), 5u);
	EXPECT_EQ(living[0].movement.kind, Movement::Kind::ToPoint);
	EXPECT_EQ(living[0].movement.point, glm::vec2(30.0f, 40.0f));
	EXPECT_FLOAT_EQ(living[0].movement.maxDistance, 20.0f);
	ASSERT_TRUE(living[0].gaze.has_value());
	EXPECT_TRUE(living[0].gaze->goingTowards);
	EXPECT_EQ(living[1].kind, Step::Kind::Action);
	EXPECT_EQ(living[1].animation, 53u);
	EXPECT_EQ(living[1].face, creature_face::Cue::Amazed);
	EXPECT_EQ(living[2].movement.kind, Movement::Kind::GetAwayFromObject);
	EXPECT_FLOAT_EQ(living[2].movement.maxDistance, 20.0f);
	EXPECT_EQ(living[3].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(living[3].face, creature_face::Cue::Anger);
	EXPECT_EQ(living[4].kind, Step::Kind::Cast);
	EXPECT_EQ(living[4].cast.magicType, 1u);
	EXPECT_EQ(living[4].face, creature_face::Cue::Grimace);
	// At a thing not living, not angry: to the clear area, the turn and the cast
	const auto still = CastFireballAt(2, 0, 7, false, {30.0f, 40.0f}, 10.0f, Always(1));
	ASSERT_EQ(still.size(), 3u);
	EXPECT_EQ(still[1].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(still[2].cast.magicType, 2u);
}

TEST(CreatureCastAgenda, AShieldIsCastFromWhereItStandsTurningKindly)
{
	const auto agenda = CastShieldAt(19, 7);
	ASSERT_EQ(agenda.size(), 2u);
	EXPECT_EQ(agenda[0].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(agenda[0].face, creature_face::Cue::Compassion);
	EXPECT_EQ(agenda[1].kind, Step::Kind::Cast);
	EXPECT_EQ(agenda[1].cast.magicType, 19u);
	EXPECT_EQ(agenda[1].sequence, (std::array<size_t, 3> {40, 41, 42}));
	EXPECT_EQ(agenda[1].face, creature_face::Cue::Grimace);
}

TEST(CreatureCastAgenda, AForestIsScatteredAtThePlaceOfTheVillagerForFourSeconds)
{
	const glm::vec3 place {40.0f, 3.0f, 50.0f};
	const auto agenda = CastForestAt(13, 7, place, 15.0f);
	ASSERT_EQ(agenda.size(), 3u);
	EXPECT_EQ(agenda[0].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_EQ(*agenda[0].movement.object, 7u);
	EXPECT_FLOAT_EQ(agenda[0].movement.maxDistance, 37.5f);
	EXPECT_EQ(agenda[0].face, creature_face::Cue::None);
	// It looks where it goes as it walks towards the villager
	ASSERT_TRUE(agenda[0].gaze.has_value());
	EXPECT_EQ(agenda[0].gaze->object, std::optional<uint32_t>(7u));
	EXPECT_TRUE(agenda[0].gaze->goingTowards);
	// It turns to the villager, kind, and looks at it
	EXPECT_EQ(agenda[1].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(*agenda[1].movement.object, 7u);
	EXPECT_FLOAT_EQ(agenda[1].seconds, 0.1f);
	EXPECT_EQ(agenda[1].face, creature_face::Cue::Compassion);
	ASSERT_TRUE(agenda[1].gaze.has_value());
	EXPECT_EQ(agenda[1].gaze->object, std::optional<uint32_t>(7u));
	// It casts at the place, not at the villager, in the scattering pose, grimacing, for four seconds
	EXPECT_EQ(agenda[2].kind, Step::Kind::Cast);
	EXPECT_EQ(agenda[2].cast.magicType, 13u);
	EXPECT_FALSE(agenda[2].cast.object.has_value());
	ASSERT_TRUE(agenda[2].cast.place.has_value());
	EXPECT_EQ(*agenda[2].cast.place, place);
	EXPECT_EQ(agenda[2].sequence, k_ScatterPose);
	EXPECT_FLOAT_EQ(agenda[2].seconds, 4.0f);
	EXPECT_EQ(agenda[2].face, creature_face::Cue::Grimace);
	// It draws no gesture
	EXPECT_TRUE(std::ranges::none_of(agenda, [](const Step& step) { return step.kind == Step::Kind::Gesture; }));
	// Its build casts at the place of the cast, and can't without one
	namespace plan_actions = openblack::creature_plan_actions;
	const plan_actions::Executor forest {
	    .action = "Forest", .target = plan_actions::Target::Villager, .build = plan_actions::Build::CastForest};
	EXPECT_TRUE(plan_actions::IsCast(forest));
	plan_actions::CastInfo cast {.magicType = 13, .height = 15.0f};
	EXPECT_FALSE(plan_actions::Agenda(forest, 7u, {}, {}, Always(1), cast).has_value());
	cast.place = place;
	const auto built = plan_actions::Agenda(forest, 7u, {}, {}, Always(1), cast);
	ASSERT_TRUE(built.has_value());
	ASSERT_EQ(built->size(), 3u);
	EXPECT_EQ(*built->back().cast.place, place);
	// The game's row of the forest is cast that way, at a villager
	const auto* row = plan_actions::For("CastMagicForest");
	ASSERT_NE(row, nullptr);
	EXPECT_EQ(row->target, plan_actions::Target::Villager);
	EXPECT_EQ(row->build, plan_actions::Build::CastForest);
}

TEST(CreatureCastAgenda, ToImpressItPointsBeforeOrAfterAndBeckonsTwoTimesInThree)
{
	// Draws of 0: it points first and does not beckon
	const auto first = CastToImpress(10, 7, 10.0f, Always(0));
	ASSERT_EQ(first.size(), 5u);
	EXPECT_EQ(first[0].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_FLOAT_EQ(first[0].movement.maxDistance, 40.0f);
	EXPECT_EQ(first[1].movement.kind, Movement::Kind::GetAwayFromObject);
	EXPECT_FLOAT_EQ(first[1].movement.maxDistance, 20.0f);
	EXPECT_EQ(first[2].order.kind, ObjectOrder::Kind::PointAt);
	EXPECT_EQ(*first[2].order.object, 7u);
	EXPECT_FLOAT_EQ(*first[2].order.seconds, 1.0f);
	EXPECT_EQ(first[2].face, creature_face::Cue::Amazed);
	EXPECT_EQ(first[3].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(first[4].kind, Step::Kind::Cast);
	EXPECT_EQ(first[4].cast.magicType, 10u);
	EXPECT_EQ(first[4].face, creature_face::Cue::Grimace);
	// Draws of 1: it beckons, casts, then points
	const auto after = CastToImpress(16, 7, 10.0f, Always(1));
	ASSERT_EQ(after.size(), 6u);
	EXPECT_EQ(after[2].kind, Step::Kind::Action);
	EXPECT_EQ(after[2].animation, 52u);
	EXPECT_EQ(after[2].face, creature_face::Cue::Playfulness);
	EXPECT_EQ(after[4].cast.magicType, 16u);
	EXPECT_EQ(after[5].order.kind, ObjectOrder::Kind::PointAt);
	EXPECT_EQ(after[5].face, creature_face::Cue::Smile);
	// When it knows no miracle that impresses, it casts nothing
	const auto none = CastToImpress(std::nullopt, 7, 10.0f, Always(1));
	EXPECT_TRUE(std::ranges::none_of(none, [](const Step& step) { return step.kind == Step::Kind::Cast; }));
}

TEST(CreatureCastAgenda, ItWatchesWhatItCastsAtGoingNearBackingOffAndTurningButNotToShieldIt)
{
	// Going near, the look of the walk towards the thing; backing off and turning, its head on the thing
	const auto watched = [](const Step& step, bool going) {
		return step.gaze.has_value() && step.gaze->object == std::optional<uint32_t>(7u) && step.gaze->goingTowards == going &&
		       !step.gaze->bottom && !step.gaze->itself;
	};
	for (const auto style :
	     {CastStyle::Lightning, CastStyle::Helpful, CastStyle::Aggressive, CastStyle::Explosion, CastStyle::Playful})
	{
		const auto agenda = CastAt(style, 4, 0, 7, 10.0f, Always(1));
		ASSERT_EQ(agenda.size(), 4u);
		EXPECT_TRUE(watched(agenda[0], true));
		EXPECT_TRUE(watched(agenda[1], false));
		EXPECT_TRUE(watched(agenda[2], false));
		EXPECT_FALSE(agenda[3].gaze.has_value());
	}
	const auto fireball = CastFireballAt(1, 0, 7, true, {30.0f, 40.0f}, 10.0f, Always(1));
	ASSERT_EQ(fireball.size(), 4u);
	EXPECT_TRUE(watched(fireball[1], false));
	EXPECT_TRUE(watched(fireball[2], false));
	const auto impress = CastToImpress(10, 7, 10.0f, Always(1));
	ASSERT_EQ(impress.size(), 6u);
	EXPECT_TRUE(watched(impress[0], true));
	EXPECT_TRUE(watched(impress[1], false));
	EXPECT_TRUE(watched(impress[3], false));
	// Food and water: going near and turning, without backing off
	for (const auto& agenda : {CastFoodAt(0, 7, k_FoodGoNear), CastWaterAt(7, 10.0f)})
	{
		ASSERT_EQ(agenda.size(), 3u);
		EXPECT_TRUE(watched(agenda[0], true));
		EXPECT_TRUE(watched(agenda[1], false));
		EXPECT_FALSE(agenda[2].gaze.has_value());
	}
	// Turning to what it shields, it has no look of its own
	EXPECT_FALSE(CastShieldAt(19, 7)[0].gaze.has_value());
}

TEST(CreatureCastAgenda, ToImpressItCastsTheMiracleCastTheLongestTimeAgo)
{
	EXPECT_EQ(PickImpressiveMiracle({false, false, false, false}, {0, 0, 0, 0}), std::nullopt);
	// The last of equals
	EXPECT_EQ(PickImpressiveMiracle({true, true, true, true}, {0, 0, 0, 0}), 3u);
	EXPECT_EQ(PickImpressiveMiracle({true, true, true, false}, {50, 20, 20, 0}), 2u);
	EXPECT_EQ(PickImpressiveMiracle({true, false, true, false}, {10, 0, 20, 0}), 0u);
}

TEST(CreatureCastAgenda, ItChoosesToImpressKnowingAMiracleSeenMoreThanHalfItsTimes)
{
	const ImpressiveMiracleState known {.known = true, .canPay = true, .seen = 3.0f, .needed = 5.0f};
	EXPECT_TRUE(CanCastToImpress(std::array {known}));
	auto half = known;
	half.seen = 2.5f;
	EXPECT_FALSE(CanCastToImpress(std::array {half}));
	auto unpaid = known;
	unpaid.canPay = false;
	EXPECT_FALSE(CanCastToImpress(std::array {unpaid}));
	auto unknown = known;
	unknown.known = false;
	EXPECT_FALSE(CanCastToImpress(std::array {unknown}));
	EXPECT_TRUE(CanCastToImpress(std::array {unknown, known}));
	// None seen of none needed is no share, and fails
	auto nothing = known;
	nothing.seen = 0.0f;
	nothing.needed = 0.0f;
	EXPECT_FALSE(CanCastToImpress(std::array {nothing}));
	// Food lets it choose to impress, but it never casts food to impress
	EXPECT_EQ(k_ImpressMiraclesItMayKnow.front(), 14u);
	EXPECT_TRUE(std::ranges::find(k_ImpressiveMiracles, 14u) == k_ImpressiveMiracles.end());
}

// Two places are the same while the square of the distance between them is below a hundredth, not at it
TEST(CreatureCastMoves, TheSamePlaceIsWithinASquaredHundredth)
{
	EXPECT_TRUE(cast_moves::SameDestination({10.0f, 20.0f}, {10.0f, 20.0f}));
	EXPECT_TRUE(cast_moves::SameDestination({10.0f, 20.0f}, {10.05f, 20.05f}));
	EXPECT_FALSE(cast_moves::SameDestination({0.0f, 0.0f}, {0.0f, 0.1f}));
	EXPECT_TRUE(cast_moves::SameDestination({0.0f, 0.0f}, {0.0f, 0.099f}));
}

TEST(CreatureCastMoves, RoutePlanRadiusAndArrival)
{
	// A thing as low as nothing: seven tenths of the creature's radius off its own
	EXPECT_EQ(cast_moves::RoutePlanRadius(10.0f, 0.0f, false, 15.0f, 5.0f), 10.0f - 5.0f * 0.7f);
	// Half of four fifths of the creature's height: the share of the height, then of the keep
	EXPECT_EQ(cast_moves::RoutePlanRadius(10.0f, 6.0f, false, 15.0f, 5.0f), 10.0f - 5.0f * (0.7f - (6.0f / 12.0f) * 0.3f));
	EXPECT_FLOAT_EQ(cast_moves::RoutePlanRadius(10.0f, 6.0f, false, 15.0f, 5.0f), 10.0f - (0.7f - 0.3f * 0.5f) * 5.0f);
	EXPECT_EQ(cast_moves::RoutePlanRadius(10.0f, 20.0f, false, 15.0f, 5.0f), 10.0f - 5.0f * 0.4f);
	EXPECT_FLOAT_EQ(cast_moves::RoutePlanRadius(10.0f, 20.0f, true, 15.0f, 5.0f), 0.25f);
	EXPECT_FLOAT_EQ(cast_moves::RoutePlanRadius(1.0f, 20.0f, true, 15.0f, 5.0f), 0.1f);
	EXPECT_TRUE(cast_moves::Arrived(10.9f, 2.0f, 3.0f, 5.0f));
	EXPECT_FALSE(cast_moves::Arrived(11.0f, 2.0f, 3.0f, 5.0f));
}

// Going near and getting away measure the game's distance between the two map positions (the original's, from
// tools/oracle: 37.996216 and 21.288910 here), not the straight line between the points (37.985781 and 21.296922), so
// each answer here is the other way round from the straight line's
TEST(CreatureCastMoves, ArrivalAndGettingAwayTakeTheGamesDistance)
{
	const auto point = [](uint32_t x, uint32_t z) { return glm::vec2(std::bit_cast<float>(x), std::bit_cast<float>(z)); };
	const auto creature = point(0x450C5CDBu, 0x451B392Fu);
	const auto thing = point(0x450D05A6u, 0x4518F152u);
	EXPECT_EQ(std::bit_cast<uint32_t>(game_math::GetDistanceInMetres(creature, thing)), 0x4217FC20u);
	// 1.1 x (10 + 10 + 14.537) is 37.9907
	EXPECT_FALSE(cast_moves::ArrivedNear(creature, thing, 10.0f, 10.0f, 14.537f));
	EXPECT_TRUE(cast_moves::Arrived(glm::distance(creature, thing), 10.0f, 10.0f, 14.537f));

	const auto from = point(0x451AFCC1u, 0x4531CA66u);
	const auto other = point(0x451C4BDEu, 0x45320820u);
	EXPECT_EQ(std::bit_cast<uint32_t>(game_math::GetDistanceInMetres(other, from)), 0x41AA4FB0u);
	EXPECT_FALSE(cast_moves::FarEnoughAway(other, from, 21.292f));
	EXPECT_TRUE(cast_moves::FarEnoughAway(other, from, 21.2889f));
}

TEST(CreatureCastMoves, RoutePlanKeepDividesFirst)
{
	// the height over four fifths of the creature's, then times 0.3, each step a float. Find a height where taking 0.3
	// of it first would give other bits, so the order is pinned
	const float creatureHeight = 15.0f;
	const float low = creatureHeight * 0.8f;
	float height = 0.0f;
	for (int i = 1; i < 1200; ++i)
	{
		const float h = static_cast<float>(i) * 0.01f;
		if (std::bit_cast<uint32_t>(0.7f - (h / low) * 0.3f) != std::bit_cast<uint32_t>(0.7f - 0.3f * h / low))
		{
			height = h;
			break;
		}
	}
	ASSERT_GT(height, 0.0f);
	const float keep = 0.7f - (height / low) * 0.3f;
	EXPECT_EQ(std::bit_cast<uint32_t>(cast_moves::RoutePlanKeep(height, creatureHeight)), std::bit_cast<uint32_t>(keep));
	EXPECT_EQ(std::bit_cast<uint32_t>(cast_moves::RoutePlanRadius(3.0f, height, false, creatureHeight, 2.5f)),
	          std::bit_cast<uint32_t>(3.0f - 2.5f * keep));
}

TEST(CreatureCastMoves, RoutePlanKeepAtFourFifthsAndForNoNumber)
{
	// as tall as four fifths of the creature: still the curve, 0.7 - 0.3
	EXPECT_EQ(cast_moves::RoutePlanKeep(12.0f, 15.0f), 0.7f - 1.0f * 0.3f);
	// just taller: two fifths
	EXPECT_EQ(cast_moves::RoutePlanKeep(std::nextafter(12.0f, 13.0f), 15.0f), 0.4f);
	// a height that is not a number takes the curve, and so does the radius
	const float nan = std::numeric_limits<float>::quiet_NaN();
	EXPECT_TRUE(std::isnan(cast_moves::RoutePlanKeep(nan, 15.0f)));
	EXPECT_TRUE(std::isnan(cast_moves::RoutePlanRadius(3.0f, nan, false, 15.0f, 2.5f)));
	// a creature with no height: anything with a height is taller
	EXPECT_EQ(cast_moves::RoutePlanKeep(1.0f, 0.0f), 0.4f);
}

TEST(CreatureCastMoves, GettingAway)
{
	EXPECT_FLOAT_EQ(cast_moves::GetAwayDistance(20.0f, 5.0f), 26.0f);
	EXPECT_FLOAT_EQ(cast_moves::GetAwayDistance(20.0f, std::nullopt), 20.0f);
	const auto away = cast_moves::GetAwayPoint({10.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 26.0f);
	EXPECT_FLOAT_EQ(away.x, 36.0f);
	const auto onTop = cast_moves::GetAwayPoint({10.0f, 0.0f, 10.0f}, {10.0f, 0.0f, 10.0f}, 5.0f);
	EXPECT_FLOAT_EQ(onTop.x, 15.0f);
}

// The way away is made one long as the original's getting-away stage makes it: times one over the length, with the
// squares added z, y, then x. Dividing by a length added from x gives a point one step further on both x and z here.
TEST(CreatureCastMoves, TheWayAwayIsMadeOneLongInTheOriginalsOrder)
{
	const auto point = [](uint32_t x, uint32_t y, uint32_t z) {
		return glm::vec3(std::bit_cast<float>(x), std::bit_cast<float>(y), std::bit_cast<float>(z));
	};
	const auto away = cast_moves::GetAwayPoint(point(0x44C5A3A8u, 0x429323B9u, 0x44F3C011u),
	                                           point(0x44C85777u, 0x42A3AB3Au, 0x44F65751u), std::bit_cast<float>(0x41956AA8u));
	EXPECT_EQ(std::bit_cast<uint32_t>(away.x), 0x44C403C6u);
	EXPECT_EQ(std::bit_cast<uint32_t>(away.z), 0x44F2315Au);
}

TEST(CreatureCastMoves, TheNearestClearAreaIsTheMiddleOfAClearSquare)
{
	// All clear: a square of two cells about the point, its middle at a cell corner
	const auto open = cast_moves::FindClearArea({125.0f, 125.0f}, 15.0f, [](int32_t, int32_t) { return true; });
	ASSERT_TRUE(open.has_value());
	EXPECT_FLOAT_EQ(open->x, 127.5f);
	EXPECT_FLOAT_EQ(open->y, 127.5f);
	// Nothing clear west of x = 200
	const auto east = cast_moves::FindClearArea({125.0f, 125.0f}, 15.0f, [](int32_t x, int32_t) { return x >= 20; });
	ASSERT_TRUE(east.has_value());
	EXPECT_FLOAT_EQ(east->x, 207.5f);
	EXPECT_FALSE(cast_moves::FindClearArea({125.0f, 125.0f}, 15.0f, [](int32_t, int32_t) { return false; }).has_value());
}

// An arena's ground is looked for over a wider window: as many cells as its 500 metres reach, plus one
TEST(CreatureCastMoves, AWiderSearchLooksOverMoreCells)
{
	EXPECT_EQ(cast_moves::ClearAreaCellsFor(250.0f), cast_moves::k_ClearAreaCells);
	EXPECT_EQ(cast_moves::ClearAreaCellsFor(500.0f), 51);
	// clear only from x = 300 on: past the usual 26 cells' window from 125, within the 51 cells' one (from cell -13)
	const auto far = [](int32_t x, int32_t) { return x >= 30; };
	EXPECT_FALSE(cast_moves::FindClearArea({125.0f, 125.0f}, 15.0f, far).has_value());
	const auto wide = cast_moves::FindClearArea({125.0f, 125.0f}, 15.0f, far, 51);
	ASSERT_TRUE(wide.has_value());
	EXPECT_FLOAT_EQ(wide->x, 307.5f);
}

// The fight's test of what keeps an arena off a cell: a thing the creature can't fight round, by its shape
TEST(CreatureCastMoves, ACreatureFightsRoundLivingThingsAbodesAndThingsItCouldThrowNoTallerThanItStands)
{
	constexpr float k_Standing = 15.0f;
	EXPECT_TRUE(cast_moves::CanFightAround({.living = true, .storagePitOrTownCentre = true, .height = 99.0f}, k_Standing));
	EXPECT_TRUE(cast_moves::CanFightAround({.hasModel = false, .height = 99.0f}, k_Standing));
	EXPECT_FALSE(cast_moves::CanFightAround({.storagePitOrTownCentre = true, .abode = true}, k_Standing));
	EXPECT_TRUE(cast_moves::CanFightAround({.height = 15.0f, .abode = true}, k_Standing));
	EXPECT_FALSE(cast_moves::CanFightAround({.height = 15.5f, .abode = true}, k_Standing));
	EXPECT_TRUE(cast_moves::CanFightAround({.height = 3.0f, .movable = true}, k_Standing));
	// a thing it could not throw, an immovable one or a fixed one, keeps the arena off by its shape
	EXPECT_FALSE(cast_moves::CanFightAround({.height = 3.0f}, k_Standing));
}

// Running away, the first clear cell met spiralling out from the point's own cell, at the cell's corner: its own, then
// west, south-west, south and on round; over as many cells as the search is wide, squared, and never one off the map
TEST(CreatureCastMoves, TheFirstClearCellIsMetSpirallingOutFromThePointsOwn)
{
	const auto from = map_coords::FromMetres(glm::vec2(125.0f, 125.0f));
	const auto own = cast_moves::FirstClearCell(from, cast_moves::k_RunAwayClearCells, [](int32_t, int32_t) { return true; });
	ASSERT_TRUE(own.has_value());
	EXPECT_EQ(map_coords::ToMetres(*own), glm::vec2(120.0f, 120.0f));
	EXPECT_FLOAT_EQ(own->altitude, 0.0f);
	const auto west = cast_moves::FirstClearCell(from, cast_moves::k_RunAwayClearCells,
	                                             [](int32_t x, int32_t z) { return x == 11 && z == 12; });
	ASSERT_TRUE(west.has_value());
	EXPECT_EQ(map_coords::ToMetres(*west), glm::vec2(110.0f, 120.0f));
	const auto south = cast_moves::FirstClearCell(from, cast_moves::k_RunAwayClearCells,
	                                              [](int32_t x, int32_t z) { return x == 12 && z == 11; });
	ASSERT_TRUE(south.has_value());
	EXPECT_EQ(map_coords::ToMetres(*south), glm::vec2(120.0f, 110.0f));
	// one cell across looks at the point's own alone
	EXPECT_FALSE(cast_moves::FirstClearCell(from, 1, [](int32_t x, int32_t z) { return x == 11 && z == 12; }).has_value());
	EXPECT_FALSE(
	    cast_moves::FirstClearCell(from, cast_moves::k_RunAwayClearCells, [](int32_t, int32_t) { return false; }).has_value());
	// in a corner of the map, the cells off it are passed over
	bool offTheMap = false;
	const auto corner =
	    cast_moves::FirstClearCell(map_coords::FromMetres(glm::vec2(5.0f, 5.0f)), 3, [&offTheMap](int32_t x, int32_t z) {
		    offTheMap = offTheMap || x < 0 || z < 0;
		    return false;
	    });
	EXPECT_FALSE(corner.has_value());
	EXPECT_FALSE(offTheMap);
}

TEST(CreatureCastMoves, TheNearestClearAreaIsNearestByTheGamesTableDistance)
{
	// All clear, 10 wide: the middles are the cells' middles. From just east of the line between two of them, the
	// eastern one is nearer by the exact distance, but the game's table puts both 5.0970459 away, so the western one,
	// looked at first, is kept (the original's search gives the same, run on its own code)
	const glm::vec2 point {310.002f, 306.0f};
	EXPECT_EQ(std::bit_cast<uint32_t>(game_math::GetDistanceInMetres(point, glm::vec2(305.0f, 305.0f))), 0x40A31B00u);
	EXPECT_EQ(std::bit_cast<uint32_t>(game_math::GetDistanceInMetres(point, glm::vec2(315.0f, 305.0f))), 0x40A31B00u);
	EXPECT_LT(glm::distance(point, glm::vec2(315.0f, 305.0f)), glm::distance(point, glm::vec2(305.0f, 305.0f)));
	const auto found = cast_moves::FindClearArea(point, 10.0f, [](int32_t, int32_t) { return true; });
	ASSERT_TRUE(found.has_value());
	EXPECT_FLOAT_EQ(found->x, 305.0f);
	EXPECT_FLOAT_EQ(found->y, 305.0f);
}

TEST(CreatureCastMoves, AClearAreasMiddleIsHeldInMapCoordinatesAsTheGameHoldsIt)
{
	// Half the width past the corner of its first cell, turned into map units by the utility functions' conversion: the
	// original's own search gives these
	const auto middle = cast_moves::ClearAreaMiddle({30, 30}, 7.3f);
	EXPECT_EQ(middle.x, 1990000);
	EXPECT_EQ(middle.z, 1990000);
	EXPECT_EQ(middle.altitude, 0.0f);
	// past 1280 m that conversion and the map coordinates' own one truncate one unit apart; the game takes the first
	EXPECT_EQ(cast_moves::ClearAreaMiddle({130, 130}, 5.5f).x, 8537702);
	EXPECT_EQ(map_coords::ToFixed(1302.75f), 8537703);
	// All clear: the middle found is that one, back in metres, not the exact sum 303.65
	const auto found = cast_moves::FindClearArea({305.0f, 305.0f}, 7.3f, [](int32_t, int32_t) { return true; });
	ASSERT_TRUE(found.has_value());
	EXPECT_EQ(std::bit_cast<uint32_t>(found->x), 0x4397D330u);
	EXPECT_EQ(std::bit_cast<uint32_t>(found->y), 0x4397D330u);
	EXPECT_NE(found->x, 303.65f);
}

TEST(CreatureCastMoves, AConfinedCreatureTakesNoClearAreaOutsideItsKeptArea)
{
	const glm::vec2 centre(100.0f, 100.0f);
	// Kept within 10: a middle 12 away is refused, ones 8 and 9.5 away are taken
	EXPECT_FALSE(cast_moves::WithinKeptArea(glm::vec2(112.0f, 100.0f), centre, 10.0f, true).has_value());
	EXPECT_TRUE(cast_moves::WithinKeptArea(glm::vec2(108.0f, 100.0f), centre, 10.0f, true).has_value());
	EXPECT_TRUE(cast_moves::WithinKeptArea(glm::vec2(100.0f, 109.5f), centre, 10.0f, true).has_value());
	// Not kept: any middle; none found stays none
	EXPECT_TRUE(cast_moves::WithinKeptArea(glm::vec2(112.0f, 100.0f), centre, 10.0f, false).has_value());
	EXPECT_FALSE(cast_moves::WithinKeptArea(std::nullopt, centre, 10.0f, true).has_value());
}

TEST(CreatureCastMoves, AThingKeepsCirclesClear)
{
	// A cell is blocked by a circle coming within 5 of its middle
	EXPECT_TRUE(cast_moves::BlocksCell({.centre = {19.5f, 5.0f}, .radius = 1.0f}, 1, 0));
	EXPECT_FALSE(cast_moves::BlocksCell({.centre = {5.0f, 5.0f}, .radius = 0.3f}, 1, 0));
}

TEST(CreatureCastMoves, TheBonesReachInTheStandsFirstKeyframe)
{
	// the bone 3 along and 4 back, under a root that is not turned: 5 out, less the rows' shortfall
	const std::vector<glm::mat4> rest(2, glm::mat4(1.0f));
	const auto stand = StandOf({glm::vec3(0.0f), glm::vec3(3.0f, 2.0f, 4.0f)}, std::vector<glm::vec3>(2, glm::vec3(0.0f)));
	const float reach = cast_moves::BoneReach(stand, k_TwoBones, rest);
	EXPECT_EQ(std::bit_cast<uint32_t>(reach), k_FiveNormalised);
	EXPECT_LT(reach, 5.0f);
	// the root's own move is not turned: 5 exactly
	const std::vector<uint32_t> root {skeletal_animation::k_NoParent};
	const std::vector<glm::mat4> rootRest(1, glm::mat4(1.0f));
	EXPECT_EQ(cast_moves::BoneReach(StandOf({glm::vec3(3.0f, 7.0f, 4.0f)}, {glm::vec3(0.0f)}), root, rootRest), 5.0f);
}

TEST(CreatureCastMoves, TheBonesReachTheSameWithTheRootTurned)
{
	// the root's rest pose a quarter turn about the upright axis: rows (0, 0, -1), (0, 1, 0), (1, 0, 0)
	std::vector<glm::mat4> rest(2, glm::mat4(1.0f));
	rest[0][0] = glm::vec4(0.0f, 0.0f, -1.0f, 0.0f);
	rest[0][2] = glm::vec4(1.0f, 0.0f, 0.0f, 0.0f);
	const auto stand = StandOf({glm::vec3(0.0f), glm::vec3(3.0f, 2.0f, 4.0f)}, std::vector<glm::vec3>(2, glm::vec3(0.0f)));
	EXPECT_EQ(std::bit_cast<uint32_t>(cast_moves::BoneReach(stand, k_TwoBones, rest)), k_FiveNormalised);
	// turned a quarter by the keyframe instead
	const std::vector<glm::mat4> still(2, glm::mat4(1.0f));
	const auto turned = StandOf({glm::vec3(0.0f), glm::vec3(3.0f, 2.0f, 4.0f)},
	                            {glm::vec3(0.0f, std::numbers::pi_v<float> / 2.0f, 0.0f), glm::vec3(0.0f)});
	EXPECT_NEAR(cast_moves::BoneReach(turned, k_TwoBones, still), 5.0f, 1e-4f);
}

TEST(CreatureCastMoves, NoBonesOrNoKeyframeReachNothing)
{
	const auto stand = StandOf({glm::vec3(3.0f, 0.0f, 4.0f)}, {glm::vec3(0.0f)});
	EXPECT_EQ(cast_moves::BoneReach(stand, {}, {}), 0.0f);
	const std::vector<uint32_t> root {skeletal_animation::k_NoParent};
	const std::vector<glm::mat4> rest(1, glm::mat4(1.0f));
	skeletal_animation::Animation empty {.duration = 1000, .looping = true};
	empty.rotatedJoints = {0};
	empty.translatedJoints = {0};
	EXPECT_EQ(cast_moves::BoneReach(empty, root, rest), 0.0f);
}

TEST(CreaturePlanActionsCasting, ACastingActionNeedsWhatItCasts)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const plan_actions::Executor lightning {
	    .action = "Made-up", .target = plan_actions::Target::Anything, .build = plan_actions::Build::CastLightning};
	EXPECT_TRUE(plan_actions::IsCast(lightning));
	EXPECT_FALSE(plan_actions::IsCast(*plan_actions::For("Scratch")));
	// Without what it casts it can't be carried out
	EXPECT_FALSE(plan_actions::Agenda(lightning, 7u, {}, {}, Always(1)).has_value());
	const auto agenda =
	    plan_actions::Agenda(lightning, 7u, {}, {}, Always(1), plan_actions::CastInfo {.magicType = 4, .height = 15.0f});
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 4u);
	EXPECT_EQ(agenda->back().kind, Step::Kind::Cast);
	EXPECT_EQ(agenda->back().cast.magicType, 4u);
}

TEST(CreaturePlanActionsCasting, TheGamesCastsInTheirStyles)
{
	namespace plan_actions = openblack::creature_plan_actions;
	using plan_actions::Build;
	using plan_actions::Target;
	const auto* lightning = plan_actions::For("CastLightningBolt");
	ASSERT_NE(lightning, nullptr);
	EXPECT_EQ(lightning->build, Build::CastLightning);
	EXPECT_EQ(lightning->target, Target::Anything);
	const auto* heal = plan_actions::For("CastHealSpell");
	ASSERT_NE(heal, nullptr);
	EXPECT_EQ(heal->build, Build::CastHelpful);
	EXPECT_EQ(heal->target, Target::HurtVillager);
	// the sixteen spells at creatures, playfully
	size_t playful = 0;
	for (const auto& executor : plan_actions::All())
	{
		if (executor.action.starts_with("CastMakeCreature"))
		{
			EXPECT_EQ(executor.build, Build::CastPlayful) << executor.action;
			EXPECT_EQ(executor.target, Target::Creature) << executor.action;
			++playful;
		}
	}
	EXPECT_EQ(playful, 16u);
	// the power-ups of lightning and of the heal are cast as their miracles are
	for (const auto* action : {"CastLightningBoltPU1", "CastLightningBoltPU2"})
	{
		const auto* executor = plan_actions::For(action);
		ASSERT_NE(executor, nullptr) << action;
		EXPECT_EQ(executor->build, Build::CastLightning) << action;
		EXPECT_EQ(executor->target, Target::Anything) << action;
	}
	const auto* healPowerUp = plan_actions::For("CastHealSpellPU1");
	ASSERT_NE(healPowerUp, nullptr);
	EXPECT_EQ(healPowerUp->build, Build::CastHelpful);
	EXPECT_EQ(healPowerUp->target, Target::HurtVillager);
}

TEST(CreaturePlanActionsCasting, EachShieldIsCastAtAnythingItsOwnWay)
{
	namespace plan_actions = openblack::creature_plan_actions;
	using plan_actions::Build;
	using plan_actions::Target;
	const auto executorOf = [](std::string_view action) {
		const auto* executor = plan_actions::For(action);
		EXPECT_NE(executor, nullptr) << action;
		return executor != nullptr ? *executor : plan_actions::Executor {};
	};
	// The physical shield and the shield's power-up are cast the way the heal is
	EXPECT_EQ(executorOf("CastPhysicalShield").build, Build::CastHelpful);
	EXPECT_EQ(executorOf("CastPhysicalShield").target, Target::Anything);
	EXPECT_EQ(executorOf("CastShieldPU1").build, Build::CastHelpful);
	EXPECT_EQ(executorOf("CastShieldPU1").target, Target::Anything);
	// The shield from where it stands
	const auto shield = executorOf("CastShield");
	EXPECT_EQ(shield.build, Build::CastShield);
	EXPECT_EQ(shield.target, Target::Anything);
	EXPECT_TRUE(plan_actions::IsCast(shield));
	const auto agenda = plan_actions::Agenda(shield, 7u, {}, plan_actions::Situation {.activity = 3u}, Always(1),
	                                         plan_actions::CastInfo {.magicType = 19, .height = 10.0f});
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 2u);
	EXPECT_EQ(agenda->front().movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(agenda->back().cast.magicType, 19u);
	// For a plan about nothing, with nothing to shield too, it idles, as the idle action does, and casts nothing
	const auto idle = plan_actions::Agenda(shield, std::nullopt, {}, {}, Always(1),
	                                       plan_actions::CastInfo {.magicType = 19, .height = 10.0f});
	ASSERT_TRUE(idle.has_value());
	const auto beIdle = creature_mind::BeIdle(Always(1));
	ASSERT_EQ(idle->size(), beIdle.size());
	for (size_t i = 0; i < beIdle.size(); ++i)
	{
		EXPECT_EQ((*idle)[i].kind, beIdle[i].kind);
		EXPECT_EQ((*idle)[i].animation, beIdle[i].animation);
	}
	EXPECT_TRUE(std::ranges::none_of(*idle, [](const Step& step) { return step.kind == Step::Kind::Cast; }));
}

TEST(CreaturePlanActionsCasting, ATownsShieldIsCastAtABuiltStoragePitAsTheShieldIs)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const auto* town = plan_actions::For("CastShieldAroundTown");
	ASSERT_NE(town, nullptr);
	EXPECT_EQ(town->target, plan_actions::Target::BuiltStoragePit);
	EXPECT_EQ(town->build, plan_actions::Build::CastShield);
	EXPECT_TRUE(plan_actions::IsCast(*town));
	EXPECT_FALSE(town->castMagic.has_value());
	const auto agenda = plan_actions::Agenda(*town, 7u, {}, plan_actions::Situation {.activity = 3u}, Always(1),
	                                         plan_actions::CastInfo {.magicType = 19, .height = 10.0f});
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 2u);
	EXPECT_EQ(*agenda->back().cast.object, 7u);
	EXPECT_EQ(agenda->back().cast.magicType, 19u);
}

TEST(CreaturePlanActionsCasting, TheWorkshopsRowCastsWoodThoughTheGamesTableGivesItNoMiracle)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const auto* workshop = plan_actions::For("CastMagicWoodByWorkshop");
	ASSERT_NE(workshop, nullptr);
	EXPECT_EQ(workshop->target, plan_actions::Target::Workshop);
	EXPECT_EQ(workshop->build, plan_actions::Build::CastHelpful);
	EXPECT_EQ(workshop->castMagic, std::optional<uint32_t>(static_cast<uint32_t>(MagicType::Wood)));
	// every other row casts the miracle of its row in the game's table, but helping to build a house, whose steps cast
	// wood as well
	EXPECT_EQ(std::ranges::count_if(plan_actions::All(),
	                                [](const plan_actions::Executor& executor) { return executor.castMagic.has_value(); }),
	          2);
	EXPECT_EQ(plan_actions::For("HelpBuildHouse")->castMagic, workshop->castMagic);
}

TEST(CreaturePlanActionsCasting, AShieldForAPlanAboutNothingIdlesInstead)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const auto* executor = plan_actions::For("CastShield");
	ASSERT_NE(executor, nullptr);
	const plan_actions::CastInfo cast {.magicType = 19, .height = 15.0f};
	plan_actions::Situation situation;
	const auto idle = plan_actions::Agenda(*executor, 7u, {}, situation, Always(0), cast);
	ASSERT_TRUE(idle.has_value());
	EXPECT_EQ(idle->size(), BeIdle(Always(0)).size());
	EXPECT_TRUE(std::ranges::none_of(*idle, [](const Step& step) { return step.kind == Step::Kind::Cast; }));
	situation.activity = 3u;
	const auto shield = plan_actions::Agenda(*executor, 7u, {}, situation, Always(0), cast);
	ASSERT_TRUE(shield.has_value());
	ASSERT_EQ(shield->size(), 2u);
	EXPECT_EQ(shield->back().kind, Step::Kind::Cast);
	EXPECT_EQ(shield->back().cast.magicType, 19u);
}

TEST(CreaturePlanActionsCasting, ToImpressItCastsAtAVillagerAndGoesThroughTheMotionsWithNoMiracle)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const auto* impress = plan_actions::For("CastImpressiveSpell");
	ASSERT_NE(impress, nullptr);
	EXPECT_EQ(impress->build, plan_actions::Build::CastToImpress);
	EXPECT_EQ(impress->target, plan_actions::Target::Villager);
	EXPECT_TRUE(plan_actions::IsCast(*impress));
	// With a miracle: the heal is cast, after the walk, the backing off, the point and the turn
	const auto heal =
	    plan_actions::Agenda(*impress, 7u, {}, {}, Always(0), plan_actions::CastInfo {.magicType = 10, .height = 10.0f});
	ASSERT_TRUE(heal.has_value());
	EXPECT_TRUE(std::ranges::any_of(*heal, [](const Step& step) { return step.kind == Step::Kind::Cast; }));
	// With none (0), no cast
	const auto none =
	    plan_actions::Agenda(*impress, 7u, {}, {}, Always(0), plan_actions::CastInfo {.magicType = 0, .height = 10.0f});
	ASSERT_TRUE(none.has_value());
	EXPECT_TRUE(std::ranges::none_of(*none, [](const Step& step) { return step.kind == Step::Kind::Cast; }));
}

TEST(CreaturePlanActionsCasting, EachMiracleThatAttacksIsCastItsOwnWay)
{
	namespace plan_actions = openblack::creature_plan_actions;
	using Build = plan_actions::Build;
	const auto buildOf = [](std::string_view action) {
		const auto* executor = plan_actions::For(action);
		return executor != nullptr ? std::optional(executor->build) : std::nullopt;
	};
	EXPECT_EQ(buildOf("CastFireball"), Build::CastFireball);
	EXPECT_EQ(buildOf("CastFireballPU1"), Build::CastFireball);
	EXPECT_EQ(buildOf("CastFireballPU2"), Build::CastFireball);
	EXPECT_EQ(buildOf("CastExplosion"), Build::CastExplosion);
	EXPECT_EQ(buildOf("CastExplosionPU1"), Build::CastAggressive);
	EXPECT_EQ(buildOf("CastExplosionPU2"), Build::CastAggressive);
	EXPECT_EQ(buildOf("CastTornado"), Build::CastAggressive);
	EXPECT_EQ(buildOf("CastLightningStorm"), Build::CastAggressive);
	// With no clear area near it, the creature can't cast a fireball
	const auto* fireball = plan_actions::For("CastFireball");
	ASSERT_NE(fireball, nullptr);
	EXPECT_TRUE(plan_actions::IsCast(*fireball));
	const plan_actions::CastInfo noRoom {.magicType = 1, .height = 10.0f};
	EXPECT_FALSE(plan_actions::Agenda(*fireball, 7u, {}, {}, Always(1), noRoom).has_value());
	auto room = noRoom;
	room.clearArea = glm::vec2(5.0f, 5.0f);
	const auto agenda = plan_actions::Agenda(*fireball, 7u, {}, {}, Always(1), room);
	ASSERT_TRUE(agenda.has_value());
	EXPECT_EQ(agenda->front().movement.kind, Movement::Kind::ToPoint);
	// At a living thing it gets away from it first
	room.targetLiving = true;
	const auto living = plan_actions::Agenda(*fireball, 7u, {}, {}, Always(1), room);
	ASSERT_TRUE(living.has_value());
	EXPECT_EQ(living->size(), agenda->size() + 1);
	// The explosion and the miracles that attack cast at the thing in their own styles
	const auto* explosion = plan_actions::For("CastExplosion");
	ASSERT_NE(explosion, nullptr);
	const auto blast = plan_actions::Agenda(*explosion, 7u, {}, {}, Always(1), noRoom);
	ASSERT_TRUE(blast.has_value());
	EXPECT_FLOAT_EQ(blast->front().movement.maxDistance, 100.0f);
	const auto* tornado = plan_actions::For("CastTornado");
	ASSERT_NE(tornado, nullptr);
	const auto storm = plan_actions::Agenda(*tornado, 7u, {}, {}, Always(1), noRoom);
	ASSERT_TRUE(storm.has_value());
	EXPECT_FLOAT_EQ(storm->front().movement.maxDistance, 50.0f);
}

TEST(CreaturePlanActionsCasting, TheFoodAndWoodRowsAndWhatTheyAreCastAt)
{
	namespace plan_actions = openblack::creature_plan_actions;
	using plan_actions::Build;
	using plan_actions::Target;
	struct Row
	{
		const char* action;
		Target target;
		Build build;
	};
	for (const auto& row : {Row {"CastMagicFood", Target::FoodStore, Build::CastFood},
	                        Row {"CastMagicFoodByWorshipSite", Target::WorshipSite, Build::CastFood},
	                        Row {"CastMagicFoodPU1", Target::Anything, Build::CastHelpful},
	                        Row {"CastMagicWood", Target::WoodStore, Build::CastHelpful},
	                        Row {"CastMagicWoodByBuildingSite", Target::BuildingSite, Build::CastHelpful},
	                        Row {"CastMagicWoodByWorkshop", Target::Workshop, Build::CastHelpful}})
	{
		const auto* executor = plan_actions::For(row.action);
		ASSERT_NE(executor, nullptr) << row.action;
		EXPECT_EQ(executor->target, row.target) << row.action;
		EXPECT_EQ(executor->build, row.build) << row.action;
		EXPECT_TRUE(plan_actions::IsCast(*executor)) << row.action;
	}
}

TEST(CreaturePlanActionsCasting, FoodIsCastAsFoodWithNoDrawWhateverTheRowsMiracle)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const auto* food = plan_actions::For("CastMagicFood");
	ASSERT_NE(food, nullptr);
	const Random never = [](uint32_t /*range*/) -> uint32_t {
		ADD_FAILURE() << "food is cast without a draw";
		return 0;
	};
	// without what it casts it can't be carried out
	EXPECT_FALSE(plan_actions::Agenda(*food, 7u, {}, {}, never).has_value());
	// the row's miracle, here the power-up's, does not change what is cast
	const auto agenda =
	    plan_actions::Agenda(*food, 7u, {}, {}, never, plan_actions::CastInfo {.magicType = 15, .gesture = 0, .height = 15.0f});
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 3u);
	EXPECT_FLOAT_EQ(agenda->front().movement.maxDistance, 2.0f);
	EXPECT_EQ(agenda->back().cast.magicType, static_cast<uint32_t>(MagicType::Food));
	EXPECT_EQ(*agenda->back().cast.object, 7u);
	EXPECT_EQ(agenda->back().sequence, k_ScatterPose);
	// at a sign that shows a need it goes near to twenty, and a gesture is drawn when the miracle has one
	const auto atSign = plan_actions::Agenda(*food, 7u, {}, {}, never,
	                                         plan_actions::CastInfo {.magicType = 14, .gesture = 2, .atNeedsSign = true});
	ASSERT_TRUE(atSign.has_value());
	ASSERT_EQ(atSign->size(), 4u);
	EXPECT_FLOAT_EQ(atSign->front().movement.maxDistance, 20.0f);
	EXPECT_EQ((*atSign)[2].kind, Step::Kind::Gesture);
	EXPECT_EQ((*atSign)[2].animation, 2u);
}

TEST(CreaturePlanActionsCasting, WoodAndThePowerUpsFoodAreCastAsHelpfulMiracles)
{
	namespace plan_actions = openblack::creature_plan_actions;
	for (const auto* name : {"CastMagicWood", "CastMagicWoodByBuildingSite", "CastMagicFoodPU1"})
	{
		const auto* executor = plan_actions::For(name);
		ASSERT_NE(executor, nullptr) << name;
		const auto agenda =
		    plan_actions::Agenda(*executor, 7u, {}, {}, Always(1), plan_actions::CastInfo {.magicType = 21, .height = 10.0f});
		ASSERT_TRUE(agenda.has_value()) << name;
		ASSERT_EQ(agenda->size(), 4u) << name;
		EXPECT_FLOAT_EQ(agenda->front().movement.maxDistance, 20.0f) << name;
		EXPECT_EQ(agenda->back().sequence, k_CastPose) << name;
		EXPECT_EQ(agenda->back().cast.magicType, 21u) << name;
	}
}

TEST(CreaturePlanActionsCasting, TheWaterRowsAndWhatTheyAreCastAt)
{
	namespace plan_actions = openblack::creature_plan_actions;
	using plan_actions::Build;
	using plan_actions::Target;
	struct Row
	{
		const char* action;
		Target target;
		Build build;
	};
	for (const auto& row :
	     {Row {"SprinkleMagicWaterOnCrops", Target::Sprinklable, Build::CastWater},
	      Row {"WaterTree", Target::AnyTree, Build::CastWater}, Row {"WaterField", Target::DryField, Build::CastWater},
	      Row {"SprinkleMagicWaterPU1OnCrops", Target::Sprinklable, Build::CastWater},
	      Row {"WaterTreeForTown", Target::Anything, Build::CastWaterOnInstrument},
	      Row {"WaterTreePU1ForTown", Target::Anything, Build::CastWaterOnInstrument}})
	{
		const auto* executor = plan_actions::For(row.action);
		ASSERT_NE(executor, nullptr) << row.action;
		EXPECT_EQ(executor->target, row.target) << row.action;
		EXPECT_EQ(executor->build, row.build) << row.action;
		EXPECT_TRUE(plan_actions::IsCast(*executor)) << row.action;
	}
	EXPECT_EQ(plan_actions::k_TargetCount, static_cast<size_t>(Target::FootballerOtherSideScored) + 1);
}

TEST(CreaturePlanActionsCasting, AFireIsPutOutWithWaterScatteredOnTheThingThatBurns)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const auto* put = plan_actions::ForcedFor("PutOutFireWithMagicWater");
	ASSERT_NE(put, nullptr);
	EXPECT_EQ(put, plan_actions::For("PutOutFireWithMagicWater"));
	EXPECT_EQ(put->target, plan_actions::Target::Burning);
	EXPECT_EQ(put->build, plan_actions::Build::CastWater);
	EXPECT_TRUE(plan_actions::IsCast(*put));
	// it needs its miracle, whether or not the creature itself burns
	EXPECT_TRUE(plan_actions::MayTry(*put, true, false));
	EXPECT_FALSE(plan_actions::MayTry(*put, false, true));
	// the agenda is the water cast at the burning thing, as for a tree or a field
	const auto agenda =
	    plan_actions::Agenda(*put, 7u, {}, {}, Always(0), plan_actions::CastInfo {.magicType = 22, .height = 15.0f});
	ASSERT_TRUE(agenda.has_value());
	const auto expected = CastWaterAt(7, 15.0f);
	ASSERT_EQ(agenda->size(), expected.size());
	EXPECT_EQ(agenda->back().cast.magicType, static_cast<uint32_t>(MagicType::Water));
	EXPECT_EQ(*agenda->back().cast.object, 7u);
	EXPECT_FLOAT_EQ(agenda->front().movement.maxDistance, expected.front().movement.maxDistance);
}

TEST(CreaturePlanActionsCasting, WaterIsPlainWaterEvenForThePowerUpsRows)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const Random never = [](uint32_t /*range*/) -> uint32_t {
		ADD_FAILURE() << "water is cast without a draw";
		return 0;
	};
	for (const auto* name : {"SprinkleMagicWaterOnCrops", "SprinkleMagicWaterPU1OnCrops", "WaterTree", "WaterField"})
	{
		const auto* executor = plan_actions::For(name);
		ASSERT_NE(executor, nullptr) << name;
		// the power-up's row gives the power-up's miracle, and plain water is cast all the same
		const auto agenda =
		    plan_actions::Agenda(*executor, 7u, {}, {}, never, plan_actions::CastInfo {.magicType = 23, .height = 15.0f});
		ASSERT_TRUE(agenda.has_value()) << name;
		ASSERT_EQ(agenda->size(), 3u) << name;
		EXPECT_FLOAT_EQ(agenda->front().movement.maxDistance, 30.0f) << name;
		EXPECT_EQ(agenda->back().cast.magicType, static_cast<uint32_t>(MagicType::Water)) << name;
		EXPECT_EQ(*agenda->back().cast.object, 7u) << name;
		EXPECT_EQ(agenda->back().sequence, k_ScatterPose) << name;
	}
}

TEST(CreaturePlanActionsCasting, WateringATreeForATownIsCastOnTheTreeItIsDoneWith)
{
	namespace plan_actions = openblack::creature_plan_actions;
	for (const auto* name : {"WaterTreeForTown", "WaterTreePU1ForTown"})
	{
		const auto* executor = plan_actions::For(name);
		ASSERT_NE(executor, nullptr) << name;
		const plan_actions::CastInfo cast {.magicType = 23, .height = 10.0f};
		// with nothing to use it has no object to use, and can't be carried out
		EXPECT_FALSE(plan_actions::Possible(*executor, {})) << name;
		EXPECT_FALSE(plan_actions::Agenda(*executor, 7u, {}, {}, Always(1), cast).has_value()) << name;
		// with a tree to use it goes to the tree and waters it, whatever the town's member it is done to
		const plan_actions::Situation withTree {.instrument = 9u};
		EXPECT_TRUE(plan_actions::Possible(*executor, withTree)) << name;
		const auto agenda = plan_actions::Agenda(*executor, 7u, {}, withTree, Always(1), cast);
		ASSERT_TRUE(agenda.has_value()) << name;
		ASSERT_EQ(agenda->size(), 3u) << name;
		EXPECT_EQ(*agenda->front().movement.object, 9u) << name;
		EXPECT_FLOAT_EQ(agenda->front().movement.maxDistance, 20.0f) << name;
		EXPECT_EQ(*(*agenda)[1].movement.object, 9u) << name;
		EXPECT_EQ(*agenda->back().cast.object, 9u) << name;
		EXPECT_EQ(agenda->back().cast.magicType, static_cast<uint32_t>(MagicType::Water)) << name;
	}
}

TEST(CreaturePlanActionsCasting, WaterOnItselfNeedsAClearSpotAndItself)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const auto* water = plan_actions::For("CastMagicWater");
	ASSERT_NE(water, nullptr);
	EXPECT_EQ(water->target, plan_actions::Target::None);
	EXPECT_EQ(water->build, plan_actions::Build::CastWaterOnItself);
	EXPECT_TRUE(plan_actions::IsCast(*water));
	const plan_actions::CastInfo cast {.magicType = 22, .height = 10.0f, .caster = 4u};
	// with no clear spot near it, it can't
	EXPECT_FALSE(plan_actions::Agenda(*water, std::nullopt, {}, {}, Always(1), cast).has_value());
	const plan_actions::Situation spot {.clearSpot = glm::vec2(1.0f, 2.0f)};
	// nor without knowing who it is
	EXPECT_FALSE(plan_actions::Agenda(*water, std::nullopt, {}, spot, Always(1),
	                                  plan_actions::CastInfo {.magicType = 22, .height = 10.0f})
	                 .has_value());
	const auto agenda = plan_actions::Agenda(*water, std::nullopt, {}, spot, Always(1), cast);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 3u);
	EXPECT_EQ(agenda->front().movement.point, glm::vec2(1.0f, 2.0f));
	EXPECT_FLOAT_EQ(agenda->front().movement.maxDistance, 20.0f);
	EXPECT_EQ(*agenda->at(1).cast.object, 4u);
	EXPECT_EQ(agenda->at(1).cast.magicType, static_cast<uint32_t>(MagicType::Water));
	EXPECT_EQ(agenda->back().kind, Step::Kind::CoolDown);
}

TEST(CreaturePlanActionsCasting, ACastIsTriedOnlyWhenItsMiracleMayBeAndWaterOnItselfOnlyOnFire)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const auto* scratch = plan_actions::For("Scratch");
	const auto* lightning = plan_actions::For("CastLightningBolt");
	const auto* water = plan_actions::For("CastMagicWater");
	ASSERT_NE(scratch, nullptr);
	ASSERT_NE(lightning, nullptr);
	ASSERT_NE(water, nullptr);
	// an action that casts nothing is not tested
	EXPECT_TRUE(plan_actions::MayTry(*scratch, false, false));
	// a cast needs its miracle, whether or not the creature burns
	EXPECT_TRUE(plan_actions::MayTry(*lightning, true, false));
	EXPECT_FALSE(plan_actions::MayTry(*lightning, false, true));
	// water on itself needs the creature on fire as well
	EXPECT_FALSE(plan_actions::MayTry(*water, true, false));
	EXPECT_FALSE(plan_actions::MayTry(*water, false, true));
	EXPECT_TRUE(plan_actions::MayTry(*water, true, true));
}

TEST(CreatureCastAgenda, ToAmuseItPicksASpellAtRandomAndCastsFromFourTimesItsHeight)
{
	const std::array spells {AmusingSpell {.magicType = 26}, AmusingSpell {.magicType = 31, .gesture = 5}};
	// The first number picks the spell. The second number decides whether it shows how it feels first.
	std::array<uint32_t, 2> draws {1, 0};
	size_t next = 0;
	const Random random = [&](uint32_t range) { return std::min(draws.at(next++), range - 1); };
	const auto agenda = CastAmusingAt(spells, 7, 10.0f, random);
	ASSERT_EQ(agenda.size(), 6u);
	EXPECT_EQ(agenda[0].kind, Step::Kind::Action);
	EXPECT_EQ(agenda[0].animation, creature_layers::animations::k_FeelPlayful);
	EXPECT_EQ(agenda[1].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_FLOAT_EQ(agenda[1].movement.maxDistance, 40.0f);
	EXPECT_EQ(agenda[2].movement.kind, Movement::Kind::GetAwayFromObject);
	EXPECT_FLOAT_EQ(agenda[2].movement.maxDistance, 20.0f);
	EXPECT_EQ(agenda[3].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(agenda[4].kind, Step::Kind::Gesture);
	EXPECT_EQ(agenda[4].animation, 5u);
	EXPECT_EQ(agenda[5].kind, Step::Kind::Cast);
	EXPECT_EQ(agenda[5].cast.magicType, 31u);
	EXPECT_EQ(agenda[5].cast.object, 7u);

	// Four times in five it does not show how it feels first
	const auto quiet = CastAmusingAt(spells, 7, 10.0f, Always(1));
	ASSERT_EQ(quiet.size(), 5u);
	EXPECT_EQ(quiet[0].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_EQ(quiet[4].cast.magicType, 31u);
}

TEST(CreatureCastAgenda, WithNoSpellToAmuseItOnlyShowsThatItFeelsPlayful)
{
	const Random never = [](uint32_t /*range*/) -> uint32_t {
		ADD_FAILURE() << "with no spell nothing is drawn";
		return 0;
	};
	const auto agenda = CastAmusingAt({}, 7, 10.0f, never);
	ASSERT_EQ(agenda.size(), 1u);
	EXPECT_EQ(agenda[0].kind, Step::Kind::Action);
	EXPECT_EQ(agenda[0].animation, creature_layers::animations::k_FeelPlayful);
	EXPECT_EQ(agenda[0].face, creature_face::Cue::Playfulness);
}

TEST(CreatureCastAgenda, AnotherCreatureSeemsFriendlyUnlessItIsAngryOrAfraidOrTheCreatureIsAngry)
{
	using creature_desires::Desire;
	// The creature's own desire first, then the other creature's about it
	EXPECT_TRUE(SeemsFriendly(Desire::Play, Desire::Play));
	EXPECT_TRUE(SeemsFriendly(std::nullopt, std::nullopt));
	// The creature being afraid of the other does not stop it
	EXPECT_TRUE(SeemsFriendly(Desire::Fear, Desire::Play));
	EXPECT_FALSE(SeemsFriendly(Desire::Anger, Desire::Play));
	// The other being angry with it or afraid of it does
	EXPECT_FALSE(SeemsFriendly(Desire::Play, Desire::Anger));
	EXPECT_FALSE(SeemsFriendly(Desire::Play, Desire::Fear));
	EXPECT_FALSE(SeemsFriendly(std::nullopt, Desire::Fear));
}

TEST(CreatureCastAgenda, TheAmusingSpellIsACastAtACreatureThatSeemsFriendly)
{
	const auto* amuse = creature_plan_actions::For("CastAmusingSpellOnCreature");
	ASSERT_NE(amuse, nullptr);
	EXPECT_TRUE(creature_plan_actions::IsCast(*amuse));
	EXPECT_EQ(amuse->target, creature_plan_actions::Target::FriendlyCreature);
	EXPECT_EQ(amuse->build, creature_plan_actions::Build::CastAmusing);
	const creature_plan_actions::CastInfo cast {.height = 10.0f, .amusingSpells = {AmusingSpell {.magicType = 33}}};
	const auto agenda = creature_plan_actions::Agenda(*amuse, 7u, {}, {}, Always(1), cast);
	ASSERT_TRUE(agenda.has_value());
	EXPECT_EQ(agenda->back().cast.magicType, 33u);
	// It grimaces as it casts, as every cast does
	EXPECT_EQ(agenda->back().face, creature_face::Cue::Grimace);
}

TEST(CreatureCastAgenda, AOneShotInItsHandIsCastFromFiftyAndItsGlobeGoesBeforeTheCast)
{
	const auto agenda = CastOneShotAt({.style = OneShotStyle::Aggressive, .magicType = 5, .target = 7, .height = 15.0f});
	ASSERT_EQ(agenda.size(), 5u);
	EXPECT_EQ(agenda[0].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_EQ(agenda[0].movement.object, 7u);
	EXPECT_FLOAT_EQ(agenda[0].movement.maxDistance, k_OneShotCastDistance);
	// Kind as it goes near and turns, though the miracle attacks, as the game has it for the globe in its hand
	EXPECT_EQ(agenda[0].face, creature_face::Cue::Compassion);
	EXPECT_EQ(agenda[1].movement.kind, Movement::Kind::GetAwayFromObject);
	EXPECT_FLOAT_EQ(agenda[1].movement.maxDistance, 30.0f);
	EXPECT_EQ(agenda[2].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_FLOAT_EQ(agenda[2].seconds, k_CastSettleSeconds);
	EXPECT_EQ(agenda[2].face, creature_face::Cue::Compassion);
	EXPECT_EQ(agenda[3].kind, Step::Kind::UseUpHeld);
	EXPECT_EQ(agenda[4].kind, Step::Kind::Cast);
	EXPECT_EQ(agenda[4].cast.magicType, 5u);
	EXPECT_EQ(agenda[4].cast.object, 7u);
	EXPECT_EQ(agenda[4].animation, k_CastPose[1]);
	EXPECT_FLOAT_EQ(agenda[4].seconds, k_CastHoldSeconds);
	EXPECT_EQ(agenda[4].face, creature_face::Cue::Grimace);
}

TEST(CreatureCastAgenda, AKindOneShotInItsHandIsCastWithoutBackingOff)
{
	const auto agenda = CastOneShotAt({.style = OneShotStyle::Compassionate, .magicType = 5, .target = 7, .height = 15.0f});
	ASSERT_EQ(agenda.size(), 4u);
	EXPECT_EQ(agenda[0].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_EQ(agenda[1].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(agenda[1].face, creature_face::Cue::Compassion);
	EXPECT_EQ(agenda[2].kind, Step::Kind::UseUpHeld);
	EXPECT_EQ(agenda[3].kind, Step::Kind::Cast);
	// A playful one backs off, and is playful
	const auto playful = CastOneShotAt({.style = OneShotStyle::Playful, .magicType = 5, .target = 7, .height = 15.0f});
	ASSERT_EQ(playful.size(), 5u);
	EXPECT_EQ(playful[0].face, creature_face::Cue::Playfulness);
	EXPECT_EQ(playful[1].movement.kind, Movement::Kind::GetAwayFromObject);
	EXPECT_EQ(playful[2].face, creature_face::Cue::Playfulness);
}

TEST(CreatureCastAgenda, AOneShotPickedUpIsCastAndTheGlobeUsedGoesAfterTheCast)
{
	const auto agenda = CastOneShotAt({.style = OneShotStyle::Aggressive,
	                                   .magicType = 5,
	                                   .target = 7,
	                                   .height = 15.0f,
	                                   .inHand = false,
	                                   .pickUp = 9u,
	                                   .used = 9u});
	ASSERT_EQ(agenda.size(), 7u);
	EXPECT_EQ(agenda[0].kind, Step::Kind::Object);
	EXPECT_EQ(agenda[0].order.kind, ObjectOrder::Kind::PickUp);
	EXPECT_EQ(agenda[0].order.object, 9u);
	EXPECT_EQ(agenda[1].movement.kind, Movement::Kind::GoNearObject);
	// Angry for one it picked up
	EXPECT_EQ(agenda[1].face, creature_face::Cue::Anger);
	EXPECT_EQ(agenda[2].movement.kind, Movement::Kind::GetAwayFromObject);
	EXPECT_EQ(agenda[3].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(agenda[4].kind, Step::Kind::UseUpHeld);
	EXPECT_EQ(agenda[5].kind, Step::Kind::Cast);
	EXPECT_EQ(agenda[6].kind, Step::Kind::UseUp);
	EXPECT_EQ(agenda[6].object, 9u);
	// A kind one picked up backs off too; with its hand full it picks nothing up
	const auto kind = CastOneShotAt(
	    {.style = OneShotStyle::Compassionate, .magicType = 5, .target = 7, .height = 15.0f, .inHand = false, .used = 9u});
	ASSERT_EQ(kind.size(), 6u);
	EXPECT_EQ(kind[0].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_EQ(kind[1].movement.kind, Movement::Kind::GetAwayFromObject);
	EXPECT_EQ(kind.back().kind, Step::Kind::UseUp);
}

TEST(CreaturePlanActionsCasting, TheOneShotActionsCastTheGlobeInItsHandOrOneItPicksUp)
{
	namespace plan_actions = openblack::creature_plan_actions;
	using plan_actions::Build;
	using plan_actions::Target;
	const auto* inHand = plan_actions::For("CastOneOffSpellInHandAggressive");
	const auto* pickUp = plan_actions::For("PickUpAndCastOneOffSpellCompassi");
	const auto* playful = plan_actions::For("PickUpAndCastOneOffSpellPlayful");
	ASSERT_NE(inHand, nullptr);
	ASSERT_NE(pickUp, nullptr);
	ASSERT_NE(playful, nullptr);
	EXPECT_EQ(inHand->build, Build::CastOneShotInHand);
	EXPECT_EQ(pickUp->use, Target::OneShotCompassionate);
	EXPECT_EQ(playful->target, Target::Creature);
	EXPECT_NE(plan_actions::For("CastOneOffSpellInHandCompassiona"), nullptr);
	EXPECT_NE(plan_actions::For("CastOneOffSpellInHandPlayful"), nullptr);
	EXPECT_NE(plan_actions::For("PickUpAndCastOneOffSpellAggressi"), nullptr);
	EXPECT_FALSE(plan_actions::IsCast(*inHand));

	// Chosen only while it holds a globe of the kind; forced, any globe will do; with none it can't
	const plan_actions::OneShot heal {.magicType = 3, .compassionate = true};
	const plan_actions::OneShot bolt {.magicType = 4, .aggressive = true};
	plan_actions::Situation situation {.height = 10.0f};
	EXPECT_FALSE(plan_actions::Agenda(*inHand, 7u, {}, situation, Always(0), std::nullopt).has_value());
	situation.heldOneShot = heal;
	EXPECT_FALSE(plan_actions::Agenda(*inHand, 7u, {}, situation, Always(0), std::nullopt).has_value());
	situation.forced = true;
	const auto forced = plan_actions::Agenda(*inHand, 7u, {}, situation, Always(0), std::nullopt);
	ASSERT_TRUE(forced.has_value());
	EXPECT_EQ(forced->back().cast.magicType, 3u);
	situation.forced = false;
	situation.heldOneShot = bolt;
	const auto chosen = plan_actions::Agenda(*inHand, 7u, {}, situation, Always(0), std::nullopt);
	ASSERT_TRUE(chosen.has_value());
	EXPECT_EQ(chosen->back().cast.magicType, 4u);
	EXPECT_FLOAT_EQ((*chosen)[1].movement.maxDistance, 20.0f);

	// Picking up: the globe it uses, picked up only with an empty hand
	plan_actions::Situation use {.instrument = 9u, .height = 10.0f};
	EXPECT_FALSE(plan_actions::Agenda(*pickUp, 7u, {}, use, Always(0), std::nullopt).has_value());
	use.usedOneShot = heal;
	const auto picked = plan_actions::Agenda(*pickUp, 7u, {}, use, Always(0), std::nullopt);
	ASSERT_TRUE(picked.has_value());
	EXPECT_EQ(picked->front().order.kind, ObjectOrder::Kind::PickUp);
	EXPECT_EQ(picked->back().kind, Step::Kind::UseUp);
	use.handFull = true;
	const auto full = plan_actions::Agenda(*pickUp, 7u, {}, use, Always(0), std::nullopt);
	ASSERT_TRUE(full.has_value());
	EXPECT_EQ(full->front().kind, Step::Kind::Move);
	EXPECT_EQ(full->back().object, 9u);
}

TEST(CreaturePlanActionsCasting, AGlobeIsOfAKindByItsMiraclesMarks)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const plan_actions::OneShot oneShot {.aggressive = true, .playful = true};
	EXPECT_TRUE(oneShot.Is(OneShotStyle::Aggressive));
	EXPECT_FALSE(oneShot.Is(OneShotStyle::Compassionate));
	EXPECT_TRUE(oneShot.Is(OneShotStyle::Playful));
}

TEST(CreatureCastAgenda, AOneShotThatRestoresHealthIsCastAtItself)
{
	const auto inHand = CastOneShotAtItself({.magicType = 3, .self = 4});
	ASSERT_EQ(inHand.size(), 2u);
	EXPECT_EQ(inHand[0].kind, Step::Kind::UseUpHeld);
	EXPECT_EQ(inHand[1].kind, Step::Kind::Cast);
	EXPECT_EQ(inHand[1].cast.magicType, 3u);
	EXPECT_EQ(inHand[1].cast.object, 4u);
	EXPECT_EQ(inHand[1].animation, k_CastPose[1]);
	EXPECT_FLOAT_EQ(inHand[1].seconds, k_CastHoldSeconds);
	EXPECT_EQ(inHand[1].face, creature_face::Cue::Grimace);
	// Picked up, it waits first, and the globe it used goes after the cast
	const auto picked = CastOneShotAtItself({.magicType = 3, .self = 4, .pickUp = 9u, .used = 9u, .waitSeconds = 12.5f});
	ASSERT_EQ(picked.size(), 5u);
	EXPECT_EQ(picked[0].order.kind, ObjectOrder::Kind::PickUp);
	EXPECT_EQ(picked[1].kind, Step::Kind::Wait);
	EXPECT_FLOAT_EQ(picked[1].seconds, 12.5f);
	EXPECT_EQ(picked[2].kind, Step::Kind::UseUpHeld);
	EXPECT_EQ(picked[3].cast.object, 4u);
	EXPECT_EQ(picked[4].kind, Step::Kind::UseUp);
	EXPECT_EQ(picked[4].object, 9u);
}

TEST(CreaturePlanActionsCasting, TheRestoreHealthOneShotsWaitInWholeTurnsBeforeTheyAreCastAtItself)
{
	namespace plan_actions = openblack::creature_plan_actions;
	const auto* inHand = plan_actions::For("CastOneOffSpellInHandToRestoreHe");
	const auto* pickUp = plan_actions::For("PickUpAndCastOneOffSpellToRestor");
	ASSERT_NE(inHand, nullptr);
	ASSERT_NE(pickUp, nullptr);
	EXPECT_EQ(inHand->target, plan_actions::Target::None);
	EXPECT_EQ(pickUp->use, plan_actions::Target::OneShotRestoreHealth);
	const plan_actions::OneShot heal {.magicType = 3, .compassionate = true, .restoreHealth = true};
	const plan_actions::OneShot bolt {.magicType = 4, .aggressive = true};
	plan_actions::Situation situation {.self = 5};
	situation.heldOneShot = bolt;
	EXPECT_FALSE(plan_actions::Agenda(*inHand, {}, {}, situation, Always(0), std::nullopt).has_value());
	situation.heldOneShot = heal;
	const auto cast = plan_actions::Agenda(*inHand, {}, {}, situation, Always(0), std::nullopt);
	ASSERT_TRUE(cast.has_value());
	EXPECT_EQ(cast->back().cast.object, 5u);

	// The wait: 10 seconds and a float draw of up to 20 more, cut to whole turns at ten a second
	plan_actions::Situation use {.instrument = 9u};
	use.self = 5;
	use.turnsPerSecond = 10.0f;
	use.usedOneShot = heal;
	const auto none = plan_actions::Agenda(*pickUp, {}, {}, use, Always(0), std::nullopt);
	ASSERT_TRUE(none.has_value());
	ASSERT_EQ(none->size(), 5u);
	EXPECT_FLOAT_EQ((*none)[1].seconds, 10.0f);
	use.handFull = true;
	const auto full = plan_actions::Agenda(*pickUp, {}, {}, use, Always(0), std::nullopt);
	ASSERT_TRUE(full.has_value());
	EXPECT_EQ(full->front().kind, Step::Kind::Wait);
	EXPECT_EQ(full->back().object, 9u);
}

TEST(CreatureCastMoves, GoingNearItGivesUpStuckOnlyWhenNoScriptControlsIt)
{
	using creature_cast_moves::GoingNearStuck;
	using creature_cast_moves::StuckLook;
	// every 50 turns it notes where it is, and 49 turns later gives up if it has moved less than a hundredth
	EXPECT_EQ(GoingNearStuck(100, 0.0f, false), StuckLook::Mark);
	EXPECT_EQ(GoingNearStuck(149, 0.005f, false), StuckLook::GiveUp);
	EXPECT_EQ(GoingNearStuck(149, 0.5f, false), StuckLook::None);
	EXPECT_EQ(GoingNearStuck(120, 0.0f, false), StuckLook::None);
	// under a script's control it neither looks nor gives up, as the original
	EXPECT_EQ(GoingNearStuck(100, 0.0f, true), StuckLook::None);
	EXPECT_EQ(GoingNearStuck(149, 0.0f, true), StuckLook::None);
}

// Whether a creature that turns to a thing faces it, as the original's turn to face stage answers (tools/oracle, its
// turn stubbed): the creature's and the point's map positions made metres, on top within 0.1, else the heading of the
// way between them less the creature's, wrapped once, within a sixteenth of a turn. The game's heading is the other
// way round from the creatures' movement's, so each case's heading goes in negated. The first two are cases the
// earlier steps (the way not made map positions, its heading by an arc tangent and the difference wrapped by a
// remainder) answered the other way; the last four stand on top.
TEST(CreatureCastMoves, FacingAThingIsTheOriginals)
{
	struct Case
	{
		uint32_t creatureX;
		uint32_t creatureZ;
		uint32_t pointX;
		uint32_t pointZ;
		uint32_t gameHeading;
		bool facing;
	};
	constexpr std::array<Case, 20> k_Cases {{
	    {0x44a97cb1u, 0x452a6f65u, 0x44aa1b03u, 0x452a5ff1u, 0x3fe2a64eu, false},
	    {0x454464ddu, 0x454f8859u, 0x4541caabu, 0x455364f1u, 0x4055e14bu, false},
	    {0x450a2a34u, 0x451d0f8bu, 0x44fe56f7u, 0x4521fb25u, 0x407987cdu, true},
	    {0x45089461u, 0x44a6e37cu, 0x450826deu, 0x44a666e0u, 0xbfb92018u, false},
	    {0x452f334fu, 0x45138211u, 0x4529e8feu, 0x45198cc3u, 0xc0342bf1u, false},
	    {0x44b0d193u, 0x4555f75eu, 0x44b9242eu, 0x455efe2eu, 0x40468f07u, false},
	    {0x449dab34u, 0x44a479f8u, 0x44aab1e4u, 0x44b69f70u, 0xc057c6ecu, true},
	    {0x45038e2fu, 0x453a7407u, 0x450381e7u, 0x45400f35u, 0x403079a8u, false},
	    {0x4573cfb5u, 0x44cc0423u, 0x4570f143u, 0x44cf332eu, 0xc01e184eu, false},
	    {0x44a6fb75u, 0x44a881e3u, 0x448fc377u, 0x44b06220u, 0xbfc0abb5u, true},
	    {0x44fa3071u, 0x449ef961u, 0x44fa3e95u, 0x44a1a329u, 0x4060e0c1u, false},
	    {0x4498a26cu, 0x4559cbafu, 0x44984e8bu, 0x455a1de8u, 0x4080325bu, false},
	    {0x45662547u, 0x448afadfu, 0x45672d7cu, 0x44690f0au, 0x3ef7fe5cu, true},
	    {0x44aa3e68u, 0x45182cb7u, 0x44a63ce1u, 0x450f9370u, 0xbf1f146cu, true},
	    {0x456497b1u, 0x4528e152u, 0x4561e403u, 0x4530732cu, 0xc019fa54u, false},
	    {0x449c3941u, 0x457161bcu, 0x4497fb65u, 0x4572fc30u, 0xc0271701u, true},
	    {0x459ab7a4u, 0x458d731eu, 0x459ab799u, 0x458d7303u, 0x4058c820u, true},
	    {0x4497f0aeu, 0x452b48b2u, 0x4497f1e8u, 0x452b4a01u, 0x3f9b5581u, true},
	    {0x4591ee10u, 0x454d9e52u, 0x4591ee44u, 0x454d9ed5u, 0x4007f774u, true},
	    {0x44d720a3u, 0x4599b2acu, 0x44d721e4u, 0x4599b328u, 0x40743220u, true},
	}};
	for (const auto& c : k_Cases)
	{
		const glm::vec2 creature {std::bit_cast<float>(c.creatureX), std::bit_cast<float>(c.creatureZ)};
		const glm::vec2 point {std::bit_cast<float>(c.pointX), std::bit_cast<float>(c.pointZ)};
		EXPECT_EQ(creature_cast_moves::Facing(creature, -std::bit_cast<float>(c.gameHeading), point), c.facing)
		    << std::hex << c.creatureX << " " << c.pointX << " " << c.gameHeading;
	}
}

// A walk up to a thing to pick up or stomp on fails only where the creature cannot stand; a creature that cannot walk
// now asks again on the next turn
TEST(CreatureCastMoves, AWalkToAThingFailsOnlyWhereItCannotStand)
{
	using creature_cast_moves::WalkStart;
	using creature_cast_moves::WalkStartOf;
	EXPECT_EQ(WalkStartOf(true, true), WalkStart::Walking);
	EXPECT_EQ(WalkStartOf(false, true), WalkStart::TryAgain);
	EXPECT_EQ(WalkStartOf(false, false), WalkStart::NoWay);
}

// As the original's builders name them: a cast is its action's main step even with a step after it (the point after
// an impressive cast, the globe used up after a one-shot cast), and the throw is the main step of a throw to the
// player, before its happy look (docs/wiki/creature/mind.md, the seen mark)
TEST(CreatureCastAgenda, ACastAndAThrowToThePlayerAreTheirActionsMainSteps)
{
	const auto lastMain = [](const std::vector<Step>& agenda) {
		std::optional<size_t> main;
		for (size_t i = 0; i < agenda.size(); ++i)
		{
			if (agenda[i].main)
			{
				main = i;
			}
		}
		return main;
	};
	// go near, back off, beckon, turn, cast, point
	const auto impress = CastToImpress(4, 7, 10.0f, Always(1));
	ASSERT_EQ(impress.size(), 6U);
	EXPECT_EQ(impress[4].kind, Step::Kind::Cast);
	EXPECT_EQ(lastMain(impress), std::optional<size_t> {4});
	// pick up, go near, back off, turn, hand emptied, cast, globe used up
	const auto oneShot = CastOneShotAt({.style = OneShotStyle::Aggressive,
	                                    .magicType = 4,
	                                    .target = 7,
	                                    .height = 10.0f,
	                                    .inHand = false,
	                                    .pickUp = 8,
	                                    .used = 8});
	ASSERT_EQ(oneShot.size(), 7U);
	EXPECT_EQ(oneShot[5].kind, Step::Kind::Cast);
	EXPECT_EQ(lastMain(oneShot), std::optional<size_t> {5});
	// pick up, wait, hand emptied, cast, globe used up
	const auto atItself = CastOneShotAtItself({.magicType = 10, .self = 3, .pickUp = 8, .used = 8, .waitSeconds = 10.0f});
	ASSERT_EQ(atItself.size(), 5U);
	EXPECT_EQ(atItself[3].kind, Step::Kind::Cast);
	EXPECT_EQ(lastMain(atItself), std::optional<size_t> {3});
	// pick up, throw, happy look
	const auto toPlayer = ThrowToPlayer(5, glm::vec3(1.0f, 2.0f, 3.0f), false);
	ASSERT_EQ(toPlayer.size(), 3U);
	EXPECT_EQ(lastMain(toPlayer), std::optional<size_t> {1});
}

TEST(CreatureCastMoves, AGoNearStopsWhenTheCreatureGoesOnToADifferentStepOrAgenda)
{
	// The step that started the move
	EXPECT_TRUE(cast_moves::BelongsToStep(7, 2, 7, 2));
	// The next step of the same agenda
	EXPECT_FALSE(cast_moves::BelongsToStep(7, 2, 7, 3));
	// The same step of a new agenda, such as a plan forced after a slap
	EXPECT_FALSE(cast_moves::BelongsToStep(7, 0, 8, 0));
	// The agenda ended and the creature has no step
	EXPECT_FALSE(cast_moves::BelongsToStep(7, 2, 7, 4));
}
