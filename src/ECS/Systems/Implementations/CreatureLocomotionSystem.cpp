/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "CreatureLocomotionSystem.h"

#include <cmath>
#include <cstdint>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtx/vec_swizzle.hpp>
#include <glm/mat3x3.hpp>
#include <spdlog/spdlog.h>

#include "3D/CreatureBody.h"
#include "3D/L3DMesh.h"
#include "3D/LandAvoid.h"
#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "3D/ObjectMatrix.h"
#include "Common/GameRandom.h"
#include "Creature/CreatureAnimation.h"
#include "Creature/CreatureCastMoves.h"
#include "Creature/CreatureClearWay.h"
#include "Creature/CreatureLayers.h"
#include "Creature/CreatureLocomotion.h"
#include "Creature/CreatureMorph.h"
#include "Creature/CreatureObjectActions.h"
#include "Creature/CreatureRig.h"
#include "Creature/CreatureTurnPose.h"
#include "CreatureMindSystemDetail.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureBody.h"
#include "ECS/Components/CreatureDrawPose.h"
#include "ECS/Components/CreatureLocomotion.h"
#include "ECS/Components/CreatureMind.h"
#include "ECS/Components/CreatureNeeds.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/CreatureTurnPose.h"
#include "ECS/Components/Fixed.h"
#include "ECS/Components/Transform.h"
#include "ECS/CreaturePose.h"
#include "ECS/MobileDrawing.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/Registry.h"
#include "ECS/RoutePlanWorld.h"
#include "ECS/Systems/CreatureAudioSystemInterface.h"
#include "ECS/Systems/CreatureFightSystemInterface.h"
#include "ECS/Systems/CreatureMindSystemInterface.h"
#include "ECS/Systems/LeashSystemInterface.h"
#include "ECS/ToBeDeleted.h"
#include "GameClock.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Resources/ResourcesInterface.h"
#include "RoutePlanner/RouteFollower.h"
#include "Sound/AnimEffectKeys.h"

using namespace openblack;
using namespace openblack::ecs::systems;
using namespace openblack::ecs::components;
using openblack::creature::CreatureRig;
namespace locomotion = openblack::creature_locomotion;
using Motion = CreatureLocomotion::Motion;
using FollowerState = openblack::route_planner::RouteFollower::State;

namespace
{
/// A game turn's milliseconds and seconds, as the game's tick time sets them
float TurnMs()
{
	return static_cast<float>(game_clock::MsPerTurn());
}
float TurnSeconds()
{
	return TurnMs() / 1000.0f;
}
/// The follower moves a tenth of its speed at each step along its route
constexpr float k_FollowerStepSeconds = 0.1f;
/// Fidgets while waiting for a route: the first comes after this long, a look about is followed by a longer wait, and
/// a puzzled face is held this long
constexpr float k_FidgetMs = 3000.0f;
constexpr float k_LookAboutFidgetMs = 6000.0f;
constexpr float k_PuzzledMs = 2000.0f;
constexpr size_t k_PuzzledFace = creature_layers::animations::k_FirstFace + 6;
/// Following something, the walk is pointed anew once it has moved this far from where the walk heads
constexpr float k_FollowRetarget = 1.0f;
/// Looking for somewhere to stand after straying off where it can
constexpr float k_StraySearch = 1000.0f;
/// How far a point walk's far edge lies at least beyond its near one
constexpr float k_PointWalkOuterSpare = 0.01f;
/// What is known of a species without the game's creature tables: the ape's speeds
constexpr float k_DefaultSlowFraction = 0.5f;
constexpr float k_DefaultWalkFraction = 0.7f;
constexpr float k_DefaultRunFraction = 0.9f;
constexpr float k_DefaultRunAwayDistance = 50.0f;
/// Turning or stepping, the steps never move it less than this a turn
constexpr float k_Tiny = 1e-4f;

struct Fractions
{
	float slow;
	float walk;
	float run;
	float runAway;
};

Fractions FractionsOf(CreatureType species)
{
	if (Locator::infoConstants::has_value())
	{
		const auto& creatures = Locator::infoConstants::value().creature;
		const auto row = creature::InfoRow(species);
		if (row < creatures.size())
		{
			const auto& info = creatures.at(row);
			return {.slow = info.slowSpeed, .walk = info.walkSpeed, .run = info.runSpeed, .runAway = info.runAwayDistance};
		}
	}
	return {.slow = k_DefaultSlowFraction,
	        .walk = k_DefaultWalkFraction,
	        .run = k_DefaultRunFraction,
	        .runAway = k_DefaultRunAwayDistance};
}

/// The fraction of its top speed for a walk at a pace. The kept pace is the speed that the creature got last.
float PaceFraction(CreatureLocomotionSystemInterface::Pace pace, float kept, const Fractions& fractions)
{
	switch (pace)
	{
	case CreatureLocomotionSystemInterface::Pace::Run:
		return fractions.run;
	case CreatureLocomotionSystemInterface::Pace::Keep:
		return locomotion::KeptFraction(kept, fractions.walk);
	case CreatureLocomotionSystemInterface::Pace::Walk:
		break;
	}
	return fractions.walk;
}

/// Asked to set off on a walk, the body is to breathe faster, the faster still for a walk at its running speed; asked
/// to stop, it is to breathe at rest again. The body eases to it as its animations move on
void AskBreath(ecs::Registry& registry, entt::entity creature, std::optional<bool> running)
{
	auto* animation = registry.TryGet<CreatureAnimation>(creature);
	if (animation == nullptr)
	{
		return;
	}
	const auto size = ecs::creature_pose::DrawnSize(std::as_const(registry), creature);
	animation->breathTarget =
	    running.has_value() ? creature_animation::WalkBreathPeriod(size, *running) : creature_animation::BreathPeriod(size);
}

/// The species' animations, as its base mesh has them: the blends follow the base's lengths and moves
struct Moves
{
	const CreatureRig* rig {nullptr};

