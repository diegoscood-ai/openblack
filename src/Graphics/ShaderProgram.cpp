/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ShaderProgram.h"

#include <string>

#include <spdlog/spdlog.h>

#include "Common/ProcessLogOnce.h"
#include "EngineConfig.h"
#include "FileSystem/FileSystemInterface.h"
#include "Graphics/GraphicsHandleBgfx.h"
#include "Locator.h"
#include "Profiler.h"
#include "SamplerDefaults.h"
#include "Texture2D.h"

namespace openblack::graphics
{
namespace
{
// A missing uniform is set every frame: warning each time filled the log with gigabytes. Once per shader and name.
bool FirstMissing(const std::string& shader, std::string_view name)
{
	return log_once::First("graphics/missing-uniform/" + shader + '/' + std::string(name));
}
} // namespace

static_assert(ShaderProgram::k_DiscardAll == BGFX_DISCARD_ALL);

ShaderProgram::ShaderProgram(const std::string& name, ShaderHandle vertexShader, ShaderHandle fragmentShader,
                             std::vector<shader_samplers::Sampler> samplers, SamplerDefaults& samplerDefaults)
    : _name(name)
    , _program(BGFX_INVALID_HANDLE)
    , _samplers(std::move(samplers))
    , _samplerDefaults(samplerDefaults)
{
	// (debug mode only, so every check: the uniforms it must set watched; none in normal play, no work a draw)
	const bool watch = Locator::config::has_value() && Locator::config::value().debugMode;
	uint16_t numShaderUniforms = 0;
	bgfx::UniformInfo info = {};
	std::vector<bgfx::UniformHandle> uniforms;

	numShaderUniforms = bgfx::getShaderUniforms(toBgfx(vertexShader));
	uniforms.resize(numShaderUniforms);
	bgfx::getShaderUniforms(toBgfx(vertexShader), uniforms.data(), numShaderUniforms);
	for (uint16_t i = 0; i < numShaderUniforms; ++i)
	{
		bgfx::getUniformInfo(uniforms[i], info);
		_uniforms.Add(info.name, fromBgfx(uniforms[i]));
		if (watch)
		{
			_mustSet.Has(info.name, fromBgfx(uniforms[i]).id);
		}
	}

	numShaderUniforms = bgfx::getShaderUniforms(toBgfx(fragmentShader));
	uniforms.resize(numShaderUniforms);
	bgfx::getShaderUniforms(toBgfx(fragmentShader), uniforms.data(), numShaderUniforms);
	for (uint16_t i = 0; i < numShaderUniforms; ++i)
	{
		bgfx::getUniformInfo(uniforms[i], info);
		_uniforms.Add(info.name, fromBgfx(uniforms[i]));
		if (watch)
		{
			_mustSet.Has(info.name, fromBgfx(uniforms[i]).id);
		}
	}

	// Two samplers at one stage would share a texture
	for (const auto& [first, second] : shader_samplers::StageCollisions(_samplers))
	{
		SPDLOG_LOGGER_ERROR(spdlog::get("graphics"), "{} Shader samples {} and {} at the same stage", name, first, second);
	}
	// A sampler the backend's build of the shader doesn't have can't be bound, nor needs to be
	std::erase_if(_samplers, [this](const shader_samplers::Sampler& sampler) { return !_uniforms.Contains(sampler.name); });
	for ([[maybe_unused]] const auto& sampler : _samplers)
	{
		SPDLOG_LOGGER_DEBUG(spdlog::get("graphics"), "{} Shader samples {} at stage {} (kind {})", name, sampler.name,
		                    sampler.stage, static_cast<int>(sampler.dimension));
	}

	_program = fromBgfx(bgfx::createProgram(toBgfx(vertexShader), toBgfx(fragmentShader), true));
	bgfx::setName(toBgfx(vertexShader), (name + "_vs").c_str());
	bgfx::setName(toBgfx(fragmentShader), (name + "_fs").c_str());
	bgfx::frame();
}

ShaderProgram::~ShaderProgram()
{
	if (bgfx::isValid(toBgfx(_program)))
	{
		bgfx::destroy(toBgfx(_program));
	}
}

void ShaderProgram::SetTextureSampler(const char* samplerName, uint8_t bindPoint, const Texture2D& texture,
                                      uint32_t flags) const
{
	if (const auto uniform = _uniforms.Find(samplerName))
	{
		bgfx::setTexture(bindPoint, toBgfx(*uniform), toBgfx(texture.GetNativeHandle()), flags);
		_samplerDefaults.Set(bindPoint);
	}
	else
	{
		if (FirstMissing(_name, samplerName))
		{
			SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "Could not find texture sampler {} in {} Shader (warned once)",
			                   samplerName, _name);
		}
	}
}

