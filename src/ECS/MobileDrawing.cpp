/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "MobileDrawing.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <algorithm>
#include <bit>
#include <memory>
#include <optional>
#include <tuple>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/euler_angles.hpp>
#include <spdlog/spdlog.h>

#include "3D/L3DAnim.h"
#include "3D/LandIslandInterface.h"
#include "3D/ObjectMatrix.h"
#include "Common/ChunkedCollect.h"
#include "Common/WorkerPool.h"
#include "Common/WorkerPools.h"
#include "Common/X87Precision.h"
#include "Debug/DebugEnv.h"
#include "ECS/AnimalAI.h"
#include "ECS/CarriedProps.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/AnimalBrain.h"
#include "ECS/Components/CreatureDrawPose.h"
#include "ECS/Components/CreatureLocomotion.h"
#include "ECS/Components/CreatureTurnPose.h"
#include "ECS/Components/DrawPosition.h"
#include "ECS/Components/HandDrawPose.h"
#include "ECS/Components/LivingAction.h"
#include "ECS/Components/ObjectMatrix.h"
#include "ECS/Components/ParticleDrawnMatrix.h"
#include "ECS/Components/Physics.h"
#include "ECS/Components/Shark.h"
#include "ECS/Components/SkeletalAnimation.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/Villager.h"
#include "ECS/Components/WallHug.h"
#include "ECS/CreaturePose.h"
#include "ECS/Events/Publish.h"
#include "ECS/Events/TeleportEvents.h"
#include "ECS/ObjectPlacement.h"
#include "ECS/Registry.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/Implementations/VillagerPhysics.h"
#include "ECS/Systems/WorldEffectsInterface.h"
#include "EngineConfig.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Resources/ResourcesInterface.h"

namespace openblack::ecs
{
using namespace components;

namespace
{
/// What the draw trace keeps between calls, in the debug hooks' store (Locator::debugHooks)
struct MobileDrawingDebugHooksState
{
	int traced {0}; // OPENBLACK_DRAW_TRACE: lines written so far (+1000 while a frame has written its line)
};

MobileDrawingDebugHooksState& MobileDrawingDebugHooksData()
{
	if (!Locator::debugHooks::has_value())
	{
		std::fputs("ecs::mobile_drawing: no debug hooks in the locator (Locator::debugHooks)\n", stderr);
		std::abort();
	}
	return Locator::debugHooks::value().Get<MobileDrawingDebugHooksState>();
}

/// The worker pool the frame's poses are worked out on, kept with the world's effects (Locator::worldEffects): made once,
/// on the threads every pool shares; none without that store (a test), which works them out in one pass
struct MobileDrawingPoolState
{
	std::unique_ptr<WorkerPool> pool;
};

WorkerPool* MobileDrawingPool()
{
	if (!Locator::worldEffects::has_value())
	{
		return nullptr;
	}
	auto& state = Locator::worldEffects::value().Get<MobileDrawingPoolState>();
	if (state.pool == nullptr)
	{
		state.pool = MakeWorkerPool();
	}
	return state.pool.get();
}

float Ground(const LandIslandInterface& island, float x, float z)
{
	return island.GetHeightAt(glm::vec2(x, z));
}

/// The slope shear's limit either way, and the most a thing may be above the land to be sheared
constexpr float k_MaxShear = 0.3f;
constexpr float k_ShearMaxAltitude = 0.2f;
/// A villager's drawn yaw: its turn a millisecond (the float 0.003), the quarter turn past which it turns faster (the
/// float pi / 2) and the double 2 / pi it is scaled by there (its bits, as the game's constant holds it)
constexpr float k_TurnRate = 0.003f;
constexpr float k_HalfPiFloat = 1.57079637f;
constexpr double k_TwoOverPi = std::bit_cast<double>(uint64_t {0x3FE45F306446F9B4});

/// What Interpolates reads for every mobile of a pass: the registry, and the clips and the state table looked up the
/// first time one is needed (a pass with no animated mobile needs neither)
class InterpolationLookups
{
public:
	explicit InterpolationLookups(const Registry& registry)
	    : registry(registry)
	{
	}
	const Registry& registry;

