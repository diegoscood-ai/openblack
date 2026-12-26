/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include <L3DFile.h>
#include <LNDFile.h>
#include <fmt/format.h>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/rotate_vector.hpp>
#include <spdlog/spdlog.h>

#include "3D/AffineMatrix.h"
#include "3D/AllMeshes.h"
#include "3D/Billboard.h"
#include "3D/HandOrientation.h"
#include "3D/L3DMesh.h"
#include "3D/L3DSubMesh.h"
#include "3D/LandIslandInterface.h"
#include "3D/LandMorph.h"
#include "3D/MapCoords.h"
#include "3D/ObjectMatrix.h"
#include "3D/PickMask.h"
#include "3D/TempleInteriorInterface.h"
#include "Camera/Camera.h"
#include "Camera/CameraModel.h"
#include "Creature/CreatureFeedback.h"
#include "Debug/DebugEnv.h"
#include "Debug/TraceLog.h"
#include "ECS/Abodes.h"
#include "ECS/AnimalAI.h"
#include "ECS/Animations.h"
#include "ECS/Archetypes/AbodeArchetype.h"
#include "ECS/Archetypes/HandArchetype.h"
#include "ECS/Archetypes/MobileStaticArchetype.h"
#include "ECS/Archetypes/PotArchetype.h"
#include "ECS/Archetypes/TreeArchetype.h"
#include "ECS/CarriedProps.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Alpha.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/AnimatedStatic.h"
#include "ECS/Components/CarriedByTornado.h"
#include "ECS/Components/ComputerHand.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureBodyPlacement.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/DrawMesh.h"
#include "ECS/Components/DrawnWith.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/Fixed.h"
#include "ECS/Components/Forest.h"
#include "ECS/Components/Hand.h"
#include "ECS/Components/HandDrawPose.h"
#include "ECS/Components/HandFxPart.h"
#include "ECS/Components/LandMovedUnder.h"
#include "ECS/Components/LandscapeVortex.h"
#include "ECS/Components/LastDrawnMatrix.h"
#include "ECS/Components/MagicFireBall.h"
#include "ECS/Components/MagicShield.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Mobile.h"
#include "ECS/Components/MorphWithTerrain.h"
#include "ECS/Components/NotDrawn.h"
#include "ECS/Components/OneOffSpellSeed.h"
#include "ECS/Components/Physics.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/Reward.h"
#include "ECS/Components/SeeThrough.h"
#include "ECS/Components/ShowNeeds.h"
#include "ECS/Components/SkeletalAnimation.h"
#include "ECS/Components/SpellDispenser.h"
#include "ECS/Components/SpellIcon.h"
#include "ECS/Components/SpellSeed.h"
#include "ECS/Components/Sprite.h"
#include "ECS/Components/StoragePit.h"
#include "ECS/Components/StreetLantern.h"
#include "ECS/Components/Temple.h"
#include "ECS/Components/TownDesireFlag.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/VillageTotem.h"
#include "ECS/Components/Villager.h"
#include "ECS/CreaturePose.h"
#include "ECS/CreatureSkin.h"
#include "ECS/HandActionPoint.h"
#include "ECS/HandCursorDepth.h"
#include "ECS/HandLandPoint.h"
#include "ECS/HandMeshModel.h"
#include "ECS/HandMeshRay.h"
#include "ECS/HandPickReject.h"
#include "ECS/HandPixelPick.h"
#include "ECS/LogicMesh.h"
#include "ECS/MapCells.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/ObjectPhysics.h"
#include "ECS/ObjectPlacement.h"
#include "ECS/PuzzleTotemHand.h"
#include "ECS/Registry.h"
#include "ECS/ScriptHighlight.h"
#include "ECS/Systems/CinematicDirectorSystemInterface.h"
#include "ECS/Systems/CreatureFightSystemInterface.h"
#include "ECS/Systems/CreatureObjectActionSystemInterface.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/Systems/Implementations/VillagerHome.h"
#include "ECS/Systems/LeashSystemInterface.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "ECS/Systems/PickingSystemInterface.h"
#include "ECS/Systems/PlacementLogInterface.h"
#include "ECS/Systems/VillageTotemSystemInterface.h"
#include "ECS/ToBeDeleted.h"
#include "ECS/Town/Graveyard.h"
#include "ECS/VillageTotem.h"
#include "EngineConfig.h"
#include "FileSystem/FileSystemInterface.h"
#include "Game.h"
#include "GameClock.h"
#include "Graphics/PoseFit.h"
#include "Graphics/Texture2D.h"
#include "Hand/HandDemo.h"
#include "Hand/HandFeel.h"
#include "Hand/HandGrabRules.h"
#include "Hand/HandPlaceRules.h"
#include "Hand/HandStateRules.h"
#include "HandGrain.h"
#include "HandSystem.h"
#include "HandSystemDetail.h"
#include "InfoConstants.h"
#include "Input/GameCursor.h"
#include "Input/GamePackets.h"
#include "Input/LocalPlayer.h"
#include "Locator.h"
#include "Magic/Core/Spell.h"
#include "Magic/HandHoldPose.h"
#include "Magic/Objects/MagicFireBall.h"
#include "Magic/Objects/MagicTeleport.h"
#include "Profiler.h"
#include "Resources/Loaders.h"
#include "Resources/ResourceManager.h"
#include "Resources/ResourcesInterface.h"
#include "Windowing/WindowingInterface.h"
#include "Worship/Citadel.h"
#include "Worship/LeashPosts.h"
#include "Worship/TempleLeash.h"
#include "Worship/Worship.h"

using namespace openblack;
using namespace openblack::ecs::archetypes;
using namespace openblack::ecs::components;
using namespace openblack::ecs::systems;
using namespace openblack::ecs::systems::hand_detail;

namespace
{
// Hand_Boned_*2.l3d: 0 = palm (root), 8..19 = four fingers (3 phalanges), 10/13/16/19 = fingertips, 20/21 = thumb.
constexpr std::array<uint32_t, 1> k_PalmBones = {0};
constexpr std::array<uint32_t, 4> k_TipBones = {10, 13, 16, 19};
/// The temple entrance's mesh, Data\Citadel\OutsideMeshes\Entrance.l3d (Game.cpp loads that folder as "temple/<file>")
constexpr auto k_EntranceMesh = entt::hashed_string("temple/Entrance_l3d");

/// What the placement traces keep between calls, in the debug hooks' store (Locator::debugHooks)
struct HandPlacementDebugHooksState
{
	int gripTraceFrame {0};  // OPENBLACK_HAND_TRACE: frames of a land grip, one line every 30
	int hoverTraceFrame {0}; // OPENBLACK_HAND_TRACE: searches for the object under the hand, one line every 60
};

HandPlacementDebugHooksState& HandPlacementDebugHooksData()
{
	if (!Locator::debugHooks::has_value())
	{
		std::fputs("ecs::systems::HandSystem: no debug hooks in the locator (Locator::debugHooks)\n", stderr);
		std::abort();
	}
	return Locator::debugHooks::value().Get<HandPlacementDebugHooksState>();
}

/// Where the pixel test of a tree is made: the camera's matrix, the screen and the mouse pixel, and the ray's view
/// depth at its start and per unit along it (to give a depth back as a distance along the ray)
struct PixelPick
{
	glm::mat4 viewProjection;
	ecs::hand_pixel_pick::Screen screen;
	glm::vec2 pixel;
	float startDepth;
	float depthPerUnit;
};

/// A tree under the mouse pixel: its drawn sub-meshes, primitives and triangles in their order, each primitive with its
/// texture's pick mask from the resource system (none for the mesh's own skins, an untextured primitive or a texture
/// without one: every pixel counts); the first triangle that passes is the hit. Returns its view depth at the pixel
std::optional<float> TreeUnderPixel(const graphics::L3DMesh& mesh, const glm::mat4& toClip, const PixelPick& pick)
{
	const auto& masks = Locator::resources::value().GetPickMasks();
	// the texture a primitive draws with is the mesh's own skin first, else the pack's texture of that id
	const auto maskOf = [&mesh, &masks](uint32_t skinId) -> const ecs::hand_pixel_pick::Mask* {
		if (mesh.GetSkins().contains(skinId) || !masks.Contains(skinId))
		{
			return nullptr;
		}
		return &masks.Handle(skinId)->cells;
	};
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		// the sub-meshes the tree's draw draws
		const auto flags = subMesh->GetFlags();
		if (subMesh->IsPhysics() || flags.status != 0 || (flags.lodMask & 1) != 1)
		{
			continue;
		}
		const auto& positions = subMesh->GetCollisionPositions();
		const auto& uvs = subMesh->GetCollisionUVs();
		const auto& indices = subMesh->GetCollisionIndices();
		const auto& primitives = subMesh->GetPrimitives();
		const auto& ranges = subMesh->GetCollisionRanges();
		for (size_t p = 0; p < primitives.size() && p < ranges.size(); ++p)
		{
			const auto* mask = maskOf(primitives[p].skinID);
			const auto end = std::min<size_t>(indices.size(), size_t {ranges[p].first} + ranges[p].second);
			for (size_t i = ranges[p].first; i + 2 < end; i += 3)
			{
				std::array<ecs::hand_pixel_pick::ClipVertex, 3> triangle {};
				bool valid = true;
				for (size_t k = 0; k < 3; ++k)
				{
					const auto index = indices[i + k];
					valid = valid && index < positions.size() && index < uvs.size();
					if (valid)
					{
						triangle[k] = {.clip = toClip * glm::vec4(positions[index], 1.0f), .uv = uvs[index]};
					}
				}
				if (!valid)
				{
					continue; // (port guard)
				}
				const auto depth =
				    ecs::hand_pixel_pick::TriangleHit(triangle, primitives[p].twoSided, mask, pick.screen, pick.pixel);
				if (depth.has_value())
				{
					return depth;
				}
			}
		}
	}
	return std::nullopt;
}

/// An object's draw collision under the mouse pixel (raffclar's screen_pick, docs/wiki/hand/picking.md#object-under-the-
/// cursor): the sub-meshes the pick tests for an object of `objectStatus` and their primitives in their order (the
/// shared selection, L3DMesh::PickTests and PickRanges), the collision corners projected by the camera's matrix times
/// `model`, tested on the screen (ecs::hand_pick::FirstHitAmong). A skinned sub-mesh is posed by `pose`, the bones it
/// is drawn with this frame (empty: its rest pose; ecs::hand_pick::PosedCorners). Returns the view depth of the first
/// primitive that covers the pixel
std::optional<float> MeshUnderPixel(const graphics::L3DMesh& mesh, const glm::mat4& model, screen_pick::View view,
                                    uint32_t objectStatus, std::span<const glm::mat4> pose = {})
{
	view.worldToClip = view.worldToClip * model;
	screen_pick::PickScratch scratch;
	std::vector<screen_pick::ClipCorner> corners;
	std::vector<screen_pick::Primitive> primitives;
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		if (!graphics::L3DMesh::PickTests(*subMesh, objectStatus))
		{
			continue;
		}
		const auto flags = subMesh->GetFlags();
		const std::span<const uint16_t> indices = subMesh->GetCollisionIndices();
		// a rigid sub-mesh of a boned mesh is drawn with the object's matrix alone, as the renderer draws it
		const bool skinned = flags.hasBones && mesh.IsBoned();
		corners = ecs::hand_pick::PosedCorners(view, subMesh->GetCollisionPositions(), subMesh->GetSkinBones(),
		                                       subMesh->GetSkinLocalPositions(), skinned ? pose : std::span<const glm::mat4>());
		primitives.clear();
		for (const auto& range : graphics::L3DMesh::PickRanges(*subMesh))
		{
			if (size_t {range.first} + range.count > indices.size())
			{
				continue; // (port guard)
			}
			primitives.push_back({.corners = corners,
			                      .indices = indices.subspan(range.first, range.count),
			                      .twoSided = range.twoSided,
			                      .skinned = flags.hasBones != 0});
		}
		if (const auto depth = ecs::hand_pick::FirstHitAmong(view, primitives, scratch); depth.has_value())
		{
			return depth;
		}
	}
	return std::nullopt;
}

/// The hand's own test of an object's mesh drawn at `model`, along the cursor's ray (ecs::hand_mesh_ray): where the
/// hand goes over the object
std::optional<ecs::hand_mesh_ray::Hit> HandMeshHit(const graphics::L3DMesh& mesh, const glm::mat4& model,
                                                   const glm::vec3& origin, const glm::vec3& direction)
{
	std::vector<ecs::hand_mesh_ray::SubMesh> subMeshes;
	subMeshes.reserve(mesh.GetSubMeshes().size());
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		auto& view = subMeshes.emplace_back();
		view.flags = subMesh->GetFlags();
		view.positions = subMesh->GetCollisionPositions();
		view.indices = subMesh->GetCollisionIndices();
	}
	return ecs::hand_mesh_ray::Nearest(subMeshes, model, origin, direction);
}
} // namespace

