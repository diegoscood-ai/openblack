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

#include "Enums.h"
#include "Graphics/MeshDetail.h"

/// Which things the top detail level thins far off (the user's choice of 2026-12-17): villagers, animals and birds,
/// bushes, flowers and a field's crop fade out over the far end of the distance bands at the most reach, and past it
/// are not drawn as a mesh. Buildings, the temple, creatures, miracles and everything else are always drawn. Pure:
/// values only.
namespace openblack::graphics::far_thinning
{

/// The reach every thinned thing's fade is set by, however small it is: the bands' most
inline constexpr float k_Reach = mesh_detail::k_MostReach;

/// Whether a tree of this kind is a bush, which is thinned
[[nodiscard]] constexpr bool ThinnedTree(TreeInfo type) noexcept
{
	return type == TreeInfo::Bush || type == TreeInfo::BushA || type == TreeInfo::BushB;
}

/// How a thinned thing is drawn this frame
enum class Thinning : uint8_t
{
	Whole,
	Fading,
	Gone,
};

/// A thinned thing's way at a depth into the view: whole short of its fade, fading through it, gone past it
[[nodiscard]] constexpr Thinning Of(const mesh_detail::Choice& band) noexcept
{
	if (!band.mesh.has_value())
	{
		return Thinning::Gone;
	}
	return band.alpha.has_value() ? Thinning::Fading : Thinning::Whole;
}

} // namespace openblack::graphics::far_thinning
