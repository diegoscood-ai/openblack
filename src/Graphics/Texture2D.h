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

#include <array>
#include <span>
#include <string>
#include <vector>

#include <glm/ext/vector_uint2_sized.hpp>

#include "GraphicsHandle.h"

namespace bgfx
{
struct Memory;
}

namespace openblack::graphics
{

enum class TextureFormat : uint8_t
{
	BlockCompression1,
	BlockCompression2,
	BlockCompression3,
	Depth24Stencil8,
	DepthComponent16,
	DepthComponent24,
	R16F,
	R16I,
	R16SNorm,
	R16UI,
	R32F,
	R32I,
	R32UI,
	A8,
	R8,
	R8I,
	R8SNorm,
	R8UI,
	RG16,
	RG16F,
	RG16SNorm,
	RG32F,
	RG32I,
	RG32UI,
	RG8,
	RG8I,
	RG8SNorm,
	RG8UI,
	RGB10A2,
	B5G6R5,
	R5G6B5,
	BGR5A1,
	RGB5A1,
	RGB8,
	RGB8I,
	RGB8UI,
	RGB9E5,
	RGBA8,
	RGBA8I,
	RGBA8UI,
	RGBA8SNorm,
	BGRA8,
	RGBA16,
	RGBA16F,
	RGBA16I,
	RGBA16UI,
	RGBA16SNorm,
	RGBA32F,
	RGBA32I,
	RGBA32UI,
	BGRA4,
	RGBA4,
	_COUNT
};

constexpr std::array<const char*, static_cast<size_t>(TextureFormat::_COUNT)> k_TextureFormatStrings = {{
    "BlockCompression1",
    "BlockCompression2",
    "BlockCompression3",
    "Depth24Stencil8",
    "DepthComponent16",
    "DepthComponent24",
    "R16F",
    "R16I",
    "R16SNorm",
    "R16UI",
    "R32F",
    "R32I",
    "R32UI",
    "A8",
    "R8",
    "R8I",
    "R8SNorm",
    "R8UI",
    "RG16",
    "RG16F",
    "RG16SNorm",
    "RG32F",
    "RG32I",
    "RG32UI",
    "RG8",
    "RG8I",
    "RG8SNorm",
    "RG8UI",
    "RGB10A2",
    "B5G6R5",
    "R5G6B5",
    "BGR5A1",
    "RGB5A1",
    "RGB8",
    "RGB8I",
    "RGB8UI",
    "RGB9E5",
    "RGBA8",
    "RGBA8I",
    "RGBA8UI",
    "RGBA8SNorm",
    "BGRA8",
    "RGBA16",
    "RGBA16F",
    "RGBA16I",
    "RGBA16UI",
    "RGBA16SNorm",
    "RGBA32F",
    "RGBA32I",
    "RGBA32UI",
    "BGRA4",
    "RGBA4",
}};

enum class Filter : uint8_t
{
	Nearest,
	Linear,
	NearestMipmapNearest,
	LinearMipmapNearest,
	NearestMipmapLinear,
	LinearMipmapLinear,
};

enum class Wrapping : uint8_t
{
	ClampEdge,
	ClampBorder,
	Repeat,
	MirroredRepeat,
};

class FrameBuffer;

class Texture2D
{
public:
	explicit Texture2D(std::string name);
	~Texture2D();

	// No copying or assignment
	Texture2D(const Texture2D&) = delete;
	Texture2D& operator=(const Texture2D&) = delete;

	/// `memory` (a bgfx::Memory, or null for an empty texture) is consumed by a later bgfx::frame(): it must own its
	/// bytes (bgfx::copy or bgfx::alloc), or reference bytes that outlive the texture. No bgfx::frame() is called here
	void Create(uint16_t width, uint16_t height, uint16_t layers, TextureFormat format, Wrapping wrapping, Filter filter,
	            const void* memory) noexcept;

	/// A texture with its full chain of mip levels, level 0 first, each half the size of the one before (at least 1),
	/// filtered linearly between texels and levels: made without texels and then filled level by level, since bgfx makes
	/// a texture created with its texels immutable. RGBA8, or a block-compressed `format` (a retexture mod's pictures).
	/// No bgfx::frame() is called here
	void CreateMipped(uint16_t width, uint16_t height, Wrapping wrapping, std::span<const std::span<const uint8_t>> levels,
	                  TextureFormat format = TextureFormat::RGBA8) noexcept;