void HandSystem::EnterTotemViewDistance() noexcept
{
	// the totem state's entry takes the hand's view distance, and so its scale, from the totem it holds: its distance
	// from the eye less its 2D radius
	if (!_lockedSelectAction || !ecs::IsAvailable(*_lockedSelectAction) || !Locator::camera::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	const auto totem = registry.Get<const Transform>(*_lockedSelectAction).position;
	const float distance =
	    TotemViewDistance(Locator::camera::value().GetDrawnOrigin(), totem, ecs::object::Get2DRadius(*_lockedSelectAction));
	_handScale = hand_land_point::ScaleForViewDistance(distance, _handReach);
	_viewDistance = hand_land_point::ClampedViewDistance(distance, _handReach);
}

glm::vec3 hand_detail::CreaturePalmEntry(const glm::vec3& eye, const glm::vec3& body)
{
	const auto way = eye - body;
	if (way.x == 0.0f && way.y == 0.0f && way.z == 0.0f)
	{
		return way;
	}
	const float inverse = 1.0f / std::sqrt(((way.x * way.x) + (way.y * way.y)) + (way.z * way.z));
	return {inverse * way.x, way.y * inverse, way.z * inverse};
}

std::optional<hand_detail::PalmTarget> hand_detail::CreaturePalmTarget(bool onBody, bool mouseMovedX, const glm::vec3& eye,
                                                                       const glm::vec3& body, const glm::vec3& outward)
{
	constexpr float k_TowardsEye = 0.4f;
	constexpr float k_ToBodySeconds = 0.9f;
	constexpr float k_UprightSeconds = 2.5f;
	if (!onBody)
	{
		return PalmTarget {.target = glm::vec3(0.0f, 1.0f, 0.0f), .seconds = k_UprightSeconds};
	}
	if (!mouseMovedX)
	{
		return std::nullopt;
	}
	auto out = outward;
	if (out.x != 0.0f || out.y != 0.0f || out.z != 0.0f)
	{
		const float inverse = 1.0f / std::sqrt(((out.x * out.x) + (out.y * out.y)) + (out.z * out.z));
		out = {inverse * out.x, inverse * out.y, inverse * out.z};
	}
	auto way = eye - body;
	if (way.x != 0.0f || way.y != 0.0f || way.z != 0.0f)
	{
		const float scale = k_TowardsEye / std::sqrt(((way.x * way.x) + (way.z * way.z)) + (way.y * way.y));
		way = {scale * way.x, way.y * scale, way.z * scale};
	}
	return PalmTarget {.target = glm::vec3(way.x + out.x, out.y + way.y, out.z + way.z), .seconds = k_ToBodySeconds};
}

float hand_detail::CreatureEntryDistance(const glm::vec3& eye, const glm::vec3& creature, float drawnSize)
{
	const float dx = eye.x - creature.x;
	const float dy = eye.y - creature.y;
	const float dz = eye.z - creature.z;
	return std::sqrt((dz * dz + dy * dy) + dx * dx) - drawnSize * 0.825f;
}

float hand_detail::GroinClampedDistance(float distance, const glm::vec3& eye, std::optional<glm::vec3> groin, float height)
{
	if (!groin.has_value())
	{
		return distance;
	}
	const float dx = eye.x - groin->x;
	const float dy = eye.y - groin->y;
	const float dz = eye.z - groin->z;
	const float limit = std::sqrt((dz * dz + dy * dy) + dx * dx) - height * 0.25f;
	return distance > limit ? limit : distance;
}

hand_detail::CreatureDistanceStep hand_detail::StepCreatureDistance(Zoomer zoomer, const glm::vec3& eye,
                                                                    std::optional<glm::vec3> groin,
                                                                    std::optional<glm::vec3> touch, float height, float seconds)
{
	// no further than the body's bottom, less a quarter of its height
	if (const float limited = GroinClampedDistance(zoomer.value, eye, groin, height); zoomer.value > limited)
	{
		zoomer.SetPosition(limited);
	}
	// on the body: no further than the touch less 0.085 of the height, and on to it less 0.055 of the height
	if (touch.has_value())
	{
		const float dx = touch->x - eye.x;
		const float dy = touch->y - eye.y;
		const float dz = touch->z - eye.z;
		const float destination = std::sqrt((dx * dx + dz * dz) + dy * dy) - height * 0.055f;
		const float limit = destination - height * 0.03f;
		if (zoomer.value > limit)
		{
			zoomer.SetPosition(limit);
		}
		zoomer.SetDestinationWithSpeedAndTime(destination, 0.0f, 0.3f);
	}
	const float viewDistance = zoomer.value;
	zoomer.UpdateInlineByTime(seconds);
	return {.zoomer = zoomer, .viewDistance = viewDistance};
}

float hand_detail::CitadelRoomDistance(const glm::vec3& eye, const glm::vec3& roomPoint)
{
	const float dx = roomPoint.x - eye.x;
	const float dy = roomPoint.y - eye.y;
	const float dz = roomPoint.z - eye.z;
	const float distance = std::sqrt((dz * dz + dy * dy) + dx * dx) - 5.0f;
	return distance < 1.0f ? 1.0f : distance;
}

hand_detail::CitadelDistanceStep hand_detail::StepCitadelDistance(Zoomer zoomer, const glm::vec3& eye, const glm::vec3& along,
                                                                  float seconds)
{
	const float dx = eye.x - along.x;
	const float dy = eye.y - along.y;
	const float dz = eye.z - along.z;
	float target = std::sqrt((dz * dz + dy * dy) + dx * dx);
	if (target < 4.0f)
	{
		target = 4.0f;
	}
	else if (target > 300.0f)
	{
		target = 300.0f;
	}
	zoomer.SetDestinationWithSpeedAndTime(target, 0.0f, zoomer.destination > target ? 0.2f : 0.4f);
	zoomer.UpdateInlineStartSpeedFirst(seconds);
	return {.zoomer = zoomer, .distance = zoomer.value};
}

void HandSystem::StepCitadelDistance(float seconds) noexcept
{
	_citadelPlace.reset();
	if (!Locator::camera::has_value())
	{
		return;
	}
	// where the cursor met the room this frame: the room's mesh picked, or its floor, or in the creature's room the
	// creature's body (TempleInteriorInterface::GetRoomCursorPoint). The game steps the temple's hand as it draws it,
	// after the room it stands in, so the hand goes by the point the room has just set.
	if (Locator::temple::has_value())
	{
		_citadelRoomPoint = Locator::temple::value().GetRoomCursorPoint();
	}
	const auto eye = Locator::camera::value().GetDrawnOrigin();
	const auto along =
	    hand_land_point::AlongMouseRay(_mouseRayOrigin, _cursorNearPoint, CitadelRoomDistance(eye, _citadelRoomPoint));
	const auto step = hand_detail::StepCitadelDistance(_citadelDistance, eye, along, seconds);
	_citadelDistance = step.zoomer;
	_handScale = hand_land_point::ScaleForViewDistance(step.distance, _handReach);
	_viewDistance = hand_land_point::ClampedViewDistance(step.distance, _handReach);
	// the hand along the mouse ray at the zoomer's own distance, not the view distance's clamp
	_citadelPlace = hand_land_point::AlongMouseRay(_mouseRayOrigin, _cursorNearPoint, step.distance);
	// (debug) once a second at 60 frames: how far the hand stands from the camera and from where the mouse ray starts
	if (++_citadelLogFrames >= 60)
	{
		_citadelLogFrames = 0;
		if (auto logger = spdlog::get("game"); logger != nullptr)
		{
			SPDLOG_LOGGER_DEBUG(logger,
			                    "Hand: in the temple {:.3f} from the camera, {:.3f} from the mouse ray's start, scale {:.3f}",
			                    glm::distance(*_citadelPlace, eye), glm::distance(*_citadelPlace, _mouseRayOrigin), _handScale);
		}
	}
}

void HandSystem::EnterCreatureDistance() noexcept
{
	// the creature state's entry: its distance zoomer at rest at the eye's distance to the creature, less 0.825 times
	// the size it is drawn at
	if (!Locator::creatureHandSystem::has_value() || !Locator::camera::has_value())
	{
		return;
	}
	const auto creature = Locator::creatureHandSystem::value().GetCreature();
	if (!creature || !ecs::IsAvailable(*creature))
	{
		return;
	}
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	_creatureDistance.SetPosition(CreatureEntryDistance(Locator::camera::value().GetDrawnOrigin(),
	                                                    registry.Get<const Transform>(*creature).position,
	                                                    ecs::creature_pose::DrawnSize(registry, *creature)));
}

void HandSystem::EnterCreaturePalm() noexcept
{
	// the creature state's entry: the palm at rest, the way from the body to the eye, eased there in 1 s
	if (!Locator::creatureHandSystem::has_value() || !Locator::camera::has_value())
	{
		return;
	}
	const auto creature = Locator::creatureHandSystem::value().GetCreature();
	if (!creature || !ecs::IsAvailable(*creature))
	{
		return;
	}
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	const auto palm = hand_detail::CreaturePalmEntry(Locator::camera::value().GetDrawnOrigin(),
	                                                 registry.Get<const Transform>(*creature).position);
	_palm.SetPosition(palm);
	_palm.SetDestinationWithTime(palm, 1.0f);
}

void HandSystem::StepCreaturePalm(float seconds) noexcept
{
	if (!_creaturePose || !Locator::camera::has_value() || !Locator::creatureHandSystem::has_value())
	{
		return;
	}
	const auto creature = Locator::creatureHandSystem::value().GetCreature();
	if (!creature || !ecs::IsAvailable(*creature))
	{
		return;
	}
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	if (const auto target = hand_detail::CreaturePalmTarget(
	        _creaturePose->onBody, _mouseMovedX, Locator::camera::value().GetDrawnOrigin(),
	        registry.Get<const Transform>(*creature).position, _creaturePose->outward.value_or(glm::vec3(0.0f)));
	    target.has_value())
	{
		_palm.SetDestinationWithTime(target->target, target->seconds);
	}
	_palm.Update(seconds);
}

void HandSystem::StepCreatureDistance(float seconds) noexcept
{
	if (!_creaturePose || !Locator::camera::has_value())
	{
		return;
	}
	const auto step = hand_detail::StepCreatureDistance(
	    _creatureDistance, Locator::camera::value().GetDrawnOrigin(), _creaturePose->groin,
	    _creaturePose->onBody ? std::optional(_creaturePose->position) : std::nullopt, _creaturePose->height, seconds);
	_creatureDistance = step.zoomer;
	// the hand's view distance and scale, drawn larger by the square root of the creature's size
	_handScale = hand_land_point::ScaleForViewDistance(step.viewDistance, _handReach) * _creaturePose->scale;
	_viewDistance = hand_land_point::ClampedViewDistance(step.viewDistance, _handReach);
}

hand_detail::HandDistance hand_detail::RestartHandDistance(HandDistance distance, float viewDistance)
{
	distance.zoomer.SetPosition(viewDistance);
	return distance;
}

hand_detail::HandDistance hand_detail::AdvanceHandDistance(HandDistance distance, float target, float seconds, bool skipped,
                                                           bool slowAway)
{
	if (skipped)
	{
		return distance;
	}
	auto& zoomer = distance.zoomer;
	if (!distance.started)
	{
		zoomer.SetPosition(0.0f);
		distance.started = true;
	}
	// moving away slowly unless it already comes closer at a speed of 1 or more (the speed as it was before this frame)
	const bool slow = slowAway && !(zoomer.speed <= k_HandDistanceSlowAwaySpeedLimit);
	const float awaySeconds = slow ? k_HandDistanceSlowAwaySeconds : k_HandDistanceAwaySeconds;
	zoomer.SetDestinationWithSpeedAndTime(target, 0.0f, target < zoomer.value ? k_HandDistanceCloserSeconds : awaySeconds);
	// stepped in place: the speed's terms summed in the other order, the value's as a zoomer's own step sums them
	zoomer.UpdateInlineSpeed(seconds);
	if (zoomer.value < 1.0f)
	{
		zoomer.SetPosition(1.0f);
	}
	return distance;
}

glm::vec3 ecs::hand_mesh_model::GroundedPosition(const Registry& registry, entt::entity entity, const Transform& /*transform*/,
                                                 const land_morph::Ground& ground)
{
	// Height-map objects are picked glued to the landscape (plus a pile's sink offset), not at their stored y.
	// (approximate) The melting (land_morph, vs_object_hm_instanced) draws their origin at the stored y; this is the
	// older y = H(origin) + sink, the same wherever the stored y is that.
	// where its model is placed (ECS/ObjectPlacement.h): the Transform's position, but for a placement left behind
	glm::vec3 position = glm::vec3(object_placement::Cells(registry, entity)[3]);
	if (registry.AllOf<MorphWithTerrain>(entity))
	{
		const auto* sink = registry.TryGet<const PileSink>(entity);
		position.y =
		    land_morph::OnGround(ground, glm::vec2(position.x, position.z), sink != nullptr ? sink->offset.value : 0.0f);
	}
	return position;
}

ecs::hand_mesh_model::Drawn ecs::hand_mesh_model::ObjectModel(const Registry& registry, entt::entity entity,
                                                              const Transform& transform, glm::vec3 position)
{
	// The triangle test uses the matrix the object is drawn with; a one-shot orb's is turned to the camera every frame,
	// so its pick volume is the drawn dome: world = position + facingOffset + facing * local
	if (const auto* orb = registry.TryGet<const OneOffSpellSeed>(entity); orb != nullptr)
	{
		const glm::vec3 drawnAt = position + orb->facingOffset;
		const auto model =
		    glm::translate(glm::mat4(1.0f), drawnAt) * glm::mat4(orb->facing) * glm::scale(glm::mat4(1.0f), transform.scale);
		return {.rotation = orb->facing, .at = drawnAt, .model = model};
	}
	// any other object: its model's own placement (ECS/ObjectPlacement.h), at the pick's origin (a height-map object's
	// glued to the land)
	auto model = object_placement::Cells(registry, entity);
	model[3] = glm::vec4(position, 1.0f);
	return {.rotation = transform.rotation, .at = position, .model = model};
}

glm::vec3 ecs::hand_mesh_model::EntrancePosition(const Transform& transform, const land_morph::Ground& ground)
{
	glm::vec3 position = transform.position;
	position.y = land_morph::OnGround(ground, glm::vec2(position.x, position.z), 0.0f);
	return position;
}

glm::mat4 ecs::hand_mesh_model::EntranceModel(const Transform& transform, glm::vec3 position)
{
	return glm::translate(glm::mat4(1.0f), position) * glm::mat4(transform.rotation) *
	       glm::scale(glm::mat4(1.0f), transform.scale);
}

std::optional<ecs::hand_mesh_ray::Hit> ecs::hand_mesh_model::Feel(entt::entity entity, glm::vec3 origin, glm::vec3 direction)
{
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	const auto* transform = registry.Valid(entity) ? registry.TryGet<const Transform>(entity) : nullptr;
	if (transform == nullptr)
	{
		return std::nullopt;
	}
	auto& meshes = Locator::resources::value().GetMeshes();
	const auto ground = land_morph::Altitude(Locator::terrainSystem::value());
	if (const auto* mesh = registry.TryGet<const Mesh>(entity); mesh != nullptr)
	{
		// a mod's mesh it is drawn with, with mods only
		const auto* draw = registry.TryGet<const DrawMesh>(entity);
		const auto drawn = draw != nullptr ? std::optional(draw->id) : std::nullopt;
		const bool mods =
		    drawn.has_value() && Locator::modScripts::has_value() && Locator::modScripts::value().OwnsMesh(*drawn);
		const auto felt = FeltMesh(mesh->id, drawn, mods);
		if (felt != mesh->id && !meshes.Contains(felt))
		{
			return std::nullopt;
		}
		const auto l3d = meshes.Handle(felt);
		if (!l3d)
		{
			return std::nullopt;
		}
		const auto position = GroundedPosition(registry, entity, *transform, ground);
		return HandMeshHit(*l3d, ObjectModel(registry, entity, *transform, position).model, origin, direction);
	}
	if (registry.AllOf<CitadelEntrance>(entity))
	{
		const auto entranceMesh = meshes.Handle(k_EntranceMesh.value());
		if (!entranceMesh)
		{
			return std::nullopt;
		}
		return HandMeshHit(*entranceMesh, EntranceModel(*transform, EntrancePosition(*transform, ground)), origin, direction);
	}
	return std::nullopt;
}

glm::vec3 HandSystem::ModelPosition(size_t vertex, const std::vector<glm::mat4>& bones) const noexcept
{
	return glm::vec3(bones[_vertexBones[vertex]] * glm::vec4(_vertices[vertex], 1.0f));
}

void HandSystem::LoadGeometry() noexcept
{
	auto logger = spdlog::get("game");
	auto& fileSystem = Locator::filesystem::value();
	const auto& mesh = Locator::resources::value().GetMeshes().Handle(Hand::k_MeshId);
	l3d::L3DFile file;
	const auto path = fileSystem.GetPath<filesystem::Path::CreatureMesh>() / "Hand_Boned_Base2.l3d";
	const auto open = [&]() {
		try
		{
			// the found path, as the hand's morph loads it: the same blob, read once
			return file.Open(resources::LoadBlob(Locator::resources::value().GetBlobs(), fileSystem.FindPath(path))) ==
			       l3d::L3DResult::Success;
		}
		catch (const std::exception&)
		{
			return false;
		}
	};
	if (!open() || file.GetSubmeshHeaders().empty())
	{
		SPDLOG_LOGGER_WARN(logger, "Hand: cannot read {} for placement", path.string());
		return;
	}
	_vertices.clear();
	_vertexBones.clear();
	const auto& vertices = file.GetVertexSpan(0);
	size_t offset = 0;
	for (const auto& group : file.GetVertexGroupSpan(0))
	{
		for (uint32_t i = 0; i < group.vertexCount && offset < vertices.size(); ++i, ++offset)
		{
			_vertices.emplace_back(vertices[offset].position.x, vertices[offset].position.y, vertices[offset].position.z);
			_vertexBones.push_back(group.boneIndex);
		}
	}

	const auto& bind = mesh->GetBoneMatrices();
	const auto& parents = mesh->GetBoneParents();
	const auto root = static_cast<size_t>(
	    std::distance(parents.begin(), std::find(parents.begin(), parents.end(), std::numeric_limits<uint32_t>::max())));
	const auto centroid = [&](const auto& boneSet, const std::vector<glm::mat4>& bones) {
		glm::vec3 c(0.0f);
		int n = 0;
		for (size_t v = 0; v < _vertices.size(); ++v)
		{
			if (std::find(boneSet.begin(), boneSet.end(), _vertexBones[v]) != boneSet.end())
			{
				c += ModelPosition(v, bones);
				++n;
			}
		}
		return n > 0 ? c / static_cast<float>(n) : c;
	};

	const auto palm = centroid(k_PalmBones, bind);
	_palmCenter = palm;
	SPDLOG_LOGGER_INFO(logger, "Hand: {} vertices", _vertices.size());
	// Debug: OPENBLACK_HAND_GRIP_PROBE=1 logs where the fist of the hold poses is relative to the model origin.
	static const debug_env::Variable k_HandGripProbe("OPENBLACK_HAND_GRIP_PROBE");
	if (k_HandGripProbe.Get() != nullptr)
	{
		for (const auto& clip : _animator->ListClips())
		{
			if (clip.name != "Chold_side" && clip.name != "Chold_above" && clip.name != "Cwiggle")
			{
				continue;
			}
			const auto n = std::max<uint32_t>(1, clip.frameCount);
			for (const float f :
			     {0.0f, 0.25f * static_cast<float>(n - 1), 0.5f * static_cast<float>(n - 1), static_cast<float>(n - 1)})
			{
				const float t = n > 1 ? f * static_cast<float>(clip.durationMs) / static_cast<float>(n - 1) : 0.0f;
				const auto free = _animator->Evaluate(clip.name, static_cast<int32_t>(t));
				auto locked = free;
				if (locked.size() == bind.size())
				{
					const auto correction = bind[root] * glm::affineInverse(locked[root]);
					for (auto& m : locked)
					{
						m = correction * m;
					}
				}
				const std::array<std::pair<const char*, const std::vector<glm::mat4>*>, 2> variants {
				    std::pair {"free", &free}, std::pair {"locked", &locked}};
				for (const auto& [label, bones] : variants)
				{
					const auto p = centroid(k_PalmBones, *bones);
					const auto tips = centroid(k_TipBones, *bones);
					const auto rootT = glm::vec3((*bones)[root][3]);
					SPDLOG_LOGGER_INFO(logger, "Grip probe {} f={:.1f}/{} {}: palm {} tips {} root {}", clip.name, f, n, label,
					                   fmt::format("({:.0f},{:.0f},{:.0f})", p.x, p.y, p.z),
					                   fmt::format("({:.0f},{:.0f},{:.0f})", tips.x, tips.y, tips.z),
					                   fmt::format("({:.0f},{:.0f},{:.0f})", rootT.x, rootT.y, rootT.z));
				}
			}
		}
	}
}

void HandSystem::Place(std::optional<glm::vec3> groundPoint, [[maybe_unused]] glm::vec3 cameraForward, bool gripping,
                       std::chrono::microseconds dt) noexcept
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& transform = registry.Get<Transform>(_hands[static_cast<size_t>(Side::Left)]);
	if (!_animator || _vertices.empty())
	{
		return;
	}
	_lastDt = static_cast<float>(dt.count()) / 1e6f;
	if (_preparationStopped)
	{
		return; // the draw preparation stopped (hidden, a box, the interface inactive): no pose this frame
	}
	// the camera's edge turn is taken by the first state update after it, whatever state that is
	const bool turnAtRingCursor = std::exchange(_turnAtRingCursor, false);
	if (_tugPull && !_tugPull->plane)
	{
		// a pull whose state starts next frame: the press's frame is still the normal state's, which puts the hand at
		// the point it found under the pointer. The pull's plane is set from there, wherever this frame draws the hand
		_tugPull->startHand = hand_grab::TugStartHand(groundPoint, transform.position);
	}
	// the land behind the hand, from this frame's bones (the animator ran in Update)
	UpdatePointBehindHand();
	if (_renderHandState == 7 && _creaturePose)
	{
		// the CREATURE state places the hand along the mouse ray at the view distance its own distance zoomer gave
		groundPoint = hand_land_point::AlongMouseRay(_mouseRayOrigin, _cursorNearPoint, _viewDistance);
	}
	if (_renderHandState == 0xA && _citadelPlace)
	{
		// the temple state places the hand along the mouse ray at its own distance zoomer's
		groundPoint = *_citadelPlace;
	}
	// The hand's scale from its distance to the camera (normal state: the required position; camera state: where the
	// hand was last placed, the grip point once it grips, its distance summed as the camera state sums it), clamped to
	// [2, the hand's reach], and the model scale (hand_detail::HandModelScale), mirrored for a right-handed hand.
	// The tug, totem, creature and play-anim states keep the scale the hand had (the totem's is taken as it is entered,
	// the creature's by its own distance zoomer in Update)
	const bool cameraState = _renderHandState == hand_state::k_Camera;
	if (Locator::camera::has_value() && (cameraState || groundPoint))
	{
		if (cameraState || StateTakesViewDistance(_renderHandState))
		{
			const auto eye = Locator::camera::value().GetDrawnOrigin();
			const float distance =
			    cameraState
			        ? hand_land_point::DistanceXzy(_smoothedPosition.value_or(hand_land_point::k_HandStartPosition), eye)
			        : glm::distance(eye, *groundPoint);
			_handScale = hand_land_point::ScaleForViewDistance(distance, _handReach);
			_viewDistance = hand_land_point::ClampedViewDistance(distance, _handReach);
		}
		const bool rightHanded = Locator::config::has_value() && Locator::config::value().rightHandedHand;
		transform.scale = hand_detail::HandModelScale(_handScale, rightHanded);
	}

	// Starting a land grip, whatever the hand holds: the land grip's point, where the press gripped the land (while
	// gripping ResolveCursorPoint gives the land itself), and one branch at the press's action point (the map's corner
	// when it was cleared), chosen by the water bit of its cell (InBounds && IsLand; off the map or without a block
	// counts as water): land -> dust (the grip packet's landscape grip effect) and G_HandGrabLand; water -> the ring,
	// G_HandInWater and the fish scare. The hand itself stays at its own grip point.
	// No dust nor sound while the help system has its widescreen on for a script (videos and playback do not count):
	// openblack's only widescreen is SET_WIDESCREEN. No splash while the game is paused, nor while the hand's 3D object
	// draws a held object (a held thing with a model; a spell seed only when it is drawn in the hand, which gives it its
	// model)
	const auto startGrip = [this, &groundPoint, &registry]() {
		// the grip starts at the press, once, even with nothing under the cursor (over the sky): then at the cleared
		// action point, the map's corner
		_gripPoint = groundPoint ? *groundPoint : _interactionPoint.value_or(glm::vec3(0.0f));
		const auto gripAction = _interactionPoint.value_or(glm::vec3(0.0f));
		const bool wideScreen =
		    Locator::cinematicDirectorSystem::has_value() && Locator::cinematicDirectorSystem::value().IsWideScreenOn();
		const bool paused = Locator::time::has_value() && game_clock::IsPaused();
		const auto drawnHeld = RenderHeld();
		const bool drawsHeld = drawnHeld && registry.Valid(*drawnHeld) && registry.AllOf<Mesh>(*drawnHeld);
		switch (hand_grab::GripStartEffectAt(IsLand(gripAction), wideScreen, paused, drawsHeld))
		{
		case hand_grab::GripStartEffect::Dust:
			// the grip packet makes spot visual 2 GRIP_LANDSCAPE (the land grip effect, 100 turns, Z-sorted),
			// stepped once a turn and drawn with the turn fraction; the packet is applied at the next turn's start
			// (HandTurn.cpp)
			game_packets::Push({game_packets::Type::SpotVisual, entt::null, gripAction, 2});
			GripLandSound(gripAction);
			break;
		case hand_grab::GripStartEffect::Splash:
			SplashHand(gripAction);
			break;
		case hand_grab::GripStartEffect::None:
			break;
		}
	};
	// The empty hand's land grip starts at the press whatever the hand's state: the interface's grip, which the camera
	// may let go of while the hand stays in the normal state
	if (gripping && !_held && !_gripPoint)
	{
		startGrip();
	}
	if (cameraState)
	{
		// the camera state (the player's camera holds the land gripped): the hand on the cursor's line until it grips
		// the land, then at the land it gripped
		_inNormalState = false;
		auto& cameraHand = EnterCameraHand();
		static const debug_env::Variable k_HandTrace("OPENBLACK_HAND_TRACE");
		if (k_HandTrace.Get() != nullptr && groundPoint)
		{
			auto& frame = HandPlacementDebugHooksData().gripTraceFrame;
			if (++frame % 30 == 0)
			{
				if (auto logger = spdlog::get("game"); logger != nullptr)
				{
					SPDLOG_LOGGER_INFO(logger,
					                   "Grip trace: grab ({:.1f},{:.1f},{:.1f}) under cursor ({:.1f},{:.1f},{:.1f}) gap={:.2f}",
					                   _gripPoint->x, _gripPoint->y, _gripPoint->z, groundPoint->x, groundPoint->y,
					                   groundPoint->z, glm::distance(*_gripPoint, *groundPoint));
				}
			}
		}
		if (_cursorLandPoint)
		{
			_heldGroundPoint = *_cursorLandPoint; // the camera state's update finds the cursor's ground point too
		}
		// The camera's clear view, following the object it looks at, puts the hand on that object's place on the land
		// before the hand's frame: the gripping hand stays there, and the hand on the cursor's line eases its distance
		// from there
		const auto clearViewPlace =
		    Locator::camera::has_value() ? Locator::camera::value().GetModel().GetHandCues().clearViewHandPlace : std::nullopt;
		auto place = hand_navigation_pose::CameraStatePlace(_smoothedPosition.value_or(hand_land_point::k_HandStartPosition),
		                                                    clearViewPlace);
		if (cameraHand.holdsGrip && clearViewPlace.has_value())
		{
			cameraHand.gripPlace = place;
		}
		// Until it grips the land, the hand stays on the cursor's line: its distance from the view eases over 0.4 s
		// towards how far the hand was, never past the land under the cursor, and its scale is taken again from there
		if (!cameraHand.holdsGrip && Locator::camera::has_value())
		{
			const auto eye = Locator::camera::value().GetDrawnOrigin();
			const float wanted = hand_land_point::DistanceXzy(place, eye);
			const float distance =
			    hand_land_point::CameraStateDistance(cameraHand.distance, wanted, _lastDt, _cursorLandViewDistance);
			// OPENBLACK_HAND_TRACE: the ease of the camera state's distance as it runs (a land grip or an edge drag)
			if (k_HandTrace.Get() != nullptr && distance != wanted)
			{
				if (auto logger = spdlog::get("game"); logger != nullptr)
				{
					SPDLOG_LOGGER_INFO(logger,
					                   "Camera hand ease: distance {:.3f} towards {:.3f} (the land at {:.3f}), step {:.4f} s",
					                   distance, wanted, _cursorLandViewDistance, _lastDt);
				}
			}
			_handScale = hand_land_point::ScaleForViewDistance(distance, _handReach);
			_viewDistance = hand_land_point::ClampedViewDistance(distance, _handReach);
			const bool rightHanded = Locator::config::has_value() && Locator::config::value().rightHandedHand;
			transform.scale = hand_detail::HandModelScale(_handScale, rightHanded);
			place = hand_land_point::AlongMouseRay(_mouseRayOrigin, _cursorNearPoint, distance);
		}
		// Changing to the grip, the hand holds on to the land: at the land under the cursor, or where it is with an
		// object, a screen object or the leash in the interface under it (the state's update decided which, as it
		// started the blends); changing from it, it follows the cursor's line again
		using hand_navigation_pose::Pose;
		if (cameraHand.pose != cameraHand.placedPose)
		{
			if (cameraHand.pose == Pose::Grip)
			{
				cameraHand.holdsGrip = true;
				cameraHand.gripPlace = cameraHand.gripToLand ? _cursorLandPoint.value_or(place) : place;
			}
			else if (cameraHand.placedPose == Pose::Grip)
			{
				cameraHand.holdsGrip = false;
			}
			cameraHand.placedPose = cameraHand.pose;
		}
		if (cameraHand.holdsGrip)
		{
			place = cameraHand.gripPlace;
		}
		// The hand matrix with the last Normal up (frozen), or showing that it turns the camera the up towards the
		// camera's focus; made a unit vector again every frame, and the heading from the camera -> mouse ray every
		// frame. Showing that it turns the camera, the hand is drawn higher by a third of its height; where it is stays
		// where it was
		auto up = _normalUp;
		float lift = 0.0f;
		if (cameraHand.pose == Pose::Rotate && Locator::camera::has_value())
		{
			up = hand_navigation_pose::UpTowardsFocus(place, Locator::camera::value().GetDrawnFocus());
			lift = hand_navigation_pose::RotateLift(_handScale);
		}
		transform.rotation = HandMatrixRotation(hand_orientation::NormaliseUp(up));
		transform.position = glm::vec3(place.x, place.y + lift, place.z);
		_smoothedPosition = place;
		// the grip is an action in progress: the action point is the land under the cursor, kept over the sky
		UpdateActionPoint(true);
		// the camera state's pose, finished in the world under the hand's matrix at its lifted place, and blended
		BlendHandWorld(affine::Model(transform.position, transform.rotation, transform.scale), cameraHand.poseIntoKept);
		cameraHand.poseIntoKept = false;
		registry.SetDirty();
		return;
	}
	if (!gripping)
	{
		_gripPoint.reset();
	}
	else if (!_gripPoint && ActionStateNumber() == 0 && !_tug && !_pickSource)
	{
		// The hand holding something grips the land too, from the normal action state (not while it takes from a pile,
		// pulls a tree, throws or applies a miracle): the land grip, the interface's Grip Landscape hand state, while the
		// hand itself stays the holding hand, drawn holding what it holds
		startGrip();
	}
	// the TOTEM state (hand state 5): the hand stays at the totem it holds, wherever the pointer goes
	std::optional<VillageTotemSystemInterface::HandHold> totemHold;
	if (_renderHandState == 5 && _lockedSelectAction && ecs::puzzle_totem_hand::IsPuzzleTotem(*_lockedSelectAction))
	{
		// a puzzle totem's hold, as a village totem's
		totemHold = ecs::puzzle_totem_hand::GetHandHold(*_lockedSelectAction);
	}
	else if (_renderHandState == 5 && _lockedSelectAction && Locator::villageTotemSystem::has_value())
	{
		totemHold = Locator::villageTotemSystem::value().GetHandHold(*_lockedSelectAction);
	}
	if (!groundPoint && !totemHold)
	{
		return;
	}

	const float seconds = static_cast<float>(dt.count()) / 1e6f;
	// the normal state: the model origin is the required position itself, and the matrix is the hand matrix with the
	// smoothed up; no lift over the land
	// the hand's state follows its own held object, from the press
	const auto renderHeld = RenderHeld();
	// the thing the tug state draws the hand at: a tree's tug, or a thing taken at the press while its tug hold lasts
	const auto tugged = Tugged();
	const bool holdingOrTugging = renderHeld.has_value() || tugged.has_value();
	const bool normalState = hand_place::IsNormalState(holdingOrTugging, _holdType, totemHold.has_value());
	if (normalState && !_inNormalState)
	{
		// entering the normal state: the up Zoomers at (0, 1, 0), and no fight's held point
		_up.SetPosition(glm::vec3(0.0f, 1.0f, 0.0f));
		_upMouseX = -1e30f;
		if (Locator::creatureFightSystem::has_value())
		{
			Locator::creatureFightSystem::value().ReleaseHandPin();
		}
	}
	_inNormalState = normalState;
	// the cursor's ground point: the hand's land point the update of the normal, camera, holding and grain states finds
	if ((_renderHandState == 1 || _renderHandState == 4 || _renderHandState == 8) && _cursorLandPoint)
	{
		_heldGroundPoint = *_cursorLandPoint;
	}
	// the TOTEM state: at the totem's place, as high as it holds the icon, tipped over it (more the nearer the land)
	// and turned half a turn on from its heading. Its up does not ease there.
	// (not ported) the cursor's image pinned where the hand is on the screen: openblack draws no cursor image of its own
	auto rotation = glm::mat3(1.0f);
	auto position = totemHold ? totemHold->position : glm::vec3(0.0f);
	if (totemHold)
	{
		UpdateHeading();
		rotation = ecs::village_totem::HoldRotation(ecs::village_totem::HandTiltAt(totemHold->position.y), _handHeading);
	}
	else if (_renderHandState == 7 && _creaturePose)
	{
		// the CREATURE state: the hand turned by its palm, made a unit vector, along the mouse ray
		rotation = HandMatrixRotation(hand_orientation::NormaliseUp(_palm.GetCurrentValue()));
		position = *groundPoint;
	}
	else if (hand_detail::StandsOnTheWorldsUp(_renderHandState))
	{
		// the temple state: the hand stands on the world's up, its heading still the mouse ray's; the land's up is left
		// as it was for the states on the land
		rotation = HandMatrixRotation(glm::vec3(0.0f, 1.0f, 0.0f));
		position = *groundPoint;
	}
	else
	{
		rotation = HandMatrixRotation(UpdateNormalUp(seconds, cameraState, turnAtRingCursor));
		position = *groundPoint;
	}
	// the play-anim state: the hand pinned at the animation's point with the world up; the mouse does not move it
	if (_renderHandState == 9 && _playAnim)
	{
		rotation = HandMatrixRotation(glm::vec3(0.0f, 1.0f, 0.0f));
		position = _playAnimPoint;
	}
	// (readout) OPENBLACK_HAND_TRACE: the hand's frame as it is placed, once a second: its state, heading, place and axes
	if (debug_env::HandTrace() && ++_frameTraceCount % 60 == 1)
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"),
		                   "Hand frame: state {}, heading {:.4f}, at ({:.2f}, {:.2f}, {:.2f}), axes x ({:.3f}, {:.3f}, {:.3f}) "
		                   "y ({:.3f}, {:.3f}, {:.3f}) z ({:.3f}, {:.3f}, {:.3f})",
		                   _renderHandState, _handHeading, position.x, position.y, position.z, rotation[0].x, rotation[0].y,
		                   rotation[0].z, rotation[1].x, rotation[1].y, rotation[1].z, rotation[2].x, rotation[2].y,
		                   rotation[2].z);
	}
	// Hand state 8 (the held object is a spell seed) is the grain state (HandGrain.cpp)
	const bool seedHeld = renderHeld && ecs::IsAvailable(*renderHeld) && registry.AllOf<SpellSeed>(*renderHeld);
	hand_grain::SetHoldingSeed(seedHeld);
	_heldUp.reset();
	std::optional<float> swayTilt;
	std::optional<glm::vec3> tuggedUp;
	if ((renderHeld || tugged) && _holdType != HoldType::None)
	{
		// the holding state: the hand model origin IS the grip point; the hold animation (root bone animated) wraps
		// palm and fingers around it. Hand matrix: model X = side, Y = side x up, Z = -up, with d = back along the
		// camera-to-cursor ray (Heading) and side = d x up'.
		// Height above the ground by hold type: ABOVE 0.2, TREE/SIDE/VILLAGER max(lowering, 1.9), plus 0.1 * height for
		// rooted objects.
		// GetHeight() * GetHoldLoweringMultiplier()
		const float lowering = magic::hand_hold::SeedHang(_holdType, _loweringMultiplier, _heldHeight);
		// MAGIC (a spell seed before it is ready): the hand size (3.2) x the hand's scale
		const float base = magic::hand_hold::HoldLift(_holdType, lowering, _handScale);
		const float height = hand_place::HoldHeight(base, _rooted, _heldHeight);
		// the tug's grip: where the pulling state draws the hand, at the grip of the tree as it leans and stretches; before
		// the state's first frame, the grip of the tree as it stands
		// while a creature reaches for what the hand gave it, the hand is drawn to meet the creature's hand (HandGiving.cpp)
		// the tug hold of a thing taken at the press: the hand on the thing itself, its origin raised along its own up by
		// the lowering, with no lift, spring or hand distance
		// the frame a tree comes free is still the pulling state's: the hand at the grip the pull left
		const auto tugTree = _tug ? _tug : _tugFreed;
		auto grip = tugTree
		                ? _tugHandPoint.value_or(registry.Get<Transform>(*tugTree).position +
		                                         registry.Get<Transform>(*tugTree).rotation * glm::vec3(0.0f, lowering, 0.0f))
		            : tugged ? registry.Get<Transform>(*tugged).position +
		                           glm::normalize(registry.Get<Transform>(*tugged).rotation[1]) * lowering
		                     : GivingTarget(*groundPoint, lowering) + glm::vec3(0.0f, height, 0.0f);
		if (_pickSource && ecs::IsAvailable(*_pickSource))
		{
			// holding while a pile, field or fish farm is locked in its interaction: the hand stays where it is (x, z of
			// its own position), at the ground there + the object's GetHeightForHandAboveInteractObject, then the hold
			// height on top
			const glm::vec2 at(transform.position.x, transform.position.z);
			grip = hand_place::LockedInteractionGrip(at, Locator::terrainSystem::value().GetHeightAt(at),
			                                         ecs::object::GetHeightForHandAboveInteractObject(*_pickSource), height);
		}
		if (!tugged)
		{
			// the required position (HOLDING and GRAIN): the cursor's ground point while a pile is locked, else the
			// hand's required position before the state adds its lifts
			_requiredHandPosition = _pickSource && ecs::IsAvailable(*_pickSource) ? _heldGroundPoint : *groundPoint;
		}
		if (seedHeld)
		{
			// holding a seed: the grain state clamps the position (with ClampHand the required position is the point the
			// raise started from), then adds the raise's height
			if (const auto clamped = hand_grain::ClampedPosition(); clamped)
			{
				grip = *clamped;
			}
			grip.y += hand_grain::Height();
		}
		// the holding state: the held object and the hand share the sway's up' (Grain's roll included), taken below once
		// the spring has placed the hand; the land normal plays no part while holding
		// (docs/wiki/hand/grab-hold-and-throw.md#the-held-objects-matrix-and-sway)
		swayTilt = seedHeld ? hand_grain::Tilt() : 0.0f;
		// the tug state's hand takes the tugged thing's own up: its drawn matrix's (a tree as it leans) or its own
		if (tugged)
		{
			const auto* pose = registry.TryGet<const HandDrawPose>(*tugged);
			const glm::vec3 up = pose != nullptr ? pose->rotation[1] : registry.Get<const Transform>(*tugged).rotation[1];
			// normalised unless it is zero, which stays as it is
			tuggedUp = up == glm::vec3(0.0f) ? up : glm::normalize(up);
		}
		position = grip;
	}
	// the holding state: every holding frame adds the frame's game ms to the spring's clock, spring or not
	if (renderHeld && !tugged && _holdType != HoldType::None)
	{
		_springClockMs += game_clock::FrameGameMs();
	}
	// the holding state's spring (not for a spell seed, whose hand state is another): it starts at the second press
	// (action state 12, IN THROW) and then stays on while the hand holds, through the release until the object leaves
	// the hand (only the state's entry and a refused release stop it). The frame it starts the hand is where it should
	// be and still; it steps from the next frame. The hand itself follows the spring and the held object hangs from the
	// hand, so the throw leaves from the hand. Its velocity is also the throw's, written every frame it is on
	const bool holdingState = hand_place::SpringHoldingState(renderHeld.has_value(), tugged.has_value(), _holdType, seedHeld);
	if (!holdingState)
	{
		_springActive = false;
	}
	const bool placedBefore = _smoothedPosition.has_value();
	const bool readyToThrow = _held.has_value() && _releaseArmed;
	const auto springFrame = hand_place::SpringFrameOf(holdingState, _springActive, placedBefore, readyToThrow);
	if (springFrame == hand_place::SpringFrame::Step)
	{
		// 10 ms steps, at least one a frame, until they catch up with the clock; neither counter is ever reset, so the
		// first steps take the time missed while the spring was off
		magic::hand_hold::HoldingSpring spring {
		    .position = *_smoothedPosition, .velocity = _springVelocity, .stepMs = _springStepMs};
		magic::hand_hold::StepHoldingSpring(spring, position, _springClockMs);
		_smoothedPosition = spring.position;
		_springVelocity = spring.velocity;
		_springStepMs = spring.stepMs;
	}
	else
	{
		_smoothedPosition = position;
		if (springFrame == hand_place::SpringFrame::Start)
		{
			_springActive = true;
			_springVelocity = glm::vec3(0.0f);
		}
	}
	if (_springActive)
	{
		_handVelocity = _springVelocity;
	}
	// the holding state's sway is taken about the hand where this frame left it: where the spring stepped it to while
	// the spring works, else where it should be
	if (swayTilt)
	{
		_heldUp = HeldSway(*_smoothedPosition, *swayTilt);
		rotation = HandMatrixRotation(tuggedUp.value_or(*_heldUp));
	}
	const glm::vec3 oldHand = transform.position;
	transform.rotation = rotation;
	transform.position = *_smoothedPosition;
	// The holding state's last of the frame (the grain state's through it while it holds something): the view distance,
	// and the scale drawn from it, are the hand's distance from the eye where it now is
	const bool takesHeldDistance =
	    _renderHandState == hand_state::k_Holding || (_renderHandState == hand_state::k_Grain && renderHeld.has_value());
	if (takesHeldDistance && Locator::camera::has_value())
	{
		const float distance =
		    hand_land_point::HoldingViewDistance(Locator::camera::value().GetDrawnOrigin(), transform.position);
		_handScale = hand_land_point::ScaleForViewDistance(distance, _handReach);
		_viewDistance = hand_land_point::ClampedViewDistance(distance, _handReach);
		const bool rightHanded = Locator::config::has_value() && Locator::config::value().rightHandedHand;
		transform.scale = hand_detail::HandModelScale(_handScale, rightHanded);
	}
	// where the hand was drawn, from which the giving's next frame measures how far it went
	if (holdingState)
	{
		_giving.lastHand = transform.position;
	}
	// the land grip of a holding hand is an action in progress too
	UpdateActionPoint(_gripPoint.has_value());
	UpdateHeldObject();
	UpdateRenderHandHeldPose();
	BlendHandWorld(affine::Model(transform.position, transform.rotation, transform.scale));
	// While the state blend runs (_stateBlendT): the hand's place = from + (to - from) t, and in HOLDING (state 4)
	// the held object's 3D object at that place + the hold offset: the held object is drawn from the blended place,
	// except while the release prediction is active on it. The hand itself: BlendHandWorld above
	const auto from = _stateBlend.From();
	if (const auto t = _stateBlendT; t && from)
	{
		const auto predicted =
		    Locator::dynamicsSystem::has_value() ? Locator::dynamicsSystem::value().GetPredictionObject() : std::nullopt;
		if (const auto held = RenderHeld();
		    held && registry.Valid(*held) && hand_detail::HeldFollowsStateBlend(_renderHandState, *held, predicted))
		{
			const auto shift = (*from - transform.position) * (1.0f - *t);
			if (auto* pose = registry.TryGet<HandDrawPose>(*held); pose != nullptr)
			{
				pose->position += shift;
			}
			else
			{
				// (approximate) without a HandDrawPose the logic Transform is moved every frame
				registry.Get<Transform>(*held).position += shift;
			}
		}
	}
	// the held villager's or animal's 3D object as the hand draws it this frame, which the game reads
	for (const auto held : {RenderHeld(), _held})
	{
		if (held && registry.Valid(*held))
		{
			ecs::object_placement::KeepHeld(registry, *held);
		}
	}
	// the hand state's throw block after this frame's move (Grain's speed is the last write of the throw
	// velocity)
	UpdateThrowBlock(oldHand, transform.position);
	// the rows this move writes: the hands and what they hold (drawn or held); the rows that read those (the leash,
	// a held creature's tether, the hand's shadow and glow) are found by their reads of them
	std::vector<entt::entity> moved(_hands.begin(), _hands.end());
	for (const auto held : {RenderHeld(), _held})
	{
		if (held && registry.Valid(*held))
		{
			moved.push_back(*held);
		}
	}
	registry.SetDirty(moved);
}

