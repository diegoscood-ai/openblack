/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The land's own prints as the bake takes them (ecs::land_prints::LandPrintsOf), kept from one block's bake to the next
// (RefreshLandPrints): in the order the per-block walk gave them, and the same kept as made afresh

#include <cstdint>

#include <array>
#include <optional>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include "ECS/LandFootprintRules.h"
#include "ECS/LandPrints.h"

using namespace openblack;
using namespace openblack::ecs;

namespace
{
/// Two footprints of their own pictures, a triangle each: a ground print's (mesh 11) and the streams' bed and channel
struct Footprints
{
	std::vector<uint16_t> printTexels = std::vector<uint16_t>(4, 0x1234);
	std::vector<uint16_t> bedTexels = std::vector<uint16_t>(4, 0x5678);
	std::vector<uint16_t> channelTexels = std::vector<uint16_t>(4, 0x9ABC);
	std::vector<glm::vec2> corners {{0.0f, 0.0f}, {8.0f, 0.0f}, {0.0f, 6.0f}};
	[[nodiscard]] land_prints::FootprintShape Of(const std::vector<uint16_t>& texels) const
	{
		return {.picture = {.width = 2, .height = 2, .texels = texels, .triangles = {}}, .corners = corners};
	}
	[[nodiscard]] land_prints::FootprintOf ByMesh() const
	{
		return [this](entt::id_type mesh) -> std::optional<land_prints::FootprintShape> {
			if (mesh == 11)
			{
				return Of(printTexels);
			}
			return std::nullopt;
		};
	}
};

std::array<float, 12> At(float x, float z)
{
	return {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, x, 0.0f, z};
}

void ExpectSame(const std::vector<block_texture::LandPrint>& a, const std::vector<block_texture::LandPrint>& b)
{
	ASSERT_EQ(a.size(), b.size());
	for (size_t i = 0; i < a.size(); ++i)
	{
		EXPECT_EQ(a[i].placement, b[i].placement) << i;
		EXPECT_EQ(a[i].mode, b[i].mode) << i;
		EXPECT_EQ(a[i].strength, b[i].strength) << i;
		EXPECT_EQ(a[i].box, b[i].box) << i;
		EXPECT_EQ(a[i].picture.texels.data(), b[i].picture.texels.data()) << i;
	}
}
} // namespace

// The ground prints first, in GroundPrintOrder (a mesh with no footprint left out), then the streams' channels and beds,
// the newest first, each boxed by its footprint's corners where it lies
TEST(LandPrintsCache, TheLandsPrintsAreTheGroundPrintsThenTheStreamsNewestFirst)
{
	const Footprints footprints;
	const std::vector<land_footprints::GroundPrintThing> things {
	    {.mesh = 11, .placement = At(100.0f, 200.0f), .made = 1, .printed = true},
	    {.mesh = 12, .placement = At(110.0f, 200.0f), .made = 2, .printed = true},
	    {.mesh = 11, .placement = At(120.0f, 200.0f), .made = 3, .printed = true},
	};
	const std::vector<land_prints::StreamPrintThing> streams {
	    {.sequence = 5, .channel = false, .model = glm::translate(glm::mat4(1.0f), glm::vec3(300.0f, 0.0f, 40.0f))},
	    {.sequence = 7, .channel = true, .model = glm::translate(glm::mat4(1.0f), glm::vec3(310.0f, 0.0f, 40.0f))},
	    {.sequence = 6, .channel = false, .model = glm::translate(glm::mat4(1.0f), glm::vec3(320.0f, 0.0f, 40.0f))},
	};
	const auto prints = land_prints::LandPrintsOf(things, streams, footprints.ByMesh(), footprints.Of(footprints.bedTexels),
	                                              footprints.Of(footprints.channelTexels));
	// the ground prints with a footprint, in their order
	std::vector<size_t> ground;
	for (const auto index : land_footprints::GroundPrintOrder(things))
	{
		if (things[index].mesh == 11)
		{
			ground.push_back(index);
		}
	}
	ASSERT_EQ(prints.size(), ground.size() + streams.size());
	for (size_t i = 0; i < ground.size(); ++i)
	{
		EXPECT_EQ(prints[i].placement, things[ground[i]].placement) << i;
		EXPECT_EQ(prints[i].mode, block_texture::PrintMode::Colour);
		EXPECT_EQ(prints[i].picture.texels.data(), footprints.printTexels.data());
	}
	// then the streams by their sequence, the newest first: the channel (7) lowers the alpha, the beds colour
	const auto& channel = prints[ground.size()];
	const auto& newerBed = prints[ground.size() + 1];
	const auto& olderBed = prints[ground.size() + 2];
	EXPECT_EQ(channel.mode, block_texture::PrintMode::Alpha);
	EXPECT_EQ(channel.picture.texels.data(), footprints.channelTexels.data());
	EXPECT_EQ(channel.box, glm::vec4(310.0f, 40.0f, 318.0f, 46.0f));
	EXPECT_EQ(newerBed.box, glm::vec4(320.0f, 40.0f, 328.0f, 46.0f));
	EXPECT_EQ(olderBed.box, glm::vec4(300.0f, 40.0f, 308.0f, 46.0f));
	EXPECT_EQ(newerBed.picture.texels.data(), footprints.bedTexels.data());
	// without the streams' footprints, the ground prints alone
	EXPECT_EQ(land_prints::LandPrintsOf(things, streams, footprints.ByMesh(), std::nullopt, std::nullopt).size(),
	          ground.size());
}

