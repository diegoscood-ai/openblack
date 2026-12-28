/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace openblack
{
namespace v120
{
struct InfoConstants;
}
using InfoConstants = v120::InfoConstants;
struct GAbodeInfo;
struct GAnimalInfo;
struct GTreeInfo;
} // namespace openblack

/// The mods' data stage applied to the game's tables (docs/wiki/sdk/architecture.md#the-data-stage): each `base:` row's
/// edited fields written into the row of info.dat's table, and each variant kept with its base row and its fields, for
/// the game to make. The original's rows are named by their names in info.dat, spaces as `_`, case-insensitively
/// (`base:Pig`, `base:Oak_Tree`, `base:Celtic_Hut`). The fields are a fixed list per table; a fraction is in
/// thousandths. Pure rules, tested on tables made in the test
namespace openblack::mod_data
{

/// An entry of a mod's data stage, as the mod loader library gives it (ModLoader_EachData)
struct Entry
{
	std::string mod;
	std::string table;
	std::string row;
	std::string base;
	std::string field;
	int64_t value {0};
	/// a text value (a variant's mesh or name), instead of the number
	std::optional<std::string> text;
};

/// A variant a mod made: its id, its table, the row of its base, the fields it sets, and its look: its own mesh (by
/// its id in the mesh cache, `<modid>:assets/<name>`) and its name, when it gives them
struct Variant
{
	std::string mod;
	std::string id;
	std::string table;
	size_t baseRow {0};
	std::vector<std::pair<std::string, int64_t>> fields;
	std::string mesh;
	std::string name;
	/// False for a variant an earlier data stage made that the last one does not: kept in its place, so that the
	/// indices the things of variants hold stay the same, but no longer made or read
	bool current {true};
};

struct Applied
{
	std::vector<Variant> variants;
	/// What could not be applied, one message each naming the mod
	std::vector<std::string> errors;
};

/// The fields a mod may set in each table, in their order
[[nodiscard]] std::span<const std::string_view> FieldsOf(std::string_view table);
/// The text fields a variant of a table may give, in their order: an animal's or a building's variant's `mesh` (a path
/// of its mod's, `assets/<name>`) and `name`
[[nodiscard]] std::span<const std::string_view> TextFieldsOf(std::string_view table);

/// The traits a variant of a table may have (docs/wiki/sdk/game-data.md#traits-behaviour-without-code), in their order:
/// an animal variant's `fears_humans` (true or false: it runs from a villager, the original's flight from a frightening
/// thing), `flee_distance` (whole metres, 25 when not given: how near a villager starts it), `herd` (true or false:
/// false keeps it in a flock of its own), `herd_size` (the most in its flock, the row's), and `size_from` and `size_to`
/// (thousandths of its base's size, each 500 to 2000: each thing's own size between them, SizeOf)
[[nodiscard]] std::span<const std::string_view> TraitsOf(std::string_view table);

/// The most and the least a variant's size range may give, in thousandths of its base's size
inline constexpr int64_t k_LeastSize = 500;
inline constexpr int64_t k_MostSize = 2000;
/// A thing's own size, in thousandths of its base's, for a variant giving a size range (`size_from` to `size_to`; one
/// given alone is both): drawn between them by a hash of the thing's number and the land's, the same for every player
/// and every time, with no draw from the game's random streams. 1000 for a variant that gives no range
[[nodiscard]] uint32_t SizeOf(const Variant& variant, uint32_t thing, int32_t land);

/// A variant's field or trait by its name, as it gave it; nothing when it gave none
[[nodiscard]] std::optional<int64_t> FieldOf(const Variant& variant, std::string_view field);

/// The distance a variant's thing runs from a villager at, in metres, when it fears them; nothing when it does not
[[nodiscard]] std::optional<float> FleeDistanceOf(const Variant& variant);

/// The row of a table named by a base id; nothing for none
[[nodiscard]] std::optional<size_t> RowOf(const InfoConstants& info, std::string_view table, std::string_view base);

/// Writes a field into a row; false for a field the row's table hasn't or a value it can't take
[[nodiscard]] bool Write(GAnimalInfo& animal, std::string_view field, int64_t value);
[[nodiscard]] bool Write(GAbodeInfo& abode, std::string_view field, int64_t value);
[[nodiscard]] bool Write(GTreeInfo& tree, std::string_view field, int64_t value);

/// The entries applied in their order: the edits written into the tables, the later mod's edit of a field winning;
/// the variants kept, their fields checked against the same list and values
[[nodiscard]] Applied Apply(InfoConstants& info, std::span<const Entry> entries);

/// The variants a data stage made, in the places an earlier one gave them: a variant of an id already there takes its
/// place, one no longer made stays in it (not current), and a new one comes after them all
[[nodiscard]] std::vector<Variant> KeepPlaces(std::vector<Variant> previous, std::vector<Variant> made);

/// An animal variant's row: its base row as the tables hold it, with the variant's fields written in, and its traits
/// that are the row's: `fears_humans` its reacting to frightening things, `herd_size` its most in a flock, and `herd`
/// false a flock of one
[[nodiscard]] GAnimalInfo AnimalRow(const InfoConstants& info, const Variant& variant);

} // namespace openblack::mod_data
