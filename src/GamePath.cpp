/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "GamePath.h"

namespace openblack::game_path
{
namespace
{
/// The settings file's line naming the game's folder
constexpr std::string_view k_GameFolderKey = "gameFolder";

/// Each line of the text, without its line ending
template <typename F>
void EachLine(std::string_view text, F&& line)
{
	while (!text.empty())
	{
		const auto end = text.find('\n');
		auto one = text.substr(0, end);
		text = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);
		if (!one.empty() && one.back() == '\r')
		{
			one.remove_suffix(1);
		}
		line(one);
	}
}

bool IsGameFolderLine(std::string_view line)
{
	return line.size() > k_GameFolderKey.size() && line.starts_with(k_GameFolderKey) && line[k_GameFolderKey.size()] == '\t';
}
} // namespace

std::vector<std::string_view> MissingFiles(const std::filesystem::path& folder, const Exists& exists)
{
	std::vector<std::string_view> missing;
	for (const auto file : k_InstallFiles)
	{
		if (!exists(folder / FromUtf8(file)))
		{
			missing.push_back(file);
		}
	}
	return missing;
}

std::string ToUtf8(const std::filesystem::path& path)
{
	const auto text = path.u8string();
	return {text.begin(), text.end()};
}

std::filesystem::path FromUtf8(std::string_view text)
{
	return {std::u8string(text.begin(), text.end())};
}

std::optional<std::filesystem::path> SavedFolder(std::string_view settings)
{
	std::optional<std::filesystem::path> folder;
	EachLine(settings, [&folder](std::string_view line) {
		if (IsGameFolderLine(line))
		{
			folder = FromUtf8(line.substr(k_GameFolderKey.size() + 1));
		}
	});
	return folder;
}

std::string WithSavedFolder(std::string_view settings, const std::filesystem::path& folder)
{
	std::string text;
	EachLine(settings, [&text](std::string_view line) {
		if (!line.empty() && !IsGameFolderLine(line))
		{
			text.append(line).append("\n");
		}
	});
	text.append(k_GameFolderKey).append("\t").append(ToUtf8(folder)).append("\n");
	return text;
}

std::string NotAnInstall(const std::filesystem::path& folder, const std::vector<std::string_view>& missing)
{
	std::string text = ToUtf8(folder) + " is not a Black & White folder: it has no ";
	for (size_t i = 0; i < missing.size(); ++i)
	{
		if (i != 0)
		{
			text += i + 1 == missing.size() ? " or " : ", ";
		}
		text += missing[i];
	}
	text += ". Choose the folder Black & White is installed in, the one that holds runblack.exe.";
	return text;
}

std::optional<std::filesystem::path> Choose(const std::optional<std::filesystem::path>& commandLine, const Sources& sources)
{
	if (commandLine.has_value())
	{
		return commandLine;
	}
	if (const auto saved = sources.saved(); saved.has_value() && MissingFiles(*saved, sources.exists).empty())
	{
		return saved;
	}
	std::optional<std::string> problem;
	while (true)
	{
		const auto chosen = sources.ask(problem);
		if (!chosen.has_value())
		{
			return std::nullopt;
		}
		const auto missing = MissingFiles(*chosen, sources.exists);
		if (missing.empty())
		{
			sources.save(*chosen);
			return chosen;
		}
		problem = NotAnInstall(*chosen, missing);
	}
}

} // namespace openblack::game_path
