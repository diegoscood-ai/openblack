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

#include <entt/core/fwd.hpp>

// Which parts of a model the scene draws, and how brightly the land's light lights a model. Pure: values only.
namespace openblack::graphics::submesh_draw
{

/// Whether the scene draws a part of a model: never a collision-only part, only a part of the status the draw takes
/// (mesh_status::Drawn), and only a part of the level of detail the draw takes (`levelBit` of its level of detail mask,
/// bit 0 for the first), but for a window part, which has no level of detail bits and shows by its instance's windows
[[nodiscard]] constexpr bool Drawn(bool physics, bool statusDrawn, uint32_t lodMask, bool window, uint32_t levelBit = 1)
{
	return !(physics || !statusDrawn || ((lodMask & levelBit) == 0 && !window));
}

/// How much brighter than the land's light a model is lit: the hand half again, anything else as it is
[[nodiscard]] constexpr float LightBoost(entt::id_type meshId, entt::id_type handMeshId)
{
	return meshId == handMeshId ? 1.5f : 1.0f;
}

/// Whether a model is lit by the posed models' own rule (model_light AnimatedIntensity) rather than the other models':
/// the hand's body, as the original poses the hand as it does its other animated models; a creature's body takes it
/// through CreatureBodyPosedLight
[[nodiscard]] constexpr bool PosedLight(entt::id_type meshId, entt::id_type handMeshId)
{
	return meshId == handMeshId;
}

/// Whether a creature's body draw is lit by the posed models' own rule: the original poses the body as its other
/// animated models, so it is, with the switch on, but for its reflection in the sea, which the original draws unlit
[[nodiscard]] constexpr bool CreatureBodyPosedLight(bool reflection, bool switchOn)
{
	return switchOn && !reflection;
}

/// Whether a model's triangles are drawn turned round: the hand's when its matrix mirrors it (its determinant below
/// 0), as the original turns every triangle of the hand round as it mirrors it; never any other model's
[[nodiscard]] constexpr bool TrianglesTurnedRound(entt::id_type meshId, entt::id_type handMeshId, float determinant)
{
	return meshId == handMeshId && determinant < 0.0f;
}

} // namespace openblack::graphics::submesh_draw
