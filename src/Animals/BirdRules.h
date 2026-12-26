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

#include <functional>
#include <span>

#include "3D/MapCoords.h"
#include "Enums.h"

// The land's birds: what a creature may do to one, and the doves or bats about a temple. The pure rules: the systems
// apply them
namespace openblack::animals::birds
{

/// A creature can pick a bird up only while it is less than a metre above the land: one on the ground, as a dead one
inline constexpr float k_CreaturePickUpBelow = 1.0f;
[[nodiscard]] bool CreatureCanPickUp(float heightAboveLand);
/// A creature can stamp on a bird only while it is lower above the land than a quarter of the creature's height
inline constexpr float k_CreatureStompBelowShare = 0.25f;
[[nodiscard]] bool CreatureCanStompOn(float heightAboveLand, float creatureHeight);

/// Whether setting an animal moving (its move state now, the state it is to reach after) picks the move state's clip:
/// every animal does, but the birds (the doves and every kind made as one: crows, swallows, pigeons, seagulls, bats,
/// vultures and the spells' doves and bats), whose own setting of the two states keeps the clip they are playing
[[nodiscard]] bool MovingPicksAClip(AnimalInfo kind);

// The temple's birds

/// The temple's flock is seen to every hundred turns of the game
inline constexpr uint32_t k_TempleFlockEvery = 100;
/// It wanders up to 30 m about the temple, its followers within 15 m of their leader
inline constexpr float k_TempleFlockReach = 30.0f;
inline constexpr float k_TempleFlockDistance = 15.0f;
/// Doves about a good temple, bats about an evil one: a player of no alignment at all counts as good
[[nodiscard]] AnimalInfo TempleBirdKind(float alignment);
/// How many birds a temple has: its most (the temple's table) by how far its player is from neutral, none while the
/// temple is unbuilt
[[nodiscard]] uint32_t TempleBirdCount(float alignment, uint32_t most, bool built);
/// The flock moves one bird towards its count each time it is seen to
enum class TempleFlockStep : uint8_t
{
	None,
	AddOne,
	RemoveOne,
};
[[nodiscard]] TempleFlockStep StepTowards(uint32_t members, uint32_t count);
/// The height the temple's birds fly about: as high as the temple's model stands, scaled, and 10 m more
[[nodiscard]] float TempleFlockHeight(float scale, float modelHeight);

// A bird's legs

/// The height of a bird's next leg: its last leg's goal height plus the kind's variance, less the draw of up to twice
/// the variance (GameFloatRand); kept only strictly between the flock's height plus the kind's least and plus its most,
/// else the flock's height. Its own height on the way does not count
[[nodiscard]] float NextLegAltitude(float lastGoalAltitude, float variance, float draw, float flockAltitude, float altitudeMin,
                                    float altitudeMax);

// A follower's place in the flock

/// A follower's slot in the formation about its leader: a row and a column, in 10 m steps
struct FormationSlot
{
	int32_t row;
	int32_t column;
};
/// The slot of the member at a place in the flock's list (0 the newest member, the leader the last), from the flock's
/// size less that place: the squares grow outwards, odd and even places on either side
[[nodiscard]] FormationSlot FormationSlotOf(int32_t members, int32_t indexFromNewest);
/// A member's place in its flock counted from the newest, as the game walks its list from its first (newest) member to
/// the member: `members` from the oldest (the leader) to the newest; -1 for one not in the list, which the formation then
/// places as the game does (FormationSlotOf of the members and -1)
template <typename Member>
[[nodiscard]] int32_t IndexFromNewest(std::span<const Member> members, Member member)
{
	for (size_t i = members.size(); i-- > 0;)
	{
		if (members[i] == member)
		{
			return static_cast<int32_t>(members.size() - 1 - i);
		}
	}
	return -1;
}
/// The point a follower flies to for its slot: the slot turned by the way from the follower to its leader and a quarter
/// turn, laid out from the leader in 10 m steps (the row's on x, the column's on z), each rounded to a float before the
/// leader's metres are added, and truncated back to map coordinates. The point's altitude is 0
[[nodiscard]] map_coords::MapCoords FormationGoal(FormationSlot slot, const map_coords::MapCoords& follower,
                                                  const map_coords::MapCoords& leader);

// A bird's height on the way

/// A bird never flies lower than this above the land
inline constexpr float k_LowestFlight = 2.0f;
/// The height above the land of a bird going to a goal lower than k_LowestFlight: it steps towards the goal's height by
/// its kind's change a turn, and stays put within a change of it
[[nodiscard]] float LowGoalStep(float altitude, float goalAltitude, float change);
/// The height above the land of a bird going to a higher goal, after its turn's step: its absolute height steps towards
/// the goal's (the land under the goal plus the goal's height) by its kind's change and stays put within a change of it,
/// so it does not follow the hills; then it is taken above the land where it is now, at least k_LowestFlight
[[nodiscard]] float HighGoalStep(float absolute, float goalAbsolute, float change, float landNow);

// Where a bird may go

/// The square a point lies in for a bird's way: its metres cut to whole ones, then to the middle of their 16 m square
/// (a sixteenth taken towards zero, so -15..15 m all fall in one square)
[[nodiscard]] int32_t WaySquareCentre(int32_t fixed);
/// Whether a bird may go from where it is to a point: the way is walked from the point's square towards the bird's, a
/// square at a time along whichever way lags behind the straight line (the longer one when they are level), and every
/// square passed after the point's own must lie over a cell of the map (0..`lastCell` each way, the land's last cell:
/// 511 on the original's maps) that a land block holds. Equal squares need nothing
[[nodiscard]] bool LandAllTheWay(const map_coords::MapCoords& to, const map_coords::MapCoords& from, int32_t lastCell,
                                 const std::function<bool(int32_t cellX, int32_t cellZ)>& hasBlock);
/// The same on the original's maps (cells 0..511)
[[nodiscard]] bool LandAllTheWay(const map_coords::MapCoords& to, const map_coords::MapCoords& from,
                                 const std::function<bool(int32_t cellX, int32_t cellZ)>& hasBlock);

} // namespace openblack::animals::birds
