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
#include <array>
#include <random>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "Graphics/ObjectOrder.h"

using namespace openblack::graphics::object_order;

namespace
{
entt::entity E(uint32_t id)
{
	return static_cast<entt::entity>(id);
}

// (the frame's lookups as the game made them before it found its places once a frame, kept here as the reference the
// tests read the places through)
std::vector<Key> RowKeys(const FrameOrder& order, std::span<const Row> rows, size_t rowCount)
{
	return Places(order).RowKeys(rows, rowCount);
}
std::vector<Key> RowKeys(std::span<const entt::entity> visited, std::span<const Row> rows, size_t rowCount)
{
	return RowKeys(FrameOrder {.visited = visited}, rows, rowCount);
}
Key KeyOfObject(const FrameOrder& order, entt::entity object, uint8_t step = k_OwnStep)
{
	return Places(order).KeyOf(object, step);
}
} // namespace

TEST(ObjectOrder, EachRowTakesItsObjectsPlaceInTheList)
{
	const std::array visited {E(7), E(3), E(9)};
	const std::array rows {Row {.index = 0, .object = E(9)}, Row {.index = 1, .object = E(7)},
	                       Row {.index = 2, .object = E(3)}};
	const auto keys = RowKeys(visited, rows, 3);
	ASSERT_EQ(keys.size(), 3u);
	EXPECT_EQ(keys[0], (Key {.place = 2, .step = k_OwnStep}));
	EXPECT_EQ(keys[1], (Key {.place = 0, .step = k_OwnStep}));
	EXPECT_EQ(keys[2], (Key {.place = 1, .step = k_OwnStep}));
}

TEST(ObjectOrder, WhatTheListDidNotDrawComesAfterIt)
{
	const std::array visited {E(1)};
	// row 1 is an object the list left out, row 2 belongs to no object
	const std::array rows {Row {.index = 0, .object = E(1)}, Row {.index = 1, .object = E(5)}};
	const auto keys = RowKeys(visited, rows, 3);
	EXPECT_EQ(keys[1].band, Band::NotPlaced);
	EXPECT_EQ(keys[2].band, Band::NotPlaced);
	EXPECT_LT(keys[0], keys[1]);
}

TEST(ObjectOrder, TheTailComesAfterTheListAndThePhysicsObjectsAfterTheTail)
{
	const std::array visited {E(1)};
	const std::array tail {E(6), E(2)};
	const std::array physics {E(8)};
	const std::array rows {Row {.index = 0, .object = E(1)}, Row {.index = 1, .object = E(2)}, Row {.index = 2, .object = E(6)},
	                       Row {.index = 3, .object = E(8)}, Row {.index = 4, .object = E(5)}};
	const auto keys = RowKeys({.visited = visited, .tail = tail, .physics = physics}, rows, 5);
	EXPECT_EQ(keys[0], (Key {.band = Band::List, .place = 0, .step = k_OwnStep}));
	EXPECT_EQ(keys[1], (Key {.band = Band::Tail, .place = 1, .step = k_OwnStep}));
	EXPECT_EQ(keys[2], (Key {.band = Band::Tail, .place = 0, .step = k_OwnStep}));
	EXPECT_EQ(keys[3], (Key {.band = Band::AfterLeashes, .place = 0, .step = k_OwnStep}));
	// what no part claims stays between the list and its tail
	EXPECT_EQ(keys[4].band, Band::NotPlaced);
	EXPECT_LT(keys[0], keys[4]);
	EXPECT_LT(keys[4], keys[2]);
	EXPECT_LT(keys[2], keys[1]);
	EXPECT_LT(keys[1], keys[3]);
	// an object in two parts keeps the first
	const std::array both {E(1)};
	EXPECT_EQ(RowKeys({.visited = visited, .tail = both}, rows, 1)[0].band, Band::List);
}

TEST(ObjectOrder, TheTailIsTheRootsTheWalkersTheSoulsTheChestsThenTheMarks)
{
	const std::array roots {E(1), E(2)};
	const std::array walkers {E(3)};
	const std::array souls {E(5), E(4)};
	const std::array chests {E(6)};
	const std::array marks {E(8), E(7)};
	EXPECT_EQ(TailOrder(roots, walkers, souls, chests, marks), (std::vector {E(1), E(2), E(3), E(5), E(4), E(6), E(8), E(7)}));
	EXPECT_TRUE(TailOrder({}, {}, {}, {}, {}).empty());
}

