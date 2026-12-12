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

std::optional<Manifest> ParseManifest(std::string_view text)
{
	std::map<std::string, std::string, std::less<>> values;
	bool first = true;
	bool formatFirst = false;
	ForEachLine(text, [&](std::string_view line) {
		const auto colon = line.find(':');
		if (colon == std::string_view::npos)
		{
			first = false;
			return;
		}
		const auto key = Trim(line.substr(0, colon));
		if (first)
		{
			formatFirst = key == "format";
			first = false;
		}
		values.try_emplace(std::string(key), std::string(Trim(line.substr(colon + 1))));
	});
	if (!formatFirst)
	{
		return std::nullopt;
	}
	const auto wholeNumber = [](const std::string& text) -> std::optional<int> {
		int number = 0;
		const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
		if (error != std::errc {} || end != text.data() + text.size())
		{
			return std::nullopt;
		}
		return number;
	};
	const auto format = wholeNumber(values.at("format"));
	if (!format.has_value() || *format != k_FlatFormat)
	{
		return std::nullopt;
	}
	const auto name = values.find("name");
	if (name == values.end() || name->second.empty())
	{
		return std::nullopt;
	}
	const auto valueOf = [&values](std::string_view key) {
		const auto found = values.find(key);
		return found == values.end() ? std::string {} : found->second;
	};
	Manifest manifest {.format = *format,
	                   .name = name->second,
	                   .version = valueOf("version"),
	                   .author = valueOf("author"),
	                   .description = valueOf("description")};
	if (const auto role = valueOf("online"); !role.empty())
	{
		if (const auto named = OnlineRoleNamed(role); named.has_value())
		{
			manifest.online = *named;
		}
		else
		{
			manifest.warnings.push_back("mod.txt: online " + role + " is not required, client or offline: taken as required");
		}
	}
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
	constexpr std::array<std::string_view, 10> k_LookOnly = {".png", ".bmp", ".tga", ".jpg", ".jpeg",
	                                                         ".dds", ".wav", ".mp3", ".ogg", ".sad"};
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

std::optional<std::string> RoleRefusal(bool client, bool hasScripts, bool changesPlay, std::span<const std::string> overridden)
{
	if (!client)
	{
		return std::nullopt;
	}
	if (hasScripts && changesPlay)
	{
		return "it says online client, but it changes play (changes_play is not false)";
	}
	// any mod's overrides, a code mod's too
	if (const auto found = std::ranges::find_if(overridden, [](const std::string& file) { return !CannotTouchPlay(file); });
	    found != overridden.end())
	{
		return "it says online client, but it overrides " + *found +
		       ", which can change play (only pictures and sounds can be client)";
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
	return manifest.format == k_FlatFormat || manifest.id == folder;
}

std::string OverrideRoot(const Manifest& manifest, std::string_view folder)
{
	std::string root(folder);
	if (manifest.format == k_ManifestFormat)
	{
		root += '/';
		root += k_OverrideFolder;
	}
	return root;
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

std::vector<std::string> LayoutProblems(const Manifest& manifest, std::span<const std::string> entries,
                                        std::optional<std::pair<uint32_t, uint32_t>> previewSize)
{
	std::vector<std::string> problems;
	if (manifest.format != k_ManifestFormat)
	{
		return problems;
	}
	// a mod's own notes for its players, README.md and INSTALL.md, have their place too
	constexpr std::array<std::string_view, 14> k_Known = {"mod.lua", "data.lua",   "control.lua", "preview.png", "scripts",
	                                                      "meshes",  "animations", "textures",    "sounds",      "data",
	                                                      "text",    "override",   "README.md",   "INSTALL.md"};
	std::vector<std::string> sorted(entries.begin(), entries.end());
	std::ranges::sort(sorted);
	for (const auto& entry : sorted)
	{
		if (std::ranges::find(k_Known, std::string_view(entry)) == k_Known.end())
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

} // namespace mod_loader
