/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModStateFile.h"

#include <charconv>

#include <algorithm>
#include <array>
#include <tuple>
#include <utility>

#include "ModSdk/ModSdkScripts.h"

namespace openblack::mod_state
{
namespace
{
constexpr std::string_view k_FirstLine = "openblack mod state 1";

/// A text kept on one line: the back slash, the new line and the carriage return written as escapes
std::string Escaped(std::string_view text)
{
	std::string escaped;
	for (const char c : text)
	{
		switch (c)
		{
		case '\\':
			escaped += "\\\\";
			break;
		case '\n':
			escaped += "\\n";
			break;
		case '\r':
			escaped += "\\r";
			break;
		default:
			escaped += c;
		}
	}
	return escaped;
}

std::optional<std::string> Unescaped(std::string_view text)
{
	std::string plain;
	for (size_t i = 0; i < text.size(); ++i)
	{
		if (text[i] != '\\')
		{
			plain += text[i];
			continue;
		}
		if (++i == text.size())
		{
			return std::nullopt;
		}
		switch (text[i])
		{
		case '\\':
			plain += '\\';
			break;
		case 'n':
			plain += '\n';
			break;
		case 'r':
			plain += '\r';
			break;
		default:
			return std::nullopt;
		}
	}
	return plain;
}

/// The words of a line, split at single spaces
std::vector<std::string_view> Words(std::string_view line)
{
	std::vector<std::string_view> words;
	while (true)
	{
		const auto space = line.find(' ');
		words.push_back(line.substr(0, space));
		if (space == std::string_view::npos)
		{
			return words;
		}
		line.remove_prefix(space + 1);
	}
}

/// The line's text after its first `count` words
std::string_view After(std::string_view line, size_t count)
{
	for (size_t i = 0; i < count; ++i)
	{
		const auto space = line.find(' ');
		if (space == std::string_view::npos)
		{
			return {};
		}
		line.remove_prefix(space + 1);
	}
	return line;
}

template <typename T>
std::optional<T> NumberOf(std::string_view text, int base = 10)
{
	T number {};
	const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number, base);
	if (text.empty() || error != std::errc {} || end != text.data() + text.size())
	{
		return std::nullopt;
	}
	return number;
}

constexpr std::string_view KindName(int kind)
{
	return kind == k_ModSdkBoolean ? "boolean" : kind == k_ModSdkText ? "text" : "integer";
}
} // namespace

uint64_t WorldHash(std::span<const uint8_t> world)
{
	uint64_t hash = 0xcbf29ce484222325ULL;
	constexpr size_t k_LoadsCounter = 4;
	for (const auto byte : world.size() > k_LoadsCounter ? world.subspan(k_LoadsCounter) : std::span<const uint8_t> {})
	{
		hash = (hash ^ byte) * 0x100000001b3ULL;
	}
	return hash;
}