	[[nodiscard]] const skeletal_animation::Animation* Get(size_t index) const
	{
		if (rig == nullptr)
		{
			return nullptr;
		}
		const auto* animation = rig->GetAnimation(CreatureRig::Mesh::Base, index);
		return animation != nullptr && !animation->frames.empty() ? animation : nullptr;
	}
	[[nodiscard]] bool Has(size_t index) const { return Get(index) != nullptr; }
	/// An animation's frames, none when the species lacks it
	[[nodiscard]] int32_t FrameCount(size_t index) const
	{
		const auto* animation = Get(index);
		return animation != nullptr ? static_cast<int32_t>(animation->frames.size()) : 0;
	}
	[[nodiscard]] float Duration(size_t index) const
	{
		const auto* animation = Get(index);
		return animation != nullptr ? static_cast<float>(std::max(animation->duration, 1u)) : 1.0f;
	}
	/// An animation's own length, none when the species lacks it
	[[nodiscard]] std::optional<int32_t> Length(size_t index) const
	{
		const auto* animation = Get(index);
		return animation != nullptr ? std::optional(static_cast<int32_t>(animation->duration)) : std::nullopt;
	}
	[[nodiscard]] glm::vec2 Displacement(size_t index) const
	{
		const auto* animation = Get(index);
		return animation != nullptr ? glm::vec2(animation->displacement.x, animation->displacement.z) : glm::vec2(0.0f);
	}
	[[nodiscard]] locomotion::Cycle Cycle(size_t index) const
	{
		return {.durationMs = Duration(index), .stride = glm::length(Displacement(index))};
	}
	[[nodiscard]] bool CanWalk() const { return Has(locomotion::animations::k_Walk) && Has(locomotion::animations::k_Run); }
	[[nodiscard]] bool HasAll(size_t first) const { return Has(first) && Has(first + 1) && Has(first + 2); }
	/// A step's blend lasts its two animations' lengths blended, in whole milliseconds
	[[nodiscard]] float PairDuration(const locomotion::Pair& pair) const
	{
		return static_cast<float>(
		    locomotion::BlendedLength(Length(pair.from).value_or(0), Length(pair.to).value_or(0), pair.weight));
	}
	/// The whole move of a step's blend, up and down too, at the blended stride's length
	[[nodiscard]] glm::vec3 PairMove(const locomotion::Pair& pair) const
	{
		const auto step = [this](size_t index) {
			const auto* animation = Get(index);
			return animation != nullptr ? locomotion::StepMove {.move = animation->displacement, .stride = animation->stride}
			                            : locomotion::StepMove {.move = glm::vec3(0.0f), .stride = 0.0f};
		};
		return locomotion::BlendedMove(step(pair.from), step(pair.to), pair.weight);
	}
};

Moves MovesOf(CreatureType species)
{
	if (!Locator::resources::has_value())
	{
		return {};
	}
	const auto& rigs = Locator::resources::value().GetCreatureRigs();
	const auto id = creature::GetRigId(species);
	return {.rig = rigs.Contains(id) ? &*rigs.Handle(id) : nullptr};
}

float HeightAt(glm::vec2 point)
{
	return Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetHeightAt(point) : 0.0f;
}

/// Whether a creature can stand at a point: k_CreatureRadius for a destination, k_CreatureTurningRadius for where it
/// is as it walks
bool IsValid(glm::vec2 point, float radius)
{
	return land_avoid::IsPosValid(glm::vec3(point.x, 0.0f, point.y), radius);
}

/// The creature's size and speeds this turn. Its speeds and its stride follow the size it is drawn at (smaller in its
/// temple's pen); the radius it keeps clear by stays its own size's
void Measure(CreatureLocomotion& self, const ecs::Registry& registry, entt::entity entity, const Creature& /*creature*/,
             const Transform& /*transform*/)
{
	self.speeds = locomotion::SpeedsFor(ecs::creature_pose::GivenSize(registry, entity));
	// and the speed it goes at kept within its running speed for that size, as the size is set each turn: a creature
	// coming into its pen at speed is slowed at once to the pen size's running speed
	self.speed = std::min(self.speed, self.speeds.run);
	self.scale = std::abs(ecs::creature_pose::DrawnScale(registry, entity).x);
	// its radius on the ground, as the body keeps it (its 2D radius at its size), which the slope is measured over
	self.radius = ecs::object::Get2DRadius(entity);
}

void SetIdle(CreatureLocomotion& self)
{
	self.motion = Motion::Standing;
	self.speed = 0.0f;
	self.move.reset();
	self.tracks.clear();
	self.routePoint.reset();
}

/// The follower is kept while it is idle; one that is planning or following a route is dropped. A walk from standing
/// starts with a fresh one either way
void DropRoute(CreatureLocomotion& self)
{
	if (self.follower != nullptr && self.follower->GetState() != FollowerState::Idle)
	{
		self.follower.reset();
	}
	self.routeReady = false;
	self.planEnd = -1;
}

void ClearWalk(CreatureLocomotion& self)
{
	SetIdle(self);
	DropRoute(self);
	self.braking = false;
	self.destination.reset();
	self.facingOnly = false;
	self.turnAfterAction.reset();
}

glm::vec2 PositionOf(const CreatureLocomotion& self)
{
	return glm::xz(self.toPosition);
}

void PlaceAt(CreatureLocomotion& self, glm::vec2 point)
{
	self.toPosition = glm::vec3(point.x, HeightAt(point), point.y);
}

/// Put back at a point outside a walk: its Transform goes there at once and it is drawn there with no slide
void SnapTo(entt::entity creature, CreatureLocomotion& self, glm::vec2 point)
{
	PlaceAt(self, point);
	self.fromPosition = self.toPosition;
	ecs::creature_pose::CommitTurnPose(creature, self.toPosition, self.heading);
	ecs::NotifyTeleported(creature);
}

/// The follower reports how its plan ended to the creature it walks
void RecordPlanEnd(int32_t context, int32_t code)
{
	if (!Locator::entitiesRegistry::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	const auto creature = static_cast<entt::entity>(context);
	if (registry.Valid(creature) && std::as_const(registry).AllOf<CreatureLocomotion>(creature))
	{
		registry.Get<CreatureLocomotion>(creature).planEnd = code;
	}
}

/// How far along its route the creature is bound to go before a re-planned route can turn off it: a hair while it
/// turns on the spot, what is left of its step's move while it steps off, and nothing while it walks or waits
float FollowerStopDistance(int32_t context)
{
	if (!Locator::entitiesRegistry::has_value())
	{
		return 0.0f;
	}
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	const auto creature = static_cast<entt::entity>(context);
	const auto* self = registry.Valid(creature) ? registry.TryGet<const CreatureLocomotion>(creature) : nullptr;
	if (self == nullptr)
	{
		return 0.0f;
	}
	switch (self->motion)
	{
	case Motion::Turning:
		return locomotion::k_TurningStopDistance;
	case Motion::Stepping:
		if (!self->move.has_value() || self->follower == nullptr)
		{
			return 0.0f;
		}
		return locomotion::SteppingStopDistance(self->move->displacement, self->scale, self->follower->GetAlongNode());
	default:
		return 0.0f;
	}
}

route_planner::RouteFollower& FreshFollower(entt::entity creature, CreatureLocomotion& self)
{
	self.follower = std::make_unique<route_planner::RouteFollower>();
	self.follower->Init(static_cast<int32_t>(entt::to_integral(creature)), &RecordPlanEnd, {}, &FollowerStopDistance,
	                    self.searchTurns);
	self.follower->SetIdle();
	return *self.follower;
}

bool RouteFinished(const CreatureLocomotion& self)
{
	return self.follower == nullptr || !self.follower->HasRoute();
}

/// Where the follower is after moving some distance along the route, which way it went and whether the route ended
struct Advanced
{
	glm::vec2 position;
	/// The route's own heading where the follower now is: along its straight, or round its arc
	float heading;
	bool finished;
	/// Whether the step took it on to the next node of the route
	bool newNode;
};

Advanced AdvanceAlongRoute(CreatureLocomotion& self, float distance)
{
	const auto before = PositionOf(self);
	if (self.follower == nullptr)
	{
		return {.position = before, .heading = self.heading, .finished = true};
	}
	auto& follower = *self.follower;
	const auto node = follower.GetCurrentNode();
	follower.SetSpeed(distance / k_FollowerStepSeconds);
	follower.MoveAlongRoute();
	const glm::vec2 after {follower.GetPosition().x, follower.GetPosition().z};
	// the follower's heading turns the other way round from the creature's
	return {.position = after,
	        .heading = -follower.GetHeading(),
	        .finished = !follower.HasRoute(),
	        .newNode = follower.GetCurrentNode() != node};
}

/// The two animations of a turn or step, through the same fraction of each
void TrackPair(CreatureLocomotion& self, const Moves& moves, float fromMs, float advanceMs)
{
	if (!self.move.has_value() || !self.move->animations.has_value())
	{
		return;
	}
	const auto& pair = *self.move->animations;
	const auto duration = self.move->durationMs;
	const auto first = self.tracks.size();
	for (const auto& [animation, weight] : {std::pair {pair.from, 1.0f - pair.weight}, std::pair {pair.to, pair.weight}})
	{
		const auto own = moves.Duration(animation);
		const auto ratio = duration > 0.0f ? own / duration : 0.0f;
		self.tracks.push_back({.animation = animation,
		                       .fromMs = fromMs * ratio,
		                       .advanceMs = advanceMs * ratio,
		                       .durationMs = own,
		                       .weight = weight,
		                       .looping = false,
		                       .breathing = false});
	}
	// They are drawn as one animation, the two blended keyframe by keyframe, through the blend's own length
	self.tracks.at(first).pair = CreatureLocomotion::Track::Pair {
	    .to = pair.to, .weight = pair.weight, .fromMs = fromMs, .advanceMs = advanceMs, .durationMs = duration};
}

/// Starts turning on the spot to the target heading: the spins of the turn's side blended by its angle, or without
/// them over the stand's length
void StartTurn(CreatureLocomotion& self, const Moves& moves, float startRouteHeading)
{
	// The original's yaw is minus the heading
	const auto spins =
	    locomotion::SpinsFor(-self.heading, -self.targetHeading, [&moves](size_t index) { return moves.Length(index); });
	self.motion = Motion::Turning;
	self.move = CreatureLocomotion::Move {
	    .animations = spins.has_value()
	                      ? std::optional(locomotion::Pair {.from = spins->from, .to = spins->to, .weight = spins->weight})
	                      : std::nullopt,
	    .timeMs = 0.0f,
	    .durationMs =
	        spins.has_value() ? static_cast<float>(spins->durationMs) : moves.Duration(locomotion::animations::k_Stand),
	    .displacement = glm::vec3(0.0f),
	    .startHeading = self.heading,
	    .routeHeading = startRouteHeading};
}

/// Turns on the spot or steps off along the route, or walks straight on, by how far round it is: towards where the
/// route's heading at the follower leads over the node it is on (locomotion::RouteStartTarget)
void BeginLeg(CreatureLocomotion& self, const Moves& moves)
{
	self.lastGait.clear();
	if (RouteFinished(self))
	{
		self.motion = Motion::Walking;
		return;
	}
	const auto position = PositionOf(self);
	const auto target =
	    locomotion::RouteStartTarget(position, self.follower->GetHeading(), self.follower->GetCurrentNodeLength());
	const auto offset = target - position;
	self.targetHeading = locomotion::HeadingFromDirection(offset);
	const auto angle = affine::WrapAngle(self.targetHeading - self.heading);
	const auto side = locomotion::SideOf(angle);
	const auto firstStep =
	    side == locomotion::Side::Right ? locomotion::animations::k_RightStep : locomotion::animations::k_LeftStep;
	locomotion::StartOptions options {.stepStrides = std::nullopt, .moving = true};
	if (moves.HasAll(firstStep))
	{
		options.stepStrides =
		    std::array {glm::length(moves.Displacement(firstStep)), glm::length(moves.Displacement(firstStep + 1)),
		                glm::length(moves.Displacement(firstStep + 2))};
	}
	const auto distanceInMesh = self.scale > 0.0f ? glm::length(offset) / self.scale : 0.0f;
	const auto start = locomotion::ChooseStart(angle, distanceInMesh, options);
	self.speed = 0.0f;
	switch (start.kind)
	{
	case locomotion::Start::Kind::Walk:
		self.motion = Motion::Walking;
		self.move.reset();
		break;
	case locomotion::Start::Kind::Step:
	{
		self.motion = Motion::Stepping;
		// The step lasts as long as the walk would take over its move along the way it sets off, at the walking speed
		// and the scale of the size it is drawn at; the blend's own length only for a step of fewer than two frames
		const auto move = moves.PairMove(*start.animations);
		const auto walked =
		    locomotion::StepPairDurationMs(move, moves.FrameCount(start.animations->from), angle, self.scale, self.speeds.walk);
		self.move = CreatureLocomotion::Move {.animations = start.animations,
		                                      .timeMs = 0.0f,
		                                      .durationMs = walked.has_value() ? static_cast<float>(*walked)
		                                                                       : moves.PairDuration(*start.animations),
		                                      .displacement = move,
		                                      .startHeading = self.heading,
		                                      .routeHeading = self.targetHeading};
		break;
	}
	case locomotion::Start::Kind::Turn:
		StartTurn(self, moves, self.targetHeading);
		break;
	}
}

void Arrive(CreatureLocomotion& self)
{
	ClearWalk(self);
	self.lastGait.clear();
	self.failed = false;
}

/// A step of a turn on the spot. Turning to face something, it is over once the heading is all but the target's, which
/// is checked first, so that a turn whose spins have ended is over at its next step; turning on the way, it sets off
/// along the route as soon as its time is up, walking in the same turn: true when it sets off. Its time goes on by the
/// body's animation step of the turn, in whole milliseconds (`stepMs`), as the game's turn does.
bool TurnStep(CreatureLocomotion& self, const Moves& moves, int32_t stepMs)
{
	auto& move = *self.move;
	if (self.facingOnly && locomotion::TurnIsOver(-self.heading, -self.targetHeading))
	{
		self.heading = self.targetHeading;
		ClearWalk(self);
		return false;
	}
	const auto advance = static_cast<float>(stepMs);
	const auto from = move.timeMs;
	if (move.animations.has_value())
	{
		move.timeMs = std::min(move.timeMs + advance, move.durationMs);
		// The spin's own root turns the body; its heading changes once the turn is over
		TrackPair(self, moves, from, move.timeMs - from);
		self.spinStep = CreatureLocomotion::SpinStep {.fromMs = static_cast<int32_t>(from),
		                                              .toMs = static_cast<int32_t>(from) + stepMs,
		                                              .blendMs = static_cast<int32_t>(move.durationMs)};
	}
	else
	{
		// The original's yaw is minus the heading
		self.heading = -locomotion::SpinlessYaw(-self.heading, -self.targetHeading, from, move.durationMs);
		move.timeMs = std::min(move.timeMs + advance, move.durationMs);
	}
	if (move.timeMs < move.durationMs)
	{
		return false;
	}
	self.heading = self.targetHeading;
	self.tracks.clear();
	if (self.facingOnly)
	{
		// Facing the way, the turn is over at its next step
		move.animations.reset();
		move.timeMs = 0.0f;
		return false;
	}
	self.move.reset();
	if (RouteFinished(self))
	{
		ClearWalk(self);
		return false;
	}
	// It walks on along the route from the start of its walk, without judging the way again
	self.motion = Motion::Walking;
	self.walkTimeMs = 0.0f;
	return true;
}

/// A turn of a step off. The creature steps a turn behind its follower: it reads the route's heading where the follower
/// got to by the last turn, is put where the follower was then, and only then the follower moves on by the step's move.
/// True when the step is over and it walks on in this same turn
bool StepOff(CreatureLocomotion& self, const Moves& moves)
{
	auto& move = *self.move;
	// the follower's heading turns the other way round from the creature's
	const auto routeHeading = self.follower != nullptr ? -self.follower->GetHeading() : move.routeHeading;

	// The route turning too far in that one turn ends the step: facing the route as it was, it goes back to the start
	// of the node it is on, to start again from there. A smaller turn is added to the step's heading at once
	const auto following = locomotion::StepHeadingFollowingRoute(self.heading, move.routeHeading, routeHeading);
	if (!following.has_value())
	{
		self.heading = move.routeHeading;
		self.speed = 0.0f;
		if (self.follower != nullptr)
		{
			self.follower->BackToNodeStart();
			PlaceAt(self, {self.follower->GetPosition().x, self.follower->GetPosition().z});
		}
		self.tracks.clear();
		self.move.reset();
		BeginLeg(self, moves);
		return false;
	}
	self.heading = *following;
	move.routeHeading = routeHeading;
	if (RouteFinished(self))
	{
		// the follower came to the route's end by the last turn: it stands where it is, facing the route
		self.heading = move.routeHeading;
		Arrive(self);
		return false;
	}

	const auto from = move.timeMs;
	if (from + TurnMs() >= move.durationMs)
	{
		// Over before it moves on: it walks on along the route in this same turn, at the step's speed, its walk taken up
		// by how far through the step it was
		const auto side = move.animations.has_value() && move.animations->from >= locomotion::animations::k_LeftStep
		                      ? locomotion::Side::Left
		                      : locomotion::Side::Right;
		self.walkTimeMs =
		    locomotion::WalkTimeAfterStep(from, move.durationMs, moves.Duration(locomotion::animations::k_Walk), side);
		self.heading = move.routeHeading;
		self.tracks.clear();
		self.move.reset();
		self.motion = Motion::Walking;
		return true;
	}
	move.timeMs = from + TurnMs();
	// The step's move for this turn carries it along the route: its follower goes at that move's speed
	const auto speed =
	    locomotion::StepFollowerSpeed(move.displacement, self.scale, static_cast<int32_t>(game_clock::MsPerTurn()),
	                                  static_cast<int32_t>(move.durationMs), -self.heading);
	self.speed = speed;
	self.distance = k_FollowerStepSeconds * speed;
	PlaceAt(self, {self.follower->GetPosition().x, self.follower->GetPosition().z});
	self.follower->SetSpeed(speed);
	self.follower->MoveAlongRoute();
	// The step's own root turns the body round towards the route as it steps; its heading follows once the step ends
	TrackPair(self, moves, from, move.timeMs - from);
	return false;
}

void Walk(entt::entity entity, CreatureLocomotion& self, const Moves& moves, float targetSpeed, float breathPhase)
{
	if (RouteFinished(self))
	{
		Arrive(self);
		return;
	}
	const auto seconds = TurnSeconds();
	// It slows to stop at the route's end. The follower's routes round their corners into arcs, so there is no corner
	// to slow for.
	const auto cap = locomotion::StopCap(self.follower->RemainingLength());
	const auto position = PositionOf(self);
	const auto ahead = locomotion::SlopePoint(position, self.heading, self.radius);
	const auto slope = locomotion::SlopeFactor(HeightAt(ahead), HeightAt(position), self.radius);
	self.speed = std::min(locomotion::Accelerate(self.speed, slope * targetSpeed, seconds), cap);

	const auto distance = self.speed * seconds;
	self.distance = distance;
	const auto advanced = AdvanceAlongRoute(self, distance);
	PlaceAt(self, advanced.position);
	if (advanced.finished)
	{
		Arrive(self);
		return;
	}
	if (locomotion::MeetsCorner(self.heading, advanced.heading))
	{
		// A corner: it stops, at the start of the node it has just come on to, and sets off again from there
		// A readout at run time (the game channel at debug): the corner and its headings
		if (const auto logger = spdlog::get("game"); logger)
		{
			logger->debug("Creature {}: a corner stops its walk (heading {:.3f}, the route's {:.3f}, on a new node {})",
			              entt::to_integral(entity), self.heading, advanced.heading, advanced.newNode);
		}
		self.speed = 0.0f;
		if (advanced.newNode && self.follower != nullptr)
		{
			self.follower->BackToNodeStart();
			PlaceAt(self, {self.follower->GetPosition().x, self.follower->GetPosition().z});
		}
		BeginLeg(self, moves);
		return;
	}
	self.heading = advanced.heading;

	const auto walkFrom = self.walkTimeMs;
	const auto stand = moves.Cycle(locomotion::animations::k_Stand);
	const auto walk = moves.Cycle(locomotion::animations::k_Walk);
	const auto run = moves.Cycle(locomotion::animations::k_Run);
	const auto gait =
	    locomotion::BlendGait(self.speed, self.speeds, distance, self.scale, stand, walk, run, self.walkTimeMs, breathPhase);
	self.walkTimeMs = gait.walkTimeMs;
	// At no speed the game leaves its cycles, their times and their weights as the last turn left them: the last turn's
	// tracks held at their end
	if (gait.still && !self.lastGait.empty())
	{
		for (auto track : self.lastGait)
		{
			track.fromMs = locomotion::TrackTime(track.fromMs, track.advanceMs, track.durationMs, track.looping, 1.0f);
			track.advanceMs = 0.0f;
			self.tracks.push_back(track);
		}
		self.lastGait.assign(self.tracks.end() - static_cast<std::ptrdiff_t>(self.lastGait.size()), self.tracks.end());
		return;
	}
	const auto gaitFrom = self.tracks.size();
	for (const auto& slot : gait.slots)
	{
		CreatureLocomotion::Track track {.animation = slot.animation,
		                                 .fromMs = walkFrom,
		                                 .advanceMs = gait.walkAdvanceMs,
		                                 .durationMs = walk.durationMs,
		                                 .weight = slot.weight,
		                                 .looping = true,
		                                 .breathing = false};
		if (slot.animation == locomotion::animations::k_Stand)
		{
			track.durationMs = stand.durationMs;
			track.breathing = true;
		}
		else if (slot.animation == locomotion::animations::k_Run)
		{
			// The run keeps in step with the walk: from its time before the turn on to its time after, round its length
			// when the walk came round
			track.fromMs = gait.runFromMs;
			track.advanceMs =
			    gait.runTimeMs >= gait.runFromMs
			        ? gait.runTimeMs - gait.runFromMs
			        : (gait.runTimeMs + static_cast<float>(static_cast<int32_t>(run.durationMs))) - gait.runFromMs;
			track.durationMs = run.durationMs;
		}
		self.tracks.push_back(track);
	}
	self.lastGait.assign(self.tracks.begin() + static_cast<std::ptrdiff_t>(gaitFrom), self.tracks.end());
}

bool IsMovingMotion(Motion motion)
{
	return motion != Motion::Standing;
}

/// Whether it waits for its route to be planned: still, fidgeting confused or pointing at the route
bool WaitsForRoute(Motion motion)
{
	return motion == Motion::Planning || motion == Motion::Confused || motion == Motion::Pointing;
}

/// A thing a walk's first search meets on its way: the creature notes it, in the order met, when it is not noted
/// already, fewer than the most are noted and the creature could clear it out of its way, for the give-up when the
/// search finds it shut in. The search's context is the creature
void MetObstacle(void* context, int32_t thing)
{
	const auto creature = static_cast<entt::entity>(static_cast<uint32_t>(reinterpret_cast<intptr_t>(context)));
	const auto object = static_cast<entt::entity>(static_cast<uint32_t>(thing));
	auto& registry = Locator::entitiesRegistry::value();
	auto* self = registry.Valid(creature) ? registry.TryGet<CreatureLocomotion>(creature) : nullptr;
	if (self == nullptr || !creature_clear_way::MayNote(self->met, object) || !Locator::creatureMindSystem::has_value())
	{
		return;
	}
	if (Locator::creatureMindSystem::value().ActionToClear(creature, object).has_value())
	{
		self->met.push_back(object);
	}
}

/// The planning of a route a turn on: whether it is ready, has failed or waits. Whether the plan ended with no way
/// there, as the follower reports it (not a give-up of its own). A give-up of the first search, the creature shut in,
/// gives where the walk was going
bool StepPlanning(CreatureLocomotion& self, std::optional<glm::vec2>& shutIn)
{
	if (self.follower == nullptr)
	{
		return false;
	}
	// the first search of a walk from standing runs longer, noting the things it meets on the way; the others run the
	// follower's own number of search turns, the turn's share
	if (self.firstSearch)
	{
		self.firstSearch = false;
		self.met.clear();
		self.follower->Update(&MetObstacle, locomotion::k_FirstSearchTurns);
	}
	else
	{
		self.follower->Update(nullptr, 0);
	}
	// Stopped on its way while its route was still being planned: it stands
	if (self.braking && WaitsForRoute(self.motion) && self.follower->GetState() == FollowerState::Idle)
	{
		ClearWalk(self);
		return false;
	}
	if (!WaitsForRoute(self.motion) || self.routeReady)
	{
		return false;
	}
	const auto state = self.follower->GetState();
	const auto outcome = locomotion::PlanningOutcome(state == FollowerState::Following || state == FollowerState::Replanning,
	                                                 state == FollowerState::GivenUp, self.planEnd);
	if (outcome == locomotion::Planning::Ready)
	{
		self.routeReady = true;
	}
	else if (outcome == locomotion::Planning::Failed)
	{
		// No way there: it stands where it is. Given up, it is shut in: where it was going is kept for the walk on
		if (state == FollowerState::GivenUp && self.destination.has_value())
		{
			shutIn = *self.destination;
		}
		ClearWalk(self);
		self.failed = true;
		return state != FollowerState::GivenUp;
	}
	return false;
}

/// Whether the creature's route stands this moment: stopped, or still being planned
bool RouteStands(const CreatureLocomotion& self)
{
	if (self.follower == nullptr)
	{
		return false;
	}
	const auto state = self.follower->GetState();
	return state == FollowerState::Idle || state == FollowerState::Planning;
}

/// The creature has just come to stand: every other creature that must go round it, its route being planned, followed
/// or planned again in part, adds it to its route plan and is told of it at once. The creatures are walked by entity
/// number, as the things put on the map tell them (the original walks its list of creatures)
void TellFollowersItStands(entt::entity stopped)
{
	auto& registry = Locator::entitiesRegistry::value();
	std::vector<entt::entity> creatures;
	std::as_const(registry).Each<const CreatureLocomotion>(
	    [&creatures](entt::entity creature, const CreatureLocomotion& /*locomotion*/) { creatures.push_back(creature); });
	std::ranges::sort(creatures, {}, [](entt::entity creature) { return entt::to_integral(creature); });
	for (const auto other : creatures)
	{
		auto& follower = registry.Get<CreatureLocomotion>(other).follower;
		if (other == stopped || follower == nullptr || !ecs::route_plan_world::CreatureMustAvoid(stopped, other))
		{
			continue;
		}
		if (const auto state = follower->GetState(); state >= FollowerState::Planning && state <= FollowerState::Replanning)
		{
			ecs::route_plan_world::AddToRoutePlan(stopped, *follower, 1, other);
		}
	}
}

/// The route look point is taken afresh this often while the creature waits for its route
constexpr float k_RouteLookMs = 2000.0f;

/// Where the creature looks for its route while it waits, counted down by the body's step and taken afresh once below
/// nothing: the tip of the route being searched, or else the destination, whose x the game takes for both ground
/// coordinates; the land's height there
void StepRouteLook(CreatureLocomotion& self, float stepMs)
{
	self.routeLookMs -= stepMs;
	if (self.routeLookMs >= 0.0f || self.follower == nullptr)
	{
		return;
	}
	const auto& dest = self.follower->GetDest();
	const auto tip = self.follower->GetSearchTip().value_or(route_planner::Point2D {dest.x, dest.x});
	self.routeLook = glm::vec3(tip.x, HeightAt({tip.x, tip.z}), tip.z);
	self.routeLookMs = k_RouteLookMs;
}

/// Where the creature's head is as the turn posed its body (its species' head bone); where it stands without a pose
glm::vec3 HeadOf(const ecs::Registry& registry, entt::entity creature, const Moves& moves, glm::vec3 standing)
{
	const auto* pose = registry.TryGet<const CreatureTurnPose>(creature);
	if (moves.rig == nullptr || !moves.rig->actionPoints.has_value() || pose == nullptr)
	{
		return standing;
	}
	const auto bones = creature_turn_pose::Safe(*pose);
	const auto head = moves.rig->actionPoints->head;
	return head < bones.size() ? glm::vec3(bones[head][3]) : standing;
}

/// The side a creature holding something points with: the hand that is free (mirrored when it holds it in its right);
/// none when it holds nothing
std::optional<bool> HeldMirror(const ecs::Registry& registry, entt::entity creature)
{
	if (const auto* held = registry.TryGet<const CreatureHeldObject>(creature))
	{
		return !held->mirrored;
	}
	return std::nullopt;
}

/// The step of the pointing animations and of the turn before them, in whole milliseconds, as the game takes it for the
/// size it is drawn at: the milliseconds it lives this turn at that size's rate, cut
int32_t PointStepMs(const ecs::Registry& registry, entt::entity creature, const CreatureAnimation& animation)
{
	return creature_turn_pose::Step(
	    creature_turn_pose::LivedMs(animation.playbackScale, static_cast<int32_t>(game_clock::MsPerTurn())),
	    ecs::creature_pose::DrawnSize(registry, creature), animation.realSpeed, false);
}

/// The look about while it waits for its route: it points at where its route is heading, turning to face the point
/// first when it is 0.15 of a half turn or more round from its head. Nothing happens without the four pointing
/// animations
void StartRoutePoint(const ecs::Registry& registry, entt::entity creature, CreatureLocomotion& self, const Moves& moves,
                     float stepMs)
{
	StepRouteLook(self, stepMs);
	if (!std::ranges::all_of(creature_object_actions::k_PointAnimations, [&moves](size_t clip) { return moves.Has(clip); }))
	{
		return;
	}
	CreatureLocomotion::RoutePoint point {.point = self.routeLook};
	const auto fromHead = point.point - HeadOf(registry, creature, moves, self.toPosition);
	// The original's yaw is minus the heading
	const auto angle = creature_object_actions::PointTurnAngle(fromHead, -self.heading);
	if (creature_object_actions::TurnsToPoint(angle))
	{
		self.targetHeading = locomotion::HeadingOf(glm::vec2(fromHead.x, fromHead.z));
		StartTurn(self, moves, self.heading);
	}
	else
	{
		point.ready = true;
		point.mirrored = HeldMirror(registry, creature).value_or(angle > 0.0f);
	}
	self.motion = Motion::Pointing;
	self.routePoint = point;
}

/// A step of the turn to face the point: over once the heading is all but the target's, checked first, so that a turn
/// whose time is up is over at its next step, as a turn to face something is
bool PointTurnStep(CreatureLocomotion& self, const Moves& moves, int32_t stepMs)
{
	if (locomotion::TurnIsOver(-self.heading, -self.targetHeading))
	{
		self.heading = self.targetHeading;
		self.move.reset();
		return true;
	}
	auto& move = *self.move;
	const auto from = move.timeMs;
	if (move.animations.has_value())
	{
		move.timeMs = std::min(move.timeMs + static_cast<float>(stepMs), move.durationMs);
		// The spin's own root turns the body; its heading changes once the turn is over. Its step is kept for the
		// sounds, as a turn on the spot's
		TrackPair(self, moves, from, move.timeMs - from);
		self.spinStep = CreatureLocomotion::SpinStep {.fromMs = static_cast<int32_t>(from),
		                                              .toMs = static_cast<int32_t>(from) + stepMs,
		                                              .blendMs = static_cast<int32_t>(move.durationMs)};
	}
	else
	{
		// The original's yaw is minus the heading
		self.heading = -locomotion::SpinlessYaw(-self.heading, -self.targetHeading, from, move.durationMs);
		move.timeMs = std::min(move.timeMs + static_cast<float>(stepMs), move.durationMs);
	}
	if (move.timeMs >= move.durationMs)
	{
		self.heading = self.targetHeading;
		self.tracks.clear();
		move.animations.reset();
		move.timeMs = 0.0f;
	}
	return false;
}

/// One turn of the point at the route while the creature waits. Pointing, the wait for its next fidget counts down by
/// the body's step and the point follows the route look; once the wait is below nothing the arm comes down, and once
/// it gets to the high left animation's end the creature waits for its route again, its next fidget three seconds off
/// and its route look due. The four pointing animations blend by where the point is from its eye, their time rising to
/// the species' point moment and held there until the arm comes down. On the turn the point starts, its wait is not
/// counted yet, the arm and the turn going on at once
void RoutePointTurn(const ecs::Registry& registry, entt::entity creature, CreatureLocomotion& self, const Moves& moves,
                    float fidgetStepMs, int32_t stepMs, float size, bool starting)
{
	auto& point = *self.routePoint;
	if (!starting && !point.ending)
	{
		self.fidgetMs -= fidgetStepMs;
		point.ending = self.fidgetMs < 0.0f;
	}
	else if (!starting && point.ready &&
	         creature_object_actions::PointEnds(point.timeMs, static_cast<float>(stepMs),
	                                            moves.Duration(creature_object_actions::k_PointAnimations[2])))
	{
		// as the arm comes down the high left animation sounds its moments over this last step, cut at its end
		const auto fromMs = static_cast<int32_t>(point.timeMs);
		const auto highLeftMs = static_cast<int32_t>(moves.Duration(creature_object_actions::k_PointAnimations[2]));
		self.pointEndStep = CreatureLocomotion::PointEndStep {.fromMs = fromMs, .toMs = std::min(highLeftMs, fromMs + stepMs)};
		self.motion = Motion::Planning;
		self.routePoint.reset();
		self.fidgetMs = k_FidgetMs;
		self.routeLookMs = 0.0f;
		return;
	}
	if (!point.ending)
	{
		StepRouteLook(self, fidgetStepMs);
		point.point = self.routeLook;
	}
	bool turned = false;
	if (!point.ready)
	{
		if (!PointTurnStep(self, moves, stepMs))
		{
			return;
		}
		point.ready = true;
		point.timeMs = 0.0f;
		turned = true;
	}
	const auto standing = creature_object_actions::k_PointEyeHeightOfSizeOne * creature_morph::ClampScale(size);
	const auto eye = self.toPosition + glm::vec3(0.0f, standing, 0.0f);
	const auto aim = creature_object_actions::AimOfPoint(point.point - eye, -self.heading);
	if (turned)
	{
		point.mirrored = HeldMirror(registry, creature).value_or(aim.across > 0.0f);
	}
	const auto weights = creature_object_actions::PointWeights(aim, point.mirrored);
	const auto pointMs = moves.rig != nullptr && moves.rig->actionPoints.has_value() ? moves.rig->actionPoints->pointMs : 0.0f;
	point.timeMs = creature_object_actions::PointClipTime(point.timeMs, static_cast<float>(stepMs),
	                                                      point.ending ? std::numeric_limits<float>::infinity() : pointMs,
	                                                      moves.Duration(creature_object_actions::k_PointAnimations[0]));
	for (size_t i = 0; i < creature_object_actions::k_PointAnimations.size(); ++i)
	{
		const auto clip = creature_object_actions::k_PointAnimations.at(i);
		self.tracks.push_back({.animation = clip,
		                       .fromMs = point.timeMs,
		                       .advanceMs = 0.0f,
		                       .durationMs = moves.Duration(clip),
		                       .weight = weights.at(i),
		                       .looping = false,
		                       .breathing = false,
		                       .mirrored = point.mirrored});
	}
}

/// A walk the creature sets off on counts, for its mind, as setting off since it last stopped what it did
void NoteSetOff(entt::entity creature)
{
	if (auto* mind = Locator::entitiesRegistry::value().TryGet<CreatureMindState>(creature))
	{
		mind->setOffSinceStop = true;
	}
}

/// No route to where its walk was to go: what the creature was doing is given up as a failure, and it refuses
void CantFindRoute(entt::entity creature)
{
	// a failure in the midst of a duel makes it the stronger for the fight
	if (Locator::creatureFightSystem::has_value())
	{
		Locator::creatureFightSystem::value().FailsWhileDueling(creature);
	}
	// it keeps in mind a while that it found no way to the thing its step was about, then gives up what it was doing
	if (Locator::creatureMindSystem::has_value())
	{
		Locator::creatureMindSystem::value().FoundNoWay(creature);
		Locator::creatureMindSystem::value().AbandonAction(creature);
	}
	// What the leash sent it to do after the walk goes with it
	if (Locator::leashSystem::has_value())
	{
		Locator::leashSystem::value().WalkFoundNoWay(creature);
	}
	if (Locator::creatureAudioSystem::has_value())
	{
		Locator::creatureAudioSystem::value().PlayNow(creature, audio::SoundAction::Refusal);
	}
}
} // namespace

CreatureLocomotionSystem::MoveResult CreatureLocomotionSystem::StartMove(entt::entity creature, CreatureLocomotion& self,
                                                                         glm::vec2 point, float fraction, float minDistance,
                                                                         float maxDistance)
{
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	const auto* body = registry.TryGet<const Creature>(creature);
	if (body == nullptr || !MovesOf(body->species).CanWalk())
	{
		return MoveResult::Busy;
	}
	if (!IsValid(point, land_avoid::k_CreatureRadius))
	{
		return MoveResult::InvalidDestination;
	}
	self.fraction = fraction;
	self.failed = false;
	self.facingOnly = false;
	// Sent where it is already going, it goes on as it was, braking too
	if (IsMovingMotion(self.motion) && self.destination.has_value() &&
	    creature_cast_moves::SameDestination(*self.destination, point))
	{
		return MoveResult::Started;
	}
	self.braking = false;

	// the planner looks no further than a route of twice the way there (from where it stood when asked) and a fixed
	// length more, however long it takes
	auto position = PositionOf(self);
	const auto planLength = locomotion::MaxRouteLength(glm::distance(position, point));
	const route_planner::Point2D destination {point.x, point.y};
	// Already on its way (waiting for its route, turning or stepping off into it, or walking it), the follower it has
	// takes the new point: the plan under way or the route goes on while the new one is planned
	if (IsMovingMotion(self.motion) && self.follower != nullptr && self.follower->GetState() != FollowerState::Idle &&
	    self.follower->GetState() != FollowerState::None)
	{
		self.ring = locomotion::MoveRing(glm::distance(position, point), minDistance, maxDistance);
		self.destination = point;
		// the route it takes keeps the point on the land as where it set off to
		self.lastDestination = map_coords::FromMetres(point);
		self.firstSearch = false;
		// its plans start from its nav radius
		self.follower->SetDest(destination, self.ring.min, self.ring.max, ecs::object::GetNavRadius(creature), planLength);
		NoteSetOff(creature);
		return MoveResult::Started;
	}
	// Straying somewhere it can't stand, it is put back on the nearest place it can first
	if (!IsValid(position, land_avoid::k_CreatureTurningRadius))
	{
		if (const auto valid = land_avoid::NearestValid(position, land_avoid::k_CreatureTurningRadius, k_StraySearch))
		{
			position = *valid;
			SnapTo(creature, self, position);
		}
	}
	const auto distance = glm::distance(position, point);
	self.ring = locomotion::MoveRing(distance, minDistance, maxDistance);
	self.destination = point;
	self.lastDestination = map_coords::FromMetres(point);
	self.fidgetMs = k_FidgetMs;
	self.fidgeted = false;
	self.routeLookMs = 0.0f;

	// setting off from standing, it starts afresh: no plan, no route and no obstacle known from an earlier walk
	auto& follower = FreshFollower(creature, self);
	// its plans keep things off by its nav radius
	follower.SetMargin(ecs::object::GetNavRadius(creature));
	const route_planner::Point2D start {position.x, position.y};
	follower.SetPosition(start);
	follower.SetPlanStart(start);
	self.routeReady = false;
	self.planEnd = -1;
	// shut in, its first search goes no further than the others and notes nothing it meets
	const auto* mind = registry.TryGet<const CreatureMindState>(creature);
	self.firstSearch = mind == nullptr || !mind->trapped;
	// the route is cut short of the point by the ring's inside, and the outside is only how near a way round an
	// obstacle must come to count as there
	follower.SetDest(destination, self.ring.min, self.ring.max, ecs::object::GetNavRadius(creature), planLength);
	SetIdle(self);
	self.motion = Motion::Planning;
	NoteSetOff(creature);
	return MoveResult::Started;
}

CreatureLocomotionSystem::MoveResult CreatureLocomotionSystem::MoveTo(entt::entity creature, glm::vec2 point, Pace pace,
                                                                      float minDistance, float maxDistance)
{
	return MoveToPoint(creature, point, map_coords::FromMetres(point), pace, minDistance, maxDistance);
}

CreatureLocomotionSystem::MoveResult CreatureLocomotionSystem::MoveToPoint(entt::entity creature, glm::vec2 point,
                                                                           const map_coords::MapCoords& setOffTo, Pace pace,
                                                                           float minDistance, float maxDistance)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(creature) || !std::as_const(registry).AllOf<CreatureLocomotion, Creature>(creature))
	{
		return MoveResult::Busy;
	}
	auto& self = registry.Get<CreatureLocomotion>(creature);
	const auto& body = std::as_const(registry).Get<Creature>(creature);
	const auto fractions = FractionsOf(body.species);
	const auto fraction = PaceFraction(pace, self.fraction, fractions);
	// Told to go somewhere, it keeps that place as where it last set off to and is to breathe faster, whether or not
	// the walk starts
	self.lastDestination = setOffTo;
	AskBreath(registry, creature, fraction == fractions.run);
	// Asked to walk before its first turn (just made, or just loaded), it reads its heading from where it faces first,
	// as its first turn would, so that the walk starts: the game's walk to a point has no such wait
	if (!self.started)
	{
		const auto* transform = std::as_const(registry).TryGet<const Transform>(creature);
		if (transform == nullptr)
		{
			return MoveResult::Busy;
		}
		self.started = true;
		self.heading = ecs::creature_pose::ReadHeading(transform->rotation);
		self.toPosition = transform->position;
		self.toHeading = self.heading;
	}
	self.following.reset();
	// a point walk's far edge lies at least a hundredth of a metre beyond its near one, whatever the caller asked
	if (maxDistance <= minDistance)
	{
		maxDistance = minDistance + k_PointWalkOuterSpare;
	}
	return StartMove(creature, self, point, fraction, minDistance, maxDistance);
}

