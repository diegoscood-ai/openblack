/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// src/Debug/HitchTrace.h: the line a slow renderer frame is told with.

#include <gtest/gtest.h>

#include "Debug/HitchTrace.h"

using namespace openblack::debug;

// Each count told as its change since the last frame, signed; the memory in KB; the frame's own draws and transient
// bytes as they are
TEST(HitchTrace, ASlowFramesLineTellsEachCountsChange)
{
	hitch_trace::Counts last {.shaders = 10, .programs = 5, .textures = 100, .textureMemory = 4096 * 1024};
	hitch_trace::Counts now = last;
	// 3 programs made (5 -> 8), 2 textures let go (100 -> 98), 1 MB more texture memory (4096 KB -> 5120 KB)
	now.programs = 8;
	now.textures = 98;
	now.textureMemory = 5120 * 1024;
	now.draws = 1500;
	now.transientVertices = 480 * 1024;
	// parts 2 + 3 + 440 + 5 = 450 ms in all
	const hitch_trace::Parts parts {.opaqueAlpha = 2.0, .shownFrame = 3.0, .bgfxFrame = 440.0, .frameEnded = 5.0};
	EXPECT_EQ(hitch_trace::Total(parts), 450.0);
	const auto line = hitch_trace::Line(120, 1.5, "Vulkan", parts, 430.0, last, now);
	EXPECT_NE(line.find("frame 120 (1.50 s after the first), Vulkan: renderer frame 450.0 ms (opaque alpha 2.0, kept "
	                    "frame 3.0, bgfx::frame 440.0, frame ends 5.0)"),
	          std::string::npos)
	    << line;
	EXPECT_NE(line.find("waited for the render thread 430.0 ms"), std::string::npos) << line;
	EXPECT_NE(line.find("shaders +0, programs +3, textures -2"), std::string::npos) << line;
	EXPECT_NE(line.find("texture memory +1024 KB"), std::string::npos) << line;
	EXPECT_NE(line.find("draws 1500, transient vertices 480 KB"), std::string::npos) << line;
}
