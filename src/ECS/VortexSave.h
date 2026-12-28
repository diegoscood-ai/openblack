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
#include <fstream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include <entt/entity/entity.hpp>

#include "3D/MapCoords.h"

/// The land change of the vortexes (docs/wiki/world/vortex.md#the-land-script-round-trip-of-vortextxt). An In writes what it
/// swallows to "vortex.txt" in the save folder as land-script lines (each class saves itself); the Out of the next land reads
/// them back one per even turn and runs each through the land-script interpreter, which creates the object.
namespace openblack::ecs::systems
{
class PlayerProfileSystemInterface;
}

namespace openblack::filesystem
{
class FileSystemInterface;
}

namespace openblack::gamesave
{
struct WorldRead;
}

namespace openblack::ecs::vortex_save
{
/// The reader (read mode): the file's lines and how many were read, and whether the file's last line ends in a new line.
/// A last line with none after it still runs, but it ends the file at once: what it makes is not handed over
struct Reader
{
	std::vector<std::string> lines;
	size_t next {0};
	uint32_t reads {0};
	bool lastLineEnded {true};
};

/// The writer (write mode) of a way out of a land: the file, emptied as it is opened, how many lines went in, and what
/// has been written already (each thing once, as the original's save marks do)
struct Writer
{
	std::ofstream file;
	/// Where the file is, to open it again after a save has copied it
	std::filesystem::path path;
	uint32_t lines {0};
	std::unordered_set<entt::entity> written;
};

/// The folder "vortex.txt" is kept in: the current player's saved games folder (`Profiles/<player>/Saved Games`), as
/// the original's save folder. None without the profiles' service or a kept profile, as in a run of the checks, which
/// keeps its run profile nowhere: there the Out's reader is empty and no In writes
[[nodiscard]] std::optional<std::filesystem::path> SaveFolderOf(const systems::PlayerProfileSystemInterface* profiles);

/// The save folder of the current game, set as each land starts (Game::LoadMap); none before the first land, when no
/// file is read: the Out's reader is empty, its first even turn makes nothing, then come its 30 villagers
void SetSaveFolder(std::optional<std::filesystem::path> folder);
[[nodiscard]] std::optional<std::filesystem::path> SaveFolder();
/// Whether an In may write the file, set with the folder: never in a run of the checks (EngineConfig::checkRun), which
/// read a game folder nothing may be written to, so such a run makes no attempt to write at all
void SetWritable(bool writable);
/// (debug) Whether a land's crossing file may be written: always when a person plays; in a run of the checks only with
/// the debug switch on (OPENBLACK_VORTEX_CROSSING_IN_CHECKS) and the run's own profile folder given (--profile-folder),
/// so the file goes into that folder and never into a game folder. Without the switch a check run writes nothing. The
/// player's creature kept for the next land as it leaves the game follows the same rule
[[nodiscard]] constexpr bool WritableInRun(bool checkRun, bool switchOn, bool ownProfileFolder)
{
	return !checkRun || (switchOn && ownProfileFolder);
}
[[nodiscard]] bool Writable();

/// Opens "vortex.txt" in the save folder for reading. Always a reader: without a folder or a file it is empty, its
/// first ReadNext fails and the Out deletes it, as in the original
[[nodiscard]] std::shared_ptr<Reader> OpenReader();
/// The reader of a crossing file's text: a line ends at each new line (a carriage return before it is dropped); text
/// after the last new line is a last line with none after it, and nothing after it is no line at all
[[nodiscard]] Reader ReaderFrom(std::string_view text);

/// Opens "vortex.txt" in the save folder for writing, emptied, as a way out of a land is made. None, with no attempt
/// to write, without a folder or when the file may not be written (Writable); none, with a warning, when it cannot
/// be opened
[[nodiscard]] std::shared_ptr<Writer> OpenWriter();
/// A loaded way out of a land's writer: "vortex.txt" opened as OpenWriter opens it but kept, what is written going
/// after what is there, as the game's load puts its crossing file's end back
[[nodiscard]] std::shared_ptr<Writer> OpenWriterToAppend();
/// A loaded way into a land's reader: the lines it had read when it was saved passed over, and counted, as the game's
/// load passes them over again
void SkipLines(Reader& reader, uint32_t count);
/// One land-script line, ending in its new line, appended to the file at once
void Write(Writer& writer, std::string_view line);
/// A save copies the crossing file beside the world file with the file closed, then opens it again to add on at its
/// end, as the original's save closes it, copies it and opens it again: an open file is not read for the copy
void CloseForCopy(Writer& writer);
void ReopenAfterCopy(Writer& writer);

/// Runs the next line as a land-script command at `at` (the Out's emission point): counts the read, offsets every
/// script position by `at`, no tribe override; returns the land script's last created object after the line (a line
/// that makes nothing hands over again what the line before made, as in the original), or nullopt at the end of the
/// file, which is also what a last line with no new line after it gives once it has run, and what a line the reader
/// answers an error for gives (it ends the file there).
[[nodiscard]] std::optional<entt::entity> ReadNext(Reader& reader, const map_coords::MapCoords& at);

/// A text a crossing file's save holds, as a string: its characters up to the zero that ends it
[[nodiscard]] std::string TextOfRecord(std::span<const uint8_t> text);
/// A path a crossing file's save names, as the file system takes it: its back slashes made separators; empty for none.
/// A name from the game's folder (`.\Profiles\...`, as the original writes them) is a path in the profiles folder
[[nodiscard]] std::filesystem::path PathOfText(std::string_view text, const std::optional<std::filesystem::path>& profiles);
/// The same with the current profiles folder (ProfilesFolderNow)
[[nodiscard]] std::filesystem::path PathOfText(std::string_view text);
/// A path as a crossing file's save names it, as the original names its files: from the game's folder, `.\Profiles\`
/// and the path within the profiles folder, with back slashes; a path outside the profiles folder (or with none) as it
/// is, with back slashes. So a save names no folder of the computer it was made on
[[nodiscard]] std::string TextOfPath(const std::filesystem::path& file, const std::optional<std::filesystem::path>& profiles);
/// The same with the current profiles folder (ProfilesFolderNow)
[[nodiscard]] std::string TextOfPath(const std::filesystem::path& file);
/// The profiles folder of the profiles' service, none without one kept (a run of the checks)
[[nodiscard]] std::optional<std::filesystem::path> ProfilesFolderNow();
/// A saved game's crossing files put back from their copies beside its world file, as each crossing file's save does
/// as the game's load reads it: each save's copy (its second name) copied over its crossing file (its first name),
/// through the file system; a save naming no copy, or whose copy is not there, puts nothing back. How many were put
/// back
uint32_t PutBackCrossingFiles(const gamesave::WorldRead& world, filesystem::FileSystemInterface& files);
} // namespace openblack::ecs::vortex_save
