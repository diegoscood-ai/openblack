/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <gtest/gtest.h>

#include "Graphics/ModShaders.h"

using namespace openblack::graphics::mod_shaders;

// Each backend reads the Serapeum Library's shader builds from the folder bgfx's shader build names
TEST(ModShaders, EachBackendReadsItsOwnBuildsFolder)
{
	EXPECT_EQ(ProfileOf(bgfx::RendererType::Vulkan), "spirv");
	EXPECT_EQ(ProfileOf(bgfx::RendererType::Direct3D11), "dx11");
	EXPECT_EQ(ProfileOf(bgfx::RendererType::Direct3D12), "dx11");
	EXPECT_EQ(ProfileOf(bgfx::RendererType::OpenGL), "glsl");
	EXPECT_EQ(ProfileOf(bgfx::RendererType::OpenGLES), "essl");
	EXPECT_EQ(ProfileOf(bgfx::RendererType::Noop), std::nullopt);
}

// the Serapeum Library's shaders built for another game are refused: its version.txt must name the game's mods' shaders'
// version
TEST(ModShaders, ABuildOfAnotherSdkVersionIsRefused)
{
	EXPECT_TRUE(VersionMatches("abc123\n", "abc123"));
	EXPECT_TRUE(VersionMatches(" abc123 \r\n", "abc123"));
	EXPECT_FALSE(VersionMatches("abc124\n", "abc123"));
	EXPECT_FALSE(VersionMatches("", "abc123"));
	EXPECT_FALSE(VersionMatches("\n", ""));
}