// Kept from one bake to the next: the same as made afresh, made again only when a thing or a stream changed
TEST(LandPrintsCache, TheKeptPrintsAreTheFreshOnesAndAreMadeAgainOnlyOnAChange)
{
	const Footprints footprints;
	std::vector<land_footprints::GroundPrintThing> things {
	    {.mesh = 11, .placement = At(100.0f, 200.0f), .made = 1, .printed = true},
	    {.mesh = 11, .placement = At(120.0f, 200.0f), .made = 2, .printed = true},
	};
	std::vector<land_prints::StreamPrintThing> streams {
	    {.sequence = 3, .channel = false, .model = glm::translate(glm::mat4(1.0f), glm::vec3(300.0f, 0.0f, 40.0f))},
	};
	const auto bed = footprints.Of(footprints.bedTexels);
	const auto channel = footprints.Of(footprints.channelTexels);
	land_prints::BakeSourcesCache cache;
	EXPECT_TRUE(land_prints::RefreshLandPrints(cache, things, streams, footprints.ByMesh(), bed, channel));
	ExpectSame(cache.prints, land_prints::LandPrintsOf(things, streams, footprints.ByMesh(), bed, channel));
	// the same things: kept
	EXPECT_FALSE(land_prints::RefreshLandPrints(cache, things, streams, footprints.ByMesh(), bed, channel));
	// a print moved: made again, as afresh
	things[1].placement = At(125.0f, 200.0f);
	EXPECT_TRUE(land_prints::RefreshLandPrints(cache, things, streams, footprints.ByMesh(), bed, channel));
	ExpectSame(cache.prints, land_prints::LandPrintsOf(things, streams, footprints.ByMesh(), bed, channel));
	// a stream added: made again
	streams.push_back(
	    {.sequence = 4, .channel = true, .model = glm::translate(glm::mat4(1.0f), glm::vec3(310.0f, 0.0f, 40.0f))});
	EXPECT_TRUE(land_prints::RefreshLandPrints(cache, things, streams, footprints.ByMesh(), bed, channel));
	ExpectSame(cache.prints, land_prints::LandPrintsOf(things, streams, footprints.ByMesh(), bed, channel));
	EXPECT_FALSE(land_prints::RefreshLandPrints(cache, things, streams, footprints.ByMesh(), bed, channel));
}

// The cells a block's prints step reads: 4 before the block to 4 past it, cut at 0 and at the land's last cell (511
// on the original's maps, 1,023 on a land of 64 blocks a side, where the 32nd block reads past cell 511)
TEST(LandPrintsCells, ABlocksCellsAreCutAtTheLandsLastCell)
{
	const auto corner = land_prints::CellsOverBlock({0, 0});
	EXPECT_EQ(corner.first, glm::ivec2(0, 0));
	EXPECT_EQ(corner.last, glm::ivec2(20, 20));
	const auto inside = land_prints::CellsOverBlock({10, 15});
	EXPECT_EQ(inside.first, glm::ivec2(156, 236));
	EXPECT_EQ(inside.last, glm::ivec2(180, 260));
	const auto edge = land_prints::CellsOverBlock({31, 31});
	EXPECT_EQ(edge.first, glm::ivec2(492, 492));
	EXPECT_EQ(edge.last, glm::ivec2(511, 511));
	constexpr int32_t k_LastCell = (64 * 16) - 1;
	EXPECT_EQ(land_prints::CellsOverBlock({31, 31}, k_LastCell).last, glm::ivec2(516, 516));
	const auto far = land_prints::CellsOverBlock({63, 40}, k_LastCell);
	EXPECT_EQ(far.first, glm::ivec2(1004, 636));
	EXPECT_EQ(far.last, glm::ivec2(1023, 660));
}