	[[nodiscard]] const resources::AnimationManager& Animations()
	{
		if (_animations == nullptr)
		{
			_animations = &Locator::resources::value().GetAnimations();
		}
		return *_animations;
	}
	[[nodiscard]] const auto& StateTable()
	{
		if (_table == nullptr)
		{
			_table = &Locator::infoConstants::value().villagerStateTable;
		}
		return *_table;
	}

private:
	const resources::AnimationManager* _animations {nullptr};
	const decltype(InfoConstants::villagerStateTable)* _table {nullptr};
};

/// the villager moves for its animation (its state's info flag) and plays a distance-synced clip, or the animal moved
bool Interpolates(InterpolationLookups& lookups, entt::entity entity, bool villager, const Transform& transform,
                  const DrawPosition& draw)
{
	const auto& registry = lookups.registry;
	const auto* animation = registry.TryGet<const SkeletalAnimation>(entity);
	if (animation == nullptr || !animation->hasClip)
	{
		return false;
	}
	// one lookup of the clip (an empty handle when the cache has none)
	const auto clip = lookups.Animations().Handle(animation->clip);
	if (!clip || clip->GetCycleDistance() < 0.05f)
	{
		return false;
	}
	if (villager)
	{
		const auto* action = registry.TryGet<const LivingAction>(entity);
		const auto state = action != nullptr ? action->states[static_cast<size_t>(LivingAction::Index::Top)] : 0;
		const auto& table = lookups.StateTable();
		return state < table.size() && table[state].field0x14 != 0;
	}
	// moving: the position differs from the turn's start in x or z
	return draw.turnStart.x != transform.position.x || draw.turnStart.z != transform.position.z;
}
} // namespace

void BeginLivingTurn(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(entity) || !registry.AllOf<Transform>(entity))
	{
		return;
	}
	const auto& startTransform = registry.Get<const Transform>(entity);
	const auto position = startTransform.position;
	auto* draw = registry.TryGet<DrawPosition>(entity);
	if (draw == nullptr)
	{
		draw = &registry.Assign<DrawPosition>(entity);
	}
	draw->turnStart = position;
	draw->started = true;
	draw->continuousEnd = position;
	draw->turnStartRotation = startTransform.rotation;
	draw->continuousMoved = false;
	draw->continuousBroken = false;
}

void NoteContinuousMove(Registry& registry, entt::entity entity, glm::vec3 before)
{
	// looked up through the const registry, which creates no storage (the state hash counts the storages)
	const Registry& lookup = registry;
	if (lookup.TryGet<const DrawPosition>(entity) == nullptr || lookup.TryGet<const Transform>(entity) == nullptr)
	{
		return;
	}
	auto& draw = registry.Get<DrawPosition>(entity);
	if (before != (draw.continuousMoved ? draw.continuousEnd : draw.turnStart))
	{
		draw.continuousBroken = true;
	}
	draw.continuousMoved = true;
	draw.continuousEnd = lookup.Get<const Transform>(entity).position;
}

glm::mat3 TurnBetween(const glm::mat3& from, const glm::mat3& to, float t) noexcept
{
	return glm::mat3_cast(glm::slerp(glm::quat_cast(from), glm::quat_cast(to), t));
}

bool DrawnSmoothly(bool started, bool moved, bool broken, glm::vec3 turnStart, glm::vec3 continuousEnd,
                   glm::vec3 position) noexcept
{
	return started && !broken && position == (moved ? continuousEnd : turnStart);
}

void SnapTurnStart(Registry& registry, entt::entity entity)
{
	// looked up through the const registry, which creates no storage for a component nobody has (the state hash
	// counts the storages)
	const Registry& lookup = registry;
	const auto* transform = lookup.TryGet<const Transform>(entity);
	if (transform == nullptr)
	{
		return;
	}
	if (lookup.TryGet<const DrawPosition>(entity) != nullptr)
	{
		auto& draw = registry.Get<DrawPosition>(entity);
		draw.turnStart = transform->position;
		// what is drawn starts the turn's moves afresh there too
		draw.continuousEnd = transform->position;
		draw.turnStartRotation = transform->rotation;
		draw.continuousMoved = false;
		draw.continuousBroken = false;
	}
	if (lookup.TryGet<const Shark>(entity) != nullptr)
	{
		registry.Get<Shark>(entity).turnStart = transform->position;
	}
	// a creature is drawn between where it was at the start of the turn and where it is at its end: both become here
	if (lookup.TryGet<const CreatureLocomotion>(entity) != nullptr)
	{
		auto& locomotion = registry.Get<CreatureLocomotion>(entity);
		locomotion.fromPosition = transform->position;
		locomotion.toPosition = transform->position;
	}
	if (lookup.TryGet<const CreatureDrawPose>(entity) != nullptr)
	{
		auto& pose = registry.Get<CreatureDrawPose>(entity);
		pose.position = transform->position;
		pose.rotation = transform->rotation;
	}
	// and its last turn poses are of where it was: it is drawn as posed each frame until it is posed for a turn here.
	// The copy the hand keeps for the game stays
	if (lookup.TryGet<const CreatureTurnPose>(entity) != nullptr)
	{
		auto& turnPose = registry.Get<CreatureTurnPose>(entity);
		turnPose.current.clear();
		turnPose.previous.clear();
	}
}

void NotifyTeleported(entt::entity entity)
{
	SnapTurnStart(Locator::entitiesRegistry::value(), entity);
	events::Publish(events::Teleported {.thing = entity});
}

float StepYawFollow(float& followYaw, float target, float milliseconds, float radiansPerSecond, bool snap)
{
	const float aim = affine::WrapAngle(target);
	const float current = affine::WrapAngle(followYaw);
	followYaw = current;
	if (current == aim || snap)
	{
		followYaw = aim;
		return 0.0f;
	}
	const float difference = affine::WrapAngle(aim - current);
	const float step = (milliseconds * 0.001f) * radiansPerSecond;
	if (std::abs(difference) <= step)
	{
		followYaw = aim;
		return 0.0f;
	}
	followYaw = difference > 0.0f ? step + current : current - step;
	return followYaw - aim;
}

