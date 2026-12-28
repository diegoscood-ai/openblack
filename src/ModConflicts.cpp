/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModConflicts.h"

#include <algorithm>
#include <map>

using namespace openblack;

namespace
{
std::string Folded(std::string_view thing)
{
	std::string folded(thing);
	std::ranges::transform(folded, folded.begin(),
	                       [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
	std::ranges::replace(folded, '\\', '/');
	return folded;
}
} // namespace

std::vector<mod_conflicts::Conflict> mod_conflicts::Find(std::span<const Claim> claims)
{
	std::vector<Conflict> all;
	std::map<std::string, size_t, std::less<>> at;
	for (const auto& claim : claims)
	{
		const auto key = Folded(claim.thing);
		auto [found, added] = at.try_emplace(key, all.size());
		if (added)
		{
			all.push_back({.thing = claim.thing, .mods = {claim.mod}});
			continue;
		}
		auto& mods = all.at(found->second).mods;
		if (std::ranges::find(mods, claim.mod) == mods.end())
		{
			mods.push_back(claim.mod);
		}
	}
	std::vector<Conflict> conflicts;
	for (auto& conflict : all)
	{
		if (conflict.mods.size() > 1)
		{
			conflicts.push_back(std::move(conflict));
		}
	}
	return conflicts;
}

std::vector<mod_conflicts::Conflict> mod_conflicts::Of(std::span<const Conflict> conflicts, std::string_view mod)
{
	std::vector<Conflict> of;
	for (const auto& conflict : conflicts)
	{
		if (std::ranges::find(conflict.mods, mod) != conflict.mods.end())
		{
			of.push_back(conflict);
		}
	}
	return of;
}
