/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../ModSdk/ModRefusal.h"

// The mods' load order (docs/wiki/sdk/mods.md#load-order), a pure function of the switched-on mods' manifests
namespace mod_loader
{

/// One of a `requires` entry's bounds: its comparison (`>=`, `>`, `<=`, `<` or `=`) and the version it compares with
struct VersionBound
{
	std::string comparison;
	std::string version;
};

/// A `requires` entry: a mod id, then any bounds its version must meet (`"grass >= 1.0 < 2"`)
struct Requirement
{
	std::string id;
	std::vector<VersionBound> bounds;
	/// the bounds as the entry wrote them, for the messages
	std::string range;
};

/// An entry read; nothing when it is not a mod id followed by bounds
[[nodiscard]] std::optional<Requirement> ParseRequirement(std::string_view entry);

/// Two versions compared part by part, the parts split at dots and each read as the whole number its digits start
/// with (a missing part is 0, `1.2` is `1.2.0`): below 0, 0 or above 0
[[nodiscard]] int CompareVersions(std::string_view a, std::string_view b);

/// Whether a version meets every bound of the requirement
[[nodiscard]] bool MeetsBounds(std::string_view version, const Requirement& requirement);

/// A switched-on mod as the load order takes it
struct LoadCandidate
{
	std::string id;
	std::string version;
	std::vector<std::string> required;
	std::vector<std::string> loadAfter;
	std::vector<std::string> loadBefore;
	/// why it is refused before any order is made (its mod.txt, its scripts' API level, its online role); none when it is
	/// not
	ModRefusal refused;
};

/// The mods that load, in their order, and the ones refused, each with why
struct LoadPlan
{
	std::vector<std::string> order;
	std::map<std::string, ModRefusal> refused;
};

/// The load order of the switched-on mods. A mod is refused when a `requires` entry is not an id with bounds, names a
/// mod not switched on, or one whose version is out of its bounds; when it is in a cycle of `requires`, `load_after`
/// and `load_before` (every mod in it); and when a mod it requires is refused. The others load after the mods they
/// require and their `load_after` ids, before their `load_before` ids (both only among the mods that load), the mods
/// the rules leave free by id in byte order
[[nodiscard]] LoadPlan PlanLoadOrder(const std::vector<LoadCandidate>& mods);

/// An installed mod as the switching on of libraries reads it: whether it is a library and its `requires` entries
struct InstalledMod
{
	bool library {false};
	std::vector<std::string> required;
};
/// The mods switched on, with every installed library a mod switched on requires (and those such a library requires)
/// switched on with it, as the Mods tab does when the mod is switched on; a requirement that is not an installed
/// library adds nothing (PlanLoadOrder then says why the mod does not load)
[[nodiscard]] std::set<std::string> WithRequiredLibraries(std::set<std::string> enabled,
                                                          const std::map<std::string, InstalledMod>& installed);

} // namespace mod_loader
