/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <limits>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ModMemory.h"

using namespace openblack;
using namespace openblack::mod_memory;

TEST(ModMemory, TheRowsGiveTheProcessTheGpuTheBuffersAndEachModsShare)
{
	constexpr uint64_t k_Mb = 1024 * 1024;
	memory_stats::Sample now {.workingSet = 800 * k_Mb,
	                          .privateBytes = 700 * k_Mb,
	                          .gpuUsed = -std::numeric_limits<int64_t>::max(),
	                          .textures = 200 * k_Mb,
	                          .renderTargets = 64 * k_Mb,
	                          .hasProcess = true,
	                          .vertexBuffers = 10,
	                          .indexBuffers = 9,
	                          .dynamicVertexBuffers = 3,
	                          .dynamicIndexBuffers = 2,
	                          .maxVertexBuffers = 4096,
	                          .maxIndexBuffers = 4096,
	                          .maxDynamicVertexBuffers = 4096,
	                          .maxDynamicIndexBuffers = 4096,
	                          .landLodKept = 12,
	                          .landLodPeak = 40};
	auto before = now;
	before.workingSet = 900 * k_Mb;
	before.textures = 100 * k_Mb;
	const auto peak = PeakOf(before, now);
	EXPECT_EQ(peak.workingSet, 900 * k_Mb);
	EXPECT_EQ(peak.textures, static_cast<int64_t>(200 * k_Mb));
	EXPECT_EQ(peak.landLodPeak, 40u);
	// the plants' buffers: two chunks of 65536 row sets of 64 bytes
	EXPECT_EQ(PlantBufferBytes(2, 65536, 64), 8 * k_Mb);
	const std::vector<ModUse> mods = {{.id = "serapeum_library", .bytes = 8 * k_Mb, .what = "the plants' shared buffers"},
	                                  {.id = "new_animals"}};
	EXPECT_EQ(Rows(now, peak, mods),
	          (std::vector<std::string> {"RAM: working set 800.0 MB (peak 900.0 MB), private 700.0 MB (peak 700.0 MB)",
	                                     "VRAM: textures 200.0 MB (peak 200.0 MB), targets 64.0 MB (peak 64.0 MB)",
	                                     "GPU: n/a of n/a", "Static buffers: 10 / 4096 vertex, 9 / 4096 index",
	                                     "Dynamic buffers: 3 / 4096 vertex, 2 / 4096 index, land LOD kept 12, peak 40",
	                                     "serapeum_library: 8.0 MB (the plants' shared buffers)", "new_animals: -"}));
	// another platform: no process part
	now.hasProcess = false;
	EXPECT_EQ(Rows(now, now, {}).front(), "RAM: n/a");
	EXPECT_EQ(LogLine("at exit", std::vector<std::string> {"a", "b"}), "Mods: memory at exit: a; b");
}

TEST(ModMemory, TheTrackerSamplesOnceASecondAndKeepsThePeakSinceTheLandLoaded)
{
	Tracker tracker;
	EXPECT_TRUE(tracker.Due(0.0));
	tracker.Sampled({.workingSet = 5}, {}, 10.0);
	EXPECT_FALSE(tracker.Due(10.5));
	EXPECT_TRUE(tracker.Due(11.0));
	tracker.Sampled({.workingSet = 3}, {}, 11.0);
	EXPECT_EQ(tracker.peak.workingSet, 5u);
	tracker.framesSinceLand = 42;
	tracker.LandLoaded();
	EXPECT_EQ(tracker.framesSinceLand, 0u);
	EXPECT_EQ(tracker.peak.workingSet, 3u);
}
