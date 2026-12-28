/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "ECS/Systems/ModPreviewsInterface.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::graphics
{
class FrameBuffer;
}

namespace openblack::ecs::systems
{

class ModPreviews final: public ModPreviewsInterface
{
public:
	ModPreviews();
	~ModPreviews() override;
	void Register(std::string name, std::unique_ptr<ModPreviewProviderInterface> provider) override;
	[[nodiscard]] bool Has(std::string_view name) const override;
	[[nodiscard]] std::shared_ptr<const graphics::Texture2D> Draw(std::string_view name,
	                                                              const ModPreviewRequest& request) override;

private:
	std::map<std::string, std::unique_ptr<ModPreviewProviderInterface>, std::less<>> _providers;
	/// The target, made as the first preview is drawn
	std::shared_ptr<graphics::FrameBuffer> _target;
};

} // namespace openblack::ecs::systems