bool HandSystem::ActionInProgress(bool gripping) const noexcept
{
	// the land grip, the grab's wait, the wait for the object to be placed in the hand, a seed armed to apply on the
	// release and the bubble's grip. (not ported) the apply to an object waiting for its result, and the locked select's
	// end that waits for the object: openblack has no state for them
	return gripping || _pendingPick.has_value() || _leashPull.has_value() || WaitsForPlaceInHand() ||
	       _seedAction == SeedAction::ApplyOnReleaseMap || _seedAction == SeedAction::ApplyOnReleaseObject || _screenGrip;
}

bool HandSystem::WaitsForPlaceInHand() const noexcept
{
	return ecs::hand_action_point::WaitsForPlaceInHand(_pickPressHeld, _held.has_value(), _lockedSelectAction.has_value(),
	                                                   _creatureLock.has_value());
}

std::optional<glm::vec3> HandSystem::ActionObjectPosition() const noexcept
{
	// the object the action took when it started: the grabbed one, or what the seed's press was on
	const auto& registry = Locator::entitiesRegistry::value();
	const auto positionOf = [&registry](entt::entity object) -> std::optional<glm::vec3> {
		if (!ecs::IsAvailable(object))
		{
			return std::nullopt;
		}
		const auto* transform = registry.TryGet<const Transform>(object);
		return transform != nullptr ? std::optional(transform->position) : std::nullopt;
	};
	if (_pendingPick)
	{
		return positionOf(*_pendingPick);
	}
	// the wait for the place in the hand: the object the interface keeps, the one being picked up
	if (WaitsForPlaceInHand() && _collideObject)
	{
		return positionOf(*_collideObject);
	}
	const bool seedArmed = _seedAction == SeedAction::ApplyOnReleaseMap || _seedAction == SeedAction::ApplyOnReleaseObject;
	if (seedArmed && _seedTarget != entt::null)
	{
		return positionOf(_seedTarget);
	}
	return std::nullopt;
}

