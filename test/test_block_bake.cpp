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

#include <algorithm>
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

// Several blocks of a frame baked in two passes (each block's mesh shadows in the blocks' order with the one rasteriser,
// then the rest of each block's bake in any order, each with its own texture shadows' scratch) give the texels the
// single bake gives them one after another with one scratch, byte for byte, over two frames: the rasteriser's edge
// tables carry over from block to block and from frame to frame in both. The blocks have house shadows clipped at the
// block's edges, a degenerate triangle, footprints, a forest past the inner lanes' threshold, and each block's mask
// cleared once at its first caster, a mesh or a texture, as the single bake clears it
TEST(BlockBake, BlocksBakedInTwoPassesAreTheSingleBakesOneAfterAnother)
{
	// a tree: a bumpy sheet whose alpha is a pattern
	std::vector<glm::vec3> positions;
	std::vector<glm::vec2> uvs;
	std::vector<std::array<uint16_t, 3>> sheet;
	constexpr int k_Grid = 8;
	for (int z = 0; z < k_Grid; ++z)
	{
		for (int x = 0; x < k_Grid; ++x)
		{
			positions.emplace_back(static_cast<float>(x) - 4.0f, 3.0f + static_cast<float>((x * 3 + z * 5) % 6),
			                       static_cast<float>(z) - 4.0f);
			uvs.emplace_back(static_cast<float>(x) / k_Grid, static_cast<float>(z) / k_Grid);
		}
	}
	for (int z = 0; z + 1 < k_Grid; ++z)
	{
		for (int x = 0; x + 1 < k_Grid; ++x)
		{
			const auto at = [](int i, int j) { return static_cast<uint16_t>(j * k_Grid + i); };
			sheet.push_back({at(x, z), at(x + 1, z), at(x, z + 1)});
			sheet.push_back({at(x + 1, z), at(x + 1, z + 1), at(x, z + 1)});
		}
	}
	std::vector<uint8_t> alpha(64 * 64);
	for (size_t i = 0; i < alpha.size(); ++i)
	{
		alpha[i] = static_cast<uint8_t>(((i * 53) % 241) & 0xF0);
	}
	const std::array<TextureShadowPart, 1> tree {
	    TextureShadowPart {.positions = positions, .uvs = uvs, .triangles = sheet, .alpha = alpha}};
	// a house: a box's top, tall enough that its shadow runs off the block when it stands near an edge, with a
	// degenerate triangle (two corners the same) among its triangles
	const std::array<glm::vec3, 4> roof {glm::vec3 {-6.0f, 30.0f, -6.0f}, glm::vec3 {6.0f, 30.0f, -6.0f},
	                                     glm::vec3 {6.0f, 30.0f, 6.0f}, glm::vec3 {-6.0f, 30.0f, 6.0f}};
	const std::array<std::array<uint16_t, 3>, 3> roofTriangles {{{0, 1, 2}, {0, 2, 2}, {0, 2, 3}}};
	const std::array<ShadowPart, 1> house {ShadowPart {.vertices = roof, .triangles = roofTriangles, .doubleSided = true}};
	const Square square(3.0f);
	// four blocks, the mask cleared at each one's first caster: 0 houses only, near the edges (and past them); 1 a
	// forest whose first caster is a tree, with houses among the trees; 2 a house first, then a few trees (fewer than
	// the inner lanes take); 3 trees alone (only texture shadows)
	const std::array<glm::uvec2, 4> blocks {glm::uvec2 {3, 5}, glm::uvec2 {4, 5}, glm::uvec2 {3, 6}, glm::uvec2 {4, 6}};
	std::mt19937 random(2112);
	std::array<std::vector<BakeObject>, 4> objects;
	for (size_t b = 0; b < blocks.size(); ++b)
	{
		const glm::vec2 corner {static_cast<float>(blocks[b].x) * 160.0f, static_cast<float>(blocks[b].y) * 160.0f};
		std::uniform_real_distribution<float> along(-20.0f, 180.0f);
		const int count = b == 1 ? 40 : 12;
		for (int i = 0; i < count; ++i)
		{
			BakeObject object {.placement = At(corner.x + along(random), corner.y + along(random)), .castsShadow = true};
			const bool isTree = (b == 1 && i % 5 != 1) || (b == 2 && i % 3 == 1) || b == 3;
			if (isTree)
			{
				object.shadowFromAlpha = true;
				object.alphaShadow = tree;
			}
			else
			{
				object.shadow = house;
				object.footprint = square.Picture();
			}
			objects.at(b).push_back(object);
		}
	}
	// at least the threshold's trees in the forest block, so that its single bake draws them on the inner lanes
	ASSERT_GE(std::ranges::count_if(objects[1], [](const BakeObject& o) { return o.shadowFromAlpha; }),
	          static_cast<std::ptrdiff_t>(k_ParallelTextureShadows));
	// the first casters: a house, a tree, a house, a tree; block 3 has no mesh caster at all, block 2 too few trees for
	// the lanes
	ASSERT_FALSE(objects[0].front().shadowFromAlpha);
	ASSERT_TRUE(objects[1].front().shadowFromAlpha);
	ASSERT_FALSE(objects[2].front().shadowFromAlpha);
	ASSERT_TRUE(std::ranges::all_of(objects[3], [](const BakeObject& o) { return o.shadowFromAlpha; }));
	ASSERT_LT(std::ranges::count_if(objects[2], [](const BakeObject& o) { return o.shadowFromAlpha; }),
	          static_cast<std::ptrdiff_t>(k_ParallelTextureShadows));
	std::vector<uint16_t> base(static_cast<size_t>(k_Size) * k_Size);
	for (size_t i = 0; i < base.size(); ++i)
	{
		base[i] = static_cast<uint16_t>(0x8000u | ((i * 40503u) & 0x7FFFu));
	}
	const auto mapPosition = [](glm::uvec2 block) {
		return glm::vec2 {static_cast<float>(block.x) * 160.0f, static_cast<float>(block.y) * 160.0f};
	};
	BakeScratch single(k_Size);
	BakeScratch twoPass(k_Size);
	std::vector<TextureShadowScratch> lanes(4);
	for (int frame = 0; frame < 2; ++frame)
	{
		std::array<std::vector<uint16_t>, 4> expected {base, base, base, base};
		for (size_t b = 0; b < blocks.size(); ++b)
		{
			BakePrints(expected.at(b), blocks[b], mapPosition(blocks[b]), {.objects = objects.at(b)}, single);
		}
		std::array<std::vector<uint16_t>, 4> texels {base, base, base, base};
		std::array<BakeMask, 4> masks;
		for (size_t b = 0; b < blocks.size(); ++b)
		{
			BakeMeshShadows(blocks[b], {.objects = objects.at(b)}, twoPass, masks.at(b));
		}
		// the second pass in another order, each block on its own scratch
		for (const size_t b : {size_t {2}, size_t {0}, size_t {3}, size_t {1}})
		{
			BakeRest(texels.at(b), blocks[b], mapPosition(blocks[b]), {.objects = objects.at(b)}, k_Size, masks.at(b),
			         lanes.at(b));
		}
		for (size_t b = 0; b < blocks.size(); ++b)
		{
			EXPECT_EQ(texels.at(b), expected.at(b)) << "frame " << frame << ", block " << b;
			// the bake did change the block, or the comparison would prove little
			EXPECT_NE(expected.at(b), base) << "frame " << frame << ", block " << b;
		}
	}
}
