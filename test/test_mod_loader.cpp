/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "ModLoader.h"
#include "TestTempFolder.h"
#include "generated/ModSdk/ModSdkVersion.h"

namespace
{
/// A mods folder of its own in the temporary directory, removed with the test
class ModLoaderTest: public ::testing::Test
{
protected:
	void SetUp() override
	{
		const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
		_folder = openblack::test::UniqueTempPath(std::string("openblack_mod_loader_") + test->name());
		std::filesystem::remove_all(_folder);
		std::filesystem::create_directories(_folder);
	}
	void TearDown() override { std::filesystem::remove_all(_folder); }

	void WriteVersion(std::string_view text) const
	{
		std::ofstream file(_folder / "version.txt", std::ios::binary);
		file << text;
	}

	/// A mod's folder with its mod.txt
	void WriteMod(std::string_view folder, std::string_view manifest) const
	{
		std::filesystem::create_directories(_folder / folder);
		std::ofstream file(_folder / folder / "mod.txt", std::ios::binary);
		file << manifest;
	}

	/// ListMods on the folder: each mod as "folder|name|version|author|enabled"
	int List(std::vector<std::string>& mods) const
	{
		const auto keep = [](const ModLoaderModInfo* mod, void* context) {
			static_cast<std::vector<std::string>*>(context)->emplace_back(std::string(mod->folder) + "|" + mod->name + "|" +
			                                                              mod->version + "|" + mod->author + "|" +
			                                                              std::to_string(mod->enabled));
		};
		return ModLoader_ListMods(_folder.string().c_str(), keep, &mods);
	}

	/// LoadMods on the folder, keeping every line it reports
	int Load()
	{
		const auto keep = [](const char* line, void* context) {
			static_cast<std::vector<std::string>*>(context)->emplace_back(line);
		};
		return ModLoader_LoadMods(_folder.string().c_str(), keep, &_lines);
	}

	std::filesystem::path _folder;
	std::vector<std::string> _lines;
};
} // namespace

TEST(ModLoader, VersionIsTheHeadersVersion)
{
	EXPECT_EQ(ModLoader_Version(), k_ModLoaderVersion);
}

TEST_F(ModLoaderTest, NoVersionFileReadsNoMods)
{
	EXPECT_EQ(Load(), static_cast<int>(ModLoaderResult::NoVersionFile));
	ASSERT_EQ(_lines.size(), 1u);
	EXPECT_EQ(_lines[0], "version.txt missing: no mods read");
}

TEST_F(ModLoaderTest, WrongVersionReadsNoMods)
{
	WriteVersion(std::to_string(k_ModLoaderVersion + 1));
	EXPECT_EQ(Load(), static_cast<int>(ModLoaderResult::VersionMismatch));
	ASSERT_EQ(_lines.size(), 1u);
	EXPECT_NE(_lines[0].find("no mods read"), std::string::npos);
}

TEST_F(ModLoaderTest, NotANumberReadsNoMods)
{
	WriteVersion("1 beta");
	EXPECT_EQ(Load(), static_cast<int>(ModLoaderResult::UnreadableVersion));
	ASSERT_EQ(_lines.size(), 1u);
	WriteVersion("");
	EXPECT_EQ(Load(), static_cast<int>(ModLoaderResult::UnreadableVersion));
	EXPECT_EQ(_lines.size(), 2u);
}

TEST_F(ModLoaderTest, RightVersionMatches)
{
	WriteVersion(" " + std::to_string(k_ModLoaderVersion) + "\r\n");
	EXPECT_EQ(Load(), static_cast<int>(ModLoaderResult::Matched));
	ASSERT_EQ(_lines.size(), 1u);
	EXPECT_EQ(_lines[0], "version.txt matches version " + std::to_string(k_ModLoaderVersion));
}

TEST(ModLoader, NoFolderOrNoLogIsSafe)
{
	EXPECT_EQ(ModLoader_LoadMods(nullptr, nullptr, nullptr), static_cast<int>(ModLoaderResult::NoVersionFile));
}

