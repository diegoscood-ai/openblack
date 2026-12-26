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
#include "ModSdkProbe.h"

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

// The SDK probe's lines: the host's and the native side's, then one a mod, each saying when
TEST(ModMemory, TheSdkProbeLogsTheHostTheNativeSideAndEachMod)
{
	openblack::ecs::systems::SdkProbe probe {.queuedEvents = 2, .unbuilt = 1, .sent = 4, .deadThingAsks = 7};
	probe.mods.emplace_back("plants", ModLoaderModProbe {.luaKiB = 12.5,
	                                                     .registryEntries = 9,
	                                                     .turnHooks = 2,
	                                                     .nthTurnHooks = 1,
	                                                     .eventHooks = 3,
	                                                     .loadSteps = 1,
	                                                     .recordKeys = 5,
	                                                     .lastTurnInstructions = 3000,
	                                                     .peakTurnInstructions = 9000});
	const openblack::mod_sdk_probe::NativeCounts native {.meshes = 40, .textures = 70, .bgfxTextures = 120};
	const auto lines = openblack::mod_sdk_probe::LogLines("land 3", probe, native);
	ASSERT_EQ(lines.size(), 3u);
	for (const auto& line : lines)
	{
		EXPECT_TRUE(line.starts_with("Mods: probe (land 3): ")) << line;
	}
	EXPECT_NE(lines[0].find("events queued 2, unbuilt watched 1"), std::string::npos) << lines[0];
	EXPECT_NE(lines[0].find("sent 4"), std::string::npos) << lines[0];
	EXPECT_NE(lines[0].find("handles of things gone asked 7"), std::string::npos) << lines[0];
	EXPECT_NE(lines[1].find("meshes 40, textures 70, sounds 0; bgfx: textures 120"), std::string::npos) << lines[1];
	EXPECT_EQ(lines[2], "Mods: probe (land 3): plants: Lua 12.5 KiB, registry 9, turn hooks 2 (1 every nth), event "
	                    "handlers 3, load steps 1, record keys 5, turn instructions 3000 (peak 9000)");
}

TEST(ModMemory, TheSdkProbeNamesTheMeshesMadeAndCountsTheOnesGoneSinceTheLastProbe)
{
	const std::vector<uint32_t> before {3, 5, 9};
	const std::vector<uint32_t> now {3, 7, 9, 11};
	const auto changes = openblack::mod_sdk_probe::ChangedMeshes(before, now);
	EXPECT_EQ(changes.added, (std::vector<uint32_t> {7, 11}));
	EXPECT_EQ(changes.gone, (std::vector<uint32_t> {5}));
	const std::vector<std::string> names {"temple/exterior/12", "misc/Eyes/e1"};
	EXPECT_EQ(openblack::mod_sdk_probe::MeshesLine("land 2", names, 1),
	          "Mods: probe meshes (land 2): new since the last probe 2: temple/exterior/12, misc/Eyes/e1; gone 1");
	EXPECT_EQ(openblack::mod_sdk_probe::MeshesLine("land 3", {}, 0),
	          "Mods: probe meshes (land 3): new since the last probe 0; gone 0");
	std::vector<std::string> many(openblack::mod_sdk_probe::k_MeshNamesShown + 2, "m");
	const auto line = openblack::mod_sdk_probe::MeshesLine("land 4", many, 0);
	EXPECT_TRUE(line.ends_with(", m and 2 more; gone 0")) << line;
}
