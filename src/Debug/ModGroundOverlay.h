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

#include "ModNatureLand.h"

/// The mods' ground-type overlay (docs/wiki/sdk/plants.md#the-ground-types-overlay), a debugging aid of the plant mods:
/// each land cell around the camera's focus drawn in its ground's family colour (mod_ground::FamilyOf), the ground the
/// plants read, and with its names its ground, ambient type, water and coast and the two materials it is drawn with.
/// Only with the mod loader, in debug mode, when the debug bar's Mods menu switches it on (off by default)
namespace openblack::debug::mod_ground_overlay
{

/// What the land words view shows (EngineConfig::modLandWords): nothing, each cell's biome word, its ground word, or both
enum class WordsView : uint8_t
{
	Off,
	Biome,
	Ground,
	Both,
};

/// A cell's words as the grass reads them: those of the material drawn most there (the painted first when its share is
/// at least a half, else the second), from the land's materials' words by index; none off the land's materials
[[nodiscard]] mod_nature_land::MaterialWord WordsOfCell(const mod_ground::DrawnMaterials& drawn,
                                                        std::span<const mod_nature_land::MaterialWord> words);
/// The colours of the words' views (RGBA, ImGui's order: red in the low byte), half seen through: each biome word's and
/// each ground word's, by its index (k_ModSdkBiomeWords, k_ModSdkGroundWords), grey for none
[[nodiscard]] uint32_t BiomeColour(int8_t biome);
[[nodiscard]] uint32_t GroundColour(int8_t ground);
/// A cell's fill and, in the Both view, its stripes' colour (none in the others)
struct CellColours
{
	uint32_t fill {0};
	std::optional<uint32_t> stripes;
};
[[nodiscard]] CellColours ColoursOf(WordsView view, mod_nature_land::MaterialWord words);

/// The words' view over the camera's whole view: how many cells either side of the focus it reaches (2.5 times the
/// camera's distance from its focus, at least the near view's, at most the land's side) and how many cells each drawn
/// square stands for (each square coloured by its middle cell), so at most about 49 by 49 squares are drawn whatever
/// the reach
struct WideView
{
	int reach {0};
	int step {1};
};
[[nodiscard]] WideView WideViewOf(float eyeToFocus, int landCells, int nearReach);

/// Draws the overlay on ImGui's background, when it is switched on, and the words' legend
void Draw();

} // namespace openblack::debug::mod_ground_overlay
