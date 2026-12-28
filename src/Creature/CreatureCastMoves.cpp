/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureCastMoves.h"

#include <cmath>

#include <algorithm>
#include <limits>
#include <optional>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x3.hpp>

#include "3D/ObjectMatrix.h"
#include "Common/GameDistance.h"
#include "Common/X87Vector.h"
#include "Creature/CreatureLocomotion.h"
#include "Creature/CreatureMorph.h"

using namespace openblack;
using namespace openblack::creature_cast_moves;

namespace
{
/// Walking up to something much lower than this share of its own height, the creature keeps clear of it by most of its
/// own radius less; up to that height less and less, and past it by this much
constexpr float k_LowThingShare = 0.8f;
/// A creature getting away from a thing no further than this from it goes along x
constexpr float k_OnTopOfThing = 0.0001f;
constexpr float k_LowThingKeep = 0.7f;
constexpr float k_TallerThingKeep = 0.3f;
constexpr float k_TallThingKeep = 0.4f;
/// A tree is walked up to within this share of its radius, at most this close
constexpr float k_TreeShare = 0.1f;
constexpr float k_TreeMost = 0.25f;

// The game's 3 by 3 products, for row vectors: m[r][c] is row r's cell c (affine's convention). Each cell is a sum of
// three float products, added in one of two orders
float FirstOrder(const glm::mat3& a, const glm::mat3& b, int r, int c)
{
	return ((a[r][2] * b[2][c]) + (a[r][1] * b[1][c])) + (a[r][0] * b[0][c]);
}
float SecondOrder(const glm::mat3& a, const glm::mat3& b, int r, int c)
{
	return ((a[r][0] * b[0][c]) + (a[r][2] * b[2][c])) + (a[r][1] * b[1][c]);
}

/// a times b as the game multiplies its matrices: the first column in the first order, the other two in the second
glm::mat3 Product(const glm::mat3& a, const glm::mat3& b)
{
	glm::mat3 m;
	for (int r = 0; r < 3; ++r)
	{
		m[r][0] = FirstOrder(a, b, r, 0);
		m[r][1] = SecondOrder(a, b, r, 1);
		m[r][2] = SecondOrder(a, b, r, 2);
	}
	return m;
}

/// A bone's rest rotation times its keyframe's: every cell in the first order
glm::mat3 RestTimesTurn(const glm::mat3& a, const glm::mat3& b)
{
	glm::mat3 m;
	for (int r = 0; r < 3; ++r)
	{
		for (int c = 0; c < 3; ++c)
		{
			m[r][c] = FirstOrder(a, b, r, c);
		}
	}
	return m;
}

/// That times the parent's inverse rest rotation: the first two rows as Product, the third in the first order
glm::mat3 TimesParentInverse(const glm::mat3& a, const glm::mat3& b)
{
	glm::mat3 m = Product(a, b);
	for (int c = 0; c < 3; ++c)
	{
		m[2][c] = FirstOrder(a, b, 2, c);
	}
	return m;
}

/// A point t moved as a bone under a parent turned by b and placed at p: x in the first order, y and z in the second,
/// then the parent's place added
glm::vec3 Moved(const glm::vec3& t, const glm::mat3& b, const glm::vec3& p)
{
	return {((t[2] * b[2][0]) + (t[1] * b[1][0])) + (t[0] * b[0][0]) + p.x,
	        ((t[0] * b[0][1]) + (t[2] * b[2][1])) + (t[1] * b[1][1]) + p.y,
	        ((t[0] * b[0][2]) + (t[2] * b[2][2])) + (t[1] * b[1][2]) + p.z};
}

/// The inverse of a rotation, as the game inverts its matrices
glm::mat3 InverseRows(const glm::mat3& m)
{
	return glm::mat3(affine::Inverse(glm::mat4x3(m)));
}

/// Where each bone is in a list of the bones an animation turns or moves, or nothing for those it doesn't
std::vector<std::optional<size_t>> Slots(std::span<const uint32_t> joints, size_t count)
{
	std::vector<std::optional<size_t>> slots(count);
	for (size_t slot = 0; slot < joints.size(); ++slot)
	{
		if (joints[slot] < count)
		{
			slots[joints[slot]] = slot;
		}
	}
	return slots;
}
} // namespace

