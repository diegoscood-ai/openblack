/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureCameraModel.h"

#include <utility>

#include <glm/geometric.hpp>
#include <glm/gtx/vec_swizzle.hpp>
#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "Camera/CameraFrameTime.h"
#include "Camera/ScriptCamera.h"
#include "CameraZones.h"
#include "Debug/DebugEnv.h"
#include "ECS/Systems/CameraZoneSystemInterface.h"
#include "GameClock.h"
#include "Input/GameActionMapInterface.h"
#include "Input/InterfaceActive.h"
#include "Locator.h"
#include "Windowing/WindowingInterface.h"

namespace openblack
{

namespace
{
/// The camera's frame time, the one the script camera's follow moves on by: at most a tenth of a second, of the last
/// frame's ms as the camera's update reads them
float CameraFrameSeconds()
{
	return camera_frame::CappedSeconds(game_clock::CameraUpdateMs());
}
} // namespace

CreatureCameraModel::CreatureCameraModel(glm::vec3 cameraOrigin, glm::vec3 cameraFocus, glm::vec3 creature, float height,
                                         FrameSeconds frameSeconds)
    : _view(creature_follow::Start(cameraOrigin, cameraFocus, creature, height))
    , _focus(creature_follow::Focus(creature, height))
    , _frameSeconds(frameSeconds ? std::move(frameSeconds) : FrameSeconds(CameraFrameSeconds))
{
}

void CreatureCameraModel::SetTarget(glm::vec3 position, float height)
{
	_focus = creature_follow::Focus(position, height);
}

creature_follow::View CreatureCameraModel::PlacedView() const
{
	auto view = _view;
	view.yaw = script_camera::FollowHeading(_view.yaw, _style.behind, _wallHugAngle);
	return view;
}

void CreatureCameraModel::ClearView(glm::vec3 landNormal, const creature_follow::GroundHeight& ground)
{
	_view = creature_follow::Clamped(creature_follow::ClearView(_view, _focus, landNormal, ground));
}

creature_follow::KeyOutcome CreatureCameraModel::Turn(const creature_follow::Keys& keys, float screenWidth)
{
	const auto outcome = creature_follow::Apply(_view, keys, screenWidth);
	if (outcome == creature_follow::KeyOutcome::Leave)
	{
		_leaveRequested = true;
	}
	return outcome;
}

std::optional<CameraModel::CameraInterpolationUpdateInfo>
CreatureCameraModel::Update([[maybe_unused]] std::chrono::microseconds dt, [[maybe_unused]] const Camera& camera)
{
	// It sets off afresh each frame for where it wants to be, arriving after the ease's time, so it eases after the
	// creature as it moves. The ease is the script camera's follow pace, so the mode's time moves on by the camera's
	// frame time as the follow's does, not by the fixed step
	const auto ease = script_camera::FollowSeconds(_seconds, _style.timeFactor);
	_seconds += _frameSeconds();
	_view = creature_follow::Clamped(_view);
	auto origin = creature_follow::Origin(_focus, PlacedView());
	// A place outside the camera fence, along the line from it towards the creature, goes onto the fence where that line
	// crosses it, and a new player's camera goes on top
	if (Locator::cameraZoneSystem::has_value())
	{
		const auto& zones = Locator::cameraZoneSystem::value().GetZones();
		const auto crossing = camera_zones::CrossFence(zones.fence, zones.fenceOn, origin, _focus - origin);
		// (readout) OPENBLACK_FOLLOW_CAMERA_TRACE: the follow's place against the fence, once a second
		static const bool k_Trace = debug_env::FollowCameraTrace();
		if (k_Trace && ++_traceFrames % 60 == 1)
		{
			SPDLOG_LOGGER_INFO(spdlog::get("game"),
			                   "Creature camera: the follow at ({:.1f}, {:.1f}, {:.1f}) looking at ({:.1f}, {:.1f}, {:.1f}), "
			                   "distance {:.1f}; the fence on {}, {} corners, the place inside {}",
			                   origin.x, origin.y, origin.z, _focus.x, _focus.y, _focus.z, _view.distance, zones.fenceOn,
			                   zones.fence.size(), crossing.inside);
		}
		if (!crossing.inside)
		{
			origin = crossing.closest;
			_leftTheZone = true;
		}
	}
	return CameraInterpolationUpdateInfo {
	    .origin = origin,
	    .focus = _focus,
	    .duration = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::duration<float>(ease)),
	};
}

void CreatureCameraModel::HandleActions(std::chrono::microseconds dt)
{
	using input::BindableActionMap;
	if (!Locator::gameActionSystem::has_value())
	{
		return;
	}
	const auto& actions = Locator::gameActionSystem::value();
	// The follow's keys move it by the camera's frame time, at most a tenth of a second
	const auto seconds = camera_frame::CappedSeconds(dt);
	// The camera's keys reach the follow only while the interface is on: under a script's cinema bars it goes on
	// following with none, the key moves left as the last key step set them. Its update still swings the camera clear
	if (Locator::inputState::has_value() && !interface_active::IsActive())
	{
		SwingClearWithTheModifiers(actions.Get(BindableActionMap::ROTATE_ON), actions.Get(BindableActionMap::ZOOM_ON));
		return;
	}
	const int across =
	    (actions.Get(BindableActionMap::MOVE_RIGHT) ? 1 : 0) - (actions.Get(BindableActionMap::MOVE_LEFT) ? 1 : 0);
	const int along =
	    (actions.Get(BindableActionMap::MOVE_BACKWARDS) ? 1 : 0) - (actions.Get(BindableActionMap::MOVE_FORWARDS) ? 1 : 0);
	auto keys = creature_follow::KeysFor(across, along, seconds);
	keys.shift = actions.Get(BindableActionMap::ROTATE_ON);
	keys.ctrl = actions.Get(BindableActionMap::ZOOM_ON);
	if (actions.Get(BindableActionMap::ZOOM_OUT))
	{
		keys.wheel -= creature_follow::k_WheelNotch;
	}
	if (actions.Get(BindableActionMap::ZOOM_IN))
	{
		keys.wheel += creature_follow::k_WheelNotch;
	}
	const auto width = Locator::windowing::has_value() ? static_cast<float>(Locator::windowing::value().GetSize().x) : 1.0f;
	Turn(keys, width);

	_keysMoved = keys.Moving();
	SwingClearWithTheModifiers(keys.shift, keys.ctrl);
}

void CreatureCameraModel::SwingClearWithTheModifiers(bool shift, bool ctrl)
{
	// Ctrl and Shift held together, with the cursor keys still at the last key step, swing the camera clear of the land
	// in the way, unless the follow keeps its heading behind the thing or does not look for a clear view
	if (shift && ctrl && !_keysMoved && !_style.behind && _style.clearView && Locator::terrainSystem::has_value())
	{
		const auto& land = Locator::terrainSystem::value();
		ClearView(land.GetNormalAt(glm::xz(_focus)), [&land](glm::vec2 point) { return land.GetHeightAt(point); });
	}
}

void CreatureCameraModel::SetFlight(glm::vec3 origin, glm::vec3 focus)
{
	// Sent somewhere, it keeps looking at the creature from the way the flight would have it look
	const auto turned = creature_follow::HeadingPitchOf(origin, focus);
	_view.yaw = turned.heading;
	_view.pitch = turned.pitch;
	_view.distance = glm::distance(origin, focus);
	_view = creature_follow::Clamped(_view);
}

} // namespace openblack
