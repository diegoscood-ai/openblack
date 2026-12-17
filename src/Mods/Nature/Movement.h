/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <array>
#include <functional>
#include <string_view>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "ECS/Components/FishFarm.h"

/// The mods' critters' movement (docs/wiki/sdk/critters.md#movement): the routines a critter kind takes (swim, hover,
/// walk), each over the base game's own pure steps (a fish's swim, a firefly's loops and flights) with the critter's
/// own numbers, on a stream of its own. Drawing only: nothing here reads or writes the game's state or random streams
namespace openblack::mod_critters::movement
{

/// SplitMix64's mix of a 64-bit value, the same on every machine
[[nodiscard]] constexpr uint64_t Mix64(uint64_t value) noexcept
{
	value += 0x9E3779B97F4A7C15ULL;
	value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
	value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
	return value ^ (value >> 31U);
}

/// A 64-bit seed from a text (a mod's id, a land's file name): FNV-1a, then mixed
[[nodiscard]] uint64_t SeedOf(std::string_view text) noexcept;

/// What a critter's stream is made from: its mod, its land, its cell, its kind and its number in the cell
struct StreamKey
{
	uint64_t mod {0};
	uint64_t land {0};
	int32_t cellX {0};
	int32_t cellZ {0};
	uint32_t kind {0};
	uint32_t spot {0};
};

/// A critter's own numbers: its n-th draw is a pure function of its key and n, so a critter is the same whatever order
/// the cells came into view in, and on every machine. No state of the game's is read or moved
class Stream
{
public:
	explicit Stream(const StreamKey& key, uint32_t drawn = 0) noexcept;
	/// The next number from 0 up to 1 (24 bits)
	[[nodiscard]] float Next01() noexcept;
	/// The next number between the two, as low + (high - low) x Next01()
	[[nodiscard]] float Between(float low, float high) noexcept;
	/// How many it has drawn, kept with the critter so its stream goes on from there
	[[nodiscard]] uint32_t Drawn() const noexcept { return _drawn; }

private:
	uint64_t _base;
	uint32_t _drawn;
};

/// The base's steps' random parameter (the fish shoals' `FishRandom` shape) drawing from a stream
[[nodiscard]] std::function<float(float, float)> DrawsOf(Stream& stream);

// Swim: a fish's own step (ecs::StepFish), its heading turning towards a point it swims round

/// A swimmer's numbers: its speed from and to (metres a second), its turn a second for each metre a second of its
/// speed (the fish's: 2 pi / 10), varied by up to `turnVariation` either way, and its bob up and down while it flies
struct SwimRoutine
{
	float speedLeast {0.5f};
	float speedMost {1.5f};
	float turnPerSpeed {0.62831855f};
	float turnVariation {0.1f};
	float bob {0.0f};
	float bobSeconds {2.0f};
};

/// A new swimmer at `home`: a heading, a speed and its turn drawn from the stream, in that order
[[nodiscard]] ecs::components::Fish MakeSwimmer(const SwimRoutine& routine, const glm::vec3& home, Stream& stream);
/// One step of `seconds` towards `target`: the fish's own step, exactly (StepFish)
void StepSwim(ecs::components::Fish& swimmer, const glm::vec3& target, float seconds);
/// Where a swimmer is drawn: its place, raised by its bob at `clock` seconds (a sine of `bobSeconds`, `bob` metres)
[[nodiscard]] glm::vec3 SwimDrawnAt(const ecs::components::Fish& swimmer, const SwimRoutine& routine, float clock);

// Hover: a firefly's own loops round a point (fire_flies::DriftOffset), and its eased flights between points

/// A hoverer's loops: their speeds and phases, drawn as a firefly's are, and its clock
struct Hoverer
{
	float speedA {1.0f};
	float speedB {1.0f};
	std::array<float, 6> phases {};
	float clock {0.0f};
};
/// A new hoverer: its two speeds (0.6 to 1.4, a firefly's) then its six phases (0 to 2 pi) from the stream
[[nodiscard]] Hoverer MakeHoverer(Stream& stream);
/// Its loops' offset from its point, their size `loop` times a firefly's at `amplitude` (fire_flies::DriftAmplitude)
[[nodiscard]] glm::vec3 HoverOffset(const Hoverer& hoverer, float loop, float amplitude);

/// A flight from one point to another, at `speed` (fire_flies::FlightSeconds), eased in and out (fire_flies::Ease)
struct Flight
{
	glm::vec3 from {};
	glm::vec3 to {};
	float seconds {0.5f};
	float elapsed {0.0f};
};
[[nodiscard]] Flight MakeFlight(const glm::vec3& from, const glm::vec3& to, float speed);
/// The flight `seconds` on; true once it has arrived
bool StepFlight(Flight& flight, float seconds);
/// Where it is along its way (0 to 1 of it eased), and how far along it is
[[nodiscard]] glm::vec3 FlightAt(const Flight& flight);
[[nodiscard]] float FlightProgress(const Flight& flight);

// Walk: a short way along the ground, a pause, another way

/// A walker's numbers: its speed, how far a walk goes and how long it stops between walks (each from and to), and
/// whether it faces across its way (a crab)
struct WalkRoutine
{
	float speedLeast {0.2f};
	float speedMost {0.6f};
	float legLeast {0.5f};
	float legMost {2.0f};
	float pauseLeast {1.0f};
	float pauseMost {3.0f};
	bool sideways {false};
};
/// A walker on the ground: where it is (x, z), its way (radians from +x towards +z), its speed, what is left of its
/// walk and of its pause
struct Walker
{
	glm::vec2 at {};
	float heading {0.0f};
	float speed {0.0f};
	float legLeft {0.0f};
	float pauseLeft {0.0f};
};
/// A new walker at `at`, starting with a pause drawn from the stream
[[nodiscard]] Walker MakeWalker(const WalkRoutine& routine, glm::vec2 at, Stream& stream);
/// One step of `seconds`: a pause runs down, then a walk starts (a way, a length and a speed drawn in that order); a
/// walk goes on while `allowed` says yes to where it would go, and ends where it would leave it (then a pause is
/// drawn). Nothing moves for 0 seconds
void StepWalk(Walker& walker, const WalkRoutine& routine, float seconds, Stream& stream,
              const std::function<bool(glm::vec2)>& allowed);
/// The way a walker's picture faces: its way, or across it for one that walks sideways
[[nodiscard]] float WalkerFacing(const Walker& walker, const WalkRoutine& routine);

} // namespace openblack::mod_critters::movement