CreatureLocomotionSystem::MoveResult CreatureLocomotionSystem::WalkBack(entt::entity creature, glm::vec2 point, float hurry,
                                                                        float maxDistance)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(creature) || !std::as_const(registry).AllOf<CreatureLocomotion, Creature>(creature))
	{
		return MoveResult::Busy;
	}
	auto& self = registry.Get<CreatureLocomotion>(creature);
	const auto& body = std::as_const(registry).Get<Creature>(creature);
	self.lastDestination = map_coords::FromMetres(point);
	if (!self.started)
	{
		return MoveResult::Busy;
	}
	self.following.reset();
	return StartMove(creature, self, point, hurry + FractionsOf(body.species).walk, 0.0f, maxDistance);
}

CreatureLocomotionSystem::MoveResult CreatureLocomotionSystem::MoveToObject(entt::entity creature, entt::entity target,
                                                                            Pace pace, float extra)
{
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	if (!registry.Valid(creature) || !ecs::IsAvailable(target))
	{
		return MoveResult::Busy;
	}
	const auto* self = registry.TryGet<const CreatureLocomotion>(creature);
	const auto* at = registry.TryGet<const Transform>(target);
	if (self == nullptr || at == nullptr)
	{
		return MoveResult::Busy;
	}
	// The ring about the thing keeps off by the creature's nav radius and the thing's radius for this creature's route
	const auto ring =
	    locomotion::ObjectRing(ecs::object::GetNavRadius(creature), ecs::object::GetRoutePlanRadius(target, creature), extra);
	// It keeps the thing's place, with the thing's height above the land, as where it set off to
	return MoveToPoint(creature, glm::xz(at->position), map_coords::FromWorld(at->position), pace, ring.min, ring.max);
}

