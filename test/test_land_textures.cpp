/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <filesystem>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "LandTextures.h"
#include "ModSdk/ModSdkScripts.h"
#include "Sha1.h"

using namespace openblack;
using namespace openblack::land_textures;

namespace
{
std::string Hex(std::string_view text)
{
	return sha1::HexOf(sha1::Of({reinterpret_cast<const uint8_t*>(text.data()), text.size()}));
}

// a material of one colour and type; its key differs with either colour. A material is 128 KiB: they are made on the
// heap, never on the test's stack
void Paint(lnd::LNDMaterial& material, uint16_t type, uint16_t red)
{
	material.type = type;
	for (auto& texel : material.texels)
	{
		texel = {.b = 1, .g = 2, .r = red, .a = 1};
	}
}

std::unique_ptr<lnd::LNDMaterial> Plain(uint16_t type, uint16_t red)
{
	auto material = std::make_unique<lnd::LNDMaterial>();
	Paint(*material, type, red);
	return material;
}

std::vector<lnd::LNDMaterial> Materials(std::initializer_list<std::pair<uint16_t, uint16_t>> painted)
{
	std::vector<lnd::LNDMaterial> materials(painted.size());
	size_t i = 0;
	for (const auto& [type, red] : painted)
	{
		Paint(materials[i++], type, red);
	}
	return materials;
}

// the test's figures: a type no land has
bool FakeFigure(const lnd::LNDMaterial& material)
{
	return material.type == 99;
}
} // namespace

