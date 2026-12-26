/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <array>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// (debug, OPENBLACK_INSTANCE_VERIFY=1) What the frame's drawing leaves of the game: around the draw's preparation and
/// the scene's draw, the registry's storages and the game's random streams (the synced and local seeds, the CRT's seed
/// and the particle draws made outside an effect's step) before and after, counted a phase at a time and logged every
/// 600 frames. The draw should make no storage and move no synced seed; a local or CRT draw in it is one to check
/// against the original's draw (docs/wiki/engine/random.md#random-streams-between-turn-and-frame)
namespace openblack::debug::draw_untouched
{

/// The parts of the frame's drawing counted apart
enum class Phase : uint8_t
{
	PreDraw,
	DrawScene,

	_count,
};

/// What a phase must leave as it was, taken before and after it
struct Snapshot
{
	size_t storages {0};
	uint32_t synced {0};
	uint32_t local {0};
	uint32_t crt {0};
	uint32_t outsideStepDraws {0};
	/// the storages by their type's id, each with its type's name, in the ids' order
	std::vector<std::pair<uint32_t, std::string_view>> storageTypes;

	bool operator==(const Snapshot&) const = default;
};

/// Each phase's frames that moved each of a snapshot's parts, and the particle draws outside a step made in it
struct Totals
{
	uint32_t frames {0};
	std::array<std::array<uint32_t, 4>, static_cast<size_t>(Phase::_count)> moved {};
	std::array<uint64_t, static_cast<size_t>(Phase::_count)> outsideStepDraws {};
	/// the storages each phase made, by their type's name, and how many frames made each
	std::array<std::map<std::string, uint32_t>, static_cast<size_t>(Phase::_count)> made {};
};

/// Whether the check is on (OPENBLACK_INSTANCE_VERIFY=1)
[[nodiscard]] bool Enabled();
/// The snapshot of the game now
[[nodiscard]] Snapshot Take();
/// What moved between `before` and `after` added to `totals` for `phase`
void Count(Totals& totals, Phase phase, const Snapshot& before, const Snapshot& after);
/// The line the log gets for `totals`
[[nodiscard]] std::string Line(const Totals& totals);

/// Takes the phase's snapshot as it begins and counts what moved as it ends, only while the check is on
class Scope
{
public:
	explicit Scope(Phase phase);
	~Scope();
	Scope(const Scope&) = delete;
	Scope& operator=(const Scope&) = delete;
	Scope(Scope&&) = delete;
	Scope& operator=(Scope&&) = delete;

private:
	Phase _phase;
	bool _on {false};
	Snapshot _before;
};
/// The frame's end: every 600 frames the totals are logged and begun again
void EndFrame();

} // namespace openblack::debug::draw_untouched
