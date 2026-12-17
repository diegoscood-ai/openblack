/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The prints step of a block's texture (3D/BlockBake.h) with fake objects: its order (the objects' shadows and
// footprints, the land's footprints, the snow, the shadows' darkening last) and which objects and land footprints take
// part (docs/wiki/world/terrain.md#the-prints-the-16th-step).

#include <cstdint>

#include <array>
#include <memory>
#include <random>
#include <vector>

#include <gtest/gtest.h>

#include "3D/BlockBake.h"
#include "Common/WorkerPool.h"

using namespace openblack::block_texture;

namespace
{
constexpr int32_t k_Size = 256;

std::array<float, 12> At(float x, float z, float y = 0.0f)
{
	return {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, x, y, z};
}

// a picture of one opaque white texel over a square of `half` around the footprint's centre
struct Square
{
	explicit Square(float half)
	    : triangles {{.corners = {glm::vec2 {-half, -half}, glm::vec2 {half, -half}, glm::vec2 {half, half}},
	                  .texels = {glm::vec2 {0.0f}, glm::vec2 {0.0f}, glm::vec2 {0.0f}}},
	                 {.corners = {glm::vec2 {-half, -half}, glm::vec2 {half, half}, glm::vec2 {-half, half}},
	                  .texels = {glm::vec2 {0.0f}, glm::vec2 {0.0f}, glm::vec2 {0.0f}}}}
	{
	}
	std::array<uint16_t, 1> white {0xFFFF};
	std::vector<PrintTriangle> triangles;
	[[nodiscard]] PrintPicture Picture() const { return {.width = 1, .height = 1, .texels = white, .triangles = triangles}; }
};

size_t TexelOf(float x, float z)
{
	return static_cast<size_t>(x * 1.6f) * k_Size + static_cast<size_t>(z * 1.6f);
}
} // namespace

TEST(BlockBake, AnObjectThatNeitherCastsNorPrintsIsLeftOut)
{
	const Square square(20.0f);
	std::vector<uint16_t> texels(k_Size * k_Size, 0x5000);
	BakeScratch scratch(k_Size);
	const std::array<BakeObject, 1> objects {{{.placement = At(80.0f, 80.0f), .footprint = square.Picture()}}};
	BakePrints(texels, {0, 0}, {0.0f, 0.0f}, {.objects = objects}, scratch);
	EXPECT_EQ(texels[TexelOf(80.0f, 80.0f)], 0x5000);
}

TEST(BlockBake, AShadowCasterPrintsItsMeshsFootprintToo)
{
	const Square square(20.0f);
	std::vector<uint16_t> texels(k_Size * k_Size, 0x5000);
	BakeScratch scratch(k_Size);
	const std::array<BakeObject, 1> objects {
	    {{.placement = At(80.0f, 80.0f), .castsShadow = true, .footprint = square.Picture()}}};
	BakePrints(texels, {0, 0}, {0.0f, 0.0f}, {.objects = objects}, scratch);
	EXPECT_EQ(texels[TexelOf(80.0f, 80.0f)], 0x5EEE);
}

TEST(BlockBake, TheShadowsDarkenWhatThePrintsLeft)
{
	// a flat square on the ground under the footprint: its shadow is itself, and darkens the printed white by half
	const Square square(20.0f);
	const std::array<glm::vec3, 4> corners {glm::vec3 {-30.0f, 0.0f, -30.0f}, glm::vec3 {30.0f, 0.0f, -30.0f},
	                                        glm::vec3 {30.0f, 0.0f, 30.0f}, glm::vec3 {-30.0f, 0.0f, 30.0f}};
	const std::array<std::array<uint16_t, 3>, 2> faces {{{0, 1, 2}, {0, 2, 3}}};
	const std::array<ShadowPart, 1> parts {{{.vertices = corners, .triangles = faces, .doubleSided = true}}};
	std::vector<uint16_t> texels(k_Size * k_Size, 0x5000);
	BakeScratch scratch(k_Size);
	const std::array<BakeObject, 1> objects {
	    {{.placement = At(80.0f, 80.0f), .castsShadow = true, .shadow = parts, .footprint = square.Picture()}}};
	BakePrints(texels, {0, 0}, {0.0f, 0.0f}, {.objects = objects}, scratch);
	// 0xE x 128 / 256 = 7 a nibble, the alpha kept
	EXPECT_EQ(texels[TexelOf(80.0f, 80.0f)], 0x5777);
	// outside the shadow and the print: as painted
	EXPECT_EQ(texels[TexelOf(10.0f, 150.0f)], 0x5000);
}