TEST(LandTextures, Sha1GivesTheStandardsDigests)
{
	EXPECT_EQ(Hex(""), "da39a3ee5e6b4b0d3255bfef95601890afd80709");
	EXPECT_EQ(Hex("abc"), "a9993e364706816aba3e25717850c26c9cd0d89d");
	EXPECT_EQ(Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"), "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
	// 55, 56 and 64 bytes: the padding's edges
	EXPECT_EQ(Hex(std::string(55, 'a')), "c1c8bbdc22796e28c0e15163d20899b65621d65a");
	EXPECT_EQ(Hex(std::string(56, 'a')), "c2db330f6083854c99d4b5bfb6e8f29f201be699");
	EXPECT_EQ(Hex(std::string(64, 'a')), "0098ba824b5c16427bd7a1122a5a442a25ec644d");
}

TEST(LandTextures, AMaterialsKeyIsItsTexelsAndItsPixelsAreWidenedToEightBits)
{
	const auto a = Plain(18, 31);
	const auto same = Plain(7, 31);
	const auto other = Plain(18, 30);
	// the type is not the texture: the same texels, the same key
	EXPECT_EQ(KeyOf(*a), KeyOf(*same));
	EXPECT_NE(KeyOf(*a), KeyOf(*other));
	EXPECT_EQ(KeyOf(*a).size(), 40u);
	const auto rgba = RgbaOf(*a);
	ASSERT_EQ(rgba.size(), 256u * 256u * 4u);
	EXPECT_EQ((std::vector<uint8_t>(rgba.begin(), rgba.begin() + 4)), (std::vector<uint8_t> {255, 16, 8, 255}));
}

TEST(LandTextures, AnExportedPictureSavedAgainHasItsMaterialsKeyAndScalesUpByTheNearestTexel)
{
	const auto material = Plain(18, 13);
	const auto rgba = RgbaOf(*material);
	EXPECT_EQ(KeyOfRgba(rgba, 256, 256), std::optional<std::string>(KeyOf(*material)));
	// another size is no material's
	EXPECT_EQ(KeyOfRgba(std::vector<uint8_t>(4 * 4 * 4), 4, 4), std::nullopt);
	// and narrowed back to the file's 16 bits it is the material's texels again
	const auto texels = TexelsOfRgba(rgba, 256, 256);
	ASSERT_TRUE(texels.has_value());
	EXPECT_EQ(std::memcmp(texels->data(), material->texels.data(), sizeof(material->texels)), 0);
	// the widening is round(v x 255 / 31): 3 is 25 (bit replication gives 24), 31 is 255
	const auto three = Plain(18, 3);
	EXPECT_EQ(RgbaOf(*three)[0], 25);
	// a picture of two texels across, one high, made four across: each texel twice
	const std::vector<uint8_t> two = {1, 2, 3, 4, 5, 6, 7, 8};
	const auto four = NearestResize(two, 2, 1, 4);
	ASSERT_EQ(four.size(), 4u * 4u * 4u);
	EXPECT_EQ((std::vector<uint8_t>(four.begin(), four.begin() + 16)),
	          (std::vector<uint8_t> {1, 2, 3, 4, 1, 2, 3, 4, 5, 6, 7, 8, 5, 6, 7, 8}));
	// and a 256 one doubled keeps each texel in a two by two block
	const auto doubled = NearestResize(rgba, 256, 256, 512);
	EXPECT_EQ(doubled[0], rgba[0]);
	EXPECT_EQ(doubled[(512 * 4) + 4], rgba[0]);
}

TEST(LandTextures, EachLandHasAFolderOfReadableNamesNumberedByKind)
{
	EXPECT_EQ(KindOf(1), "Water");
	EXPECT_EQ(KindOf(5), "Earth");
	EXPECT_EQ(KindOf(8), "Sand");
	EXPECT_EQ(KindOf(15), "Rock");
	EXPECT_EQ(KindOf(18), "Grass");
	EXPECT_EQ(KindOf(27), "Snow");
	EXPECT_EQ(KindOf(0), "Ground");
	EXPECT_EQ(KindOf(31), "Ground");
	// a land of two waters (the second its first's texture again), a grass and a figure; a second land sharing the
	// grass, with its own water; and a third land of the first's stem
	const auto first = Materials({{1, 1}, {18, 2}, {1, 1}, {2, 3}, {99, 4}});
	const auto second = Materials({{18, 2}, {1, 5}});
	const std::vector<LandMaterials> lands = {
	    {.land = "Land 1", .materials = first}, {.land = "Land2", .materials = second}, {.land = "Land-1", .materials = {}}};
	const auto catalogs = Catalogs(lands, &FakeFigure);
	ASSERT_EQ(catalogs.size(), 3u);
	EXPECT_EQ(catalogs[0].folder, "Land1");
	EXPECT_EQ(catalogs[1].folder, "Land2");
	EXPECT_EQ(catalogs[2].folder, "Land1-2");
	const auto& rows = catalogs[0].rows;
	ASSERT_EQ(rows.size(), 5u);
	EXPECT_EQ(rows[0].name, "Land1_Water_1.png");
	EXPECT_EQ(rows[1].name, "Land1_Grass_1.png");
	EXPECT_EQ(rows[2].name, "Land1_Water_1.png");
	EXPECT_EQ(rows[3].name, "Land1_Water_2.png");
	EXPECT_EQ(rows[4].name, "Land1_Figure_1.png");
	EXPECT_TRUE(rows[4].figure);
	// the shared grass is in both folders, numbered in each
	EXPECT_EQ(catalogs[1].rows[0].name, "Land2_Grass_1.png");
	EXPECT_EQ(catalogs[1].rows[0].key, rows[1].key);
	EXPECT_EQ(catalogs[1].rows[1].name, "Land2_Water_1.png");
	EXPECT_EQ(CatalogText(catalogs[1]), "name\tsha1\tindex\tkind\n"
	                                    "Land2_Grass_1.png\t" +
	                                        rows[1].key +
	                                        "\t0\tGrass\n"
	                                        "Land2_Water_1.png\t" +
	                                        catalogs[1].rows[1].key + "\t1\tWater\n");
	// the catalog read back: names to keys
	const auto keys = KeysByName(CatalogText(catalogs[0]));
	EXPECT_EQ(keys.size(), 4u);
	EXPECT_EQ(keys.at("Land1_Figure_1.png"), rows[4].key);
}

// the game's lands by readable names, any other by its stem made safe; a file renamed with words before its name is
// still its texture's
TEST(LandTextures, ALandsTexturesAreNamedByItsReadableNameAndKeepTheirsUnderWords)
{
	EXPECT_EQ(ReadableLandName("Land1"), "Land1");
	EXPECT_EQ(ReadableLandName("5Egyptiangodland"), "EgyptianGod");
	EXPECT_EQ(ReadableLandName("5EGYPTIANGODLAND"), "EgyptianGod");
	EXPECT_EQ(ReadableLandName("LandT"), "Tutorial");
	EXPECT_EQ(ReadableLandName("MPM_2P_1"), "TwoPlayers");
	// a land that is not the game's (a mod's 64 by 64 one): its stem in CamelCase
	EXPECT_EQ(ReadableLandName("my big land_2"), "MyBigLand2");
	EXPECT_EQ(ReadableLandName("64x64-meadows"), "64x64Meadows");
	EXPECT_EQ(ReadableLandName(".."), "Land");
	EXPECT_TRUE(IsGameLand("land1"));
	EXPECT_FALSE(IsGameLand("my big land_2"));
	const std::vector<std::string> names = {"EgyptianGod_Sand_1.png", "EgyptianGod_Rock_2.png"};
	EXPECT_EQ(CatalogNameOf("EgyptianGod_Sand_1.png", names), "EgyptianGod_Sand_1.png");
	EXPECT_EQ(CatalogNameOf("DesertSand_EgyptianGod_Sand_1.png", names), "EgyptianGod_Sand_1.png");
	EXPECT_EQ(CatalogNameOf("desert_egyptiangod_rock_2.PNG", names), "EgyptianGod_Rock_2.png");
	EXPECT_EQ(CatalogNameOf("Desert_Sand_EgyptianGod_Sand_1.png", names), std::nullopt);
	EXPECT_EQ(CatalogNameOf("notes.txt", names), std::nullopt);
	EXPECT_EQ(CatalogNameOf("_EgyptianGod_Sand_1.png", names), std::nullopt);
}

TEST(LandTextures, AFoldersFilesReplaceTheTexturesTheirNamesOrKeysName)
{
	// a land's folder: its files by the catalog's names, other files left out
	const std::string shared(40, 'a');
	const std::map<std::string, std::string, std::less<>> firstCatalog = {{"Water_1.png", shared}};
	const std::vector<std::string> firstFiles = {"Water_1.png", "notes.txt"};
	EXPECT_EQ(ReplacementsOf(firstFiles, firstCatalog), (Replacements {{shared, "Water_1.png"}}));
	// the all lands' folder: a file named by a texture's key
	const std::vector<std::string> allFiles = {shared + ".png", "Grass_1.png"};
	EXPECT_EQ(ReplacementsOf(allFiles, {}), (Replacements {{shared, shared + ".png"}}));
	EXPECT_EQ(KeyOfFile("ABC.png", {}), std::nullopt);
	// a file named in another case is the catalog's (a disk that ignores case)
	const std::map<std::string, std::string, std::less<>> named = {{"Water_1.png", shared}};
	EXPECT_EQ(KeyOfFile("water_1.PNG", named), shared);
}

// A land's tiling repeats every material but a figure, which keeps its place; 1 is the game's own drawing (empty)
TEST(LandTextures, TheTilingRepeatsEveryMaterialButAFigure)
{
	const std::vector<land_textures::CatalogRow> rows = {{.name = "Grass_1.png", .index = 0},
	                                                     {.name = "Figure_1.png", .index = 1, .figure = true},
	                                                     {.name = "Rock_1.png", .index = 2}};
	EXPECT_TRUE(land_textures::TilingOf(rows, 1).empty());
	EXPECT_TRUE(land_textures::TilingOf(rows, 0).empty());
	EXPECT_EQ(land_textures::TilingOf(rows, 3), (std::vector<uint8_t> {3, 1, 3}));
	EXPECT_EQ(land_textures::TilingOf(rows, 9), (std::vector<uint8_t> {4, 1, 4}));
}

// a game land's file by its stem, in the folder the game's scripts load it from: the multiplayer lands' Multi_Player,
// the others (the god lands too) straight in Data/Landscape; none for a land not of the game's
TEST(LandTextures, AGameLandsFileIsWhereTheGameLoadsIt)
{
	using openblack::land_textures::LandFileOf;
	EXPECT_EQ(LandFileOf("Land1"), std::filesystem::path("Land1.lnd"));
	EXPECT_EQ(LandFileOf("land1"), std::filesystem::path("Land1.lnd"));
	EXPECT_EQ(LandFileOf("MPM_2P_1"), std::filesystem::path("Multi_Player") / "MPM_2P_1.lnd");
	EXPECT_EQ(LandFileOf("MPM_4P_1"), std::filesystem::path("Multi_Player") / "MPM_4P_1.lnd");
	EXPECT_EQ(LandFileOf("5Egyptiangodland"), std::filesystem::path("5Egyptiangodland.lnd"));
	EXPECT_FALSE(LandFileOf("MyLand").has_value());
}

// with the game's data: every one of the 21 lands' files is there, where LandFileOf says
TEST(LandTextures, realDataEveryGameLandsFileIsThere)
{
	const char* game = std::getenv("OPENBLACK_GAME_PATH");
	if (game == nullptr)
	{
		GTEST_SKIP() << "OPENBLACK_GAME_PATH not set";
	}
	const auto landscape = std::filesystem::path(game) / "Data" / "Landscape";
	size_t found = 0;
	for (const auto& land : k_ModSdkLands)
	{
		const auto file = openblack::land_textures::LandFileOf(land.file);
		ASSERT_TRUE(file.has_value()) << land.file;
		std::error_code missing;
		EXPECT_TRUE(std::filesystem::is_regular_file(landscape / *file, missing)) << (landscape / *file).generic_string();
		++found;
	}
	EXPECT_EQ(found, 21u);
}
