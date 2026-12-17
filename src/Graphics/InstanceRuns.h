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

#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

// A range of instance rows drawn as one batch per run of rows that are drawn, so that rows left out of a frame split
// the batch instead of being drawn. Pure: values only.
namespace openblack::graphics::instance_runs
{

/// A run of consecutive drawn rows: the first row and how many
struct Run
{
	uint32_t offset;
	uint32_t count;

	[[nodiscard]] bool operator==(const Run&) const = default;
};

/// The runs of drawn rows in [offset, offset + count), in order. `drawn` holds a byte per row from row 0, 0 for a row
/// left out; a row at or past its end is drawn, so an empty mask gives the whole range as one run (none for an empty
/// range)
[[nodiscard]] std::vector<Run> Runs(std::span<const uint8_t> drawn, uint32_t offset, uint32_t count);

/// The runs in [offset, offset + count) of the rows `kept` keeps, in order (the rows the distance bands draw one way)
template <typename Kept>
[[nodiscard]] std::vector<Run> RunsOf(uint32_t offset, uint32_t count, Kept&& kept)
{
	std::vector<Run> runs;
	for (uint32_t row = offset; row < offset + count; ++row)
	{
		if (!kept(row))
		{
			continue;
		}
		if (!runs.empty() && runs.back().offset + runs.back().count == row)
		{
			++runs.back().count;
		}
		else
		{
			runs.push_back({row, 1});
		}
	}
	return runs;
}

/// A part of a run drawn as one batch, with the ALPHAREF its draw forces (none for the plain rows)
struct Part
{
	uint32_t offset;
	uint32_t count;
	std::optional<uint8_t> forcedAlphaRef;

	[[nodiscard]] bool operator==(const Part&) const = default;
};

/// A run split so that every row with a forced ALPHAREF (row -> the ALPHAREF) is a part of its own and the rows between
/// them stay together, in order; with no such row the run is one part
[[nodiscard]] std::vector<Part> Split(Run run, const std::unordered_map<uint32_t, uint8_t>& forcedAlphaRefs);

} // namespace openblack::graphics::instance_runs
