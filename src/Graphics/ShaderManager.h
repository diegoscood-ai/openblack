/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>

#include "ShaderProgram.h"
#include "Visual/RenderPass.h"

namespace openblack
{

class Camera;

namespace graphics
{

class SamplerDefaults;

class ShaderManager
{
public:
	ShaderManager();
	~ShaderManager();

	void LoadShaders();
	[[nodiscard]] const ShaderProgram* GetShader(std::string_view name) const;
	/// A program made only when asked for, the first time it is (the mods' plants'): nothing for a name of none
	const ShaderProgram* LoadOnDemand(std::string_view name);

	/// Drops the textures bound for the next draws, which a run of draws that kept them leaves bound
	void DiscardBindings() const;
	/// bgfx dropped every binding with the frame
	void FrameEnded() const;

	void SetCamera(RenderPass viewId, const Camera& camera);
	/// The size of a view's target, which SetCamera's projection takes its half pixel from
	void SetViewSize(RenderPass viewId, glm::vec2 size);

	/// Every program's name with the samplers of both its shaders, as their Vulkan builds give them
	[[nodiscard]] static std::vector<std::pair<std::string, std::vector<shader_samplers::Sampler>>> ProgramSamplers();

private:
	using ShaderMap = std::map<std::string, std::unique_ptr<const ShaderProgram>, std::less<>>;

	ShaderMap _shaderPrograms;
	/// The textures bound to the samplers draws leave unset, shared by every program
	std::unique_ptr<SamplerDefaults> _samplerDefaults;
	/// Each configured view's target size (ConfigureView); a view with none draws at the renderer's own pixel centres
	std::map<RenderPass, glm::vec2> _viewSizes;
};

} // namespace graphics
} // namespace openblack
