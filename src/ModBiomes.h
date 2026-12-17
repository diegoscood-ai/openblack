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

#include <array>
#include <optional>
#include <string_view>

#include <glm/vec3.hpp>

/// The biomes the mods' plants grow by (docs/wiki/sdk/plants.md#biomes): where on a land a place is, read from the
/// land's own data only (the colour the land draws there, its altitude and slope, its water and coast, its ambient type
/// and the climate's temperature), so that any land, one made with an editor too, sorts every place into one. Pure:
/// no game state, tested with synthetic places
namespace openblack::mod_biomes
{

/// What a drawn colour (0 to 1) is like, each 0 to 1: how green, how brown or dry, how light, how much like sand, how
/// dark, and whether near white (a light grey with hardly any colour)
struct Measures
{
	float green {0.0f};
	float brown {0.0f};
	float light {0.0f};
	float sand {0.0f};
	float dark {0.0f};
	bool nearWhite {false};
};
[[nodiscard]] Measures MeasuresOf(glm::vec3 colour);

enum class Biome : uint8_t
{
	Water,
	Snow,
	Mountain,
	Beach,
	Desert,
	Forest,
	Meadow,
	Generic,
	/// dark ground, neither green nor of a bright colour: a volcanic land's ash and rock, bare (k_VolcanicValue)
	Volcanic,
};
/// The biomes by name, in their order: the names a plant kind's `biomes` takes
inline constexpr std::array<std::string_view, 9> k_BiomeNames = {"water",  "snow",   "mountain", "beach",   "desert",
                                                                 "forest", "meadow", "generic",  "volcanic"};
[[nodiscard]] std::optional<Biome> BiomeNamed(std::string_view name);

/// A place as the biomes read it
struct Place
{
	/// the colour the land draws there, its two materials mixed by their weights (no light)
	glm::vec3 colour {0.0f};
	/// the land's altitude units (0 to 255) and its slope in degrees
	float altitude {0.0f};
	float slope {0.0f};
	/// metres to the nearest fresh water (still or running; large when none is near)
	float freshWater {1.0e6f};
	bool water {false};
	bool coast {false};
	/// the cell's ambient type (k_ModSdkAmbients' index)
	uint32_t ambient {0};
	/// the climate's temperature there (degrees), when the land has one
	std::optional<float> temperature;
	/// the place is on a volcanic land (IsVolcanicLand): its generic ground is volcanic too
	bool volcanicLand {false};
	/// the sea is within k_SeaShoreDistance of it (its cells at the sea's level, or off the land's blocks)
	bool nearSea {false};
};
/// How near the sea sand is the beach and not the desert, whatever its cell's ambient type (user, 2026-12-15: a
/// desert kind never by the sea)
inline constexpr float k_SeaShoreDistance = 40.0f;
/// A desert land (user, 2026-12-15: the cacti only on desert lands): more than this share of its land's cells is the
/// desert below k_MountainAltitude (sand away from the sea). Of the original's lands only the Egyptian (55%), the Aztec
/// (37%) and the African (23%) are; the story's are 2% to 8%
inline constexpr float k_DesertLandShare = 0.2f;
[[nodiscard]] bool IsDesertLand(uint32_t desertCells, uint32_t cells);

/// The altitude from which a grey ground counts as a mountain's (and a brown one on a hillside, k_MountainBrownSlope),
/// the slope from which a grey or brown one does anywhere, and how near fresh water sand is a shore; below this
/// temperature a near-white ground is snow
inline constexpr float k_MountainAltitude = 120.0f;
inline constexpr float k_SnowAltitude = 150.0f;
inline constexpr float k_MountainSlope = 35.0f;
/// High up, the slope from which a brown ground is a mountain's: flatter, a high plateau's dry earth is not
inline constexpr float k_MountainBrownSlope = 15.0f;
inline constexpr float k_ShoreDistance = 20.0f;
inline constexpr float k_SnowTemperature = 3.0f;
/// Volcanic ground (user, 2026-12-14: the Demon land bare): a colour no lighter than this value (0 to 1), not green, and
/// either of little saturation (below k_VolcanicSaturation) or of a red to orange hue (to k_VolcanicHueTo degrees) or a
/// purple to red one (from k_VolcanicHueFrom)
inline constexpr float k_VolcanicValue = 0.35f;
inline constexpr float k_VolcanicSaturation = 0.25f;
inline constexpr float k_VolcanicHueTo = 40.0f;
inline constexpr float k_VolcanicHueFrom = 300.0f;

/// Whether a drawn colour (0 to 1) is a volcanic ground's (k_VolcanicValue)
[[nodiscard]] bool IsVolcanic(glm::vec3 colour);

/// A volcanic land (user, 2026-12-15: the Demon land's ground all volcanic, no plants or a few dry bushes): one whose
/// cells read volcanic (IsVolcanic of their drawn colour) are more than this share of its cells above the sea. Its
/// generic ground, the dark brown dirt among its ash, is volcanic too. Of the game's lands only the Demon land is one
/// (86% of its cells volcanic; the Ultimate skirmish land 9.8%, Land 1 to 5 at most 1.1%)
inline constexpr float k_VolcanicLandShare = 0.5f;
[[nodiscard]] bool IsVolcanicLand(uint32_t volcanicCells, uint32_t cells);

/// The biome of a place, the first that fits: water; near-white and cold (an arctic ambient, high up or below
/// k_SnowTemperature) snow; dark and not green nor bright (IsVolcanic) volcanic; grey high up, grey or brown steep, or brown
/// high up on a hillside, a mountain; sand by the sea or fresh water a beach, else a desert; dark green or green in a jungle a
/// forest; green a meadow; and generic ground for every other, volcanic on a volcanic land (Place::volcanicLand)
[[nodiscard]] Biome BiomeOf(const Place& place);

} // namespace openblack::mod_biomes