TEST(ObjectOrder, ACopyDrawnInsideItsOwnersDrawGoesBeforeTheOwnersModel)
{
	// the totem's second plinth and icon, then its own plinth and icon, all in the totem's draw
	const std::array visited {E(4), E(2)};
	const std::array rows {Row {.index = 0, .object = E(2), .step = 0}, Row {.index = 1, .object = E(2), .step = 1},
	                       Row {.index = 2, .object = E(2)}, Row {.index = 3, .object = E(2), .step = 3},
	                       Row {.index = 4, .object = E(4)}};
	const auto keys = RowKeys(visited, rows, 5);
	EXPECT_LT(keys[0], keys[1]);
	EXPECT_LT(keys[1], keys[2]);
	EXPECT_LT(keys[2], keys[3]);
	// all after the object the list drew first
	EXPECT_LT(keys[4], keys[0]);
}

TEST(ObjectOrder, WithNoBlendedModelEveryRowIsInTheFirstSegment)
{
	// the draw as it was: one segment
	for (const auto key : {Key {.place = 0}, Key {.place = 40, .step = 3}, Key {.band = Band::NotPlaced}})
	{
		EXPECT_EQ(SegmentOf(key, {}), 0u);
	}
}

TEST(ObjectOrder, AnOpaqueModelDrawnAfterABlendedOneGoesInTheNextSegment)
{
	const std::array blended {Key {.place = 2}, Key {.place = 5}};
	EXPECT_EQ(SegmentOf({.place = 0}, blended), 0u);
	EXPECT_EQ(SegmentOf({.place = 1}, blended), 0u);
	EXPECT_EQ(SegmentOf({.place = 3}, blended), 1u);
	EXPECT_EQ(SegmentOf({.place = 4}, blended), 1u);
	EXPECT_EQ(SegmentOf({.place = 6}, blended), 2u);
	// the totem's solid model after its second one, at the same place
	const std::array ghost {Key {.place = 2, .step = 0}};
	EXPECT_EQ(SegmentOf({.place = 2, .step = k_OwnStep}, ghost), 1u);
	// at the same key the opaque one comes first, as everything the list did not draw comes before today's blended
	// models
	const std::array late {Key {.band = Band::NotPlaced}};
	EXPECT_EQ(SegmentOf({.band = Band::NotPlaced}, late), 0u);
}

TEST(ObjectOrder, AFizzingCreatureIsDrawnOnItsOwnAtItsPlaceInTheList)
{
	// rows 0..4 at places 0..4; the fizzing creature is row 2, at place 2, and row 3 is left out by the list
	const std::vector<Key> keys {{.place = 0}, {.place = 1}, {.place = 2}, {.place = 3}, {.place = 4}};
	const std::array breaks {Key {.place = 2}};
	const std::array<uint8_t, 4> listed {1, 1, 1, 0};
	const std::array<uint32_t, 1> own {2};
	// the solid things before it, then, after its own draw, those after it: never the creature in either
	EXPECT_EQ(SegmentRows(keys, breaks, listed, own, 0), (std::vector<uint8_t> {1, 1, 0, 0, 0}));
	EXPECT_EQ(SegmentRows(keys, breaks, listed, own, 1), (std::vector<uint8_t> {0, 0, 0, 0, 1}));
	// with no row of its own, a row at a break's key goes before it, as SegmentOf; with no break, one segment
	EXPECT_EQ(SegmentRows(keys, breaks, listed, {}, 0), (std::vector<uint8_t> {1, 1, 1, 0, 0}));
	EXPECT_EQ(SegmentRows(keys, {}, {}, {}, 0), (std::vector<uint8_t> {1, 1, 1, 1, 1}));
}

TEST(ObjectOrder, EverySegmentsRowsAtOnceAreTheRowsEachSegmentMarks)
{
	// 200 rows at places that repeat and come in no order, some left out by the list, two drawn on their own, and 40
	// breaks (a crowd of fading villagers among them, several at one place)
	std::vector<Key> keys;
	std::vector<uint8_t> listed;
	for (uint32_t row = 0; row < 200; ++row)
	{
		keys.push_back({.place = (row * 37U) % 61U});
		listed.push_back(static_cast<uint8_t>(row % 9 == 4 ? 0 : 1));
	}
	// rows past the list's end are drawn
	listed.resize(150);
	std::vector<Key> breaks;
	for (uint32_t i = 0; i < 40; ++i)
	{
		breaks.push_back({.place = (i * 3U) / 2U});
	}
	const std::array<uint32_t, 2> own {7, 120};
	const auto bySegment = RowsBySegment(keys, breaks, listed, own);
	ASSERT_EQ(bySegment.size(), breaks.size() + 1);
	for (size_t segment = 0; segment <= breaks.size(); ++segment)
	{
		const auto marked = SegmentRows(keys, breaks, listed, own, segment);
		std::vector<uint32_t> rows;
		for (uint32_t row = 0; row < marked.size(); ++row)
		{
			if (marked[row] != 0)
			{
				rows.push_back(row);
			}
		}
		EXPECT_EQ(bySegment[segment], rows) << "segment " << segment;
	}
	// with no break, one segment of every drawn row
	EXPECT_EQ(RowsBySegment(keys, {}, {}, {}).front().size(), keys.size());
}

