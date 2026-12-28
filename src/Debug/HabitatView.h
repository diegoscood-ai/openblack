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

#include <memory>
#include <vector>

#include <glm/vec2.hpp>

#include "Debug/HabitatShow.h"

namespace openblack::mod_habitat
{
class LandHabitat;
}

/// The grass's habitat view (docs/wiki/sdk/grass.md#placement), a debugging aid of the grass mod's placement: the land
/// around the camera's focus painted with the habitat map (mod_habitat::LandHabitat, its own, made only while the
/// view is on), as the rows' outcome or one of its values with contour lines, and the drawn waterlines and the streams
/// over it. Only with the mod loader, in debug mode, when the debug bar's Mods menu (or --habitat-view) switches it
/// on
namespace openblack::debug::habitat_view
{

/// The contour a value lies in, for the lines between neighbours: its value over the step, rounded down
[[nodiscard]] int ContourOf(float value, float step);

class View
{
public:
	View();
	~View();
	View(const View&) = delete;
	View& operator=(const View&) = delete;
	/// Draws the view on ImGui's background, when it is switched on, and its legend
	void Draw();

private:
	/// the building and path mask at a point from the footprints, fields and paths of its tile and its neighbours
	[[nodiscard]] float NotBuiltAt(glm::vec2 point) const;

	std::unique_ptr<mod_habitat::LandHabitat> _habitat;
	/// each texel's coast fade (0 to 255), for the coast view, made with its texels
	std::vector<uint8_t> _coast;
};

} // namespace openblack::debug::habitat_view
