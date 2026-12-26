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
#include <optional>
#include <utility>
#include <vector>

#include "Graphics/InstanceUpload.h"

/// (openblack engine) The rows the next instance upload needs to test (docs/wiki/rendering/object-draw-list.md): given by
/// a write of the changed rows alone for the layout it wrote into, and taken once by the upload, which tests every row
/// when none were given or they were given for another layout (a re-layout since moved the rows)
namespace openblack::graphics::upload_tested
{

class Tested
{
public:
	/// The runs a write of the changed rows alone wrote, in the layout `layout`
	void Give(std::vector<instance_upload::Run> runs, uint64_t layout)
	{
		_runs = std::move(runs);
		_layout = layout;
	}
	/// Nothing given any more (a write that failed, a layout made again)
	void Drop() { _layout.reset(); }
	/// The runs to test in the layout `layout` of `count` rows, taken once: those given for it, else every row
	[[nodiscard]] std::vector<instance_upload::Run> Take(uint64_t layout, uint32_t count)
	{
		const bool given = _layout.has_value() && *_layout == layout;
		_layout.reset();
		if (!given)
		{
			return {{.first = 0, .count = count}};
		}
		return std::move(_runs);
	}

private:
	std::vector<instance_upload::Run> _runs;
	std::optional<uint64_t> _layout;
};

} // namespace openblack::graphics::upload_tested