TEST(ObjectOrder, OnlyAModelSortedByNeitherMeshNorObjectIsDrawnAtOnce)
{
	EXPECT_TRUE(DrawnAtOnce(false, false, false));
	EXPECT_FALSE(DrawnAtOnce(true, false, false));
	EXPECT_FALSE(DrawnAtOnce(false, true, false));
	EXPECT_FALSE(DrawnAtOnce(false, false, true));
}

TEST(ObjectOrder, AFlyingObjectLeavesTheListsDrawButStaysInTheQueue)
{
	// rows 0 and 1: a lying object; rows 2 and 3: a thrown orb (its bubble and its seed); row 4: a sunk one; row 5:
	// no object's
	const std::array rows {Row {.index = 0, .object = E(4)}, Row {.index = 1, .object = E(4)}, Row {.index = 2, .object = E(8)},
	                       Row {.index = 3, .object = E(8)}, Row {.index = 4, .object = E(6)}};
	const std::array physics {E(8)};
	const std::array sunk {E(6)};
	const auto split = SplitPhysics(rows, {}, 6, physics, sunk);
	EXPECT_EQ(split.list, (std::vector<uint8_t> {1, 1, 0, 0, 0, 1}));
	EXPECT_EQ(split.physics, (std::vector<uint8_t> {0, 0, 1, 1, 0, 0}));
	// the orb's bubble is queued in the depth sort by the physics objects' draw; the sunk one by neither
	EXPECT_EQ(split.queued, (std::vector<uint8_t> {1, 1, 1, 1, 0, 1}));
}

TEST(ObjectOrder, ARowLeftOutOfTheDrawStaysOutOfEveryPart)
{
	const std::array rows {Row {.index = 0, .object = E(4)}, Row {.index = 1, .object = E(8)},
	                       Row {.index = 2, .object = E(8)}};
	// the physics list unsorted
	const std::array physics {E(9), E(8), E(3)};
	const std::array<entt::entity, 0> sunk {};
	// row 1 left out (a citadel heart's, drawn in its own pass); every row past the mask's end drawn
	const std::array<uint8_t, 2> drawn {1, 0};
	const auto split = SplitPhysics(rows, drawn, 4, physics, sunk);
	EXPECT_EQ(split.list, (std::vector<uint8_t> {1, 0, 0, 1}));
	EXPECT_EQ(split.physics, (std::vector<uint8_t> {0, 0, 1, 0}));
	EXPECT_EQ(split.queued, (std::vector<uint8_t> {1, 0, 1, 1}));
	// an object in both lists is sunk: in neither draw
	const std::array both {E(8)};
	EXPECT_EQ(SplitPhysics(rows, {}, 3, both, both).queued, (std::vector<uint8_t> {1, 0, 0}));
}

TEST(ObjectOrder, TheHandAndWhatItHoldsReachTheQueueAfterThePhysicsObjects)
{
	const std::vector keys {Key {.band = Band::List, .place = 4, .step = k_OwnStep},
	                        Key {.band = Band::AfterLeashes, .place = 0, .step = k_OwnStep}};
	EXPECT_EQ(QueueKey(keys, 0, false, false), keys[0]);
	// a row past the keys belongs to no object
	EXPECT_EQ(QueueKey(keys, 9, false, false).band, Band::NotPlaced);
	const auto held = QueueKey(keys, 0, false, true);
	const auto hand = QueueKey(keys, 0, true, false);
	EXPECT_LT(keys[1], held);
	EXPECT_LT(held, hand);
}

TEST(ObjectOrder, ModelsReachTheQueueInTheDrawsOrderEqualPlacesAsTheyCame)
{
	const std::vector keys {Key {.band = Band::Hand, .step = k_OwnStep},  Key {.band = Band::List, .place = 3},
	                        Key {.band = Band::AfterLeashes, .place = 0}, Key {.band = Band::List, .place = 1},
	                        Key {.band = Band::List, .place = 3},         Key {.band = Band::NotPlaced}};
	EXPECT_EQ(ArrivalOrder(keys), (std::vector<size_t> {3, 1, 4, 5, 2, 0}));
	EXPECT_TRUE(ArrivalOrder({}).empty());
}