float creature_cast_moves::BoneReach(const skeletal_animation::Animation& stand, std::span<const uint32_t> parents,
                                     std::span<const glm::mat4> restLocals)
{
	const auto count = std::min(parents.size(), restLocals.size());
	if (count == 0 || stand.frames.empty())
	{
		return 0.0f;
	}
	const auto parentOf = [&parents](size_t bone) -> std::optional<size_t> {
		const auto parent = parents[bone];
		return parent != skeletal_animation::k_NoParent && parent < bone ? std::optional<size_t>(parent) : std::nullopt;
	};
	const glm::mat3 identity(1.0f);

	// The rest bones under their parents, back to relative to their parents, then under their parents again
	std::vector<glm::mat3> composed(count);
	for (size_t i = 0; i < count; ++i)
	{
		const auto parent = parentOf(i);
		composed[i] = Product(glm::mat3(restLocals[i]), parent ? composed[*parent] : identity);
	}
	std::vector<glm::mat3> relative(count);
	for (size_t i = count; i-- > 0;)
	{
		const auto parent = parentOf(i);
		relative[i] = Product(composed[i], InverseRows(parent ? composed[*parent] : identity));
	}
	std::vector<glm::mat3> rest(count);
	std::vector<glm::mat3> inverseRest(count);
	for (size_t i = 0; i < count; ++i)
	{
		const auto parent = parentOf(i);
		rest[i] = Product(relative[i], parent ? rest[*parent] : identity);
		inverseRest[i] = InverseRows(rest[i]);
	}

	// The first keyframe, each bone under its parent, the root at the origin
	const auto rotated = Slots(stand.rotatedJoints, count);
	const auto translated = Slots(stand.translatedJoints, count);
	const auto& frame = stand.frames.front();
	std::vector<glm::mat3> rotations(count);
	std::vector<glm::vec3> positions(count);
	for (size_t i = 0; i < count; ++i)
	{
		// a bone the stand does not turn keeps no turn: not the game's default frame (BoneReach)
		glm::mat3 turn = identity;
		if (const auto slot = rotated[i]; slot && *slot < frame.eulerAngles.size())
		{
			const auto& angles = frame.eulerAngles[*slot];
			float y = 0.0f;
			float x = 0.0f;
			float z = 0.0f;
			affine::DecomposeYXZ(affine::RotationYXZ(angles.y, angles.x, angles.z), y, x, z);
			turn = affine::RotationYXZ(y, x, z);
			affine::NormaliseRows(turn);
		}
		glm::mat3 local = RestTimesTurn(rest[i], turn);
		const auto parent = parentOf(i);
		if (i != 0 && parent)
		{
			local = TimesParentInverse(local, inverseRest[*parent]);
		}
		glm::vec3 translation(0.0f);
		if (const auto slot = translated[i]; slot && *slot < frame.translations.size())
		{
			translation = frame.translations[*slot];
		}
		rotations[i] = Product(local, parent ? rotations[*parent] : identity);
		positions[i] =
		    Moved(translation, parent ? rotations[*parent] : identity, parent ? positions[*parent] : glm::vec3(0.0f));
	}
	return creature_morph::Reach(positions);
}

bool creature_cast_moves::SameDestination(glm::vec2 before, glm::vec2 now)
{
	const auto offset = now - before;
	return (offset.x * offset.x) + (offset.y * offset.y) < k_SameDestinationSquared;
}

float creature_cast_moves::RoutePlanRadius(float radius, float height, bool tree, float creatureHeight, float creatureRadius)
{
	if (tree)
	{
		return std::min(k_TreeShare * radius, k_TreeMost);
	}
	return radius - creatureRadius * RoutePlanKeep(height, creatureHeight);
}

float creature_cast_moves::RoutePlanKeep(float height, float creatureHeight)
{
	const float low = creatureHeight * k_LowThingShare;
	// the share of the height first, then of the keep; a height that is not a number takes the curve
	return height > low ? k_TallThingKeep : k_LowThingKeep - (height / low) * k_TallerThingKeep;
}

