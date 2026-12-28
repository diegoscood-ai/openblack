/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <compare>
#include <cstdint>

#include <span>
#include <vector>

#include <entt/entity/entity.hpp>

#include "Graphics/ListPlaces.h"

// Where each model instance falls in the frame's object draw, for the models that are blended and drawn at once (not
// depth sorted). The original draws every object as its list visits it, so such a model hides, with its depth, the
// objects drawn after it behind it, and only those drawn before it show through. Batched by mesh, the opaque models
// only need their place relative to those. Pure: values only.
namespace openblack::graphics::object_order
{

/// The part of the frame's object draw an instance is drawn in, in the frame's order
enum class Band : uint8_t
{
	/// The object list, each object as it visits it
	List,
	/// What no part of the draw claims yet: after the list, before its tail (where every such model was drawn before)
	NotPlaced,
	/// The list's tail, after its passes: the falling roots, the objects walking a script's path, the villagers'
	/// souls, the chests falling from the sky and the ground marks, in that order
	Tail,
	/// After the leashes: the physics objects
	AfterLeashes,
	/// After the physics objects: the hand's draw, the object it holds, then the hand itself
	Hand,
};

/// An instance's place in the frame's object draw: its band, the place there of the object whose draw draws it, then
/// its step inside that draw
struct Key
{
	Band band {Band::List};
	uint32_t place {0};
	uint8_t step {0};

	[[nodiscard]] friend constexpr auto operator<=>(const Key&, const Key&) = default;
};
/// The step an object's own model is drawn at; the models drawn inside its draw before it take a lower step, those
/// after it a higher one
constexpr uint8_t k_OwnStep = 2;

/// An instance row and the object it belongs to
struct Row
{
	uint32_t index;
	/// The object whose draw draws it: itself, or the owner of a model drawn inside its owner's draw
	entt::entity object;
	uint8_t step {k_OwnStep};
};

/// The objects of the frame's draw by part, each in the order it draws them
struct FrameOrder
{
	/// The objects in the order the list drew them
	std::span<const entt::entity> visited;
	/// The list's tail (TailOrder)
	std::span<const entt::entity> tail;
	/// The physics objects, in the order they are drawn after the leashes
	std::span<const entt::entity> physics;
};

/// Each object's band and place in a frame's draw (FrameOrder), found once for every lookup of the frame: by entity
/// index in one pass (list_places::Places), an object in two parts (or twice in one) keeping its first place
class Places
{
public:
	explicit Places(const FrameOrder& order);
	/// The key of what an object's own draw queues at its step: the object's band and place (the list, then the tail,
	/// then the physics objects; the first place of an object drawn twice), NotPlaced for an object in no part
	[[nodiscard]] Key KeyOf(entt::entity object, uint8_t step = k_OwnStep) const;
	/// Each instance row's key, by row: its object's KeyOf at its step, NotPlaced for a row of no object and an
	/// instance no row names (a later row of an instance taking its place)
	[[nodiscard]] std::vector<Key> RowKeys(std::span<const Row> rows, size_t rowCount) const;

private:
	/// every part's objects one after the other, by entity index
	list_places::Places _places;
	/// where the tail's places and the physics objects' start among them
	uint32_t _tailStart {0};
	uint32_t _physicsStart {0};
};

/// The list's tail: the falling roots, the objects walking a script's path, the villagers' souls, the chests falling
/// from the sky, then the ground marks, each as given (their lists put the newest first)
[[nodiscard]] std::vector<entt::entity> TailOrder(std::span<const entt::entity> roots, std::span<const entt::entity> walkers,
                                                  std::span<const entt::entity> souls,
                                                  std::span<const entt::entity> fallingChests,
                                                  std::span<const entt::entity> marks);

/// The segment of the opaque draw an instance with this key goes in: how many of the blended models drawn at once
/// (their keys, sorted) come before it. With none, every instance is in segment 0, the draw as it was
[[nodiscard]] size_t SegmentOf(Key key, std::span<const Key> blendedKeys);

/// The rows the opaque draw draws in a segment, 1 for each: the rows the list draws (`listed`: 0 for a row left out,
/// every row past its end drawn) whose key falls in that segment of the breaks (`breakKeys`, sorted), but for the rows
/// drawn on their own at a break (`ownRows`). A fizzing creature's body is one: the original draws its depth pass and
/// its blended body at its place in the list, so a solid thing after it there is hidden where its static wrote its
/// depth, and only one before it shows through its specks
[[nodiscard]] std::vector<uint8_t> SegmentRows(std::span<const Key> keys, std::span<const Key> breakKeys,
                                               std::span<const uint8_t> listed, std::span<const uint32_t> ownRows,
                                               size_t segment);

/// Every segment's rows at once, as SegmentRows marks them one segment at a time: for each segment (0 to
/// breakKeys.size()), its rows in increasing order. One pass over the rows, where a SegmentRows per segment would read
/// every row once a segment
[[nodiscard]] std::vector<std::vector<uint32_t>> RowsBySegment(std::span<const Key> keys, std::span<const Key> breakKeys,
                                                               std::span<const uint8_t> listed,
                                                               std::span<const uint32_t> ownRows);

/// The rows of the frame's model draw by the part that draws them, each 1 where it is drawn and 0 where not
struct PhysicsSplit
{
	/// The object list's draw (the opaque models and the blended ones drawn at once): drawn, not a physics object
	std::vector<uint8_t> list;
	/// The physics objects' draw after the leashes (the opaque models): drawn, a physics object not wholly sunk
	std::vector<uint8_t> physics;
	/// The depth-sorted blended models: both. A physics object's draw queues its blended model in the depth sort as an
	/// object of the list does (a thrown one-shot orb's bubble), so it leaves the queue only when wholly sunk
	std::vector<uint8_t> queued;
};

/// Splits the drawn rows (`drawn`: 0 for a row left out, every row past its end drawn) between the list and the
/// physics objects (`physics`, drawn after the leashes; `sunk`, flying wholly under the water, drawn by neither), by
/// the object each row belongs to. Neither list needs to be sorted
[[nodiscard]] PhysicsSplit SplitPhysics(std::span<const Row> rows, std::span<const uint8_t> drawn, size_t rowCount,
                                        std::span<const entt::entity> physics, std::span<const entt::entity> sunk);

/// The place a depth-sorted model reaches the depth sort at: its row's key, but for the hand's own model and the object
/// it holds, which the hand's draw queues after the physics objects, the held object first
[[nodiscard]] Key QueueKey(std::span<const Key> keys, uint32_t row, bool hand, bool held);
/// The order the depth-sorted models reach the depth sort, as indices into `keys`: by their keys, those with equal keys
/// in the order given. The depth sort keeps equal depths in the order they reach it, so this order decides between them
[[nodiscard]] std::vector<size_t> ArrivalOrder(std::span<const Key> keys);

/// Whether a blended model is drawn at once, among the opaque ones: neither its mesh nor its object is depth sorted
[[nodiscard]] constexpr bool DrawnAtOnce(bool meshSorted, bool hasSortPoint, bool objectSorted)
{
	return !meshSorted && !hasSortPoint && !objectSorted;
}

} // namespace openblack::graphics::object_order
