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

#include <bitset>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <glm/vec2.hpp>

/// The mods' plants (docs/wiki/sdk/plants.md): a plant kind as the game keeps it, and where a cell grows its plants.
/// The plants are a decoration drawn only: they are placed by a hash of the cell, the kind and the plant's number, the
/// same every time, with no draw from the game's random streams, and nothing of the game reads them. Pure rules
namespace openblack::mod_plants
{

/// A plant kind a mod defined, its grounds and conditions read
struct Kind
{
	/// `<modid>:<name>`
	std::string id;
	std::string mod;
	/// its sprite's or its mesh's path in its mod (`textures/<name>`, `meshes/<name>`); one of them empty
	std::string texture;
	std::string mesh;
	/// the terrain materials it grows on, by their numbers (k_ModSdkGrounds)
	std::bitset<64> grounds;
	/// the conditions a cell meets for it, any one of them (none: every cell of its grounds): the cell's water, its
	/// coast line, and its ambient types, as the cell's flags hold them
	bool nearWater {false};
	bool nearCoast {false};
	std::bitset<16> nearAmbients;
	uint32_t density {0};
	/// its height from and to, in metres; for a flat sprite, its length along the ground
	float least {0.0f};
	float most {0.0f};
	/// a sprite that lies on the ground, on the land's slope, rather than standing upright
	bool flat {false};
};

/// A kind from a mod's definition: its grounds and conditions by their names (one a line); nothing, with the reason,
/// for a ground or a condition the game has not
[[nodiscard]] std::optional<Kind> MakeKind(std::string_view mod, std::string_view name, std::string_view texture,
                                           std::string_view mesh, std::string_view grounds, std::string_view near,
                                           int64_t density, int64_t sizeLeast, int64_t sizeMost, std::string& error,
                                           bool flat = false);

/// Whether a cell of that terrain material and flags (as sdk.world.ground gives them) grows the kind
[[nodiscard]] bool Grows(const Kind& kind, uint32_t material, uint32_t flags);

/// The land is flattened to the sea's level, 0, where it meets the sea: a plant's foot no higher than this stands on
/// the water's surface, and is left out
inline constexpr float k_SeaLevelFoot = 0.05f;
/// Whether a plant whose foot is at that height of the land grows: above the sea's surface only
[[nodiscard]] constexpr bool AboveTheSea(float ground)
{
	return ground > k_SeaLevelFoot;
}

/// A plant placed in a cell
struct Plant
{
	/// the kind, by its index in the kinds given
	size_t kind {0};
	/// its place in the game's units
	glm::vec2 position {0.0f};
	/// its height in metres, its turn about its upright in turns (0 to 1), and a shade of its colour (0 to 255)
	float height {0.0f};
	float turn {0.0f};
	uint8_t shade {0};
};

/// The plants of a cell (its x and z among the map's cells) of that ground: for each kind that grows there, its
/// density times `density` (0 to 1) plants, the fraction left given to one more plant by the hash, each placed in the
/// cell, sized between its kind's heights, turned and shaded by the hash; added to `plants`
void PlantsOf(glm::u16vec2 cell, std::span<const Kind> kinds, uint32_t material, uint32_t flags, float density,
              std::vector<Plant>& plants);

} // namespace openblack::mod_plants
