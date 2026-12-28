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

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// The mods' state in a saved game: the side file `<world file>.mods` beside the world file, which the original's
/// format cannot hold. Only a save made with mods running writes one
/// (docs/wiki/sdk/api.md#foundation-mod-state-and-mod-components). It is text, one line a value, in a fixed order, so that the
/// same state always writes the same bytes. Pure rules, tested without the game
namespace openblack::mod_state
{

/// The side file's name beside the world file's
inline constexpr std::string_view k_Extension = ".mods";

/// A value of a mod's record
struct Record
{
	std::string mod;
	std::string key;
	/// k_ModSdkInteger, k_ModSdkBoolean or k_ModSdkText (src/ModSdk/ModSdkScripts.h)
	int kind {0};
	int64_t number {0};
	std::string text;

	bool operator==(const Record&) const = default;
};

/// A mod component's values on the things of the world file, each thing by its number there
struct Component
{
	/// `<modid>:<name>`
	std::string id;
	std::vector<std::string> fields;
	struct Value
	{
		uint32_t object {0};
		std::vector<int64_t> fields;

		bool operator==(const Value&) const = default;
	};
	std::vector<Value> values;

	bool operator==(const Component&) const = default;
};

/// A `play` setting's value, fixed as the game started (docs/wiki/sdk/mods.md#settings-d22)
struct Setting
{
	std::string mod;
	std::string name;
	int64_t value {0};

	bool operator==(const Setting&) const = default;
};

/// A thing of the world file made as a mod's variant (`<modid>:<name>`), by its number there; the world file holds it
/// as its base kind
struct Variant
{
	uint32_t object {0};
	std::string id;
	/// its own size, in thousandths of its base's (written only when it is not 1000)
	uint32_t size {1000};

	bool operator==(const Variant&) const = default;
};

/// A villager or an animal a mod sent (sdk.world.send), by its number in the world file: the mod, and whether it had
/// arrived, so that a loaded game hears the same arrivals as one played straight through
struct Sent
{
	uint32_t object {0};
	std::string mod;
	bool arrived {false};

	bool operator==(const Sent&) const = default;
};

/// A thing a mod gave an owner (sdk.world.set_owner), by the two's numbers in the world file
struct Owner
{
	uint32_t object {0};
	std::string mod;
	uint32_t owner {0};

	bool operator==(const Owner&) const = default;
};

/// A thing a mod attached to a living (sdk.world.attach), by the two's numbers in the world file, and its offset in the
/// living's frame (thousandths, across and ahead)
struct Attached
{
	uint32_t object {0};
	std::string mod;
	uint32_t living {0};
	int64_t across {0};
	int64_t ahead {0};

	bool operator==(const Attached&) const = default;
};

/// A mod the game stopped for the rest of it (its cost limits): its id, why (k_ModStop...) and the turn, so a load of
/// the game keeps it stopped and says so, rather than running it again from the middle of what broke
struct Stopped
{
	std::string mod;
	int reason {0};
	uint32_t turn {0};

	bool operator==(const Stopped&) const = default;
};

/// A mod part way through its turn's budget of instructions as the game was saved (a script's save, inside a turn):
/// its id and what the turn had left it, so a load gives the mod the same budget as the game played on. A mod whose
/// budget is whole has none: a save made between turns writes no line of it
struct TurnLeft
{
	std::string mod;
	int64_t left {0};

	bool operator==(const TurnLeft&) const = default;
};

/// A thing's choice of its modular model, by its number in the world file: a slot's child (`choice` empty for none) or an
/// object's material. Names hold no spaces
struct ModelChoice
{
	uint32_t object {0};
	bool slot {true};
	std::string part;
	std::string choice;

	bool operator==(const ModelChoice&) const = default;
};

struct File
{
	/// The world file's hash (WorldHash) the state belongs to: a side file left from another save is not read
	uint64_t world {0};
	/// The mods that ran, in load order: their ids and versions
	std::vector<std::pair<std::string, std::string>> mods;
	std::vector<Record> records;
	std::vector<Component> components;
	std::vector<Setting> settings;
	std::vector<Variant> variants;
	std::vector<ModelChoice> choices;
	std::vector<Sent> sent;
	std::vector<Owner> owners;
	std::vector<Attached> attached;
	/// the mods' variants' abodes watched until built (the "built" event's), by their numbers; none in a file written
	/// before they were kept
	std::optional<std::vector<uint32_t>> unbuilt;
	std::vector<Stopped> stopped;
	std::vector<TurnLeft> turnLeft;

	bool operator==(const File&) const = default;
};

/// The hash of a world file's bytes that ties a side file to it (64-bit FNV-1a), its first word left out: the count of
/// the loads begun from it, which a load raises in the file before it reads it
[[nodiscard]] uint64_t WorldHash(std::span<const uint8_t> world);

/// The side file's text: the records sorted by mod and key, the components by id and their values by object number,
/// the variants by object number, a thing's choices by its number, its slots before its materials
[[nodiscard]] std::string Write(File file);

/// A side file read back; nothing when it is not one (its first line, a malformed line)
[[nodiscard]] std::optional<File> Read(std::string_view text);

/// A mod as a mod list holds it: its id and its version
using ModEntry = std::pair<std::string, std::string>;

/// The mods a saved game was made with: its side file's list, when the side file reads and is the world file's (its
/// hash); none without one, as a save made without mods has none
[[nodiscard]] std::vector<ModEntry> SavedMods(std::optional<std::string_view> sideFile, uint64_t worldHash);

/// How the mods a save was made with differ from the mods running now, one line each, by id: `missing: <id> <version>`
/// for a mod the save had and the game has not, `added: <id> <version>` for one the game has and the save had not,
/// `changed: <id> <saved version> -> <version now>`; none when they are the same
[[nodiscard]] std::vector<std::string> ModListDifferences(std::vector<ModEntry> saved, std::vector<ModEntry> running);

} // namespace openblack::mod_state
