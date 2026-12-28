/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <array>
#include <span>
#include <vector>

#include <LNDFile.h>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace openblack
{
class LandIslandInterface;
}

/// The ground under any point of the land, as the mods' nature reads it: the materials the
/// land's block texture is drawn with there and their weights, each material's class from the mods' ground words, the
/// height above the drawn sea, the slope of the drawn land and its coast fade. Every answer comes from the land's own
/// rules: the block texture's texel rule (block_texture::InputsOf, TexelMaterials, coast::CoastAlphaNibble), filtered
/// between texel centres as the texture is drawn; the drawn mesh's triangles (land_heights::AltitudeInCell); the smooth
/// normals the mesh is lit with (land_normal::SmoothCorner). Pure over its sources: no service is read, so tests feed
/// their own land. Mods only: nothing of the game reads it
namespace openblack::mod_nature::ground
{

/// Metres per cell side and per texel of the land's block texture (16 texels a cell)
inline constexpr float k_CellSize = 10.0f;
inline constexpr float k_TexelSize = k_CellSize / 16.0f;
/// The level the sea is drawn at
inline constexpr float k_DrawnSeaLevel = 0.0f;
/// The most one warp moves a material read (Warp::amplitude), in metres; a softening's layers together are bound by
/// habitat::k_MostTotalWarp
inline constexpr float k_MostWarp = 8.0f;
/// How many materials a sample keeps
inline constexpr size_t k_SampleMaterials = 3;

/// A material's class, from the mods' ground words for its texture (serapeum_library's land/default_words.lua by the
/// texture's key, or a later mod's): its biome and its ground, indices of k_ModSdkBiomeWords and k_ModSdkGroundWords,
/// -1 for none
struct MaterialClass
{
	int8_t biome {-1};
	int8_t ground {-1};
	/// its fertility (0 to 1) when known apart from its ground word (its texels' colour, or a mod's), else below 0
	float fertility {-1.0f};
	bool operator==(const MaterialClass&) const = default;
};

/// The material read may be moved by a smooth field of the world coordinates, so that the borders between materials are
/// not the texture's own: by at most `amplitude` metres (0 to k_MostWarp; 0 leaves the read where it is), the field
/// changing over about `wavelength` metres, one field per seed. Only the materials are read at the moved point; the
/// height, the slope and the shore never move
struct Warp
{
	float amplitude {0.0f};
	float wavelength {8.0f};
	uint32_t seed {0};
};

/// What the ground is read from: the land's blocks, each its 17 x 17 cells ([x * 17 + z], the next blocks' first row
/// and column included) at its place on the block grid ([x * blocksPerSide + z], none where there is no block); the
/// countries; the land's noise map (256 x 256, [x * 256 + z]); the altitude bits (LNDCell::Altitude); each material's
/// class by its index (none past them); and the warp of the material read
struct GroundSources
{
	std::span<const lnd::LNDCell* const> blocks;
	uint16_t blocksPerSide {0};
	std::span<const lnd::LNDCountry> countries;
	std::span<const uint8_t> noise;
	uint8_t altitudeBits {8};
	std::span<const MaterialClass> classes;
	Warp warp;
};

/// A material by its index in the land's materials, with its weight
struct MaterialShare
{
	uint32_t index {0};
	float weight {0.0f};
};

/// One texel of the land's block texture (x and z counted over the whole block grid, 256 a block): the materials it is
/// painted with and their shares, adding up to 1 (each corner country's two materials by the coefficient out of 256,
/// the corners by their cone weights out of 255); its coast alpha from 0 to 1; clear, with no material and no alpha,
/// where the block texture leaves it clear (below altitude 1, a cell of open sea, no block)
struct TexelMix
{
	std::array<MaterialShare, 8> materials {};
	uint8_t count {0};
	float coast {0.0f};
	bool clear {true};
};
[[nodiscard]] TexelMix TexelMixAt(const GroundSources& sources, glm::ivec2 texel);

/// Every material drawn at a point, as the texture is drawn: the four texels around it blended by their distances to
/// their centres (the texel x, z sits at (x + 0.5, z + 0.5) texel sizes), each texel's materials weighed by its share;
/// heaviest first (the lower index first between equals). The weights add up to 1 less the clear texels' share
struct MaterialMix
{
	std::array<MaterialShare, 32> materials {};
	uint8_t count {0};
	float clear {0.0f};
};
[[nodiscard]] MaterialMix MaterialsAt(const GroundSources& sources, glm::vec2 point);

/// Smooth value noise from -1 to 1 over the integer lattice, the same every time for the same point and seed and with no
/// jump anywhere: the warp's field, and the mods' nature's other fields of the world coordinates
[[nodiscard]] float ValueNoise(glm::vec2 p, uint32_t seed);

/// The point the materials are read at for `point`: moved by the warp's field, at most its amplitude (capped at
/// k_MostWarp) away, the same for the same world point every time; the point itself with no amplitude
[[nodiscard]] glm::vec2 WarpedPoint(const Warp& warp, glm::vec2 point);

/// The height of the drawn land at a point above the drawn sea (metres): the drawn mesh's triangle under it, the land's
/// own rule for it (land_heights::AltitudeInCell with every corner of altitude 3 or less at the sea, as
/// LandIslandInterface::GetDrawnHeightAt); 0 where there is no block
[[nodiscard]] float HeightAt(const GroundSources& sources, glm::vec2 point);

/// The normal the drawn land is lit with at a point: its triangle's three corners' smooth normals
/// (land_normal::SmoothCorner, from the neighbouring cells' altitudes, clamped at the map's edge) weighed by where the
/// point is in the triangle, as the mesh's normals are drawn, then normalised. Up off the map
[[nodiscard]] glm::vec3 NormalAt(const GroundSources& sources, glm::vec2 point);

/// The coast fade at a point from 0 (the sea seen through) to 1: the block texture's coast alpha (CoastAlphaNibble out
/// of 15) blended between texel centres as MaterialsAt blends the materials
[[nodiscard]] float ShoreAt(const GroundSources& sources, glm::vec2 point);

/// A material of a sample: its index, its weight among the sample's materials and its class
struct SampleMaterial
{
	uint32_t index {0};
	float weight {0.0f};
	MaterialClass materialClass;
};

/// The ground at a point
struct GroundSample
{
	/// The k_SampleMaterials heaviest materials drawn at the warped point (MaterialsAt), heaviest first, their weights
	/// renormalised to add up to 1; `count` of them hold one (0 where nothing is drawn)
	std::array<SampleMaterial, k_SampleMaterials> materials {};
	uint8_t count {0};
	/// The share of the drawn materials' weight the sample leaves out (past the heaviest three), before the
	/// renormalising: each kept weight is within this of its share among all the drawn materials
	float leftOut {0.0f};
	/// The share of the clear texels at the warped point (the sea seen through, no material)
	float clear {0.0f};
	/// HeightAt, NormalAt and its slope from the vertical in degrees, and ShoreAt, all at the point itself
	float height {0.0f};
	glm::vec3 normal {0.0f, 1.0f, 0.0f};
	float slopeDegrees {0.0f};
	float shore {0.0f};
	/// A block holds the point's cell
	bool onLand {false};
};
[[nodiscard]] GroundSample SampleAt(const GroundSources& sources, glm::vec2 point);
/// The part of a sample the materials make: the k_SampleMaterials heaviest of a mix renormalised, their classes by index
/// (none past `classes`) and the share left out, as SampleAt keeps them; the rest of the sample left at its defaults
[[nodiscard]] GroundSample HeaviestOf(const MaterialMix& mix, std::span<const MaterialClass> classes);

/// What GroundSources point into, kept together for a land: its blocks by place, its noise map and its materials'
/// classes, and the land's countries (kept by the land, which outlives this)
struct LandGround
{
	std::vector<const lnd::LNDCell*> blocks;
	uint16_t blocksPerSide {0};
	std::span<const lnd::LNDCountry> countries;
	std::vector<uint8_t> noise;
	uint8_t altitudeBits {8};
	std::vector<MaterialClass> classes;
	Warp warp;
	[[nodiscard]] GroundSources Sources() const;
};
/// A land file's ground (the file outlives it), with no classes: the tools' and the tests' reads
[[nodiscard]] LandGround GroundOfFile(const lnd::LNDFile& file);
/// The loaded land's ground (the island outlives it; its cells are read as they are at each sample), with the given
/// classes by material index. The first block at a place is the one read, as the island's own lookup keeps it
[[nodiscard]] LandGround GroundOfLand(LandIslandInterface& island, std::vector<MaterialClass> classes);

} // namespace openblack::mod_nature::ground