// What an object's own draw queues beside its models (a firefly's sprite, a disciple's glow) takes the object's place,
// as its rows do: the list, the tail or the physics objects, and NotPlaced for an object in none
TEST(ObjectOrder, AnObjectsOwnDrawTakesItsPlaceAsItsRowsDo)
{
	const std::array visited {E(1), E(4)};
	const std::array tail {E(6)};
	const std::array physics {E(8)};
	const FrameOrder order {.visited = visited, .tail = tail, .physics = physics};
	EXPECT_EQ(KeyOfObject(order, E(4)), (Key {.band = Band::List, .place = 1, .step = k_OwnStep}));
	EXPECT_EQ(KeyOfObject(order, E(6)), (Key {.band = Band::Tail, .place = 0, .step = k_OwnStep}));
	EXPECT_EQ(KeyOfObject(order, E(8), 3), (Key {.band = Band::AfterLeashes, .place = 0, .step = 3}));
	EXPECT_EQ(KeyOfObject(order, E(5)).band, Band::NotPlaced);
	// the same key a row of the object gets
	const std::array rows {Row {.index = 0, .object = E(4)}};
	EXPECT_EQ(KeyOfObject(order, E(4)), RowKeys(order, rows, 1)[0]);
}

// The places found once for a frame give every key as RowKeys and KeyOfObject do: the list, then the tail, then the
// physics objects, an object in two parts or twice in one keeping its first place, NotPlaced for one in none
TEST(ObjectOrder, ThePlacesFoundOnceGiveTheKeysEachLookupFound)
{
	const std::array visited {E(7), E(3), E(9), E(3)};
	const std::array tail {E(9), E(12), E(4)};
	const std::array physics {E(4), E(20)};
	const FrameOrder order {.visited = visited, .tail = tail, .physics = physics};
	const Places places(order);
	EXPECT_EQ(places.KeyOf(E(7)), (Key {.band = Band::List, .place = 0, .step = k_OwnStep}));
	EXPECT_EQ(places.KeyOf(E(3), 3), (Key {.band = Band::List, .place = 1, .step = 3}));
	EXPECT_EQ(places.KeyOf(E(9)), (Key {.band = Band::List, .place = 2, .step = k_OwnStep}));
	EXPECT_EQ(places.KeyOf(E(12)), (Key {.band = Band::Tail, .place = 1, .step = k_OwnStep}));
	EXPECT_EQ(places.KeyOf(E(4)), (Key {.band = Band::Tail, .place = 2, .step = k_OwnStep}));
	EXPECT_EQ(places.KeyOf(E(20)), (Key {.band = Band::AfterLeashes, .place = 1, .step = k_OwnStep}));
	EXPECT_EQ(places.KeyOf(E(99), 1), (Key {.band = Band::NotPlaced, .place = 0, .step = 1}));
	EXPECT_EQ(KeyOfObject(order, E(4)), places.KeyOf(E(4)));
	const std::array rows {Row {.index = 2, .object = E(12), .step = 1}, Row {.index = 0, .object = E(3)},
	                       Row {.index = 5, .object = E(1)}};
	const auto keys = places.RowKeys(rows, 4);
	ASSERT_EQ(keys.size(), 4u);
	EXPECT_EQ(keys[0], places.KeyOf(E(3)));
	EXPECT_EQ(keys[2], places.KeyOf(E(12), 1));
	EXPECT_EQ(keys[1], (Key {.band = Band::NotPlaced, .place = 0, .step = k_OwnStep}));
	EXPECT_EQ(keys, RowKeys(order, rows, 4));
}

