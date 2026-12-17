/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Movement.h"

#include <cmath>

#include <algorithm>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include "ECS/FireFlies.h"
#include "ECS/FishShoals.h"

namespace openblack::mod_critters::movement
{

uint64_t SeedOf(std::string_view text) noexcept
{
	uint64_t hash = 0xCBF29CE484222325ULL;
	for (const char c : text)
	{
		hash ^= static_cast<uint8_t>(c);
		hash *= 0x100000001B3ULL;
	}
	return Mix64(hash);
}

Stream::Stream(const StreamKey& key, uint32_t drawn) noexcept
    : _base(Mix64(Mix64(Mix64(Mix64(Mix64(key.mod) ^ key.land) ^ static_cast<uint32_t>(key.cellX)) ^
                        (static_cast<uint64_t>(static_cast<uint32_t>(key.cellZ)) << 32U)) ^
                  key.kind) ^
            (static_cast<uint64_t>(key.spot) << 32U))
    , _drawn(drawn)
{
}

float Stream::Next01() noexcept
{
	++_drawn;
	const uint64_t value = Mix64(_base + static_cast<uint64_t>(_drawn) * 0x9E3779B97F4A7C15ULL);
	return static_cast<float>(value >> 40U) * 0x1.0p-24f;
}

float Stream::Between(float low, float high) noexcept
{
	return low + (high - low) * Next01();
}

std::function<float(float, float)> DrawsOf(Stream& stream)
{
	return [&stream](float low, float high) { return stream.Between(low, high); };
}

ecs::components::Fish MakeSwimmer(const SwimRoutine& routine, const glm::vec3& home, Stream& stream)
{
	ecs::components::Fish swimmer {};
	swimmer.position = home;
	swimmer.heading = stream.Between(-glm::pi<float>(), glm::pi<float>());
	swimmer.speed = stream.Between(routine.speedLeast, routine.speedMost);
	swimmer.turnRate =
	    (stream.Between(-routine.turnVariation, routine.turnVariation) + 1.0f) * swimmer.speed * routine.turnPerSpeed;
	return swimmer;
}

void StepSwim(ecs::components::Fish& swimmer, const glm::vec3& target, float seconds)
{
	ecs::StepFish(swimmer, target, seconds);
}

glm::vec3 SwimDrawnAt(const ecs::components::Fish& swimmer, const SwimRoutine& routine, float clock)
{
	if (routine.bob == 0.0f || routine.bobSeconds <= 0.0f)
	{
		return swimmer.position;
	}
	const float turn = std::fmod(clock / routine.bobSeconds, 1.0f);
	return swimmer.position + glm::vec3(0.0f, routine.bob * std::sin(turn * glm::two_pi<float>()), 0.0f);
}

Hoverer MakeHoverer(Stream& stream)
{
	Hoverer hoverer;
	hoverer.speedA = stream.Between(0.0f, 0.8f) + 0.6f;
	hoverer.speedB = stream.Between(0.0f, 0.8f) + 0.6f;
	for (auto& phase : hoverer.phases)
	{
		phase = stream.Between(0.0f, glm::two_pi<float>());
	}
	return hoverer;
}

glm::vec3 HoverOffset(const Hoverer& hoverer, float loop, float amplitude)
{
	return ecs::fire_flies::DriftOffset(hoverer.clock, hoverer.speedA, hoverer.speedB, hoverer.phases, amplitude * loop);
}

Flight MakeFlight(const glm::vec3& from, const glm::vec3& to, float speed)
{
	return {.from = from, .to = to, .seconds = ecs::fire_flies::FlightSeconds(glm::distance(from, to), speed)};
}

bool StepFlight(Flight& flight, float seconds)
{
	flight.elapsed = std::min(flight.elapsed + seconds, flight.seconds);
	return flight.elapsed >= flight.seconds;
}

float FlightProgress(const Flight& flight)
{
	return flight.seconds > 0.0f ? flight.elapsed / flight.seconds : 1.0f;
}

glm::vec3 FlightAt(const Flight& flight)
{
	return flight.from + (flight.to - flight.from) * ecs::fire_flies::Ease(FlightProgress(flight));
}

Walker MakeWalker(const WalkRoutine& routine, glm::vec2 at, Stream& stream)
{
	return {.at = at, .pauseLeft = stream.Between(routine.pauseLeast, routine.pauseMost)};
}

void StepWalk(Walker& walker, const WalkRoutine& routine, float seconds, Stream& stream,
              const std::function<bool(glm::vec2)>& allowed)
{
	if (seconds <= 0.0f)
	{
		return;
	}
	float left = seconds;
	if (walker.legLeft <= 0.0f)
	{
		walker.pauseLeft -= left;
		if (walker.pauseLeft > 0.0f)
		{
			return;
		}
		left = -walker.pauseLeft;
		walker.pauseLeft = 0.0f;
		walker.heading = stream.Between(-glm::pi<float>(), glm::pi<float>());
		walker.legLeft = stream.Between(routine.legLeast, routine.legMost);
		walker.speed = stream.Between(routine.speedLeast, routine.speedMost);
	}
	const float step = std::min(walker.speed * left, walker.legLeft);
	const glm::vec2 next = walker.at + glm::vec2(std::cos(walker.heading), std::sin(walker.heading)) * step;
	if (allowed == nullptr || allowed(next))
	{
		walker.at = next;
		walker.legLeft -= step;
	}
	else
	{
		walker.legLeft = 0.0f;
	}
	if (walker.legLeft <= 0.0f)
	{
		walker.legLeft = 0.0f;
		walker.pauseLeft = stream.Between(routine.pauseLeast, routine.pauseMost);
	}
}

float WalkerFacing(const Walker& walker, const WalkRoutine& routine)
{
	return routine.sideways ? walker.heading + glm::half_pi<float>() : walker.heading;
}

} // namespace openblack::mod_critters::movement