TEST(BlockBake, OnlyTheLandsFootprintsOverTheBlockPrint)
{
	const Square square(20.0f);
	std::vector<uint16_t> texels(k_Size * k_Size, 0x5000);
	BakeScratch scratch(k_Size);
	// the block at (1, 2): its square from (160, 320) to (320, 480)
	const std::array<LandPrint, 2> prints {{
	    {.picture = square.Picture(), .placement = At(240.0f, 400.0f), .box = {220.0f, 380.0f, 260.0f, 420.0f}},
	    {.picture = square.Picture(), .placement = At(240.0f, 400.0f), .box = {330.0f, 380.0f, 360.0f, 420.0f}},
	}};
	BakePrints(texels, {1, 2}, {160.0f, 320.0f}, {.landPrints = std::span(prints).first(1)}, scratch);
	EXPECT_EQ(texels[TexelOf(80.0f, 80.0f)], 0x5EEE);
	std::ranges::fill(texels, uint16_t {0x5000});
	BakePrints(texels, {1, 2}, {160.0f, 320.0f}, {.landPrints = std::span(prints).last(1)}, scratch);
	EXPECT_EQ(texels[TexelOf(80.0f, 80.0f)], 0x5000);
}

namespace
{
/// The bake as it was before its trees' shadows went on the worker pool's lanes, for the objects alone: each object in
/// turn, its shadow into the mask and its footprint into the texels, then the shadows' darkening
void FrozenBake(std::span<uint16_t> texels, glm::uvec2 block, std::span<const BakeObject> objects, BakeScratch& scratch)
{
	const int32_t size = scratch.size;
	scratch.raster.clipX = 4 * size;
	scratch.raster.clipY = 2 * size;
	const glm::vec2 origin {static_cast<float>(block.x) * 160.0f, static_cast<float>(block.y) * 160.0f};
	bool shadowed = false;
	for (const auto& object : objects)
	{
		if (!object.castsShadow && !object.printsFootprint)
		{
			continue;
		}
		if (object.castsShadow)
		{
			if (!shadowed)
			{
				std::fill_n(scratch.mask.begin(), static_cast<size_t>(size) * static_cast<size_t>(size), uint8_t {0});
				shadowed = true;
			}
			if (object.shadowFromAlpha)
			{
				DrawTextureShadow(scratch.mask, size, block, object.placement, object.alphaShadow);
			}
			for (const auto& part : object.shadowFromAlpha ? std::span<const ShadowPart> {} : object.shadow)
			{
				const auto ground = ProjectShadow(part.vertices, object.placement, object.placement[10]);
				std::vector<glm::vec2> points;
				for (const auto& point : ground)
				{
					points.push_back(ShadowMaskPoint(point, origin, size));
				}
				DrawShadowTriangles(scratch.raster, scratch.mask, size, points, part.triangles, part.doubleSided,
				                    object.temple);
			}
		}
		if (object.footprint.has_value())
		{
			PrintFootprint(texels, size, block, *object.footprint, object.placement, PrintMode::Colour);
		}
	}
	if (shadowed)
	{
		ApplyShadow(texels, std::span(scratch.mask).first(static_cast<size_t>(size) * static_cast<size_t>(size)),
		            scratch.table);
	}
}
} // namespace

