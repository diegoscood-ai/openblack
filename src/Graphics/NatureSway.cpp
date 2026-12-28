/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "NatureSway.h"

#include <cmath>

#include <algorithm>

#include <glm/geometric.hpp>

using namespace openblack::graphics;
using namespace openblack::graphics::nature_sway;

glm::vec2 nature_sway::WindSway(glm::vec2 foot, float height, const Wind& wind, float strength)
{
	const float speed = glm::length(wind.velocity);
	if (!(speed > 0.0f) || !(strength > 0.0f))
	{
		return glm::vec2(0.0f);
	}
	constexpr float k_Turn = 6.28318530718f;
	const glm::vec2 downwind = wind.velocity / speed;
	const float lean = std::min(k_MostWindLean, k_WindLeanPerSpeed * speed) * strength;
	const float gust = 0.5f * (1.0f + std::sin(k_Turn * ((glm::dot(foot, downwind) / k_WindGustLength) - wind.phase)));
	return downwind * (lean * ((1.0f - k_WindGust) + (k_WindGust * gust)) * height);
}

Wind nature_sway::NextWind(const Wind& wind, glm::vec2 velocity, float seconds)
{
	if (!(seconds > 0.0f))
	{
		return wind;
	}
	Wind next;
	next.velocity = wind.velocity + ((velocity - wind.velocity) * std::min(1.0f, seconds / k_WindEase));
	const float speed = std::max(glm::length(next.velocity), k_LeastGustSpeed);
	const float phase = wind.phase + (speed * seconds / k_WindGustLength);
	next.phase = phase - std::floor(phase);
	return next;
}

glm::vec2 nature_sway::HandBend(glm::vec2 foot, float height, const HandPush& push)
{
	const glm::vec2 away = foot - push.point;
	const float distance = glm::length(away);
	if (!(push.radius > 0.0f) || !(push.strength > 0.0f) || distance >= push.radius || push.above >= k_HandBendHeight)
	{
		return glm::vec2(0.0f);
	}
	const float nearness = (1.0f - (distance / push.radius)) * (1.0f - (std::max(push.above, 0.0f) / k_HandBendHeight));
	const glm::vec2 from = distance > 1e-4f ? away / distance : glm::vec2(0.0f);
	const float speed = glm::length(push.velocity);
	const glm::vec2 along = speed > 1e-4f ? (push.velocity / speed) * std::min(speed / k_HandFullSpeed, 1.0f) : glm::vec2(0.0f);
	glm::vec2 bend = (from + along) * (nearness * push.strength * height * k_MostBend);
	const float most = height * k_MostBend;
	if (const float length = glm::length(bend); length > most)
	{
		bend *= most / length;
	}
	return bend;
}

HandTrail nature_sway::NextHandTrail(HandTrail trail, std::optional<HandSample> now, float seconds)
{
	for (size_t i = 0; i < trail.count; ++i)
	{
		trail.samples.at(i).age += seconds;
	}
	trail.sinceKept += seconds;
	if (!now.has_value())
	{
		return trail;
	}
	now->age = 0.0f;
	// the newest kept once its spacing has passed: the others move along, the oldest let go
	if (trail.count == 0 || trail.sinceKept >= k_HandTrailSpacing)
	{
		for (size_t i = std::min(trail.count, k_HandTrail - 1); i > 0; --i)
		{
			trail.samples.at(i) = trail.samples.at(i - 1);
		}
		trail.count = std::min(trail.count + 1, k_HandTrail);
		trail.sinceKept = 0.0f;
	}
	trail.samples.at(0) = *now;
	return trail;
}

float nature_sway::TrailWeight(float age)
{
	return std::exp(-k_BendReturnRate * std::max(age, 0.0f));
}

glm::vec2 nature_sway::TrailBend(glm::vec2 foot, float height, const HandTrail& trail, float radius, float strength)
{
	glm::vec2 best(0.0f);
	float bestLength = 0.0f;
	for (size_t i = 0; i < trail.count; ++i)
	{
		const auto& sample = trail.samples.at(i);
		const auto bend = HandBend(foot, height,
		                           {.point = sample.point,
		                            .above = sample.above,
		                            .velocity = sample.velocity,
		                            .radius = radius,
		                            .strength = strength}) *
		                  TrailWeight(sample.age);
		if (const float length = glm::length(bend); length > bestLength)
		{
			best = bend;
			bestLength = length;
		}
	}
	return best;
}