std::string Write(File file)
{
	std::ranges::sort(file.records, {}, [](const Record& record) { return std::tie(record.mod, record.key); });
	std::ranges::sort(file.components, {}, &Component::id);
	for (auto& component : file.components)
	{
		std::ranges::sort(component.values, {}, &Component::Value::object);
	}
	std::ranges::sort(file.settings, {}, [](const Setting& setting) { return std::tie(setting.mod, setting.name); });
	std::ranges::sort(file.variants, {}, &Variant::object);
	std::ranges::sort(file.sent, {}, &Sent::object);
	std::ranges::sort(file.owners, {}, &Owner::object);
	std::ranges::sort(file.attached, {}, &Attached::object);
	if (file.unbuilt.has_value())
	{
		std::ranges::sort(*file.unbuilt);
	}
	std::ranges::sort(file.stopped, {}, &Stopped::mod);
	std::ranges::sort(file.turnLeft, {}, &TurnLeft::mod);
	// a thing's slots first, then its materials, each by name
	std::ranges::sort(file.choices, {}, [](const ModelChoice& choice) {
		return std::make_tuple(choice.object, !choice.slot, std::string_view(choice.part));
	});
	std::string text(k_FirstLine);
	text += '\n';
	std::array<char, 17> hex {};
	const auto written = std::to_chars(hex.data(), hex.data() + hex.size(), file.world, 16);
	text += "world " + std::string(hex.data(), written.ptr) + "\n";
	for (const auto& [id, version] : file.mods)
	{
		text += "mod " + id + " " + Escaped(version) + "\n";
	}
	for (const auto& record : file.records)
	{
		text += "record " + record.mod + " " + record.key + " " + std::string(KindName(record.kind)) + " ";
		text += record.kind == k_ModSdkText ? Escaped(record.text) : std::to_string(record.number);
		text += '\n';
	}
	for (const auto& setting : file.settings)
	{
		text += "setting " + setting.mod + " " + setting.name + " " + std::to_string(setting.value) + "\n";
	}
	for (const auto& component : file.components)
	{
		text += "component " + component.id;
		for (const auto& field : component.fields)
		{
			text += " " + field;
		}
		text += '\n';
		for (const auto& value : component.values)
		{
			text += "value " + component.id + " " + std::to_string(value.object);
			for (const auto number : value.fields)
			{
				text += " " + std::to_string(number);
			}
			text += '\n';
		}
	}
	for (const auto& variant : file.variants)
	{
		text += "variant " + std::to_string(variant.object) + " " + variant.id +
		        (variant.size != 1000 ? " " + std::to_string(variant.size) : std::string {}) + "\n";
	}
	for (const auto& sent : file.sent)
	{
		text += "sent " + std::to_string(sent.object) + " " + sent.mod + " " + (sent.arrived ? "1" : "0") + "\n";
	}
	for (const auto& owner : file.owners)
	{
		text += "owner " + std::to_string(owner.object) + " " + owner.mod + " " + std::to_string(owner.owner) + "\n";
	}
	for (const auto& attached : file.attached)
	{
		text += "attached " + std::to_string(attached.object) + " " + attached.mod + " " + std::to_string(attached.living) +
		        " " + std::to_string(attached.across) + " " + std::to_string(attached.ahead) + "\n";
	}
	if (file.unbuilt.has_value())
	{
		// (written even when none is watched: a file of this form keeps them)
		text += "unbuilt";
		for (const auto object : *file.unbuilt)
		{
			text += " " + std::to_string(object);
		}
		text += "\n";
	}
	for (const auto& stopped : file.stopped)
	{
		text += "stopped " + stopped.mod + " " + std::to_string(stopped.reason) + " " + std::to_string(stopped.turn) + "\n";
	}
	for (const auto& turnLeft : file.turnLeft)
	{
		text += "turn_left " + turnLeft.mod + " " + std::to_string(turnLeft.left) + "\n";
	}
	for (const auto& choice : file.choices)
	{
		// none chosen is written `-`
		text += std::string(choice.slot ? "slot " : "material ") + std::to_string(choice.object) + " " + choice.part + " " +
		        (choice.choice.empty() ? "-" : choice.choice) + "\n";
	}
	return text;
}

