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

#include <map>
#include <optional>
#include <span>
#include <vector>

#include <glm/vec2.hpp>

/// The mods' grass bending around the villagers, the animals and the creature (docs/wiki/sdk/grass.md#bending): a
/// texture about the camera, each texel the push the grass's tufts there take, made on the GPU each frame from the last
/// frame's, faded, and the benders near the camera (fs_grass_bend.sc). Drawing only: nothing of it is saved, hashed or
/// read by the game. These are its CPU sides: the texture's place, the benders as the draw gives them, and the one
/// texel's rule the shader follows step for step (for the tests)
namespace openblack::graphics::grass_bend
{

/// The texture: k_Texels a side, k_TexelMetres each (128 m about the camera)
inline constexpr int k_Texels = 256;
inline constexpr float k_TexelMetres = 0.5f;
inline constexpr float k_SideMetres = static_cast<float>(k_Texels) * k_TexelMetres;
/// The most benders a frame draws, the nearest to the camera (two uniform rows each)
inline constexpr size_t k_MostBenders = 120;
/// A bender more than this above the ground under it (carried, thrown) bends nothing
inline constexpr float k_HighestBender = 2.0f;
/// A bender whose place has not moved for this long (seconds) stands still: its speed is let go
inline constexpr float k_StillAfter = 0.5f;
/// The radius each kind bends (metres): a villager's; an animal's and the creature's by their scale, within bounds
inline constexpr float k_VillagerRadius = 0.6f;
inline constexpr float k_AnimalRadiusPerScale = 1.0f;
inline constexpr float k_LeastAnimalRadius = 0.5f;
inline constexpr float k_MostAnimalRadius = 3.0f;
inline constexpr float k_CreatureRadiusPerScale = 5.0f;
inline constexpr float k_LeastCreatureRadius = 3.0f;
inline constexpr float k_MostCreatureRadius = 8.0f;

/// The kinds that bend the grass, and the radius each bends at a scale (its Transform's): a villager the same whatever its
/// scale
enum class Kind : uint8_t
{
	Villager,
	Animal,
	Creature,
};
[[nodiscard]] float RadiusOf(Kind kind, float scale);
/// A creature's: its body's radius on the ground as it is drawn (CreatureDrawPose::radius), within the creature's bounds;
/// by its scale (RadiusOf) for a body made without its measures
[[nodiscard]] float CreatureRadiusOf(std::optional<float> bodyRadius, float scale);

/// The most the texture's centre lies ahead of the camera's ground point, towards its focus (metres): the square then
/// still reaches k_SideMetres / 2 - k_MostAhead behind the camera's foot
inline constexpr float k_MostAhead = 48.0f;
/// The texture's centre for a camera over a ground point looking at a focus on the land: the focus, or the point
/// k_MostAhead from the camera's foot along the way to it when it is farther (B&W's camera sits high and looks ahead:
/// the grass the player sees lies about its focus, not under the camera)
[[nodiscard]] glm::vec2 CentreFor(glm::vec2 cameraGround, glm::vec2 focusGround);
/// The texture's corner (its least x and z, metres) for a centre: half its side before it, snapped to whole texels so
/// its texels never swim as the camera moves
[[nodiscard]] glm::vec2 CornerFor(glm::vec2 centre);

/// A bender as the texture takes it: its place along the ground, the radius it bends and its speed (metres a second)
struct Bender
{
	glm::vec2 at {0.0f};
	float radius {0.0f};
	glm::vec2 velocity {0.0f};
};

/// The benders' speeds between frames: each one's last place and how long it has stood there; by its entity's number,
/// so the same frames give the same speeds whatever order the registry walks
class Tracks
{
public:
	/// A bender this frame: its speed from its last move (its place's step over the time since the step before),
	/// held while it stands, let go after k_StillAfter
	[[nodiscard]] glm::vec2 Step(uint32_t id, glm::vec2 at, float seconds);
	/// Those not seen since the last Forget are let go (a villager gone, a land changed)
	void Forget();

private:
	struct Track
	{
		glm::vec2 at {0.0f};
		glm::vec2 velocity {0.0f};
		float standing {0.0f};
		bool seen {false};
	};
	std::map<uint32_t, Track> _tracks;
};

/// The benders a frame draws: those within the texture (the square from `corner`), the nearest k_MostBenders to the
/// camera's ground point, nearer first (ties by their order in the list): the trail the eye reads is the one near the
/// camera, whatever the square's centre
[[nodiscard]] std::vector<Bender> NearestIn(std::span<const Bender> benders, glm::vec2 corner, glm::vec2 cameraGround);

/// The share of the push kept after `seconds` (the hand's return, exp(-4 x seconds))
[[nodiscard]] float FadeOver(float seconds);

/// One texel's push (fs_grass_bend.sc step for step): the last frame's there, faded, against each bender's, the longest
/// kept. A bender pushes a texel within its radius away from its centre and along its speed (fully along from 10 m/s),
/// the more the nearer, times `strength`; each push at most 1 long (the tuft's top moves at most 0.6 of its height)
[[nodiscard]] glm::vec2 PushAt(glm::vec2 point, glm::vec2 faded, std::span<const Bender> benders, float strength);

} // namespace openblack::graphics::grass_bend
