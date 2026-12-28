/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModSettingsFile.h"

#include <charconv>

#include <algorithm>
#include <iterator>

#include "ModSdk/ModSdkScripts.h"

namespace openblack::mod_settings
{
namespace
{
constexpr std::string_view k_Whitespace = " \t\r";

std::string_view Trim(std::string_view text)
{
	const auto first = text.find_first_not_of(k_Whitespace);
	if (first == std::string_view::npos)
	{
		return {};
	}
	return text.substr(first, text.find_last_not_of(k_Whitespace) - first + 1);
}

bool IsName(std::string_view name)
{
	return !name.empty() && std::ranges::all_of(name, [](char c) {
		return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
	});
}
} // namespace

Read Parse(std::string_view text)
{
	Read read;
	int line = 0;
	while (!text.empty())
	{
		++line;
		const auto end = text.find('\n');
		const auto current = Trim(text.substr(0, end));
		text = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);
		if (current.empty() || current.starts_with("--") || current.starts_with('#'))
		{
			continue;
		}
		const auto equals = current.find('=');
		const auto name = Trim(current.substr(0, equals));
		if (equals == std::string_view::npos || !IsName(name) || Trim(current.substr(equals + 1)).empty())
		{
			read.errors.push_back("line " + std::to_string(line) + " is no name = value");
			continue;
		}
		read.entries.push_back(
		    {.name = std::string(name), .value = std::string(Trim(current.substr(equals + 1))), .line = line});
	}
	return read;
}

std::string Write(std::span<const std::pair<std::string, std::string>> values)
{
	std::string text;
	for (const auto& [name, value] : values)
	{
		text += name + " = " + value + "\n";
	}
	return text;
}

std::vector<std::pair<std::string, std::string>> ChangedValues(std::span<const Kept> settings)
{
	std::vector<std::pair<std::string, std::string>> values;
	for (const auto& setting : settings)
	{
		if (setting.value != setting.defaultValue)
		{
			values.emplace_back(setting.name, TextOf(setting.value, setting.kind, setting.choices));
		}
	}
	return values;
}

std::optional<int64_t> ValueOf(std::string_view text, int kind, int64_t least, int64_t most, int64_t step,
                               std::span<const std::string> choices)
{
	switch (kind)
	{
	case k_ModSdkHeading: // a heading has no value to keep
		return std::nullopt;
	case k_ModSdkToggle:
		if (text == "true")
		{
			return 1;
		}
		if (text == "false")
		{
			return 0;
		}
		return std::nullopt;
	case k_ModSdkChoice:
	{
		if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
		{
			text = text.substr(1, text.size() - 2);
		}
		const auto found = std::ranges::find_if(choices, [text](const std::string& choice) { return choice == text; });
		if (found == choices.end())
		{
			return std::nullopt;
		}
		return std::distance(choices.begin(), found);
	}
	case k_ModSdkSet:
	{
		// its values' names in a list, `{ "meadow", "forest" }`, or its bits as a whole number
		if (text.size() >= 2 && text.front() == '{' && text.back() == '}')
		{
			int64_t bits = 0;
			auto inside = text.substr(1, text.size() - 2);
			while (!inside.empty())
			{
				const auto comma = inside.find(',');
				auto item = Trim(inside.substr(0, comma));
				inside = comma == std::string_view::npos ? std::string_view {} : inside.substr(comma + 1);
				if (item.empty())
				{
					continue;
				}
				if (item.size() >= 2 && item.front() == '"' && item.back() == '"')
				{
					item = item.substr(1, item.size() - 2);
				}
				const auto found = std::ranges::find(choices, item);
				if (found == choices.end())
				{
					return std::nullopt;
				}
				bits |= int64_t {1} << std::distance(choices.begin(), found);
			}
			return bits;
		}
		int64_t number = 0;
		const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
		if (error != std::errc {} || end != text.data() + text.size() || number < least || number > most)
		{
			return std::nullopt;
		}
		return number;
	}
	default:
	{
		int64_t number = 0;
		const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
		if (error != std::errc {} || end != text.data() + text.size() || number < least || number > most || step < 1 ||
		    (number - least) % step != 0)
		{
			return std::nullopt;
		}
		return number;
	}
	}
}

std::string TextOf(int64_t value, int kind, std::span<const std::string> choices)
{
	switch (kind)
	{
	case k_ModSdkToggle:
		return value != 0 ? "true" : "false";
	case k_ModSdkChoice:
		return value >= 0 && static_cast<size_t>(value) < choices.size() ? "\"" + choices[static_cast<size_t>(value)] + "\""
		                                                                 : "\"\"";
	case k_ModSdkSet:
	{
		std::string text = "{";
		for (size_t i = 0; i < choices.size() && i < 63; ++i)
		{
			if ((value >> i) & 1)
			{
				text += text.size() == 1 ? " \"" : ", \"";
				text += choices[i] + "\"";
			}
		}
		return text + (text.size() == 1 ? "}" : " }");
	}
	default:
		return std::to_string(value);
	}
}

} // namespace openblack::mod_settings
