/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <algorithm>
#include <map>
#include <optional>
#include <utility>
#include <vector>

/// (mods) The things the mods gave an owner (sdk.world.set_owner), by owner, each owner's in creation order, so that
/// sdk.world.owned_by reads its answer alone rather than every owned thing of the land. Pure: the host keeps it with
/// its own writes of an owner and the going of every owner's mark (a thing destroyed, a land cleared), and says, as a
/// guard, which things still hold theirs as it reads
namespace openblack::mod_owned
{

/// A thing's creation key (ecs::object_index::CreationKey: its creation index, none last, then its handle)
using Key = std::pair<int64_t, uint32_t>;

class Index
{
public:
	/// The thing's owner is now `owner`, or none; `key` its creation key
	void Set(uint32_t thing, Key key, std::optional<uint32_t> owner)
	{
		if (const auto was = _ownerOf.find(thing); was != _ownerOf.end())
		{
			Drop(was->second, thing);
			_ownerOf.erase(was);
		}
		if (!owner.has_value())
		{
			return;
		}
		auto& things = _byOwner[*owner];
		const std::pair entry {key, thing};
		things.insert(std::ranges::lower_bound(things, entry), entry);
		_ownerOf.emplace(thing, *owner);
	}

	/// The owner's things in creation order, those for which `holds(thing)` is false (gone with their land, destroyed)
	/// let go of on the way
	template <typename Holds>
	[[nodiscard]] std::vector<uint32_t> Of(uint32_t owner, Holds&& holds)
	{
		std::vector<uint32_t> out;
		const auto found = _byOwner.find(owner);
		if (found == _byOwner.end())
		{
			return out;
		}
		auto& things = found->second;
		std::erase_if(things, [&](const std::pair<Key, uint32_t>& entry) {
			if (holds(entry.second))
			{
				out.push_back(entry.second);
				return false;
			}
			_ownerOf.erase(entry.second);
			return true;
		});
		if (things.empty())
		{
			_byOwner.erase(found);
		}
		return out;
	}

	/// A land cleared: none kept
	void Clear()
	{
		_byOwner.clear();
		_ownerOf.clear();
	}

	/// The things kept, for the SDK probe
	[[nodiscard]] size_t Size() const { return _ownerOf.size(); }

private:
	void Drop(uint32_t owner, uint32_t thing)
	{
		const auto found = _byOwner.find(owner);
		if (found == _byOwner.end())
		{
			return;
		}
		std::erase_if(found->second, [thing](const std::pair<Key, uint32_t>& entry) { return entry.second == thing; });
		if (found->second.empty())
		{
			_byOwner.erase(found);
		}
	}

	std::map<uint32_t, std::vector<std::pair<Key, uint32_t>>> _byOwner;
	std::map<uint32_t, uint32_t> _ownerOf;
};

} // namespace openblack::mod_owned