namespace
{
/// A villager's or an animal's drawn turn and slope shear this frame, from its drawn point: a villager at its drawn yaw
/// (turned by its draw only: `drawn`), banked (a bird), sheared on the slope, and the drawing's own copies
/// (`villager`: whether the entity is a villager, as the caller has found)
void PoseTurnAndShear(Registry& registry, const LandIslandInterface& island, entt::entity entity, DrawPosition& draw,
                      const Transform& transform, float t, float milliseconds, bool smoothing, bool drawn, bool villager)
{
	// yaw: a villager's drawn yaw turns towards the real yaw, 0.003 rad/ms, past 90 degrees 0.012 * |d| / pi rad/ms;
	// animals turn once per turn (their SetTowardsAngle limits it instead)
	// (the reads through the const registry, which makes no storage: the mobile drawing runs this on the worker pool)
	const auto& lookup = std::as_const(registry);
	draw.rotation = transform.rotation;
	if (const auto* wallHug = lookup.TryGet<const WallHug>(entity); wallHug != nullptr && villager)
	{
		// its draw turns it towards its y angle; between its draws it keeps the angle it was last drawn at
		if (drawn)
		{
			StepDrawnYaw(draw, wallHug->yAngle, static_cast<uint32_t>(milliseconds));
		}
		// drawn at the angle its draw places it with, a quarter turn on (as InitializeStep turns the Transform)
		draw.rotation = affine::AngleY((draw.hasObjectYaw ? draw.objectYaw : draw.yaw) + glm::half_pi<float>());
		// a SuperVillager (ECS/SuperVillager.h): its own turn over this one, in the object's yaw (this yaw + 90
		// degrees, the angle of AngleY above), so that Wrap folds the same values. Only followDrawnTurn takes it: the
		// original turns a local copy of the sheared matrix, so draw.rotation stays the object's for the shear below
		// and every other reader (ecs::DrawnBodyModel)
		if (drawn && draw.followRate > 0.0f)
		{
			const float objectYaw = draw.yaw + glm::half_pi<float>();
			if (!draw.hasFollowYaw)
			{
				// (openblack) made before its first draw (no drawn yaw yet): ECS/SuperVillager's Create sets it
				// otherwise (to the object's yaw)
				draw.followYaw = objectYaw;
				draw.hasFollowYaw = true;
			}
			draw.followDrawnTurn = 0.0f;
			// only while its region is on screen
			if (!draw.followFrozen)
			{
				const float turn = StepYawFollow(draw.followYaw, objectYaw, milliseconds, draw.followRate, draw.followSnap);
				if (draw.followTurn)
				{
					draw.followDrawnTurn = turn;
				}
			}
		}
	}
	// a dove: the bank zoomer advances by the frame's game time as it is drawn and rolls the drawn matrix about its
	// forward axis (rows 0 and 1 rotated by the bank)
	float bankCos = 1.0f;
	float bankSin = 0.0f;
	if (const auto* brain = lookup.TryGet<const AnimalBrain>(entity);
	    brain != nullptr && (brain->bank.value != 0.0f || brain->bank.IsMoving()))
	{
		// its draw advances the bank, only as it is drawn (never on the pool)
		if (drawn)
		{
			registry.Get<AnimalBrain>(entity).bank.Update(milliseconds * 0.001f);
		}
		const float c = std::cos(brain->bank.value);
		const float s = std::sin(brain->bank.value);
		bankCos = c;
		bankSin = s;
		const glm::vec3 x = draw.rotation[0];
		const glm::vec3 y = draw.rotation[1];
		draw.rotation[0] = c * x - s * y;
		draw.rotation[1] = s * x + c * y;
	}
	// slope: shears the object on the land (altitude <= 0.2): the rise one unit along its x and z axes, each clamped to
	// +-0.3
	draw.shearX = 0.0f;
	draw.shearZ = 0.0f;
	const float ground = Ground(island, draw.position.x, draw.position.z);
	const auto* animal = lookup.TryGet<const Animal>(entity);
	const bool bird = animal != nullptr && ecs::animal_ai::IsFlyingSpecies(animal->type);
	if (draw.position.y - ground <= 0.2f && !bird)
	{
		// the object matrix's rows, with its scale
		const glm::vec3 x = draw.rotation[0] * transform.scale.x;
		const glm::vec3 z = draw.rotation[2] * transform.scale.z;
		draw.shearX = std::clamp(Ground(island, draw.position.x + x.x, draw.position.z + x.z) - draw.position.y, -0.3f, 0.3f);
		draw.shearZ = std::clamp(Ground(island, draw.position.x + z.x, draw.position.z + z.z) - draw.position.y, -0.3f, 0.3f);
	}
	// what is only drawn: with the View menu's smooth drawing (not as the original), an animal's or a bird's
	// turn drawn between its start and end whenever the turn was all its own steps; else the original's pose above
	const bool smooth = smoothing && !villager &&
	                    DrawnSmoothly(draw.started, draw.continuousMoved, draw.continuousBroken, draw.turnStart,
	                                  draw.continuousEnd, transform.position);
	draw.drawPosition = smooth ? glm::mix(draw.turnStart, transform.position, t) : draw.position;
	draw.drawRotation = draw.rotation;
	// an animal or a bird turns once per turn: drawn turning between the turn's start and end (a villager's drawn
	// yaw already turns by itself, above), then banked as above
	if (smooth && !villager && draw.turnStartRotation != transform.rotation)
	{
		draw.drawRotation = TurnBetween(draw.turnStartRotation, transform.rotation, t);
		const glm::vec3 x = draw.drawRotation[0];
		const glm::vec3 y = draw.drawRotation[1];
		draw.drawRotation[0] = bankCos * x - bankSin * y;
		draw.drawRotation[1] = bankSin * x + bankCos * y;
	}
	draw.drawShearX = draw.shearX;
	draw.drawShearZ = draw.shearZ;
	if (draw.drawPosition != draw.position || draw.drawRotation != draw.rotation)
	{
		draw.drawShearX = 0.0f;
		draw.drawShearZ = 0.0f;
		const float drawGround = Ground(island, draw.drawPosition.x, draw.drawPosition.z);
		if (draw.drawPosition.y - drawGround <= 0.2f && !bird)
		{
			const glm::vec3 x = draw.drawRotation[0] * transform.scale.x;
			const glm::vec3 z = draw.drawRotation[2] * transform.scale.z;
			draw.drawShearX = std::clamp(
			    Ground(island, draw.drawPosition.x + x.x, draw.drawPosition.z + x.z) - draw.drawPosition.y, -0.3f, 0.3f);
			draw.drawShearZ = std::clamp(
			    Ground(island, draw.drawPosition.x + z.x, draw.drawPosition.z + z.z) - draw.drawPosition.y, -0.3f, 0.3f);
		}
	}
	draw.hasDrawPose = true;
}

void PoseTurnAndShear(Registry& registry, const LandIslandInterface& island, entt::entity entity, DrawPosition& draw,
                      const Transform& transform, float t, float milliseconds, bool smoothing, bool drawn)
{
	PoseTurnAndShear(registry, island, entity, draw, transform, t, milliseconds, smoothing, drawn,
	                 std::as_const(registry).AllOf<Villager>(entity));
}

} // namespace

