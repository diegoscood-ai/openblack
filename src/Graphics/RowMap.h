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

#include <algorithm>
#include <initializer_list>
#include <utility>
#include <vector>

namespace openblack::graphics
{

/// (openblack engine) A few drawn rows' values by the row's instance index: a vector kept sorted by index, so its
/// lookups need no hash and a walk over it goes by index, whatever order its entries came in
template <typename T>
class RowMap
{
public:
	using value_type = std::pair<uint32_t, T>;
	using const_iterator = typename std::vector<value_type>::const_iterator;

	RowMap() = default;
	RowMap(std::initializer_list<value_type> entries)
	{
		for (const auto& [row, value] : entries)
		{
			insert_or_assign(row, value);
		}
	}

	void insert_or_assign(uint32_t row, const T& value)
	{
		const auto at = LowerBound(row);
		if (at != _entries.end() && at->first == row)
		{
			at->second = value;
			return;
		}
		_entries.insert(at, {row, value});
	}
	/// Entries added in any order, to be sorted at once by Seal (many at once: one sort, not one insert each); until then
	/// the map is not looked up
	void Append(uint32_t row, const T& value) { _entries.emplace_back(row, value); }
	/// The appended entries sorted by index; of a row appended more than once, the last appended is kept
	void Seal()
	{
		std::ranges::stable_sort(_entries, {}, &value_type::first);
		// the last of each run of the same row
		size_t out = 0;
		for (size_t i = 0; i < _entries.size(); ++i)
		{
			if (i + 1 < _entries.size() && _entries[i + 1].first == _entries[i].first)
			{
				continue;
			}
			_entries[out++] = std::move(_entries[i]);
		}
		_entries.resize(out);
	}
	/// Some rows' entries taken out (`removed`) and new ones put in (`added`, a row's last one kept), in one pass over
	/// the map; an added row replaces its kept entry. With neither, nothing is done and false is given
	bool Patch(std::vector<uint32_t> removed, std::vector<value_type> added)
	{
		if (removed.empty() && added.empty())
		{
			return false;
		}
		std::ranges::sort(removed);
		RowMap patch;
		patch._entries = std::move(added);
		patch.Seal();
		std::vector<value_type> merged;
		merged.reserve(_entries.size() + patch._entries.size());
		auto next = patch._entries.begin();
		for (auto& entry : _entries)
		{
			for (; next != patch._entries.end() && next->first < entry.first; ++next)
			{
				merged.push_back(std::move(*next));
			}
			if (next != patch._entries.end() && next->first == entry.first)
			{
				merged.push_back(std::move(*next));
				++next;
				continue;
			}
			if (!std::ranges::binary_search(removed, entry.first))
			{
				merged.push_back(std::move(entry));
			}
		}
		for (; next != patch._entries.end(); ++next)
		{
			merged.push_back(std::move(*next));
		}
		_entries = std::move(merged);
		return true;
	}
	void erase(uint32_t row)
	{
		if (const auto at = LowerBound(row); at != _entries.end() && at->first == row)
		{
			_entries.erase(at);
		}
	}
	void clear() noexcept { _entries.clear(); }
	void swap(RowMap& other) noexcept { _entries.swap(other._entries); }

	[[nodiscard]] const_iterator find(uint32_t row) const
	{
		const auto at = std::ranges::lower_bound(_entries, row, {}, &value_type::first);
		return at != _entries.end() && at->first == row ? at : _entries.end();
	}
	[[nodiscard]] bool contains(uint32_t row) const { return find(row) != _entries.end(); }
	[[nodiscard]] bool empty() const noexcept { return _entries.empty(); }
	[[nodiscard]] size_t size() const noexcept { return _entries.size(); }
	[[nodiscard]] const_iterator begin() const noexcept { return _entries.begin(); }
	[[nodiscard]] const_iterator end() const noexcept { return _entries.end(); }

private:
	[[nodiscard]] typename std::vector<value_type>::iterator LowerBound(uint32_t row)
	{
		return std::ranges::lower_bound(_entries, row, {}, &value_type::first);
	}

	std::vector<value_type> _entries;
};

} // namespace openblack::graphics
