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

#include <memory>
#include <optional>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/MapCoords.h"
#include "Creature/CreatureLocomotion.h"
#include "RoutePlanner/RouteFollower.h"

namespace openblack::ecs::components
{

/// How a creature is getting about: where it is going, the route it follows there, how fast it goes and what its legs
/// play. It moves once a game turn and is drawn between where it was and where it is by how far through the turn the
/// frame is.
struct CreatureLocomotion
{
	enum class Motion : uint8_t
	{
		Standing,
		/// Waiting for its route to be planned, fidgeting if it takes long
		Planning,
		/// Playing a confused fidget while it waits
		Confused,
		/// Pointing at where its route is heading while it waits, turning to face it first when it is far round
		Pointing,
		/// Turning on the spot
		Turning,
		/// Stepping off sideways or backwards into a walk
		Stepping,
		Walking,
	};
	Motion motion {Motion::Standing};
	/// Whether its heading has been read from where it faces
	bool started {false};
	float heading {0.0f};
	/// The heading it turns or steps towards
	float targetHeading {0.0f};
	/// Units a second
	float speed {0.0f};
	/// The fraction of its top speed it is asked to go at
	float fraction {0.0f};
	/// Its speeds, for the size it is drawn at
	creature_locomotion::Speeds speeds {};
	/// The scale its body is drawn at, mesh units to the world's (smaller in its temple's pen), and how far round it
	/// keeps clear of things at its own size
	float scale {1.0f};
	float radius {5.0f};

	/// Where it is going, and how close counts as arriving
	std::optional<glm::vec2> destination;
	/// The place it last set off to, kept after it arrives or stops: a map position with a height above the land. It
	/// starts as the place it is made at. A walk to a point sets it to that point; a walk to a thing sets it to the
	/// thing's place, and to the point on the land once its route starts. The scripts read it as its destination
	map_coords::MapCoords lastDestination {};
	creature_locomotion::Ring ring {};
	/// What plans its route and walks it along, made at its first move. The follower keeps a pointer to itself, so it
	/// lives behind one and the component can only be moved.
	std::unique_ptr<route_planner::RouteFollower> follower;
	/// Its route is planned and it can set off once it has finished what its body plays
	bool routeReady {false};
	/// The first search of a walk from standing is yet to run
	bool firstSearch {false};
	/// The things the last first search met that the creature could clear out of its way, in the order met, at most 16;
	/// emptied as each first search starts
	std::vector<entt::entity> met;
	/// The search turns its follower takes a game turn after a walk's first: 16 from its making, then each turn's share
	/// (CreatureLocomotionSystemInterface::ShareSearchTurns); a fresh follower takes the same
	int32_t searchTurns {creature_locomotion::k_SearchTurnsPerUpdate};
	/// How the follower's last plan ended, as it reports it (RouteFollower::DoneFn), or -1 before it reports
	int32_t planEnd {-1};
	/// Whether the last move failed: nowhere to stand there, or no way there
	bool failed {false};
	/// Turning to face a point without going anywhere
	bool facingOnly {false};
	/// Stopped on its way: it goes on along what is left of its route, cut short where it can stop, until it stands,
	/// and turns nowhere meanwhile
	bool braking {false};
	/// A turn on the spot to this heading, asked for while its body was playing an action: it starts once the body is
	/// free
	std::optional<float> turnAfterAction;
	/// Following something, keeping within a distance of it
	std::optional<entt::entity> following;
	float followDistance {0.0f};

	/// A turn on the spot or a step: the two animations blended, how far through it is and how long it lasts, where
	/// it takes the root in mesh units (a step's blend of its two moves at the blended stride's length), the heading it
	/// started at, and the route's heading as last seen: a step follows the route's turns with its heading, turn by
	/// turn
	struct Move
	{
		std::optional<creature_locomotion::Pair> animations;
		float timeMs;
		float durationMs;
		glm::vec3 displacement;
		float startHeading;
		float routeHeading;
	};
	std::optional<Move> move;
	/// The walk animation's time, which the run keeps in step with
	float walkTimeMs {0.0f};
	/// How far it moved this turn
	float distance {0.0f};

	/// Fidgets while waiting for a route: milliseconds to the next, and whether it has had its first
	float fidgetMs {0.0f};
	bool fidgeted {false};
	/// Where the creature looks for its route while it waits: the tip of the route being searched, or else its
	/// destination, taken afresh once its milliseconds run below nothing
	glm::vec3 routeLook {0.0f};
	float routeLookMs {0.0f};
	/// The point at the route while it waits: what it points at, the pointing animations' time, whether its turn to face
	/// the point is over, whether its arm is coming down, and the side it points with
	struct RoutePoint
	{
		glm::vec3 point {0.0f};
		float timeMs {0.0f};
		bool ready {false};
		bool ending {false};
		bool mirrored {false};
	};
	std::optional<RoutePoint> routePoint;

	/// Where it was at the start of this turn and where it is at its end, drawn between them
	glm::vec3 fromPosition {0.0f};
	glm::vec3 toPosition {0.0f};
	float fromHeading {0.0f};
	float toHeading {0.0f};
	/// What its legs play over this turn: each animation's time at the start of the turn, how far it moves on by the
	/// end, and its weight
	struct Track
	{
		size_t animation;
		float fromMs;
		float advanceMs;
		float durationMs;
		float weight;
		bool looping;
		/// Played at the breath's point instead, as standing is
		bool breathing;
		/// The first of a turn's or a step's two tracks, which are drawn as one animation: the second's animation,
		/// how far towards it, and the times through the blend's own length
		struct Pair
		{
			size_t to;
			float weight;
			float fromMs;
			float advanceMs;
			float durationMs;
		};
		std::optional<Pair> pair {};
		/// Played mirrored, left to right
		bool mirrored {false};
	};
	std::vector<Track> tracks;
	/// The walk's or the run's tracks the last turn of the leg gave, which a turn at no speed keeps as they were
	std::vector<Track> lastGait;
	/// A turn on the spot with its spins blended, this turn's step of it in whole milliseconds: the blend's time before
	/// and after the step and its length (kept for the sounds, also on the step that ends the turn)
	struct SpinStep
	{
		int32_t fromMs;
		int32_t toMs;
		int32_t blendMs;
	};
	std::optional<SpinStep> spinStep;
	/// The arm coming down at the end of a point made while it waits for its route: on that turn only, the high left
	/// pointing animation's step in whole milliseconds, from the point's time to that plus the step, cut at the
	/// animation's end (kept for the sounds)
	struct PointEndStep
	{
		int32_t fromMs;
		int32_t toMs;
	};
	std::optional<PointEndStep> pointEndStep;
};

/// Whether the creature is in its move: from the wait for its route, through its fidgets, turns and steps, to its walk.
/// A turn on the spot to face a point is not part of a move. The body's needs count a creature in its move as a creature
/// that moves.
[[nodiscard]] inline bool InMove(const CreatureLocomotion& self)
{
	using Motion = CreatureLocomotion::Motion;
	return self.motion != Motion::Standing && !(self.motion == Motion::Turning && self.facingOnly);
}

} // namespace openblack::ecs::components