TEST_F(ModLoaderTest, TheModsAreTheFoldersWithAManifestByName)
{
	WriteVersion(std::to_string(k_ModLoaderVersion));
	WriteMod("zeta", "id: zeta\nname: Zeta\nversion: 2.0\nauthor: Z\n");
	WriteMod("alpha", "id: alpha\nname: Alpha\n");
	WriteMod("broken", "name: no id\n");
	std::filesystem::create_directories(_folder / "empty");
	std::vector<std::string> mods;
	// a folder with no manifest is no mod; one whose manifest does not read is listed by its folder's name, refused
	EXPECT_EQ(List(mods), 3);
	EXPECT_EQ(mods, (std::vector<std::string> {"alpha|Alpha|||0", "broken|broken|||0", "zeta|Zeta|2.0|Z|0"}));
}

TEST_F(ModLoaderTest, AnUnreadFolderListsNoMods)
{
	WriteMod("alpha", "id: alpha\nname: Alpha\n");
	std::vector<std::string> mods;
	EXPECT_EQ(List(mods), -1);
	WriteVersion(std::to_string(k_ModLoaderVersion + 1));
	EXPECT_EQ(List(mods), -1);
	EXPECT_TRUE(mods.empty());
	EXPECT_EQ(ModLoader_ListMods(nullptr, nullptr, nullptr), -1);
}

