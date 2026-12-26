/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ObjectPanel.h"

#include <algorithm>

namespace openblack::gui::object_panel
{

std::vector<std::u16string> GroupsOf(std::span<const Item> items)
{
	std::vector<std::u16string> groups;
	for (const auto& item : items)
	{
		if (!item.group.empty() && std::ranges::find(groups, item.group) == groups.end())
		{
			groups.push_back(item.group);
		}
	}
	return groups;
}

namespace
{
/// A letter in lower case: A to Z and the Latin-1 capitals (but the multiplication sign); others as they are
char16_t Lower(char16_t c)
{
	if ((c >= u'A' && c <= u'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7))
	{
		return static_cast<char16_t>(c + 0x20);
	}
	return c;
}
} // namespace

bool Matches(std::u16string_view label, std::u16string_view search)
{
	if (search.empty())
	{
		return true;
	}
	if (search.size() > label.size())
	{
		return false;
	}
	for (size_t at = 0; at + search.size() <= label.size(); ++at)
	{
		if (std::ranges::equal(label.substr(at, search.size()), search,
		                       [](char16_t a, char16_t b) { return Lower(a) == Lower(b); }))
		{
			return true;
		}
	}
	return false;
}

std::vector<Row> RowsOf(std::span<const Item> items, const std::vector<bool>& folded, std::u16string_view search)
{
	std::vector<Row> rows;
	for (size_t i = 0; i < items.size(); ++i)
	{
		if (items[i].group.empty() && Matches(items[i].label, search))
		{
			rows.push_back({.index = i});
		}
	}
	const auto groups = GroupsOf(items);
	for (size_t group = 0; group < groups.size(); ++group)
	{
		std::vector<Row> under;
		for (size_t i = 0; i < items.size(); ++i)
		{
			if (items[i].group == groups[group] && Matches(items[i].label, search))
			{
				under.push_back({.index = i});
			}
		}
		if (!search.empty() && under.empty())
		{
			continue;
		}
		rows.push_back({.header = true, .index = group});
		if (search.empty() && group < folded.size() && folded[group])
		{
			continue;
		}
		rows.insert(rows.end(), under.begin(), under.end());
	}
	return rows;
}

GroupSwitch GroupSwitchOf(const std::vector<bool>& on)
{
	const auto count = std::ranges::count(on, true);
	return count == 0 ? GroupSwitch::Off : static_cast<size_t>(count) == on.size() ? GroupSwitch::On : GroupSwitch::Mixed;
}

std::vector<Placed> Place(std::span<const Row> rows, size_t first, int top, int bottom)
{
	std::vector<Placed> placed;
	int at = top;
	for (size_t row = first; row < rows.size(); ++row)
	{
		const int height = rows[row].header ? k_HeaderHeight : k_ItemHeight;
		if (at + height > bottom)
		{
			break;
		}
		placed.push_back({.row = row, .top = at});
		at += height;
	}
	return placed;
}

size_t LastFirst(std::span<const Row> rows, int top, int bottom)
{
	int room = bottom - top;
	size_t first = rows.size();
	while (first > 0)
	{
		const int height = rows[first - 1].header ? k_HeaderHeight : k_ItemHeight;
		if (height > room)
		{
			break;
		}
		room -= height;
		--first;
	}
	return first;
}

size_t FrameAt(std::span<const uint32_t> delays, uint64_t milliseconds)
{
	if (delays.empty())
	{
		return 0;
	}
	constexpr uint32_t k_DefaultDelay = 100;
	const auto delayOf = [](uint32_t delay) { return delay == 0 ? k_DefaultDelay : delay; };
	uint64_t loop = 0;
	for (const auto delay : delays)
	{
		loop += delayOf(delay);
	}
	auto at = milliseconds % loop;
	for (size_t frame = 0; frame < delays.size(); ++frame)
	{
		if (at < delayOf(delays[frame]))
		{
			return frame;
		}
		at -= delayOf(delays[frame]);
	}
	return delays.size() - 1;
}

std::vector<uint8_t> CropFrame(std::span<const uint8_t> atlas, uint32_t atlasWidth, uint32_t frameWidth, uint32_t frameHeight,
                               uint32_t columns, size_t frame)
{
	if (columns == 0 || frameWidth == 0 || frameHeight == 0)
	{
		return {};
	}
	const size_t left = (frame % columns) * frameWidth;
	const size_t top = (frame / columns) * frameHeight;
	const size_t rowBytes = static_cast<size_t>(atlasWidth) * 4;
	if (left + frameWidth > atlasWidth || (top + frameHeight) * rowBytes > atlas.size())
	{
		return {};
	}
	std::vector<uint8_t> out;
	out.reserve(static_cast<size_t>(frameWidth) * frameHeight * 4);
	for (size_t y = top; y < top + frameHeight; ++y)
	{
		const auto row = atlas.subspan((y * rowBytes) + (left * 4), static_cast<size_t>(frameWidth) * 4);
		out.insert(out.end(), row.begin(), row.end());
	}
	return out;
}

} // namespace openblack::gui::object_panel
