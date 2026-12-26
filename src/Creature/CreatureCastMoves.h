/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <functional>
#include <optional>
#include <span>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/MapCoords.h"
#include "3D/SkeletalAnimation.h"

// How a creature moves about something it acts on, such as a creature it casts a miracle at, as the game measures it.
//
// Sizes: a thing's radius on the ground is the larger of its model's half width and half length times its scale (a
// field's is always 5), and its height is its model's full height times its scale. A creature's is the scale its body
// is drawn at (15 a size over its base mesh's rest height) times how far its bones reach out from its middle in the
// first frame of its stand animation. Walking up to a thing, it keeps clear of it by the thing's radius less some of
// its own: seven tenths of it for a thing much lower than four fifths of the creature, less the taller the thing, down
// to two fifths of it for a thing as tall as that or taller (a tree only a tenth of its radius, at most a quarter). It
// has arrived once it is within a tenth more than both their radii and the distance it was to keep.
//
// Getting away from a thing, it is far enough once it is the distance it was to keep plus a fifth more than the thing's
// radius away; else it goes that far from where it stands, straight away from the thing, to the nearest clear area as
// wide as it is tall: of the cells of the land within a hundred and thirty or so of the point, the middle of a square
// of cells whose every cell with its middle within half the width of the square's middle is clear.
//
// Turning to face a thing, it is facing it once it is within an eighth of a turn of it, or right on top of it.
//
// Pure, tested on made-up things.