TEST_F(ModLoaderTest, ASwitchedModIsKeptInTheEnabledList)
{
	WriteVersion(std::to_string(k_ModLoaderVersion));
	WriteMod("alpha", "id: alpha\nname: Alpha\n");
	WriteMod("beta", "id: beta\nname: Beta\n");
	const auto folder = _folder.string();
	EXPECT_EQ(ModLoader_SetModEnabled(folder.c_str(), "beta", 1), static_cast<int>(ModLoaderSetResult::Kept));
	EXPECT_EQ(ModLoader_SetModEnabled(folder.c_str(), "alpha", 1), static_cast<int>(ModLoaderSetResult::Kept));
	std::vector<std::string> mods;
	EXPECT_EQ(List(mods), 2);
	EXPECT_EQ(mods, (std::vector<std::string> {"alpha|Alpha|||1", "beta|Beta|||1"}));
	EXPECT_EQ(ModLoader_SetModEnabled(folder.c_str(), "beta", 0), static_cast<int>(ModLoaderSetResult::Kept));
	std::ifstream file(_folder / "enabled.txt", std::ios::binary);
	const std::string text {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
	EXPECT_EQ(text, "alpha\n");
}

TEST_F(ModLoaderTest, OnlyAModOfAReadFolderCanBeSwitched)
{
	WriteMod("alpha", "id: alpha\nname: Alpha\n");
	const auto folder = _folder.string();
	const auto noSuchMod = static_cast<int>(ModLoaderSetResult::NoSuchMod);
	EXPECT_EQ(ModLoader_SetModEnabled(folder.c_str(), "alpha", 1), noSuchMod);
	WriteVersion(std::to_string(k_ModLoaderVersion));
	EXPECT_EQ(ModLoader_SetModEnabled(folder.c_str(), "missing", 1), noSuchMod);
	EXPECT_EQ(ModLoader_SetModEnabled(folder.c_str(), "../alpha", 1), noSuchMod);
	EXPECT_EQ(ModLoader_SetModEnabled(folder.c_str(), nullptr, 1), noSuchMod);
	EXPECT_FALSE(std::filesystem::exists(_folder / "enabled.txt"));
}

TEST(ModLoader, TheLibraryCarriesTheSdkVersionItWasBuiltWith)
{
	// the hash of the SDK-facing headers, generated at build time into the game and the library alike
	const std::string_view version = ModLoader_SdkVersion();
	EXPECT_EQ(version, std::string_view(k_ModSdkVersion));
	EXPECT_EQ(version.size(), 64u);
}

TEST_F(ModLoaderTest, TheEnabledModsFoldersAreGivenInTheListsOrder)
{
	WriteMod("beta", "id: beta\nname: Beta\n");
	WriteMod("alpha", "id: alpha\nname: Alpha\n");
	WriteMod("gamma", "id: gamma\nname: Gamma\n");
	const auto folder = _folder.string();
	const auto keep = [](const char* name, void* context) {
		static_cast<std::vector<std::string>*>(context)->emplace_back(name);
	};
	std::vector<std::string> folders;
	// an unread mods folder gives none
	EXPECT_EQ(ModLoader_EnabledModFolders(folder.c_str(), keep, &folders), -1);
	WriteVersion(std::to_string(k_ModLoaderVersion));
	EXPECT_EQ(ModLoader_EnabledModFolders(folder.c_str(), keep, &folders), 0);
	ModLoader_SetModEnabled(folder.c_str(), "gamma", 1);
	ModLoader_SetModEnabled(folder.c_str(), "alpha", 1);
	// a folder listed but gone is skipped
	{
		std::ofstream file(_folder / "enabled.txt", std::ios::binary | std::ios::app);
		file << "gone\n";
	}
	EXPECT_EQ(ModLoader_EnabledModFolders(folder.c_str(), keep, &folders), 2);
	EXPECT_EQ(folders, (std::vector<std::string> {"alpha/replace", "gamma/replace"}));
	EXPECT_EQ(ModLoader_EnabledModFolders(folder.c_str(), nullptr, nullptr), 2);
}

TEST_F(ModLoaderTest, AModIsItsIdsFolderAndReplacesFilesFromItsReplaceFolder)
{
	WriteVersion(std::to_string(k_ModLoaderVersion));
	WriteMod("modern", "id: modern\nname: Modern\n");
	WriteMod("misnamed", "id: other\nname: Misnamed\n");
	WriteMod("pack", "id: pack\nname: Pack\n");
	std::filesystem::create_directories(_folder / "modern" / "stray");
	const auto keepMod = [](const ModLoaderModInfo* mod, void* context) {
		static_cast<std::vector<std::string>*>(context)->emplace_back(std::string(mod->folder) + "|" + mod->id + "|" +
		                                                              mod->problems + "|" + mod->refused);
	};
	const auto folder = _folder.string();
	std::vector<std::string> mods;
	// a mod whose id is not its folder's name is listed by its folder's name, refused
	EXPECT_EQ(ModLoader_ListMods(folder.c_str(), keepMod, &mods), 3);
	EXPECT_EQ(mods, (std::vector<std::string> {
	                    "misnamed|misnamed||its manifest does not read: its id other is not its folder's name, misnamed",
	                    "modern|modern|unknown stray, ignored\n|", "pack|pack||"}));
	ModLoader_SetModEnabled(folder.c_str(), "modern", 1);
	ModLoader_SetModEnabled(folder.c_str(), "pack", 1);
	const auto keepRoot = [](const char* name, void* context) {
		static_cast<std::vector<std::string>*>(context)->emplace_back(name);
	};
	std::vector<std::string> roots;
	EXPECT_EQ(ModLoader_EnabledModFolders(folder.c_str(), keepRoot, &roots), 2);
	EXPECT_EQ(roots, (std::vector<std::string> {"modern/replace", "pack/replace"}));
}

TEST_F(ModLoaderTest, AModsPreviewIsItsPreviewPngDecoded)
{
	WriteVersion(std::to_string(k_ModLoaderVersion));
	WriteMod("shown", "id: shown\nname: Shown\n");
	// a PNG of one pixel, red at half alpha
	constexpr std::array<uint8_t, 70> k_Png = {
	    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00,
	    0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x15, 0xc4, 0x89, 0x00, 0x00, 0x00,
	    0x0d, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xfc, 0xcf, 0xc0, 0x50, 0x0f, 0x00, 0x04, 0x85, 0x01, 0x80,
	    0x84, 0xa9, 0x8c, 0x21, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};
	{
		std::ofstream png(_folder / "shown" / "preview.png", std::ios::binary);
		png.write(reinterpret_cast<const char*>(k_Png.data()), static_cast<std::streamsize>(k_Png.size()));
	}
	struct Kept
	{
		uint32_t width {0};
		uint32_t height {0};
		std::vector<uint8_t> rgba;
	} kept;
	const auto keep = [](uint32_t width, uint32_t height, const uint8_t* rgba, void* context) {
		auto& picture = *static_cast<Kept*>(context);
		picture.width = width;
		picture.height = height;
		picture.rgba.assign(rgba, rgba + (static_cast<size_t>(width) * height * 4));
	};
	const auto folder = _folder.string();
	EXPECT_EQ(ModLoader_ModPreview(folder.c_str(), "shown", keep, &kept), 0);
	EXPECT_EQ(kept.width, 1u);
	EXPECT_EQ(kept.height, 1u);
	EXPECT_EQ(kept.rgba, (std::vector<uint8_t> {255, 0, 0, 127}));
	EXPECT_EQ(ModLoader_ModPreview(folder.c_str(), "missing", keep, &kept), 1);
	// its size is said, the preview being shown scaled
	std::vector<std::string> problems;
	const auto keepMod = [](const ModLoaderModInfo* mod, void* context) {
		static_cast<std::vector<std::string>*>(context)->emplace_back(mod->problems);
	};
	EXPECT_EQ(ModLoader_ListMods(folder.c_str(), keepMod, &problems), 1);
	EXPECT_EQ(problems, (std::vector<std::string> {"preview.png is 1 x 1, not 256 x 256: shown scaled\n"}));
}

TEST_F(ModLoaderTest, ModTxtIsTheManifest)
{
	WriteVersion(std::to_string(k_ModLoaderVersion));
	WriteMod("both", "id: both\nname: From mod.txt\ndescription: Said\n  at length.\nwebsite: https://example.org\n"
	                 "license: MIT\nrequires: grass >= 1.0, render_plus\n");
	// a folder with no mod.txt is no mod, whatever else it holds
	std::filesystem::create_directories(_folder / "older");
	std::ofstream(_folder / "older" / "data.lua", std::ios::binary) << "print('never')\n";
	WriteMod("broken", "id: broken\nname: Broken\napi: one\n");
	const auto keepMod = [](const ModLoaderModInfo* mod, void* context) {
		static_cast<std::vector<std::string>*>(context)->emplace_back(std::string(mod->id) + "|" + mod->name + "|" +
		                                                              mod->description + "|" + mod->website + "|" +
		                                                              mod->license + "|" + mod->required + "|" + mod->problems);
	};
	std::vector<std::string> mods;
	// a mod.txt of the wrong form is read: the mod is listed refused
	EXPECT_EQ(ModLoader_ListMods(_folder.string().c_str(), keepMod, &mods), 2);
	EXPECT_EQ(mods, (std::vector<std::string> {
	                    "both|From mod.txt|Said at length.|https://example.org|MIT|grass >= 1.0\nrender_plus\n|",
	                    "broken|broken|||||"}));
}

TEST_F(ModLoaderTest, AModsTextsComeInTheGamesLanguageElseInEnglish)
{
	WriteVersion(std::to_string(k_ModLoaderVersion));
	WriteMod("said", "id: said\nname: Said\n");
	std::filesystem::create_directories(_folder / "said" / "text");
	std::ofstream(_folder / "said" / "text" / "en.txt", std::ios::binary)
	    << "name = Said in English\ndescription = Only in English\n";
	std::ofstream(_folder / "said" / "text" / "es.txt", std::ios::binary) << "name = Dicho\nnot a line\n";
	std::ofstream(_folder / "said" / "text" / "notes.md", std::ios::binary) << "notes\n";
	const auto keepText = [](const char* key, const char* value, void* context) {
		static_cast<std::vector<std::string>*>(context)->emplace_back(std::string(key) + "=" + value);
	};
	const auto folder = _folder.string();
	std::vector<std::string> texts;
	EXPECT_EQ(ModLoader_ModTexts(folder.c_str(), "said", "es", keepText, &texts), 2);
	EXPECT_EQ(texts, (std::vector<std::string> {"description=Only in English", "name=Dicho"}));
	texts.clear();
	// a language it has no file for is English
	EXPECT_EQ(ModLoader_ModTexts(folder.c_str(), "said", "fr", keepText, &texts), 2);
	EXPECT_EQ(texts, (std::vector<std::string> {"description=Only in English", "name=Said in English"}));
	EXPECT_EQ(ModLoader_ModTexts(folder.c_str(), "said", "../en", keepText, &texts), -1);
	EXPECT_EQ(ModLoader_ModTexts(folder.c_str(), "..", "en", keepText, &texts), -1);
	// what is wrong in its text files is said on its row
	std::vector<std::string> problems;
	const auto keepMod = [](const ModLoaderModInfo* mod, void* context) {
		static_cast<std::vector<std::string>*>(context)->emplace_back(mod->problems);
	};
	EXPECT_EQ(ModLoader_ListMods(folder.c_str(), keepMod, &problems), 1);
	EXPECT_EQ(problems, (std::vector<std::string> {"text/es.txt: line 2 is not \"key = value\"\ntext/notes.md is not a "
	                                               "language's text file (text/<language>.txt), ignored\n"}));
}

// a mod whose mod.txt does not read is on the Mods page, refused with the line and what it must be, and never loads
TEST_F(ModLoaderTest, AModWhoseManifestDoesNotReadIsListedRefusedWithWhy)
{
	WriteVersion(std::to_string(k_ModLoaderVersion));
	WriteMod("typo", "id: typo\nname: Typo\napi: one\n");
	WriteMod("other", "id: someone_else\nname: Other\n");
	WriteMod("needs_typo", "id: needs_typo\nname: Needs\nrequires: typo\n");
	std::ofstream(_folder / "enabled.txt", std::ios::binary) << "needs_typo\ntypo\n";
	const auto keepMod = [](const ModLoaderModInfo* mod, void* context) {
		static_cast<std::vector<std::string>*>(context)->emplace_back(std::string(mod->id) + "|" +
		                                                              std::to_string(mod->enabled) + "|" + mod->refused);
	};
	const auto folder = _folder.string();
	std::vector<std::string> mods;
	EXPECT_EQ(ModLoader_ListMods(folder.c_str(), keepMod, &mods), 3);
	EXPECT_EQ(mods, (std::vector<std::string> {
	                    "needs_typo|1|it requires typo, which is refused",
	                    "other|0|its manifest does not read: its id someone_else is not its folder's name, other",
	                    "typo|1|its manifest does not read: mod.txt line 3: api must be a whole number from 1, not \"one\""}));
	std::vector<std::string> roots;
	EXPECT_EQ(ModLoader_EnabledModFolders(
	              folder.c_str(),
	              [](const char* name, void* context) { static_cast<std::vector<std::string>*>(context)->emplace_back(name); },
	              &roots),
	          0);
}

TEST(ModLoaderEncodeBc, APictureComesBackInBlocksOfEightBytesWithoutAlphaAndSixteenWithIt)
{
	const auto sizeOf = [](uint32_t width, uint32_t height, int alpha) -> std::optional<size_t> {
		const std::vector<uint8_t> rgba(static_cast<size_t>(width) * height * 4, 200);
		size_t got = 0;
		const auto keep = [](const uint8_t* /*bytes*/, size_t size, void* context) { *static_cast<size_t*>(context) = size; };
		if (ModLoader_EncodeBc(rgba.data(), width, height, alpha, keep, &got) != 0)
		{
			return std::nullopt;
		}
		return got;
	};
	EXPECT_EQ(sizeOf(4, 4, 0), 8);
	EXPECT_EQ(sizeOf(4, 4, 1), 16);
	// a side not a multiple of 4 rounds up to whole blocks
	EXPECT_EQ(sizeOf(8, 4, 0), 2 * 8);
	EXPECT_EQ(sizeOf(2, 1, 1), 16);
	EXPECT_EQ(sizeOf(256, 128, 1), 64 * 32 * 16);
	EXPECT_EQ(sizeOf(0, 4, 0), std::nullopt);
	EXPECT_EQ(ModLoader_EncodeBc(nullptr, 4, 4, 0, nullptr, nullptr), 1);
}

TEST(ModLoaderEncodeBc, AnOpaqueRedPictureIsBc1WithRedEndpoints)
{
	std::vector<uint8_t> rgba(4 * 4 * 4);
	for (size_t i = 0; i < rgba.size(); i += 4)
	{
		rgba[i] = 255;
		rgba[i + 3] = 255;
	}
	std::vector<uint8_t> chain;
	const auto keep = [](const uint8_t* bytes, size_t size, void* context) {
		static_cast<std::vector<uint8_t>*>(context)->assign(bytes, bytes + size);
	};
	ASSERT_EQ(ModLoader_EncodeBc(rgba.data(), 4, 4, 0, keep, &chain), 0);
	ASSERT_EQ(chain.size(), 8U);
	// the brighter of the two endpoints is red in 5:6:5, little-endian
	EXPECT_EQ(std::max(chain[0] | (chain[1] << 8), chain[2] | (chain[3] << 8)), 0xF800);
}