bool creature_cast_moves::Arrived(float distance, float creatureRadius, float routeRadius, float keep)
{
	return distance < k_ArrivalMargin * (creatureRadius + routeRadius + keep);
}

bool creature_cast_moves::ArrivedNear(glm::vec2 creature, glm::vec2 thing, float creatureRadius, float routeRadius, float keep)
{
	return Arrived(game_math::GetDistanceInMetres(creature, thing), creatureRadius, routeRadius, keep);
}

creature_cast_moves::StuckLook creature_cast_moves::GoingNearStuck(uint32_t count, float movedSinceMark,
                                                                   bool controlledByScript)
{
	if (controlledByScript)
	{
		return StuckLook::None;
	}
	if (count % k_StuckTurns == 0)
	{
		return StuckLook::Mark;
	}
	return count % k_StuckTurns == k_StuckTurns - 1 && movedSinceMark < k_StuckDistance ? StuckLook::GiveUp : StuckLook::None;
}

creature_cast_moves::WalkStart creature_cast_moves::WalkStartOf(bool started, bool destinationValid)
{
	if (!destinationValid)
	{
		return WalkStart::NoWay;
	}
	return started ? WalkStart::Walking : WalkStart::TryAgain;
}

float creature_cast_moves::GetAwayDistance(float keep, std::optional<float> thingRadius)
{
	return keep + (thingRadius.has_value() ? *thingRadius * k_GetAwayRadii : 0.0f);
}

bool creature_cast_moves::FarEnoughAway(glm::vec2 thing, glm::vec2 creature, float far)
{
	return !(game_math::GetDistanceInMetres(thing, creature) < far);
}

glm::vec3 creature_cast_moves::GetAwayPoint(const glm::vec3& creature, const glm::vec3& thing, float distance)
{
	// Right on top of it, by the game's distance between the two map positions, it goes along x
	glm::vec3 direction {1.0f, 0.0f, 0.0f};
	if (game_math::GetDistanceInMetres(thing, creature) > k_OnTopOfThing)
	{
		// Straight away from the thing, made one long by one over the length, its squares added z, y, then x; a zero
		// way stays zero
		direction = creature - thing;
		if (direction != glm::vec3(0.0f))
		{
			direction *= 1.0f / game_math::x87::LengthZyx(direction);
		}
	}
	return creature + direction * distance;
}

int32_t creature_cast_moves::ClearAreaCellsFor(float searchRadius)
{
	return static_cast<int32_t>(static_cast<uint32_t>(searchRadius / k_CellSize + 1.0f));
}

bool creature_cast_moves::CanFightAround(const FightAroundThing& thing, float standingHeight)
{
	if (thing.living || !thing.hasModel)
	{
		return true;
	}
	if (thing.storagePitOrTownCentre || thing.height > standingHeight)
	{
		return false;
	}
	return thing.abode || thing.movable;
}

std::optional<glm::vec2> creature_cast_moves::FindClearArea(glm::vec2 point, float width, const ClearCell& clear, int32_t cells)
{
	// The point as the game holds it, in map coordinates: the window is centred on its cell
	const auto pos = map_coords::FromMetres(point);
	const auto centreX = static_cast<int32_t>(map_coords::CellOf(pos.x));
	const auto centreZ = static_cast<int32_t>(map_coords::CellOf(pos.z));
	const int32_t side = cells;
	const int32_t originX = centreX - side / 2;
	const int32_t originZ = centreZ - side / 2;
	std::vector<bool> open(static_cast<size_t>(side * side));
	for (int32_t z = 0; z < side; ++z)
	{
		for (int32_t x = 0; x < side; ++x)
		{
			open.at(static_cast<size_t>(x + z * side)) = clear(originX + x, originZ + z);
		}
	}
	// A square of cells as wide as the area, rounded up to whole cells
	const auto whole = static_cast<int32_t>(width);
	const int32_t across = static_cast<int32_t>(width / k_CellSize) + (whole % static_cast<int32_t>(k_CellSize) != 0 ? 1 : 0);
	const float half = width * 0.5f;
	const auto inDisc = [&](int32_t i, int32_t j) {
		const float dx = half - (static_cast<float>(i) * k_CellSize + k_CellSize * 0.5f);
		const float dz = half - (static_cast<float>(j) * k_CellSize + k_CellSize * 0.5f);
		return dx * dx + dz * dz <= 0.25f * width * width;
	};
	std::optional<map_coords::MapCoords> best;
	float nearest = std::numeric_limits<float>::max();
	for (int32_t a = 0; a < side - across; ++a)
	{
		for (int32_t b = 0; b < side - across; ++b)
		{
			bool fits = true;
			for (int32_t i = 0; i < across && fits; ++i)
			{
				for (int32_t j = 0; j < across && fits; ++j)
				{
					fits = !inDisc(i, j) || open.at(static_cast<size_t>(a + i + (b + j) * side));
				}
			}
			if (!fits)
			{
				continue;
			}
			const auto candidate = ClearAreaMiddle({originX + a, originZ + b}, width);
			// The game's distance in metres, through its table: two middles it puts equally near keep the first
			const float distance = game_math::GetDistanceInMetres(pos, candidate);
			if (distance < nearest)
			{
				nearest = distance;
				best = candidate;
			}
		}
	}
	if (!best.has_value())
	{
		return std::nullopt;
	}
	return map_coords::ToMetres(*best);
}