	/// An array of `layers` RGBA8 layers, each with its full chain of mip levels (`levels[layer][mip]`, level 0 first,
	/// each half the one before), filtered linearly between texels and levels: made without texels and then filled
	/// layer by layer and level by level (a retexture mod's ground pictures). A level of the wrong size is left empty. No
	/// bgfx::frame() is called here
	void CreateMippedArray(uint16_t side, uint16_t layers, Wrapping wrapping,
	                       std::span<const std::vector<std::vector<uint8_t>>> levels) noexcept;
	/// One layer's levels of an array CreateMippedArray made (`levels[mip]`, level 0 first, each half the one before in
	/// each side); a level of the wrong size is left as it was. No bgfx::frame() is called here
	void UpdateLayer(uint16_t layer, std::span<const std::vector<uint8_t>> levels) noexcept;
	/// The same with layers of `width` x `height` (the mod plants' pictures), each level half the one before in each
	/// side (at least 1)
	void CreateMippedArray(uint16_t width, uint16_t height, uint16_t layers, Wrapping wrapping,
	                       std::span<const std::vector<std::vector<uint8_t>>> levels) noexcept;

	[[nodiscard]] const std::string& GetName() const { return _name; }
	/// New texels for the whole texture, in the format Create was given (converted the same way when it built mips).
	/// bgfx::updateTexture2D with bgfx::copy; no bgfx::frame()
	void Update(const void* data, uint32_t size) noexcept;
	/// The same with the texels already in `memory`, a bgfx::Memory of the whole texture's size made by bgfx::alloc and
	/// filled in place, so that they are not copied again: bgfx::updateTexture2D, no bgfx::frame(). bgfx frees it once a
	/// later bgfx::frame() has uploaded it. Only for a valid texture (IsValid), since nothing else could free it
	void UpdateMemory(const bgfx::Memory* memory) noexcept;
	/// Whether Create made a texture
	[[nodiscard]] bool IsValid() const noexcept;
	/// New texels for the rectangle of `size` texels at `origin` of a layer (no mips), rows one after another with no gap
	void UpdateRegion(glm::u16vec2 origin, glm::u16vec2 size, const void* data, uint32_t bytes, uint16_t layer = 0) noexcept;
	[[nodiscard]] const TextureHandle& GetNativeHandle() const { return _handle; }
	[[nodiscard]] glm::u16vec2 GetResolution() const { return _resolution; }
	[[nodiscard]] uint16_t GetLayerCount() const { return _numLayers; }
	[[nodiscard]] TextureFormat GetFormat() const { return _format; }
	/// The sampler flags given at creation (wrapping and filter)
	[[nodiscard]] uint32_t GetSamplerFlags() const { return _samplerFlags; }
	/// Whether it was made with a chain of mips
	[[nodiscard]] bool HasMips() const noexcept { return _mipped; }
	/// A number its every creation and update gives it anew, never one another texture had (a bgfx handle's id comes
	/// back once its texture is destroyed)
	[[nodiscard]] uint64_t GetGeneration() const noexcept { return _generation; }
	/// A pack texture stored as DXT1 with transparent texels, decoded to RGBA8 before it was uploaded (the debug readout)
	void SetDecodedFromDxt1(bool decoded) noexcept { _decodedFromDxt1 = decoded; }
	[[nodiscard]] bool IsDecodedFromDxt1() const noexcept { return _decodedFromDxt1; }

	void DumpTexture() const;

private:
	void NoteChanged() noexcept;

protected:
	std::string _name;
	TextureHandle _handle;
	glm::u16vec2 _resolution;
	uint16_t _stride;
	uint16_t _numLayers;
	TextureFormat _format;
	uint32_t _storageSize;
	uint32_t _samplerFlags = 0;
	bool _mipped = false;
	uint64_t _generation = 0;
	bool _decodedFromDxt1 = false;

	friend FrameBuffer;
};

} // namespace openblack::graphics