// an object is found by its whole id: another version of its index is not placed, and two versions of one index in the
// order are each found at their own place
TEST(ObjectOrder, ThePlacesAreFoundByTheWholeIdVersionIncluded)
{
	const auto versioned = [](uint32_t index, uint32_t version) { return static_cast<entt::entity>(version << 20u | index); };
	const std::array visited {E(5), versioned(8, 2)};
	const Places one({.visited = visited});
	EXPECT_EQ(one.KeyOf(versioned(8, 2)), (Key {.band = Band::List, .place = 1, .step = k_OwnStep}));
	EXPECT_EQ(one.KeyOf(versioned(8, 1)).band, Band::NotPlaced);
	EXPECT_EQ(one.KeyOf(versioned(5, 3)).band, Band::NotPlaced);
	EXPECT_EQ(one.KeyOf(entt::null).band, Band::NotPlaced);
	const std::array both {versioned(8, 1), E(5), versioned(8, 2)};
	const Places two({.visited = both});
	EXPECT_EQ(two.KeyOf(versioned(8, 1)), (Key {.band = Band::List, .place = 0, .step = k_OwnStep}));
	EXPECT_EQ(two.KeyOf(versioned(8, 2)), (Key {.band = Band::List, .place = 2, .step = k_OwnStep}));
	EXPECT_EQ(two.KeyOf(E(5)), (Key {.band = Band::List, .place = 1, .step = k_OwnStep}));
	const Places none(FrameOrder {});
	EXPECT_EQ(none.KeyOf(E(5)).band, Band::NotPlaced);
}

namespace
{
// the places as they were found before the one pass: every place sorted by object, each object's places in the order
// they came, then only the first; looked up by a search
Key SortedKeyOf(const FrameOrder& order, entt::entity object, uint8_t step)
{
	struct Entry
	{
		entt::entity object;
		Band band;
		uint32_t place;
	};
	std::vector<Entry> entries;
	for (const auto& [band, objects] : {std::pair {Band::List, order.visited}, std::pair {Band::Tail, order.tail},
	                                    std::pair {Band::AfterLeashes, order.physics}})
	{
		for (uint32_t i = 0; i < objects.size(); ++i)
		{
			entries.push_back({.object = objects[i], .band = band, .place = i});
		}
	}
	std::ranges::stable_sort(entries, {}, [](const Entry& entry) { return entt::to_integral(entry.object); });
	const auto [first, last] = std::ranges::unique(entries, {}, [](const Entry& entry) { return entry.object; });
	entries.erase(first, last);
	const auto found = std::ranges::lower_bound(entries, entt::to_integral(object), {},
	                                            [](const Entry& entry) { return entt::to_integral(entry.object); });
	if (found == entries.end() || found->object != object)
	{
		return {.band = Band::NotPlaced, .place = 0, .step = step};
	}
	return {.band = found->band, .place = found->place, .step = step};
}
} // namespace

// the places found in one pass give every object the key the sorted places gave: random parts with repeats, other
// versions of one index, the null entity and indices past the dense table
TEST(ObjectOrder, ThePlacesFoundInOnePassAreTheSortedPlaces)
{
	std::mt19937 random(20261217u);
	const auto versioned = [](uint32_t index, uint32_t version) { return static_cast<entt::entity>(version << 20u | index); };
	for (int round = 0; round < 400; ++round)
	{
		// a few rounds of each kind: only distinct whole ids by index, then other versions, the null entity and large
		// indices now and then
		const bool odd = round % 4 == 3;
		const auto pick = [&]() {
			const auto roll = random() % 100u;
			if (odd && roll < 3)
			{
				return static_cast<entt::entity>(entt::null);
			}
			if (odd && roll < 6)
			{
				return versioned((1u << 18u) + random() % 8u, 0);
			}
			const uint32_t version = odd && roll < 15 ? 1 + random() % 2u : 0;
			return versioned(random() % 40u, version);
		};
		std::array<std::vector<entt::entity>, 3> parts;
		for (auto& part : parts)
		{
			part.resize(random() % 30u);
			std::ranges::generate(part, pick);
		}
		const FrameOrder order {.visited = parts[0], .tail = parts[1], .physics = parts[2]};
		const Places places(order);
		std::vector<entt::entity> asked;
		for (const auto& part : parts)
		{
			asked.insert(asked.end(), part.begin(), part.end());
		}
		for (int k = 0; k < 10; ++k)
		{
			asked.push_back(pick());
		}
		std::vector<Row> rows;
		for (uint32_t i = 0; i < asked.size(); ++i)
		{
			const auto step = static_cast<uint8_t>(random() % 3u);
			ASSERT_EQ(places.KeyOf(asked[i], step), SortedKeyOf(order, asked[i], step)) << "round " << round;
			rows.push_back({.index = static_cast<uint32_t>(random() % 64u), .object = asked[i], .step = step});
		}
		const auto keys = places.RowKeys(rows, 64);
		std::vector<Key> sorted(64, Key {.band = Band::NotPlaced, .place = 0, .step = k_OwnStep});
		for (const auto& row : rows)
		{
			sorted[row.index] = SortedKeyOf(order, row.object, row.step);
		}
		EXPECT_EQ(keys, sorted) << "round " << round;
	}
}
