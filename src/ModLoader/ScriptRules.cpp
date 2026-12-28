/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ScriptRules.h"

#include <algorithm>

namespace mod_loader
{
namespace
{
/// The level of the long bracket opening at `at` (`[[` is 0, `[==[` is 2); nothing when none opens there
std::optional<size_t> LongBracketLevel(std::string_view text, size_t at)
{
	if (at >= text.size() || text[at] != '[')
	{
		return std::nullopt;
	}
	size_t end = at + 1;
	while (end < text.size() && text[end] == '=')
	{
		++end;
	}
	if (end < text.size() && text[end] == '[')
	{
		return end - at - 1;
	}
	return std::nullopt;
}

/// The place just after the long bracket of the level given that closes what opened at `at`, counting the lines it
/// passes; the end of the text when it never closes
size_t SkipLongBracket(std::string_view text, size_t at, size_t level, int& line)
{
	for (size_t i = at + level + 2; i < text.size(); ++i)
	{
		if (text[i] == '\n')
		{
			++line;
		}
		else if (text[i] == ']' && i + level + 1 < text.size() && text[i + level + 1] == ']' &&
		         std::all_of(text.begin() + static_cast<std::ptrdiff_t>(i) + 1,
		                     text.begin() + static_cast<std::ptrdiff_t>(i + level + 1), [](char c) { return c == '='; }))
		{
			return i + level + 2;
		}
	}
	return text.size();
}

bool IsNamePart(std::string_view part, bool upperCaseAndDash)
{
	return !part.empty() && std::ranges::all_of(part, [upperCaseAndDash](char c) {
		return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' ||
		       (upperCaseAndDash && ((c >= 'A' && c <= 'Z') || c == '-'));
	});
}

/// Whether every part of `text` between the separators is a name part
bool PartsAre(std::string_view text, char separator, bool upperCaseAndDash)
{
	while (true)
	{
		const auto end = text.find(separator);
		if (!IsNamePart(text.substr(0, end), upperCaseAndDash))
		{
			return false;
		}
		if (end == std::string_view::npos)
		{
			return true;
		}
		text.remove_prefix(end + 1);
	}
}
} // namespace

std::optional<int> FirstPowerOperator(std::string_view source)
{
	int line = 1;
	size_t i = 0;
	while (i < source.size())
	{
		const char c = source[i];
		if (c == '\n')
		{
			++line;
			++i;
		}
		else if (c == '-' && i + 1 < source.size() && source[i + 1] == '-')
		{
			// a comment: a long one in a long bracket, else to the end of its line
			i += 2;
			if (const auto level = LongBracketLevel(source, i); level.has_value())
			{
				i = SkipLongBracket(source, i, *level, line);
			}
			else
			{
				while (i < source.size() && source[i] != '\n')
				{
					++i;
				}
			}
		}
		else if (const auto level = LongBracketLevel(source, i); level.has_value())
		{
			i = SkipLongBracket(source, i, *level, line);
		}
		else if (c == '"' || c == '\'')
		{
			// a short string, whose escapes may hide its quote or a new line
			++i;
			while (i < source.size() && source[i] != c)
			{
				if (source[i] == '\\' && i + 1 < source.size())
				{
					++i;
				}
				if (source[i] == '\n')
				{
					++line;
				}
				++i;
			}
			++i;
		}
		else if (c == '^')
		{
			return line;
		}
		else
		{
			++i;
		}
	}
	return std::nullopt;
}

bool FormatHasPointer(std::string_view format)
{
	size_t i = 0;
	while (i < format.size())
	{
		if (format[i++] != '%')
		{
			continue;
		}
		if (i < format.size() && format[i] == '%')
		{
			++i;
			continue;
		}
		while (i < format.size() && std::string_view("-+ #0").find(format[i]) != std::string_view::npos)
		{
			++i;
		}
		while (i < format.size() && ((format[i] >= '0' && format[i] <= '9') || format[i] == '.'))
		{
			++i;
		}
		if (i < format.size() && format[i] == 'p')
		{
			return true;
		}
	}
	return false;
}

bool IsModuleName(std::string_view name)
{
	return PartsAre(name, '.', false);
}

std::string ModuleFile(std::string_view name)
{
	std::string file = "scripts/";
	for (const char c : name)
	{
		file += c == '.' ? '/' : c;
	}
	return file + ".lua";
}

std::string ModuleFolderFile(std::string_view name)
{
	auto file = ModuleFile(name);
	file.resize(file.size() - std::string_view(".lua").size());
	return file + "/init.lua";
}

bool IsAssetFile(std::string_view path)
{
	constexpr auto k_Folder = k_AssetsFolder;
	if (path.size() <= k_Folder.size() + 1 || !path.starts_with(k_Folder) || path[k_Folder.size()] != '/')
	{
		return false;
	}
	return PartsAre(path.substr(k_Folder.size() + 1), '/', true);
}

bool IsRecordKey(std::string_view key)
{
	return !key.empty() && std::ranges::all_of(key, [](char c) {
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
	});
}

bool IsFieldName(std::string_view name)
{
	return IsNamePart(name, false);
}

std::string_view WithoutBaseNamespace(std::string_view id)
{
	constexpr std::string_view k_Base = "base:";
	return id.starts_with(k_Base) ? id.substr(k_Base.size()) : id;
}

} // namespace mod_loader
