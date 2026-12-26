/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstddef>
#include <cstdint>

#include <random>
#include <vector>

#include <gtest/gtest.h>

#include "Common/ChunkedCollect.h"
#include "Common/WorkerPool.h"
#include "Particles/CollectPoolCost.h"

using openblack::WorkerPool;

namespace
{
/// The items each kept: those whose value passes a test, and for some two entries, as a sound event list does
std::vector<size_t> Kept(const std::vector<uint32_t>& values, size_t first, size_t end)
{
	std::vector<size_t> out;
	for (size_t i = first; i < end; ++i)
	{
		if (values[i] % 3 == 0)
		{
			out.push_back(i);
		}
		if (values[i] % 7 == 0)
		{
			out.push_back(i + 1000000);
		}
	}
	return out;
}
} // namespace

TEST(ChunkedCollect, EachItemsOwnSlotIsTheOnePassWithAnyLanes)
{
	// a walk whose items each fill a slot of their own (the frame's effects, each with its own items and showers, in
	// chunks of 8 effects), on 1, 2 and 4 lanes, gives the slots one pass gives, read back in the items' order
	std::mt19937 random(20261219u);
	for (int trial = 0; trial < 40; ++trial)
	{
		const size_t count = 9 + random() % 200;
		std::vector<uint32_t> values(count);
		for (auto& value : values)
		{
			value = static_cast<uint32_t>(random());
		}
		const auto fill = [&values](size_t i, std::vector<std::vector<size_t>>& slots) {
			slots[i] = Kept(values, i, i + 1);
			slots[i].push_back(values[i] % 101);
		};
		std::vector<std::vector<size_t>> onePass(count);
		for (size_t i = 0; i < count; ++i)
		{
			fill(i, onePass);
		}
		for (const size_t threads : {0u, 1u, 3u})
		{
			WorkerPool pool(threads);
			std::vector<std::vector<size_t>> slots(count);
			openblack::chunked::ForEachInChunks(count, 8, &pool, [&](size_t i) { fill(i, slots); });
			EXPECT_EQ(slots, onePass) << "trial " << trial << ", " << pool.GetLaneCount() << " lanes";
		}
		std::vector<std::vector<size_t>> noPool(count);
		openblack::chunked::ForEachInChunks(count, 8, nullptr, [&](size_t i) { fill(i, noPool); });
		EXPECT_EQ(noPool, onePass) << "trial " << trial << ", no pool";
	}
}

TEST(ChunkedCollect, TheChunksListsJoinedAreTheOnePassInOrderWithAnyLanes)
{
	// a walk cut in chunks on 1, 2 and 4 lanes gives what one pass in order gives, whatever the count and chunk size
	std::mt19937 random(20261219u);
	for (int trial = 0; trial < 40; ++trial)
	{
		const size_t count = random() % 3000;
		const size_t chunk = 1 + random() % 300;
		std::vector<uint32_t> values(count);
		for (auto& value : values)
		{
			value = static_cast<uint32_t>(random());
		}
		const auto onePass = Kept(values, 0, count);
		const auto visit = [&values](size_t first, size_t end, std::vector<size_t>& out) {
			const auto kept = Kept(values, first, end);
			out.insert(out.end(), kept.begin(), kept.end());
		};
		EXPECT_EQ(openblack::chunked::Collect<size_t>(count, chunk, nullptr, visit), onePass) << "trial " << trial;
		for (const size_t threads : {0u, 1u, 3u})
		{
			WorkerPool pool(threads);
			EXPECT_EQ(openblack::chunked::Collect<size_t>(count, chunk, &pool, visit), onePass)
			    << "trial " << trial << ", " << pool.GetLaneCount() << " lanes";
		}
	}
}

TEST(ParticleCollectPool, APoolIsTakenForTheCollectsWorthItsCost)
{
	using namespace openblack::particles::collect_pool;
	// never with one lane or none
	EXPECT_FALSE(WorthPooling(1'000'000, 0, k_OrderedCost));
	EXPECT_FALSE(WorthPooling(1'000'000, 1, k_OrderedCost));
	// the measured collects: Demon's in one pass, Kapa2's on the pool, at 4 and 8 lanes alike
	for (const size_t lanes : {4u, 8u})
	{
		EXPECT_FALSE(WorthPooling(77, lanes, k_OrderedCost)) << lanes;
		EXPECT_FALSE(WorthPooling(230, lanes, k_ShowersCost)) << lanes;
		EXPECT_TRUE(WorthPooling(2530, lanes, k_OrderedCost)) << lanes;
		EXPECT_TRUE(WorthPooling(2550, lanes, k_ShowersCost)) << lanes;
	}
	// the line: o / (c (1 - 1 / lanes)) atoms, about 350 ordered atoms at 4 lanes
	EXPECT_FALSE(WorthPooling(349, 4, k_OrderedCost));
	EXPECT_TRUE(WorthPooling(351, 4, k_OrderedCost));
}
