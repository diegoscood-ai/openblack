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

#include <glm/vec3.hpp>

#include "Graphics/Haze.h"
#include "Graphics/RegionOnScreen.h"

/// Mist objects that are not map mists (e.g. the weather's storm puffs): the caller keeps its own objects and submits
/// them every frame; they are culled, sorted back to front with the map mists and the blended models, and drawn by the
/// same mist draw (Renderer::DrawMist, RendererMists.cpp).
namespace openblack::mists
{
struct MistDesc
{
	glm::vec3 position; ///< the object's position (the dome's centre)
	float size;         ///< the mesh scale
	uint32_t colour;    ///< ARGB; the alpha is colour >> 24, nothing is drawn with 0
	/// The effect flag (set when k != 1): the effect branch, size shrunk to size / (1 + (k - 1)(1 - |dy| / |d|)) along
	/// local Y and Z, lit from straight above with ambient 210, atlas rows 2-3; without it the plain size, the colour
	/// times the land light under it plus the haze, the models' light, atlas rows 0-1
	bool edgeShrink;
	float k;
	int counter; ///< 0..900: the atlas frame is frame_anim::MistCell, (c / 20) & 15; the caller advances it
	             ///< (the draw adds trunc(frame ms * 0.255) only while the object is on screen: InView)
	/// The specular, D3DCOLOR ARGB: the vertices' specular, added to texture x diffuse (D3DRS_SPECULARENABLE). Only the
	/// effect branch keeps it (the normal branch replaces it with the haze); the storm clouds' lightning glow
	/// (the cloud-gathering rule)
	uint32_t specular {0};
	/// The particle atom it was described from (a particle effect's mist), by which a Sorted effect's walk finds it;
	/// none for the others
	const void* source {nullptr};
};

/// Draws this mist in the current frame only (call it every frame, before the scene is drawn)
void Submit(const MistDesc& mist);
/// The game's on-screen test of a mist: a box of centre 0 under the mist's matrix, so centred on its position, whose
/// radius is the sphere's (the mesh's radius x size x 0.55), through the region test (region_on_screen::SphereOnScreen):
/// the eye inside it counts, then the radius projected round the centre against the screen's four edges; no far plane
[[nodiscard]] inline bool OnScreen(const graphics::region_on_screen::ScreenView& view, const glm::vec3& position,
                                   float sphereRadius)
{
	return graphics::region_on_screen::SphereOnScreen(view, position, sphereRadius, position);
}
/// The visibility test that Submit's mists get when they are drawn: OnScreen on the game camera's view, of radius the
/// mesh's radius x size x 0.55. Only such a mist goes to the Z-sorter, so only its Draw advances its animation counter
/// (frame_anim::MistClock): a caller keeping that counter advances it when this is true. True without a camera, a
/// window or a sky (tests). (approximate) the game camera at update time, not the camera of the pass that draws it (the
/// same one in a frame); the radius taken as the mesh's box half diagonal. `view` is ViewNow's, taken once for the
/// pass's mists (the camera does not move between them)
[[nodiscard]] bool InView(const std::optional<graphics::region_on_screen::ScreenView>& view, const glm::vec3& position,
                          float size);
/// The game camera's view InView tests against; none without a camera or a window
[[nodiscard]] std::optional<graphics::region_on_screen::ScreenView> ViewNow();
/// InView on the view now (the map mists' test, MistSystem)
[[nodiscard]] bool InView(const glm::vec3& position, float size);

/// How a mist is lit
enum class Light : uint8_t
{
	/// The effect branch (MistDesc::edgeShrink): from straight above (k_LightFromAbove), ambient 210, no land light
	FromAbove,
	/// The normal branch on a lit land: its colour times the land's light where it stands, the land cells' colour
	/// (hazed) added (LitByLand), then the models' light
	Land,
	/// The normal branch without the land's light: its own colour under the frame's light
	Frame,
};
[[nodiscard]] constexpr Light LightOf(bool edgeShrink, bool landLit)
{
	if (edgeShrink)
	{
		return Light::FromAbove;
	}
	return landLit ? Light::Land : Light::Frame;
}
/// The effect branch's light, straight above the world
inline constexpr glm::vec3 k_LightFromAbove {0.0f, 500000.0f, 0.0f};

/// A mist lit by the land, as 0 to 255 values: its colour times the land's light under it, byte by byte (trunc(c l /
/// 255), after the haze has darkened that light), and its specular the land cells' colour there with the haze colour
/// added, which adds to its light
struct LandLit
{
	glm::vec3 rgb;
	glm::vec3 specular;
};
[[nodiscard]] LandLit LitByLand(uint32_t colour, uint32_t landLight, uint32_t cellsColour,
                                const graphics::haze::Params& hazeParams, float depth);
} // namespace openblack::mists
