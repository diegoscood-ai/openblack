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

#include <optional>
#include <string>

#include <entt/entity/fwd.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace openblack
{
class LandIslandInterface;
}

namespace openblack::ecs::components
{
struct DrawPosition;
struct Transform;
}

namespace openblack::ecs
{
class Registry;

/// Which pose of a villager or animal: the original's, which the game reads, or the one only drawn (smooth between
/// turns, ECS/Components/DrawPosition.h)
enum class PoseOf : uint8_t
{
	Game,
	Drawing,
};

/// How the original draws villagers and animals between game turns (docs/wiki/beings/animation.md#drawing-between-turns). The
/// simulation moves them once per turn (10 per second); every rendered frame a moving one is drawn between its position at the
/// start and the end of the last turn by the turn's fraction (one turn behind, the two land heights lerped), a villager's drawn
/// yaw turns towards the real one (3 rad/s, faster past 90 degrees), and it is sheared along the slope while it stands on the
/// land.

/// The start of one living's turn: its position into DrawPosition::turnStart (assigned if it has none yet), right
/// before its reactions are processed. For the one living loop
void BeginLivingTurn(entt::entity entity);
/// One of the living's own steps moved it from `before` to where its Transform is now (a walk, a hug, an animal's or
/// a bird's move): the turn stays smoothly drawn while each step starts where the last one ended. Draw fields only
void NoteContinuousMove(Registry& registry, entt::entity entity, glm::vec3 before);
/// Whether the turn is drawn smoothly: every move of it was one of the living's own steps, each from where the last one
/// ended, and it is still where the last one put it. A jump, before or after a step, breaks it. Pure, for the tests
/// An animal's or a bird's drawn turn between its turn's start and end rotations, by the shortest way (slerp). Pure
[[nodiscard]] glm::mat3 TurnBetween(const glm::mat3& from, const glm::mat3& to, float t) noexcept;
[[nodiscard]] bool DrawnSmoothly(bool started, bool moved, bool broken, glm::vec3 turnStart, glm::vec3 continuousEnd,
                                 glm::vec3 position) noexcept;

/// Every frame: the drawn positions, with `turnFraction` (0..0.99) and the frame's game milliseconds
void UpdateMobileDrawing(float turnFraction, float milliseconds);

/// A villager's or an animal's Draw in the object draw list: a villager's drawn yaw (and a SuperVillager's own follow)
/// and a bird's bank turn by the frame's game milliseconds only as it is drawn, as the original's draws turn them, and
/// its drawn turn and slope shear are made again from them. Nothing for a thing with no DrawPosition
void DrawMobileTurns(entt::entity entity, float turnFraction, float milliseconds);

/// The model matrix a mobile object is drawn with this frame (CarriedProps' grip, the SuperVillagers' on-screen test and
/// swim rings; through DrawnBodyModel RenderingSystem's instance matrix and the eyes): in the physics its pose between
/// its last two turns (PhysicsDrawPose, no slope shear), else a creature's pose between its turns
/// (creature_pose::BetweenTurns, when it differs from the Transform), else its DrawPosition (between turns, turning),
/// else its Transform; T(p) R S with the transform's scale, or a creature's drawn scale in its pen (affine::Model);
/// then, with a DrawPosition and slopeShear, the slope shear (row 1 added to rows 0 and 2). slopeShear false: without
/// it (a tree's roots, RenderingSystem.cpp; DrawnPosition). The shadow blobs use the shear too (villagers and animals).
/// A creature's body, eyes, hair roots, footprints, what it holds and the hand's touch all take this one matrix
/// (through DrawnBodyModel). Needs a Transform
[[nodiscard]] glm::mat4 DrawnModel(const Registry& registry, entt::entity entity, bool slopeShear = true,
                                   PoseOf pose = PoseOf::Game);

/// The 3D object's matrix a villager's, an animal's or a bird's draw leaves on it, and the y angle and the scale it is
/// placed with
struct DrawnLiving
{
	glm::mat4 cells;
	float yAngle;
	float scale;
};

/// As the original's draw places a villager, an animal or a bird: the yaw constructor (affine::PlacementMatrix) at its
/// drawn point (DrawPosition::position, between its turn's two places), at its y angle a quarter turn on (a
/// villager's drawn yaw, DrawPosition::objectYaw; else its own, villager_physics::ObjectYAngle) and at its scale;
/// then, but for a bird, sheared on the slope while its game position is at most 0.2 above the land (the rise of the
/// land under the ends of its x and z rows, ClampShear, ShearOnTheSlope). A bird's bank is not left on it. In the
/// physics: the physics' pose (DrawnModel). None in the hand or without a Transform
[[nodiscard]] std::optional<DrawnLiving> DrawnLivingPlacement(const Registry& registry, entt::entity entity);
/// The same on the land given (none: not sheared)
[[nodiscard]] std::optional<DrawnLiving> DrawnLivingPlacement(const Registry& registry, entt::entity entity,
                                                              const LandIslandInterface* island);

/// A villager's drawn yaw turned towards its y angle by this frame's step, as its draw turns it: from 0 the first time
/// (its constructor's), taking the y angle as it is once the step reaches it, else stepping and keeping the result
/// wrapped into [-pi, pi]. Sets DrawPosition::objectYaw, the angle the draw places it with, and returns it. Pure
float StepDrawnYaw(components::DrawPosition& draw, float yAngle, uint32_t milliseconds) noexcept;

/// How far a villager's drawn yaw turns towards its y angle this frame, as the original works it out at its FPU's 24
/// bits: 0.003 a millisecond while the difference is within a quarter turn, else (|d| 2/pi + |d| 2/pi) 0.003 a
/// millisecond, the frame's whole game milliseconds. Pure
[[nodiscard]] float VillagerDrawTurnStep(float absDifference, uint32_t milliseconds) noexcept;

/// The matrix a bird's draw tests the screen with: the matrix its draw left (object_placement::Of) rolled by its bank,
/// as its draw rolls it for the draw alone (RollByBank). None for anything else, or a bird with no bank
[[nodiscard]] std::optional<glm::mat4> BankedForItsDraw(const Registry& registry, entt::entity entity);

/// Rows 0 and 1 (glm's columns) rolled by the bank as the original's bird draw rolls them: c r0 - s r1 and
/// c r1 + s r0, the cosine stored as a float, the sine as the FPU leaves it, each product and sum rounded at 24 bits.
/// Pure
[[nodiscard]] glm::mat4 RollByBank(const glm::mat4& cells, float bank);

/// A slope's rise kept within 0.3 either way, as the original's min then max (a NaN gives 0.3). Pure
[[nodiscard]] float ClampShear(float rise) noexcept;

/// The draw's slope shear: row 1 times the rise along x added to row 0, times the one along z to row 2 (glm's columns).
/// Pure
[[nodiscard]] glm::mat4 ShearOnTheSlope(const glm::mat4& cells, float shearX, float shearZ) noexcept;

/// Where the object is drawn this frame: DrawnModel's translation (the same sources in the same order, which the shear
/// does not move). For the drawing's readers of the position of an object that may be in the hand, not for the logic
[[nodiscard]] glm::vec3 DrawnPosition(const Registry& registry, entt::entity entity, PoseOf pose = PoseOf::Game);

/// The matrix the body is drawn with: DrawnModel, then a SuperVillager's own turn (ECS/SuperVillager.h): a copy of the
/// sheared object matrix turned about its own Y by DrawPosition::followDrawnTurn (affine::RotateY, rows 0 and 2).
/// DrawnModel itself for every other object (the turn is 0). RenderingSystem's instance matrix and the SuperVillagers'
/// eyes
[[nodiscard]] glm::mat4 DrawnBodyModel(const Registry& registry, entt::entity entity, PoseOf pose = PoseOf::Game);

/// The storages of the components DrawnModel and DrawnBodyModel read, looked up once for a walk over many entities
/// that adds and removes none of them (null where the registry has none)
struct DrawnPoseStorages
{
	const entt::sparse_set* particleMatrix;
	const entt::sparse_set* carriedProp;
	const entt::sparse_set* handPose;
	const entt::sparse_set* physicsPose;
	const entt::sparse_set* creaturePose;
	const entt::sparse_set* drawPosition;
	const entt::sparse_set* objectMatrix;
	[[nodiscard]] static DrawnPoseStorages Of(const Registry& registry);
};
/// DrawnBodyModel through `storages`, for an entity whose Transform is `transform`
[[nodiscard]] glm::mat4 DrawnBodyModel(const Registry& registry, entt::entity entity, const components::Transform& transform,
                                       PoseOf pose, const DrawnPoseStorages& storages);

/// The matrix a shadow is cast with: a SuperVillager's own drawn matrix without its second turn (DrawnModel), as the
/// original's shadow update poses the object with its own matrix, not the turned copy its draw makes; `drawn`, the
/// body's instance matrix, for every other caster
[[nodiscard]] glm::mat4 ShadowCasterModel(const Registry& registry, entt::entity entity, const glm::mat4& drawn);

/// Every position at the start of the turn the entity has (a villager's or animal's DrawPosition, a shark's own)
/// becomes its Transform's position, and a creature's last turn poses are dropped (the copy the hand keeps stays)
void SnapTurnStart(Registry& registry, entt::entity entity);

/// A thing was put somewhere outside its own turn (a script's SET_POSITION, the hand, the end of physics): its
/// positions at the start of the turn are snapped (SnapTurnStart), so it is drawn at its new place from the next frame
/// with no slide, and events::Teleported is published
void NotifyTeleported(entt::entity entity);

/// A SuperVillager's yaw (DrawPosition::follow*) once a frame: followYaw = Wrap(it); equal to Wrap(target) or snap: it
/// takes the target, no turn; else it steps (ms x 0.001) x radiansPerSecond towards it (Wrap of the difference), taking
/// it when the difference is not more than a step (no turn). Returns the turn of the body's drawn copy about its own Y
/// (followYaw - Wrap(target), affine::RotateY; DrawPosition::followDrawnTurn), 0 for none
float StepYawFollow(float& followYaw, float target, float milliseconds, float radiansPerSecond, bool snap);

/// (debug, the rows' check) Which of DrawnModel's sources a thing is drawn from now: the hand's pose, the physics' pose,
/// a creature's pose between turns, its DrawPosition or its Transform, and a creature's drawn scale when it has one,
/// with what decides a creature's pose between turns (its walk started, the turn's end where its Transform is)
[[nodiscard]] std::string DescribeDrawnPose(const Registry& registry, entt::entity entity);

} // namespace openblack::ecs
