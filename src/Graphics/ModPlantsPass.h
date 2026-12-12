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

#include <array>
#include <functional>
#include <map>
#include <set>
#include <vector>

#include <bgfx/defines.h>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

/// The mods' plants' pass (docs/wiki/sdk/plants.md#the-pass): the plants of the cells about the camera, kept between
/// frames. A cell's plants are made once, as it comes within the drawing distance, and dropped as it goes out of it;
/// everything is made again only when the land, the plant kinds or the density change. Drawing only: nothing of the
/// game reads it, it is never saved or hashed, and it draws from no random stream. The kept cells are pure rules,
/// tested without a renderer
namespace openblack::graphics::mod_plants_pass
{

/// A plant as the pass draws it: its kind, and its instance's two rows (vs_plant.sc): its foot and height, and its
/// width, shade and bend (zw: its top's offset along the ground); a mesh kind's plant its turn about its upright too
/// (0 to 1)
struct PlacedPlant
{
	size_t kind {0};
	glm::vec4 foot {0.0f};
	glm::vec4 look {0.0f};
	float turn {0.0f};
	/// a flat sprite's third row: its turn's cosine and sine, and the land's slope under it along x and z; all 0 for an
	/// upright one
	glm::vec4 lying {0.0f};
};

/// A flat sprite's third row, from its turn (0 to 1) and the land's height either side of its foot along x and z, a
/// metre apart
[[nodiscard]] glm::vec4 LyingOf(float turn, glm::vec2 heightsAlongX, glm::vec2 heightsAlongZ);

/// A mesh plant's instance row as the models' instanced draw takes it (vs_object.sc's five columns): turned about its
/// upright and scaled to its height (the mesh `meshHeight` tall), its top offset by its bend (a shear along the
/// ground, growing with the height), at its foot, in the land's light with no colour of its own
[[nodiscard]] std::array<glm::vec4, 5> MeshRowOf(const PlacedPlant& plant, float meshHeight);

/// The sprites' draw state: cut out and written in depth, tested as the land and every opaque thing are, with the
/// renderer's inverted depth (nearer is greater), so the land in front hides them and they hide what is behind
inline constexpr uint64_t k_SpriteState =
    BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_GREATER | BGFX_STATE_MSAA;

/// The player's hand as it bends the plants: its point over the ground, how high above it, its speed along the
/// ground (units a second), and the grass mod's settings, the radius (units) and the strength (1 the full)
struct HandPush
{
	glm::vec2 point {0.0f};
	float above {0.0f};
	glm::vec2 velocity {0.0f};
	float radius {3.0f};
	float strength {1.0f};
};

/// The hand bends no plant from higher than this above the ground, and pushes them along fully from this speed
inline constexpr float k_HandBendHeight = 4.0f;
inline constexpr float k_HandFullSpeed = 10.0f;
/// The most a plant's top moves, for its height
inline constexpr float k_MostBend = 0.6f;

/// Where the hand bends a plant's top, from its foot and its height: away from the hand's point and along its movement,
/// the more the nearer the plant and the lower the hand, nothing beyond the radius; at most k_MostBend of its height
[[nodiscard]] glm::vec2 HandBend(glm::vec2 foot, float height, const HandPush& push);

/// A bend a frame of `seconds` later: towards a stronger push quickly, back towards a weaker one (to upright) as a spring
[[nodiscard]] glm::vec2 SpringBend(glm::vec2 current, glm::vec2 target, float seconds);

/// How far and how thick the plants are drawn, from the settings
struct View
{
	/// in the game's units
	float distance {60.0f};
	/// 0 to 1
	float density {1.0f};

	bool operator==(const View&) const = default;
};

/// The cells within a distance of a point, a cell 10 across, by their centres; nearest first, the first of equals the
/// lower z then the lower x, all on the 512 by 512 map
[[nodiscard]] std::vector<glm::u16vec2> CellsWithin(glm::vec2 point, float distance);

class PlantCache
{
public:
	/// The cells kept made up to date for a camera at `point`: all made again when `token` (the land and the kinds) or
	/// the view's density changed since the last update; the cells out of the distance dropped; at most `mostNew` of the
	/// cells that came within it made (`grow`), the nearest first, the others on the next updates. True when the kept
	/// cells changed
	bool Update(glm::vec2 point, View view, uint64_t token, size_t mostNew,
	            const std::function<std::vector<PlacedPlant>(glm::u16vec2)>& grow);
	void Clear();

	/// The kept cells' plants, by the cell's number (x times 512 plus z)
	[[nodiscard]] const std::map<uint32_t, std::vector<PlacedPlant>>& Cells() const { return _cells; }

	/// The plants a frame of `seconds` later bent by the hand: those within its radius towards their bend
	/// (HandBend), those bent before and now out of it back up (SpringBend), the others untouched
	void Bend(const HandPush& push, float seconds);

private:
	std::map<uint32_t, std::vector<PlacedPlant>> _cells;
	/// the cells with a plant still bent
	std::set<uint32_t> _bent;
	uint64_t _token {0};
	float _density {-1.0f};
};

} // namespace openblack::graphics::mod_plants_pass
