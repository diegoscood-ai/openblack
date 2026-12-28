/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModManifest.h"

#include <charconv>

#include <algorithm>
#include <array>
#include <map>
#include <set>

namespace mod_loader
{
namespace
{
constexpr std::string_view k_Whitespace = " \t\r\n";

std::string_view Trim(std::string_view text)
{
	const auto first = text.find_first_not_of(k_Whitespace);
	if (first == std::string_view::npos)
	{
		return {};
	}
	return text.substr(first, text.find_last_not_of(k_Whitespace) - first + 1);
}

/// Calls `line` with each trimmed line that is neither blank nor a `#` comment
template <typename Fn>
void ForEachLine(std::string_view text, Fn&& line)
{
	while (!text.empty())
	{
		const auto end = text.find('\n');
		const auto current = Trim(text.substr(0, end));
		text = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);
		if (!current.empty() && current.front() != '#')
		{
			line(current);
		}
	}
}
} // namespace

namespace
{
/// A mod.txt's lines as keys and values, in their order: `key: value`, a value going on over the indented lines after
/// it, joined with one space; blank lines and `#` lines left out. Nothing, with the reason, on a line that is neither
struct TxtEntry
{
	std::string key;
	std::string value;
	/// the line its key is on, from 1
	int line {0};
};

/// The start of a message about a line of mod.txt
std::string AtLine(int line)
{
	return "mod.txt line " + std::to_string(line) + ": ";
}

std::optional<std::vector<TxtEntry>> SplitModTxt(std::string_view text, std::string& error)
{
	std::vector<TxtEntry> entries;
	int number = 0;
	while (!text.empty())
	{
		const auto end = text.find('\n');
		const auto raw = text.substr(0, end);
		text = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);
		++number;
		const auto line = Trim(raw);
		if (line.empty() || line.front() == '#')
		{
			continue;
		}
		if (raw.front() == ' ' || raw.front() == '\t')
		{
			if (entries.empty())
			{
				error = AtLine(number) + "indented, but no key comes before it";
				return std::nullopt;
			}
			auto& value = entries.back().value;
			if (!value.empty())
			{
				value += ' ';
			}
			value += line;
			continue;
		}
		const auto colon = line.find(':');
		const auto key = colon == std::string_view::npos ? std::string_view {} : Trim(line.substr(0, colon));
		if (key.empty() || !std::ranges::all_of(key, [](char c) { return (c >= 'a' && c <= 'z') || c == '_'; }))
		{
			error = AtLine(number) + "must be \"key: value\" (a key of lower case letters and _, a colon, its value)";
			return std::nullopt;
		}
		entries.push_back({.key = std::string(key), .value = std::string(Trim(line.substr(colon + 1))), .line = number});
	}
	return entries;
}

/// A comma-separated list's items, trimmed, the empty ones left out
std::vector<std::string> ListOf(std::string_view value)
{
	std::vector<std::string> items;
	while (!value.empty())
	{
		const auto comma = value.find(',');
		if (const auto item = Trim(value.substr(0, comma)); !item.empty())
		{
			items.emplace_back(item);
		}
		value = comma == std::string_view::npos ? std::string_view {} : value.substr(comma + 1);
	}
	return items;
}
} // namespace

