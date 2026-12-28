/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "FileSystem/ModSearchRoots.h"

using namespace openblack::filesystem::mod_roots;

namespace
{
/// Folders that hold the files named, by their generic string
struct FakeFolders
{
	std::set<std::string> files;
	bool operator()(const std::filesystem::path& path) const { return files.contains(path.generic_string()); }
};
} // namespace

TEST(ModSearchRoots, AModsFileIsFoundBelowItsFolder)
{
	const std::vector<std::filesystem::path> roots {"Mods/hd"};
	const FakeFolders folders {{"Mods/hd/Data/AllMeshes.g3d"}};
	const auto found = FirstInRoots(roots, "Data/AllMeshes.g3d", folders);
	ASSERT_TRUE(found.has_value());
	EXPECT_EQ(found->generic_string(), "Mods/hd/Data/AllMeshes.g3d");
}

TEST(ModSearchRoots, AFileNoModHoldsFallsBackToTheGame)
{
	const std::vector<std::filesystem::path> roots {"Mods/hd"};
	const FakeFolders folders {{"Mods/hd/Data/AllMeshes.g3d"}};
	EXPECT_FALSE(FirstInRoots(roots, "Data/Textures/Sky.raw", folders).has_value());
}

TEST(ModSearchRoots, TheLastModInTheLoadOrderWins)
{
	const auto roots = LookupOrder({"Mods/alpha", "Mods/beta"});
	EXPECT_EQ(roots, (std::vector<std::filesystem::path> {"Mods/beta", "Mods/alpha"}));
	const FakeFolders folders {{"Mods/alpha/Data/a.txt", "Mods/beta/Data/a.txt", "Mods/alpha/Data/b.txt"}};
	EXPECT_EQ(FirstInRoots(roots, "Data/a.txt", folders)->generic_string(), "Mods/beta/Data/a.txt");
	EXPECT_EQ(FirstInRoots(roots, "Data/b.txt", folders)->generic_string(), "Mods/alpha/Data/b.txt");
	EXPECT_TRUE(LookupOrder({}).empty());
}

TEST(ModSearchRoots, NoRootsReplaceNothing)
{
	// without the mod loader, or with no mod switched on, the file system has no roots
	const FakeFolders folders {{"Mods/hd/Data/AllMeshes.g3d"}};
	EXPECT_FALSE(FirstInRoots({}, "Data/AllMeshes.g3d", folders).has_value());
}

TEST(ModSearchRoots, OnlyPathsOfTheGamesFolderAreReplaced)
{
	// an absolute folder on any system
	const auto base = std::filesystem::temp_directory_path();
	const auto game = base / "BW";
	EXPECT_EQ(GameRelative("Data/AllMeshes.g3d", game)->generic_string(), "Data/AllMeshes.g3d");
	EXPECT_EQ(GameRelative(game / "Data" / "AllMeshes.g3d", game)->generic_string(), "Data/AllMeshes.g3d");
	EXPECT_FALSE(GameRelative(base / "Elsewhere" / "x.txt", game).has_value());
	EXPECT_FALSE(GameRelative(base / "BW2" / "x.txt", game).has_value());
	EXPECT_FALSE(GameRelative({}, game).has_value());
	EXPECT_FALSE(GameRelative(game / "x.txt", {}).has_value());
}

// A folder listed with the mods on: each file name once, a mod's in place of the game's of the same name (the first
// root's, the later mod), the game's files first, then the mods' new ones; with no roots the game's own list
TEST(ModSearchRoots, AFoldersListTakesTheModsFilesOnce)
{
	const std::filesystem::path game = "BW/Scripts/Playgrounds";
	const std::vector<std::filesystem::path> gameFiles {game / "Land1.txt", game / "Norse.txt"};
	const std::filesystem::path later = "Mods/later/replace/Scripts/Playgrounds";
	const std::filesystem::path earlier = "Mods/earlier/replace/Scripts/Playgrounds";
	const std::vector<std::vector<std::filesystem::path>> roots {
	    {later / "Norse.txt", later / "Desert.txt"}, {earlier / "Norse.txt", earlier / "Desert.txt", earlier / "Isle.txt"}};
	const auto listed = ListedWithRoots(gameFiles, roots);
	const std::vector<std::filesystem::path> expected {game / "Land1.txt", later / "Norse.txt", later / "Desert.txt",
	                                                   earlier / "Isle.txt"};
	EXPECT_EQ(listed, expected);
	EXPECT_EQ(ListedWithRoots(gameFiles, {}), gameFiles);
}
