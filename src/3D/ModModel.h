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
#include <span>
#include <string_view>

#include <L3DFile.h>

#include "ModSdk/ModSdkModel.h"

/// A mod's model, as the mod loader library imported it from its .glb (src/ModSdk/ModSdkModel.h), made into the game's
/// own mesh form, so that the game's code draws, picks and boxes it as one of its own (docs/wiki/sdk/game-data.md)
namespace openblack::mod_model
{

/// The bone a skin's joint stands for, by the joint's name: one ending in `_b` and three digits is that bone of the
/// original's mesh (`BW_s00_b004` its bone 4), as the modders' tools name them; nothing for another
[[nodiscard]] std::optional<uint16_t> BoneOfJoint(std::string_view name);

/// The model as an L3D mesh made in memory: each submesh of every level of detail, each primitive's material textured
/// with the texture of its image (the id `textures` gives at the image's index) or, with none, smooth in its colour; a
/// blended material for a blended primitive and a cut-out one for a masked one.
/// With `bones`, an original mesh's skeleton (a variant's base's), a skinned model is skinned onto it, so that the
/// original's clips move it: each submesh takes the skeleton, each vertex goes to the bone its joint stands for (the
/// first bone for a joint that stands for none or a vertex without one), placed in that bone's rest frame, and each
/// primitive's vertices are put in runs of one bone. One vertex, one bone: the weights beyond the strongest joint
/// are not kept. Without `bones`, or for a model without a skin, the mesh has no skeleton
[[nodiscard]] l3d::L3DFile ToL3D(const ModSdkModel& model, std::span<const uint32_t> textures,
                                 std::span<const l3d::L3DBone> bones = {});

} // namespace openblack::mod_model