std::optional<map_coords::MapCoords> creature_cast_moves::FirstClearCell(const map_coords::MapCoords& from, int32_t cells,
                                                                         const ClearCell& clear, uint32_t mapSide)
{
	auto coords = from;
	map_coords::Spiral spiral;
	for (int32_t count = cells * cells; count != 0; --count)
	{
		if (map_coords::InBounds(coords, mapSide))
		{
			const auto cell = map_coords::Cell(coords);
			if (clear(cell.x, cell.y))
			{
				// the cell's own corner: its column and row with no fraction
				const auto corner = [](int32_t at) {
					return static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(at)) << 16u);
				};
				return map_coords::MapCoords {corner(cell.x), corner(cell.y), 0.0f};
			}
		}
		map_coords::AddCells(coords, spiral.Next());
	}
	return std::nullopt;
}

map_coords::MapCoords creature_cast_moves::ClearAreaMiddle(glm::ivec2 corner, float width)
{
	const float half = width * 0.5f;
	// The corner cell's edge in metres (a whole cell is exact), the half added, and the sum turned back into map units
	// as the utility functions turn metres into them; the cell is the 16-bit word a map coordinate keeps
	const auto along = [half](int32_t cell) {
		const auto edge = static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(cell)) << 16u);
		return map_coords::MetresToFixedExact(map_coords::ToMetres(edge) + half);
	};
	return {along(corner.x), along(corner.y), 0.0f};
}

bool creature_cast_moves::Facing(glm::vec2 creature, float heading, glm::vec2 point)
{
	// The way from the creature's map position to the point's, each made metres first; its length adds x, then z
	const auto offset =
	    map_coords::ToMetres(map_coords::FromMetres(point)) - map_coords::ToMetres(map_coords::FromMetres(creature));
	if (glm::length(offset) < k_OnTopDistance)
	{
		return true;
	}
	// The heading of that way, less the creature's, as a float wrapped once
	const float off = affine::WrapAngle(creature_locomotion::HeadingFromDirection(offset) - heading);
	return !(std::abs(off) > k_FacingRadians);
}

bool creature_cast_moves::BlocksCell(const CollideCircle& circle, int32_t x, int32_t z)
{
	const glm::vec2 middle {static_cast<float>(x) * k_CellSize + k_CellSize * 0.5f,
	                        static_cast<float>(z) * k_CellSize + k_CellSize * 0.5f};
	return glm::distance(middle, circle.centre) - circle.radius < k_ClearOfThings;
}

std::optional<glm::vec2> creature_cast_moves::WithinKeptArea(std::optional<glm::vec2> found, glm::vec2 centre, float radius,
                                                             bool confined)
{
	if (found.has_value() && confined && game_math::GetDistanceInMetres(*found, centre) > radius)
	{
		return std::nullopt;
	}
	return found;
}

bool creature_cast_moves::BelongsToStep(uint32_t startedSerial, uint32_t startedStep, uint32_t serial, size_t step)
{
	return startedSerial == serial && startedStep == step;
}
