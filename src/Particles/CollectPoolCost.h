/*******************************************************************************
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

/// (openblack engine, a performance choice only: a collect gives the same result with or without the pool) Whether a
/// frame's particle collect is worth the worker pool's fixed cost. Pure
namespace openblack::particles::collect_pool
{
/// A collect's cost: its time a particle atom on the calling thread alone, and the pool's fixed overhead a call
struct Cost
{
	double microsPerAtom;
	double overheadMicros;
};
/// Measured on one machine (joint1043's profiles of Demon and Kapa2's pan, at one lane and the default): the ordered
/// walks (the Queued and hand effects) 0.160 us an atom and 42 us of overhead, the showers 0.059 us and 46 us. Demon's
/// collects (about 77 and 230 atoms a call) stay in one pass, Kapa2's (about 2,530 and 2,550) take the pool, far from the
/// line either way
inline constexpr Cost k_OrderedCost {.microsPerAtom = 0.160, .overheadMicros = 42.0};
inline constexpr Cost k_ShowersCost {.microsPerAtom = 0.059, .overheadMicros = 46.0};

/// The pool pays off from the point where the collect's time alone, c per atom, equals its time on the pool, the fixed
/// overhead o plus c per atom over the lanes: atoms >= o / (c (1 - 1 / lanes)); never with one lane or none
[[nodiscard]] constexpr bool WorthPooling(uint64_t atoms, size_t lanes, const Cost& cost) noexcept
{
	if (lanes <= 1)
	{
		return false;
	}
	const double share = 1.0 - (1.0 / static_cast<double>(lanes));
	return static_cast<double>(atoms) * cost.microsPerAtom * share >= cost.overheadMicros;
}
} // namespace openblack::particles::collect_pool