void UpdateMobileDrawing(float turnFraction, float milliseconds)
{
	if (!Locator::terrainSystem::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	const auto& island = Locator::terrainSystem::value();
	const float t = std::clamp(turnFraction, 0.0f, 0.99f);
	const bool smoothing = Locator::config::has_value() && Locator::config::value().smoothDrawing;
	// the entities whose drawn placement changed this frame, whose rows are written again
	// (openblack engine) each one's pose is its own: worked out on the worker pool in chunks of the storage's order, each
	// chunk's changes listed in that order and the chunks' lists joined in theirs, so the marks are the one pass's
	std::vector<std::tuple<entt::entity, DrawPosition*, const Transform*>> drawn;
	registry.Each<DrawPosition, const Transform>(
	    [&drawn](entt::entity entity, DrawPosition& draw, const Transform& transform) {
		    drawn.emplace_back(entity, &draw, &transform);
	    },
	    entt::exclude<Unavailable>);
	const bool any = !drawn.empty();
	const auto poseOne = [&registry, &island, t, milliseconds, smoothing](InterpolationLookups& lookups, entt::entity entity,
	                                                                      DrawPosition& draw, const Transform& transform) {
		const DrawPosition before = draw;
		const bool villager = std::as_const(registry).AllOf<Villager>(entity);
		// position: lerps the start and end of the last turn, each at its land height (+ its altitude)
		if (draw.started && Interpolates(lookups, entity, villager, transform, draw))
		{
			const float y0 = draw.turnStart.y;
			const float y1 = transform.position.y;
			draw.position = glm::vec3(glm::mix(draw.turnStart.x, transform.position.x, t), glm::mix(y0, y1, t),
			                          glm::mix(draw.turnStart.z, transform.position.z, t));
		}
		else
		{
			draw.position = transform.position;
		}
		PoseTurnAndShear(registry, island, entity, draw, transform, t, milliseconds, smoothing, false, villager);
		return !(before == draw);
	};
	constexpr size_t k_Chunk = 256;
	const auto changed = chunked::Collect<entt::entity>(drawn.size(), k_Chunk, MobileDrawingPool(),
	                                                    [&](size_t first, size_t end, std::vector<entt::entity>& out) {
		                                                    InterpolationLookups lookups(registry);
		                                                    for (size_t i = first; i < end; ++i)
		                                                    {
			                                                    const auto& [entity, draw, transform] = drawn[i];
			                                                    if (poseOne(lookups, entity, *draw, *transform))
			                                                    {
				                                                    out.push_back(entity);
			                                                    }
		                                                    }
	                                                    });
	InterpolationLookups lookups(registry);
	// the drawn matrices of those that moved are named. (pending, the rows' write of the changed rows alone) a frame in
	// which none moved still marks every row, as before, since some rows follow the frame's own inputs (the land light
	// and the haze by the camera, the distance bands) with no entity changing: that write of the changed rows will
	// mark nothing here and take those rows from the frame inputs' versions instead
	if (any)
	{
		if (changed.empty())
		{
			registry.SetDirty();
		}
		else
		{
			registry.SetDirty(changed);
		}
	}
	// OPENBLACK_DRAW_TRACE=1: the drawn and real position of the first walking villager, every frame for a while
	auto& traced = MobileDrawingDebugHooksData().traced;
	static const debug_env::Variable k_DrawTrace("OPENBLACK_DRAW_TRACE");
	if (traced < 400 && milliseconds > 0.0f && k_DrawTrace.Get() != nullptr)
	{
		registry.Each<const DrawPosition, const Transform, const Villager>(
		    [&](entt::entity entity, const DrawPosition& draw, const Transform& transform, const Villager&) {
			    if (traced >= 400 || draw.position == transform.position ||
			        !Interpolates(lookups, entity, true, transform, draw))
			    {
				    return;
			    }
			    ++traced;
			    if (auto logger = spdlog::get("game"); logger != nullptr)
			    {
				    SPDLOG_LOGGER_INFO(logger,
				                       "Draw trace: {} t {:.2f} drawn ({:.3f}, {:.3f}) real ({:.3f}, {:.3f}) yaw {:.3f}",
				                       static_cast<uint32_t>(entity), t, draw.position.x, draw.position.z, transform.position.x,
				                       transform.position.z, draw.yaw);
			    }
			    traced += 1000; // one villager per frame
		    },
		    entt::exclude<Unavailable>);
		if (traced >= 1000)
		{
			traced -= 1000;
		}
	}
}

void DrawMobileTurns(entt::entity entity, float turnFraction, float milliseconds)
{
	if (!Locator::terrainSystem::has_value() || !Locator::entitiesRegistry::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	auto* draw = registry.TryGet<DrawPosition>(entity);
	const auto* transform = std::as_const(registry).TryGet<const Transform>(entity);
	if (draw == nullptr || transform == nullptr || std::as_const(registry).AllOf<Unavailable>(entity))
	{
		return;
	}
	const bool smoothing = Locator::config::has_value() && Locator::config::value().smoothDrawing;
	const DrawPosition before = *draw;
	PoseTurnAndShear(registry, Locator::terrainSystem::value(), entity, *draw, *transform,
	                 std::clamp(turnFraction, 0.0f, 0.99f), milliseconds, smoothing, true);
	// turned as it is drawn, after the mobile drawing's own marks: its row is written again
	if (!(before == *draw))
	{
		registry.SetDirty(entity);
	}
}

float StepDrawnYaw(DrawPosition& draw, float yAngle, uint32_t milliseconds) noexcept
{
	// the villager's constructor starts the drawn yaw at 0: it turns from there
	if (!draw.hasYaw)
	{
		draw.yaw = 0.0f;
		draw.hasYaw = true;
	}
	// the difference, each side into [-pi, pi] as the draw folds it
	const float d = affine::WrapAngle(affine::WrapAngle(yAngle) - draw.yaw);
	const float step = VillagerDrawTurnStep(std::abs(d), milliseconds);
	if (!(step <= std::abs(d)))
	{
		// it reaches its y angle: drawn at it, kept as it is
		draw.yaw = yAngle;
		draw.objectYaw = yAngle;
	}
	else
	{
		// a step towards it: drawn at the stepped yaw, then kept wrapped
		const float stepped = d > 0.0f ? step + draw.yaw : draw.yaw - step;
		draw.objectYaw = stepped;
		draw.yaw = affine::WrapAngle(stepped);
	}
	draw.hasObjectYaw = true;
	return draw.objectYaw;
}

float VillagerDrawTurnStep(float absDifference, uint32_t milliseconds) noexcept
{
	namespace x87 = game_math::x87;
	const double ms = static_cast<double>(milliseconds);
	const double difference = absDifference;
	// within a quarter turn (the float pi / 2): 0.003 a millisecond, the product rounded once at the FPU's 24 bits
	if (difference <= static_cast<double>(k_HalfPiFloat))
	{
		return x87::Store(x87::Mul(ms, static_cast<double>(k_TurnRate)));
	}
	// beyond: (|d| 2/pi + |d| 2/pi) 0.003, 2/pi a double the FPU multiplies by exactly before it rounds
	const double scaled = x87::Mul(x87::Extended {.high = k_TwoOverPi, .low = 0.0}, difference);
	const double rate = x87::Mul(x87::Add(scaled, scaled), static_cast<double>(k_TurnRate));
	return x87::Store(x87::Mul(ms, rate));
}

glm::mat4 RollByBank(const glm::mat4& cells, float bank)
{
	namespace x87 = game_math::x87;
	// the cosine stored as a float, the sine left on the FPU's stack; each product and sum rounded at 24 bits
	const auto sineCosine = x87::SinCos(static_cast<double>(bank));
	const double c = x87::Store(sineCosine.cos);
	auto rolled = cells;
	for (int i = 0; i < 3; ++i)
	{
		const double row0 = cells[0][i];
		const double row1 = cells[1][i];
		rolled[0][i] = x87::Store(x87::Sub(x87::Mul(c, row0), x87::Mul(sineCosine.sin, row1)));
		rolled[1][i] = x87::Store(x87::Add(x87::Mul(c, row1), x87::Mul(sineCosine.sin, row0)));
	}
	return rolled;
}

std::optional<glm::mat4> BankedForItsDraw(const Registry& registry, entt::entity entity)
{
	const auto* animal = registry.TryGet<const Animal>(entity);
	const auto* brain = registry.TryGet<const AnimalBrain>(entity);
	if (animal == nullptr || brain == nullptr || !ecs::animal_ai::IsFlyingSpecies(animal->type) || brain->bank.value == 0.0f ||
	    !registry.AllOf<Transform>(entity))
	{
		return std::nullopt;
	}
	return RollByBank(object_placement::Of(registry, entity).cells, brain->bank.value);
}

float ClampShear(float rise) noexcept
{
	// at most 0.3, then at least -0.3, as the original's min and max (a NaN rise comes out 0.3)
	const float atMost = rise < k_MaxShear ? rise : k_MaxShear;
	return atMost > -k_MaxShear ? atMost : -k_MaxShear;
}

glm::mat4 ShearOnTheSlope(const glm::mat4& cells, float shearX, float shearZ) noexcept
{
	auto sheared = cells;
	sheared[0] += shearX * cells[1];
	sheared[2] += shearZ * cells[1];
	return sheared;
}

std::optional<DrawnLiving> DrawnLivingPlacement(const Registry& registry, entt::entity entity)
{
	return DrawnLivingPlacement(registry, entity,
	                            Locator::terrainSystem::has_value() ? &Locator::terrainSystem::value() : nullptr);
}

std::optional<DrawnLiving> DrawnLivingPlacement(const Registry& registry, entt::entity entity,
                                                const LandIslandInterface* island)
{
	const auto* transform = registry.TryGet<const Transform>(entity);
	if (transform == nullptr || registry.AllOf<HandDrawPose>(entity))
	{
		return std::nullopt;
	}
	const float scale = transform->scale.x;
	const auto* draw = registry.TryGet<const DrawPosition>(entity);
	// the y angle: a villager's drawn one, else the thing's own; placed a quarter turn on
	const float yaw = draw != nullptr && draw->hasObjectYaw && registry.AllOf<Villager>(entity)
	                      ? draw->objectYaw
	                      : villager_physics::ObjectYAngle(registry, entity);
	const float yAngle = yaw + glm::half_pi<float>();
	// in the physics: drawn at the physics' pose, at the body's scale
	if (const auto* flight = registry.TryGet<const PhysicsDrawPose>(entity); flight != nullptr)
	{
		return DrawnLiving {
		    .cells = DrawnModel(registry, entity, false), .yAngle = yAngle, .scale = flight->scale.value_or(scale)};
	}
	const glm::vec3 point = draw != nullptr ? draw->position : transform->position;
	const auto placed = affine::PlacementMatrix(point, yAngle, scale);
	// a bird is never sheared, and its bank is taken off again once it is drawn
	const auto* animal = registry.TryGet<const Animal>(entity);
	const bool bird = animal != nullptr && ecs::animal_ai::IsFlyingSpecies(animal->type);
	if (bird || island == nullptr)
	{
		return DrawnLiving {.cells = placed, .yAngle = yAngle, .scale = scale};
	}
	// on the land: its game position at most 0.2 above it; the rises under the ends of its x and z rows
	if (!(transform->position.y - Ground(*island, transform->position.x, transform->position.z) <= k_ShearMaxAltitude))
	{
		return DrawnLiving {.cells = placed, .yAngle = yAngle, .scale = scale};
	}
	const glm::vec3 right = point + glm::vec3(placed[0]);
	const glm::vec3 front = point + glm::vec3(placed[2]);
	const float shearX = ClampShear(Ground(*island, right.x, right.z) - point.y);
	const float shearZ = ClampShear(Ground(*island, front.x, front.z) - point.y);
	return DrawnLiving {.cells = ShearOnTheSlope(placed, shearX, shearZ), .yAngle = yAngle, .scale = scale};
}

namespace
{
/// The components DrawnModel reads: through the registry, or through the storages a walk looked up once
struct PoseLookup
{
	const Registry& registry;
	const DrawnPoseStorages* storages;
	template <typename Component>
	[[nodiscard]] const Component* TryGet(entt::entity entity, const entt::sparse_set* DrawnPoseStorages::*storage) const
	{
		if (storages == nullptr)
		{
			return registry.TryGet<const Component>(entity);
		}
		const auto* found = Registry::TryGetIn<Component>(storages->*storage, entity);
		assert(found == registry.TryGet<const Component>(entity));
		return found;
	}
};

/// DrawnModel's body; `known`: the entity's Transform when the caller has it
/// The poses DrawnModelWith looked up for an entity, for DrawnBodyModelWith to take again instead of a second lookup:
/// none when it returned before them (a carried matrix or a prop's drawn model), the draw position only when it asked
struct FoundPoses
{
	bool reached {false};
	const HandDrawPose* inHand {nullptr};
	const PhysicsDrawPose* flying {nullptr};
	bool drawAsked {false};
	const DrawPosition* draw {nullptr};
};

glm::mat4 DrawnModelWith(const PoseLookup& look, entt::entity entity, const Transform* known, bool slopeShear, PoseOf pose,
                         FoundPoses* found = nullptr)
{
	const auto& registry = look.registry;
	// a carried tool is drawn with the matrix its owner's drawing pose gives it (ECS/CarriedProps.h); a thing a particle
	// carries, with the matrix its particle gives it (ParticleDrawnMatrix)
	if (pose == PoseOf::Drawing)
	{
		if (const auto* carried = look.TryGet<ParticleDrawnMatrix>(entity, &DrawnPoseStorages::particleMatrix);
		    carried != nullptr)
		{
			return carried->model;
		}
		if (const auto* prop = look.TryGet<CarriedProp>(entity, &DrawnPoseStorages::carriedProp);
		    prop != nullptr && prop->drawModel.has_value())
		{
			return *prop->drawModel;
		}
	}
	const auto& transform = known != nullptr ? *known : registry.Get<const Transform>(entity);
	// an object in the render hand first, at the hand's pose (HandDrawPose: the hand's Tug / Holding state draws it out
	// of the map), with no slope shear
	const auto* inHand = look.TryGet<HandDrawPose>(entity, &DrawnPoseStorages::handPose);
	const auto* flying = inHand == nullptr ? look.TryGet<PhysicsDrawPose>(entity, &DrawnPoseStorages::physicsPose) : nullptr;
	// a creature that walks or turns is drawn between where its last turn started and ended (decided here, per row;
	// every other object has no creature pose). Standing, its pose is its Transform, which is drawn as it is
	const auto* creaturePose = look.TryGet<CreatureDrawPose>(entity, &DrawnPoseStorages::creaturePose);
	auto between = inHand == nullptr && flying == nullptr && creaturePose != nullptr
	                   ? creature_pose::BetweenTurns(registry, entity)
	                   : std::nullopt;
	if (between && between->position == transform.position && between->rotation == transform.rotation)
	{
		between.reset();
	}
	const bool drawAsked = inHand == nullptr && flying == nullptr && !between;
	const auto* draw = drawAsked ? look.TryGet<DrawPosition>(entity, &DrawnPoseStorages::drawPosition) : nullptr;
	if (found != nullptr)
	{
		*found = {.reached = true, .inHand = inHand, .flying = flying, .drawAsked = drawAsked, .draw = draw};
	}
	// the drawing's own pose (smooth between turns) only for the renderer, once it has been set
	const bool drawing = draw != nullptr && pose == PoseOf::Drawing && draw->hasDrawPose;
	const auto& rotation = inHand != nullptr   ? inHand->rotation
	                       : flying != nullptr ? flying->rotation
	                       : between           ? between->rotation
	                       : drawing           ? draw->drawRotation
	                       : draw != nullptr   ? draw->rotation
	                                           : transform.rotation;
	const auto& position = inHand != nullptr   ? inHand->position
	                       : flying != nullptr ? flying->position
	                       : between           ? between->position
	                       : drawing           ? draw->drawPosition
	                       : draw != nullptr   ? draw->position
	                                           : transform.position;
	// a creature in its temple's pen is drawn smaller than it is (ECS/PlayerCreature)
	const bool penScale = creaturePose != nullptr && creaturePose->scale.has_value();
	// in the physics' flight at the body's scale, the object's when it went in
	const glm::vec3 scale = penScale                                         ? *creaturePose->scale
	                        : flying != nullptr && flying->scale.has_value() ? glm::vec3(*flying->scale)
	                                                                         : transform.scale;
	// an object drawn where it stands: its model's own placement (ECS/ObjectPlacement.h), never the matrix a draw left
	// for the game; the Transform's model for an object that has none
	const bool standing = inHand == nullptr && flying == nullptr && !between && draw == nullptr && !penScale;
	auto model = standing ? object_placement::OwnOf(registry, entity, transform,
	                                                look.TryGet<ObjectMatrix>(entity, &DrawnPoseStorages::objectMatrix))
	                            .cells
	                      : affine::Model(position, rotation, scale);
	if (inHand != nullptr)
	{
		model[1] *= inHand->upStretch; // the up row of LH, glm's column 1
	}
	if (draw != nullptr && slopeShear)
	{
		model[0] += (drawing ? draw->drawShearX : draw->shearX) * model[1];
		model[2] += (drawing ? draw->drawShearZ : draw->shearZ) * model[1];
	}
	return model;
}

/// DrawnBodyModel's body over DrawnModelWith
glm::mat4 DrawnBodyModelWith(const PoseLookup& look, entt::entity entity, const Transform* known, PoseOf pose)
{
	FoundPoses found;
	auto model = DrawnModelWith(look, entity, known, true, pose, &found);
	// (inferred) not over a physics pose: the yaw stage follows the villager's drawn yaw, which that pose does not use
	// (the poses the model's lookups found, taken again: the physics' is looked up only without the hand's, so a hand's
	// pose already says there is no draw position to follow; looked up as before where they were not asked)
	const DrawPosition* draw = nullptr;
	if (found.reached)
	{
		const bool posed = found.inHand != nullptr || found.flying != nullptr;
		draw = posed             ? nullptr
		       : found.drawAsked ? found.draw
		                         : look.TryGet<DrawPosition>(entity, &DrawnPoseStorages::drawPosition);
		assert(draw == (look.TryGet<PhysicsDrawPose>(entity, &DrawnPoseStorages::physicsPose) != nullptr ||
		                        look.TryGet<HandDrawPose>(entity, &DrawnPoseStorages::handPose) != nullptr
		                    ? nullptr
		                    : look.TryGet<DrawPosition>(entity, &DrawnPoseStorages::drawPosition)));
	}
	else
	{
		draw = look.TryGet<PhysicsDrawPose>(entity, &DrawnPoseStorages::physicsPose) != nullptr ||
		               look.TryGet<HandDrawPose>(entity, &DrawnPoseStorages::handPose) != nullptr
		           ? nullptr
		           : look.TryGet<DrawPosition>(entity, &DrawnPoseStorages::drawPosition);
	}
	if (draw == nullptr || draw->followDrawnTurn == 0.0f)
	{
		return model;
	}
	// the sheared matrix copied, only the copy turned (rows 0 and 2): c stored as a float, s kept in extended precision;
	// the translation is not touched
	const double turn = static_cast<double>(draw->followDrawnTurn);
	glm::mat3 axes(model);
	affine::RotateY(axes, static_cast<float>(std::cos(turn)), std::sin(turn));
	for (int i = 0; i < 3; ++i)
	{
		model[i] = glm::vec4(axes[i], model[i][3]);
	}
	return model;
}
} // namespace

glm::mat4 DrawnModel(const Registry& registry, entt::entity entity, bool slopeShear, PoseOf pose)
{
	return DrawnModelWith({.registry = registry, .storages = nullptr}, entity, nullptr, slopeShear, pose);
}

glm::vec3 DrawnPosition(const Registry& registry, entt::entity entity, PoseOf pose)
{
	return glm::vec3(DrawnModel(registry, entity, false, pose)[3]);
}

glm::mat4 DrawnBodyModel(const Registry& registry, entt::entity entity, PoseOf pose)
{
	return DrawnBodyModelWith({.registry = registry, .storages = nullptr}, entity, nullptr, pose);
}

DrawnPoseStorages DrawnPoseStorages::Of(const Registry& registry)
{
	return {
	    .particleMatrix = registry.StorageIfAny<ParticleDrawnMatrix>(),
	    .carriedProp = registry.StorageIfAny<CarriedProp>(),
	    .handPose = registry.StorageIfAny<HandDrawPose>(),
	    .physicsPose = registry.StorageIfAny<PhysicsDrawPose>(),
	    .creaturePose = registry.StorageIfAny<CreatureDrawPose>(),
	    .drawPosition = registry.StorageIfAny<DrawPosition>(),
	    .objectMatrix = registry.StorageIfAny<ObjectMatrix>(),
	};
}

glm::mat4 DrawnBodyModel(const Registry& registry, entt::entity entity, const Transform& transform, PoseOf pose,
                         const DrawnPoseStorages& storages)
{
	return DrawnBodyModelWith({.registry = registry, .storages = &storages}, entity, &transform, pose);
}

glm::mat4 ShadowCasterModel(const Registry& registry, entt::entity entity, const glm::mat4& drawn)
{
	const auto* draw =
	    registry.AnyOf<PhysicsDrawPose, HandDrawPose>(entity) ? nullptr : registry.TryGet<const DrawPosition>(entity);
	if (draw == nullptr || draw->followDrawnTurn == 0.0f)
	{
		return drawn;
	}
	return DrawnModel(registry, entity, true, PoseOf::Drawing);
}

std::string DescribeDrawnPose(const Registry& registry, entt::entity entity)
{
	const auto* transform = registry.Valid(entity) ? registry.TryGet<const Transform>(entity) : nullptr;
	if (transform == nullptr)
	{
		return "no Transform";
	}
	const auto* pose = registry.TryGet<const CreatureDrawPose>(entity);
	const auto between = pose != nullptr ? creature_pose::BetweenTurns(registry, entity) : std::nullopt;
	const bool asTransform =
	    between.has_value() && between->position == transform->position && between->rotation == transform->rotation;
	const char* from = registry.AllOf<HandDrawPose>(entity)      ? "the hand's pose"
	                   : registry.AllOf<PhysicsDrawPose>(entity) ? "the physics' pose"
	                   : between.has_value() && !asTransform     ? "its pose between turns"
	                   : between.has_value()                     ? "its Transform (its pose between turns equal to it)"
	                   : registry.AllOf<DrawPosition>(entity)    ? "its DrawPosition"
	                                                             : "its Transform";
	std::string out = fmt::format("drawn from {}", from);
	if (pose != nullptr)
	{
		out += pose->scale.has_value() ? fmt::format(", its drawn scale {}", pose->scale->x) : ", no drawn scale";
	}
	if (const auto* locomotion = registry.TryGet<const CreatureLocomotion>(entity); locomotion != nullptr)
	{
		out += fmt::format(", its walk {}, the turn's end {} its Transform", locomotion->started ? "started" : "not started",
		                   locomotion->toPosition == transform->position ? "at" : "not at");
	}
	return out;
}

} // namespace openblack::ecs
