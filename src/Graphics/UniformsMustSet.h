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

#include <array>
#include <string_view>
#include <vector>

/// (openblack engine) The uniforms a shader program must set before it draws when it has them: the shaders read a
/// default for them that is right on the original's maps alone (u_landCellsSide, land_light.sh: unset, 32 blocks a side
/// and 544 copies), so a program that forgot one would draw a bigger land wrong with no other sign. Each program
/// watches those it has, and the first draw without one set is told. Pure
namespace openblack::graphics::uniforms_must_set
{

/// The uniforms watched, by their names in the shaders
inline constexpr std::array<std::string_view, 1> k_Names {"u_landCellsSide"};

class Watch
{
public:
	/// A uniform the program has, at its making: watched when it is one of k_Names
	void Has(std::string_view name, uint32_t handle);
	/// A uniform set for a draw
	void Set(uint32_t handle) noexcept
	{
		for (auto& entry : _entries)
		{
			entry.set = entry.set || entry.handle == handle;
		}
	}
	/// At a draw: `tell` each watched uniform never set, once each
	template <typename Tell>
	void TellUnset(Tell&& tell)
	{
		for (auto& entry : _entries)
		{
			if (!entry.set && !entry.told)
			{
				entry.told = true;
				tell(entry.name);
			}
		}
	}
	/// How many it watches
	[[nodiscard]] size_t Watched() const noexcept { return _entries.size(); }

private:
	struct Entry
	{
		std::string_view name;
		uint32_t handle {0};
		bool set {false};
		bool told {false};
	};
	std::vector<Entry> _entries;
};

inline void Watch::Has(std::string_view name, uint32_t handle)
{
	for (const auto watched : k_Names)
	{
		if (watched == name)
		{
			_entries.push_back({.name = watched, .handle = handle});
		}
	}
}

} // namespace openblack::graphics::uniforms_must_set
