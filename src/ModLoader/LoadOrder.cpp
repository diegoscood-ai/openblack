/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LoadOrder.h"

#include <charconv>
#include <cstdint>

#include <algorithm>
#include <array>
#include <functional>
#include <set>

#include "ModManifest.h"

namespace mod_loader
{
namespace
{
constexpr std::string_view k_Spaces = " \t,";

/// The next part of a version: the whole number its digits start with (0 without one), and the text after its dot
uint64_t TakePart(std::string_view& version)
{
	const auto dot = version.find('.');
	const auto part = version.substr(0, dot);
	version = dot == std::string_view::npos ? std::string_view {} : version.substr(dot + 1);
	uint64_t value = 0;
	const auto digits = part.substr(0, std::min(part.find_first_not_of("0123456789"), size_t {18}));
	std::from_chars(digits.data(), digits.data() + digits.size(), value);
	return value;
}

std::string Joined(const std::set<std::string>& ids)
{
	std::string text;
	for (const auto& id : ids)
	{
		text += text.empty() ? id : ", " + id;
	}
	return text;
}

/// The cycles among the mods a walk left (Tarjan's strongly connected groups over `next`): each group of more than
/// one mod, or of one that must follow itself (`after`)
std::vector<std::set<std::string>> CyclesAmong(const std::set<std::string>& left,
                                               std::map<std::string, std::vector<std::string>>& next,
                                               std::map<std::string, std::set<std::string>>& after)
{
	std::map<std::string, int> index;
	std::map<std::string, int> low;
	std::vector<std::string> stack;
	std::set<std::string> onStack;
	int counter = 0;
	std::vector<std::set<std::string>> cycles;
	const std::function<void(const std::string&)> visit = [&](const std::string& id) {
		index[id] = low[id] = counter++;
		stack.push_back(id);
		onStack.insert(id);
		for (const auto& other : next[id])
		{
			if (!left.contains(other))
			{
				continue;
			}
			if (!index.contains(other))
			{
				visit(other);
				low[id] = std::min(low[id], low[other]);
			}
			else if (onStack.contains(other))
			{
				low[id] = std::min(low[id], index[other]);
			}
		}
		if (low[id] != index[id])
		{
			return;
		}
		std::set<std::string> group;
		while (true)
		{
			const auto member = stack.back();
			stack.pop_back();
			onStack.erase(member);
			group.insert(member);
			if (member == id)
			{
				break;
			}
		}
		if (group.size() > 1 || after[id].contains(id))
		{
			cycles.push_back(std::move(group));
		}
	};
	for (const auto& id : left)
	{
		if (!index.contains(id))
		{
			visit(id);
		}
	}
	return cycles;
}
} // namespace

std::optional<Requirement> ParseRequirement(std::string_view entry)
{
	const auto first = entry.find_first_not_of(k_Spaces);
	entry = first == std::string_view::npos ? std::string_view {} : entry.substr(first);
	const auto end = entry.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_");
	Requirement requirement {.id = std::string(entry.substr(0, end))};
	if (!IsModId(requirement.id))
	{
		return std::nullopt;
	}
	std::string_view rest = end == std::string_view::npos ? std::string_view {} : entry.substr(end);
	if (const auto from = rest.find_first_not_of(k_Spaces); from != std::string_view::npos)
	{
		requirement.range = std::string(rest.substr(from, rest.find_last_not_of(k_Spaces) - from + 1));
	}
	constexpr std::array<std::string_view, 6> k_Comparisons = {">=", "<=", "==", ">", "<", "="};
	while (true)
	{
		const auto from = rest.find_first_not_of(k_Spaces);
		if (from == std::string_view::npos)
		{
			return requirement;
		}
		rest = rest.substr(from);
		const auto comparison =
		    std::ranges::find_if(k_Comparisons, [rest](std::string_view text) { return rest.starts_with(text); });
		if (comparison == k_Comparisons.end())
		{
			return std::nullopt;
		}
		rest = rest.substr(comparison->size());
		rest = rest.substr(std::min(rest.find_first_not_of(" \t"), rest.size()));
		const auto length = std::min(rest.find_first_of(" \t,<>="), rest.size());
		const auto version = rest.substr(0, length);
		if (version.empty() || version.front() < '0' || version.front() > '9')
		{
			return std::nullopt;
		}
		requirement.bounds.push_back(
		    {.comparison = *comparison == "==" ? std::string("=") : std::string(*comparison), .version = std::string(version)});
		rest = rest.substr(length);
	}
}

int CompareVersions(std::string_view a, std::string_view b)
{
	while (!a.empty() || !b.empty())
	{
		const auto left = TakePart(a);
		const auto right = TakePart(b);
		if (left != right)
		{
			return left < right ? -1 : 1;
		}
	}
	return 0;
}

bool MeetsBounds(std::string_view version, const Requirement& requirement)
{
	return std::ranges::all_of(requirement.bounds, [version](const VersionBound& bound) {
		const int order = CompareVersions(version, bound.version);
		return bound.comparison == ">="   ? order >= 0
		       : bound.comparison == ">"  ? order > 0
		       : bound.comparison == "<=" ? order <= 0
		       : bound.comparison == "<"  ? order < 0
		                                  : order == 0;
	});
}

std::set<std::string> WithRequiredLibraries(std::set<std::string> enabled, const std::map<std::string, InstalledMod>& installed)
{
	std::vector<std::string> pending(enabled.begin(), enabled.end());
	while (!pending.empty())
	{
		const auto id = std::move(pending.back());
		pending.pop_back();
		const auto mod = installed.find(id);
		if (mod == installed.end())
		{
			continue;
		}
		for (const auto& entry : mod->second.required)
		{
			const auto requirement = ParseRequirement(entry);
			if (!requirement.has_value())
			{
				continue;
			}
			const auto library = installed.find(requirement->id);
			if (library != installed.end() && library->second.library && enabled.insert(requirement->id).second)
			{
				pending.push_back(requirement->id);
			}
		}
	}
	return enabled;
}

LoadPlan PlanLoadOrder(const std::vector<LoadCandidate>& mods)
{
	LoadPlan plan;
	// by id, so that every walk below goes in byte order
	std::map<std::string, const LoadCandidate*> byId;
	for (const auto& mod : mods)
	{
		byId.emplace(mod.id, &mod);
	}
	std::map<std::string, std::vector<Requirement>> required;
	for (const auto& [id, mod] : byId)
	{
		if (!mod->refused.empty())
		{
			plan.refused[id] = mod->refused;
			continue;
		}
		auto& list = required[id];
		for (const auto& entry : mod->required)
		{
			auto requirement = ParseRequirement(entry);
			std::string why;
			if (!requirement.has_value())
			{
				why = "its requires entry \"" + entry + "\" is not a mod id with an optional range (such as \"grass >= 1.0\")";
			}
			else if (const auto found = byId.find(requirement->id); found == byId.end())
			{
				why = "it requires " + requirement->id + ", which is not switched on";
			}
			else if (!MeetsBounds(found->second->version, *requirement))
			{
				why = "it requires " + requirement->id + " " + requirement->range + ", and " + requirement->id + " is " +
				      (found->second->version.empty() ? std::string("of no version") : found->second->version);
			}
			if (!why.empty())
			{
				plan.refused[id] = why;
				break;
			}
			list.push_back(std::move(*requirement));
		}
	}
	const auto alive = [&plan, &byId](const std::string& id) { return byId.contains(id) && !plan.refused.contains(id); };
	while (true)
	{
		// a mod requiring a refused mod is refused, until none is left to refuse
		for (bool changed = true; changed;)
		{
			changed = false;
			for (const auto& [id, list] : required)
			{
				if (!alive(id))
				{
					continue;
				}
				const auto gone =
				    std::ranges::find_if(list, [&alive](const Requirement& requirement) { return !alive(requirement.id); });
				if (gone != list.end())
				{
					plan.refused[id] = "it requires " + gone->id + ", which is refused";
					changed = true;
				}
			}
		}
		// each mod after those it must follow, the free ones by id
		std::map<std::string, std::set<std::string>> after;
		for (const auto& [id, mod] : byId)
		{
			if (!alive(id))
			{
				continue;
			}
			auto& before = after[id];
			for (const auto& requirement : required[id])
			{
				before.insert(requirement.id);
			}
			for (const auto& other : mod->loadAfter)
			{
				if (alive(other))
				{
					before.insert(other);
				}
			}
			for (const auto& other : mod->loadBefore)
			{
				if (alive(other))
				{
					after[other].insert(id);
				}
			}
		}
		std::map<std::string, size_t> waiting;
		std::map<std::string, std::vector<std::string>> next;
		for (const auto& [id, before] : after)
		{
			waiting[id] += before.size();
			for (const auto& other : before)
			{
				next[other].push_back(id);
			}
		}
		std::set<std::string> ready;
		for (const auto& [id, count] : waiting)
		{
			if (count == 0)
			{
				ready.insert(id);
			}
		}
		std::vector<std::string> order;
		while (!ready.empty())
		{
			const auto id = *ready.begin();
			ready.erase(ready.begin());
			order.push_back(id);
			for (const auto& other : next[id])
			{
				if (--waiting[other] == 0)
				{
					ready.insert(other);
				}
			}
		}
		if (order.size() == after.size())
		{
			plan.order = std::move(order);
			return plan;
		}
		// what is left holds a cycle: every mod of each cycle among them is refused (its strongly connected group, of
		// more than one mod or of one that must follow itself), and the walk is made again
		std::set<std::string> left;
		for (const auto& [id, count] : waiting)
		{
			if (count > 0)
			{
				left.insert(id);
			}
		}
		const auto cycles = CyclesAmong(left, next, after);
		if (cycles.empty())
		{
			// cannot happen: what a walk leaves always holds a cycle
			plan.order = std::move(order);
			return plan;
		}
		for (const auto& group : cycles)
		{
			for (const auto& id : group)
			{
				plan.refused[id] = "it is in a cycle of requires and load order: " + Joined(group);
			}
		}
	}
}

} // namespace mod_loader
