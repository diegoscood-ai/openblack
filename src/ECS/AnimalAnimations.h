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

#include <entt/entity/fwd.hpp>

#include "Enums.h"

namespace openblack::ecs
{

/// The animals' clips (docs/wiki/beings/animation.md#which-clip-plays, docs/wiki/beings/animal-life.md#clips-per-species): an
/// animal's clip always comes from the species' function of the state (the animal state table, no info.dat fallback); -1 keeps
/// the clip playing. There are no into / out-of clips for animals.

/// The ANM_ index for the animal's top state, -1 = keep the current clip
[[nodiscard]] int32_t AnimalAnimId(entt::entity entity);
/// Cut to that clip (from 0 with `reset`); the same clip is not restarted
void SetAnimalAnim(entt::entity entity, int32_t clip, bool reset);
/// The state's clip, on every top state change
void SetAnimalStateAnim(entt::entity entity);

/// A new animal's first clip, as it is made (ecs::living::AnimalFirstClip): the species' stand clip from the start, or
/// a bird's move clip, with that clip's draw, keeping its time
void SetFirstAnimalClip(entt::entity entity);
/// The speed by which an animal's or a bird's clip plays this frame, as the original draws it
/// (docs/wiki/beings/animation.md#the-clips-advance-by-the-ground): while it moved during the last turn, its whole
/// speed (map units a turn), by which a clip with a stride plays the ground it covers (ecs::villager_clips::FramePlay),
/// whether or not that speed is what it moved; none while it did not move, and the clip plays by the frame's
/// milliseconds
[[nodiscard]] constexpr std::optional<uint16_t> AnimalGroundSpeed(bool movedLastTurn, uint16_t speed)
{
	return movedLastTurn ? std::optional<uint16_t>(speed) : std::nullopt;
}
/// Whether an animal's clip stays where it is this frame because the player's hand holds it
/// (docs/wiki/beings/animal-life.md#openblack): the ground animals' draw leaves their clip alone while the
/// hand holds them, and the hand's own draw of what it holds does not move it either; the birds' (and the vulture's)
/// and the spell wolf's draws have no such test, so their clips play on in the hand
[[nodiscard]] bool AnimalClipHeldStill(AnimalInfo type, bool inTheHand) noexcept;
/// The flock miracle's wolf's own clip for a state (its top state's number), where it is not the plain wolf's: it
/// runs whatever its speed, and plays the run again dying and dead (docs/wiki/beings/animal-life.md#openblack); none
/// for the states whose clip is the plain wolf's
[[nodiscard]] std::optional<int32_t> SpellWolfOwnClip(uint8_t topState) noexcept;
/// The species' stand clip of an animal (its base species' for a puzzle or spell one), -1 for none: the clip a new
/// ground animal is made in, which the animals' preview plays
[[nodiscard]] int32_t AnimalStandClip(AnimalInfo type) noexcept;
/// Every frame: new animals get their clip, and every animal and bird the speed its clip plays by (AnimalGroundSpeed)
void UpdateAnimalAnimations();

} // namespace openblack::ecs
