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

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "Visual/RenderPass.h"

namespace openblack::graphics
{
class Texture2D;
}

namespace openblack::ecs::systems
{

/// What a mod's settings page asks a preview to show (docs/wiki/sdk/mods.md#settings-d22): the mod and the list item
/// picked, with that item's fields' values by field name, the seconds the page has been open, and how far the player
/// turned it (radians)
struct ModPreviewRequest
{
	std::string_view mod;
	std::string_view item;
	std::span<const std::pair<std::string, int64_t>> values;
	float seconds {0.0f};
	float yaw {0.0f};
};

/// A preview's drawing: what it shows of an item, into the view given, whose camera, target and clear are the
/// previews' own. It reads no game state and writes none
class ModPreviewProviderInterface
{
public:
	virtual ~ModPreviewProviderInterface() = default;
	virtual void Draw(graphics::RenderPass view, const ModPreviewRequest& request) = 0;
};

/// The previews of the mods' list settings, by name (a list's `preview = "animal"`), drawn only while a settings page
/// that shows one is open, in a view of their own (graphics::k_ModPreviewPass, after every other) into a target of their own.
/// There only with the mods' scripts
class ModPreviewsInterface
{
public:
	/// The side of the square target, in texels
	static constexpr uint16_t k_Side = 256;

	virtual ~ModPreviewsInterface() = default;
	/// A preview's drawing, by its name; a later one of the same name takes its place
	virtual void Register(std::string name, std::unique_ptr<ModPreviewProviderInterface> provider) = 0;
	[[nodiscard]] virtual bool Has(std::string_view name) const = 0;
	/// Draws the named preview of the request into the target this frame; the target as the frame before left it (none
	/// without such a preview), shown a frame late as the temple's map is
	[[nodiscard]] virtual std::shared_ptr<const graphics::Texture2D> Draw(std::string_view name,
	                                                                      const ModPreviewRequest& request) = 0;
};

/// A preview's camera, from its yaw: it looks at a point half a metre up from k_PreviewDistance metres away, 30 degrees
/// above the ground, turned about the upright by the yaw (0 from +z)
inline constexpr float k_PreviewDistance = 4.0f;
[[nodiscard]] glm::vec3 PreviewEye(float yaw);
[[nodiscard]] glm::mat4 PreviewView(float yaw);
[[nodiscard]] glm::mat4 PreviewProjection();

} // namespace openblack::ecs::systems