void HandSystem::UpdateActionPoint(bool gripping) noexcept
{
	// with no action in progress this frame's collide, cleared when the cursor finds nothing; with one, never cleared
	// (ecs::hand_action_point)
	const bool inProgress = ActionInProgress(gripping);
	_interactionPoint = ecs::hand_action_point::ActionPoint({
	    .collide = _collidePoint,
	    .land = _cursorLand,
	    .actionObject = inProgress ? ActionObjectPosition() : std::nullopt,
	    .previous = _interactionPoint,
	    .actionInProgress = inProgress,
	});
}

void HandSystem::BlendHandWorld(const glm::mat4& handModel, bool intoKept) noexcept
{
	// The frame's pose goes into the drawn buffer in the world, finished as the original does: the root under the
	// hand's matrix, each other bone under its parent's. While the blend runs, every float of it = prev + (cur - prev)
	// t, prev being the buffer the blend fades from. The hand is drawn from this buffer, with no matrix of its own.
	// After one swap of its own the camera state writes into the buffer faded from, and the drawn one keeps the older
	// pose it held
	if (intoKept)
	{
		_handWorld.WriteKept(_animator->ToWorld(handModel));
	}
	else
	{
		_handWorld.Drawn() = _animator->ToWorld(handModel);
	}
	if (const auto t = _stateBlendT)
	{
		static_cast<void>(_handWorld.Blend(*t));
	}
	// (debug) With OPENBLACK_HAND_BONE_TRACE set, each frame the hand is posed: the place of its first drawn bone, which
	// the original draws the hand's object with, the hand's own matrix's place and the clip. Off by default
	static const debug_env::Variable k_BoneTrace("OPENBLACK_HAND_BONE_TRACE");
	if (k_BoneTrace.Get() != nullptr && !_handWorld.Drawn().empty())
	{
		const glm::vec3 bone(_handWorld.Drawn().front()[3]);
		const glm::vec3 place(handModel[3]);
		SPDLOG_LOGGER_INFO(spdlog::get("game"),
		                   "Hand bone: first bone at ({:.2f}, {:.2f}, {:.2f}), the hand at ({:.2f}, {:.2f}, "
		                   "{:.2f}), clip {} at {} ms, the state blend {}",
		                   bone.x, bone.y, bone.z, place.x, place.y, place.z, GetCurrentAnimation(),
		                   _animator->GetReadout().timeMs, _stateBlendT ? fmt::format("{:.3f}", *_stateBlendT) : "off");
		// once a second, every drawn bone's place in the order the buffer holds them
		if (_boneTraceFrames++ % 60 == 0)
		{
			std::string bones;
			for (size_t i = 0; i < _handWorld.Drawn().size(); ++i)
			{
				const glm::vec3 at(_handWorld.Drawn()[i][3]);
				bones += fmt::format(" {}=({:.2f}, {:.2f}, {:.2f})", i, at.x, at.y, at.z);
			}
			SPDLOG_LOGGER_INFO(spdlog::get("game"), "Hand bones:{}", bones);
			// the hand's own matrix and its first drawn bone's, each axis as the image of the local x, y and z
			const auto axes = [](const glm::mat4& m) {
				return fmt::format("x ({:.5f}, {:.5f}, {:.5f}) y ({:.5f}, {:.5f}, {:.5f}) z ({:.5f}, {:.5f}, {:.5f})", m[0].x,
				                   m[0].y, m[0].z, m[1].x, m[1].y, m[1].z, m[2].x, m[2].y, m[2].z);
			};
			SPDLOG_LOGGER_INFO(spdlog::get("game"), "Hand axes: the hand {}, the first bone {}, heading {:.5f}",
			                   axes(handModel), axes(_handWorld.Drawn().front()), _handHeading);
		}
	}
	TraceHandOnCreature(handModel);
}

void HandSystem::TraceHandOnCreature(const glm::mat4& handModel) noexcept
{
	// (debug) the hand drawn on a creature against where it touches the skin: its vertices from the drawn bones, how
	// many lie behind the skin's plane at the touch and how deep, and which way the hand's axes and the eye go
	static const debug_env::Variable k_Trace("OPENBLACK_HAND_CREATURE_TRACE");
	if (k_Trace.Get() == nullptr || !_creaturePose || !Locator::camera::has_value() || (_creatureTraceFrames++ % 60) != 0)
	{
		return;
	}
	auto logger = spdlog::get("game");
	const auto& bones = _handWorld.Drawn();
	const auto& meshes = Locator::resources::value().GetMeshes();
	if (logger == nullptr || bones.empty() || !meshes.Contains(Hand::k_MeshId))
	{
		return;
	}
	const auto mesh = meshes.Handle(Hand::k_MeshId);
	const auto eye = Locator::camera::value().GetDrawnOrigin();
	const auto& pose = *_creaturePose;
	const glm::vec3 outward =
	    pose.outward.has_value() && glm::length(*pose.outward) > 0.0f ? glm::normalize(*pose.outward) : glm::vec3(0.0f);
	uint32_t vertices = 0;
	uint32_t behind = 0;
	float deepest = 0.0f;
	glm::vec3 centre(0.0f);
	for (const auto& subMesh : mesh->GetSubMeshes())
	{
		const auto& locals = subMesh->GetSkinLocalPositions();
		const auto& skinBones = subMesh->GetSkinBones();
		for (size_t v = 0; v < locals.size() && v < skinBones.size(); ++v)
		{
			const auto bone = skinBones[v] < bones.size() ? skinBones[v] : 0;
			const auto world = glm::vec3(bones[bone] * glm::vec4(locals[v], 1.0f));
			centre += world;
			++vertices;
			if (pose.onBody && pose.outward.has_value())
			{
				const float d = glm::dot(world - pose.position, outward);
				if (d < 0.0f)
				{
					++behind;
					deepest = std::min(deepest, d);
				}
			}
		}
	}
	if (vertices > 0)
	{
		centre /= static_cast<float>(vertices);
	}
	const auto axis = [&handModel](int i) {
		const auto a = glm::vec3(handModel[i]);
		return glm::length(a) > 0.0f ? glm::normalize(a) : a;
	};
	const auto toEye = glm::length(eye - centre) > 0.0f ? glm::normalize(eye - centre) : glm::vec3(0.0f);
	const auto palm = _palm.GetCurrentValue();
	SPDLOG_LOGGER_DEBUG(logger,
	                    "Hand on creature: on body {}, touch ({:.3f}, {:.3f}, {:.3f}) out ({:.3f}, {:.3f}, {:.3f}), height "
	                    "{:.3f}, view distance {:.3f}, eye ({:.3f}, {:.3f}, {:.3f}), hand centre ({:.3f}, {:.3f}, {:.3f}), "
	                    "{} of {} vertices behind the skin's plane, deepest {:.3f}; palm ({:.3f}, {:.3f}, {:.3f}); axes x "
	                    "({:.3f}, {:.3f}, {:.3f}) y ({:.3f}, {:.3f}, {:.3f}) z ({:.3f}, {:.3f}, {:.3f}), det {:.3f}; to eye "
	                    "x {:.3f} y {:.3f} z {:.3f}",
	                    pose.onBody, pose.position.x, pose.position.y, pose.position.z, outward.x, outward.y, outward.z,
	                    pose.height, _viewDistance, eye.x, eye.y, eye.z, centre.x, centre.y, centre.z, behind, vertices,
	                    deepest, palm.x, palm.y, palm.z, axis(0).x, axis(0).y, axis(0).z, axis(1).x, axis(1).y, axis(1).z,
	                    axis(2).x, axis(2).y, axis(2).z, glm::determinant(glm::mat3(handModel)), glm::dot(axis(0), toEye),
	                    glm::dot(axis(1), toEye), glm::dot(axis(2), toEye));
}

