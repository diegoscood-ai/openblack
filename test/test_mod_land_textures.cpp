/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// A retexture mod's land pictures: exported, then each one the user changed drawn at its own size (to the cap), its
// mips made and its 256 by 256 for the block texture; another shape left out, saying why

#define LOCATOR_IMPLEMENTATIONS

#include <cstdint>
#include <cstdio>

#include <bit>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <LNDFile.h>
#include <gtest/gtest.h>

#include "ECS/Systems/Implementations/ModLandTextures.h"
#include "TestTempFolder.h"

using openblack::ecs::systems::ModLandTextures;

namespace
{
/// Two materials of their own looks (so that the export names them apart), on the heap
std::vector<openblack::lnd::LNDMaterial> TwoMaterials()
{
	std::vector<openblack::lnd::LNDMaterial> materials(2);
	materials[0].type = 7;
	materials[1].type = 18;
	for (size_t m = 0; m < materials.size(); ++m)
	{
		for (size_t t = 0; t < materials[m].texels.size(); ++t)
		{
			materials[m].texels[t].r = static_cast<uint16_t>((t + m * 7) & 31U);
			materials[m].texels[t].g = static_cast<uint16_t>((t / 3) & 31U);
			materials[m].texels[t].b = static_cast<uint16_t>(m * 9 & 31U);
		}
	}
	return materials;
}

/// The pictures the test writes: "size <width> <height>" stands for a grey picture of that size; anything else (the
/// export's PNGs) does not decode, which the replacement check never asks for an unchanged file
std::optional<openblack::ModLoaderStatus::Picture> Decode(std::span<const uint8_t> bytes)
{
	const std::string text(bytes.begin(), bytes.end());
	unsigned width = 0;
	unsigned height = 0;
	if (std::sscanf(text.c_str(), "size %u %u", &width, &height) != 2)
	{
		return std::nullopt;
	}
	return openblack::ModLoaderStatus::Picture {
	    .width = width, .height = height, .rgba = std::vector<uint8_t>(static_cast<size_t>(width) * height * 4, 128)};
}

class ModLandTexturesTest: public ::testing::Test
{
protected:
	void SetUp() override
	{
		_folder = openblack::test::UniqueTempPath("openblack_mod_land_textures");
		std::filesystem::remove_all(_folder);
		std::filesystem::create_directories(_folder);
	}
	void TearDown() override { std::filesystem::remove_all(_folder); }

	[[nodiscard]] ModLandTextures Make(uint32_t cap) const
	{
		return ModLandTextures(
		    _folder, [cap]() { return cap; }, &Decode);
	}
	/// The user's picture in place of the exported one of that name
	void Change(const std::string& name, uint32_t width, uint32_t height) const
	{
		std::ofstream(_folder / "assets" / "textures" / "lands" / "Land1" / name, std::ios::binary)
		    << "size " << width << " " << height;
	}

	std::filesystem::path _folder;
};
} // namespace

TEST_F(ModLandTexturesTest, AnUnchangedExportReplacesNothing)
{
	const auto materials = TwoMaterials();
	auto textures = Make(4096);
	EXPECT_FALSE(textures.Replace("Land1.lnd", materials).has_value());
	EXPECT_TRUE(std::filesystem::exists(_folder / "assets" / "textures" / "lands" / "Land1" / "Land1_Sand_1.png"));
	EXPECT_TRUE(std::filesystem::exists(_folder / "assets" / "textures" / "lands" / "Land1" / "Land1_Grass_1.png"));
	// the second start finds the export as it was
	EXPECT_FALSE(textures.Replace("Land1.lnd", materials).has_value());
	EXPECT_TRUE(textures.Refusals().empty());
}

TEST_F(ModLandTexturesTest, AChangedPictureIsDrawnAtItsOwnSizeWithItsMips)
{
	const auto materials = TwoMaterials();
	for (const uint32_t side : {256U, 512U, 1024U, 2048U})
	{
		auto textures = Make(4096);
		static_cast<void>(textures.Replace("Land1.lnd", materials));
		Change("Land1_Grass_1.png", side, side);
		const auto replaced = textures.Replace("Land1.lnd", materials);
		ASSERT_TRUE(replaced.has_value()) << side;
		EXPECT_EQ(replaced->side, side);
		ASSERT_EQ(replaced->high.size(), 1U);
		// its full chain: side, side / 2 ... 1
		EXPECT_EQ(replaced->high[0].size(), static_cast<size_t>(std::bit_width(side)));
		EXPECT_EQ(replaced->high[0][0].size(), static_cast<size_t>(side) * side * 4);
		EXPECT_EQ(replaced->highLayerOf, (std::vector<uint32_t> {0, 1}));
		// the block texture's own size for the material changed, nothing for the other
		EXPECT_TRUE(replaced->small[0].empty());
		EXPECT_EQ(replaced->small[1].size(), 256U * 256 * 4);
		EXPECT_EQ(replaced->replacedCount, 1U);
	}
}

