/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "TestbedLandTimeline.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <limits>
#include <ranges>
#include <utility>

#include <glm/geometric.hpp>

using namespace openblack;
using namespace openblack::testbed_land_timeline;

glm::vec2 testbed_land_timeline::Origin(bool onLand, glm::vec2 testbedMiddle)
{
	return onLand ? glm::vec2(0.0f) : testbedMiddle;
}

bool testbed_land_timeline::OnTheLand(glm::vec2 point)
{
	return point.x >= 0.0f && point.y >= 0.0f && point.x <= k_LandSize && point.y <= k_LandSize;
}

std::optional<size_t> testbed_land_timeline::NextChapter(size_t chapter, size_t chapters, bool done)
{
	if (!done || chapter + 1 >= chapters)
	{
		return std::nullopt;
	}
	return chapter + 1;
}

bool testbed_land_timeline::Holds(Compare compare, float value, float target)
{
	switch (compare)
	{
	case Compare::Equal:
		return value == target;
	case Compare::NotEqual:
		return value != target;
	case Compare::Below:
		return value < target;
	case Compare::AtMost:
		return value <= target;
	case Compare::Above:
		return value > target;
	case Compare::AtLeast:
		return value >= target;
	}
	return false;
}

std::string_view testbed_land_timeline::Name(Compare compare)
{
	constexpr std::array<std::string_view, 6> k_Names {"==", "!=", "<", "<=", ">", ">="};
	return k_Names.at(static_cast<size_t>(compare));
}

bool testbed_land_timeline::TaskWaitHolds(TaskWait wait, bool runningNow, bool seenRunning)
{
	switch (wait)
	{
	case TaskWait::Running:
		return runningNow;
	case TaskWait::NotRunning:
		return !runningNow;
	case TaskWait::Finished:
		return !runningNow && seenRunning;
	}
	return false;
}

std::optional<size_t> testbed_land_timeline::GlobalIndex(std::span<const lhvm::VMVar> globals, std::string_view name)
{
	for (size_t i = 1; i < globals.size(); ++i)
	{
		if (globals[i].name == name)
		{
			return i;
		}
	}
	return std::nullopt;
}

float testbed_land_timeline::NumberOf(const lhvm::VMVar& global)
{
	switch (global.type)
	{
	case lhvm::DataType::Int:
		return static_cast<float>(global.value.intVal);
	case lhvm::DataType::Boolean:
		return global.value.intVal != 0 ? 1.0f : 0.0f;
	case lhvm::DataType::Object:
		return static_cast<float>(global.value.uintVal);
	default:
		return global.value.floatVal;
	}
}

lhvm::VMValue testbed_land_timeline::ValueOf(lhvm::DataType type, float number)
{
	switch (type)
	{
	case lhvm::DataType::Int:
		return lhvm::VMValue(static_cast<int32_t>(std::lround(number)));
	case lhvm::DataType::Boolean:
		return lhvm::VMValue(number != 0.0f ? int32_t {1} : int32_t {0});
	case lhvm::DataType::Object:
		return lhvm::VMValue(static_cast<uint32_t>(std::lround(std::max(number, 0.0f))));
	default:
		return lhvm::VMValue(number);
	}
}

bool testbed_land_timeline::ScriptRunning(const std::map<uint32_t, lhvm::VMTask>& tasks, std::string_view script)
{
	return std::ranges::any_of(tasks, [script](const auto& task) { return task.second.name == script; });
}

