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

#include <span>
#include <string>
#include <string_view>
#include <vector>

/// The switched-on mods' set as one number (docs/wiki/sdk/mods.md#the-mod-sets-hash): every player of an online game
/// must run the same mods of the same versions and files, and the online check (to come) compares this hash. Pure and
/// deterministic: the same mods give the same hash on every machine, whatever order their folders are read in
namespace openblack::mod_set
{

/// A mod's file: its path below the mod's folder (`/` between parts) and its contents' hash (ContentHash)
struct File
{
	std::string path;
	uint64_t contents {0};
};

/// A switched-on mod as the hash takes it: its id, version, online role (0 required, 1 client, 2 offline, as the
/// manifest's), the ids of the mods it requires (RequiredIdOf of each entry) and files
struct Member
{
	std::string id;
	std::string version;
	int online {0};
	std::vector<File> files;
	std::vector<std::string> required;
};

/// The game's mod SDK as the hash takes it: its version (the hash of the SDK-facing headers) and the API level the
/// mods' scripts are run at. Two games of different SDKs never share a game with mods, even with the same mods
struct Sdk
{
	std::string version;
	int apiLevel {0};
};

/// A file's contents' hash: 64-bit FNV-1a of its bytes
[[nodiscard]] uint64_t ContentHash(std::span<const uint8_t> bytes);

/// A `requires` entry's mod id: its first word, up to a space or a comparison (`grass >= 1.0` is `grass`)
[[nodiscard]] std::string RequiredIdOf(std::string_view entry);

/// The set's hash, 64-bit FNV-1a over the SDK's version and API level, then the mods that every player must share
/// (online role required, and every mod such a mod requires, and those they require: a client mod a shared one reads
/// is shared with it; any other client mod is this machine's look, an offline one never in an online game), in their ids'
/// byte order, each its id, version and files in their paths' byte order (each path and its contents' hash). A fixed
/// value for none, whatever the SDK: games with no mod to share stay alike
[[nodiscard]] uint64_t Hash(std::span<const Member> members, const Sdk& sdk);

/// The hash as the report and the debug window write it: 16 lower-case hexadecimal digits
[[nodiscard]] std::string HexOf(uint64_t hash);

} // namespace openblack::mod_set
