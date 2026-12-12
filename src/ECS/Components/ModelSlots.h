/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <entt/core/fwd.hpp>

#include "3D/ModModelSlots.h"

namespace openblack::ecs::components
{

/// A thing's choices of the mod's modular model it is drawn with (docs/wiki/sdk/api.md#a-meshes-and-textures, D16):
/// the model, by its id in the mesh cache, and each slot's chosen child and object's material. Set in the turn by a
/// mod's script, saved in the side file, and read by the drawing only, through the model they make
/// (components::DrawMesh); only a mod puts it on a thing
struct ModelSlots
{
	entt::id_type model {0};
	mod_model::Choices choices;
};

} // namespace openblack::ecs::components