testbed_land_timeline::TaskPlace testbed_land_timeline::WhereIs(const lhvm::VMTask& task,
                                                                std::span<const lhvm::VMInstruction> instructions,
                                                                const std::vector<lhvm::NativeFunction>* functions)
{
	constexpr uint32_t k_Near = 16;
	TaskPlace place;
	if (task.instructionAddress >= instructions.size())
	{
		return place;
	}
	place.line = instructions[task.instructionAddress].line;
	for (uint32_t back = 0; back <= k_Near && back <= task.instructionAddress; ++back)
	{
		const auto& instruction = instructions[task.instructionAddress - back];
		if (instruction.code == lhvm::Opcode::Sys)
		{
			const auto id = instruction.data.uintVal;
			if (functions != nullptr && id < functions->size())
			{
				place.lastCall = functions->at(id).name;
			}
			break;
		}
	}
	return place;
}

bool testbed_land_timeline::TextHolds(std::span<const uint32_t> recentTexts, bool currentWaitsForClick, uint32_t text,
                                      bool read)
{
	if (text == 0 || std::ranges::find(recentTexts, text) == recentTexts.end())
	{
		return false;
	}
	return !read || recentTexts.empty() || recentTexts.front() != text || !currentWaitsForClick;
}

bool testbed_land_timeline::TextSpoken(std::span<const uint32_t> recentTexts, bool currentRead, uint32_t text)
{
	if (text == 0 || std::ranges::find(recentTexts, text) == recentTexts.end())
	{
		return false;
	}
	return recentTexts.front() != text || currentRead;
}

bool testbed_land_timeline::CameraWithin(glm::vec3 eye, glm::vec3 point, float radius)
{
	return glm::distance(eye, point) < radius;
}

bool testbed_land_timeline::WithinReach(glm::vec2 at, const ThingNear& pick, glm::vec2 point)
{
	return glm::distance(at, point) <= pick.radius;
}

float testbed_land_timeline::AimShareOf(const ThingNear& pick)
{
	const bool body = pick.type == script::ObjectType::Creature || pick.type == script::ObjectType::Animal;
	return pick.aimShare.value_or(body ? k_BodyAimShare : 0.0f);
}

KnockDown testbed_land_timeline::KnockDownTargets(uint32_t town, std::span<const TownMember> buildings,
                                                  std::span<const TownMember> villagers)
{
	const auto ofTown = [town](const TownMember& member) { return member.available && member.town == town; };
	KnockDown knockDown;
	for (const auto& building : buildings | std::views::filter(ofTown))
	{
		knockDown.buildings.push_back(building.id);
	}
	for (const auto& villager : villagers | std::views::filter(ofTown))
	{
		knockDown.villagers.push_back(villager.id);
	}
	return knockDown;
}

std::optional<uint32_t> testbed_land_timeline::Nearest(std::span<const ThingFacts> things, const ThingNear& pick,
                                                       glm::vec2 point)
{
	std::optional<uint32_t> found;
	float nearest = std::numeric_limits<float>::max();
	for (const auto& thing : things)
	{
		if (!WithinReach(thing.at, pick, point) || (pick.flyingOnly && !thing.flying) ||
		    !ecs::script_type::KindMatches(thing.type, thing.subtype, pick.type, pick.subtype))
		{
			continue;
		}
		if (const float distance = glm::distance(thing.at, point); distance < nearest)
		{
			nearest = distance;
			found = thing.id;
		}
	}
	return found;
}

std::vector<std::string_view> testbed_land_timeline::Names(std::string_view list)
{
	std::vector<std::string_view> names;
	while (!list.empty())
	{
		const auto space = list.find(' ');
		if (const auto name = list.substr(0, space); !name.empty())
		{
			names.push_back(name);
		}
		list = space == std::string_view::npos ? std::string_view {} : list.substr(space + 1);
	}
	return names;
}

namespace
{
/// How far back along the run-up the land's slope under the hand is read, in seconds of its motion
constexpr float k_SlopeSeconds = 0.1f;
/// How many times the throw is worked out again, with the land's height and slope where the thing is now let go
constexpr int k_PlanPasses = 8;
} // namespace

