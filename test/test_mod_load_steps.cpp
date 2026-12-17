/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include <cstdint>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ECS/Systems/Implementations/ModLoadSteps.h"

using openblack::ecs::systems::ModLoadPhase;
using openblack::ecs::systems::ModLoadProgress;
using openblack::ecs::systems::ModLoadStep;
using openblack::ecs::systems::ModLoadSteps;

// The mods' load steps run in the order added, only those of the phase asked, each called until it is done, the
// loading screen's line given after each call; a step for one time goes once it ran, the others run again next time
TEST(ModLoadSteps, EachStepOfThePhaseRunsInOrderUntilItIsDone)
{
	uint64_t now = 0;
	ModLoadSteps steps([&now] { return now; });
	std::vector<std::string> ran;
	steps.Add({.mod = "a", .name = u"A", .label = u"First", .phase = ModLoadPhase::Land, .run = [&](ModLoadProgress& p) {
		           p.total = 2;
		           ++p.done;
		           ran.push_back("a" + std::to_string(p.done));
		           return p.done == 2;
	           }});
	steps.Add({.mod = "b",
	           .phase = ModLoadPhase::Start,
	           .run =
	               [&](ModLoadProgress&) {
		               ran.emplace_back("b");
		               return true;
	               },
	           .once = true});
	steps.Add({.mod = "c", .name = u"C", .phase = ModLoadPhase::Land, .run = [&](ModLoadProgress&) {
		           ran.emplace_back("c");
		           return true;
	           }});
	EXPECT_TRUE(steps.Has(ModLoadPhase::Start));
	EXPECT_FALSE(steps.Has(ModLoadPhase::Camera));
	std::vector<std::u16string> lines;
	steps.Run(ModLoadPhase::Land, [&lines](std::u16string_view line) { lines.emplace_back(line); });
	EXPECT_EQ(ran, (std::vector<std::string> {"a1", "a2", "c"}));
	EXPECT_EQ(lines, (std::vector<std::u16string> {u"A: First, 1 / 2", u"A: First, 2 / 2", u"C"}));
	// the start step once, then gone
	steps.Run(ModLoadPhase::Start, {});
	steps.Run(ModLoadPhase::Start, {});
	EXPECT_EQ(ran.back(), "b");
	EXPECT_EQ(std::count(ran.begin(), ran.end(), "b"), 1);
	EXPECT_FALSE(steps.Has(ModLoadPhase::Start));
	// a land step runs again at the next land
	steps.Run(ModLoadPhase::Land, {});
	EXPECT_EQ(std::count(ran.begin(), ran.end(), "c"), 2);
}

// A step that throws is dropped and the others go on; a step with no function is never added
TEST(ModLoadSteps, AStepThatFailsIsDroppedAndTheLoadGoesOn)
{
	ModLoadSteps steps([] { return uint64_t {0}; });
	int after = 0;
	steps.Add(
	    {.mod = "bad", .phase = ModLoadPhase::Land, .run = [](ModLoadProgress&) -> bool { throw std::runtime_error("no"); }});
	steps.Add({.mod = "good", .phase = ModLoadPhase::Land, .run = [&after](ModLoadProgress&) {
		           ++after;
		           return true;
	           }});
	steps.Add({.mod = "empty", .phase = ModLoadPhase::Camera});
	steps.Run(ModLoadPhase::Land, {});
	steps.Run(ModLoadPhase::Land, {});
	EXPECT_EQ(after, 2);
	EXPECT_FALSE(steps.Has(ModLoadPhase::Camera));
}

// A long call's own frames: the step draws between its pieces, each with its line and count so far
TEST(ModLoadSteps, ALongStepDrawsItsOwnFramesWithItsCount)
{
	ModLoadSteps steps([] { return uint64_t {0}; });
	steps.Add({.mod = "hd",
	           .name = u"Retexture",
	           .label = u"HD textures",
	           .phase = ModLoadPhase::Start,
	           .run =
	               [](ModLoadProgress& p) {
		               for (uint32_t i = 1; i <= 3; ++i)
		               {
			               p.done = i;
			               p.total = 3;
			               p.frame();
		               }
		               return true;
	               },
	           .once = true});
	std::vector<std::u16string> lines;
	steps.Run(ModLoadPhase::Start, [&lines](std::u16string_view line) { lines.emplace_back(line); });
	// three of its own, then the one after the call
	EXPECT_EQ(lines, (std::vector<std::u16string> {u"Retexture: HD textures, 1 / 3", u"Retexture: HD textures, 2 / 3",
	                                               u"Retexture: HD textures, 3 / 3", u"Retexture: HD textures, 3 / 3"}));
}