// A block under a forest (many trees whose texture casts their shadow), with houses' mesh shadows and footprints among
// them, bakes byte for byte as before whether its trees' shadows are drawn on one lane or on many
TEST(BlockBake, ABlockUnderAForestBakesAsBeforeOnAnyNumberOfLanes)
{
	const glm::uvec2 block {3, 5};
	// a tree: a bumpy sheet whose alpha is a pattern
	std::vector<glm::vec3> positions;
	std::vector<glm::vec2> uvs;
	std::vector<std::array<uint16_t, 3>> triangles;
	constexpr int k_Grid = 12;
	for (int z = 0; z < k_Grid; ++z)
	{
		for (int x = 0; x < k_Grid; ++x)
		{
			positions.emplace_back(static_cast<float>(x) - 6.0f, 4.0f + static_cast<float>((x * 5 + z * 3) % 7),
			                       static_cast<float>(z) - 6.0f);
			uvs.emplace_back(static_cast<float>(x) / k_Grid, static_cast<float>(z) / k_Grid);
		}
	}
	for (int z = 0; z + 1 < k_Grid; ++z)
	{
		for (int x = 0; x + 1 < k_Grid; ++x)
		{
			const auto at = [](int i, int j) { return static_cast<uint16_t>(j * k_Grid + i); };
			triangles.push_back({at(x, z), at(x + 1, z), at(x, z + 1)});
			triangles.push_back({at(x + 1, z), at(x + 1, z + 1), at(x, z + 1)});
		}
	}
	std::vector<uint8_t> alpha(64 * 64);
	for (size_t i = 0; i < alpha.size(); ++i)
	{
		alpha[i] = static_cast<uint8_t>(((i * 37) % 251) & 0xF0);
	}
	const std::array<TextureShadowPart, 1> tree {
	    TextureShadowPart {.positions = positions, .uvs = uvs, .triangles = triangles, .alpha = alpha}};
	// a house: a box's top, its shadow from its mesh
	const std::array<glm::vec3, 4> roof {glm::vec3 {-4.0f, 6.0f, -4.0f}, glm::vec3 {4.0f, 6.0f, -4.0f},
	                                     glm::vec3 {4.0f, 6.0f, 4.0f}, glm::vec3 {-4.0f, 6.0f, 4.0f}};
	const std::array<std::array<uint16_t, 3>, 2> roofTriangles {{{0, 1, 2}, {0, 2, 3}}};
	const std::array<ShadowPart, 1> house {ShadowPart {.vertices = roof, .triangles = roofTriangles, .doubleSided = true}};
	const Square square(3.0f);
	std::mt19937 random(1217);
	std::uniform_real_distribution<float> across(470.0f, 650.0f);
	std::uniform_real_distribution<float> down(790.0f, 970.0f);
	std::vector<BakeObject> objects;
	for (int i = 0; i < 60; ++i)
	{
		BakeObject object {.placement = At(across(random), down(random), 0.0f), .castsShadow = true};
		if (i % 7 == 3)
		{
			object.shadow = house;
			object.footprint = square.Picture();
		}
		else
		{
			object.shadowFromAlpha = true;
			object.alphaShadow = tree;
		}
		objects.push_back(object);
	}
	std::vector<uint16_t> base(static_cast<size_t>(k_Size) * k_Size);
	for (size_t i = 0; i < base.size(); ++i)
	{
		base[i] = static_cast<uint16_t>(0x8000u | ((i * 2654435761u) & 0x7FFFu));
	}
	// twice with one scratch, as the game bakes one block after another with its edge tables carried over
	std::vector<uint16_t> expected = base;
	std::vector<uint16_t> expectedAgain = base;
	BakeScratch frozen(k_Size);
	FrozenBake(expected, block, objects, frozen);
	FrozenBake(expectedAgain, block, objects, frozen);
	for (const size_t threads : {size_t {0}, size_t {1}, size_t {3}, size_t {7}})
	{
		BakeScratch scratch(k_Size, std::make_unique<openblack::WorkerPool>(threads));
		std::vector<uint16_t> texels = base;
		BakePrints(texels, block, {480.0f, 800.0f}, {.objects = objects}, scratch);
		EXPECT_EQ(texels, expected) << threads << " threads";
		std::vector<uint16_t> again = base;
		BakePrints(again, block, {480.0f, 800.0f}, {.objects = objects}, scratch);
		EXPECT_EQ(again, expectedAgain) << threads << " threads, again";
	}
	// and with too few trees to go on the lanes
	const std::span<const BakeObject> few(objects.data(), 5);
	std::vector<uint16_t> fewExpected = base;
	BakeScratch fewFrozen(k_Size);
	FrozenBake(fewExpected, block, few, fewFrozen);
	BakeScratch fewScratch(k_Size, std::make_unique<openblack::WorkerPool>(3));
	std::vector<uint16_t> fewTexels = base;
	BakePrints(fewTexels, block, {480.0f, 800.0f}, {.objects = few}, fewScratch);
	EXPECT_EQ(fewTexels, fewExpected);
}
