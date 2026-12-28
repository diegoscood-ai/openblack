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

#include <optional>
#include <vector>

#include "ECS/ScaffoldGhostRules.h"
#include "Particles/Creators/Mesh.h"

// The see-through ghost of the building a scaffold in the player's hand would make, drawn at the hand, turning and
// growing in or shrinking away as the hand's turn changes the building on offer, and the ghost of the building a
// scaffold on a building site goes into, fading as it rises. Draw state only: no entity and nothing the game turns
// read. Wiki: docs/wiki/world/building-sites.md#the-phantom-in-the-hand

namespace openblack::graphics::scaffold_ghosts
{
/// What the debug window shows of the ghosts and the switch that leaves them undrawn (Locator::debugHooks)
struct Debug
{
	/// Leaves every scaffold ghost undrawn (off by default; drawing only)
	bool hidden {false};
	/// The held scaffold's ghost as the last frame drew it: its size and angle, its alpha; none when it drew none
	std::optional<ecs::scaffold_ghost::HeldPose> held;
	uint8_t heldAlpha {0};
	/// How many ghosts of scaffolds on building sites the last frame drew
	uint32_t siteGhosts {0};
};

/// This frame's draws: the ghost of the scaffold the player's hand holds, a Z object of its own at its place, blended by
/// its alpha with the land's cell light at the hand as its colour. Only the player's own hand shows it. Then the ghost
/// of every scaffold on a building site: the building it goes into, where the building stands, fading as it goes up,
/// with the land's cell light at the building as its colour
[[nodiscard]] std::vector<particles::mesh_atoms::Instance> Instances();

/// Once a frame, before the frame's draw lists are made: the workshops' preview pulse moves on by the frame's game time
/// for every workshop the frame draws, so that Instances reads the same pulse however often the lists are made
void AdvancePreviewPulse();
} // namespace openblack::graphics::scaffold_ghosts
