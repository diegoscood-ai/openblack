/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The game's folder: the command line's wins, with nothing else read; else the one kept from an earlier start when it
// holds the game; else the player's choice, asked again until it holds the game, then kept. The registry is never read.
// docs/wiki/project/progress/engine/file_system_and_packs.md

#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "GamePath.h"

using namespace openblack;
using std::filesystem::path;

namespace
{
/// A fake disk: the install files of each folder given, and nothing else
struct Disk
{
	std::set<path> files;

	void Install(const path& folder)
	{
		for (const auto file : game_path::k_InstallFiles)
		{
			files.insert(folder / game_path::FromUtf8(file));
		}
	}
	[[nodiscard]] game_path::Exists Exists() const
	{
		return [this](const path& file) { return files.contains(file); };
	}
};

/// The player's picks, one an ask, and what each ask was told; none past the last pick (a cancel)
struct Player
{
	std::vector<std::optional<path>> picks;
	std::vector<std::optional<std::string>> told;
	size_t next = 0;

	auto Ask()
	{
		return [this](const std::optional<std::string>& problem) -> std::optional<path> {
			told.push_back(problem);
			return next < picks.size() ? picks[next++] : std::nullopt;
		};
	}
};
} // namespace

TEST(GamePath, TheCommandLineWinsAndNothingIsReadAskedOrKept)
{
	int calls = 0;
	const game_path::Sources sources {
	    .saved = [&calls]() -> std::optional<path> {
		    ++calls;
		    return path("C:/kept");
	    },
	    .exists =
	        [&calls](const path&) {
		        ++calls;
		        return true;
	        },
	    .ask = [&calls](const std::optional<std::string>&) -> std::optional<path> {
		    ++calls;
		    return path("C:/asked");
	    },
	    .save = [&calls](const path&) { ++calls; },
	};
	EXPECT_EQ(game_path::Choose(path("D:/bw"), sources), path("D:/bw"));
	EXPECT_EQ(calls, 0);
}

TEST(GamePath, AKeptFolderHoldingTheGameIsTakenWithNoDialog)
{
	Disk disk;
	disk.Install("C:/Games/Black & White");
	Player player;
	int saves = 0;
	const game_path::Sources sources {
	    .saved = []() -> std::optional<path> { return path("C:/Games/Black & White"); },
	    .exists = disk.Exists(),
	    .ask = player.Ask(),
	    .save = [&saves](const path&) { ++saves; },
	};
	EXPECT_EQ(game_path::Choose(std::nullopt, sources), path("C:/Games/Black & White"));
	EXPECT_TRUE(player.told.empty());
	EXPECT_EQ(saves, 0);
}

TEST(GamePath, AKeptFolderThatNoLongerHoldsTheGameAsksForOne)
{
	Disk disk;
	disk.Install("D:/bw");
	Player player {.picks = {path("D:/bw")}};
	std::vector<path> saved;
	const game_path::Sources sources {
	    .saved = []() -> std::optional<path> { return path("C:/moved away"); },
	    .exists = disk.Exists(),
	    .ask = player.Ask(),
	    .save = [&saved](const path& folder) { saved.push_back(folder); },
	};
	EXPECT_EQ(game_path::Choose(std::nullopt, sources), path("D:/bw"));
	ASSERT_EQ(player.told.size(), 1U);
	EXPECT_EQ(player.told[0], std::nullopt);
	EXPECT_EQ(saved, std::vector<path> {path("D:/bw")});
}

TEST(GamePath, AFolderWithoutTheGameIsRefusedSayingWhatItLacksAndAskedAgain)
{
	Disk disk;
	disk.Install("D:/bw");
	disk.files.insert(path("D:/half") / "Data/AllMeshes.g3d");
	Player player {.picks = {path("D:/half"), path("D:/bw")}};
	std::vector<path> saved;
	const game_path::Sources sources {
	    .saved = []() -> std::optional<path> { return std::nullopt; },
	    .exists = disk.Exists(),
	    .ask = player.Ask(),
	    .save = [&saved](const path& folder) { saved.push_back(folder); },
	};
	EXPECT_EQ(game_path::Choose(std::nullopt, sources), path("D:/bw"));
	ASSERT_EQ(player.told.size(), 2U);
	EXPECT_EQ(player.told[0], std::nullopt);
	ASSERT_TRUE(player.told[1].has_value());
	EXPECT_NE(player.told[1]->find("D:/half"), std::string::npos);
	EXPECT_NE(player.told[1]->find("Data/AllAnims.anm or Scripts/Land1.txt"), std::string::npos);
	EXPECT_EQ(player.told[1]->find("AllMeshes"), std::string::npos);
	EXPECT_EQ(saved, std::vector<path> {path("D:/bw")});
}

TEST(GamePath, CancellingGivesNoFolderAndKeepsNothing)
{
	Disk disk;
	Player player {.picks = {path("D:/nothing here")}};
	int saves = 0;
	const game_path::Sources sources {
	    .saved = []() -> std::optional<path> { return std::nullopt; },
	    .exists = disk.Exists(),
	    .ask = player.Ask(),
	    .save = [&saves](const path&) { ++saves; },
	};
	EXPECT_EQ(game_path::Choose(std::nullopt, sources), std::nullopt);
	EXPECT_EQ(player.told.size(), 2U);
	EXPECT_EQ(saves, 0);
}

TEST(GamePath, EachInstallFileMissingIsNamed)
{
	for (const auto lacking : game_path::k_InstallFiles)
	{
		Disk disk;
		for (const auto file : game_path::k_InstallFiles)
		{
			if (file != lacking)
			{
				disk.files.insert(path("E:/bw") / game_path::FromUtf8(file));
			}
		}
		EXPECT_EQ(game_path::MissingFiles("E:/bw", disk.Exists()), std::vector<std::string_view> {lacking});
	}
	Disk whole;
	whole.Install("E:/bw");
	EXPECT_TRUE(game_path::MissingFiles("E:/bw", whole.Exists()).empty());
}

TEST(GamePath, TheKeptFolderGoesBackAsItWasWithAccentsAndTheFilesOtherLinesStay)
{
	// a folder whose last name ends in an o with an acute accent, written as UTF-8
	const auto folder = game_path::FromUtf8("C:/Juegos/Blanco y Negro/Creaci\xC3\xB3n");
	EXPECT_EQ(game_path::ToUtf8(folder), "C:/Juegos/Blanco y Negro/Creaci\xC3\xB3n");
	const auto text = game_path::WithSavedFolder("someone\telse\r\ngameFolder\tC:/old\n", folder);
	EXPECT_EQ(text, "someone\telse\ngameFolder\tC:/Juegos/Blanco y Negro/Creaci\xC3\xB3n\n");
	EXPECT_EQ(game_path::SavedFolder(text), folder);
	EXPECT_EQ(game_path::SavedFolder("someone\telse\n"), std::nullopt);
	EXPECT_EQ(game_path::SavedFolder(""), std::nullopt);
}
