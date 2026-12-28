/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The super villagers' temporary shadows are made at the head of the projected shadows' list as each villager becomes
// one, so the shadows list them newest first, as the super villagers' own list does: of several made in one frame the
// newest is at the head. Only an available villager whose shadow lasts has one.
// docs/wiki/rendering/shadows-and-reflections.md, docs/wiki/project/progress/rendering/shadows.md

#include <algorithm>
#include <array>
#include <list>
#include <vector>

#include <gtest/gtest.h>

#include "ECS/Components/DynamicShadow.h"
#include "ECS/Components/NotDrawn.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Registry.h"
#include "Graphics/ShadowList.h"

using namespace openblack;
using ecs::components::DynamicShadow;

namespace
{
entt::entity SuperVillager(ecs::Registry& registry)
{
	const auto thing = registry.Create();
	registry.Assign<DynamicShadow>(thing, DynamicShadow {.onObjects = false, .useSun = true});
	return thing;
}
} // namespace

// Made oldest first from the list's newest first, so that each, made at the head, leaves the newest there
TEST(ShadowListOrder, TheTemporaryShadowsAreMadeOldestFirstSoTheNewestIsAtTheHead)
{
	ecs::Registry registry;
	const auto first = SuperVillager(registry);
	const auto second = SuperVillager(registry);
	const auto third = SuperVillager(registry);
	const std::array newestFirst {third, second, first};
	EXPECT_EQ(graphics::shadow_list::TemporaryShadowsInMakingOrder(registry, newestFirst),
	          (std::vector {first, second, third}));
}

// A villager no longer a super villager (its shadow gone), an unavailable one or a deleted one has none
TEST(ShadowListOrder, OnlyAnAvailableVillagerWhoseShadowLastsHasOne)
{
	ecs::Registry registry;
	const auto kept = SuperVillager(registry);
	const auto ended = SuperVillager(registry);
	registry.Remove<DynamicShadow>(ended);
	const auto unavailable = SuperVillager(registry);
	registry.Assign<ecs::components::Unavailable>(unavailable);
	const auto deleted = SuperVillager(registry);
	registry.Destroy(deleted);
	const std::array newestFirst {deleted, unavailable, ended, kept};
	EXPECT_EQ(graphics::shadow_list::TemporaryShadowsInMakingOrder(registry, newestFirst), (std::vector {kept}));
	EXPECT_TRUE(graphics::shadow_list::TemporaryShadowsInMakingOrder(registry, {}).empty());
}

// A hidden hand or creature keeps its place in the list and casts nothing, as the original's complex update only switches
// its entry off; the others are listed only while they cast
TEST(ShadowListOrder, AHiddenComplexCasterKeepsItsEntryButCastsNothing)
{
	ecs::Registry registry;
	const auto shown = registry.Create();
	const auto hidden = registry.Create();
	registry.Assign<ecs::components::NotDrawn>(hidden);
	using graphics::shadow_list::Update;
	EXPECT_TRUE(graphics::shadow_list::CastsWhileListed(registry, shown, Update::Complex));
	EXPECT_FALSE(graphics::shadow_list::CastsWhileListed(registry, hidden, Update::Complex));
	EXPECT_TRUE(graphics::shadow_list::CastsWhileListed(registry, hidden, Update::Generic));
}

namespace
{
/// The identity plus a translation: a point's clip coordinates are its place moved by `t` (x across, z the depth)
affine::AffineMatrix Moved(glm::vec3 t)
{
	affine::AffineMatrix m;
	m.m[9] = t.x;
	m.m[10] = t.y;
	m.m[11] = t.z;
	return m;
}
} // namespace

// The shadows' block states are as many a side as the land's blocks: on a land of 64 by 64 blocks a block past the
// original's 32 has its state (seen by a camera on it, its distance to its centre), as a block within 32 does; on a land
// of 32 blocks a side the same states as the 32 x 32 table, a block placed past it left out
TEST(ShadowListBlocks, ABlockPastTheOriginals32HasItsStateOnABiggerLand)
{
	using graphics::shadow_list::BlockFact;
	using graphics::shadow_list::Blocks;
	using graphics::shadow_list::FillBlocks;
	using graphics::shadow_list::FrameInputs;
	// the block 40, 50 (its corner at 6400, 8000, height 0) and the block 1, 2 (height 100)
	const std::vector<BlockFact> facts {{.mapPosition = {6400.0f, 8000.0f}, .highestAltitude = 0.0f},
	                                    {.mapPosition = {160.0f, 320.0f}, .highestAltitude = 100.0f}};
	// a camera on the first: its X from -80 to 80 and its depth from 1000 to 1160, inside every side
	FrameInputs inputs;
	inputs.worldToClipping = Moved({-6480.0f, 0.0f, -7000.0f});
	inputs.nearW = 1.0f;
	inputs.camera = {6480.0f, 3.0f, 8084.0f};
	Blocks blocks;
	FillBlocks(facts, 64, inputs, blocks);
	ASSERT_EQ(blocks.side, 64);
	ASSERT_EQ(blocks.states.size(), 64u * 64u);
	const auto far = blocks.At(40, 50);
	EXPECT_TRUE(far.exists);
	EXPECT_TRUE(far.visible);
	// its centre (6480, 0, 8080), 3 and 4 away
	EXPECT_FLOAT_EQ(far.distance, 5.0f);
	// the other block: there, out of the camera's view
	EXPECT_TRUE(blocks.At(1, 2).exists);
	EXPECT_FALSE(blocks.At(1, 2).visible);
	// no block, and off the land: none
	EXPECT_FALSE(blocks.At(2, 1).exists);
	EXPECT_FALSE(blocks.At(64, 0).exists);
	EXPECT_FALSE(blocks.At(-1, 0).exists);
	// a land of 32 blocks a side (the original's): the block 1, 2 as before, the one placed past it left out
	FillBlocks(facts, 32, inputs, blocks);
	ASSERT_EQ(blocks.states.size(), 32u * 32u);
	EXPECT_TRUE(blocks.At(1, 2).exists);
	EXPECT_FALSE(blocks.At(40, 50).exists);
	EXPECT_EQ(std::ranges::count_if(blocks.states, [](const auto& state) { return state.exists; }), 1);
}