std::optional<File> Read(std::string_view text)
{
	File file;
	bool first = true;
	while (!text.empty())
	{
		const auto end = text.find('\n');
		auto line = text.substr(0, end);
		text = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);
		if (!line.empty() && line.back() == '\r')
		{
			line.remove_suffix(1);
		}
		if (first)
		{
			if (line != k_FirstLine)
			{
				return std::nullopt;
			}
			first = false;
			continue;
		}
		if (line.empty())
		{
			continue;
		}
		const auto words = Words(line);
		if (words[0] == "world" && words.size() == 2)
		{
			const auto world = NumberOf<uint64_t>(words[1], 16);
			if (!world.has_value())
			{
				return std::nullopt;
			}
			file.world = *world;
		}
		else if (words[0] == "mod" && words.size() >= 2)
		{
			auto version = Unescaped(After(line, 2));
			if (!version.has_value())
			{
				return std::nullopt;
			}
			file.mods.emplace_back(std::string(words[1]), std::move(*version));
		}
		else if (words[0] == "record" && words.size() >= 5)
		{
			Record record {.mod = std::string(words[1]), .key = std::string(words[2])};
			if (words[3] == "text")
			{
				auto plain = Unescaped(After(line, 4));
				if (!plain.has_value())
				{
					return std::nullopt;
				}
				record.kind = k_ModSdkText;
				record.text = std::move(*plain);
			}
			else
			{
				const auto number = NumberOf<int64_t>(words[4]);
				if (!number.has_value() || words.size() != 5 || (words[3] != "integer" && words[3] != "boolean"))
				{
					return std::nullopt;
				}
				record.kind = words[3] == "boolean" ? k_ModSdkBoolean : k_ModSdkInteger;
				record.number = *number;
			}
			file.records.push_back(std::move(record));
		}
		else if (words[0] == "setting" && words.size() == 4)
		{
			const auto value = NumberOf<int64_t>(words[3]);
			if (!value.has_value())
			{
				return std::nullopt;
			}
			file.settings.push_back({.mod = std::string(words[1]), .name = std::string(words[2]), .value = *value});
		}
		else if (words[0] == "component" && words.size() >= 3)
		{
			Component component {.id = std::string(words[1])};
			for (size_t i = 2; i < words.size(); ++i)
			{
				component.fields.emplace_back(words[i]);
			}
			file.components.push_back(std::move(component));
		}
		else if (words[0] == "value" && words.size() >= 3)
		{
			const auto found = std::ranges::find_if(file.components,
			                                        [&words](const Component& component) { return component.id == words[1]; });
			const auto object = NumberOf<uint32_t>(words[2]);
			if (found == file.components.end() || !object.has_value() || words.size() - 3 != found->fields.size())
			{
				return std::nullopt;
			}
			Component::Value value {.object = *object};
			for (size_t i = 3; i < words.size(); ++i)
			{
				const auto number = NumberOf<int64_t>(words[i]);
				if (!number.has_value())
				{
					return std::nullopt;
				}
				value.fields.push_back(*number);
			}
			found->values.push_back(std::move(value));
		}
		else if ((words[0] == "slot" || words[0] == "material") && words.size() == 4)
		{
			const auto object = NumberOf<uint32_t>(words[1]);
			if (!object.has_value())
			{
				return std::nullopt;
			}
			const bool slot = words[0] == "slot";
			file.choices.push_back({.object = *object,
			                        .slot = slot,
			                        .part = std::string(words[2]),
			                        .choice = slot && words[3] == "-" ? std::string {} : std::string(words[3])});
		}
		else if (words[0] == "variant" && (words.size() == 3 || words.size() == 4))
		{
			const auto object = NumberOf<uint32_t>(words[1]);
			const auto size = words.size() == 4 ? NumberOf<uint32_t>(words[3]) : std::optional<uint32_t>(1000);
			if (!object.has_value() || !size.has_value())
			{
				return std::nullopt;
			}
			file.variants.push_back({.object = *object, .id = std::string(words[2]), .size = *size});
		}
		else if (words[0] == "owner" && words.size() == 4)
		{
			const auto object = NumberOf<uint32_t>(words[1]);
			const auto owner = NumberOf<uint32_t>(words[3]);
			if (!object.has_value() || !owner.has_value())
			{
				return std::nullopt;
			}
			file.owners.push_back({.object = *object, .mod = std::string(words[2]), .owner = *owner});
		}
		else if (words[0] == "attached" && words.size() == 6)
		{
			const auto object = NumberOf<uint32_t>(words[1]);
			const auto living = NumberOf<uint32_t>(words[3]);
			const auto across = NumberOf<int64_t>(words[4]);
			const auto ahead = NumberOf<int64_t>(words[5]);
			if (!object.has_value() || !living.has_value() || !across.has_value() || !ahead.has_value())
			{
				return std::nullopt;
			}
			file.attached.push_back(
			    {.object = *object, .mod = std::string(words[2]), .living = *living, .across = *across, .ahead = *ahead});
		}
		else if (words[0] == "unbuilt" && !file.unbuilt.has_value())
		{
			file.unbuilt.emplace();
			for (size_t w = 1; w < words.size(); ++w)
			{
				const auto object = NumberOf<uint32_t>(words[w]);
				if (!object.has_value())
				{
					return std::nullopt;
				}
				file.unbuilt->push_back(*object);
			}
		}
		else if (words[0] == "stopped" && words.size() == 4)
		{
			const auto reason = NumberOf<int>(words[2]);
			const auto turn = NumberOf<uint32_t>(words[3]);
			if (!reason.has_value() || !turn.has_value())
			{
				return std::nullopt;
			}
			file.stopped.push_back({.mod = std::string(words[1]), .reason = *reason, .turn = *turn});
		}
		else if (words[0] == "turn_left" && words.size() == 3)
		{
			const auto left = NumberOf<int64_t>(words[2]);
			if (!left.has_value())
			{
				return std::nullopt;
			}
			file.turnLeft.push_back({.mod = std::string(words[1]), .left = *left});
		}
		else if (words[0] == "sent" && words.size() == 4 && (words[3] == "0" || words[3] == "1"))
		{
			const auto object = NumberOf<uint32_t>(words[1]);
			if (!object.has_value())
			{
				return std::nullopt;
			}
			file.sent.push_back({.object = *object, .mod = std::string(words[2]), .arrived = words[3] == "1"});
		}
		else
		{
			return std::nullopt;
		}
	}
	if (first)
	{
		return std::nullopt;
	}
	return file;
}

std::vector<ModEntry> SavedMods(std::optional<std::string_view> sideFile, uint64_t worldHash)
{
	if (!sideFile.has_value())
	{
		return {};
	}
	auto file = Read(*sideFile);
	if (!file.has_value() || file->world != worldHash)
	{
		return {};
	}
	return std::move(file->mods);
}

std::vector<std::string> ModListDifferences(std::vector<ModEntry> saved, std::vector<ModEntry> running)
{
	std::ranges::sort(saved);
	std::ranges::sort(running);
	std::vector<std::string> lines;
	auto old = saved.begin();
	auto now = running.begin();
	while (old != saved.end() || now != running.end())
	{
		if (now == running.end() || (old != saved.end() && old->first < now->first))
		{
			lines.push_back("missing: " + old->first + " " + old->second);
			++old;
		}
		else if (old == saved.end() || now->first < old->first)
		{
			lines.push_back("added: " + now->first + " " + now->second);
			++now;
		}
		else
		{
			if (old->second != now->second)
			{
				lines.push_back("changed: " + old->first + " " + old->second + " -> " + now->second);
			}
			++old;
			++now;
		}
	}
	return lines;
}

} // namespace openblack::mod_state
