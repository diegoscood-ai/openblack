/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cmath>

#include <optional>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

/// The testbed's follow by the camera keys: which of the player's camera keys a player holds to keep a walking thing in
/// view and within reach, worked out again every step from where the camera is and where the thing is. Only the keys
/// are the input: the camera moves as the player's keys move it. Pure maths, tested on its own.
namespace openblack::testbed_key_follow
{

/// The camera keys held for a step
struct Keys
{
	bool forwards {false};
	bool backwards {false};
	bool rotateLeft {false};
	bool rotateRight {false};

	[[nodiscard]] constexpr bool operator==(const Keys&) const = default;
};

/// How close and how far the thing may be across the ground from the camera, and how far off the camera's line of sight
/// (in radians, across the ground) before the camera turns towards it
struct Reach
{
	float nearMetres {20.0f};
	float farMetres {45.0f};
	float turnSlack {0.25f};
};

/// How often the keys are worked out again: each game turn, so that a turn held at the camera's speed stops before it
/// passes the line to the thing
inline constexpr float k_StepSeconds = 0.1f;

/// The angle across the ground from the camera's line of sight to the thing, in radians, positive towards the screen's
/// left; none for a camera looking straight down or a thing under the camera
[[nodiscard]] inline std::optional<float> AngleOff(glm::vec3 cameraOrigin, glm::vec3 cameraFocus, glm::vec3 thing)
{
	const glm::vec2 origin(cameraOrigin.x, cameraOrigin.z);
	const glm::vec2 view = glm::vec2(cameraFocus.x, cameraFocus.z) - origin;
	const glm::vec2 towards = glm::vec2(thing.x, thing.z) - origin;
	const float viewLength = glm::length(view);
	if (viewLength <= 0.0f || glm::length(towards) <= 0.0f)
	{
		return std::nullopt;
	}
	// the screen's right across the ground is the line of sight turned a quarter turn, (−z, x) of a camera looking
	// along (x, z)
	const glm::vec2 forward = view / viewLength;
	const glm::vec2 right(-forward.y, forward.x);
	return std::atan2(-glm::dot(towards, right), glm::dot(towards, forward));
}

/// The keys for a step: the camera turns towards the thing while it is more than the slack off the line from the camera
/// to its focus, the way that turns least; it moves forwards while the thing is farther than the far reach and
/// backwards while it is nearer than the near one, only while it already looks roughly at the thing. Across the ground
/// only (x and z). A camera looking straight down, or a thing under the camera, holds no key
[[nodiscard]] inline Keys KeysFor(glm::vec3 cameraOrigin, glm::vec3 cameraFocus, glm::vec3 thing, const Reach& reach)
{
	Keys keys;
	const auto off = AngleOff(cameraOrigin, cameraFocus, thing);
	if (!off.has_value())
	{
		return keys;
	}
	const float angle = *off;
	const float distance = glm::length(glm::vec2(thing.x - cameraOrigin.x, thing.z - cameraOrigin.z));
	if (angle > reach.turnSlack)
	{
		keys.rotateLeft = true;
	}
	else if (angle < -reach.turnSlack)
	{
		keys.rotateRight = true;
	}
	// moving only while roughly facing it, so that a turn does not carry the camera away sideways
	if (std::abs(angle) <= 2.0f * reach.turnSlack)
	{
		keys.forwards = distance > reach.farMetres;
		keys.backwards = distance < reach.nearMetres;
	}
	return keys;
}

} // namespace openblack::testbed_key_follow
