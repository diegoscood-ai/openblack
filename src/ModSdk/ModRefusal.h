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

#include <array>
#include <string>
#include <string_view>
#include <utility>

/// Why the loader refuses a switched-on mod (docs/wiki/sdk/mods.md#load-order), as one value the loader fills and every
/// reader formats: the log line and the mods' report in English (ModRefusalText), the Mods tab in the game's language
/// (gui::mods_page::RefusalReasonOf). A kind added here does not build until both tables have it
enum class ModRefusalKind : uint32_t
{
	/// not refused
	None,
	/// a mod it requires is not switched on (`id`)
	NotSwitchedOn,
	/// a mod it requires is out of the entry's range (`id`, `range`, its `version`)
	OutOfRange,
	/// a mod it requires has no version for the entry's range (`id`, `range`)
	NoVersion,
	/// a mod it requires is refused (`id`)
	RequirementRefused,
	/// it is in a cycle of requires and load order (`detail`: the cycle's mods, ", " between)
	Cycle,
	/// a `requires` entry is not a mod id with an optional range (`detail`: the entry)
	BadEntry,
	/// its mod.txt does not read (`detail`: why)
	Unreadable,
	/// its scripts are written for another API level (`version`: theirs, `range`: the game's)
	ApiLevel,
	/// it says online client, but its code changes play
	ClientChangesPlay,
	/// it says online client, but it replaces a file that can change play (`detail`: the file)
	ClientReplaces,
	_Count
};

/// A refusal's kind and the words it names (each empty where its kind names none)
struct ModRefusal
{
	ModRefusalKind kind {ModRefusalKind::None};
	std::string id;
	std::string range;
	std::string version;
	std::string detail;
	[[nodiscard]] bool Refused() const { return kind != ModRefusalKind::None; }
	bool operator==(const ModRefusal&) const = default;
};

/// Whether a table of a text for every kind lists each kind once, in the enum's order
template <typename Text, size_t N>
[[nodiscard]] constexpr bool CoversEveryRefusal(const std::array<std::pair<ModRefusalKind, Text>, N>& table)
{
	if constexpr (N != static_cast<size_t>(ModRefusalKind::_Count))
	{
		return false;
	}
	for (size_t i = 0; i < N; ++i)
	{
		if (table.at(i).first != static_cast<ModRefusalKind>(i))
		{
			return false;
		}
	}
	return true;
}

/// Each kind's English sentence, its words put in for {id}, {range}, {version} and {detail}
inline constexpr std::array<std::pair<ModRefusalKind, std::string_view>, 11> k_ModRefusalEnglish {{
    {ModRefusalKind::None, ""},
    {ModRefusalKind::NotSwitchedOn, "it requires {id}, which is not switched on"},
    {ModRefusalKind::OutOfRange, "it requires {id} {range}, and {id} is {version}"},
    {ModRefusalKind::NoVersion, "it requires {id} {range}, and {id} is of no version"},
    {ModRefusalKind::RequirementRefused, "it requires {id}, which is refused"},
    {ModRefusalKind::Cycle, "it is in a cycle of requires and load order: {detail}"},
    {ModRefusalKind::BadEntry,
     "its requires entry \"{detail}\" is not a mod id with an optional range (such as \"grass >= 1.0\")"},
    {ModRefusalKind::Unreadable, "its manifest does not read: {detail}"},
    {ModRefusalKind::ApiLevel, "its scripts are written for the SDK's API level {version}, the game's is {range}"},
    {ModRefusalKind::ClientChangesPlay, "it says online client, but it changes play (affects: play, or no affects line)"},
    {ModRefusalKind::ClientReplaces,
     "it says online client, but it replaces {detail}, which can change play (only pictures and sounds can be client)"},
}};
static_assert(CoversEveryRefusal(k_ModRefusalEnglish), "every refusal has its English sentence, in the enum's order");

/// A text with each {id}, {range}, {version} and {detail} replaced by the refusal's words (any string type)
template <typename String, typename Words>
[[nodiscard]] String FillRefusal(String text, const ModRefusal& refusal, Words words)
{
	const std::array<std::pair<std::string_view, const std::string*>, 4> marks {{
	    {"{id}", &refusal.id},
	    {"{range}", &refusal.range},
	    {"{version}", &refusal.version},
	    {"{detail}", &refusal.detail},
	}};
	for (const auto& [mark, value] : marks)
	{
		const String markText(mark.begin(), mark.end());
		const String valueText = words(*value);
		for (auto at = text.find(markText); at != String::npos; at = text.find(markText, at + valueText.size()))
		{
			text.replace(at, markText.size(), valueText);
		}
	}
	return text;
}

/// The refusal's English sentence (empty when not refused), as the log and the mods' report write it
[[nodiscard]] inline std::string ModRefusalText(const ModRefusal& refusal)
{
	const auto& sentence = k_ModRefusalEnglish.at(static_cast<size_t>(refusal.kind)).second;
	return FillRefusal(std::string(sentence), refusal, [](const std::string& value) { return value; });
}
