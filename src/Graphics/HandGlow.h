/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cmath>
#include <cstdint>

#include <array>
#include <optional>
#include <span>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Graphics/ArgbColour.h"
#include "Graphics/ModelLight.h"
#include "Magic/Hand/HandMagicFX.h"

/// The glow over a hand holding a miracle as one draw for the renderer (Renderer::DrawHandGlow): the hand's own mesh,
/// posed and shaped as the hand is, drawn once more over itself right after it, every primitive added (mode 13) with
/// the flow's texture in place of its skin, one cell of the flow's 8 x 4 sheet at a time, in the player's colour at
/// the glow's strength, lit as the original's animated models are and culled one-sided. Wiki:
/// docs/wiki/magic/hand-casting.md#the-hand.
namespace openblack::graphics
{

/// The glow is drawn only while its strength is above this
inline constexpr float k_HandGlowShown = 0.01f;
/// The flow's sheet: 8 cells across, each an eighth of the sheet across and down
inline constexpr int k_HandGlowSheetColumns = 8;
inline constexpr float k_HandGlowCellSize = 0.125f;

/// One draw of the hand's glow
struct HandGlowDraw
{
	/// The glow's strength as the alpha of the hand's colour while it is drawn: 255 times it with the fraction dropped
	/// (204 for 0.8)
	uint8_t alpha {0};
	/// The cell of the flow's sheet this frame, column + 8 x row
	uint8_t cell {0};
	/// The player's colour, 0x00RRGGBB
	uint32_t rgb {0};
};

/// The cell of the flow's sheet a texture offset of whole eighths shows (magic::hand_fx::Glow::uvOffset)
[[nodiscard]] inline uint8_t HandGlowCell(glm::vec2 uvOffset) noexcept
{
	const auto column = static_cast<int>(std::lround(uvOffset.x / k_HandGlowCellSize));
	const auto row = static_cast<int>(std::lround(uvOffset.y / k_HandGlowCellSize));
	return static_cast<uint8_t>(column + (k_HandGlowSheetColumns * row));
}

/// The draw of the hand's glow in a player's colour (0xAARRGGBB, its alpha not read), or none while the glow's strength
/// is a hundredth or less (nothing in the hand)
[[nodiscard]] inline std::optional<HandGlowDraw> HandGlowOf(const magic::hand_fx::Glow& glow, uint32_t playerArgb) noexcept
{
	if (glow.alpha <= k_HandGlowShown)
	{
		return std::nullopt;
	}
	constexpr float k_ByteMax = 255.0f;
	return HandGlowDraw {
	    .alpha = static_cast<uint8_t>(glow.alpha * k_ByteMax),
	    .cell = HandGlowCell(glow.uvOffset),
	    .rgb = playerArgb & 0x00FFFFFFu,
	};
}

/// The glow's instance row (the five columns vs_object.sc reads) from the hand's, as the hand's own row goes to the GPU:
/// the hand is drawn from its bones as finished in the world, so its matrix is the identity, the columns' w (its texture
/// offset among them) kept; its specular and flags as they are, its colour the player's in place of the land's light,
/// and its alpha the glow's in place of the hand's own
[[nodiscard]] inline std::array<glm::vec4, 5> HandGlowRow(const glm::mat4& handRow, const glm::vec4& handColours,
                                                          const HandGlowDraw& glow) noexcept
{
	constexpr float k_ByteMax = 255.0f;
	const glm::mat4 identity(1.0f);
	std::array<glm::vec4, 5> row {identity[0], identity[1], identity[2], identity[3], handColours};
	for (size_t column = 0; column < 3; ++column)
	{
		row.at(column).w = handRow[static_cast<glm::length_t>(column)].w;
	}
	// the first column's w is how far the object has faded, 1 - its alpha
	row[0].w = 1.0f - (static_cast<float>(glow.alpha) / k_ByteMax);
	argb_colour::PackInstanceColour(row[4], glow.rgb);
	return row;
}

/// What vs_object.sc's u_window.z carries for the glow: 1 + the cell; -1 for a draw lit by the posed models' rule
/// (the hand's body); 0 for every other draw
[[nodiscard]] constexpr float HandGlowWindowZ(std::optional<uint8_t> cell, bool posedLight = false) noexcept
{
	if (cell.has_value())
	{
		return 1.0f + static_cast<float>(*cell);
	}
	return posedLight ? -1.0f : 0.0f;
}

/// The light the posed hand's vertices take, worked out on the CPU as the object shader does it (for a readout): for each
/// vertex, the light from its bone's origin brought into the bone's space through the world bone matrix's adjugate
/// (its sign by the determinant) and made unit, met with the vertex's own bind-pose normal by the animated rule. A
/// vertex whose bone has no matrix, or a light with no direction from it, takes the rule's floor
[[nodiscard]] inline std::vector<int> PosedHandIntensities(std::span<const glm::vec3> normals, std::span<const uint16_t> bones,
                                                           std::span<const glm::mat4> worldBones, glm::vec3 light)
{
	std::vector<int> intensities;
	intensities.reserve(normals.size());
	for (size_t i = 0; i < normals.size(); ++i)
	{
		const size_t bone = i < bones.size() ? bones[i] : 0;
		if (bone >= worldBones.size())
		{
			intensities.push_back(model_light::AnimatedIntensity(0.0f));
			continue;
		}
		const glm::mat4& m = worldBones[bone];
		const glm::vec3 axisX(m[0]);
		const glm::vec3 axisY(m[1]);
		const glm::vec3 axisZ(m[2]);
		const glm::vec3 toLight = light - glm::vec3(m[3]);
		const glm::vec3 row0 = glm::cross(axisY, axisZ);
		const glm::vec3 row1 = glm::cross(axisZ, axisX);
		const glm::vec3 row2 = glm::cross(axisX, axisY);
		glm::vec3 local(glm::dot(row0, toLight), glm::dot(row1, toLight), glm::dot(row2, toLight));
		if (glm::dot(axisX, row0) < 0.0f)
		{
			local = -local;
		}
		const float lengthSquared = glm::dot(local, local);
		local = lengthSquared > 0.0f ? local / std::sqrt(lengthSquared) : glm::vec3(0.0f);
		intensities.push_back(model_light::AnimatedIntensity(model_light::AnimatedFacingOf(normals[i], local)));
	}
	return intensities;
}

} // namespace openblack::graphics
