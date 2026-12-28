/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <algorithm>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <zlib.h>

#include "ModHabitatFile.h"
#include "support/HabitatSample.h"

using namespace openblack::mod_habitat;

namespace
{
constexpr size_t k_Plane = static_cast<size_t>(k_HabitatSide) * static_cast<size_t>(k_HabitatSide);

/// A habitat file as BW Land Studio writes it: the header, the channels' table, one zlib stream of the planes
std::vector<uint8_t> FileOf(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& channels, uint16_t version = 1,
                            uint16_t side = k_HabitatSide)
{
	std::vector<uint8_t> bytes {'B', 'W', 'H', 'B'};
	const auto u16 = [&bytes](uint16_t v) {
		bytes.push_back(static_cast<uint8_t>(v & 0xFFU));
		bytes.push_back(static_cast<uint8_t>(v >> 8U));
	};
	u16(version);
	u16(side);
	u16(side);
	bytes.push_back(static_cast<uint8_t>(channels.size()));
	std::vector<uint8_t> planes;
	for (const auto& [id, plane] : channels)
	{
		bytes.insert(bytes.end(), id.begin(), id.end());
		bytes.push_back(0);
		planes.insert(planes.end(), plane.begin(), plane.end());
	}
	uLongf size = compressBound(static_cast<uLong>(planes.size()));
	std::vector<uint8_t> deflated(size);
	compress(deflated.data(), &size, planes.data(), static_cast<uLong>(planes.size()));
	deflated.resize(size);
	bytes.insert(bytes.end(), deflated.begin(), deflated.end());
	return bytes;
}

size_t At(int x, int z)
{
	return static_cast<size_t>(x + (z * k_HabitatSide));
}
} // namespace

// A file reads its channels by id, each plane in the file's own order (x + z x 513), an unknown id kept
TEST(ModHabitatFile, AFileReadsItsPlanesByTheirIds)
{
	std::vector<uint8_t> wets(k_Plane, 0);
	wets[At(10, 3)] = 200;
	std::vector<uint8_t> other(k_Plane, 7);
	std::string error;
	const auto file = HabitatFileOf(FileOf({{"WETS", wets}, {"ABCD", other}}), error);
	ASSERT_TRUE(file.has_value()) << error;
	ASSERT_NE(file->Channel("WETS"), nullptr);
	EXPECT_EQ(file->Channel("WETS")->plane[At(10, 3)], 200);
	EXPECT_EQ(file->Channel("WETS")->plane[At(3, 10)], 0);
	ASSERT_NE(file->Channel("ABCD"), nullptr);
	EXPECT_EQ(file->Channel("SALT"), nullptr);
}

// Another signature, version or size, or a stream short of its planes, is not read, with its reason
TEST(ModHabitatFile, AFileOfAnotherFormIsNotRead)
{
	const std::vector<uint8_t> plane(k_Plane, 0);
	std::string error;
	EXPECT_FALSE(HabitatFileOf(FileOf({{"WETS", plane}}, 2), error).has_value());
	EXPECT_NE(error.find("version"), std::string::npos);
	EXPECT_FALSE(HabitatFileOf(FileOf({{"WETS", plane}}, 1, 257), error).has_value());
	auto bytes = FileOf({{"WETS", plane}});
	bytes[0] = 'X';
	EXPECT_FALSE(HabitatFileOf(bytes, error).has_value());
	auto shortStream = FileOf({{"WETS", std::vector<uint8_t>(k_Plane / 2, 0)}});
	EXPECT_FALSE(HabitatFileOf(shortStream, error).has_value());
	EXPECT_NE(error.find("stream"), std::string::npos);
}