CreatureLocomotionSystem::MoveResult CreatureLocomotionSystem::Follow(entt::entity creature, entt::entity target,
                                                                      float distance, Pace pace)
{
	const auto result = MoveToObject(creature, target, pace, distance);
	auto& registry = Locator::entitiesRegistry::value();
	if (result != MoveResult::Busy && std::as_const(registry).AllOf<CreatureLocomotion>(creature))
	{
		auto& self = registry.Get<CreatureLocomotion>(creature);
		self.following = target;
		self.followDistance = distance;
	}
	return result;
}

namespace
{
/// Where a creature runs to away from a threat, and whether it can stand there
struct RunAwayTo
{
	glm::vec2 point;
	bool valid;
};

/// Where a creature runs to away from a threat, going `extra` metres further than its species' distance
RunAwayTo RunAwayPointOf(const ecs::Registry& registry, entt::entity creature, const CreatureLocomotion& self,
                         CreatureType species, glm::vec2 threat, uint32_t extra)
{
	const auto distance = static_cast<float>(extra) + FractionsOf(species).runAway;
	// From where it stands as the map holds it, that far straight away from the threat; then to the first cell met
	// spiralling out from there that is clear for it, at the cell's corner, or with none where it stands
	const auto from = map_coords::ToMetres(map_coords::FromMetres(PositionOf(self)));
	const auto away = locomotion::RunAwayPoint(from, threat, distance);
	const auto clear = creature_cast_moves::FirstClearCell(
	    map_coords::FromMetres(away), creature_cast_moves::k_RunAwayClearCells, [&registry, creature](int32_t x, int32_t z) {
		    return land_avoid::At(x, z) == land_avoid::k_Land && !mind_detail::CellBlocked(registry, creature, x, z);
	    });
	const auto point = clear.has_value() ? map_coords::ToMetres(*clear) : from;
	if (IsValid(point, land_avoid::k_CreatureRadius))
	{
		return {.point = point, .valid = true};
	}
	// where it can't stand, the first place it can met spiralling out round it, when that is nearer than 30 metres to the
	// point with the point's height counted; else the point is kept as it is
	const auto valid = locomotion::SpiralForValidPoint(
	    point, [](glm::vec2 candidate) { return IsValid(candidate, land_avoid::k_CreatureRadius); });
	const float altitude = HeightAt(point) + (clear.has_value() ? clear->altitude : 0.0f);
	if (valid.has_value() && locomotion::TakesSpiralPoint(glm::vec3(point.x, altitude, point.y), *valid))
	{
		return {.point = *valid, .valid = true};
	}
	return {.point = point, .valid = false};
}
} // namespace

