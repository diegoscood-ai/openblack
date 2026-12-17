/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The hand's matrix as the original builds it and the up of the empty hand (the end of the hand's placement). Wiki:
// docs/wiki/hand/animation-and-placement.md#where-the-hand-is-placed.

#define LOCATOR_IMPLEMENTATIONS

#include <cmath>

#include <glm/geometric.hpp>
#include <spdlog/spdlog.h>

#include "3D/HandOrientation.h"
#include "3D/LandIslandInterface.h"
#include "3D/ObjectMatrix.h"
#include "Camera/Camera.h"
#include "Debug/DebugEnv.h"
#include "ECS/Components/SpellSeed.h"
#include "ECS/Components/Transform.h"
#include "ECS/Registry.h"
#include "EngineConfig.h"
#include "Hand/HandFeel.h"
#include "Hand/HandPlaceRules.h"
#include "HandSystem.h"
#include "HandSystemDetail.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Magic/HandHoldPose.h"
#include "Magic/MagicTables.h"

using namespace openblack;
using namespace openblack::ecs::components;
using namespace openblack::ecs::systems;

void HandSystem::UpdateHeading() noexcept
{
	// the heading H, the camera -> mouse ray's yaw rounded to a float, taken before drawing only when |ray.x| or
	// |ray.z| > 0.01
	if (std::abs(_mouseRayDirection.x) > hand_orientation::k_MinHeadingLean ||
	    std::abs(_mouseRayDirection.z) > hand_orientation::k_MinHeadingLean)
	{
		_handHeading = static_cast<float>(affine::GetYAngle(_mouseRayDirection));
	}
}

glm::mat3 HandSystem::HandMatrixRotation(glm::vec3 up) noexcept
{
	// from the heading H itself and the up as given (the scale and the left hand's mirrored X are the transform's)
	UpdateHeading();
	return hand_orientation::HandRotation(_handHeading, up);
}

glm::mat3 HandSystem::HeldThingAxes(glm::vec3 up, entt::entity thing) const noexcept
{
	// the frame from the heading H and the held up, times the hand's drawn size (minus it on the side of a mirrored,
	// right hand), then the hold's own turn and each axis made unit; the held thing's own scale is its transform's
	const bool mirrored = Locator::config::has_value() && Locator::config::value().rightHandedHand;
	const auto frame = magic::hand_hold::HeldFrame(_handHeading, up, magic::hand_hold::HeldFrameSize(_handScale), mirrored);
	// the hold's own turn: a seed's is its seed info's, anything else's none
	float yRotate = 0.0f;
	const auto& registry = Locator::entitiesRegistry::value();
	if (const auto* seed = registry.Valid(thing) ? registry.TryGet<const SpellSeed>(thing) : nullptr;
	    seed != nullptr && seed->seedType != SpellSeedType::None && Locator::infoConstants::has_value())
	{
		yRotate = magic::GetSpellSeedInfo(Locator::infoConstants::value(), seed->seedType).holdYRotate;
	}
	return magic::hand_hold::HeldAxes(frame, yRotate);
}

glm::vec3 HandSystem::UpdateNormalUp(float seconds, bool cameraState, bool turnAtRingCursor) noexcept
{
	// The end of the placement: over plain land the up is the land normal at the hand's last position (read before
	// that position's last write); over an object the hand feels, its up target (_feelUp, below), unless the hand is lower
	// over the land than half its size; hovering where the camera turns, towards the camera's focus (below).
	// Then the three per-axis Zoomers take the new target (in 0.4 s) only when the mouse's x changed this frame or the
	// roll is not 0 (0 in the normal hand state), and are updated every frame; the up is their value normalised
	const auto& transform = Locator::entitiesRegistry::value().Get<const Transform>(_hands[static_cast<size_t>(Side::Left)]);
	if (Locator::terrainSystem::has_value() && hand_place::TakesNewUpTarget(_mouse.x, _upMouseX))
	{
		_upMouseX = _mouse.x;
		const auto& terrain = Locator::terrainSystem::value();
		const glm::vec2 xz(transform.position.x, transform.position.z);
		// over an object the hand feels, its up target (_feelUp), unless the hand is lower over the land than half its
		// size (3.2 x the hand scale x 0.5): the land normal; normalised
		auto target = terrain.GetNormalAt(xz);
		const float aboveLand = transform.position.y - terrain.GetHeightAt(xz);
		if (!hand_feel::TurnsToLand(_feelUp.has_value(), true, aboveLand, 3.2f * _handScale) && glm::length(*_feelUp) > 0.0f)
		{
			target = glm::normalize(*_feelUp);
		}
		// hovering at the edge of the screen and showing that it turns the camera, the up stands towards the camera's
		// focus from the point the hand aims at, made a unit vector again. The pose is the one the cursor gives now, as
		// the original reads the camera's hints in the same step: the last frame's would stand the hand's up towards the
		// focus for good once the cursor leaves the edge in one move
		if (HoverPoseNow(cameraState) == hand_navigation_pose::Pose::Rotate && Locator::camera::has_value())
		{
			target = hand_orientation::NormaliseUp(
			    hand_navigation_pose::UpTowardsFocus(_cursorRayPoint, Locator::camera::value().GetDrawnFocus()));
		}
		// while the camera's edge turn keeps the cursor on its ring, the empty or holding hand's up stands towards the
		// camera's focus from the point it aims at, whatever is under it, made a unit vector again; only over a thing,
		// with the hand lower over the land than half its size, the land normal
		if (turnAtRingCursor && Locator::camera::has_value())
		{
			target = hand_feel::TurnsToLand(true, _aimOverThing, aboveLand, 3.2f * _handScale)
			             ? terrain.GetNormalAt(xz)
			             : hand_orientation::NormaliseUp(
			                   hand_navigation_pose::UpTowardsFocusAtRing(_aimPoint, Locator::camera::value().GetDrawnFocus()));
		}
		// (readout) OPENBLACK_HAND_TRACE: each new up target, what it was taken from
		if (debug_env::HandTrace())
		{
			const glm::vec3 felt = _feelUp.value_or(glm::vec3(0.0f));
			SPDLOG_LOGGER_INFO(
			    spdlog::get("game"),
			    "Hand up: new target ({:.3f}, {:.3f}, {:.3f}) at x {}, felt {} ({:.3f}, {:.3f}, {:.3f}), {:.2f} above "
			    "the land, half the hand {:.2f}",
			    target.x, target.y, target.z, _mouse.x, _feelUp.has_value(), felt.x, felt.y, felt.z, aboveLand,
			    3.2f * _handScale * 0.5f);
		}
		// the same as the three per-axis Zoomers with speed 0
		_up.SetDestinationWithTime(target, hand_orientation::k_UpEaseSeconds);
	}
	_up.Update(seconds);
	const auto value = _up.GetCurrentValue();
	_normalUp = hand_orientation::NormaliseUp(value);
	return _normalUp;
}