void HandSystem::FilePickGridThing(entt::entity entity) const
{
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	if (!registry.Valid(entity) || !registry.AllOf<Transform, Mesh>(entity))
	{
		_pickGrid.Unfile(entity);
		return;
	}
	// what moves every frame, or as the hand or the creature's body moves it, is tested at every pick with its circle
	// as the pick finds it then (PickObjectAlongRay), so its filing keeps nothing of where it was: the living and the
	// creature, the hands and their effects' parts (the hand's draw places them every frame), a thing in flight (in the
	// physics or carried by a tornado, which every turn moves until it is filed in the map again), one the creature
	// holds, a temple's heart (its model grows as the temple's parts are built), and what a draw places every frame (a
	// villager's carried prop, a seed's spinning graphic and its bands, a shield's dome, a show-needs sign)
	if (registry.AnyOf<LastDrawnMatrix, CreatureBodyPlacement, HandDrawPose, Creature, Hand, HandFxPart>(entity) ||
	    registry.AnyOf<InPhysics, CarriedByTornado, HeldByCreature, CitadelHeart>(entity) ||
	    registry.AnyOf<CarriedProp, SpellSeedGraphic, SpellSeedBand, MagicShield, ShowNeedsVisuals>(entity))
	{
		if (const auto filed = _pickGrid.Filed(entity); !filed.has_value() || !filed->linear)
		{
			_pickGrid.File(entity, glm::vec2(0.0f), 0.0f, true);
		}
		return;
	}
	const auto& transform = registry.Get<const Transform>(entity);
	const auto& mesh = registry.Get<const Mesh>(entity);
	// the mesh's box as the pick looks it up (a mod's model with its own collision in place of the mesh)
	auto [found, made] = _pickMeshBoxes.try_emplace(mesh.id);
	if (made)
	{
		if (const auto handle = Locator::resources::value().GetMeshes().Handle(ecs::LogicMeshId(mesh.id)); handle)
		{
			const auto box = handle->GetBoundingBox();
			// an empty box: the pick takes it as no mesh
			if (!(box.minima.x > box.maxima.x))
			{
				found->second = std::make_pair(box.Center(), box.Size());
			}
		}
	}
	if (!found->second.has_value())
	{
		_pickGrid.Unfile(entity);
		return;
	}
	const auto& [centre, size] = *found->second;
	// the pick's own circle (PickObjectAlongRay): where it stands, plus the box's centre turned and scaled
	const auto offset = transform.rotation * (transform.scale * centre);
	const float radius = 0.5f * glm::length(transform.scale * size);
	const glm::vec2 centreXZ(transform.position.x + offset.x, transform.position.z + offset.z);
	// told of without a move (its look changed): filed where it was
	if (const auto filed = _pickGrid.Filed(entity);
	    filed.has_value() && !filed->linear && filed->centreXZ == centreXZ && filed->radius == radius)
	{
		return;
	}
	_pickGrid.File(entity, centreXZ, radius, false);
}

void HandSystem::UpdatePickGrid() const
{
	auto& log = Locator::placementLog::value();
	const auto taken = log.Take();
	// the land's cells a side (a thing past them is in the grid's list, so any side gives the same answer)
	const uint32_t side =
	    Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetCellsPerSide() : map_coords::k_MapCells;
	// (debug mode) a whole filing, and a pick's filing of the told things past half a millisecond, logged with when
	const bool debugMode = Locator::config::has_value() && Locator::config::value().debugMode;
	const auto start = std::chrono::steady_clock::now();
	const auto tell = [&](std::string_view what, size_t things) {
		const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
		if (auto logger = spdlog::get("game"); logger != nullptr && debugMode && (what != "told" || ms > 0.5))
		{
			SPDLOG_LOGGER_INFO(logger, "Pick grid: filed {} things ({}) in {:.3f} ms, game turn {}", things, what, ms,
			                   game_clock::Turn());
		}
	};
	if (const bool first = !_pickGridMade;
	    first || taken.everything || _pickGrid.Side() != ecs::hand_pick_grid::Grid::SideFor(side))
	{
		_pickGridMade = true;
		_pickGrid.Reset(side);
		_pickMeshBoxes.clear();
		_pickFindings.Clear();
		std::as_const(Locator::entitiesRegistry::value())
		    .Each<const Transform, const Mesh>(
		        [this](entt::entity entity, const Transform&, const Mesh&) { FilePickGridThing(entity); });
		tell(first              ? "whole, the first pick"
		     : taken.everything ? "whole, everything told"
		                        : "whole, another side",
		     _pickGrid.Count());
		return;
	}
	for (const auto entity : taken.moved)
	{
		FilePickGridThing(entity);
	}
	tell("told", taken.moved.size());
}