std::optional<HandThrow> testbed_land_timeline::PlanHandThrow(const HandThrowAim& aim,
                                                              const std::function<float(glm::vec2)>& ground)
{
	if (!(aim.runUpSeconds > 0.0f) || !(aim.gravity > 0.0f))
	{
		return std::nullopt;
	}
	// The seconds of motion the thing is carried for before it leaves the hand, trailing the pointer's point
	const float carried = aim.runUpSeconds - aim.trailSeconds;
	const glm::vec2 way = aim.target - aim.from;
	HandThrow plan {.from = aim.from, .runUpSeconds = aim.runUpSeconds, .release = aim.from};
	for (int pass = 0; pass < k_PlanPasses; ++pass)
	{
		// It rises as fast as the hand climbs the land under it, and falls from its height there to the target's land
		const float landAtRelease = ground(plan.release);
		const float up = (landAtRelease - ground(plan.release - plan.velocity * k_SlopeSeconds)) / k_SlopeSeconds;
		const float drop = aim.heightAboveLand + landAtRelease - ground(aim.target);
		const float underRoot = up * up + 2.0f * aim.gravity * drop;
		if (underRoot < 0.0f)
		{
			return std::nullopt;
		}
		const float flight = (up + std::sqrt(underRoot)) / aim.gravity;
		const float lead = carried + flight;
		if (!(lead > 0.0f))
		{
			return std::nullopt;
		}
		plan.velocity = way / lead;
		plan.release = aim.from + plan.velocity * carried;
		plan.upSpeed = up;
		plan.flightSeconds = flight;
	}
	plan.withinTopSpeed = glm::length(glm::vec3(plan.velocity.x, plan.upSpeed, plan.velocity.y)) <= aim.maxSpeed;
	return plan;
}

float testbed_land_timeline::HandSpeedForFireball(float speed)
{
	constexpr float k_Even = 50.0f;
	constexpr float k_TopHand = 450.0f;
	constexpr float k_TopBall = 200.0f;
	if (!(speed > k_Even))
	{
		return std::max(speed, 0.0f);
	}
	return k_Even + (std::min(speed, k_TopBall) - k_Even) * (k_TopHand - k_Even) / (k_TopBall - k_Even);
}

