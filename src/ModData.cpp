/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModData.h"

#include <cctype>

#include <algorithm>
#include <array>

#include "InfoConstants.h"

namespace openblack::mod_data
{
namespace
{
constexpr std::string_view k_BasePrefix = "base:";

constexpr std::array<std::string_view, 6> k_AnimalFields = {
    "hunger", "max_flock_size", "near_sight", "far_sight", "domain_radius", "flock_distance",
};
constexpr std::array<std::string_view, 6> k_AnimalTraits = {"fears_humans", "flee_distance", "herd",
                                                            "herd_size",    "size_from",     "size_to"};
/// The distance a fearful animal runs from a villager at, when its variant gives none
constexpr int64_t k_DefaultFleeDistance = 25;
/// The farthest a trait's distance or count goes
constexpr int64_t k_MostTraitValue = 1000;

/// Whether a trait takes the value: a true or false one 0 or 1, a distance from 1 metre, a herd's size from 1
[[nodiscard]] bool TraitTakes(std::string_view trait, int64_t value)
{
	if (trait == "fears_humans" || trait == "herd")
	{
		return value == 0 || value == 1;
	}
	if (trait == "size_from" || trait == "size_to")
	{
		return value >= k_LeastSize && value <= k_MostSize;
	}
	return value >= 1 && value <= k_MostTraitValue;
}

constexpr std::array<std::string_view, 4> k_AbodeFields = {"max_villagers", "start_food", "start_wood", "start_life"};
constexpr std::array<std::string_view, 3> k_TreeFields = {"max_size", "min_size", "grows_after_turns"};
constexpr std::array<std::string_view, 2> k_AnimalTextFields = {"mesh", "name"};

/// A mesh path a variant gives: `assets/` and a name, with no step up or out of its mod's folder
[[nodiscard]] bool IsMeshPath(std::string_view path)
{
	constexpr std::string_view k_Folder = "assets/";
	return path.starts_with(k_Folder) && path.size() > k_Folder.size() && path.find("..") == std::string_view::npos &&
	       path.find('\\') == std::string_view::npos && path.find(':') == std::string_view::npos;
}

/// A fraction given in thousandths
[[nodiscard]] float Thousandths(int64_t value)
{
	return static_cast<float>(value) / 1000.0f;
}

/// A whole-number field takes a value from 0 up
[[nodiscard]] std::optional<uint32_t> Whole(int64_t value)
{
	if (value < 0 || value > static_cast<int64_t>(UINT32_MAX))
	{
		return std::nullopt;
	}
	return static_cast<uint32_t>(value);
}

/// A row's name as a base id names it: spaces as `_`, compared without case
[[nodiscard]] bool NamedBy(const std::array<char, 0x30>& debugString, std::string_view name)
{
	const auto length = std::find(debugString.begin(), debugString.end(), '\0') - debugString.begin();
	if (static_cast<size_t>(length) != name.size() || name.empty())
	{
		return false;
	}
	for (size_t i = 0; i < name.size(); ++i)
	{
		const char own = debugString[i] == ' ' ? '_' : debugString[i];
		if (std::tolower(static_cast<unsigned char>(own)) != std::tolower(static_cast<unsigned char>(name[i])))
		{
			return false;
		}
	}
	return true;
}

template <typename Rows>
[[nodiscard]] std::optional<size_t> RowNamed(const Rows& rows, std::string_view name)
{
	for (size_t i = 0; i < rows.size(); ++i)
	{
		// an abode row has a name of its own as well; the one a base id reads is the object's
		if (NamedBy(static_cast<const GObjectInfo&>(rows[i]).debugString, name))
		{
			return i;
		}
	}
	return std::nullopt;
}

} // namespace

bool Write(GAnimalInfo& animal, std::string_view field, int64_t value)
{
	const auto whole = Whole(value);
	if (field == "flock_distance")
	{
		animal.flockDistance = Thousandths(value);
		return true;
	}
	if (!whole)
	{
		return false;
	}
	if (field == "hunger")
	{
		animal.hunger = *whole;
	}
	else if (field == "max_flock_size")
	{
		animal.maxFlockSize = *whole;
	}
	else if (field == "near_sight")
	{
		animal.nearSightDistance = *whole;
	}
	else if (field == "far_sight")
	{
		animal.farSightDistance = *whole;
	}
	else if (field == "domain_radius")
	{
		animal.domainRadius = *whole;
	}
	else
	{
		return false;
	}
	return true;
}

bool Write(GAbodeInfo& abode, std::string_view field, int64_t value)
{
	const auto whole = Whole(value);
	if (field == "start_life")
	{
		abode.startLife = Thousandths(value);
		return true;
	}
	if (!whole)
	{
		return false;
	}
	if (field == "max_villagers")
	{
		abode.maxVillagersInAbode = *whole;
	}
	else if (field == "start_food")
	{
		abode.startFood = *whole;
	}
	else if (field == "start_wood")
	{
		abode.startWood = *whole;
	}
	else
	{
		return false;
	}
	return true;
}

bool Write(GTreeInfo& tree, std::string_view field, int64_t value)
{
	const auto whole = Whole(value);
	if (field == "max_size")
	{
		tree.maxSize = Thousandths(value);
	}
	else if (field == "min_size")
	{
		tree.minSize = Thousandths(value);
	}
	else if (field == "grows_after_turns" && whole)
	{
		tree.growsAfterNumGameTurns = *whole;
	}
	else
	{
		return false;
	}
	return true;
}

namespace
{
/// Writes a field into a table's row, or into a copy of it (`scratch`) to check it; false for a field the table
/// hasn't or a value it can't take
[[nodiscard]] bool WriteRow(InfoConstants& info, std::string_view table, size_t row, std::string_view field, int64_t value,
                            bool scratch)
{
	if (table == "animal")
	{
		auto copy = info.animal[row];
		return Write(scratch ? copy : info.animal[row], field, value);
	}
	if (table == "abode")
	{
		auto copy = info.abode[row];
		return Write(scratch ? copy : info.abode[row], field, value);
	}
	if (table == "tree")
	{
		auto copy = info.tree[row];
		return Write(scratch ? copy : info.tree[row], field, value);
	}
	return false;
}
} // namespace

std::span<const std::string_view> FieldsOf(std::string_view table)
{
	if (table == "animal")
	{
		return k_AnimalFields;
	}
	if (table == "abode")
	{
		return k_AbodeFields;
	}
	if (table == "tree")
	{
		return k_TreeFields;
	}
	return {};
}

std::span<const std::string_view> TextFieldsOf(std::string_view table)
{
	// an animal's and a building's look
	if (table == "animal" || table == "abode")
	{
		return k_AnimalTextFields;
	}
	return {};
}

std::span<const std::string_view> TraitsOf(std::string_view table)
{
	if (table == "animal")
	{
		return k_AnimalTraits;
	}
	return {};
}

std::optional<int64_t> FieldOf(const Variant& variant, std::string_view field)
{
	const auto found = std::ranges::find_if(variant.fields, [field](const auto& given) { return given.first == field; });
	return found != variant.fields.end() ? std::optional(found->second) : std::nullopt;
}

uint32_t SizeOf(const Variant& variant, uint32_t thing, int32_t land)
{
	const auto from = FieldOf(variant, "size_from");
	const auto to = FieldOf(variant, "size_to");
	if (variant.table != "animal" || (!from.has_value() && !to.has_value()))
	{
		return 1000;
	}
	const int64_t first = from.has_value() ? *from : *to;
	const int64_t second = to.has_value() ? *to : *from;
	const auto least = std::min(first, second);
	const auto most = std::max(first, second);
	// splitmix64's finaliser over the thing's number and the land's
	uint64_t hash = (static_cast<uint64_t>(static_cast<uint32_t>(land)) << 32U) | thing;
	hash += 0x9E3779B97F4A7C15ULL;
	hash = (hash ^ (hash >> 30U)) * 0xBF58476D1CE4E5B9ULL;
	hash = (hash ^ (hash >> 27U)) * 0x94D049BB133111EBULL;
	hash ^= hash >> 31U;
	return static_cast<uint32_t>(least + static_cast<int64_t>(hash % static_cast<uint64_t>(most - least + 1)));
}

std::optional<float> FleeDistanceOf(const Variant& variant)
{
	if (variant.table != "animal" || FieldOf(variant, "fears_humans").value_or(0) == 0)
	{
		return std::nullopt;
	}
	return static_cast<float>(FieldOf(variant, "flee_distance").value_or(k_DefaultFleeDistance));
}

std::optional<size_t> RowOf(const InfoConstants& info, std::string_view table, std::string_view base)
{
	if (!base.starts_with(k_BasePrefix))
	{
		return std::nullopt;
	}
	const auto name = base.substr(k_BasePrefix.size());
	if (table == "animal")
	{
		return RowNamed(info.animal, name);
	}
	if (table == "abode")
	{
		return RowNamed(info.abode, name);
	}
	if (table == "tree")
	{
		return RowNamed(info.tree, name);
	}
	return std::nullopt;
}

Applied Apply(InfoConstants& info, std::span<const Entry> entries)
{
	Applied applied;
	const auto known = [](std::string_view table, std::string_view field) {
		const auto fields = FieldsOf(table);
		return std::ranges::find(fields, field) != fields.end();
	};
	const auto knownText = [](std::string_view table, std::string_view field) {
		const auto fields = TextFieldsOf(table);
		return std::ranges::find(fields, field) != fields.end();
	};
	for (const auto& entry : entries)
	{
		const bool variant = !entry.base.empty();
		const auto row = RowOf(info, entry.table, variant ? entry.base : entry.row);
		if (!row)
		{
			applied.errors.push_back(entry.mod + ": data." + entry.table + ": no row " + (variant ? entry.base : entry.row));
			continue;
		}
		if (variant)
		{
			auto found = std::ranges::find_if(
			    applied.variants, [&entry](const Variant& made) { return made.table == entry.table && made.id == entry.row; });
			if (entry.field.empty())
			{
				// a later mod's variant of the same id takes its place
				Variant made {.mod = entry.mod, .id = entry.row, .table = entry.table, .baseRow = *row, .fields = {}};
				if (found != applied.variants.end())
				{
					*found = std::move(made);
				}
				else
				{
					applied.variants.push_back(std::move(made));
				}
				continue;
			}
			if (found != applied.variants.end() && knownText(entry.table, entry.field))
			{
				if (!entry.text.has_value() || (entry.field == "mesh" && !IsMeshPath(*entry.text)))
				{
					applied.errors.push_back(
					    entry.mod + ": data." + entry.table + "[\"" + entry.row + "\"]." + entry.field +
					    (entry.field == "mesh" ? ": a mesh is a text, assets/<name>" : ": a name is a text"));
					continue;
				}
				if (entry.field == "mesh")
				{
					// a mesh is the variant's own mod's
					found->mesh = entry.mod + ":" + *entry.text;
				}
				else
				{
					found->name = *entry.text;
				}
				continue;
			}
			const auto traits = TraitsOf(entry.table);
			if (found != applied.variants.end() && std::ranges::find(traits, entry.field) != traits.end())
			{
				if (entry.text.has_value() || !TraitTakes(entry.field, entry.value))
				{
					applied.errors.push_back(entry.mod + ": data." + entry.table + "[\"" + entry.row + "\"]." + entry.field +
					                         ": not a value the trait takes");
					continue;
				}
				found->fields.emplace_back(entry.field, entry.value);
				continue;
			}
			if (found == applied.variants.end() || !known(entry.table, entry.field) || entry.text.has_value() ||
			    !WriteRow(info, entry.table, *row, entry.field, entry.value, true))
			{
				applied.errors.push_back(entry.mod + ": data." + entry.table + "[\"" + entry.row + "\"]: no field " +
				                         entry.field);
				continue;
			}
			found->fields.emplace_back(entry.field, entry.value);
			continue;
		}
		if (!known(entry.table, entry.field) || entry.text.has_value() ||
		    !WriteRow(info, entry.table, *row, entry.field, entry.value, false))
		{
			applied.errors.push_back(entry.mod + ": data." + entry.table + "[\"" + entry.row + "\"]." + entry.field +
			                         ": not a field it sets, or a value it can't take");
		}
	}
	return applied;
}

std::vector<Variant> KeepPlaces(std::vector<Variant> previous, std::vector<Variant> made)
{
	for (auto& kept : previous)
	{
		kept.current = false;
	}
	for (auto& variant : made)
	{
		const auto place = std::ranges::find_if(
		    previous, [&variant](const Variant& kept) { return kept.table == variant.table && kept.id == variant.id; });
		if (place != previous.end())
		{
			*place = std::move(variant);
		}
		else
		{
			previous.push_back(std::move(variant));
		}
	}
	return previous;
}

GAnimalInfo AnimalRow(const InfoConstants& info, const Variant& variant)
{
	auto row = info.animal.at(variant.baseRow);
	for (const auto& [field, value] : variant.fields)
	{
		static_cast<void>(Write(row, field, value));
	}
	// the traits that are the row's
	if (FieldOf(variant, "fears_humans").value_or(0) != 0)
	{
		row.isReacting.isFleeingFromObject = 1;
	}
	if (const auto size = FieldOf(variant, "herd_size"); size.has_value())
	{
		row.maxFlockSize = static_cast<uint32_t>(*size);
	}
	if (FieldOf(variant, "herd").value_or(1) == 0)
	{
		row.maxFlockSize = 1;
	}
	return row;
}

} // namespace openblack::mod_data