std::optional<HandSystem::CursorHit> HandSystem::PickObjectAlongRay(const glm::vec3& origin,
                                                                    const glm::vec3& dir) const noexcept
{
	// Every drawn object is tested with an exact triangle collide and the nearest wins; objects in the hand are
	// skipped. Villagers (the 3D object's "human" flag, set only for villagers) have no triangle test: they count when
	// the mouse is inside the screen circle of their bounding sphere, at the distance |centre - camera| - (R + near
	// clip).
	// (debug, OPENBLACK_PROFILE) the whole pick timed, against the grid's
	const Profiler::TimedSection timedPick(Profiler::Timed::HandPick);
	auto& registry = Locator::entitiesRegistry::value();
	auto& meshes = Locator::resources::value().GetMeshes();
	const auto& terrain = Locator::terrainSystem::value();
	const auto ground = land_morph::Altitude(terrain);
	glm::vec3 forward = dir;
	if (Locator::camera::has_value())
	{
		forward = glm::normalize(Locator::camera::value().GetForward());
	}
	// the ray starts at the eye, and the near clip is the one the world is drawn with
	const float configuredNearClip = Locator::config::has_value() ? Locator::config::value().cameraNearClip : 0.3f;
	const float nearClip =
	    Locator::camera::has_value() ? Locator::camera::value().GetDrawnNearClip(configuredNearClip) : configuredNearClip;
	std::optional<CursorHit> best;
	float bestT = std::numeric_limits<float>::max();
	// (debug, OPENBLACK_HAND_TRACE) what the pick does with each object it looks at, kept for the press trace only
	static const bool k_PickTrace = debug_env::HandTrace();
	if (k_PickTrace)
	{
		_tracePick.clear();
		_tracePickRayOrigin = origin;
		_tracePickRayDirection = dir;
	}
	const auto note = [this](entt::entity entity, PickVerdict verdict, float t = 0.0f) {
		if (k_PickTrace)
		{
			_tracePick.push_back({.entity = entity, .verdict = verdict, .t = t});
		}
	};
	// the things the computer players' hands hold (a few hands, read once a pick)
	std::vector<entt::entity> computerHeld;
	registry.Each<const ComputerHand>([&computerHeld](entt::entity, const ComputerHand& hand) {
		if (hand.heldObject != entt::null)
		{
			computerHeld.push_back(hand.heldObject);
		}
	});
	// why an object is not under the cursor whatever the ray does, none when it may be
	const auto skipWhy = [&](entt::entity entity) -> std::optional<PickVerdict> {
		// a deleted object (Unavailable, freed later in the turn) is not under the cursor, nor any other the hand cannot
		// interact with (an abode not yet started)
		if (entity == _hands[0] || entity == _hands[1] || (_held && entity == *_held) || (_tug && entity == *_tug) ||
		    (_renderHandHeld && entity == *_renderHandHeld) || registry.AllOf<HandFxPart>(entity))
		{
			return PickVerdict::SkippedHand;
		}
		if (!Interactable(entity))
		{
			return PickVerdict::SkippedNotInteractable;
		}
		// The stones drawn on a gate stone plinth are only models: the cursor does not find them yet. A see-through
		// copy, as a totem's second, is only a picture: drawn with no object, never found
		if (registry.AnyOf<PlinthStone, SeeThrough>(entity))
		{
			return PickVerdict::SkippedPlinthOrSeeThrough;
		}
		// A village totem that is not drawn, its plinth or its icon, gives the cursor nothing to find; nor a town desire
		// flag while it does not show, nor a temple's heart from a little after its explosion
		if (registry.AllOf<NotDrawn>(entity))
		{
			const auto* with = registry.TryGet<const DrawnWith>(entity);
			if (registry.AnyOf<VillageTotem, TownDesireFlag, CitadelHeart>(entity) ||
			    (with != nullptr && registry.AllOf<VillageTotem>(with->owner)))
			{
				return PickVerdict::SkippedNotDrawn;
			}
		}
		// The lamps that are only models with a light (a temple's two, a Norse gate's two) and the shields' domes are drawn
		// with no collision: the cursor never finds them, so the hand reaches what stands inside a shield
		switch (ecs::hand_pick::NoCollisionOf({.lampModel = registry.AllOf<LanternLight>(entity),
		                                       .streetLantern = registry.AllOf<StreetLantern>(entity),
		                                       .shield = registry.AllOf<MagicShield>(entity)}))
		{
		case ecs::hand_pick::NoCollision::Lamp:
			return PickVerdict::SkippedLamp;
		case ecs::hand_pick::NoCollision::Shield:
			return PickVerdict::SkippedShield;
		case ecs::hand_pick::NoCollision::None:
			break;
		}
		// A miracle's seed drawn inside a one-shot orb, over a spell icon or over an opened reward chest has no collision
		// of its own: only its owner is found, by the sphere the seed's draw sends for it (below). So the seed inside an
		// orb the hand holds is never under the cursor. Nor are its power-up bands, at any size: a band not yet drawn
		// keeps the size it was made at, a quad over 50 m across
		if (registry.AnyOf<SpellSeedGraphic, SpellSeedBand>(entity))
		{
			return PickVerdict::SkippedSeedGraphic;
		}
		// Anything that moves with the hand would pull the hand towards the camera frame after frame: the roots hanging
		// under a tree out of the map (the batch pick-up's pieces are particles, which the pick never meets)
		if (std::any_of(_roots.begin(), _roots.end(), [entity](const auto& pair) { return pair.second == entity; }))
		{
			return PickVerdict::SkippedMovesWithHand;
		}
		// What a computer player's hand or a creature holds is drawn in that hand with no collision, so the cursor never
		// finds it; a creature another holds is still found by its body
		if (std::ranges::find(computerHeld, entity) != computerHeld.end() ||
		    (registry.AllOf<HeldByCreature>(entity) && !registry.AllOf<Creature>(entity)))
		{
			return PickVerdict::SkippedHeldByOther;
		}
		return std::nullopt;
	};
	const auto skip = [&](entt::entity entity) {
		const auto why = skipWhy(entity);
		if (why)
		{
			note(entity, *why);
		}
		return why.has_value();
	};
	// the ray's line seen from above, for the cheap reject below
	const glm::vec2 originXZ(origin.x, origin.z);
	const glm::vec2 dirXZ(dir.x, dir.z);
	// A tree is tested by its drawn pixels instead of its triangles (TreeUnderPixel), on the camera's screen at the
	// pixel the ray goes through, a whole pixel as the mouse's
	std::optional<PixelPick> pixelPick;
	if (Locator::camera::has_value())
	{
		const auto viewProjection = Locator::camera::value().GetViewProjectionMatrix(Camera::Projection::Normal);
		const glm::vec2 size =
		    Locator::windowing::has_value() ? glm::vec2(Locator::windowing::value().GetSize()) : glm::vec2(640.0f, 480.0f);
		const auto start = viewProjection * glm::vec4(origin, 1.0f);
		const auto ahead = viewProjection * glm::vec4(origin + dir, 1.0f);
		if (size.x > 0.0f && size.y > 0.0f && ahead.w > 0.0f && ahead.w > start.w)
		{
			const ecs::hand_pixel_pick::Screen screen {.halfSize = size * 0.5f, .last = size - 1.0f, .nearClip = nearClip};
			const auto onScreen = ecs::hand_pixel_pick::Project({.clip = ahead, .uv = glm::vec2(0.0f)}, screen, false);
			pixelPick = PixelPick {viewProjection, screen, glm::vec2(std::round(onScreen.x), std::round(onScreen.y)), start.w,
			                       ahead.w - start.w};
		}
	}
	// Every other drawn object's draw collision is tested on the screen too, at the same pixel (raffclar's screen_pick:
	// the original's triangle collide of each drawn object, not a line through the world)
	std::optional<screen_pick::View> screenView;
	if (pixelPick.has_value())
	{
		screenView = screen_pick::View {.worldToClip = pixelPick->viewProjection,
		                                .resolution = pixelPick->screen.halfSize * 2.0f,
		                                .near = nearClip,
		                                .camera = origin,
		                                .cursor = pixelPick->pixel};
	}
	// Each model's mesh and box, looked up once a pick by its id (the pick loads none, and the cache keeps every mesh it
	// holds for the whole pick, so the plain pointer stays good), and the storage of the placements a draw left (null
	// while none: refreshed after the only steps that may place one)
	struct MeshFacts
	{
		const graphics::L3DMesh* mesh {nullptr};
		AxisAlignedBoundingBox box {};
		/// the box's centre and size, the same for every object of the model
		glm::vec3 centre {0.0f};
		glm::vec3 size {0.0f};
	};
	std::unordered_map<entt::id_type, MeshFacts> meshFacts;
	const auto factsOf = [&meshes, &meshFacts](entt::id_type meshId) -> const MeshFacts& {
		auto [found, made] = meshFacts.try_emplace(meshId);
		if (made)
		{
			// a mod's model with its own collision in place of the mesh is picked as it is drawn (no mods, the mesh)
			if (const auto handle = meshes.Handle(ecs::LogicMeshId(meshId)); handle)
			{
				const auto box = handle->GetBoundingBox();
				found->second = {.mesh = &*handle, .box = box, .centre = box.Center(), .size = box.Size()};
			}
		}
		return found->second;
	};
	const MeshFacts* lastFacts = nullptr;
	entt::id_type lastMeshId = 0;
	const auto* lastDrawnStorage = registry.StorageIfAny<LastDrawnMatrix>();
	// the storages of the other placements a draw or the hand left (ecs::object_placement::Of reads them in this order),
	// taken once a pick and again where the last drawn one is
	const auto* bodyStorage = registry.StorageIfAny<CreatureBodyPlacement>();
	const auto* handPoseStorage = registry.StorageIfAny<HandDrawPose>();
	// where its model is placed, as ecs::object_placement::Cells gives it for an object with a last drawn placement: a
	// creature's body, else one the hand draws, else its last drawn cells
	const auto lastPlacedAt = [&](entt::entity entity) {
		if (const auto* body = ecs::Registry::TryGetIn<CreatureBodyPlacement>(bodyStorage, entity); body != nullptr)
		{
			return glm::vec3(glm::mat4(body->cells)[3]);
		}
		if (ecs::Registry::Contains(handPoseStorage, entity))
		{
			return glm::vec3(ecs::object_placement::Cells(registry, entity)[3]);
		}
		return glm::vec3(glm::mat4(ecs::Registry::TryGetIn<LastDrawnMatrix>(lastDrawnStorage, entity)->cells)[3]);
	};
	const auto refreshStorages = [&]() {
		if (lastDrawnStorage == nullptr)
		{
			lastDrawnStorage = registry.StorageIfAny<LastDrawnMatrix>();
		}
		if (bodyStorage == nullptr)
		{
			bodyStorage = registry.StorageIfAny<CreatureBodyPlacement>();
		}
		if (handPoseStorage == nullptr)
		{
			handPoseStorage = registry.StorageIfAny<HandDrawPose>();
		}
	};
	// (openblack engine) the pick's grid (ECS/HandPickGrid.h): the walk tests only the things the ray's line seen from
	// above may pass within, in the walk's own order, so the same things are tested in the same order and the answer
	// is the same (OPENBLACK_PICK_GRID=0, debug: every thing, the walk as before); with OPENBLACK_PICK_GRID_VERIFY=1
	// (debug) the walk tests every thing, the grid's own way is run beside it and where the two part is told, with
	// each thing whose circle the placement log was not told of (placement_verify). The walk alone while tracing
	static const bool k_PickGrid = []() {
		const char* value = std::getenv("OPENBLACK_PICK_GRID"); // NOLINT(concurrency-mt-unsafe)
		return value == nullptr || std::string_view(value) != "0";
	}();
	static const bool k_PickGridVerify = std::getenv("OPENBLACK_PICK_GRID_VERIFY") != nullptr;
	const bool gridOn = (k_PickGrid || k_PickGridVerify) && !k_PickTrace && Locator::placementLog::has_value();
	std::optional<ecs::placement_verify::Check> placementCheck;
	if (gridOn)
	{
		if (k_PickGridVerify)
		{
			placementCheck.emplace(
			    Locator::placementLog::value().Pending(), [this](entt::entity entity) { return _pickGrid.Filed(entity); },
			    ecs::hand_pick_grid::k_CellMetres);
		}
		{
			const Profiler::TimedSection timedFile(Profiler::Timed::HandPickGridFile);
			UpdatePickGrid();
		}
		const Profiler::TimedSection timedAlong(Profiler::Timed::HandPickGridAlong);
		_pickCandidates.clear();
		_pickGrid.Along(originXZ, dirXZ, _pickCandidates);
		if (k_PickGridVerify)
		{
			std::ranges::fill(_pickCandidateMarks, uint8_t {0});
			for (const auto entity : _pickCandidates)
			{
				const auto index = static_cast<size_t>(entt::to_entity(entity));
				if (index >= _pickCandidateMarks.size())
				{
					_pickCandidateMarks.resize(index + 1, 0);
				}
				_pickCandidateMarks[index] = 1;
			}
		}
	}
	const auto testOne = [&](entt::entity entity, const Transform& transform, const Mesh& mesh) {
		// the mesh's facts (no mesh when the cache has none), shared with the objects before it of the same model
		if (lastFacts == nullptr || mesh.id != lastMeshId)
		{
			lastFacts = &factsOf(mesh.id);
			lastMeshId = mesh.id;
		}
		const graphics::L3DMesh* l3d = lastFacts->mesh;
		if (l3d == nullptr)
		{
			note(entity, PickVerdict::NoMesh);
			return;
		}
		const auto& box = lastFacts->box;
		if (box.minima.x > box.maxima.x)
		{
			note(entity, PickVerdict::NoMesh);
			return;
		}
		const auto offset = transform.rotation * (transform.scale * lastFacts->centre);
		const float radius = 0.5f * glm::length(transform.scale * lastFacts->size);
		// seen from above where its model is placed: a villager or an animal where its last draw left it
		// (ECS/ObjectPlacement.h)
		const bool fromLastDraw = lastDrawnStorage != nullptr && lastDrawnStorage->contains(entity);
		assert(fromLastDraw == registry.AllOf<LastDrawnMatrix>(entity));
		const glm::vec3 placedAt = fromLastDraw ? lastPlacedAt(entity) : transform.position;
		assert(!fromLastDraw || placedAt == glm::vec3(ecs::object_placement::Cells(registry, entity)[3]));
		// (debug) where the pick took it to stand, for the press trace
		const auto notePlace = [&]() {
			if (k_PickTrace)
			{
				_tracePick.back().place = PickTracePlace {
				    .transform = transform.position, .placed = placedAt, .fromLastDraw = fromLastDraw, .offset = offset};
			}
		};
		// the cheapest reject first (the centre's x and z do not depend on the ground the height-map objects are glued to)
		// (debug) the thing as the placement log's reader filed it, and whether the grid gave it (a thing in the grid's
		// list is tested with its circle as the pick finds it, so its filing keeps no circle to compare)
		if (const auto filed = placementCheck.has_value() ? _pickGrid.Filed(entity) : std::nullopt;
		    placementCheck.has_value() && !(filed.has_value() && filed->linear))
		{
			if (const auto report = placementCheck->Tested(
			        entity, {.centreXZ = glm::vec2(placedAt.x + offset.x, placedAt.z + offset.z), .radius = radius});
			    report.has_value() && _pickFindings.IsNew(*report))
			{
				if (auto logger = spdlog::get("game"); logger != nullptr)
				{
					SPDLOG_LOGGER_INFO(logger, "Pick grid: {} ({})", ecs::placement_verify::Findings::Describe(*report),
					                   registry.DescribeForProfile(entity));
				}
			}
		}
		if (hand_pick::MissesFromAbove(originXZ, dirXZ, glm::vec2(placedAt.x + offset.x, placedAt.z + offset.z), radius))
		{
			note(entity, PickVerdict::DroppedFromAbove);
			if (k_PickTrace)
			{
				// (debug) the circle seen from above it was dropped by: its centre and radius
				_tracePick.back().sphere =
				    PickTraceSphere {.centre = transform.position + offset, .radius = radius, .depth = 0.0f, .pass = 0.0f};
			}
			notePlace();
			return;
		}
		// (debug) a thing the first test keeps that the grid did not give: the grid would have left it out
		if (placementCheck.has_value())
		{
			_pickWalkKept.push_back(entity);
			const auto index = static_cast<size_t>(entt::to_entity(entity));
			if (index >= _pickCandidateMarks.size() || _pickCandidateMarks[index] == 0)
			{
				if (auto logger = spdlog::get("game"); logger != nullptr)
				{
					SPDLOG_LOGGER_INFO(logger, "Pick grid: {} kept by the first test, not given by the grid ({})",
					                   entt::to_integral(entity), registry.DescribeForProfile(entity));
				}
			}
		}
		// (debug, OPENBLACK_PROFILE) the tests of the things the first test keeps, summed
		const Profiler::TimedSection timedKept(Profiler::Timed::HandPickKept);
		// a creature is tested by its posed body below, not by its mesh at rest
		if (registry.AllOf<Creature>(entity))
		{
			note(entity, PickVerdict::TestedAsCreature);
			return;
		}
		if (skip(entity))
		{
			return;
		}
		// Height-map objects are picked glued to the landscape (plus a pile's sink offset), not at their stored y
		glm::vec3 position = ecs::hand_mesh_model::GroundedPosition(registry, entity, transform, ground);
		auto centre = position + offset;
		if (registry.AllOf<Villager>(entity))
		{
			// the mouse ray at the view depth of the centre, against the sphere there (the projected circle)
			const float depth = glm::dot(centre - origin, forward);
			const float along = glm::dot(dir, forward);
			if (depth + radius < nearClip || along <= 0.0f)
			{
				note(entity, PickVerdict::CircleMiss);
				notePlace();
				return;
			}
			const auto onPlane = origin + dir * (depth / along);
			if (glm::distance(onPlane, centre) > radius && glm::distance(origin, centre) > radius)
			{
				note(entity, PickVerdict::CircleMiss);
				notePlace();
				return;
			}
			const glm::vec3 top(position.x, position.y + 0.5f * box.Size().y * transform.scale.y, position.z);
			const float d = glm::distance(top, origin) - (radius + nearClip);
			note(entity, d < bestT ? PickVerdict::Hit : PickVerdict::HitNotNearer, d);
			if (d < bestT)
			{
				bestT = d;
				const auto lo = position + transform.rotation * (transform.scale * box.minima);
				const auto hi = position + transform.rotation * (transform.scale * box.maxima);
				best = CursorHit {entity, d, glm::min(lo, hi), glm::max(lo, hi)};
			}
			return;
		}
		// Cheap reject: the ray against the bounding sphere.
		const auto oc = origin - centre;
		const float b = glm::dot(oc, dir);
		const float c = glm::dot(oc, oc) - radius * radius;
		if ((c > 0.0f && b > 0.0f) || b * b - c < 0.0f || -b - radius > bestT)
		{
			note(entity, PickVerdict::SphereMiss);
			return;
		}
		// A tree the cursor reaches is made again from its map place before its pixel test, as the hand's draw collision
		// does: one the land changed under while it stayed takes the new ground here (only such a tree moves)
		if (registry.AllOf<Tree, LandMovedUnder>(entity) && ecs::map_cells::IsObjectInMap(entity))
		{
			ecs::object_placement::PlaceAgain(registry, entity);
			refreshStorages();
			position = ecs::hand_mesh_model::GroundedPosition(registry, entity, transform, ground);
			centre = position + offset;
		}
		// Exact test in mesh space: world = position + R * (S * local), with the matrix the object is drawn with
		const auto drawn = ecs::hand_mesh_model::ObjectModel(registry, entity, transform, position);
		const glm::mat3& rotation = drawn.rotation;
		const glm::vec3& drawnAt = drawn.at;
		const auto toLocal = glm::inverse(rotation);
		const auto localOrigin = (toLocal * (origin - drawnAt)) / transform.scale;
		const auto localDir = (toLocal * dir) / transform.scale;
		glm::vec3 localNormal(0.0f, 1.0f, 0.0f);
		// An object is collided as it is drawn, with the status parts its status shows (L3DMesh::PickTests): a
		// graveyard's graves up to its graves stage; every other object has status 0, so a temple heart's status
		// sub-mesh, a closed shell round the whole temple that the built temple does not draw, never stands in front
		// of the doorway like an invisible wall
		const auto* graveyard = std::as_const(registry).TryGet<const Graveyard>(entity);
		const uint32_t objectStatus = graveyard != nullptr ? graveyard->gravesStage : 0u;
		const auto& model = drawn.model;
		std::optional<float> t;
		if (pixelPick.has_value() && registry.AllOf<Tree>(entity))
		{
			if (const auto depth = TreeUnderPixel(*l3d, pixelPick->viewProjection * model, *pixelPick); depth.has_value())
			{
				// the depth back to the ray; a hit not ahead of the ray's start does not count, as with the triangles
				t = ecs::hand_pixel_pick::AlongRay(*depth, pixelPick->startDepth, pixelPick->depthPerUnit);
			}
		}
		else if (screenView.has_value())
		{
			// its drawn triangles on the screen, an animated one's in the pose it is drawn with (the renderer's: the
			// drawn pose when it fits the mesh's bones); the depth back to the ray, as a tree's
			std::span<const glm::mat4> pose;
			if (const auto* animation = std::as_const(registry).TryGet<const SkeletalAnimation>(entity);
			    animation != nullptr && !ecs::PoseBones(*animation).empty() && l3d->IsBoned())
			{
				const auto& drawnPose = ecs::DrawnPose(*animation);
				if (graphics::pose_fit::PoseFits(drawnPose.size(), l3d->GetHighestSkinnedBone()))
				{
					pose = drawnPose;
				}
			}
			if (const auto depth = MeshUnderPixel(*l3d, model, *screenView, objectStatus, pose); depth.has_value())
			{
				t = ecs::hand_pixel_pick::AlongRay(*depth, pixelPick->startDepth, pixelPick->depthPerUnit);
			}
		}
		else
		{
			// (openblack) with no camera to draw for, the line through the world
			t = l3d->RayIntersect(localOrigin, localDir, &localNormal, objectStatus);
		}
		note(entity,
		     !t           ? PickVerdict::TriangleMiss
		     : *t < bestT ? PickVerdict::Hit
		                  : PickVerdict::HitNotNearer,
		     t.value_or(0.0f));
		if (t && *t < bestT)
		{
			bestT = *t;
			const auto lo = position + transform.rotation * (transform.scale * box.minima);
			const auto hi = position + transform.rotation * (transform.scale * box.maxima);
			// the normal back to the world: rotation x (n / scale), the inverse transpose of R S
			const auto worldNormal = rotation * (localNormal / transform.scale);
			// the pick only takes the cursor; the hand is placed by its own test of the mesh along the same ray, which
			// the picking system serves with the same matrix (ecs::hand_mesh_model::Feel)
			best = CursorHit {entity,
			                  *t,
			                  glm::min(lo, hi),
			                  glm::max(lo, hi),
			                  glm::length(worldNormal) > 0.0f ? glm::normalize(worldNormal) : glm::vec3(0.0f, 1.0f, 0.0f),
			                  true,
			                  Locator::pickingSystem::value().FeelModel(entity, origin, dir)};
			refreshStorages();
		}
	};
	// the grid's things that the walk would test, in the walk's order: the view of the two storages walks the
	// smaller one (the first on a tie), from its last thing to its first; made in the verify mode too, to be compared
	// with the walk's
	const auto* transforms = registry.StorageIfAny<Transform>();
	const auto* meshStorage = registry.StorageIfAny<Mesh>();
	const bool gridPath = gridOn && transforms != nullptr && meshStorage != nullptr;
	_pickWalkKept.clear();
	{
		if (gridPath)
		{
			const auto* walked = meshStorage->size() < transforms->size() ? meshStorage : transforms;
			{
				// only the things the first test keeps need the walk's order: the others it drops, with nothing else
				// done, so they are left out here by the same test, on the circles the grid filed them with (the
				// circles as they are now: every thing moved since the last pick was filed again at its start), and
				// for a thing in the grid's list on its circle as the walk works it out now
				const Profiler::TimedSection timedOrder(Profiler::Timed::HandPickGridOrder);
				// (the mesh's facts kept for the next thing of the same model, as the walk keeps them)
				const MeshFacts* listFacts = nullptr;
				entt::id_type listMeshId = 0;
				const auto circleNow = [&](entt::entity entity) -> std::optional<std::pair<glm::vec2, float>> {
					const auto& transform = registry.Get<const Transform>(entity);
					const auto meshId = registry.Get<const Mesh>(entity).id;
					if (listFacts == nullptr || meshId != listMeshId)
					{
						listFacts = &factsOf(meshId);
						listMeshId = meshId;
					}
					const auto& facts = *listFacts;
					if (facts.mesh == nullptr || facts.box.minima.x > facts.box.maxima.x)
					{
						return std::nullopt;
					}
					refreshStorages();
					const auto offset = transform.rotation * (transform.scale * facts.centre);
					const float radius = 0.5f * glm::length(transform.scale * facts.size);
					const glm::vec3 placedAt = lastDrawnStorage != nullptr && lastDrawnStorage->contains(entity)
					                               ? lastPlacedAt(entity)
					                               : transform.position;
					return std::make_pair(glm::vec2(placedAt.x + offset.x, placedAt.z + offset.z), radius);
				};
				_pickKept.clear();
				uint64_t listCircles = 0;
				for (const auto entity : _pickCandidates)
				{
					const auto filed = _pickGrid.Filed(entity);
					if (!filed.has_value() || !transforms->contains(entity) || !meshStorage->contains(entity))
					{
						continue;
					}
					if (filed->linear)
					{
						++listCircles;
						if (const auto now = circleNow(entity);
						    !now.has_value() || hand_pick::MissesFromAbove(originXZ, dirXZ, now->first, now->second))
						{
							continue;
						}
					}
					else if (hand_pick::MissesFromAbove(originXZ, dirXZ, filed->centreXZ, filed->radius))
					{
						continue;
					}
					_pickKept.emplace_back(static_cast<uint32_t>(walked->index(entity)), entity);
				}
				// the walk goes from the storage's last thing to its first
				std::ranges::sort(_pickKept, [](const auto& a, const auto& b) { return a.first > b.first; });
				if (Locator::profiler::has_value())
				{
					Locator::profiler::value().CountPickGrid(_pickCandidates.size(), listCircles, _pickKept.size());
				}
			}
		}
	}
	if (gridPath && !k_PickGridVerify)
	{
		const Profiler::TimedSection timedWalk(Profiler::Timed::HandPickWalk);
		for (const auto& [index, entity] : _pickKept)
		{
			testOne(entity, registry.Get<const Transform>(entity), registry.Get<const Mesh>(entity));
		}
	}
	else
	{
		const Profiler::TimedSection timedWalk(Profiler::Timed::HandPickWalk);
		registry.Each<const Transform, const Mesh>(testOne);
	}
	// (debug) the grid's way and the walk's: the things the first test kept, in the order they were tested. The same
	// list, tested by the same tests in the same order, gives the same pick; the first place they part is told, with
	// what the walk picked
	if (gridPath && k_PickGridVerify)
	{
		const auto gridCount = _pickKept.size();
		const auto walkCount = _pickWalkKept.size();
		size_t at = 0;
		while (at < gridCount && at < walkCount && _pickKept[at].second == _pickWalkKept[at])
		{
			++at;
		}
		const bool parted = at != gridCount || at != walkCount;
		++_pickVerifyCompared;
		_pickVerifyPartings += parted ? 1 : 0;
		// that the verify ran: a line at the first pick compared and every thousandth
		if (_pickVerifyCompared == 1 || _pickVerifyCompared % 1000 == 0)
		{
			if (auto logger = spdlog::get("game"); logger != nullptr)
			{
				SPDLOG_LOGGER_INFO(logger, "Pick grid verify: {} picks compared, {} partings", _pickVerifyCompared,
				                   _pickVerifyPartings);
			}
		}
		if (parted)
		{
			if (auto logger = spdlog::get("game"); logger != nullptr)
			{
				const auto picked = best.has_value() ? static_cast<int64_t>(entt::to_integral(best->entity)) : -1;
				const auto gridAt = at < gridCount ? static_cast<int64_t>(entt::to_integral(_pickKept[at].second)) : -1;
				const auto walkAt = at < walkCount ? static_cast<int64_t>(entt::to_integral(_pickWalkKept[at])) : -1;
				SPDLOG_LOGGER_INFO(logger,
				                   "Pick grid: the grid's way parts from the walk's at its kept thing {} of {} (the walk's "
				                   "{}): grid {}, walk {}; the walk picked {}",
				                   at, gridCount, walkCount, gridAt, walkAt, picked);
			}
		}
	}
	// A temple's entrance has a mesh of its own (Entrance.l3d at its heart's point, turned as the heart, scale 1) that
	// is never drawn: once the temple is fully built the heart's draw collides it with exact triangles, as any drawn
	// object, so a click on the doorway finds the entrance. Its 3D object stands on the land as the flattening under
	// the temple left it. Its triangles are the doorway's own triangles in the temple's mesh: the heart's draw
	// collides the entrance before the heart itself, and only a nearer object takes the cursor, so on a tie the
	// entrance keeps it
	if (const auto entranceMesh = meshes.Handle(k_EntranceMesh.value()); entranceMesh)
	{
		const auto box = entranceMesh->GetBoundingBox();
		registry.Each<const CitadelEntrance, const Transform>(
		    [&](entt::entity entrance, const CitadelEntrance&, const Transform& transform) {
			    if (!worship::citadel::EntranceCollides(entrance) || skip(entrance))
			    {
				    return;
			    }
			    const glm::vec3 position = ecs::hand_mesh_model::EntrancePosition(transform, ground);
			    const auto toLocal = glm::inverse(transform.rotation);
			    const auto localOrigin = (toLocal * (origin - position)) / transform.scale;
			    const auto localDir = (toLocal * dir) / transform.scale;
			    glm::vec3 localNormal(0.0f, 1.0f, 0.0f);
			    // the doorway's triangles on the screen, as the heart's draw collides them; with no camera the line
			    std::optional<float> t;
			    if (screenView.has_value())
			    {
				    if (const auto depth = MeshUnderPixel(
				            *entranceMesh, ecs::hand_mesh_model::EntranceModel(transform, position), *screenView, 0u);
				        depth.has_value())
				    {
					    t = ecs::hand_pixel_pick::AlongRay(*depth, pixelPick->startDepth, pixelPick->depthPerUnit);
				    }
			    }
			    else
			    {
				    t = entranceMesh->RayIntersect(localOrigin, localDir, &localNormal);
			    }
			    note(entrance,
			         !t           ? PickVerdict::TriangleMiss
			         : *t > bestT ? PickVerdict::HitNotNearer
			                      : PickVerdict::Hit,
			         t.value_or(0.0f));
			    if (!t || *t > bestT)
			    {
				    return;
			    }
			    bestT = *t;
			    const auto lo = position + transform.rotation * (transform.scale * box.minima);
			    const auto hi = position + transform.rotation * (transform.scale * box.maxima);
			    const auto worldNormal = transform.rotation * (localNormal / transform.scale);
			    best = CursorHit {entrance,
			                      *t,
			                      glm::min(lo, hi),
			                      glm::max(lo, hi),
			                      glm::length(worldNormal) > 0.0f ? glm::normalize(worldNormal) : glm::vec3(0.0f, 1.0f, 0.0f),
			                      true,
			                      Locator::pickingSystem::value().FeelModel(entrance, origin, dir)};
		    });
	}
	// An invisible draw collision's hit `t` along the ray (none for a miss): the nearer hit takes the cursor.
	// feelsOwnModel: the hand placed by its own test of the object's model (ecs::hand_pick::SpherePickFeelsOwnModel)
	const auto takeSphere = [&](entt::entity entity, const glm::vec3& centre, float radius, std::optional<float> t,
	                            bool feelsOwnModel) {
		note(entity,
		     !t            ? PickVerdict::InvisibleSphereMiss
		     : *t >= bestT ? PickVerdict::HitNotNearer
		                   : PickVerdict::SphereHit,
		     t.value_or(0.0f));
		if (k_PickTrace)
		{
			// (debug) the sphere's own test: its centre's depth and how far from the centre the ray passes there
			const float depth = glm::dot(centre - origin, forward);
			const float along = glm::dot(dir, forward);
			const float pass = along > 0.0f ? glm::distance(origin + dir * (depth / along), centre) : -1.0f;
			_tracePick.back().sphere = PickTraceSphere {.centre = centre, .radius = radius, .depth = depth, .pass = pass};
		}
		if (!t || *t >= bestT)
		{
			return;
		}
		bestT = *t;
		best = CursorHit {entity,
		                  *t,
		                  centre - glm::vec3(radius),
		                  centre + glm::vec3(radius),
		                  glm::vec3(0.0f, 1.0f, 0.0f),
		                  feelsOwnModel,
		                  feelsOwnModel ? Locator::pickingSystem::value().FeelModel(entity, origin, dir) : std::nullopt};
	};
	// The camera an invisible draw collision is tested on the screen with, as the game keeps it for the frame, at the
	// pixel every other draw collision is tested at; none without the camera's screen
	std::optional<ecs::hand_pick::CollisionScreen> collisionScreen;
	if (pixelPick.has_value() && Locator::camera::has_value())
	{
		const auto& camera = Locator::camera::value();
		const auto matrices = graphics::billboard::CameraFrame::From(camera).clipMatrices;
		const auto cameraToWorld = affine::Inverse(matrices.worldToCamera);
		collisionScreen = ecs::hand_pick::CollisionScreen {
		    .worldToClipping = matrices.worldToClipping,
		    .cameraUp = glm::vec3(cameraToWorld.m[3], cameraToWorld.m[4], cameraToWorld.m[5]),
		    .nearClip = camera.GetPixelNearClip(),
		    .size = glm::ivec2(pixelPick->screen.halfSize * 2.0f),
		    .mouse = glm::ivec2(pixelPick->pixel),
		};
	}
	// An invisible draw collision tested on the screen as the game tests it (hand_pick::InvisibleDrawCollision): the
	// mouse inside the circle round the centre's pixel, the centre's depth turned into a distance along the ray as a
	// mesh's is, so it competes with the meshes as the original's depths do
	const auto screenSphere = [&](entt::entity entity, const glm::vec3& centre, float radius, bool feelsOwnModel = false) {
		std::optional<float> t;
		if (collisionScreen.has_value())
		{
			if (const auto depth = ecs::hand_pick::InvisibleDrawCollision(*collisionScreen, centre, radius); depth.has_value())
			{
				t = ecs::hand_pixel_pick::AlongRay(*depth, pixelPick->startDepth, pixelPick->depthPerUnit);
			}
		}
		takeSphere(entity, centre, radius, t, feelsOwnModel);
	};
	// A spell icon's seed graphic, drawn over the icon, sends an invisible draw collision for the icon, tested on the
	// screen: its mesh draws with no collision of its own. (approximate) every icon drawn as built is tested, not only
	// the ones the game draws on screen
	registry.Each<const SpellIcon>([&](entt::entity icon, const SpellIcon& spellIcon) {
		const auto graphic = spellIcon.graphic;
		if (graphic == entt::null || !registry.Valid(graphic) || registry.AnyOf<NotDrawn>(icon) ||
		    registry.AnyOf<NotDrawn>(graphic) || skip(icon))
		{
			return;
		}
		const auto* seedGraphic = registry.TryGet<const SpellSeedGraphic>(graphic);
		if (seedGraphic == nullptr)
		{
			return;
		}
		std::optional<glm::vec3> boxCentre;
		if (const auto* graphicMesh = registry.TryGet<const Mesh>(graphic); graphicMesh != nullptr)
		{
			if (const auto l3d = meshes.Handle(graphicMesh->id); l3d)
			{
				boxCentre = l3d->GetBoundingBox().Center();
			}
		}
		const auto sphere = ecs::hand_pick::SpellGraphicSphere(seedGraphic->meshPosition, boxCentre, seedGraphic->scale);
		screenSphere(icon, sphere.centre, sphere.radius);
	});
	// An opened reward chest draws its town's new miracle above it selectable, with the chest as its object: the seed
	// graphic's sphere, tested on the screen, takes the click for the chest
	registry.Each<const Reward>([&](entt::entity chest, const Reward& reward) {
		const auto graphic = reward.townSeed;
		if (graphic == entt::null || !registry.Valid(graphic) || registry.AnyOf<NotDrawn>(chest) ||
		    registry.AnyOf<NotDrawn>(graphic) || skip(chest))
		{
			return;
		}
		const auto* seedGraphic = registry.TryGet<const SpellSeedGraphic>(graphic);
		if (seedGraphic == nullptr)
		{
			return;
		}
		std::optional<glm::vec3> boxCentre;
		if (const auto* graphicMesh = registry.TryGet<const Mesh>(graphic); graphicMesh != nullptr)
		{
			if (const auto l3d = meshes.Handle(graphicMesh->id); l3d)
			{
				boxCentre = l3d->GetBoundingBox().Center();
			}
		}
		if (const auto sphere = ecs::hand_pick::OpenedChestSeedSphere(reward.state == Reward::State::Opened,
		                                                              seedGraphic->meshPosition, boxCentre, seedGraphic->scale))
		{
			screenSphere(chest, sphere->centre, sphere->radius);
		}
	});
	// A one-shot orb's seed graphic sends the same invisible draw collision for its orb, after the orb's bubble is drawn
	// on the screen, tested on the screen. (approximate) as the icons': every orb drawn is tested, its graphic's point is
	// its mesh point
	registry.Each<const OneOffSpellSeed>([&](entt::entity orb, const OneOffSpellSeed& oneOff) {
		const auto graphic = oneOff.graphic;
		if (graphic == entt::null || !registry.Valid(graphic) || registry.AnyOf<NotDrawn>(orb) ||
		    registry.AnyOf<NotDrawn>(graphic) || skip(orb))
		{
			return;
		}
		const auto* seedGraphic = registry.TryGet<const SpellSeedGraphic>(graphic);
		if (seedGraphic == nullptr)
		{
			return;
		}
		std::optional<glm::vec3> boxCentre;
		if (const auto* graphicMesh = registry.TryGet<const Mesh>(graphic); graphicMesh != nullptr)
		{
			if (const auto l3d = meshes.Handle(graphicMesh->id); l3d)
			{
				boxCentre = l3d->GetBoundingBox().Center();
			}
		}
		const auto sphere = ecs::hand_pick::SpellGraphicSphere(seedGraphic->meshPosition, boxCentre, seedGraphic->scale);
		screenSphere(orb, sphere.centre, sphere.radius,
		             ecs::hand_pick::SpherePickFeelsOwnModel(registry.AllOf<Mesh>(orb), registry.AllOf<SpellIcon>(orb)));
	});
	// a scroll the last frame drew sends its click sphere, tested on the screen
	for (const auto& click : ecs::script_highlight::DrawnClickSpheres())
	{
		if (!skip(click.highlight) && registry.Valid(click.highlight))
		{
			screenSphere(click.highlight, click.centre, click.radius);
		}
	}
	// A teleport stone has no mesh; while its spell still has a seed it sends an invisible draw collision of radius 3
	// at (x, altitude + y, z) every frame, tested on the screen
	if (collisionScreen.has_value())
	{
		for (const auto stone : magic::teleport::HandCollisionStones())
		{
			if (skip(stone) || !registry.AllOf<Transform>(stone))
			{
				continue;
			}
			screenSphere(stone, magic::ToWorld(magic::teleport::MapPositionOf(stone)), magic::teleport::k_HandCollisionRadius);
		}
	}
	// A vortex between the lands, which the object list draws every frame it is available, sends an invisible draw
	// collision at its point of seven tenths of its radius across the land (its cylinder's, never drawn), tested on the
	// screen. Not inside the temple, where the land's objects are not drawn
	if (!(Locator::temple::has_value() && Locator::temple::value().Active()))
	{
		registry.Each<const LandscapeVortex>([&](entt::entity vortex, const LandscapeVortex& landscapeVortex) {
			if (skip(vortex))
			{
				return;
			}
			const auto sphere = ecs::hand_pick::VortexSphere(landscapeVortex.position, ecs::object::Get2DRadius(vortex));
			screenSphere(vortex, sphere.centre, sphere.radius);
		});
	}
	// A miracle dispenser drawn (not a building site at nothing built) sends an invisible draw collision for itself
	// round the bubble it floats, before its building is drawn, tested on the screen: the sphere and the building take
	// the same dispenser. (approximate) every dispenser drawn as built is tested, not only the ones the game draws on
	// screen
	registry.Each<const SpellDispenser>([&](entt::entity dispenser, const SpellDispenser&) {
		if (skip(dispenser) || registry.AnyOf<NotDrawn>(dispenser) || !registry.AllOf<Transform>(dispenser) ||
		    (ecs::abodes::IsDrawBuilding(dispenser) && !(ecs::abodes::GetPercentForDrawBuilding(dispenser) > 0.0f)))
		{
			return;
		}
		const auto sphere =
		    ecs::hand_pick::DispenserSphere(map_coords::ToWorld(ecs::object::MapCoordsOf(dispenser)),
		                                    ecs::object::GetHeight(dispenser), ecs::object::Get2DRadius(dispenser));
		screenSphere(
		    dispenser, sphere.centre, sphere.radius,
		    ecs::hand_pick::SpherePickFeelsOwnModel(registry.AllOf<Mesh>(dispenser), registry.AllOf<SpellIcon>(dispenser)));
	});
	// A temple's leash post the frame shows sends an invisible draw collision of radius 1 at its point, read again each
	// frame, tested on the screen; the local player's picked post sends none while the hand is hidden. Not inside the
	// temple, where the land and its temples are not drawn
	if (Locator::leashSystem::has_value() && !(Locator::temple::has_value() && Locator::temple::value().Active()))
	{
		const auto hand = _hands[static_cast<size_t>(Side::Left)];
		const bool handHidden = registry.Valid(hand) && registry.AllOf<NotDrawn>(hand);
		for (const auto& post :
		     worship::temple_leash::HandPosts(Locator::leashSystem::value(), creature::LocalPlayer(), handHidden))
		{
			if (!skip(post.post))
			{
				screenSphere(post.post, post.point, worship::leash_posts::k_HandCollisionRadius);
			}
		}
	}
	// Every magic fireball the hand can see sends an invisible draw collision at its atom's drawn position, with its
	// atom's scale as the radius, whoever's it is (the spells' draw, every frame), tested on the screen. Not inside the
	// temple, where the spells are not drawn
	if (!(Locator::temple::has_value() && Locator::temple::value().Active()) && Locator::magicSystem::has_value())
	{
		for (const auto ball : magic::fireball::All())
		{
			if (skip(ball))
			{
				continue;
			}
			if (const auto* fireBall = std::as_const(registry).TryGet<const MagicFireBall>(ball);
			    fireBall != nullptr && fireBall->handTarget.has_value())
			{
				screenSphere(ball, *fireBall->handTarget, fireBall->radius);
			}
		}
	}
	// A creature by its drawn, posed skin, triangle by triangle, as the original collides a drawn creature
	// (CreatureHandSystem::CreatureAlong); the nearest object still wins. Its box is its height round its feet
	if (Locator::creatureHandSystem::has_value())
	{
		if (const auto hit = Locator::creatureHandSystem::value().CreatureAlong(origin, dir);
		    hit.has_value() && !skip(hit->creature) && hit->distance < bestT)
		{
			const auto& creatures = std::as_const(registry);
			const auto* transform = creatures.TryGet<const Transform>(hit->creature);
			if (creatures.AllOf<Creature>(hit->creature) && transform != nullptr)
			{
				// its height is the size it is drawn at's, as object::GetHeight gives it (the pen's in its pen)
				const float height =
				    creature_feedback::k_HeightAtSizeOne * ecs::creature_pose::DrawnSize(creatures, hit->creature);
				note(hit->creature, PickVerdict::SphereHit, hit->distance);
				bestT = hit->distance;
				best = CursorHit {hit->creature, hit->distance, transform->position - glm::vec3(height, 0.0f, height),
				                  transform->position + glm::vec3(height, height, height)};
				// the hand is placed by its own test of the skin as it is drawn, as on any object's mesh: its point and
				// its face's normal turned away from the eye, which the hand's up leans back from. (openblack) a creature
				// whose mesh is not loaded is met at the pick's distance
				if (const auto skin = ecs::creature_skin::DrawnSkin(creatures, hit->creature); !skin.empty())
				{
					best->meshTested = true;
					if (const auto feel = ecs::creature_skin::HandFeel(skin, origin, dir); feel.has_value())
					{
						best->normal = feel->normal;
						best->surface =
						    screen_pick::MeshHit {.point = feel->point, .normal = feel->normal, .distance = feel->distance};
					}
				}
			}
		}
	}
	// (debug) what the pick took and its view depth, for the debug bar
	_pickReadout = best.has_value() && pixelPick.has_value()
	                   ? std::optional(PickReadout {.object = best->entity,
	                                                .viewDepth = pixelPick->startDepth + best->t * pixelPick->depthPerUnit})
	                   : std::nullopt;
	return best;
}