std::optional<Manifest> ReadModTxt(std::string_view text, std::string& error)
{
	const auto entries = SplitModTxt(text, error);
	if (!entries.has_value())
	{
		return std::nullopt;
	}
	Manifest manifest;
	std::set<std::string, std::less<>> seen;
	for (const auto& [key, value, line] : *entries)
	{
		// what a value of the wrong form says: its line, what it must be, and what it is
		const auto wrong = [&error, line, &value](std::string_view must) {
			error = AtLine(line) + std::string(must) + ", not \"" + value + "\"";
		};
		if (!seen.insert(key).second)
		{
			error = AtLine(line) + key + " is given twice";
			return std::nullopt;
		}
		if (key == "id")
		{
			manifest.id = value;
		}
		else if (key == "name")
		{
			manifest.name = value;
		}
		else if (key == "version")
		{
			manifest.version = value;
		}
		else if (key == "author")
		{
			manifest.author = value;
		}
		else if (key == "description")
		{
			manifest.description = value;
		}
		else if (key == "website")
		{
			manifest.website = value;
		}
		else if (key == "license")
		{
			manifest.license = value;
		}
		else if (key == "api")
		{
			int api = 0;
			const auto [end, failed] = std::from_chars(value.data(), value.data() + value.size(), api);
			if (failed != std::errc {} || end != value.data() + value.size() || api < 1)
			{
				wrong("api must be a whole number from 1");
				return std::nullopt;
			}
			manifest.api = api;
		}
		else if (key == "library")
		{
			if (value == "yes" || value == "true")
			{
				manifest.library = true;
			}
			else if (value != "no" && value != "false")
			{
				wrong("library must be yes or no");
				return std::nullopt;
			}
		}
		else if (key == "affects")
		{
			// what the mod changes: this machine's look only, or play (online sync, and its settings apply from the next land)
			if (value == "play" || value == "look")
			{
				manifest.affectsPlay = value == "play";
			}
			else
			{
				wrong("affects must be look or play");
				return std::nullopt;
			}
		}
		else if (key == "online")
		{
			const auto role = OnlineRoleNamed(value);
			if (!role.has_value())
			{
				wrong("online must be required, client or offline");
				return std::nullopt;
			}
			manifest.online = *role;
			manifest.onlineGiven = true;
		}
		else if (key == "requires")
		{
			manifest.requiredMods = ListOf(value);
		}
		else if (key == "load_after")
		{
			manifest.loadAfter = ListOf(value);
		}
		else if (key == "load_before")
		{
			manifest.loadBefore = ListOf(value);
		}
		else
		{
			manifest.warnings.push_back(AtLine(line) + "unknown key " + key + ", ignored");
		}
	}
	if (!IsModId(manifest.id))
	{
		error = manifest.id.empty() ? "mod.txt: no id line (id: lower case letters, digits and _, the folder's name)"
		                            : "mod.txt: the id must be lower case letters, digits and _, not \"" + manifest.id + "\"";
		return std::nullopt;
	}
	if (manifest.name.empty())
	{
		error = "mod.txt: no name line (name: the mod's name as players see it)";
		return std::nullopt;
	}
	std::ranges::sort(manifest.warnings);
	return manifest;
}

std::set<std::string> ParseEnabled(std::string_view text)
{
	std::set<std::string> enabled;
	ForEachLine(text, [&enabled](std::string_view line) {
		if (IsModFolderName(line))
		{
			enabled.emplace(line);
		}
	});
	return enabled;
}

std::string WriteEnabled(const std::set<std::string>& enabled)
{
	std::string text;
	for (const auto& folder : enabled)
	{
		text += folder;
		text += '\n';
	}
	return text;
}

std::optional<std::string> SwitchedEnabled(const std::optional<std::string>& text, std::string_view folder, bool on)
{
	if (!text.has_value())
	{
		return std::nullopt;
	}
	auto list = ParseEnabled(*text);
	if (!(on ? list.emplace(folder).second : list.erase(std::string(folder)) > 0))
	{
		return std::nullopt;
	}
	return WriteEnabled(list);
}

std::optional<OnlineRole> OnlineRoleNamed(std::string_view name)
{
	if (name == "required")
	{
		return OnlineRole::Required;
	}
	if (name == "client")
	{
		return OnlineRole::Client;
	}
	if (name == "offline")
	{
		return OnlineRole::Offline;
	}
	return std::nullopt;
}

std::string_view NameOf(OnlineRole role)
{
	switch (role)
	{
	case OnlineRole::Client:
		return "client";
	case OnlineRole::Offline:
		return "offline";
	default:
		return "required";
	}
}

