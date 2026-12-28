/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "HitchTrace.h"

#include <fmt/format.h>

namespace openblack::debug::hitch_trace
{

std::string Line(uint32_t frame, double secondsSinceFirst, std::string_view renderer, const Parts& parts, double waitMs,
                 const Counts& last, const Counts& now)
{
	const auto change = [](int64_t was, int64_t is) { return fmt::format("{:+}", is - was); };
	return fmt::format(
	    "Hitch: frame {} ({:.2f} s after the first), {}: renderer frame {:.1f} ms (opaque alpha {:.1f}, kept frame "
	    "{:.1f}, bgfx::frame {:.1f}, frame ends {:.1f}), waited for the render thread {:.1f} ms; "
	    "made or let go: shaders {}, programs {}, textures {}, vertex buffers {}, index buffers {}, dynamic vertex "
	    "buffers {}, dynamic index buffers {}, frame buffers {}, uniforms {}, vertex layouts {}, texture memory {} KB, "
	    "target memory {} KB; draws {}, transient vertices {} KB, indices {} KB",
	    frame, secondsSinceFirst, renderer, Total(parts), parts.opaqueAlpha, parts.shownFrame, parts.bgfxFrame,
	    parts.frameEnded, waitMs, change(last.shaders, now.shaders), change(last.programs, now.programs),
	    change(last.textures, now.textures), change(last.vertexBuffers, now.vertexBuffers),
	    change(last.indexBuffers, now.indexBuffers), change(last.dynamicVertexBuffers, now.dynamicVertexBuffers),
	    change(last.dynamicIndexBuffers, now.dynamicIndexBuffers), change(last.frameBuffers, now.frameBuffers),
	    change(last.uniforms, now.uniforms), change(last.vertexLayouts, now.vertexLayouts),
	    change(last.textureMemory / 1024, now.textureMemory / 1024), change(last.targetMemory / 1024, now.targetMemory / 1024),
	    now.draws, now.transientVertices / 1024, now.transientIndices / 1024);
}

} // namespace openblack::debug::hitch_trace
