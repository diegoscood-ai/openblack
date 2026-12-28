/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

/// (draw only) The stamp a projected shadow's caster takes at its moment (ecs::systems::ShadowMakingInterface), for the
/// shadow list's order: the structs that cast one take it as they are made
namespace openblack::graphics::shadow_making
{
/// The next stamp, or 0 without the service (a test that sets none up)
[[nodiscard]] uint64_t Stamp() noexcept;
} // namespace openblack::graphics::shadow_making
