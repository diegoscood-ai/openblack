/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ECS/Systems/SaveGameSystemInterface.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp"
#endif

namespace openblack::filesystem
{
class FileSystemInterface;
}

namespace openblack::ecs::systems
{

/// The saved games in the current profile's folder, read and written through the file system service. The profile's
/// folder is asked for each time, so a profile chosen later is the one used; without one nothing is read or written
class SaveGameSystem final: public SaveGameSystemInterface
{
public:
	/// The ending a file being written has until every file of the save is written
	static constexpr std::string_view k_TemporaryEnding = ".tmp";
	/// The loads of a world file that did not end, after which it is not loaded again
	static constexpr uint32_t k_MostLoadAttempts = 2;
	/// What the counter of a world file too short to hold one stands for
	static constexpr uint32_t k_UnreadLoadAttempts = 1000;

	/// The player's folder of the current profile, from the game's folder, or none when no profile is kept
	using PlayerFolder = std::function<std::optional<std::filesystem::path>()>;

	/// Saves through the file system (which outlives this system; none reads and writes nothing)
	SaveGameSystem(filesystem::FileSystemInterface* fileSystem, PlayerFolder playerFolder);

	[[nodiscard]] std::optional<std::filesystem::path> SlotFolder(uint32_t slot, uint32_t land) const override;
	[[nodiscard]] std::optional<std::filesystem::path> WorldFile(uint32_t slot, uint32_t land) const override;
	[[nodiscard]] std::optional<std::filesystem::path> CrossingCopy(uint32_t slot, uint32_t land) const override;
	[[nodiscard]] SlotSummary Summary(uint32_t slot, uint32_t land) const override;
	[[nodiscard]] bool IsAutoSaveValid() const override;
	SaveWrite WriteFiles(std::span<const SaveFile> files) override;
	SaveWrite Save(uint32_t slot, uint32_t land, const SaveContents& contents) override;
	bool BeginLoad(const std::filesystem::path& worldFile) override;
	void EndLoad(const std::filesystem::path& worldFile) override;
	void PutChallengePicture(uint32_t place, std::span<const uint8_t> picture) override;
	[[nodiscard]] gamesave::ChallengePictureCells ChallengePictureCells(uint32_t place) override;
	std::vector<std::string> CopyChallengePicturesFrom(const std::filesystem::path& slotFolder) override;
	void KeepLoadedWorld(std::shared_ptr<const gamesave::WorldRead> world, saved_world_write::LoadedObjects objects) override;
	void ForgetLoadedWorld() override;
	[[nodiscard]] const gamesave::WorldRead* LoadedWorld() const override { return _loadedWorld.get(); }
	[[nodiscard]] const saved_world_write::LoadedObjects& LoadedWorldObjects() const override { return _loadedObjects; }
	[[nodiscard]] uint32_t LastAutoSaveTurn() const override { return _lastAutoSaveTurn; }
	void SetLastAutoSaveTurn(uint32_t turn) override { _lastAutoSaveTurn = turn; }
	[[nodiscard]] uint32_t LastQuickSaveTurn() const override { return _lastQuickSaveTurn; }
	void SetLastQuickSaveTurn(uint32_t turn) override { _lastQuickSaveTurn = turn; }
	[[nodiscard]] const std::string& LastListedRefusal() const override { return _lastListedRefusal; }
	void SetLastListedRefusal(std::string reason) override { _lastListedRefusal = std::move(reason); }
	[[nodiscard]] uint32_t LastLoadTurn() const override { return _lastLoadTurn; }
	void SetLastLoadTurn(uint32_t turn) override { _lastLoadTurn = turn; }
	[[nodiscard]] bool Loading() const override { return _loading; }
	void SetLoading(bool loading) override { _loading = loading; }

	/// The temporary file a file of a save is written to first
	[[nodiscard]] static std::filesystem::path TemporaryPath(const std::filesystem::path& path);
	/// What a crossing file's copy beside the world file has after the world file's temporary file's name
	static constexpr std::string_view k_CrossingCopyEnding = "vor";
	/// The copy of a crossing file beside a world file: its temporary file's name with "vor" after it
	[[nodiscard]] static std::filesystem::path CrossingCopyOf(const std::filesystem::path& world);

	/// The profile's folder of the game in play, whose map pictures a save copies into the slot's folder
	static constexpr std::string_view k_CurrentFolder = "Current";
	/// The map pictures a save copies: eleven large pages, then three small ones
	static constexpr uint32_t k_LargeMapPictures = 11;
	static constexpr uint32_t k_SmallMapPictures = 3;
	/// Their names, in the order they are copied
	[[nodiscard]] static std::vector<std::string> MapPictureNames();

private:
	/// The folder of the game played now in the profile folder; none without a profile
	[[nodiscard]] std::optional<std::filesystem::path> CurrentGameFolder() const;
	/// The challenge picture files read once for the folder of the game played now (again when it changes)
	void ReadChallengePictures();
	gamesave::ChallengePictureStore _challengePictures;
	std::optional<std::filesystem::path> _challengeFolder;
	bool _challengePicturesRead {false};
	filesystem::FileSystemInterface* _fileSystem {nullptr};
	PlayerFolder _playerFolder;
	std::shared_ptr<const gamesave::WorldRead> _loadedWorld;
	saved_world_write::LoadedObjects _loadedObjects;
	uint32_t _lastAutoSaveTurn {0};
	uint32_t _lastQuickSaveTurn {0};
	uint32_t _lastLoadTurn {0};
	std::string _lastListedRefusal;
	bool _loading {false};

	/// The file whole, or none when it is not there or cannot be read
	[[nodiscard]] std::optional<std::vector<uint8_t>> Read(const std::filesystem::path& path) const;
	/// The counter at the start of a world file's bytes
	[[nodiscard]] static uint32_t LoadAttempts(std::span<const uint8_t> bytes);
	/// Writes the counter into the world file's first four bytes
	bool WriteLoadAttempts(const std::filesystem::path& worldFile, std::vector<uint8_t> bytes, uint32_t attempts);
	/// Save's steps in their order, into the folders given; what they throw is Save's to catch
	SaveWrite SaveInOrder(uint32_t slot, const std::filesystem::path& player, const std::filesystem::path& folder,
	                      const std::filesystem::path& minds, const SaveContents& contents);
};

} // namespace openblack::ecs::systems
