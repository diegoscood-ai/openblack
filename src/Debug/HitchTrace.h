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

#include <string>
#include <string_view>

/// (debug, OPENBLACK_HITCH_TRACE=1) A drawn frame whose renderer frame took long told with its parts' times and what
/// changed in it: the resources bgfx holds made or let go since the last frame, its draws, its transient bytes and its
/// memory. Off by default; it reads only bgfx's statistics and the frame's own timing. Pure: values only.
namespace openblack::debug::hitch_trace
{
/// A frame over this many milliseconds in the renderer's frame, all its parts, is told
constexpr double k_HitchMs = 100.0;

/// The renderer frame's parts, in their order (ms): the opaque alpha pass submitted, the kept frame submitted with its
/// read-backs, bgfx::frame, and what ends the frame (the shaders', the shots' and the targets' frame ends)
struct Parts
{
	double opaqueAlpha {0.0};
	double shownFrame {0.0};
	double bgfxFrame {0.0};
	double frameEnded {0.0};
};

/// The whole renderer frame: its parts' sum
[[nodiscard]] constexpr double Total(const Parts& parts) noexcept
{
	return parts.opaqueAlpha + parts.shownFrame + parts.bgfxFrame + parts.frameEnded;
}

/// What a frame's bgfx statistics hold that the line tells (bgfx::Stats' counts)
struct Counts
{
	int64_t shaders {0};
	int64_t programs {0};
	int64_t textures {0};
	int64_t vertexBuffers {0};
	int64_t indexBuffers {0};
	int64_t dynamicVertexBuffers {0};
	int64_t dynamicIndexBuffers {0};
	int64_t frameBuffers {0};
	int64_t uniforms {0};
	int64_t vertexLayouts {0};
	int64_t textureMemory {0};
	int64_t targetMemory {0};
	int64_t draws {0};
	int64_t transientVertices {0};
	int64_t transientIndices {0};
};

/// The line of a slow frame: its number, its time since the first drawn frame, the renderer, the renderer frame's
/// time and each of its parts', how long the main thread waited for the render thread, then each count's change since
/// the last frame (made + / let go -) and the frame's own draws and transient bytes
[[nodiscard]] std::string Line(uint32_t frame, double secondsSinceFirst, std::string_view renderer, const Parts& parts,
                               double waitMs, const Counts& last, const Counts& now);
} // namespace openblack::debug::hitch_trace
