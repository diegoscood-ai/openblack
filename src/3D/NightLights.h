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

#include <functional>
#include <span>
#include <vector>

#include <entt/entity/fwd.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace openblack
{
class DayNightClock;

namespace land_light
{
class BlockMarks;
} // namespace land_light

namespace night_lights
{

/// One draw of a number in [a, b) from the C runtime's stream (game_random::crt::Random in the game)
using Draw = std::function<float(float a, float b)>;

/// The window colour a house's draw gives its mesh object, a grey 0xFFgggggg for its window submeshes (L3D isWindow)
/// at night, or 0 when they are lit normally (day, or nobody at home). The windows are drawn unlit in that flat
/// colour, which flickers a little and has a per-house time offset from the position. vs_object gets it by
/// argb_colour::PackInstanceWindow.
[[nodiscard]] uint32_t WindowColour(const DayNightClock& clock, const glm::vec3& position, bool someoneHome);

/// The mean of the bytes of the light-table base colour (0..1 per channel), each rounded to a whole byte
[[nodiscard]] float LandColourMean(const glm::vec3& baseColour);
/// Whether the land is dark enough for the lights: the mean of the base colour's bytes under 120
[[nodiscard]] bool IsDark(const glm::vec3& baseColour);

/// Strength 0..255 of the village lights by script time: off from 7 to 16.5 h, fading in over
/// 16.5..17.5 h and out over 6..7 h
[[nodiscard]] float VillageLightIntensity(float scriptHour);

/// The land cells the lights are stamped into, in place: `cells` this frame's cells as the drawn blocks' copies hold
/// them (land_light, after the stamps), `undrawn` as the undrawn blocks' copies hold them, the island's cell map
/// layout, their luminosity byte (byte 3) written directly like the original's stamp; the blocks drawn this frame
/// (block x * blocksASide + block z; empty, every block), the green of light table[255], and the marks of the blocks
/// whose copies a light writes (land_light::BlockMarks::MarkCells over its cells)
struct LightCells
{
	glm::ivec2 firstCell {0}; ///< global cell of index 0
	glm::ivec2 size {0};
	std::vector<uint32_t>* cells {nullptr};
	std::vector<uint32_t>* undrawn {nullptr};
	std::span<const uint8_t> drawn {};
	/// the land's blocks a side, which `drawn` is laid on (entry block x * side + block z; 32 on the original's maps)
	int blocksASide {32};
	uint8_t fullLightGreen {255};
	land_light::BlockMarks* written {nullptr};
};

/// One cell's light: `v` the image's value at the cell, `own` its loaded luminosity, `k` the threshold's factor. The
/// cell's own block's copy (`own block`) decides: at or under its threshold the value becomes that copy's byte, else the
/// copy takes it when it is lit land (48 or more) or darker than it. Every other copy of the cell (`other`, the copies
/// of the blocks of the other kind, drawn or not) then takes that value by the same test against its own byte
void LightCell(int v, int own, int k, uint8_t& ownBlock, uint8_t* other) noexcept;

/// An 8-bit N x N light image, remapped at load like the landscape does: min(47, trunc(v * 48 / 255 + 0.5))
struct LightImage
{
	int side {0};
	std::vector<uint8_t> texels;
};
[[nodiscard]] LightImage LoadLightImage(const std::vector<uint8_t>& raw);

/// Stamps the image into the cells from world (x, z) (its first texel, one texel per cell) with
/// strength 0..1. A lit cell uses light-table entries 0..47 (the warm ramp); dim texels leave bright land as it is.
void StampLight(const LightImage& image, float x, float z, float intensity, LightCells& cells);

/// The hand light, the village lights, the lanterns on/off and the lantern flames and glow, every frame after the
/// cloud shadows: stamps into `cells` and updates the lantern sprites (ecs::systems::VillageLightSystem). While it is
/// dark the lights flicker first, drawing from `random` (Flicker).
/// @param milliseconds game time of this frame (0 while paused)
/// @param baseColour light-table base colour of this frame, 0..1
/// @return whether the land was dark enough for the lights (IsDark)
bool Update(float milliseconds, float scriptHour, const glm::vec3& baseColour, LightCells& cells, const Draw& random);

/// Forgets the lights and their sprites (new map)
void Clear();
/// Forgets the light of `lantern` and its sprites at once, with no draws
void Forget(entt::entity lantern);

} // namespace night_lights
} // namespace openblack