void ShaderProgram::SetTextureSampler(const char* samplerName, uint8_t bindPoint, const graphics::TextureHandle& texture) const
{
	if (const auto uniform = _uniforms.Find(samplerName))
	{
		bgfx::setTexture(bindPoint, toBgfx(*uniform), toBgfx(texture));
		_samplerDefaults.Set(bindPoint);
	}
	else
	{
		if (FirstMissing(_name, samplerName))
		{
			SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "Could not find texture sampler {} in {} Shader (warned once)",
			                   samplerName, _name);
		}
	}
}

void ShaderProgram::SetTextureSampler(UniformHandle sampler, uint8_t bindPoint, const Texture2D& texture, uint32_t flags) const
{
	bgfx::setTexture(bindPoint, toBgfx(sampler), toBgfx(texture.GetNativeHandle()), flags);
	_samplerDefaults.Set(bindPoint);
}

void ShaderProgram::SetTextureSampler(UniformHandle sampler, uint8_t bindPoint, const graphics::TextureHandle& texture) const
{
	bgfx::setTexture(bindPoint, toBgfx(sampler), toBgfx(texture));
	_samplerDefaults.Set(bindPoint);
}

void ShaderProgram::SetUniformValue(UniformHandle uniform, const void* value, uint16_t num) const
{
	bgfx::setUniform(toBgfx(uniform), value, num);
	_mustSet.Set(uniform.id);
}

void ShaderProgram::Submit(uint16_t viewId, uint32_t depth, uint8_t discardFlags) const
{
	for (const auto& sampler : _samplers)
	{
		if (!_samplerDefaults.IsSet(sampler.stage))
		{
			const auto texture = _samplerDefaults.Texture(shader_samplers::DefaultTextureFor(sampler.dimension));
			bgfx::setTexture(sampler.stage, toBgfx(*_uniforms.Find(sampler.name)), toBgfx(texture));
			// Kept for the next draw as well when this one keeps its bindings
			_samplerDefaults.Set(sampler.stage);
		}
	}
	// a uniform it must set (uniforms_must_set) never set: said once, loudly, so a new draw can't forget it unseen
	_mustSet.TellUnset([this](std::string_view uniform) {
		SPDLOG_LOGGER_ERROR(spdlog::get("graphics"),
		                    "Shader program {} draws without setting {}: its shaders read the original's default, wrong on a "
		                    "land past 32 blocks a side",
		                    _name, uniform);
	});
	bgfx::submit(viewId, toBgfx(_program), depth, discardFlags);
	// (frame stats) the draw counted by the stage open (Profiler::CountDraw; nothing with the frame stats off)
	if (Locator::profiler::has_value())
	{
		Locator::profiler::value().CountDraw();
	}
	_samplerDefaults.Discarded(discardFlags);
}

void ShaderProgram::SetUniformValue(const char* uniformName, const void* value, uint16_t num) const
{
	if (const auto uniform = _uniforms.Find(uniformName))
	{
		bgfx::setUniform(toBgfx(*uniform), value, num);
		_mustSet.Set(uniform->id);
	}
	else
	{
		if (FirstMissing(_name, uniformName))
		{
			SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "Could not find uniform {} in {} Shader (warned once)", uniformName,
			                   _name);
		}
	}
}

} // namespace openblack::graphics
