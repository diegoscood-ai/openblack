/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "AssetsCore.h"

#include <charconv>

#include <algorithm>

using namespace openblack;

namespace
{
constexpr std::string_view k_VersionLine = "# serapeum_library catalog ";

std::vector<std::string_view> Fields(std::string_view line)
{
	std::vector<std::string_view> fields;
	while (true)
	{
		const auto tab = line.find('\t');
		fields.push_back(line.substr(0, tab));
		if (tab == std::string_view::npos)
		{
			return fields;
		}
		line = line.substr(tab + 1);
	}
}

template <typename T>
T NumberOf(std::string_view text)
{
	T value {};
	std::from_chars(text.data(), text.data() + text.size(), value);
	return value;
}
} // namespace

std::string assets_core::CatalogText(std::span<const CatalogEntry> entries)
{
	std::string text = std::string(k_VersionLine) + std::to_string(k_CatalogVersion) + "\n";
	text += "name\tsha1\tindex\tkind\tsize\tmtime\n";
	for (const auto& entry : entries)
	{
		text += entry.name + "\t" + entry.key + "\t" + std::to_string(entry.index) + "\t" + entry.kind + "\t" +
		        std::to_string(entry.size) + "\t" + std::to_string(entry.mtime) + "\n";
	}
	return text;
}

assets_core::Catalog assets_core::ParseCatalog(std::string_view text)
{
	Catalog catalog;
	while (!text.empty())
	{
		const auto end = text.find('\n');
		auto line = text.substr(0, end);
		text = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);
		if (!line.empty() && line.back() == '\r')
		{
			line.remove_suffix(1);
		}
		if (line.starts_with(k_VersionLine))
		{
			catalog.version = NumberOf<int>(line.substr(k_VersionLine.size()));
			continue;
		}
		const auto fields = Fields(line);
		if (fields.size() < 4 || fields[0] == "name")
		{
			continue;
		}
		CatalogEntry entry {.name = std::string(fields[0]),
		                    .key = std::string(fields[1]),
		                    .index = NumberOf<size_t>(fields[2]),
		                    .kind = std::string(fields[3])};
		if (fields.size() >= 6)
		{
			entry.size = NumberOf<uint64_t>(fields[4]);
			entry.mtime = NumberOf<int64_t>(fields[5]);
		}
		catalog.entries.push_back(std::move(entry));
	}
	return catalog;
}

assets_core::ExportPlan assets_core::PlanExport(std::span<const std::string> names, const std::optional<Catalog>& catalog,
                                                std::span<const std::string> present)
{
	ExportPlan plan;
	if (catalog.has_value() && catalog->version >= k_CatalogVersion)
	{
		return plan;
	}
	for (const auto& name : names)
	{
		// never over a file that is there in any case, and each name once
		const auto same = [&name](const std::string& other) { return SameFileName(other, name); };
		if (std::ranges::none_of(present, same) && std::ranges::none_of(plan.files, same))
		{
			plan.files.push_back(name);
		}
	}
	plan.catalog = true;
	return plan;
}

bool assets_core::SameFileName(std::string_view a, std::string_view b) noexcept
{
	const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
	return a.size() == b.size() && std::ranges::equal(a, b, {}, lower, lower);
}

assets_core::Use assets_core::CheckFile(const CatalogEntry& entry, const FileStat& stat,
                                        const std::function<std::string()>& hashOf)
{
	if (stat.size == entry.size && stat.mtime == entry.mtime)
	{
		return Use::Original;
	}
	return hashOf() == entry.key ? Use::OriginalNewStat : Use::Replacement;
}

std::optional<assets_core::FileStat> assets_core::StatToKeep(const CatalogEntry* kept, bool exportedNow,
                                                             const std::optional<FileStat>& stat)
{
	if (kept != nullptr)
	{
		return FileStat {.size = kept->size, .mtime = kept->mtime};
	}
	if (exportedNow)
	{
		return stat;
	}
	return std::nullopt;
}

assets_core::Size assets_core::ScaledToCap(uint32_t width, uint32_t height, uint32_t cap)
{
	Size size {.width = width, .height = height};
	while (cap > 0 && (size.width > cap || size.height > cap))
	{
		size.width = std::max(size.width / 2, 1U);
		size.height = std::max(size.height / 2, 1U);
	}
	return size;
}
