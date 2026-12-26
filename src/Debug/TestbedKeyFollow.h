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
	bool tiltUp {false};
	bool tiltDown {false};
	bool strafeLeft {false};
	bool strafeRight {false};

	[[nodiscard]] constexpr bool operator==(const Keys&) const = default;
};

/// How close and how far the thing may be across the ground from the camera, and how far off the camera's line of sight
/// (in radians, across the ground) before the camera turns towards it
struct Reach
{
	float nearMetres {20.0f};
	float farMetres {45.0f};
	float turnSlack {0.25f};
	/// How far above or below the line of sight (in radians, upwards) the thing may be before the camera tilts towards
	/// it; none: the camera is never tilted
	std::optional<float> tiltSlack;
	/// The camera is kept behind the thing: while it is less than this far behind the thing's heading (the cosine of
	/// the angle between the heading and the line from the thing to the camera, above minus this), the camera strafes
	/// round to its back; none: never
	std::optional<float> behindSlack;
};

/// How often the keys are worked out again: each game turn, so that a turn held at the camera's speed stops before it
/// passes the line to the thing
inline constexpr float k_StepSeconds = 0.1f;

/// The testbed's follow keeps the thing within this of the line of sight up and down (radians): well inside the
/// screen's top and bottom edges
inline constexpr float k_TiltSlack = 0.15f;

/// The testbed's follow keeps the camera behind the thing until the line from it to the camera is within about 78
/// degrees of straight behind (cosine 0.2), well out of a 180 degree view in front of it
inline constexpr float k_BehindSlack = 0.2f;

/// A step's move across the ground above this (metres) gives the thing's heading; a smaller one keeps the last
inline constexpr float k_WalkedMetres = 0.05f;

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
	// in openblack's left-handed world the screen's right across the ground is the line of sight turned a quarter turn,
	// (z, −x) of a camera looking along (x, z): looking along +z, the right is +x
	const glm::vec2 forward = view / viewLength;
	const glm::vec2 right(forward.y, -forward.x);
	return std::atan2(-glm::dot(towards, right), glm::dot(towards, forward));
}

/// The angle from the camera's line of sight up to the thing, in radians, positive upwards: the thing's elevation from
/// the camera less the line of sight's; none for a camera looking straight up or down, or a thing under the camera
[[nodiscard]] inline std::optional<float> AngleAbove(glm::vec3 cameraOrigin, glm::vec3 cameraFocus, glm::vec3 thing)
{
	const glm::vec3 view = cameraFocus - cameraOrigin;
	const glm::vec3 towards = thing - cameraOrigin;
	const float viewAcross = glm::length(glm::vec2(view.x, view.z));
	const float towardsAcross = glm::length(glm::vec2(towards.x, towards.z));
	if (viewAcross <= 0.0f || towardsAcross <= 0.0f)
	{
		return std::nullopt;
	}
	return std::atan2(towards.y, towardsAcross) - std::atan2(view.y, viewAcross);
}

/// The way round to the thing's back: strafe right (+1), left (-1) or neither (0). The camera, looking at the thing,
/// circles it by strafing: in openblack's left-handed world a strafe to the right turns the line from the thing to the
/// camera anticlockwise across the ground (x, z). It strafes while the camera is less than the slack behind the
/// heading, the way that brings the line round to the back soonest; a thing with no heading, or the camera right above
/// it, gives 0
[[nodiscard]] inline int StrafeBehind(glm::vec3 cameraOrigin, glm::vec3 thing, glm::vec2 heading, float slack)
{
	const glm::vec2 line(cameraOrigin.x - thing.x, cameraOrigin.z - thing.z);
	const float lineLength = glm::length(line);
	const float headingLength = glm::length(heading);
	if (lineLength <= 0.0f || headingLength <= 0.0f)
	{
		return 0;
	}
	const glm::vec2 out = line / lineLength;
	const glm::vec2 back = -heading / headingLength;
	// behind enough: the line is within the slack of the back
	if (glm::dot(out, -back) <= -slack)
	{
		return 0;
	}
	// anticlockwise towards the back (or straight in front: either way, right)
	const float cross = out.x * back.y - out.y * back.x;
	return cross >= 0.0f ? 1 : -1;
}

/// The keys for a step: the camera turns towards the thing while it is more than the slack off the line from the camera
/// to its focus, the way that turns least; it moves forwards while the thing is farther than the far reach and
/// backwards while it is nearer than the near one, only while it already looks roughly at the thing. Across the ground
/// only (x and z). A camera looking straight down, or a thing under the camera, holds no key
[[nodiscard]] inline Keys KeysFor(glm::vec3 cameraOrigin, glm::vec3 cameraFocus, glm::vec3 thing, const Reach& reach,
                                  std::optional<glm::vec2> heading = std::nullopt)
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
	// round to its back while the camera is in front of where it walks, as a player strafes round it
	if (reach.behindSlack.has_value() && heading.has_value())
	{
		const int way = StrafeBehind(cameraOrigin, thing, *heading, *reach.behindSlack);
		keys.strafeRight = way > 0;
		keys.strafeLeft = way < 0;
	}
	// tilted towards it while it is more than the tilt slack above or below the line of sight, as the player's tilt keys
	// tilt the view
	if (reach.tiltSlack.has_value())
	{
		if (const auto above = AngleAbove(cameraOrigin, cameraFocus, thing); above.has_value())
		{
			keys.tiltUp = *above > *reach.tiltSlack;
			keys.tiltDown = *above < -*reach.tiltSlack;
		}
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
