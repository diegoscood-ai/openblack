/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Texture2D.h"

#include <cassert>

#include <algorithm>
#include <atomic>
#include <vector>

#include <bgfx/bgfx.h>
#include <glm/ext/vector_uint2_sized.hpp>
#include <spdlog/spdlog.h>
#include <stb_image_write.h>

#include "Engine/GpuCommands.h"
#include "GraphicsHandleBgfx.h"

namespace bgfx
{
// Defined and exported by bgfx but not declared in bgfx.h: frees a Memory that is not handed to bgfx.
void release(const Memory* _mem);
} // namespace bgfx

namespace openblack::graphics
{

namespace
{
/// Every texture's creations and updates, numbered across them all: a texture's generation never comes back
std::atomic<uint64_t> s_generations {0};
} // namespace

void Texture2D::NoteChanged() noexcept
{
	_generation = s_generations.fetch_add(1, std::memory_order_relaxed) + 1;
}

Texture2D::Texture2D(std::string name)
    : _name(std::move(name))
    , _handle(BGFX_INVALID_HANDLE)
{
}

Texture2D::~Texture2D()
{
	if (bgfx::isValid(toBgfx(_handle)))
	{
		engine::gpu::NoteResourceCall("Texture2D::destroy", _name);
		bgfx::destroy(toBgfx(_handle));
	}
}

void Texture2D::Create(uint16_t width, uint16_t height, uint16_t layers, TextureFormat format, Wrapping wrapping, Filter filter,
                       const void* memory) noexcept
{
	NoteChanged();
	uint64_t flags = BGFX_TEXTURE_NONE;
	switch (wrapping)
	{
	case Wrapping::ClampEdge:
		flags |= BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
		break;
	case Wrapping::ClampBorder:
		flags |= BGFX_SAMPLER_U_BORDER | BGFX_SAMPLER_V_BORDER;
		break;
	case Wrapping::Repeat:
		break;
	case Wrapping::MirroredRepeat:
		flags |= BGFX_SAMPLER_U_MIRROR | BGFX_SAMPLER_V_MIRROR;
		break;
	}
	switch (filter)
	{
	case Filter::Nearest:
		flags |= BGFX_SAMPLER_POINT;
		break;
	case Filter::Linear:
		break;
	default:
		assert(false);
	}

	const auto* bgfxMemory = reinterpret_cast<const bgfx::Memory*>(memory);
	_samplerFlags = static_cast<uint32_t>(flags & BGFX_SAMPLER_BITS_MASK);
	engine::gpu::NoteResourceCall("Texture2D::Create", _name);
	_mipped = false;
	_handle = fromBgfx(bgfx::createTexture2D(width, height, false, layers, toBgfx(format), flags, bgfxMemory));
	bgfx::setName(toBgfx(_handle), _name.c_str());

	bgfx::TextureInfo textureInfo;
	bgfx::calcTextureSize(textureInfo, width, height, 1, false, false, layers, toBgfx(format));
	_resolution = glm::u16vec2(textureInfo.width, textureInfo.height);
	_numLayers = textureInfo.numLayers;
	_format = fromBgfx(textureInfo.format);
	_stride = textureInfo.width * textureInfo.bitsPerPixel / 8;
	_storageSize = textureInfo.storageSize;
}

void Texture2D::CreateMipped(uint16_t width, uint16_t height, Wrapping wrapping,
                             std::span<const std::span<const uint8_t>> levels, TextureFormat format) noexcept
{
	NoteChanged();
	uint64_t flags = BGFX_TEXTURE_NONE;
	if (wrapping == Wrapping::ClampEdge)
	{
		flags |= BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
	}
	_samplerFlags = static_cast<uint32_t>(flags & BGFX_SAMPLER_BITS_MASK);
	engine::gpu::NoteResourceCall("Texture2D::CreateMipped", _name);
	const auto bgfxFormat = toBgfx(format);
	const bool mipped = levels.size() > 1;
	_mipped = mipped;
	bgfx::TextureInfo textureInfo;
	bgfx::calcTextureSize(textureInfo, width, height, 1, false, mipped, 1, bgfxFormat);
	if (format != TextureFormat::RGBA8)
	{
		// A block-compressed texture is made with all its levels at once, one after another as bgfx lays them out (a
		// level under 4 by 4 texels still takes a whole block): bgfx's Vulkan renderer copies a compressed level updated
		// on its own by whole blocks of the level's size, so a level of 2 or 1 texels would copy nothing and lose the
		// device. A chain of the wrong size makes an empty texture
		std::vector<uint8_t> all;
		all.reserve(textureInfo.storageSize);
		for (const auto& texels : levels)
		{
			all.insert(all.end(), texels.begin(), texels.end());
		}
		const bool whole = all.size() == textureInfo.storageSize;
		_handle = fromBgfx(bgfx::createTexture2D(width, height, mipped, 1, bgfxFormat, flags,
		                                         whole ? bgfx::copy(all.data(), static_cast<uint32_t>(all.size())) : nullptr));
		bgfx::setName(toBgfx(_handle), _name.c_str());
	}
	else
	{
		_handle = fromBgfx(bgfx::createTexture2D(width, height, mipped, 1, bgfxFormat, flags, nullptr));
		bgfx::setName(toBgfx(_handle), _name.c_str());
		uint16_t levelWidth = width;
		uint16_t levelHeight = height;
		for (size_t mip = 0; mip < levels.size(); ++mip)
		{
			const auto& texels = levels[mip];
			if (texels.size() == static_cast<size_t>(levelWidth) * levelHeight * 4)
			{
				bgfx::updateTexture2D(toBgfx(_handle), 0, static_cast<uint8_t>(mip), 0, 0, levelWidth, levelHeight,
				                      bgfx::copy(texels.data(), static_cast<uint32_t>(texels.size())));
			}
			levelWidth = static_cast<uint16_t>(std::max(1, levelWidth / 2));
			levelHeight = static_cast<uint16_t>(std::max(1, levelHeight / 2));
		}
	}
	_resolution = glm::u16vec2(width, height);
	_numLayers = 1;
	_format = format;
	_stride = width * textureInfo.bitsPerPixel / 8;
	_storageSize = textureInfo.storageSize;
}

void Texture2D::CreateMippedArray(uint16_t side, uint16_t layers, Wrapping wrapping,
                                  std::span<const std::vector<std::vector<uint8_t>>> levels) noexcept
{
	CreateMippedArray(side, side, layers, wrapping, levels);
}

void Texture2D::CreateMippedArray(uint16_t width, uint16_t height, uint16_t layers, Wrapping wrapping,
                                  std::span<const std::vector<std::vector<uint8_t>>> levels) noexcept
{
	NoteChanged();
	uint64_t flags = BGFX_TEXTURE_NONE;
	if (wrapping == Wrapping::ClampEdge)
	{
		flags |= BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
	}
	_samplerFlags = static_cast<uint32_t>(flags & BGFX_SAMPLER_BITS_MASK);
	engine::gpu::NoteResourceCall("Texture2D::CreateMippedArray", _name);
	const bool mipped = width > 1 || height > 1;
	_mipped = mipped;
	bgfx::TextureInfo textureInfo;
	bgfx::calcTextureSize(textureInfo, width, height, 1, false, mipped, layers, bgfx::TextureFormat::RGBA8);
	_handle = fromBgfx(bgfx::createTexture2D(width, height, mipped, layers, bgfx::TextureFormat::RGBA8, flags, nullptr));
	bgfx::setName(toBgfx(_handle), _name.c_str());
	for (size_t layer = 0; layer < levels.size() && layer < layers; ++layer)
	{
		uint16_t levelWidth = width;
		uint16_t levelHeight = height;
		for (size_t mip = 0; mip < levels[layer].size() && mip < textureInfo.numMips; ++mip)
		{
			const auto& texels = levels[layer][mip];
			if (texels.size() == static_cast<size_t>(levelWidth) * levelHeight * 4)
			{
				bgfx::updateTexture2D(toBgfx(_handle), static_cast<uint16_t>(layer), static_cast<uint8_t>(mip), 0, 0,
				                      levelWidth, levelHeight, bgfx::copy(texels.data(), static_cast<uint32_t>(texels.size())));
			}
			levelWidth = static_cast<uint16_t>(std::max(1, levelWidth / 2));
			levelHeight = static_cast<uint16_t>(std::max(1, levelHeight / 2));
		}
	}
	_resolution = glm::u16vec2(width, height);
	_numLayers = layers;
	_format = TextureFormat::RGBA8;
	_stride = width * 4;
	_storageSize = textureInfo.storageSize;
}

void Texture2D::UpdateLayer(uint16_t layer, std::span<const std::vector<uint8_t>> levels) noexcept
{
	NoteChanged();
	if (!bgfx::isValid(toBgfx(_handle)) || layer >= _numLayers)
	{
		return;
	}
	uint16_t levelWidth = _resolution.x;
	uint16_t levelHeight = _resolution.y;
	for (size_t mip = 0; mip < levels.size(); ++mip)
	{
		const auto& texels = levels[mip];
		if (texels.size() == static_cast<size_t>(levelWidth) * levelHeight * 4)
		{
			bgfx::updateTexture2D(toBgfx(_handle), layer, static_cast<uint8_t>(mip), 0, 0, levelWidth, levelHeight,
			                      bgfx::copy(texels.data(), static_cast<uint32_t>(texels.size())));
		}
		if (levelWidth == 1 && levelHeight == 1)
		{
			break;
		}
		levelWidth = static_cast<uint16_t>(std::max(1, levelWidth / 2));
		levelHeight = static_cast<uint16_t>(std::max(1, levelHeight / 2));
	}
}

void Texture2D::Update(const void* data, uint32_t size) noexcept
{
	NoteChanged();
	if (!bgfx::isValid(toBgfx(_handle)) || data == nullptr)
	{
		return;
	}
	const uint16_t width = _resolution.x;
	const uint16_t height = _resolution.y;
	engine::gpu::NoteResourceCall("Texture2D::Update", _name);
	bgfx::updateTexture2D(toBgfx(_handle), 0, 0, 0, 0, width, height, bgfx::copy(data, size));
}

void Texture2D::UpdateMemory(const bgfx::Memory* memory) noexcept
{
	NoteChanged();
	if (!bgfx::isValid(toBgfx(_handle)) || memory == nullptr)
	{
		return;
	}
	const uint16_t width = _resolution.x;
	const uint16_t height = _resolution.y;
	engine::gpu::NoteResourceCall("Texture2D::Update", _name);
	bgfx::updateTexture2D(toBgfx(_handle), 0, 0, 0, 0, width, height, memory);
}

bool Texture2D::IsValid() const noexcept
{
	return bgfx::isValid(toBgfx(_handle));
}

void Texture2D::UpdateRegion(glm::u16vec2 origin, glm::u16vec2 size, const void* data, uint32_t bytes, uint16_t layer) noexcept
{
	NoteChanged();
	if (!bgfx::isValid(toBgfx(_handle)) || data == nullptr || size.x == 0 || size.y == 0)
	{
		return;
	}
	engine::gpu::NoteResourceCall("Texture2D::UpdateRegion", _name);
	bgfx::updateTexture2D(toBgfx(_handle), layer, 0, origin.x, origin.y, size.x, size.y, bgfx::copy(data, bytes));
}

void Texture2D::DumpTexture() const
{
	assert(!_name.empty());
	std::vector<uint8_t> pixels;
	pixels.resize(_storageSize);
	bgfx::readTexture(toBgfx(_handle), pixels.data());
	bgfx::frame();
	// TODO(bwrsandman): get the number of components from _info.format
	const auto numComponents = 4u;
	for (uint16_t i = 0; i < _numLayers; ++i)
	{
		auto filename = "dump/" + _name + "_" + std::to_string(i) + ".png";
		SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "Writing texture layer {} to {}.", i, filename.c_str());
		auto* currentPixels = &pixels[i * _stride * _resolution.y];
		auto writeResult =
		    stbi_write_png(filename.c_str(), _resolution.x, _resolution.y, numComponents, currentPixels, _stride);
		if (writeResult == 0)
		{
			SPDLOG_LOGGER_ERROR(spdlog::get("graphics"), "Writing texture to {} failed!", filename.c_str());
			break;
		}
	}
}

} // namespace openblack::graphics