// A block's group verdict, when given, is its visibility: culled whole -> not visible, wholly in view -> visible, neither
// -> its own corners (the first block is in view, the second out of it, as above)
TEST(ShadowListOrder, ABlocksGroupVerdictGivesItsVisibilityWithoutItsCorners)
{
	using ecs::draw_list::GroupCull;
	using graphics::shadow_list::BlockFact;
	using graphics::shadow_list::Blocks;
	using graphics::shadow_list::FillBlocks;
	using graphics::shadow_list::FrameInputs;
	const std::vector<BlockFact> facts {{.mapPosition = {6400.0f, 8000.0f}, .highestAltitude = 0.0f},
	                                    {.mapPosition = {160.0f, 320.0f}, .highestAltitude = 100.0f}};
	FrameInputs inputs;
	inputs.worldToClipping = Moved({-6480.0f, 0.0f, -7000.0f});
	inputs.nearW = 1.0f;
	inputs.camera = {6480.0f, 3.0f, 8084.0f};
	Blocks blocks;
	// neither for both: each its own corners (in view, out of view)
	const std::vector own {GroupCull::Mixed, GroupCull::Mixed};
	FillBlocks(facts, 64, inputs, blocks, own);
	EXPECT_TRUE(blocks.At(40, 50).visible);
	EXPECT_FALSE(blocks.At(1, 2).visible);
	// the verdicts given: the first culled whole, the second wholly in view; the distance stays each block's own (5)
	const std::vector given {GroupCull::Outside, GroupCull::Inside};
	FillBlocks(facts, 64, inputs, blocks, given);
	EXPECT_FALSE(blocks.At(40, 50).visible);
	EXPECT_TRUE(blocks.At(1, 2).visible);
	EXPECT_FLOAT_EQ(blocks.At(40, 50).distance, 5.0f);
	// a verdict list of another length is not used: each block its own corners
	FillBlocks(facts, 64, inputs, blocks, std::vector {GroupCull::Inside});
	EXPECT_FALSE(blocks.At(1, 2).visible);
}

// The entries made since the last frame (the list's first ones, each made at the head) go in the order their casters got
// them, the newest at the head, as the original links each one at the head at its caster's moment; of two made at the
// same moment the producers' order stays, and the entries kept from before keep their places
TEST(ShadowListOrder, TheShadowsMadeInOneFrameAreInTheirCastersOrderTheNewestFirst)
{
	using graphics::shadow_list::ShadowInfo;
	std::list<ShadowInfo> shadows;
	const auto entry = [](uint32_t caster, uint64_t made) {
		return ShadowInfo {.caster = static_cast<entt::entity>(caster), .made = made};
	};
	// as the producers made them, each at the head: the hand (stamp 0, first), a body made at 7, a particle at 5, a
	// holder at 9, another particle at 5; then two kept from earlier frames
	for (const auto& [caster, made] : std::array<std::pair<uint32_t, uint64_t>, 5> {{{1, 0}, {2, 7}, {3, 5}, {4, 9}, {5, 5}}})
	{
		shadows.push_front(entry(caster, made));
	}
	shadows.push_back(entry(10, 100));
	shadows.push_back(entry(11, 1));
	graphics::shadow_list::OrderNewEntries(shadows, 5);
	std::vector<uint32_t> order;
	for (const auto& shadow : shadows)
	{
		order.push_back(static_cast<uint32_t>(shadow.caster));
	}
	// 9 (4), 7 (2), the two made at 5 in the producers' order at the head (5 was made after 3, so 5 first), then the
	// hand at 0; the kept ones behind, unmoved
	EXPECT_EQ(order, (std::vector<uint32_t> {4, 2, 5, 3, 1, 10, 11}));
	// no new entry: nothing moves; more asked than the list holds: the whole list is ordered
	graphics::shadow_list::OrderNewEntries(shadows, 0);
	EXPECT_EQ(shadows.front().caster, static_cast<entt::entity>(4));
	graphics::shadow_list::OrderNewEntries(shadows, 99);
	EXPECT_EQ(shadows.front().caster, static_cast<entt::entity>(10));
	EXPECT_EQ(shadows.back().caster, static_cast<entt::entity>(1));
}