std::optional<glm::vec2> CreatureLocomotionSystem::RunAwayPointFrom(entt::entity creature, glm::vec2 threat, uint32_t extra)
{
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	if (!registry.Valid(creature) || !registry.AllOf<CreatureLocomotion, Creature>(creature))
	{
		return std::nullopt;
	}
	const auto& self = registry.Get<CreatureLocomotion>(creature);
	if (!self.started)
	{
		return std::nullopt;
	}
	return RunAwayPointOf(registry, creature, self, registry.Get<Creature>(creature).species, threat, extra).point;
}

CreatureLocomotionSystem::MoveResult CreatureLocomotionSystem::FleeFrom(entt::entity creature, glm::vec2 threat, Pace pace)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(creature) || !std::as_const(registry).AllOf<CreatureLocomotion, Creature>(creature))
	{
		return MoveResult::Busy;
	}
	auto& self = registry.Get<CreatureLocomotion>(creature);
	const auto& body = std::as_const(registry).Get<Creature>(creature);
	if (!self.started)
	{
		return MoveResult::Busy;
	}
	const auto fractions = FractionsOf(body.species);
	const auto runAway =
	    RunAwayPointOf(registry, creature, self, body.species, threat, game_random::GameRand(locomotion::k_RunAwayExtra));
	if (!runAway.valid)
	{
		return MoveResult::InvalidDestination;
	}
	self.lastDestination = map_coords::FromMetres(runAway.point);
	self.following.reset();
	const auto fraction = PaceFraction(pace, self.fraction, fractions);
	AskBreath(registry, creature, fraction == fractions.run);
	// it arrives anywhere within five times its height of the point
	return StartMove(creature, self, runAway.point, fraction, 0.0f,
	                 locomotion::RunAwayArrival(ecs::object::GetHeight(creature)));
}