bool CannotTouchPlay(std::string_view file)
{
	// a land's painted habitat (.habitat) counts as looks only while the grass, a presentation mod, is all that reads
	// it: if any game-state system ever reads .habitat, it stops being look-only
	constexpr std::array<std::string_view, 11> k_LookOnly = {".png", ".bmp", ".tga", ".jpg", ".jpeg",   ".dds",
	                                                         ".wav", ".mp3", ".ogg", ".sad", ".habitat"};
	const auto dot = file.find_last_of('.');
	if (dot == std::string_view::npos || file.find_first_of("/\\", dot) != std::string_view::npos)
	{
		return false;
	}
	std::string extension(file.substr(dot));
	std::ranges::transform(extension, extension.begin(),
	                       [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
	return std::ranges::find(k_LookOnly, std::string_view(extension)) != k_LookOnly.end();
}

std::optional<ModRefusal> RoleRefusal(bool client, bool hasScripts, bool affectsPlay, std::span<const std::string> replaced)
{
	if (!client)
	{
		return std::nullopt;
	}
	if (hasScripts && affectsPlay)
	{
		return ModRefusal {.kind = ModRefusalKind::ClientChangesPlay};
	}
	// any mod's replace/ files, a code mod's too
	if (const auto found = std::ranges::find_if(replaced, [](const std::string& file) { return !CannotTouchPlay(file); });
	    found != replaced.end())
	{
		return ModRefusal {.kind = ModRefusalKind::ClientReplaces, .detail = *found};
	}
	return std::nullopt;
}

bool IsModFolderName(std::string_view name)
{
	return !name.empty() && name != "." && name != ".." && name.find_first_of("/\\") == std::string_view::npos;
}

bool IsModId(std::string_view id)
{
	return !id.empty() &&
	       std::ranges::all_of(id, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

bool BelongsToFolder(const Manifest& manifest, std::string_view folder)
{
	return manifest.id == folder;
}

std::string ReplaceRoot(std::string_view folder)
{
	return std::string(folder) + "/" + std::string(k_ReplaceFolder);
}

std::optional<std::pair<uint32_t, uint32_t>> PngSize(std::span<const uint8_t> bytes)
{
	// the signature, then the first chunk, IHDR, whose data starts with the width and the height, big-endian
	constexpr std::array<uint8_t, 16> k_Start = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R'};
	if (bytes.size() < 24 || !std::ranges::equal(bytes.first(k_Start.size()), k_Start))
	{
		return std::nullopt;
	}
	const auto bigEndian = [&bytes](size_t at) {
		return (uint32_t {bytes[at]} << 24) | (uint32_t {bytes[at + 1]} << 16) | (uint32_t {bytes[at + 2]} << 8) |
		       uint32_t {bytes[at + 3]};
	};
	return std::pair {bigEndian(16), bigEndian(20)};
}

std::vector<std::string> LayoutProblems(std::span<const std::string> entries,
                                        std::optional<std::pair<uint32_t, uint32_t>> previewSize)
{
	std::vector<std::string> problems;
	// besides the mod's own: cache/, what the game keeps compressed for a retexture mod, and shaders/, the sources and
	// builds of the shaders the mods draw with
	constexpr std::array<std::string_view, 13> k_Known = {"mod.txt",   "settings.lua", "data.lua", "control.lua", "scripts",
	                                                      "assets",    "replace",      "text",     "tests",       "preview.png",
	                                                      "README.md", "cache",        "shaders"};
	std::vector<std::string> sorted(entries.begin(), entries.end());
	std::ranges::sort(sorted);
	for (const auto& entry : sorted)
	{
		if (std::ranges::find(k_Known, std::string_view(entry)) != k_Known.end())
		{
			continue;
		}
		// code has one place: data.lua and control.lua at the root, the modules they require in scripts/
		if (entry.size() > 4 && entry.ends_with(".lua"))
		{
			problems.push_back(entry +
			                   ": code goes in scripts/ (only settings.lua, data.lua and control.lua at the root), ignored");
		}
		else
		{
			problems.push_back("unknown " + entry + ", ignored");
		}
	}
	if (previewSize.has_value() && (previewSize->first != k_PreviewSide || previewSize->second != k_PreviewSide))
	{
		problems.push_back("preview.png is " + std::to_string(previewSize->first) + " x " +
		                   std::to_string(previewSize->second) + ", not " + std::to_string(k_PreviewSide) + " x " +
		                   std::to_string(k_PreviewSide) + ": shown scaled");
	}
	return problems;
}

std::vector<std::string> FolderFileProblems(std::span<const std::string> files)
{
	// each folder's kinds of file, by their extensions (case ignored): code in scripts/ and tests/, and in assets/ the
	// mod's own pictures (.png, animated .gif), models (.glb, a modular model's .json catalog), sounds (.mp3) and a
	// retexture's catalogs of what it exported (.tsv)
	struct Holds
	{
		std::string_view folder;
		std::vector<std::string_view> kinds;
		std::string_view named;
	};
	const std::array<Holds, 3> k_Folders = {{
	    {.folder = "scripts/", .kinds = {".lua"}, .named = ".lua"},
	    {.folder = "tests/", .kinds = {".lua"}, .named = ".lua"},
	    {.folder = "assets/",
	     .kinds = {".png", ".gif", ".glb", ".json", ".mp3", ".tsv"},
	     .named = ".png, .gif, .glb, .json, .mp3 or .tsv"},
	}};
	std::vector<std::string> sorted(files.begin(), files.end());
	std::ranges::sort(sorted);
	std::vector<std::string> problems;
	for (const auto& file : sorted)
	{
		std::string lower(file);
		std::ranges::transform(lower, lower.begin(),
		                       [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
		for (const auto& [folder, kinds, named] : k_Folders)
		{
			if (file.starts_with(folder) &&
			    std::ranges::none_of(kinds, [&lower](std::string_view kind) { return lower.ends_with(kind); }))
			{
				problems.push_back(file + " is not a " + std::string(named) + " file, which " +
				                   std::string(folder.substr(0, folder.size() - 1)) + "/ holds; ignored");
			}
		}
	}
	return problems;
}

} // namespace mod_loader