namespace openblack::creature_cast_moves
{

/// A field's radius on the ground
inline constexpr float k_FieldRadius = 5.0f;
/// It has arrived within this much more than both radii and the distance
inline constexpr float k_ArrivalMargin = 1.1f;
/// It is far enough away at the distance plus this many times the thing's radius
inline constexpr float k_GetAwayRadii = 1.2f;
/// It faces a thing within this angle of it, and is on top of it within this distance
inline constexpr float k_FacingRadians = 0.3926991f;
inline constexpr float k_OnTopDistance = 0.1f;
/// The land's cells are this wide, and the clear area is looked for over this many of them across
inline constexpr float k_CellSize = 10.0f;
inline constexpr int32_t k_ClearAreaCells = 26;
/// Every thing a clear cell is kept clear of keeps this far from the cell's middle, past its own radius
inline constexpr float k_ClearOfThings = 5.0f;

/// How far a creature's bones reach out from its middle on the ground, in its base mesh's units, as the game measures
/// it once when the body is loaded (creature_morph::Reach): the bones posed in the first keyframe of the stand animation,
/// the root at the mesh's origin. The pose is made as the game makes it, every product and sum a float in the game's
/// order:
/// - the rest bones (each bone's matrix relative to its parent, as L3DMesh::GetBoneLocals gives them) are put under
///   their parents, turned back into matrices relative to their parents by each parent's inverse, last bone first, and
///   put under their parents again, and each of these rest rotations is inverted (affine::Inverse);
/// - each keyframe's angles go through their matrix and back (affine::RotationYXZ, affine::DecomposeYXZ), as when the
///   animation is built for the body, then make the bone's matrix, its rows normalised (affine::NormaliseRows);
/// - each bone is its rest rotation times that matrix, then, for every bone but the first, times its parent's inverse
///   rest rotation; it is moved by the keyframe's translation and put under its parent.
/// Parents come before their children. 0 without bones or without a keyframe. A bone the animation does not turn or move
/// keeps no turn or no move here, which is not the game's way: the game poses such a bone from the animation's default
/// frame, which is not read. No species' stand has such a bone (docs/wiki/creature/body.md#pending)
[[nodiscard]] float BoneReach(const skeletal_animation::Animation& stand, std::span<const uint32_t> parents,
                              std::span<const glm::mat4> restLocals);

/// What walking up to a thing keeps clear of: its radius less some of the creature's own, by how tall each is; a tree's
/// is only a little of its radius. The creature's radius here is its nav radius (ecs::object::GetNavRadius)
[[nodiscard]] float RoutePlanRadius(float radius, float height, bool tree, float creatureHeight, float creatureRadius);
/// The share of the creature's radius taken off a thing's this tall: seven tenths for a thing of no height, less the
/// taller it is up to four fifths of the creature's height, two fifths past that
[[nodiscard]] float RoutePlanKeep(float height, float creatureHeight);
/// Whether two places that a creature walks to are the same place: the square of the distance between them on the
/// ground is less than k_SameDestinationSquared. Sent to the same place, the creature does not ask again.
inline constexpr float k_SameDestinationSquared = 0.01f;
[[nodiscard]] bool SameDestination(glm::vec2 before, glm::vec2 now);
/// Whether a creature walking up to a thing, so far away on the ground, has arrived
[[nodiscard]] bool Arrived(float distance, float creatureRadius, float routeRadius, float keep);
/// The same for a creature and a thing at these places on the ground, by the game's distance in metres between their
/// map positions
[[nodiscard]] bool ArrivedNear(glm::vec2 creature, glm::vec2 thing, float creatureRadius, float routeRadius, float keep);

/// Going near something, it looks every this many turns whether it has got anywhere, and gives up when it has moved
/// less than this since
constexpr uint32_t k_StuckTurns = 50;
constexpr float k_StuckDistance = 0.01f;
/// What the going-near's look at whether it got anywhere does this turn: notes where it is, gives up, or nothing
enum class StuckLook : uint8_t
{
	None,
	Mark,
	GiveUp,
};
/// At this count of its turns going near, having moved so far since it last noted where it was: none while a script
/// controls it, as the original looks only at a creature it does not
[[nodiscard]] StuckLook GoingNearStuck(uint32_t count, float movedSinceMark, bool controlledByScript);

/// What a creature that walks to a thing does after it asks for the walk: a creature that goes near a thing, picks it
/// up or stomps on it
enum class WalkStart : uint8_t
{
	/// The walk started: it continues to the thing
	Walking,
	/// The creature cannot walk now: it asks again on the next turn
	TryAgain,
	/// It cannot stand where the thing is: it stops the step
	NoWay,
};
/// What a creature that walks to a thing does, by whether its walk started and whether it can stand at the thing
[[nodiscard]] WalkStart WalkStartOf(bool started, bool destinationValid);

/// How far from a thing a creature getting away from it must be
[[nodiscard]] float GetAwayDistance(float keep, std::optional<float> thingRadius);
/// Whether a creature getting away from a thing is that far from it, by the game's distance in metres between their
/// map positions; a distance that is not a number counts as far enough
[[nodiscard]] bool FarEnoughAway(glm::vec2 thing, glm::vec2 creature, float far);
/// Where it goes: that far from where it stands, straight away from the thing (x along when right on top of it)
[[nodiscard]] glm::vec3 GetAwayPoint(const glm::vec3& creature, const glm::vec3& thing, float distance);

/// A circle a thing on the land keeps creatures off, on the ground
struct CollideCircle
{
	glm::vec2 centre;
	float radius;
};
/// Whether a circle comes within the reach of a cell's middle that makes the cell not clear
[[nodiscard]] bool BlocksCell(const CollideCircle& circle, int32_t x, int32_t z);

/// Whether a cell of the land, by its column and row, is clear
using ClearCell = std::function<bool(int32_t x, int32_t z)>;
/// The middle of the nearest area so wide about a point whose cells are clear, if any: nearest by the game's distance in
/// metres (game_math::GetDistanceInMetres) from the point held in map coordinates, the first looked at of those it puts
/// equally near; the middle is the one ClearAreaMiddle holds, in metres
[[nodiscard]] std::optional<glm::vec2> FindClearArea(glm::vec2 point, float width, const ClearCell& clear,
                                                     int32_t cells = k_ClearAreaCells);
/// The cells across the window a clear area is looked for over: its search radius in cells, plus one, truncated (26 for
/// the usual 250 metres)
[[nodiscard]] int32_t ClearAreaCellsFor(float searchRadius);
/// A creature stands this many times its drawn size high
inline constexpr float k_StandingHeightPerSize = 15.0f;
/// A thing in a cell, as the fight's test of a cell for an arena sees it
struct FightAroundThing
{
	bool living {false};
	bool hasModel {true};
	bool storagePitOrTownCentre {false};
	float height {0.0f};
	bool abode {false};
	/// It can become a physics object and is not held immovable
	bool movable {false};
};
/// Whether a creature standing this high can fight round a thing, so that its shape does not keep an arena off a cell:
/// a living thing or one without a model always; a storage pit or a town centre never; else not when it is taller than
/// the creature stands; else when it is an abode, or a thing it could throw about
[[nodiscard]] bool CanFightAround(const FightAroundThing& thing, float standingHeight);
/// The land's cells a creature running away looks for a clear one over, from the point it would run to: as many across
/// as a search of 400 metres has cells
inline constexpr int32_t k_RunAwayClearCells = 40;
/// The first clear cell met from a point's cell, spiralling out (map_coords::Spiral) over `cells` squared cells, the
/// point's own first; a cell off the map is passed over. The cell is given at its corner (no fraction), in map
/// coordinates at height 0. None when none is clear. `mapSide`: the map's cells a side (map_cells::MapSide)
[[nodiscard]] std::optional<map_coords::MapCoords> FirstClearCell(const map_coords::MapCoords& from, int32_t cells,
                                                                  const ClearCell& clear,
                                                                  uint32_t mapSide = map_coords::k_MapCells);
/// The middle of an area so wide whose first cell is `corner`, in map coordinates at height 0: half the width past the
/// cell's corner, turned into map units by map_coords::MetresToFixedExact
[[nodiscard]] map_coords::MapCoords ClearAreaMiddle(glm::ivec2 corner, float width);
/// A clear area found for a creature: none when an area keeps it (`confined`) and the found middle is farther than the
/// area's radius from its centre, by the game's distance in metres
[[nodiscard]] std::optional<glm::vec2> WithinKeptArea(std::optional<glm::vec2> found, glm::vec2 centre, float radius,
                                                      bool confined);

/// Whether a creature at a heading (radians, as the creatures' movement measures it) faces a point from where it stands
[[nodiscard]] bool Facing(glm::vec2 creature, float heading, glm::vec2 point);

/// Whether a move is part of the step that the creature does now. The move is part of the agenda and the step that
/// started it. When the creature goes on to a different step, or to a new agenda, the move is not part of it.
[[nodiscard]] bool BelongsToStep(uint32_t startedSerial, uint32_t startedStep, uint32_t serial, size_t step);

} // namespace openblack::creature_cast_moves