bool CreatureLocomotionSystem::RefusesTurn(entt::entity creature, const CreatureLocomotion& self)
{
	// Asked to turn, the body is first told to stop: a walk brakes to a stop, and the breath goes back to rest. The turn
	// starts only from standing: on a walk, still planned, braking or turning on the spot, it is refused, so a turn asked
	// again each turn starts once the body stands
	const bool turning = self.facingOnly || self.turnAfterAction.has_value();
	if (IsMovingMotion(self.motion) && !turning)
	{
		BrakeToStop(creature);
	}
	else
	{
		AskBreath(Locator::entitiesRegistry::value(), creature, std::nullopt);
	}
	return IsMovingMotion(self.motion) || self.turnAfterAction.has_value();
}

bool CreatureLocomotionSystem::TurnToFace(entt::entity creature, glm::vec2 point)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(creature) || !std::as_const(registry).AllOf<CreatureLocomotion, Creature>(creature))
	{
		return false;
	}
	auto& self = registry.Get<CreatureLocomotion>(creature);
	const auto& body = std::as_const(registry).Get<Creature>(creature);
	if (!self.started || RefusesTurn(creature, self))
	{
		return false;
	}
	// Nor does it turn while its body plays an action of its own
	if (const auto* animation = std::as_const(registry).TryGet<const CreatureAnimation>(creature);
	    animation != nullptr && creature_layers::IsPlaying(animation->body))
	{
		return false;
	}
	const auto offset = point - PositionOf(self);
	if (glm::length(offset) <= k_Tiny)
	{
		return false;
	}
	ClearWalk(self);
	self.following.reset();
	self.facingOnly = true;
	self.targetHeading = locomotion::HeadingOf(offset);
	// It turns on the spot however little it has to turn: the turn ends once within a hair of the way
	const auto moves = MovesOf(body.species);
	StartTurn(self, moves, self.heading);
	return true;
}

