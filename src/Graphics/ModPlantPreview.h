/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <array>

#include <bgfx/bgfx.h>

#include "ECS/Systems/ModPreviewsInterface.h"
#include "Graphics/UniqueHandle.h"

namespace openblack::graphics
{

/// The Mods tab's preview of a plant kind, a list setting's `preview = "plant"` (docs/wiki/sdk/plants.md): the kind
/// picked, with its own settings as the page has them, on a 4 by 4 m patch of its biome's ground, swaying in a gentle
/// wind (mod_plants::PreviewPlantsOf). Its buffers and its white texture are its own, made on its first draw and let
/// go with the previews, before the renderer shuts bgfx down. A mesh kind's plants are its models, drawn as the land's
/// plant meshes are under the plants' wind
class ModPlantPreview final: public ecs::systems::ModPreviewProviderInterface
{
public:
	void Draw(RenderPass view, const ecs::systems::ModPreviewRequest& request) override;

private:
	UniqueHandle<bgfx::VertexBufferHandle> _quad;
	UniqueHandle<bgfx::IndexBufferHandle> _quadIndices;
	UniqueHandle<bgfx::TextureHandle> _white;
};

} // namespace openblack::graphics