// The painted border melts over 15 m: a vertex next to an unpainted one (10 m) takes a smooth step of 10 / 15
// (0.7407), one two vertices in (20 m, past the feather) all of it; an unpainted vertex none
TEST(ModHabitatFile, ThePaintedBorderIsFeathered)
{
	std::vector<uint8_t> plane(k_Plane, 0);
	for (int x = 100; x < 110; ++x)
	{
		for (int z = 100; z < 110; ++z)
		{
			plane[At(x, z)] = 255;
		}
	}
	const auto feather = FeatherOf(plane);
	constexpr float k_Edge = (2.0f / 3.0f) * (2.0f / 3.0f) * (3.0f - (2.0f * 2.0f / 3.0f));
	EXPECT_NEAR(feather[At(100, 105)], k_Edge, 1e-5f);
	EXPECT_FLOAT_EQ(feather[At(102, 105)], 1.0f);
	EXPECT_FLOAT_EQ(feather[At(99, 105)], 0.0f);
	// a point between painted and unpainted vertices: the value of the painted alone, the weight of their share
	const auto half = PaintedAt(plane, feather, {995.0f, 1050.0f});
	EXPECT_FLOAT_EQ(half.value, 255.0f);
	EXPECT_NEAR(half.weight, 0.5f * k_Edge, 1e-5f);
	EXPECT_FLOAT_EQ(PaintedAt(plane, feather, {500.0f, 500.0f}).weight, 0.0f);
	EXPECT_FLOAT_EQ(PaintedAt(plane, feather, {1045.0f, 1045.0f}).weight, 1.0f);
}

// The units of the spec: 255 at the water (0 m), 239 at 4 m, 1 at 63.5 m; the shares from 1 (none) to 255 (all)
TEST(ModHabitatFile, ThePaintedValuesTakeTheEnginesUnits)
{
	EXPECT_FLOAT_EQ(MetresOfPainted(255.0f), 0.0f);
	EXPECT_FLOAT_EQ(MetresOfPainted(239.0f), 4.0f);
	EXPECT_FLOAT_EQ(MetresOfPainted(1.0f), 63.5f);
	EXPECT_FLOAT_EQ(ShareOfPainted(1.0f), 0.0f);
	EXPECT_FLOAT_EQ(ShareOfPainted(255.0f), 1.0f);
	EXPECT_FLOAT_EQ(ShareOfPainted(128.0f), 0.5f);
}

// BW Land Studio's own sample for 1Norsegodland reads as its description says: each region on its vertices, wider in x
// than in z or the other way (so a transposed or flipped read would show), and the WETS and NOVG pair that overlaps
TEST(ModHabitatFile, TheEditorsSampleReadsAsItsDescriptionSays)
{
	std::string error;
	const auto file = HabitatFileOf(openblack::test::k_NorseHabitatSample, error);
	ASSERT_TRUE(file.has_value()) << error;
	struct Region
	{
		const char* id;
		uint8_t value;
		int x0, x1, z0, z1;
	};
	for (const Region& region : {Region {"WETS", 239, 216, 229, 221, 227}, Region {"SALT", 175, 285, 291, 236, 249},
	                             Region {"FERT", 204, 225, 238, 268, 281}, Region {"TEMP", 255, 276, 282, 292, 298},
	                             Region {"NOVG", 1, 233, 253, 319, 325}, Region {"WETS", 255, 259, 272, 255, 268},
	                             Region {"NOVG", 128, 266, 279, 262, 275}})
	{
		const auto* channel = file->Channel(region.id);
		ASSERT_NE(channel, nullptr) << region.id;
		EXPECT_EQ(channel->plane[At(region.x0, region.z0)], region.value) << region.id;
		EXPECT_EQ(channel->plane[At(region.x1, region.z1)], region.value) << region.id;
		EXPECT_EQ(channel->plane[At(region.x0 - 1, region.z0)], 0) << region.id;
		EXPECT_EQ(channel->plane[At(region.x1 + 1, region.z1)], 0) << region.id;
		EXPECT_EQ(channel->plane[At(region.x0, region.z1 + 1)], 0) << region.id;
	}
	const auto painted = [&file](const char* id) {
		return std::ranges::count_if(file->Channel(id)->plane, [](uint8_t v) { return v != 0; });
	};
	EXPECT_EQ(painted("WETS"), 98 + 196);
	EXPECT_EQ(painted("SALT"), 98);
	EXPECT_EQ(painted("FERT"), 196);
	EXPECT_EQ(painted("TEMP"), 49);
	EXPECT_EQ(painted("NOVG"), 147 + 196);
	// the first WETS region's middle (world 2225, 2240) reads 4 m from fresh water, wholly painted
	const auto& wets = file->Channel("WETS")->plane;
	const auto at = PaintedAt(wets, FeatherOf(wets), {2225.0f, 2240.0f});
	EXPECT_FLOAT_EQ(MetresOfPainted(at.value), 4.0f);
	EXPECT_FLOAT_EQ(at.weight, 1.0f);
}
