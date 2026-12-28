/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "GrassBend.h"

#include <cmath>

#include <algorithm>
#include <numeric>

#include <glm/geometric.hpp>

#include "NatureSway.h"

using namespace openblack::graphics;

float grass_bend::RadiusOf(Kind kind, float scale)
{
	switch (kind)
	{
	case Kind::Animal:
		return std::clamp(k_AnimalRadiusPerScale * scale, k_LeastAnimalRadius, k_MostAnimalRadius);
	case Kind::Creature:
		return std::clamp(k_CreatureRadiusPerScale * scale, k_LeastCreatureRadius, k_MostCreatureRadius);
	case Kind::Villager:
	default:
		return k_VillagerRadius;
	}
}

float grass_bend::CreatureRadiusOf(std::optional<float> bodyRadius, float scale)
{
	return bodyRadius.has_value() ? std::clamp(*bodyRadius, k_LeastCreatureRadius, k_MostCreatureRadius)
	                              : RadiusOf(Kind::Creature, scale);
}

glm::vec2 grass_bend::CentreFor(glm::vec2 cameraGround, glm::vec2 focusGround)
{
	const glm::vec2 ahead = focusGround - cameraGround;
	const float distance = glm::length(ahead);
	return distance > k_MostAhead ? cameraGround + (ahead * (k_MostAhead / distance)) : focusGround;
}

glm::vec2 grass_bend::CornerFor(glm::vec2 centre)
{
	const glm::vec2 snapped = glm::floor(centre / k_TexelMetres) * k_TexelMetres;
	return snapped - glm::vec2(k_SideMetres * 0.5f);
}

glm::vec2 grass_bend::Tracks::Step(uint32_t id, glm::vec2 at, float seconds)
{
	auto [found, made] = _tracks.try_emplace(id, Track {.at = at, .velocity = {0.0f, 0.0f}, .standing = 0.0f, .seen = true});
	auto& track = found->second;
	track.seen = true;
	if (made)
	{
		return track.velocity;
	}
	if (at != track.at)
	{
		// the step over the time it took: the frames it stood, and this one
		const float took = track.standing + seconds;
		track.velocity = took > 0.0f ? (at - track.at) / took : glm::vec2(0.0f);
		track.at = at;
		track.standing = 0.0f;
	}
	else
	{
		track.standing += seconds;
		if (track.standing >= k_StillAfter)
		{
			track.velocity = glm::vec2(0.0f);
		}
	}
	return track.velocity;
}

void grass_bend::Tracks::Forget()
{
	std::erase_if(_tracks, [](const auto& entry) { return !entry.second.seen; });
	for (auto& [id, track] : _tracks)
	{
		track.seen = false;
	}
}

std::vector<grass_bend::Bender> grass_bend::NearestIn(std::span<const Bender> benders, glm::vec2 corner, glm::vec2 cameraGround)
{
	std::vector<size_t> inside;
	for (size_t i = 0; i < benders.size(); ++i)
	{
		const auto& bender = benders[i];
		if (bender.at.x + bender.radius >= corner.x && bender.at.y + bender.radius >= corner.y &&
		    bender.at.x - bender.radius <= corner.x + k_SideMetres && bender.at.y - bender.radius <= corner.y + k_SideMetres)
		{
			inside.push_back(i);
		}
	}
	const auto distance = [&](size_t i) {
		const glm::vec2 d = benders[i].at - cameraGround;
		return glm::dot(d, d);
	};
	std::ranges::stable_sort(inside, [&](size_t a, size_t b) { return distance(a) < distance(b); });
	if (inside.size() > k_MostBenders)
	{
		inside.resize(k_MostBenders);
	}
	std::vector<Bender> out;
	out.reserve(inside.size());
	for (const auto i : inside)
	{
		out.push_back(benders[i]);
	}
	return out;
}

float grass_bend::FadeOver(float seconds)
{
	return std::exp(-nature_sway::k_BendReturnRate * seconds);
}

glm::vec2 grass_bend::PushAt(glm::vec2 point, glm::vec2 faded, std::span<const Bender> benders, float strength)
{
	glm::vec2 best = faded;
	float bestLength = glm::length(best);
	for (const auto& bender : benders)
	{
		const glm::vec2 away = point - bender.at;
		const float off = glm::length(away);
		if (bender.radius <= 0.0f || off >= bender.radius)
		{
			continue;
		}
		const float nearness = 1.0f - (off / bender.radius);
		const glm::vec2 from = off > 0.0001f ? away / off : glm::vec2(0.0f);
		const float speed = glm::length(bender.velocity);
		const glm::vec2 along = speed > 0.0001f ? (bender.velocity / speed) * std::min(speed / 10.0f, 1.0f) : glm::vec2(0.0f);
		glm::vec2 push = (from + along) * (nearness * strength);
		const float pushLength = glm::length(push);
		if (pushLength > 1.0f)
		{
			push /= pushLength;
		}
		if (const float length = std::min(pushLength, 1.0f); length > bestLength)
		{
			best = push;
			bestLength = length;
		}
	}
	return best;
}
