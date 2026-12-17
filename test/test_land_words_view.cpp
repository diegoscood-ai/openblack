/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The land words view (Debug/ModGroundOverlay.h): a cell's words are those of the material drawn most there, the same the
// grass grows by, and their colours by the view

#include <cstdint>

#include <array>
#include <random>

#include <gtest/gtest.h>

#include "Debug/ModGroundOverlay.h"
#include "ModPlants.h"

namespace overlay = openblack::debug::mod_ground_overlay;
namespace mod_plants = openblack::mod_plants;
using openblack::mod_ground::DrawnMaterials;

TEST(LandWordsView, ACellsWordsAreThoseOfTheMaterialDrawnMost)
{
	const std::array<mod_plants::MaterialWord, 3> words {{{.biome = 0, .ground = 0}, {.biome = 4, .ground = 1}, {}}};
	EXPECT_EQ(overlay::WordsOfCell({.firstShare = 0.7f, .firstIndex = 1, .secondIndex = 0}, words).biome, 4);
	EXPECT_EQ(overlay::WordsOfCell({.firstShare = 0.3f, .firstIndex = 1, .secondIndex = 0}, words).biome, 0);
	EXPECT_EQ(overlay::WordsOfCell({.firstShare = 0.5f, .firstIndex = 1, .secondIndex = 0}, words).biome, 4);
	// none past the land's materials, nor for a cell with no material
	EXPECT_EQ(overlay::WordsOfCell({.firstShare = 1.0f, .firstIndex = 9, .secondIndex = 0}, words).biome, -1);
	EXPECT_EQ(overlay::WordsOfCell({.firstShare = 1.0f}, words).ground, -1);
}

// What the view shows is what the grass reads: a kind growing on one cell's word set grows there on at least half its
// share exactly where the view gives the cell that word
TEST(LandWordsView, TheViewsWordForACellIsTheOneTheGrassGrowsMostBy)
{
	mod_plants::Kind meadowGrass;
	meadowGrass.wordBiomes.set(0);
	meadowGrass.wordGrounds.set(0);
	const std::array<mod_plants::MaterialWord, 4> words {
	    {{.biome = 0, .ground = 0}, {.biome = 4, .ground = 1}, {.biome = 3, .ground = 0}, {}}};
	std::mt19937 engine(1217);
	std::uniform_real_distribution<float> share(0.0f, 1.0f);
	std::uniform_int_distribution<size_t> index(0, words.size() - 1);
	for (int c = 0; c < 5000; ++c)
	{
		const size_t first = index(engine);
		size_t second = index(engine);
		if (second == first)
		{
			second = (first + 1) % words.size();
		}
		mod_plants::Ground ground;
		ground.painted = DrawnMaterials {.firstShare = share(engine), .firstIndex = first, .secondIndex = second};
		if (ground.painted->firstShare == 0.5f)
		{
			continue;
		}
		ground.firstWords = words.at(first);
		ground.secondWords = words.at(second);
		const auto shown = overlay::WordsOfCell(*ground.painted, words);
		const bool grassShown = mod_plants::GrowsOnWords(meadowGrass, shown);
		const bool grassMostly = mod_plants::WordShareOf(meadowGrass, ground) > 0.5f;
		ASSERT_EQ(grassShown, grassMostly) << c;
	}
}

// The words' view over the whole view: the near view's reach close up, 2.5 times the camera's distance farther out, the
// land's side at most, and squares of more cells so that about 49 a side are drawn
TEST(LandWordsView, TheWholeViewReachesWithTheCameraInCoarserSquares)
{
	using openblack::debug::mod_ground_overlay::WideViewOf;
	EXPECT_EQ(WideViewOf(20.0f, 512, 12).reach, 12);
	EXPECT_EQ(WideViewOf(20.0f, 512, 12).step, 1);
	EXPECT_EQ(WideViewOf(400.0f, 512, 12).reach, 100);
	EXPECT_EQ(WideViewOf(400.0f, 512, 12).step, 5);
	EXPECT_EQ(WideViewOf(5000.0f, 512, 12).reach, 512);
	EXPECT_EQ(WideViewOf(5000.0f, 512, 12).step, 22);
	// a land of 64 by 64 blocks (2048 cells a side) still draws about 49 squares a side
	const auto wide = WideViewOf(50000.0f, 2048, 12);
	EXPECT_EQ(wide.reach, 2048);
	EXPECT_LE((2 * wide.reach / wide.step) + 1, 50);
	EXPECT_EQ(WideViewOf(-1.0f, 512, 12).reach, 12);
}

TEST(LandWordsView, EachViewColoursTheCellByItsWords)
{
	const mod_plants::MaterialWord savannaSoil {.biome = 3, .ground = 6};
	EXPECT_EQ(overlay::ColoursOf(overlay::WordsView::Biome, savannaSoil).fill, overlay::BiomeColour(3));
	EXPECT_FALSE(overlay::ColoursOf(overlay::WordsView::Biome, savannaSoil).stripes.has_value());
	EXPECT_EQ(overlay::ColoursOf(overlay::WordsView::Ground, savannaSoil).fill, overlay::GroundColour(6));
	const auto both = overlay::ColoursOf(overlay::WordsView::Both, savannaSoil);
	EXPECT_EQ(both.fill, overlay::BiomeColour(3));
	EXPECT_EQ(both.stripes, overlay::GroundColour(6));
	// Savanna is not Desert, and a cell with no words is grey
	EXPECT_NE(overlay::BiomeColour(3), overlay::BiomeColour(4));
	EXPECT_EQ(overlay::BiomeColour(-1), overlay::GroundColour(-1));
	EXPECT_EQ(overlay::ColoursOf(overlay::WordsView::Off, savannaSoil).fill, 0U);
}