bool CreatureLocomotionSystem::TurnToHeading(entt::entity creature, float heading)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(creature) || !std::as_const(registry).AllOf<CreatureLocomotion, Creature, CreatureAnimation>(creature))
	{
		return false;
	}
	auto& self = registry.Get<CreatureLocomotion>(creature);
	if (!self.started || RefusesTurn(creature, self))
	{
		return false;
	}
	// it stops where it is
	ClearWalk(self);
	self.following.reset();
	self.speed = 0.0f;
	self.motion = Motion::Standing;
	auto& animation = registry.Get<CreatureAnimation>(creature);
	if (creature_layers::IsPlaying(animation.body))
	{
		// its action ends first, a static action's loop or a dance, and the turn waits for it
		animation.body = creature_layers::EndDance(creature_layers::EndLoop(animation.body));
		self.turnAfterAction = heading;
		return true;
	}
	self.turnAfterAction.reset();
	self.facingOnly = true;
	self.targetHeading = heading;
	StartTurn(self, MovesOf(std::as_const(registry).Get<Creature>(creature).species), self.heading);
	return true;
}

void CreatureLocomotionSystem::Place(entt::entity creature, glm::vec3 position)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(creature))
	{
		return;
	}
	const glm::vec2 point {position.x, position.z};
	// Put there on the ground, its walk and route given up and nothing left to blend from where it was
	if (auto* self = registry.TryGet<CreatureLocomotion>(creature); self != nullptr && self->started)
	{
		ClearWalk(*self);
		self->following.reset();
		SnapTo(creature, *self, point);
		return;
	}
	if (auto* transform = registry.TryGet<Transform>(creature))
	{
		transform->position = glm::vec3(point.x, HeightAt(point), point.y);
		ecs::NotifyTeleported(creature);
	}
}

void CreatureLocomotionSystem::BrakeToStop(entt::entity creature)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(creature) || !std::as_const(registry).AllOf<CreatureLocomotion>(creature))
	{
		return;
	}
	auto& self = registry.Get<CreatureLocomotion>(creature);
	// Only a walk brakes; standing, or turning to face something, it stops as Stop has it
	if (!IsMovingMotion(self.motion) || self.facingOnly || self.follower == nullptr)
	{
		Stop(creature);
		return;
	}
	self.following.reset();
	self.braking = true;
	self.follower->StopMoving();
	AskBreath(registry, creature, std::nullopt);
}

void CreatureLocomotionSystem::Stop(entt::entity creature)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (registry.Valid(creature) && std::as_const(registry).AllOf<CreatureLocomotion>(creature))
	{
		auto& self = registry.Get<CreatureLocomotion>(creature);
		ClearWalk(self);
		self.following.reset();
		AskBreath(registry, creature, std::nullopt);
	}
}

void CreatureLocomotionSystem::ResetPace(entt::entity creature)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto* self = registry.TryGet<CreatureLocomotion>(creature);
	const auto* body = registry.TryGet<const Creature>(creature);
	if (self != nullptr && body != nullptr)
	{
		self->fraction = FractionsOf(body->species).walk;
	}
}

void CreatureLocomotionSystem::SetKeptFraction(entt::entity creature, float fraction)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (auto* self = registry.TryGet<CreatureLocomotion>(creature))
	{
		self->fraction = fraction > 0.0f ? std::min(fraction, 1.0f) : 0.0f;
	}
}

bool CreatureLocomotionSystem::IsMoving(entt::entity creature) const
{
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	const auto* self = registry.Valid(creature) ? registry.TryGet<const CreatureLocomotion>(creature) : nullptr;
	return self != nullptr && (IsMovingMotion(self->motion) || self->turnAfterAction.has_value());
}

bool CreatureLocomotionSystem::IsValidPosition(glm::vec2 point, float radius) const
{
	return IsValid(point, radius);
}

void CreatureLocomotionSystem::ShareSearchTurns()
{
	auto& registry = Locator::entitiesRegistry::value();
	size_t searching = 0;
	registry.Each<const CreatureLocomotion>([&searching](entt::entity /*entity*/, const CreatureLocomotion& self) {
		if (self.follower != nullptr &&
		    (self.follower->GetState() == FollowerState::Planning || self.follower->GetState() == FollowerState::Replanning))
		{
			++searching;
		}
	});
	const auto share = locomotion::SearchTurnsShare(searching);
	registry.Each<CreatureLocomotion>([share](entt::entity /*entity*/, CreatureLocomotion& self) {
		self.searchTurns = share;
		if (self.follower != nullptr)
		{
			self.follower->SetTurnsPerUpdate(share);
		}
	});
}

void CreatureLocomotionSystem::ProcessTurn()
{
	BeginCreatureTurns();
	// a copy: a creature's turn may change the list it was taken from
	const auto creatures = _turnCreatures;
	// following something, every walk is pointed anew first, then the creatures walk
	for (const auto entity : creatures)
	{
		Retarget(entity);
	}
	for (const auto entity : creatures)
	{
		WalkTurn(entity);
	}
	EndCreatureTurns();
}

void CreatureLocomotionSystem::BeginCreatureTurns()
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	_turnMs = TurnMs();

	// The creatures, in the registry's order, found without making any storage
	auto& creatures = _turnCreatures;
	creatures.clear();
	lookup.Each<const Creature, const CreatureLocomotion, const Transform, const CreatureAnimation>(
	    [&creatures](entt::entity entity, const auto&...) { creatures.push_back(entity); });
}

void CreatureLocomotionSystem::Retarget(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	if (!registry.Valid(entity) || !lookup.AllOf<Creature, CreatureLocomotion, Transform, CreatureAnimation>(entity))
	{
		return;
	}
	// Following something, the walk is pointed anew as it moves away
	auto& self = registry.Get<CreatureLocomotion>(entity);
	if (!self.following.has_value() || !self.started)
	{
		return;
	}
	const auto* at = ecs::IsAvailable(*self.following) ? lookup.TryGet<const Transform>(*self.following) : nullptr;
	if (at == nullptr)
	{
		self.following.reset();
		return;
	}
	const auto target = glm::xz(at->position);
	const bool moved = IsMovingMotion(self.motion) && self.destination.has_value() &&
	                   glm::distance(target, *self.destination) > k_FollowRetarget;
	const bool left =
	    !IsMovingMotion(self.motion) && glm::distance(target, PositionOf(self)) > self.ring.max + k_FollowRetarget;
	if (moved || left)
	{
		// The walk that it points anew keeps the speed that it got last
		Follow(entity, *self.following, self.followDistance, Pace::Keep);
	}
}

void CreatureLocomotionSystem::ProcessCreatureTurn(entt::entity entity)
{
	// one creature's walk pointed anew, then its walk, before the next creature's (issue #6)
	Retarget(entity);
	WalkTurn(entity);
}