TEST_F(ModLandTexturesTest, APictureLargerThanTheCapIsHalvedToIt)
{
	const auto materials = TwoMaterials();
	auto textures = Make(1024);
	static_cast<void>(textures.Replace("Land1.lnd", materials));
	Change("Land1_Grass_1.png", 2048, 2048);
	Change("Land1_Sand_1.png", 512, 512);
	const auto replaced = textures.Replace("Land1.lnd", materials);
	ASSERT_TRUE(replaced.has_value());
	// both at the largest's side: the smaller one scaled up
	EXPECT_EQ(replaced->side, 1024U);
	ASSERT_EQ(replaced->high.size(), 2U);
	EXPECT_EQ(replaced->high[0][0].size(), 1024U * 1024 * 4);
	EXPECT_EQ(replaced->high[1][0].size(), 1024U * 1024 * 4);
}

TEST_F(ModLandTexturesTest, APictureOfAnotherShapeIsLeftOutSayingWhy)
{
	const auto materials = TwoMaterials();
	auto textures = Make(4096);
	static_cast<void>(textures.Replace("Land1.lnd", materials));
	Change("Land1_Grass_1.png", 1024, 512);
	Change("Land1_Sand_1.png", 300, 300);
	EXPECT_FALSE(textures.Replace("Land1.lnd", materials).has_value());
	EXPECT_EQ(textures.Refusals(),
	          (std::vector<std::string> {"Land1_Sand_1.png: it is 300 x 300: its side is not a power of two (64 "
	                                     "to 4096)",
	                                     "Land1_Grass_1.png: it is 1024 x 512, not square"}));
}

// a file renamed with words before its name (serapeum_library.names) stays its texture's: renamed alone it replaces
// nothing and is not exported again; renamed and changed it replaces its texture
TEST_F(ModLandTexturesTest, ARenamedPictureKeepsItsTexture)
{
	const auto materials = TwoMaterials();
	auto textures = Make(4096);
	static_cast<void>(textures.Replace("Land1.lnd", materials));
	const auto lands = _folder / "assets" / "textures" / "lands" / "Land1";
	std::filesystem::rename(lands / "Land1_Grass_1.png", lands / "MeadowGrass_Land1_Grass_1.png");
	EXPECT_FALSE(textures.Replace("Land1.lnd", materials).has_value());
	EXPECT_FALSE(std::filesystem::exists(lands / "Land1_Grass_1.png"));
	std::ofstream(lands / "MeadowGrass_Land1_Grass_1.png", std::ios::binary) << "size 512 512";
	const auto replaced = textures.Replace("Land1.lnd", materials);
	ASSERT_TRUE(replaced.has_value());
	EXPECT_EQ(replaced->side, 512U);
	EXPECT_EQ(replaced->highLayerOf, (std::vector<uint32_t> {0, 1}));
}

// the first start's export of a land not yet made (the loading bar's step): its textures and catalog, the last land's
// replacements left as they were
TEST_F(ModLandTexturesTest, ALandIsExportedBeforeItIsMade)
{
	const auto materials = TwoMaterials();
	auto textures = Make(4096);
	EXPECT_FALSE(textures.Exported("Land1"));
	textures.Export("Land1", materials);
	EXPECT_TRUE(textures.Exported("Land1"));
	EXPECT_TRUE(std::filesystem::exists(_folder / "assets" / "textures" / "lands" / "Land1" / "Land1_Sand_1.png"));
	EXPECT_TRUE(textures.Refusals().empty());
	EXPECT_FALSE(textures.Exported("5Egyptiangodland"));
	textures.Export("5Egyptiangodland.lnd", materials);
	EXPECT_TRUE(textures.Exported("5Egyptiangodland"));
	EXPECT_TRUE(std::filesystem::exists(_folder / "assets" / "textures" / "lands" / "EgyptianGod" / "EgyptianGod_Grass_1.png"));
}