std::optional<glm::vec3> HandSystem::ResolveCursorPoint(const glm::vec3& origin, const glm::vec3& direction,
                                                        CursorLand cursorLand, bool gripping,
                                                        [[maybe_unused]] std::chrono::microseconds dt) noexcept
{
	_cursorObject.reset();
	_collidePoint.reset(); // the interface clears the collide point every frame
	auto mouseDir = glm::normalize(direction);
	// the line a press in the fight looks along
	_cursorRayOrigin = origin;
	_cursorRayDirection = mouseDir;
	// OPENBLACK_TEST_CAST_PATH: during the test press the hand is dragged along a line (HandSpellSeed.cpp)
	if (const auto path = TestCastPathPoint(); path)
	{
		cursorLand.hand = *path;
		cursorLand.interface = *path;
		cursorLand.nearPoint = *path;
		mouseDir = glm::normalize(*path - origin);
	}
	_mouseRayOrigin = origin;
	_mouseRayDirection = mouseDir;
	_cursorNearPoint = cursorLand.nearPoint;
	_lastCursorPixel = std::exchange(_cursorPixel, input::GameCursorRef());
	// the hand goes by its own land under the cursor, and the interface weighs the objects against its own
	const auto& handLand = cursorLand.hand;
	const auto& land = cursorLand.interface;
	_cursorLand = land;
	const std::optional<float> landDistance = land ? std::optional(glm::distance(origin, *land)) : std::nullopt;
	auto& registry = Locator::entitiesRegistry::value();

	// The hand's land point and its view distance: the land found under the cursor, else, holding with its spring on,
	// the point its reach along the mouse ray, else where the hand was last placed. The empty hand (normal state, the
	// hand size subtracted) stops 3.2 x handScale x Size1 short of it, not over the sea (land y < 0.1); every branch is
	// clamped to [2, the hand's reach]. (inferred) Size1 is 1 for the hand
	const auto landPointOf = [&](bool subtractHand) {
		return hand_land_point::HandLandPoint(
		    {.eye = origin,
		     .nearPoint = cursorLand.nearPoint,
		     .hitXZ = handLand ? std::optional(glm::vec2(handLand->x, handLand->z)) : std::nullopt,
		     .handPosition = _smoothedPosition.value_or(hand_land_point::k_HandStartPosition),
		     .holdingWithSpring = _renderHandState == 4 && _springActive,
		     .subtractHand = subtractHand,
		     .handScale = _handScale,
		     .handSize = 1.0f,
		     .reach = _handReach},
		    [height = handLand ? handLand->y : 0.0f](glm::vec2) { return height; });
	};
	if (gripping && _renderHandState != hand_state::k_Normal)
	{
		// The camera states place the hand themselves; entering the normal state resets the zoomer afterwards. Their
		// update finds the hand's land point too (the cursor's ground point), unshortened. The normal state, where the
		// camera has let go of the land the interface still grips, places the hand as it always does
		const auto cameraLand = landPointOf(false);
		_cursorLandPoint = cameraLand.point;
		_cursorLandViewDistance = cameraLand.viewDistance;
		return handLand;
	}
	// Holding, the hand first takes its scale from its unshortened distance, and keeps its size off the land only for
	// a spell seed not yet ready or while a creature is offered what it holds (or reaches for it), as the giving left
	// it last frame
	_takePointDistance.reset();
	if (RenderHeld() && !Tugged())
	{
		// while a creature is offered what the hand holds (more than 300 ms of the offer left) or reaches for it, the
		// scale comes from the distance to where the creature's hand takes it, turned to face the eye
		std::optional<glm::vec3> takePoint;
		if (_giving.offeredTo != entt::null && Locator::creatureObjectActionSystem::has_value())
		{
			takePoint = Locator::creatureObjectActionSystem::value().TakePoint(_giving.offeredTo, origin);
		}
		_takePointDistance = hand_place::TakePointViewDistance(origin, takePoint, _giving.offer.ms, _giving.Reaching());
		const float viewDistance = _takePointDistance.value_or(landPointOf(false).viewDistance);
		_handScale = hand_land_point::ScaleForViewDistance(viewDistance, _handReach);
		_viewDistance = hand_land_point::ClampedViewDistance(viewDistance, _handReach);
	}
	_handSizeSubtracted = hand_place::SubtractsHandSize(Tugged().has_value(), RenderHeld().has_value(), _holdType,
	                                                    _giving.offeredTo != entt::null);
	const auto handLandPoint = landPointOf(_handSizeSubtracted);
	_cursorLandPoint = handLandPoint.point;
	_cursorRayPoint = hand_land_point::AlongMouseRay(origin, cursorLand.nearPoint, handLandPoint.viewDistance);

	// While holding, the object ray aims at the land point under the mouse raised by the aim height
	// (hold height * 0.6).
	const bool holding = RenderHeld() || Tugged();
	float raise = 0.0f;
	if (holding)
	{
		const float lowering = magic::hand_hold::SeedHang(_holdType, _loweringMultiplier, _heldHeight);
		const float base = magic::hand_hold::HoldLift(_holdType, lowering, _handScale);
		const float h = hand_place::HoldHeight(base, _rooted, _heldHeight);
		raise = hand_grab::CursorRaise(h);
	}
	const auto dir =
	    hand_feel::FeelDirection(origin, mouseDir, holding ? std::optional(handLandPoint.point) : std::nullopt, raise);

	// The land pick counts 2.3 further than it is, both compared by their depth in front of the camera; when the land
	// is still nearer than the object, the object is kept only if the land point lies inside its XZ bounding-box
	// footprint.
	auto hit = PickObjectAlongRay(origin, dir);
	const auto landBefore = [&]() {
		if (!Locator::camera::has_value())
		{
			return *landDistance + hand_cursor_depth::k_LandMargin < hit->t;
		}
		const auto forward = glm::normalize(Locator::camera::value().GetForward());
		return hand_cursor_depth::LandBeforeObject(hand_cursor_depth::ViewDepth(*land - origin, forward),
		                                           hand_cursor_depth::ViewDepth(dir * hit->t, forward));
	};
	// (debug, OPENBLACK_HAND_TRACE) the land test, kept for the press trace only
	static const bool k_PickTrace = debug_env::HandTrace();
	if (k_PickTrace)
	{
		_tracePickLogged = false;
		_tracePickLand = {
		    .picked = hit ? std::optional(hit->entity) : std::nullopt, .t = hit ? hit->t : 0.0f, .landDistance = landDistance};
	}
	if (hit && landDistance && landBefore())
	{
		const auto& l = *land;
		const bool outside = l.x < hit->boxMin.x || l.x > hit->boxMax.x || l.z < hit->boxMin.z || l.z > hit->boxMax.z;
		if (k_PickTrace)
		{
			_tracePickLand.landBefore = true;
			_tracePickLand.insideFootprint = !outside;
		}
		if (outside)
		{
			hit.reset();
		}
	}
	if (k_PickTrace)
	{
		_tracePickLand.kept = hit.has_value();
	}

	// The interface collide's pending distances (the object's and the land's), for the screen object's
	// arbitration (HandSystem::Update)
	_cursorObjectDistance = hit ? std::optional(hit->t) : std::nullopt;
	_cursorLandDistance = landDistance;
	static const debug_env::Variable k_HandTrace("OPENBLACK_HAND_TRACE");
	if (_tug && debug_env::TraceLogs(k_HandTrace.Get() != nullptr, "game"))
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "Cursor trace: hit {} t {:.2f} land {:.2f} zoomer {:.2f}",
		                   hit ? static_cast<int>(hit->entity) : -1, hit ? hit->t : -1.0f, landDistance.value_or(-1.0f),
		                   _handDistance.value);
	}
	std::optional<glm::vec3> pos = handLandPoint.point;
	_feelUp.reset();
	// A SpellIcon under the hand (openblack's ray hits its SpellSeedGraphic): the point is its MapCoords and altitude,
	// and the depth target is |camera - point| - 3.2 x the hand size; the empty hand's clip is Ccan_pickup (handclip),
	// and the up is the land normal: _feelUp stays reset
	float depthOffset = 0.0f;
	std::optional<entt::entity> icon;
	if (hit)
	{
		if (registry.AllOf<SpellIcon>(hit->entity))
		{
			icon = hit->entity;
		}
		else if (registry.AllOf<SpellSeedGraphic>(hit->entity))
		{
			registry.Each<const SpellIcon>([&](entt::entity owner, const SpellIcon& spellIcon) {
				if (spellIcon.graphic == hit->entity && ecs::IsAvailable(owner))
				{
					icon = owner;
				}
			});
		}
	}
	if (icon)
	{
		_cursorObject = *icon;
		pos = registry.Get<const Transform>(*icon).position;
		depthOffset = hand_place::k_IconDepthOffset;
	}
	else if (hit)
	{
		_cursorObject = hit->entity;
		const auto& transform = registry.Get<const Transform>(hit->entity);
		// Kept as openblack has it: a villager or an animal is hovered before, and every other model, a boned one too,
		// is felt by its mesh
		if (hand_feel::FeelOf({.living = registry.AnyOf<Villager, Animal>(hit->entity)}) == hand_feel::Feel::AtPosition)
		{
			// Living (not a creature): hover just in front of it, at the distance of its centre minus its 2D radius,
			// then corrected for the height difference along the felt direction, on the line through the cursor's near
			// point
			pos = hand_feel::RestAtPosition(origin, cursorLand.nearPoint, dir, transform.position,
			                                ecs::object::Get2DRadius(hit->entity));
		}
		else
		{
			// Mesh intersection: the surface point of the hand's own test of the mesh; while holding, the same depth on
			// the mouse ray, pulled towards the camera by half the held object's 2D radius so that it does not sink into
			// the surface. When that test crosses none of the object's triangles the land point stays
			// A hit with no mesh of its own (a teleport stone) is met at the pick's own distance
			if (!hit->meshTested || hit->surface.has_value())
			{
				const auto hitPoint = hit->meshTested ? hit->surface->point : origin + dir * hit->t;
				const auto faceNormal = hit->meshTested ? hit->surface->normal : hit->normal;
				// the held object's Get2DRadius x 0.5. (not ported) + the creature's push
				std::optional<hand_feel::Holding> holdingState;
				if (holding)
				{
					const auto held = RenderHeld();
					holdingState = hand_feel::Holding {.held = held && ecs::IsAvailable(*held)};
					if (holdingState->held)
					{
						holdingState->radius = ecs::object::Get2DRadius(*held);
					}
				}
				// the up target 0.25 d - n + (0, 0.5, 0), d = norm(camera - hit), when the hand feels the object's mesh:
				// every object but trees, dead trees, totem statues, landscape vortices, spell seeds and map shields
				const bool feelsModel = hand_feel::StandsOffModel({.tree = registry.AllOf<Tree>(hit->entity),
				                                                   .deadTree = registry.AllOf<DeadTree>(hit->entity),
				                                                   .totemStatue = registry.AllOf<VillageTotem>(hit->entity),
				                                                   .spellSeed = registry.AllOf<SpellSeed>(hit->entity),
				                                                   .shield = registry.AllOf<MagicShield>(hit->entity)});
				const auto rest = hand_feel::RestOnModel(origin, mouseDir, dir, hitPoint, faceNormal, feelsModel, holdingState,
				                                         hit->meshTested ? std::nullopt : std::optional(hit->t));
				pos = rest.point;
				_feelUp = rest.up;
			}
		}
	}
	// while the player holds a press on the opponent's skin in a creature fight, the point the fight's sparkles last
	// drew there
	const auto fightPin =
	    Locator::creatureFightSystem::has_value() ? Locator::creatureFightSystem::value().HandPin() : std::nullopt;
	if (!icon && !hit)
	{
		// with nothing under the hand it aims at the point its view distance along the line from the eye through the
		// cursor's near-plane point, or at the fight's held point
		pos = fightPin.has_value() ? *fightPin
		                           : hand_land_point::AlongMouseRay(origin, cursorLand.nearPoint, handLandPoint.viewDistance);
	}
	if (!pos)
	{
		return std::nullopt;
	}
	// the collide point: the collided object's position (a spell icon's own, not its seed graphic's), else the land under
	// the cursor
	const auto collided = icon ? std::optional(*icon) : hit ? std::optional(hit->entity) : std::nullopt;
	_collidePoint = hand_place::CollidePointOf(
	    collided ? std::optional(registry.Get<const Transform>(*collided).position) : std::nullopt, land);
	// where the camera's edge turn stands the hand's up from: the point the hand aims at, and whether a thing is under it
	// (a landscape vortex or the held thing counts as none)
	_aimPoint = *pos;
	_aimOverThing = collided.has_value() && !registry.AllOf<LandscapeVortex>(*collided) && !(_held && *_held == *collided);

	// _handDistance: towards the distance of the surface, in 0.1 s when coming closer and 0.28 s when moving away, 2.0 s
	// while the holding hand has a creature to give what it holds to (the offer lasting) or the player's camera watches a
	// fight, unless it already comes closer fast; at least 1.
	// With a screen object under the hand and no leash (openblack has no leash) the target is the screen object's
	// depth
	const bool screenObject = _screenObject.has_value();
	const float pointDistance = glm::distance(origin, *pos);
	const float target = hand_place::HandDistanceTarget(screenObject, _screenObjectDepth, pointDistance, depthOffset);
	// the very first time the zoomer starts at 0; afterwards only the normal state's entry restarts it (PrepareState and
	// the land grip's end above). It is the state update's, so it
	// neither starts nor moves while the draw preparation is stopped (hidden, a box, the interface inactive): the hand is
	// not placed then, and the zoomer goes on from where it was once the preparation runs again. Only the normal, holding
	// and grain states' updates move it; a pile, field or fish farm that holds the hand in its interaction stops it too
	const bool lockedInInteraction = _pickSource && ecs::IsAvailable(*_pickSource);
	const bool skipped =
	    _preparationStopped || !StateMovesHandDistance(_renderHandState, RenderHeld().has_value(), lockedInInteraction);
	// the state update's time step: the camera's (the real frame time, or the game time while a hand demo plays back),
	// the real frame time inside the citadel, in whole milliseconds
	const auto handMs =
	    game_clock::IsInsideCitadel() ? game_clock::FrameRealMs() : game_clock::CameraFrameMs(hand_demo::IsPlaying());
	const float seconds = StateUpdateSeconds(handMs);
	const bool givingToCreature = _renderHandState == 4 && _giving.offer.Active() && _giving.offeredTo != entt::null;
	const auto* fightWatch =
	    Locator::camera::has_value() ? std::as_const(Locator::camera::value()).GetModel().GetFightWatch() : nullptr;
	const bool watchingFight = fightWatch != nullptr && fightWatch->IsWatchingFight();
	const auto advanced = AdvanceHandDistance({.zoomer = _handDistance, .started = _handDistanceStarted}, target, seconds,
	                                          skipped, givingToCreature || watchingFight);
	_handDistance = advanced.zoomer;
	_handDistanceStarted = advanced.started;
	// the fight's held point is where the hand goes, once: it is released as the hand is placed there, as the original's
	// placement releases it, so a frame that places no hand keeps it for the next
	if (fightPin.has_value())
	{
		// (readout) OPENBLACK_HAND_TRACE: the fight's held point the hand is placed at, and what was under the cursor
		if (debug_env::HandTrace())
		{
			SPDLOG_LOGGER_INFO(spdlog::get("game"),
			                   "Hand fight pin: the hand placed at the mark ({:.2f}, {:.2f}, {:.2f}), {} under "
			                   "the cursor",
			                   fightPin->x, fightPin->y, fightPin->z, collided ? static_cast<int>(*collided) : -1);
		}
		Locator::creatureFightSystem::value().ReleaseHandPin();
		return *fightPin;
	}
	// Never beyond the hand's view distance
	const float distance = std::min(_handDistance.value, handLandPoint.viewDistance);
	return origin + mouseDir * distance;
}

