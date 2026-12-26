/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModText.h"

#include <algorithm>

namespace mod_loader
{
namespace
{
constexpr std::string_view k_Whitespace = " \t\r\n";

/// Whether a text is well-formed UTF-8: no stray or missing continuation bytes, no overlong forms, no surrogates and
/// nothing past U+10FFFF
bool IsUtf8(std::string_view text)
{
	size_t i = 0;
	while (i < text.size())
	{
		const auto lead = static_cast<unsigned char>(text[i]);
		if (lead < 0x80)
		{
			++i;
			continue;
		}
		// the sequence's length and the range its second byte must be in, for the shortest form only
		size_t length = 0;
		unsigned char low = 0x80;
		unsigned char high = 0xBF;
		if (lead >= 0xC2 && lead <= 0xDF)
		{
			length = 2;
		}
		else if (lead >= 0xE0 && lead <= 0xEF)
		{
			length = 3;
			low = lead == 0xE0 ? 0xA0 : 0x80;
			high = lead == 0xED ? 0x9F : 0xBF;
		}
		else if (lead >= 0xF0 && lead <= 0xF4)
		{
			length = 4;
			low = lead == 0xF0 ? 0x90 : 0x80;
			high = lead == 0xF4 ? 0x8F : 0xBF;
		}
		else
		{
			return false;
		}
		if (i + length > text.size())
		{
			return false;
		}
		for (size_t k = 1; k < length; ++k)
		{
			const auto next = static_cast<unsigned char>(text[i + k]);
			if (next < (k == 1 ? low : 0x80) || next > (k == 1 ? high : 0xBF))
			{
				return false;
			}
		}
		i += length;
	}
	return true;
}

std::string_view Trim(std::string_view text)
{
	const auto first = text.find_first_not_of(k_Whitespace);
	if (first == std::string_view::npos)
	{
		return {};
	}
	return text.substr(first, text.find_last_not_of(k_Whitespace) - first + 1);
}

bool IsKey(std::string_view key)
{
	return !key.empty() && std::ranges::all_of(key, [](char c) {
		return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
	});
}

/// The value with each `\n` made a new line
std::string Unescaped(std::string_view value)
{
	std::string text;
	text.reserve(value.size());
	for (size_t i = 0; i < value.size(); ++i)
	{
		if (value[i] == '\\' && i + 1 < value.size() && value[i + 1] == 'n')
		{
			text += '\n';
			++i;
		}
		else
		{
			text += value[i];
		}
	}
	return text;
}
} // namespace

bool IsLanguageCode(std::string_view code)
{
	const auto underscore = code.find('_');
	const auto letters = [](std::string_view part) {
		return !part.empty() && std::ranges::all_of(part, [](char c) { return c >= 'a' && c <= 'z'; });
	};
	if (underscore == std::string_view::npos)
	{
		return letters(code);
	}
	return letters(code.substr(0, underscore)) && letters(code.substr(underscore + 1));
}

std::map<std::string, std::string, std::less<>> ParseModText(std::string_view text, std::vector<std::string>& warnings)
{
	std::map<std::string, std::string, std::less<>> texts;
	// the value the indented lines go on, none after a line refused or a key given twice
	std::string* open = nullptr;
	int number = 0;
	// a file in another encoding is said once, at its first such line; its lines are still read as they are
	bool toldEncoding = false;
	while (!text.empty())
	{
		const auto end = text.find('\n');
		const auto raw = text.substr(0, end);
		text = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);
		++number;
		if (!toldEncoding && !IsUtf8(raw))
		{
			warnings.push_back("line " + std::to_string(number) + " is not UTF-8 text: save the file as UTF-8");
			toldEncoding = true;
		}
		const auto line = Trim(raw);
		if (line.empty() || line.front() == '#')
		{
			continue;
		}
		const auto where = "line " + std::to_string(number);
		if (raw.front() == ' ' || raw.front() == '\t')
		{
			if (open == nullptr)
			{
				warnings.push_back(where + " is indented, but no key comes before it");
				continue;
			}
			if (!open->empty())
			{
				*open += ' ';
			}
			*open += Unescaped(line);
			continue;
		}
		open = nullptr;
		const auto equals = line.find('=');
		const auto key = equals == std::string_view::npos ? std::string_view {} : Trim(line.substr(0, equals));
		if (!IsKey(key))
		{
			warnings.push_back(where + " is not \"key = value\"");
			continue;
		}
		const auto [found, added] = texts.try_emplace(std::string(key), Unescaped(Trim(line.substr(equals + 1))));
		if (!added)
		{
			warnings.push_back(where + ": " + std::string(key) + " is given twice, the first kept");
			continue;
		}
		open = &found->second;
	}
	return texts;
}

std::map<std::string, std::string, std::less<>> MergeTexts(const std::map<std::string, std::string, std::less<>>& language,
                                                           const std::map<std::string, std::string, std::less<>>& fallback)
{
	auto merged = language;
	for (const auto& [key, value] : fallback)
	{
		merged.try_emplace(key, value);
	}
	return merged;
}

} // namespace mod_loader