void CreatureLocomotionSystem::WalkTurn(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	const auto turnMs = _turnMs;
	if (!registry.Valid(entity) || !lookup.AllOf<Creature, CreatureLocomotion, Transform, CreatureAnimation>(entity))
	{
		return;
	}
	const auto& creature = lookup.Get<Creature>(entity);
	const auto& transform = lookup.Get<Transform>(entity);
	auto& self = registry.Get<CreatureLocomotion>(entity);
	auto& animation = registry.Get<CreatureAnimation>(entity);
	// A readout at run time (the game channel at debug): a walk that ends this turn, how, where, and how far from where
	// it was going
	struct WalkEndNote
	{
		entt::entity entity;
		const CreatureLocomotion& self;
		bool wasMoving;
		std::optional<glm::vec2> destination;
		~WalkEndNote()
		{
			if (!wasMoving || IsMovingMotion(self.motion))
			{
				return;
			}
			if (const auto logger = spdlog::get("game"); logger)
			{
				const glm::vec2 at {self.toPosition.x, self.toPosition.z};
				logger->debug("Creature {}'s walk ends: {}, at ({:.2f}, {:.2f}), {:.2f} m from where it was going",
				              entt::to_integral(entity), self.failed ? "no way there" : "arrived or stopped", at.x, at.y,
				              destination.has_value() ? glm::distance(at, *destination) : 0.0f);
			}
		}
	};
	const WalkEndNote walkEnd {
	    .entity = entity, .self = self, .wasMoving = IsMovingMotion(self.motion), .destination = self.destination};
	if (!self.started)
	{
		self.started = true;
		self.heading = ecs::creature_pose::ReadHeading(transform.rotation);
		self.toPosition = transform.position;
		self.toHeading = self.heading;
	}
	self.fromPosition = self.toPosition;
	self.fromHeading = self.toHeading;
	self.tracks.clear();
	self.spinStep.reset();
	self.pointEndStep.reset();
	self.distance = 0.0f;
	Measure(self, lookup, entity, creature, transform);
	const auto moves = MovesOf(creature.species);
	// A turn asked for while its body played an action starts once the body is free
	if (self.turnAfterAction.has_value() && !creature_layers::IsPlaying(animation.body))
	{
		self.facingOnly = true;
		self.targetHeading = *self.turnAfterAction;
		self.turnAfterAction.reset();
		StartTurn(self, moves, self.heading);
	}

	// The route is planned a little each turn; with no way there, the creature gives up at the end of its turn
	const bool stoodBefore = RouteStands(self);
	std::optional<glm::vec2> shutIn;
	bool noRoute = StepPlanning(self, shutIn);

	const auto* needs = lookup.TryGet<const CreatureNeeds>(entity);
	const auto fractions = FractionsOf(creature.species);
	const auto fraction =
	    locomotion::RequiredFraction(self.fraction, fractions.slow, needs != nullptr ? needs->needs.exhaustion : 0.0f);
	const auto targetSpeed = locomotion::TargetSpeed(fraction, self.speeds.run);
	// the wait for its route is counted in the body's own time, at the rate of its size
	const auto fidgetStepMs = static_cast<float>(
	    creature_locomotion::AnimationStepMs(turnMs, ecs::creature_pose::DrawnSize(lookup, entity), animation.realSpeed));

	switch (self.motion)
	{
	case Motion::Standing:
		self.speed = 0.0f;
		break;
	case Motion::Planning:
		if (self.routeReady)
		{
			// Sitting or playing an action, it gets up and finishes first
			if (creature_layers::IsLooping(animation.body))
			{
				animation.body = creature_layers::EndLoop(animation.body);
			}
			if (!creature_layers::IsPlaying(animation.body))
			{
				self.routeReady = false;
				BeginLeg(self, moves);
			}
			break;
		}
		// the wait is counted in the body's own time, at the rate of its size, and a fidget is due once it has run
		// below nothing
		self.fidgetMs -= fidgetStepMs;
		if (self.fidgetMs < 0.0f)
		{
			const auto choice =
			    creature_locomotion::PickFidget(self.fidgeted, [](uint32_t range) { return game_random::GameRand(range); });
			self.fidgeted = true;
			self.fidgetMs = k_FidgetMs;
			if (choice == creature_locomotion::Fidget::LookAbout)
			{
				// it points at where its route is heading for six seconds
				self.fidgetMs = k_LookAboutFidgetMs;
				StartRoutePoint(lookup, entity, self, moves, fidgetStepMs);
				if (self.motion == Motion::Pointing)
				{
					RoutePointTurn(lookup, entity, self, moves, fidgetStepMs, PointStepMs(lookup, entity, animation),
					               ecs::creature_pose::DrawnSize(lookup, entity), true);
				}
			}
			else if (choice == creature_locomotion::Fidget::Puzzled)
			{
				animation.face =
				    creature_layers::PullFace(animation.face, k_PuzzledFace, k_PuzzledMs, creature_face::Cue::Lost);
			}
			else
			{
				const bool mirrored = game_random::GameRand(2) != 0;
				if (auto confused =
				        creature_layers::PlayOnce(animation.body, creature_layers::animations::k_Confused, mirrored))
				{
					animation.body = *confused;
					self.motion = Motion::Confused;
				}
			}
		}
		break;
	case Motion::Confused:
		if (!creature_layers::IsPlaying(animation.body))
		{
			self.motion = Motion::Planning;
		}
		break;
	case Motion::Pointing:
		// a route found while it points waits until the point is over
		RoutePointTurn(lookup, entity, self, moves, fidgetStepMs, PointStepMs(lookup, entity, animation),
		               ecs::creature_pose::DrawnSize(lookup, entity), false);
		break;
	case Motion::Turning:
		// by the body's animation step of the turn at the size it is drawn at, in whole milliseconds, as every
		// animation but the walk's: the milliseconds it lives this turn at that size's rate, cut
		if (TurnStep(self, moves,
		             creature_turn_pose::Step(
		                 creature_turn_pose::LivedMs(animation.playbackScale, static_cast<int32_t>(game_clock::MsPerTurn())),
		                 ecs::creature_pose::DrawnSize(lookup, entity), animation.realSpeed, false)))
		{
			Walk(entity, self, moves, targetSpeed, animation.breathPhase);
		}
		break;
	case Motion::Stepping:
		if (StepOff(self, moves))
		{
			Walk(entity, self, moves, targetSpeed, animation.breathPhase);
		}
		break;
	case Motion::Walking:
		Walk(entity, self, moves, targetSpeed, animation.breathPhase);
		break;
	}

	// Come to stand this turn, it tells the creatures planning their routes round it, at the place the turn leaves it
	const bool cameToStand = RouteStands(self) && !stoodBefore;

	// Strayed somewhere it can't stand, it is put back where it can and sets off again
	if ((self.motion == Motion::Walking || self.motion == Motion::Stepping) && self.destination.has_value() &&
	    !IsValid(PositionOf(self), land_avoid::k_CreatureTurningRadius))
	{
		if (const auto valid = land_avoid::NearestValid(PositionOf(self), land_avoid::k_CreatureTurningRadius, k_StraySearch))
		{
			SnapTo(entity, self, *valid);
			const auto destination = *self.destination;
			const auto ring = self.ring;
			SetIdle(self);
			DropRoute(self);
			// a walk that can't set off again from there is no way there either
			noRoute = StartMove(entity, self, destination, self.fraction, ring.min, ring.max) != MoveResult::Started;
		}
	}
	self.toHeading = self.heading;
	// The Transform moves once a turn, to where the turn ends
	ecs::creature_pose::CommitTurnPose(entity, self.toPosition, self.toHeading);
	if (cameToStand)
	{
		TellFollowersItStands(entity);
	}
	if (noRoute)
	{
		CantFindRoute(entity);
	}
	// Shut in, its mind clears one of the things the search met, then walks on to where it was going
	if (shutIn.has_value() && Locator::creatureMindSystem::has_value())
	{
		const auto met = self.met;
		Locator::creatureMindSystem::value().ShutIn(entity, met, *shutIn);
	}
}

void CreatureLocomotionSystem::EndCreatureTurns() {}

void CreatureLocomotionSystem::Update(float turnFraction)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	const auto f = std::clamp(turnFraction, 0.0f, 1.0f);
	std::vector<entt::entity> creatures;
	lookup.Each<const CreatureLocomotion, const CreatureAnimation>(
	    [&creatures](entt::entity entity, const auto&...) { creatures.push_back(entity); });
	bool moved = false;
	for (const auto entity : creatures)
	{
		const auto& self = lookup.Get<CreatureLocomotion>(entity);
		if (!self.started)
		{
			continue;
		}
		// Only the drawn pose moves between turns; the Transform stays where the turn put it
		if (lookup.AllOf<CreatureDrawPose>(entity))
		{
			auto& pose = registry.Get<CreatureDrawPose>(entity);
			const auto position = self.fromPosition + ((self.toPosition - self.fromPosition) * f);
			const auto heading = self.fromHeading + (locomotion::WrapAngle(self.toHeading - self.fromHeading) * f);
			const auto rotation = affine::AngleY(-heading);
			if (position != pose.position || rotation != pose.rotation)
			{
				pose.position = position;
				pose.rotation = rotation;
				moved = true;
			}
		}
		auto& animation = registry.Get<CreatureAnimation>(entity);
		animation.slots = SlotsAt(self.tracks, animation.breathPhase, f);
	}
	if (moved)
	{
		registry.SetDirty();
	}
}

void CreatureLocomotionSystem::AnimationAt(entt::entity creature, float turnFraction, CreatureAnimationInputs& inputs) const
{
	const auto& lookup = std::as_const(Locator::entitiesRegistry::value());
	const auto* self = lookup.TryGet<const CreatureLocomotion>(creature);
	const auto* animation = lookup.TryGet<const CreatureAnimation>(creature);
	if (self == nullptr || animation == nullptr || !self->started)
	{
		return;
	}
	inputs.slots = SlotsAt(self->tracks, animation->breathPhase, std::clamp(turnFraction, 0.0f, 1.0f));
}

std::vector<CreatureAnimation::Slot> CreatureLocomotionSystem::SlotsAt(std::span<const CreatureLocomotion::Track> tracks,
                                                                       float breathPhase, float share)
{
	std::vector<CreatureAnimation::Slot> slots;
	for (const auto& track : tracks)
	{
		const auto time = track.breathing
		                      ? static_cast<float>(creature_animation::BreathTime(
		                            breathPhase, static_cast<uint32_t>(std::max(track.durationMs, 1.0f))))
		                      : locomotion::TrackTime(track.fromMs, track.advanceMs, track.durationMs, track.looping, share);
		slots.push_back({.animation = track.animation, .timeMs = time, .weight = track.weight, .mirrored = track.mirrored});
		if (const auto& pair = track.pair)
		{
			// The blend lasts its length cut to whole milliseconds
			const auto length = pair->durationMs > 0.0f ? pair->durationMs : 0.0f;
			slots.back().pair = CreatureAnimation::Slot::Pair {
			    .to = pair->to,
			    .weight = pair->weight,
			    .timeMs = locomotion::TrackTime(pair->fromMs, pair->advanceMs, pair->durationMs, false, share),
			    .durationMs = static_cast<uint32_t>(length)};
		}
	}
	return slots;
}
