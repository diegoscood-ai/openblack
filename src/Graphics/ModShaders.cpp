/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModShaders.h"

namespace openblack::graphics::mod_shaders
{

std::optional<std::string_view> ProfileOf(bgfx::RendererType::Enum type) noexcept
{
	switch (type)
	{
	case bgfx::RendererType::Direct3D11:
	case bgfx::RendererType::Direct3D12:
		return "dx11";
	case bgfx::RendererType::OpenGL:
		return "glsl";
	case bgfx::RendererType::OpenGLES:
		return "essl";
	case bgfx::RendererType::Vulkan:
		return "spirv";
	case bgfx::RendererType::Metal:
		return "metal";
	default:
		return std::nullopt;
	}
}

bool VersionMatches(std::string_view versionText, std::string_view sdkVersion) noexcept
{
	const auto end = versionText.find_first_of("\r\n");
	auto line = versionText.substr(0, end);
	while (!line.empty() && (line.back() == ' ' || line.back() == '\t'))
	{
		line.remove_suffix(1);
	}
	while (!line.empty() && (line.front() == ' ' || line.front() == '\t'))
	{
		line.remove_prefix(1);
	}
	return !line.empty() && line == sdkVersion;
}

} // namespace openblack::graphics::mod_shaders
