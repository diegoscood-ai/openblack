/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

/// What two switched-on mods both change (docs/wiki/sdk/mods.md#the-mods-tab): the same file of the game's replaced, or
/// the same field of one of the original's rows edited in their data stages. The later mod in the load order wins.
/// Pure, tested without the game
namespace openblack::mod_conflicts
{

/// One thing a mod changes: a file it overrides (`Data/AllMeshes.g3d`, case kept as written) or a row's field it edits
/// (`animal base:Pig hunger`), given in the load order
struct Claim
{
	std::string mod;
	std::string thing;

	bool operator==(const Claim&) const = default;
};

/// A thing more than one mod changes: the mods in load order (each once), the last of them the one that wins
struct Conflict
{
	std::string thing;
	std::vector<std::string> mods;

	[[nodiscard]] const std::string& Winner() const { return mods.back(); }
	bool operator==(const Conflict&) const = default;
};

/// The conflicts among the claims, in the order their things were first claimed; a file's path is compared without
/// its letters' case (the game's file system's way); a mod claiming a thing twice is no conflict
[[nodiscard]] std::vector<Conflict> Find(std::span<const Claim> claims);

/// The conflicts a mod is in, in their order
[[nodiscard]] std::vector<Conflict> Of(std::span<const Conflict> conflicts, std::string_view mod);

} // namespace openblack::mod_conflicts