std::optional<entt::entity> HandSystem::FindObjectUnderHand() const noexcept
{
	const auto& registry = Locator::entitiesRegistry::value();
	// the action point, the map's corner when it is cleared (only the trace below reads it)
	const auto actionPoint = _interactionPoint.value_or(glm::vec3(0.0f));
	const glm::vec2 point(actionPoint.x, actionPoint.z);
	// The interaction object is the one under the cursor (SendObjectDrawCollision: exact triangle pick) when it can be
	// picked up. FindObjectNearMapCoord (+-5 units) is only a fallback for a click that hit nothing, and it
	// only takes an object nearer than the clicked point (it is not a hover reach).
	std::optional<entt::entity> best;
	auto cursorObject = _cursorObject;
	if (cursorObject && ecs::IsAvailable(*cursorObject) && registry.AllOf<SpellSeedGraphic>(*cursorObject))
	{
		// the seed inside an orb or over a spell icon is drawn by its owner (a SpellSeedGraphic is not an object):
		// (inferred) a ray that hits it points at its owner
		const auto graphic = *cursorObject;
		cursorObject.reset();
		registry.Each<const OneOffSpellSeed>([&](entt::entity owner, const OneOffSpellSeed& orb) {
			if (orb.graphic == graphic && ecs::IsAvailable(owner))
			{
				cursorObject = owner;
			}
		});
		registry.Each<const SpellIcon>([&](entt::entity owner, const SpellIcon& icon) {
			if (icon.graphic == graphic && ecs::IsAvailable(owner))
			{
				cursorObject = owner;
			}
		});
	}
	// On the action press the object under the cursor is grabbed when it is valid to place in the hand or valid to tap.
	// A one-shot orb is both; a spell icon of the player only taps; a magic fireball is always valid to tap.
	if (cursorObject && ecs::IsAvailable(*cursorObject) &&
	    (registry.AnyOf<Mobile, Tree, DeadTree, Pot, Field, BigForest, OneOffSpellSeed, MagicFireBall>(*cursorObject) ||
	     worship::InterfaceValidToTap(*cursorObject, PlayerNames::PLAYER_ONE) || RewardValidToTap(*cursorObject)) &&
	    _hands[0] != *cursorObject && _hands[1] != *cursorObject)
	{
		best = *cursorObject;
		// object_physics::RockValidForPlaceInHand: boulders with a 2D radius over 3.6 cannot be lifted, but they stay the
		// target of the action button when they can be tapped (the grab goes straight to Tap).
		if (object_physics::IsRockObject(*best) && !object_physics::RockValidForPlaceInHand(*best) &&
		    !object_physics::CanTapRock(*best))
		{
			best.reset();
		}
		// the bonfire is neither valid to place in the hand nor valid to tap, so it is never the target
		else if (object_physics::IsBonfire(*best))
		{
			best.reset();
		}
		// animal_ai::ValidForPlaceInHand: the species' playerCanPickUp
		else if (registry.AllOf<Animal>(*best) && !ecs::animal_ai::ValidForPlaceInHand(*best))
		{
			best.reset();
		}
		// a villager can be placed in the hand when IsReachable: not at home, not in a hand, not 236 GO_AND_HIDE; a
		// villager is never valid to tap, so an unreachable villager is not the target at all (a villager inside its abode)
		else if (registry.AllOf<Villager>(*best) && !ecs::villager::IsReachable(*best))
		{
			best.reset();
		}
	}
	// a spell seed out of the hand (drawn over its spell: a forest seed cast from an icon) or a teleport stone (its
	// invisible draw collision, valid through its seed) when valid to place in the hand
	if (!best && cursorObject && ecs::IsAvailable(*cursorObject) && SeedToPlaceInHand(*cursorObject) != entt::null &&
	    _hands[0] != *cursorObject && _hands[1] != *cursorObject)
	{
		best = *cursorObject;
	}
	static const debug_env::Variable k_HandTrace("OPENBLACK_HAND_TRACE");
	if (k_HandTrace.Get() != nullptr)
	{
		auto& frame = HandPlacementDebugHooksData().hoverTraceFrame;
		if (++frame % 60 == 0)
		{
			float nearest = std::numeric_limits<float>::max();
			int count = 0;
			registry.Each<const Transform, const Mobile>([&](entt::entity, const Transform& t, const Mobile&) {
				++count;
				nearest = std::min(nearest, glm::distance(point, glm::vec2(t.position.x, t.position.z)));
			});
			if (auto logger = spdlog::get("game"); logger != nullptr)
			{
				// the land under the cursor too, as the land pick found it before any object
				const auto land = _cursorLand.has_value()
				                      ? fmt::format("({:.2f},{:.2f},{:.2f})", _cursorLand->x, _cursorLand->y, _cursorLand->z)
				                      : std::string("none");
				SPDLOG_LOGGER_INFO(logger,
				                   "Hand trace: point ({:.1f},{:.1f}) mobiles={} nearest={:.2f} hovered={} held={} land {}",
				                   point.x, point.y, count, nearest, best.has_value(), _held.has_value(), land);
			}
		}
	}
	return best;
}