std::optional<HandThrow> testbed_land_timeline::PlanFireSeedFling(const FireSeedFlingAim& aim)
{
	constexpr float k_Lift = 0.3f;
	constexpr float k_TopBall = 200.0f;
	if (!(aim.runUpSeconds > 0.0f) || !(aim.gravity > 0.0f))
	{
		return std::nullopt;
	}
	const glm::vec2 way = aim.target - aim.from;
	const float length = glm::length(way);
	if (!(length > 0.0f))
	{
		return std::nullopt;
	}
	const glm::vec2 heading = way / length;
	const float g = aim.gravity;
	const float k = aim.damping;
	// how high above where it left the hand a ball of a speed and pitch is once it has come `across`, and after how
	// long; none when its damping stops it short of there
	const auto heightAt = [&](float ball, float pitch, float across) -> std::optional<std::pair<float, float>> {
		const float level = ball * std::cos(pitch);
		const float up = ball * std::sin(pitch);
		if (!(level > 0.0f))
		{
			return std::nullopt;
		}
		if (!(k > 0.0f))
		{
			const float t = across / level;
			return std::pair {up * t - 0.5f * g * t * t, t};
		}
		const float left = 1.0f - k * across / level;
		if (!(left > 0.0f))
		{
			return std::nullopt;
		}
		const float t = -std::log(left) / k;
		return std::pair {(up + g / k) * (1.0f - std::exp(-k * t)) / k - g * t / k, t};
	};
	HandThrow plan {.from = aim.from, .runUpSeconds = aim.runUpSeconds, .release = aim.from};
	const float startGround = aim.ground ? aim.ground(aim.from) : 0.0f;
	// the climb and the release move each other over a slope, so more passes than a level throw needs
	constexpr int k_FlingPasses = 32;
	for (int pass = 0; pass < k_FlingPasses; ++pass)
	{
		// the hand's climb over the run-up so far planned: its rise at the release, as a speed
		const float rise = aim.ground ? aim.ground(plan.release) - startGround : 0.0f;
		const float climb = rise / aim.runUpSeconds;
		// from where it leaves the hand, now as much higher: the ball's speed for its pitch to come down the height to the
		// target, by halving between a ball too slow and one past the fastest
		const float across = glm::length(aim.target - plan.release);
		const float drop = -(aim.heightAboveTarget + rise);
		// a ball's pitch: 0.3 up from the hand's motion, whose level part is what is left of the hand's speed after its
		// climb
		const auto pitchOf = [&](float ball) {
			const float hand = HandSpeedForFireball(ball);
			const float levelHand = std::sqrt(std::max(hand * hand - climb * climb, 0.0f));
			return std::atan2(climb, levelHand) + k_Lift;
		};
		const auto lands = [&](float ball) {
			const auto at = heightAt(ball, pitchOf(ball), across);
			return at.has_value() && at->first >= drop;
		};
		float slow = 0.0f;
		float fast = k_TopBall;
		const bool reached = lands(fast);
		if (reached)
		{
			for (int step = 0; step < 40; ++step)
			{
				const float mid = 0.5f * (slow + fast);
				(lands(mid) ? fast : slow) = mid;
			}
		}
		else if (!(across * std::tan(k_Lift) + aim.heightAboveTarget + rise > 0.0f))
		{
			return std::nullopt;
		}
		const float ball = fast;
		const float hand = HandSpeedForFireball(ball);
		plan.velocity = heading * std::sqrt(std::max(hand * hand - climb * climb, 0.0f));
		plan.release = aim.from + plan.velocity * aim.runUpSeconds;
		const auto at = heightAt(ball, pitchOf(ball), across);
		plan.flightSeconds = at.has_value() ? at->second : 0.0f;
		plan.withinTopSpeed = reached;
	}
	return plan;
}

glm::vec2 testbed_land_timeline::RunUpPoint(const HandThrow& plan, float seconds)
{
	return plan.from + plan.velocity * std::clamp(seconds, 0.0f, plan.runUpSeconds);
}

std::optional<glm::vec2> testbed_land_timeline::RunUpPixel(const HandThrow& plan, float seconds,
                                                           const std::function<std::optional<glm::vec2>(glm::vec2)>& project)
{
	return project(RunUpPoint(plan, seconds));
}

std::optional<glm::vec2> testbed_land_timeline::StrayFishTap(std::span<const glm::vec2> fish, glm::vec2 net, float beyond)
{
	if (fish.empty())
	{
		return std::nullopt;
	}
	const auto farthest = std::ranges::max_element(
	    fish, [net](glm::vec2 a, glm::vec2 b) { return glm::distance(a, net) < glm::distance(b, net); });
	const glm::vec2 away = *farthest - net;
	const float length = glm::length(away);
	const glm::vec2 direction = length > 0.0f ? away / length : glm::vec2(0.0f, 1.0f);
	return *farthest + direction * beyond;
}

std::optional<glm::vec2> testbed_land_timeline::EdgeOfInfluence(glm::vec2 target, glm::vec2 middle,
                                                                const std::function<bool(glm::vec2)>& inInfluence, float step,
                                                                float inside)
{
	if (inInfluence(target))
	{
		return target;
	}
	const auto length = glm::distance(target, middle);
	if (!(step > 0.0f) || length <= 0.0f)
	{
		return std::nullopt;
	}
	const auto toward = (middle - target) / length;
	const auto steps = static_cast<int>(length / step);
	for (int i = 1; i <= steps; ++i)
	{
		const auto walked = step * static_cast<float>(i);
		if (inInfluence(target + toward * walked))
		{
			return target + toward * std::min(walked + inside, length);
		}
	}
	return std::nullopt;
}
