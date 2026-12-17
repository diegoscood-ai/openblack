/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#define LOCATOR_IMPLEMENTATIONS
#include "ECS/Systems/Implementations/ModPreviews.h"

using namespace openblack::ecs::systems;

namespace
{
class CountingPreview final: public ModPreviewProviderInterface
{
public:
	void Draw(openblack::graphics::RenderPass /*view*/, const ModPreviewRequest& /*request*/) override { ++drawn; }
	int drawn {0};
};
} // namespace

TEST(ModPreviews, ThePreviewsCameraCirclesItsMiddleAtThirtyDegreesUp)
{
	const auto eye = PreviewEye(0.0f);
	EXPECT_NEAR(eye.x, 0.0f, 1e-5f);
	EXPECT_NEAR(eye.y, 0.5f + (k_PreviewDistance * 0.5f), 1e-5f);
	EXPECT_NEAR(eye.z, k_PreviewDistance * std::sqrt(3.0f) / 2.0f, 1e-5f);
	// a quarter turn puts it on +x, as far from the middle
	const auto turned = PreviewEye(std::acos(0.0f));
	EXPECT_NEAR(turned.z, 0.0f, 1e-5f);
	EXPECT_NEAR(glm::length(turned - glm::vec3(0.0f, 0.5f, 0.0f)), k_PreviewDistance, 1e-5f);
}

TEST(ModPreviews, APreviewIsFoundByItsNameAndNoneIsDrawnWithout)
{
	ModPreviews previews;
	EXPECT_FALSE(previews.Has("plant"));
	auto counting = std::make_unique<CountingPreview>();
	const auto* seen = counting.get();
	previews.Register("plant", std::move(counting));
	EXPECT_TRUE(previews.Has("plant"));
	// a name no preview has draws nothing, and makes no target
	EXPECT_EQ(previews.Draw("tree", {.item = "fern"}), nullptr);
	EXPECT_EQ(seen->drawn, 0);
}
