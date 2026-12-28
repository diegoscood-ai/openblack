/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS
#define STB_IMAGE_WRITE_IMPLEMENTATION

#include "LandIsland.h"

#include <cmath>
#include <cstdlib>

#include <algorithm>
#include <array>
#include <stdexcept>
#include <tuple>

#include <LNDFile.h>
#include <bgfx/bgfx.h>
#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/transform.hpp>
#include <glm/vector_relational.hpp>
#include <spdlog/spdlog.h>
#include <stb_image_write.h>

#include "3D/BlockTexture.h"
#include "3D/BlockTextureQueue.h"
#include "3D/CoastAlpha.h"
#include "3D/LandBlock.h"
#include "3D/LandData.h"
#include "3D/LandDetail.h"
#include "3D/LandHeights.h"
#include "3D/LandLine.h"
#include "3D/LandNormal.h"
#include "3D/LowResTile.h"
#include "3D/MapCoords.h"
#include "3D/TiledLand.h"
#include "Common/WorkerPool.h"
#include "Common/WorkerPools.h"
#include "Debug/DebugEnv.h"
#include "ECS/Events/LandEvents.h"
#include "ECS/Events/Publish.h"
#include "ECS/LandPrints.h"
#include "ECS/Systems/ModLandTexturesInterface.h"
#include "EngineConfig.h"
#include "FileSystem/FileSystemInterface.h"
#include "Graphics/Argb4444.h"
#include "Graphics/Mesh.h"
#include "Graphics/ModTextureMips.h"
#include "Graphics/Texture2D.h"
#include "LandTextures.h"
#include "Locator.h"
#include "ModGround.h"
#include "ModGroundWords.h"
#include "Profiler.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack;
using namespace openblack::graphics;

const uint8_t LandIslandInterface::k_CellCount = 16;
const float LandIslandInterface::k_HeightUnit = 0.67f;
const float LandIslandInterface::k_CellSize = 10.0f;

void LandIslandInterface::BlocksNear([[maybe_unused]] glm::vec2 eye, [[maybe_unused]] float reach,
                                     std::vector<size_t>& out) const
{
	out.resize(GetBlocks().size());
	for (size_t i = 0; i < out.size(); ++i)
	{
		out[i] = i;
	}
}

uint16_t LandIslandInterface::GetCellAltitude(const lnd::LNDCell& cell) const
{
	return cell.Altitude(GetAltitudeBits());
}

namespace
{
/// The small bump texture as the original builds it ("smallbump.raw" loaded with the alpha flag, packed to ARGB4444
/// with "smallbumpa.raw" ORed in as the alpha nibble).
std::shared_ptr<Texture2D> CreateSmallBumpTexture()
{
	constexpr uint16_t k_Size = 256;
	constexpr auto k_Name = "LandIslandSmallBump";
	if (Locator::resources::has_value())
	{
		auto& textures = Locator::resources::value().GetTextures();
		const auto id = entt::hashed_string("land/smallbump").value();
		try
		{
			if (!textures.Contains(id))
			{
				// a missing smallbumpa.raw is allowed: PackRaw takes the alpha from the colour bytes left in its buffer
				auto& fileSystem = Locator::filesystem::value();
				const auto directory = fileSystem.GetPath<filesystem::Path::Textures>();
				textures.Load(id, resources::Texture2DLoader::FromColourAlphaTag {}, k_Name,
				              resources::Texture2DLoader::ColourAlphaDesc {
				                  .colour = directory / "smallbump.raw",
				                  .alpha = directory / "smallbumpa.raw",
				                  .size = k_Size,
				                  .packing = resources::Texture2DLoader::ColourAlpha::Argb4444,
				                  .wrap = Wrapping::Repeat,
				                  .filter = Filter::Linear,
				              });
			}
			return textures.Handle(id).handle();
		}
		catch (const std::exception& e)
		{
			SPDLOG_LOGGER_WARN(spdlog::get("game"), "[LandIsland] no small bump detail (smallbump.raw / smallbumpa.raw): {}",
			                   e.what());
		}
	}
	// no small bump detail: a blank texture (not cached, so the next land tries the files again)
	const std::vector<uint8_t> blank(static_cast<size_t>(k_Size) * k_Size * 4, 0);
	auto texture = std::make_shared<Texture2D>(k_Name);
	texture->Create(k_Size, k_Size, 1, TextureFormat::RGBA8, Wrapping::Repeat, Filter::Linear,
	                bgfx::copy(blank.data(), static_cast<uint32_t>(blank.size())));
	return texture;
}
} // namespace

LandIsland::LandIsland(const std::filesystem::path& path)
{
	LoadFromFile(path);
}

LandIsland::LandIsland(const LandData& data)
{
	Build(data, "generated land");
}

LandIsland::~LandIsland() noexcept = default;

void LandIsland::LoadFromFile(const std::filesystem::path& path)
{
	SPDLOG_LOGGER_DEBUG(spdlog::get("game"), "Loading Land from file: {}", path.string());
	lnd::LNDFile lnd;

	const auto result = lnd.ReadFile(*Locator::filesystem::value().GetData(path));
	if (result != lnd::LNDResult::Success)
	{
		SPDLOG_LOGGER_ERROR(spdlog::get("game"), "Failed to open lnd file from filesystem {}: {}", path.string(),
		                    lnd::ResultToStr(result));
		throw lnd::ResultToStr(result);
	}

	// (debug, OPENBLACK_TILED_LAND) the land laid side by side, a big land for timing; as it is otherwise
	const auto copies = debug_env::TiledLandCopies(Locator::config::has_value() && Locator::config::value().debugMode);
	if (copies > 1)
	{
		SPDLOG_LOGGER_WARN(spdlog::get("game"),
		                   "Land: {} laid {} x {} times (OPENBLACK_TILED_LAND, debug only, never a reference)", path.string(),
		                   copies, copies);
	}
	Build(tiled_land::Tiled(LandData::FromLnd(lnd), copies), path.string());
}

void LandIsland::Build(const LandData& data, const std::string& name)
{
	// what the prints step kept of the land before is let go: made anew for this land
	_bakeSources.reset();
	const auto& lndBlocks = data.blocks;
	SPDLOG_LOGGER_DEBUG(spdlog::get("game"), "[LandIsland] loading {} blocks", lndBlocks.size());
	// BWLandEditor maps can have up to 128 x 128 blocks, more than 255 of them and up to 16 altitude bits; the original
	// ones have 32 x 32 and a header lookup table that matches the blocks' own coordinates (checked on all of them)
	_altitudeBits = data.altitudeBits;
	_blocksPerSide = data.blocksPerSide;
	constexpr uint16_t k_MaxBlocksPerSide = 128;
	if (_blocksPerSide > k_MaxBlocksPerSide || lndBlocks.size() >= std::numeric_limits<uint16_t>::max())
	{
		SPDLOG_LOGGER_ERROR(spdlog::get("game"), "[LandIsland] {}: {} blocks per side (at most {}), {} blocks", name,
		                    _blocksPerSide, k_MaxBlocksPerSide, lndBlocks.size());
		throw std::runtime_error("LND block grid too large");
	}
	if (_altitudeBits != 8 || _blocksPerSide != 32)
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "[LandIsland] {}: BWLandEditor map, {} x {} blocks, {} altitude bits", name,
		                   _blocksPerSide, _blocksPerSide, static_cast<int>(_altitudeBits));
	}
	_blockIndexLookup.assign(static_cast<size_t>(_blocksPerSide) * _blocksPerSide, 0);
	_landBlocks.resize(lndBlocks.size());
	for (size_t i = 0; i < _landBlocks.size(); i++)
	{
		auto block = lndBlocks[i];
		// like BWLandEditor, the block coordinates win over a map position that doesn't match them
		const auto expected = glm::vec2(block.blockX, block.blockZ) * (k_CellSize * k_CellCount);
		if (block.mapX != expected.x || block.mapZ != expected.y)
		{
			SPDLOG_LOGGER_WARN(spdlog::get("game"), "[LandIsland] block {} at ({}, {}) has map position ({}, {})", i,
			                   block.blockX, block.blockZ, block.mapX, block.mapZ);
			block.mapX = expected.x;
			block.mapZ = expected.y;
		}
		// the file's value is not kept: the land works each block's highest point out of its cells as it opens
		block.highestAltitude = LandBlock::HighestAltitude(block, _altitudeBits);
		_landBlocks[i].SetLndBlock(block);
		auto& entry = _blockIndexLookup.at(static_cast<size_t>(block.blockX) * _blocksPerSide + block.blockZ);
		if (entry == 0)
		{
			entry = static_cast<uint16_t>(i + 1);
		}
	}

	{
		std::vector<glm::vec2> positions;
		positions.reserve(_landBlocks.size());
		for (const auto& landBlock : _landBlocks)
		{
			positions.push_back(landBlock.GetMapPosition());
		}
		_blocksNear.Build(positions);
	}

	_extentIndexMin.x = std::numeric_limits<uint16_t>::max();
	_extentIndexMin.y = std::numeric_limits<uint16_t>::max();
	_extentIndexMax.x = 0;
	_extentIndexMax.y = 0;
	for (auto& b : _landBlocks)
	{
		if (_extentIndexMin.x > b.GetLndBlock()->blockX)
		{
			_extentIndexMin.x = static_cast<uint16_t>(b.GetLndBlock()->blockX);
			_extentMin.x = b.GetMapPosition().x;
		}
		if (_extentIndexMax.x < b.GetLndBlock()->blockX)
		{
			_extentIndexMax.x = static_cast<uint16_t>(b.GetLndBlock()->blockX);
			_extentMax.x = b.GetMapPosition().x;
		}
		if (_extentIndexMin.y > b.GetLndBlock()->blockZ)
		{
			_extentIndexMin.y = static_cast<uint16_t>(b.GetLndBlock()->blockZ);
			_extentMin.y = b.GetMapPosition().y;
		}
		if (_extentIndexMax.y < b.GetLndBlock()->blockZ)
		{
			_extentIndexMax.y = static_cast<uint16_t>(b.GetLndBlock()->blockZ);
			_extentMax.y = b.GetMapPosition().y;
		}
	}
	_extentMax += k_CellSize * k_CellCount;

	const auto indexSize = _extentIndexMax - _extentIndexMin + glm::u16vec2(1, 1);

	auto heightMap = std::make_unique<Texture2D>("Height Map");
	// per cell: altitude (height units) and split bit, point sampled: vs_object computes GetAltitude from them exactly
	const auto heightMapData = CreateHeightMap();
	heightMap->Create(indexSize.x * k_CellCount + 1, indexSize.y * k_CellCount + 1, 1, graphics::TextureFormat::RG32F,
	                  Wrapping::ClampEdge, Filter::Nearest,
	                  bgfx::copy(heightMapData.data(), static_cast<uint32_t>(heightMapData.size() * sizeof(heightMapData[0]))));
	_heightMaps.Reset(std::move(heightMap));

	_cellMap = std::make_unique<Texture2D>("Cell Map");
	const auto cellMapData = CreateCellMap();
	_cellMap->Create(indexSize.x * k_CellCount + 1, indexSize.y * k_CellCount + 1, 1, graphics::TextureFormat::RGBA8,
	                 Wrapping::ClampEdge, Filter::Nearest,
	                 bgfx::copy(cellMapData.data(), static_cast<uint32_t>(cellMapData.size())));

	// 256 texels per block like the original's block textures, fewer on BWLandEditor maps wider than 32 blocks (the
	// textures would pass 8192 texels)
	constexpr uint16_t k_MaxIslandTexture = 8192;
	const auto texelsPerBlock = static_cast<uint16_t>(
	    std::min<int>(lnd::LNDMaterial::k_Width, k_MaxIslandTexture / std::max(indexSize.x, indexSize.y)));
	_texelsPerBlock = texelsPerBlock;

	SPDLOG_LOGGER_DEBUG(spdlog::get("game"), "[LandIsland] loading {} countries", data.countries.size());
	_countries = data.countries;

	auto materialCount = static_cast<uint16_t>(data.materials.size());
	SPDLOG_LOGGER_DEBUG(spdlog::get("game"), "[LandIsland] loading {} textures", materialCount);
	// kept: the block texture (BlockTexture.h) is built from them again when the altitudes change
	auto& rgba5TextureData = _materialTexels;
	rgba5TextureData.assign(lnd::LNDMaterial::k_Width * lnd::LNDMaterial::k_Height * data.materials.size(), 0);
	for (size_t i = 0; i < data.materials.size(); i++)
	{
		std::memcpy(&rgba5TextureData[lnd::LNDMaterial::k_Width * lnd::LNDMaterial::k_Height * i],
		            data.materials[i].texels.data(), sizeof(data.materials[i].texels[0]) * data.materials[i].texels.size());
	}
	_materialArray = std::make_unique<Texture2D>("LandIslandMaterialArray");
	// a retexture mod's land textures (with the mod on): each picture the user changed paints the block texture at the
	// land's 256 by 256, and with its pictures or a tiling the ground's detail draws them at their own size over it
	// (CreateDetail). Without one the land's own materials as they are
	std::optional<ecs::systems::ModLandTexturesInterface::Replaced> replaced;
	_materialTiling.clear();
	_detail.reset();
	// each material's catalog name and key, for the mods' ground words (only with the mods' scripts: the game
	// without mods hashes nothing)
	if (!Locator::modScripts::has_value())
	{
		_materialNames.clear();
		_materialKeys.clear();
		_materialFertility.clear();
	}
	else
	{
		// (as the tools read them too: mod_ground_words::NamesAndKeysOf) made anew while the last land's are still held,
		// so a reader that keeps them by their address sees a new land
		auto found = mod_ground_words::NamesAndKeysOf(name, data.materials);
		_materialNames = std::move(found.names);
		_materialKeys = std::move(found.keys);
		_materialFertility = std::move(found.fertility);
	}
	if (Locator::modLandTextures::has_value())
	{
		replaced = Locator::modLandTextures::value().Replace(name, data.materials);
		_materialTiling = Locator::modLandTextures::value().TilingOf(name, data.materials);
	}
	if (replaced.has_value())
	{
		const size_t texelsPerLayer = static_cast<size_t>(lnd::LNDMaterial::k_Width) * lnd::LNDMaterial::k_Height;
		for (size_t i = 0; i < replaced->small.size() && i < data.materials.size(); ++i)
		{
			if (const auto texels =
			        land_textures::TexelsOfRgba(replaced->small[i], lnd::LNDMaterial::k_Width, lnd::LNDMaterial::k_Height);
			    texels.has_value())
			{
				std::ranges::copy(*texels, rgba5TextureData.begin() + static_cast<std::ptrdiff_t>(texelsPerLayer * i));
			}
		}
	}
	_materialArray->Create(
	    lnd::LNDMaterial::k_Width, lnd::LNDMaterial::k_Height, materialCount, TextureFormat::BGR5A1, Wrapping::ClampEdge,
	    Filter::Linear,
	    bgfx::copy(rgba5TextureData.data(), static_cast<uint32_t>(rgba5TextureData.size() * sizeof(rgba5TextureData[0]))));

	// read noise map into Texture2D
	if (data.noise.size() != _noiseMap.size() || data.bump.size() != _bumpMap.size())
	{
		throw std::runtime_error("LND noise or bump map of the wrong size");
	}
	std::ranges::copy(data.noise, _noiseMap.begin());
	_textureNoiseMap = std::make_unique<Texture2D>("LandIslandNoiseMap");
	_textureNoiseMap->Create(lnd::LNDBumpMap::k_Width, lnd::LNDBumpMap::k_Height, 1, TextureFormat::R8, Wrapping::ClampEdge,
	                         Filter::Linear,
	                         bgfx::copy(_noiseMap.data(), static_cast<uint32_t>(_noiseMap.size() * sizeof(_noiseMap[0]))));

	// read bump map into Texture2D (and keep it for the block texture)
	std::ranges::copy(data.bump, _bumpMap.begin());
	_textureBumpMap = std::make_unique<Texture2D>("LandIslandBumpMap");
	_textureBumpMap->Create(lnd::LNDBumpMap::k_Width, lnd::LNDBumpMap::k_Height, 1, TextureFormat::R8, Wrapping::Repeat,
	                        Filter::Linear,
	                        bgfx::copy(_bumpMap.data(), static_cast<uint32_t>(_bumpMap.size() * sizeof(_bumpMap[0]))));

	_smallBump = CreateSmallBumpTexture();
	PlaceTiles(data);
	CreateBlockTexture();
	if (replaced.has_value() || !_materialTiling.empty())
	{
		CreateDetail(name, replaced);
	}

	// each material's type, mean colour and small boxes (mod_ground::MaterialInfoOf, also read by the tools)
	_materialInfo.clear();
	for (const auto& material : data.materials)
	{
		_materialInfo.push_back(mod_ground::MaterialInfoOf(material));
	}

	// build the meshes (we could move this elsewhere); blocks built from the same inputs share their vertex list, and
	// each still gets its own vertex buffer, in the same order
	LandBlockMeshes sharedMeshes(_landBlocks, *this);
	for (size_t i = 0; i < _landBlocks.size(); ++i)
	{
		_landBlocks[i].BuildMesh(*this, sharedMeshes.Find(i));
	}
	bgfx::frame();
}

float LandIsland::HeightAt(glm::vec2 vec, bool seaFlattening, bool meshFlattening) const
{
	// The MapCoords of the point: ToFixed, as GetNormalAt
	return HeightAtFixed(map_coords::ToFixed(vec.x), map_coords::ToFixed(vec.y), seaFlattening, meshFlattening);
}

float LandIsland::HeightAtFixed(int32_t fixedX, int32_t fixedZ, bool seaFlattening, bool meshFlattening) const
{
	// The height of the landscape triangle under the point, in the original's integer arithmetic. MapCoords are 16.16
	// fixed point with 10 units per cell; each cell is split into two triangles along the diagonal chosen by its split
	// bit, and the fourth corner is extrapolated from the other three so that the bilinear blend below is planar on that
	// triangle.
	// the high words read signed, 0 when negative or past the side (the original checks against 512; openblack's
	// islands may be larger)
	const int32_t signedX = map_coords::SignedCellOf(fixedX);
	const int32_t signedZ = map_coords::SignedCellOf(fixedZ);
	const int32_t cellsPerSide = GetCellsPerSide();
	if (signedX < 0 || signedZ < 0 || signedX >= cellsPerSide || signedZ >= cellsPerSide)
	{
		return 0.0f;
	}
	const auto cellX = static_cast<uint16_t>(signedX);
	const auto cellZ = static_cast<uint16_t>(signedZ);
	const auto fracX = static_cast<uint32_t>(fixedX) & 0xFFFFu;
	const auto fracZ = static_cast<uint32_t>(fixedZ) & 0xFFFFu;

	// The block stores 17 x 17 cells (one shared border row), so the neighbours are +1 (z) and +17 (x).
	const auto mapCoordinates = glm::u16vec2(cellX, cellZ) >> static_cast<uint16_t>(0x4);
	const auto blockIndex = BlockIndexAt(mapCoordinates);
	if (blockIndex == 0)
	{
		return 0.0f;
	}
	const auto* cells = _landBlocks[blockIndex - 1].GetCells();
	const auto* base = &cells[(cellX & 0xF) * 0x11u + (cellZ & 0xF)];
	// the corners at +1 (z), +17 (x) and +18, the cut from the cell's split bit (land_heights::AltitudeInCell)
	const land_heights::CellCorners corners {
	    .u00 = GetCellAltitude(base[0]),
	    .u01 = GetCellAltitude(base[1]),
	    .u10 = GetCellAltitude(base[0x11]),
	    .u11 = GetCellAltitude(base[0x12]),
	    .split = base[0].properties.split != 0,
	};
	return land_heights::AltitudeInCell(fracX, fracZ, corners, seaFlattening, meshFlattening);
}

glm::vec3 LandIsland::GetNormalAt(glm::vec2 vec) const
{
	// The normal at the MapCoords of the point: every caller builds them as x * 65536 * 0.1, and 65536 * 0.1f is exactly
	// 6553.6f: ToFixed
	const glm::vec3 up(0.0f, 1.0f, 0.0f);
	const int32_t fixedX = map_coords::ToFixed(vec.x);
	const int32_t fixedZ = map_coords::ToFixed(vec.y);
	// the high words read signed (the original checks against 512; openblack's islands may be larger)
	const int32_t cellX = map_coords::SignedCellOf(fixedX);
	const int32_t cellZ = map_coords::SignedCellOf(fixedZ);
	const int32_t cellsPerSide = GetCellsPerSide();
	if (cellX < 0 || cellX >= cellsPerSide || cellZ < 0 || cellZ >= cellsPerSide)
	{
		return up;
	}
	// no block there -> up
	const auto blockIndex = BlockIndexAt(glm::u16vec2(cellX, cellZ) >> static_cast<uint16_t>(0x4));
	if (blockIndex == 0)
	{
		return up;
	}
	// the cell inside its block of 17 x 17 (the shared border row): +17 cells = x + 1, +1 = z + 1; raw altitudes, no sea
	// flattening
	const auto* cells = _landBlocks[blockIndex - 1].GetCells();
	const auto* base = &cells[static_cast<uint32_t>(cellX & 0xF) * 0x11u + static_cast<uint32_t>(cellZ & 0xF)];
	return land_normal::OfCell(static_cast<uint32_t>(fixedX) & 0xFFFFu, static_cast<uint32_t>(fixedZ) & 0xFFFFu,
	                           base[0].properties.split, GetCellAltitude(base[0]), GetCellAltitude(base[1]),
	                           GetCellAltitude(base[0x11]), GetCellAltitude(base[0x12]));
}

uint8_t LandIsland::GetNoise(glm::u8vec2 pos)
{
	return _noiseMap.at(pos.x * 256 + pos.y);
}

uint16_t LandIsland::BlockIndexAt(glm::u16vec2 blockCoordinates) const
{
	if (blockCoordinates.x >= _blocksPerSide || blockCoordinates.y >= _blocksPerSide)
	{
		return 0;
	}
	return _blockIndexLookup[static_cast<size_t>(blockCoordinates.x) * _blocksPerSide + blockCoordinates.y];
}

void LandIsland::BlocksNear(glm::vec2 eye, float reach, std::vector<size_t>& out) const
{
	_blocksNear.Candidates(eye, reach, out);
}

const LandBlock* LandIsland::GetBlock(const glm::u8vec2& coordinates) const
{
	const auto blockIndex = BlockIndexAt(glm::u16vec2(coordinates));
	if (blockIndex == 0)
	{
		return nullptr;
	}

	return &_landBlocks[blockIndex - 1];
}

constexpr lnd::LNDCell EmptyCell() noexcept
{
	lnd::LNDCell cell {};
	cell.properties.unused6 = true;
	return cell;
}

constexpr lnd::LNDCell k_EmptyCell = EmptyCell();

void LandIsland::SetCellAltitude(glm::u16vec2 cell, uint16_t altitude)
{
	// a change's first write announced, so what reads the land on other threads finishes before it; the write counted,
	// which also opens the change
	if (_altitudeEdits == _altitudeEditsCommitted)
	{
		ecs::events::Publish(ecs::events::LandAltitudesChanging {});
	}
	++_altitudeEdits;
	// every block whose mesh reads the cell: its corners run from its first cell to 16 on, and its normals read one more
	// cell either side, so the blocks from (cell - 17) / 16 to (cell + 1) / 16 along each axis
	for (int blockX = std::max(0, (static_cast<int>(cell.x) - 1) / 16 - 1); blockX <= (static_cast<int>(cell.x) + 1) / 16;
	     ++blockX)
	{
		for (int blockZ = std::max(0, (static_cast<int>(cell.y) - 1) / 16 - 1); blockZ <= (static_cast<int>(cell.y) + 1) / 16;
		     ++blockZ)
		{
			const int lowX = (blockX * 16) - 1;
			const int lowZ = (blockZ * 16) - 1;
			if (static_cast<int>(cell.x) < lowX || static_cast<int>(cell.x) > lowX + 18 || static_cast<int>(cell.y) < lowZ ||
			    static_cast<int>(cell.y) > lowZ + 18 || blockX > 0xFF || blockZ > 0xFF)
			{
				continue;
			}
			const auto blockIndex = BlockIndexAt(glm::u16vec2(blockX, blockZ));
			if (blockIndex == 0)
			{
				continue;
			}
			if (_blockCellRevisions.size() < blockIndex)
			{
				_blockCellRevisions.resize(blockIndex, 0);
			}
			++_blockCellRevisions[blockIndex - 1u];
		}
	}
	// the box of the changed corners, for the block meshes that read them
	const glm::ivec2 changed(cell);
	_changedCorners = _changedCorners.has_value() ? CornerBox {.min = glm::min(_changedCorners->min, changed),
	                                                           .max = glm::max(_changedCorners->max, changed)}
	                                              : CornerBox {.min = changed, .max = changed};
	// the corner is in its own block at (x & 15, z & 15) and, on a block border, also in the blocks before it as
	// their shared row / column 16
	for (int dx = 0; dx <= 1; ++dx)
	{
		for (int dz = 0; dz <= 1; ++dz)
		{
			if ((dx == 1 && (cell.x & 0xF) != 0) || (dz == 1 && (cell.y & 0xF) != 0))
			{
				continue;
			}
			const int blockX = (cell.x >> 4) - dx;
			const int blockZ = (cell.y >> 4) - dz;
			if (blockX < 0 || blockZ < 0)
			{
				continue;
			}
			const auto blockIndex = BlockIndexAt(glm::u16vec2(blockX, blockZ));
			if (blockIndex == 0)
			{
				continue;
			}
			auto& block = *_landBlocks[blockIndex - 1].GetLndBlock();
			const glm::ivec2 corner((cell.x & 0xF) + 16 * dx, (cell.y & 0xF) + 16 * dz);
			auto& target = block.cells.at(static_cast<size_t>(corner.x) * 17 + static_cast<size_t>(corner.y));
			target.altitude = static_cast<uint8_t>(altitude & 0xFFu);
			if (_altitudeBits > 8)
			{
				const auto highMask = static_cast<uint8_t>(0xFFu >> (16u - _altitudeBits));
				target.saveColor = static_cast<uint8_t>((target.saveColor & ~highMask) | ((altitude >> 8u) & highMask));
			}
			const size_t index = blockIndex - 1u;
			if (std::ranges::find(_changedBlocks, index) == _changedBlocks.end())
			{
				_changedBlocks.push_back(index);
			}
			// every block that keeps the corner has its texture painted again
			_blockTextureMarks.Changed(index);
		}
	}
}

void LandIsland::CommitAltitudeChanges()
{
	// the commit counted, which closes the change
	++_altitudeEdits;
	_altitudeEditsCommitted = _altitudeEdits;
	if (_changedBlocks.empty())
	{
		return;
	}
	for (const auto changed : _changedBlocks)
	{
		UpdateDetailCells(changed);
	}
	for (size_t i = 0; i < _landBlocks.size(); ++i)
	{
		const auto position = _landBlocks[i].GetBlockPosition();
		const bool near = std::ranges::any_of(_changedBlocks, [&](size_t changed) {
			const auto delta = glm::abs(_landBlocks[changed].GetBlockPosition() - position);
			return delta.x <= 1 && delta.y <= 1;
		});
		if (!near)
		{
			continue;
		}
		// Only a block whose mesh reads a changed corner is built again; the others would build the same mesh
		if (!_changedCorners.has_value() || LandBlock::ReadsCorners(position, *_changedCorners))
		{
			_landBlocks[i].BuildMesh(*this);
		}
	}
	const auto indexSize = _extentIndexMax - _extentIndexMin + glm::u16vec2(1, 1);
	const auto heightMapData = CreateHeightMap();
	auto heightMap = std::make_unique<Texture2D>("Height Map");
	heightMap->Create(indexSize.x * k_CellCount + 1, indexSize.y * k_CellCount + 1, 1, graphics::TextureFormat::RG32F,
	                  Wrapping::ClampEdge, Filter::Nearest,
	                  bgfx::copy(heightMapData.data(), static_cast<uint32_t>(heightMapData.size() * sizeof(heightMapData[0]))));
	// the map it replaces is kept for the models that keep the melting they took from it
	_heightMaps.Replace(std::move(heightMap));
	// a changed block goes through the queue as it is next drawn (UpdateBlockTextures), keeping its old texture
	// until the queue reaches it; one never drawn since the land opened has its first paint there still to come
	_changedBlocks.clear();
	_changedCorners.reset();
}

block_texture::Sources LandIsland::BlockTextureSources() const
{
	return {
	    .countries = _countries,
	    .materials = {_materialTexels, _materialTexels.size() / lnd::LNDMaterial::k_Width / lnd::LNDMaterial::k_Height},
	    .noise = _noiseMap,
	    .bump = _bumpMap,
	    .altitudeBits = _altitudeBits,
	};
}

void LandIsland::RequestBlockTextures(std::span<const glm::ivec2> drawnNearestFirst)
{
	for (const auto& coords : drawnNearestFirst)
	{
		if (glm::any(glm::lessThan(coords, glm::ivec2(0))))
		{
			continue;
		}
		const auto blockIndex = BlockIndexAt(glm::u16vec2(coords));
		if (blockIndex == 0)
		{
			continue;
		}
		// a block's texture is asked for once each time it goes out of date, by the first draw after that
		const size_t index = blockIndex - 1u;
		if (_blockTextureMarks.TakeDrawn(index))
		{
			_textureQueue.Request(static_cast<uint16_t>(index), _landBlocks[index].GetMapPosition());
		}
	}
}

void LandIsland::UpdateBlockTextures(glm::vec3 eye, int32_t detailIndex)
{
	_textureSteps.clear();
	_textureQueue.Update(eye, detailIndex, _textureSteps);
	if (_textureSteps.empty())
	{
		return;
	}
	// what the frame's prints bakes take from the whole land, up to date once for them all (the game does not change
	// between them)
	_bakeSourcesFresh = false;
	if (std::ranges::any_of(_textureSteps,
	                        [](const block_texture::Step& step) { return step.kind == block_texture::StepKind::Prints; }) &&
	    Locator::entitiesRegistry::has_value() && Locator::mapCellsSystem::has_value())
	{
		if (_bakeSources == nullptr)
		{
			_bakeSources = std::make_unique<ecs::land_prints::BakeSourcesCache>();
		}
		std::ignore = ecs::land_prints::RefreshBakeSources(*_bakeSources);
		_bakeSourcesFresh = true;
	}
	const auto sources = BlockTextureSources();
	const auto indexSize = glm::ivec2(_extentIndexMax - _extentIndexMin + glm::u16vec2(1, 1));
	const auto side = static_cast<size_t>(_texelsPerBlock);
	// (frame stats) each kind of step's time, summed over the frame's steps (Profiler::BeginSummedScoped); nothing timed
	// with no profiler
	auto* profiler = Locator::profiler::has_value() ? &Locator::profiler::value() : nullptr;
	const auto timed = [profiler](Profiler::Stage stage, const auto& work) {
		if (profiler == nullptr)
		{
			work();
			return;
		}
		const auto section = profiler->BeginSummedScoped(stage);
		work();
	};
	const auto inExtentOf = [this, &indexSize](const LandBlock& block) {
		const auto position = block.GetBlockPosition() - glm::ivec2(_extentIndexMin);
		return block.GetCells() != nullptr && glm::all(glm::greaterThanEqual(position, glm::ivec2(0))) &&
		       glm::all(glm::lessThan(position, indexSize));
	};
	// each request paints into a texture of its own, which replaces the block's when the request finishes: every
	// request the frame works has its texture before any is painted, so that none moves while the strips are
	for (const auto& step : _textureSteps)
	{
		if (std::ranges::find(_paintingBlocks, step.block, &PaintingBlock::block) == _paintingBlocks.end())
		{
			_paintingBlocks.push_back(PaintingBlock {.block = step.block, .rgba = std::vector<uint8_t>(side * side * 4)});
		}
	}
	// The frame's strips first, each its own row of cells straight into its request's texels, the rest of them left as
	// they are: on the pool's lanes, the same texels as one after another, as no two strips share a texel. A block's
	// prints only come after its last strip (block_texture::TextureQueue::Work), so they find it painted
	_stripJobs.clear();
	for (const auto& step : _textureSteps)
	{
		const auto& block = _landBlocks.at(step.block);
		// a strip past the last one (a request that went on to paint all its strips part way) holds nothing
		if (step.kind != block_texture::StepKind::Strip || !inExtentOf(block) || step.strip >= block_texture::k_StripsPerBlock)
		{
			continue;
		}
		auto& painting = *std::ranges::find(_paintingBlocks, step.block, &PaintingBlock::block);
		_stripJobs.push_back(block_texture::BoxJob {
		    .cells =
		        std::span(block.GetCells(), static_cast<size_t>(block_texture::k_CellsPerSide) * block_texture::k_CellsPerSide),
		    .sources = &sources,
		    .target = {.rgba = painting.rgba, .width = side, .origin = {0, 0}, .texelsPerBlock = _texelsPerBlock},
		    .box = {.min = {step.strip, 0}, .max = {step.strip, block_texture::k_CellsPerBlock - 1}},
		});
	}
	if (!_stripJobs.empty())
	{
		if (_texturePool == nullptr)
		{
			_texturePool = MakeWorkerPool();
		}
		timed(Profiler::Stage::LandTexturesStrips, [&] { block_texture::BuildBoxes(_stripJobs, _texturePool.get()); });
	}
	// The frame's prints, each block's baked into its texels from the objects over it now (they show with the finish):
	// on the pool's lanes, one block a job, when there are several; each reads only its own texels and the frame's
	// sources, taken before the jobs (BakeBlocks)
	_printsBlocks.clear();
	for (const auto& step : _textureSteps)
	{
		if (step.kind == block_texture::StepKind::Prints && inExtentOf(_landBlocks.at(step.block)))
		{
			auto& painting = *std::ranges::find(_paintingBlocks, step.block, &PaintingBlock::block);
			_printsBlocks.emplace_back(step.block, std::span(painting.rgba));
		}
	}
	if (!_printsBlocks.empty())
	{
		timed(Profiler::Stage::LandTexturesPrints, [&] { BakeBlocks(_printsBlocks, side); });
	}
	// then the finishes, in their order
	for (const auto& step : _textureSteps)
	{
		const auto& block = _landBlocks.at(step.block);
		const bool inExtent = inExtentOf(block);
		const auto position = block.GetBlockPosition() - glm::ivec2(_extentIndexMin);
		auto painting = std::ranges::find(_paintingBlocks, step.block, &PaintingBlock::block);
		switch (step.kind)
		{
		case block_texture::StepKind::Strip:
			break;
		case block_texture::StepKind::Prints:
			// (baked before this pass, all the frame's together)
			break;
		case block_texture::StepKind::Finish:
			if (inExtent && _blockTexture != nullptr)
			{
				const auto origin = position * static_cast<int>(_texelsPerBlock);
				timed(Profiler::Stage::LandTexturesUpload, [&] {
					_blockTexture->UpdateRegion(glm::u16vec2(origin), glm::u16vec2(_texelsPerBlock, _texelsPerBlock),
					                            painting->rgba.data(), static_cast<uint32_t>(painting->rgba.size()));
				});
				timed(Profiler::Stage::LandTexturesTile, [&] { RewriteTile(step.block, painting->rgba, side, {0, 0}); });
			}
			if (step.block < _blockPainted.size())
			{
				_blockPainted[step.block] = 1;
			}
			_paintingBlocks.erase(painting);
			break;
		}
	}
	timed(Profiler::Stage::LandTexturesLowRes, [this] { SendLowResPages(); });
}

/// A block's prints bake: its texels packed and its sources taken on the calling thread (PrepareBake), baked on any
/// thread with a scratch of its own, then its texels put back (FinishBake)
struct LandIsland::PrintsBake
{
	std::span<uint8_t> rgba;
	size_t pitch {0};
	glm::ivec2 origin {0, 0};
	size_t side {0};
	glm::uvec2 block {0, 0};
	glm::vec2 mapPosition {0.0f, 0.0f};
	/// the block's texels as the game keeps them, ARGB 4444 with a row along x
	std::vector<uint16_t> texels;
	std::optional<ecs::land_prints::BlockSources> prints;
	/// its shadows' mask when several blocks bake in two passes
	block_texture::BakeMask mask;
};

namespace
{
/// (frame stats) a part's time, summed over the frame's blocks; nothing timed with no profiler
void TimedPart(Profiler* profiler, Profiler::Stage stage, const auto& work)
{
	if (profiler == nullptr)
	{
		work();
		return;
	}
	const auto section = profiler->BeginSummedScoped(stage);
	work();
}

/// The bake's parts, each its own summed stage
constexpr std::array k_PartStages {Profiler::Stage::PrintsShadows, Profiler::Stage::PrintsFootprints,
                                   Profiler::Stage::PrintsLand,    Profiler::Stage::PrintsSnow,
                                   Profiler::Stage::PrintsApply,   Profiler::Stage::ShadowsProject,
                                   Profiler::Stage::ShadowsRaster, Profiler::Stage::ShadowsTexture};
} // namespace

std::unique_ptr<LandIsland::PrintsBake> LandIsland::PrepareBake(size_t index, std::span<uint8_t> rgba, size_t pitch,
                                                                glm::ivec2 origin)
{
	const auto size = static_cast<int32_t>(_texelsPerBlock);
	if (index >= _landBlocks.size() || size <= 0 || size > static_cast<int32_t>(low_res::k_PageSize) ||
	    !Locator::entitiesRegistry::has_value() || !Locator::mapCellsSystem::has_value())
	{
		return nullptr;
	}
	auto bake = std::make_unique<PrintsBake>();
	bake->rgba = rgba;
	bake->pitch = pitch;
	bake->origin = origin;
	bake->side = static_cast<size_t>(size);
	const auto side = bake->side;
	const auto at = [&](size_t x, size_t z) {
		return ((static_cast<size_t>(origin.y) + z) * pitch + static_cast<size_t>(origin.x) + x) * 4;
	};
	if (at(side - 1, side - 1) + 3 >= rgba.size())
	{
		return nullptr;
	}
	auto* profiler = Locator::profiler::has_value() ? &Locator::profiler::value() : nullptr;
	bake->texels.resize(side * side);
	TimedPart(profiler, Profiler::Stage::PrintsPack, [&] {
		for (size_t z = 0; z < side; ++z)
		{
			for (size_t x = 0; x < side; ++x)
			{
				const auto i = at(x, z);
				bake->texels[x * side + z] = graphics::argb4444::Pack(rgba[i], rgba[i + 1], rgba[i + 2], rgba[i + 3]);
			}
		}
	});
	const auto& lnd = *_landBlocks[index].GetLndBlock();
	bake->block = {lnd.blockX, lnd.blockZ};
	bake->mapPosition = _landBlocks[index].GetMapPosition();
	// (the registry, the meshes and the frame's sources cache are read here, on the calling thread: the snow's noise
	// and whites are loaded and made at the first)
	TimedPart(profiler, Profiler::Stage::PrintsSources, [&] {
		bake->prints.emplace(ecs::land_prints::SourcesFor(bake->block, size < static_cast<int32_t>(low_res::k_PageSize),
		                                                  _bakeSourcesFresh ? _bakeSources.get() : nullptr));
	});
	bake->prints->sources.layers = _bakeLayers;
	return bake;
}

void LandIsland::FinishBake(const PrintsBake& bake)
{
	auto* profiler = Locator::profiler::has_value() ? &Locator::profiler::value() : nullptr;
	const auto side = bake.side;
	TimedPart(profiler, Profiler::Stage::PrintsUnpack, [&] {
		for (size_t z = 0; z < side; ++z)
		{
			for (size_t x = 0; x < side; ++x)
			{
				const auto texel = graphics::argb4444::Unpack(bake.texels[x * side + z]);
				const auto i =
				    ((static_cast<size_t>(bake.origin.y) + z) * bake.pitch + static_cast<size_t>(bake.origin.x) + x) * 4;
				std::ranges::copy(texel, bake.rgba.begin() + static_cast<std::ptrdiff_t>(i));
			}
		}
	});
}

void LandIsland::BakeBlock(size_t index, std::span<uint8_t> rgba, size_t pitch, glm::ivec2 origin)
{
	auto bake = PrepareBake(index, rgba, pitch, origin);
	if (bake == nullptr)
	{
		return;
	}
	const auto size = static_cast<int32_t>(bake->side);
	if (_bakeScratch == nullptr || _bakeScratch->size != size)
	{
		_bakeScratch = std::make_unique<block_texture::BakeScratch>(size);
	}
	auto* profiler = Locator::profiler::has_value() ? &Locator::profiler::value() : nullptr;
	const block_texture::BakeTimer timer {
	    .context = profiler,
	    .begin =
	        [](void* context, block_texture::BakePart part) {
		        static_cast<Profiler*>(context)->BeginSummed(k_PartStages.at(static_cast<size_t>(part)));
	        },
	    .end =
	        [](void* context, block_texture::BakePart part) {
		        static_cast<Profiler*>(context)->EndSummed(k_PartStages.at(static_cast<size_t>(part)));
	        }};
	block_texture::BakePrints(bake->texels, bake->block, bake->mapPosition, bake->prints->sources, *_bakeScratch,
	                          profiler != nullptr ? &timer : nullptr);
	FinishBake(*bake);
}

void LandIsland::BakeBlocks(std::span<const std::pair<size_t, std::span<uint8_t>>> blocks, size_t pitch)
{
	// one block: as BakeBlock, its parts timed and its trees' shadows on the pool's lanes when it has many
	if (blocks.size() == 1)
	{
		BakeBlock(blocks.front().first, blocks.front().second, pitch, {0, 0});
		return;
	}
	// several: each made ready here in their order (its texels packed, its sources taken: the registry, the meshes and
	// the snow's noise and whites, loaded at the first, read on this thread), then in two passes. First, here in their
	// order, each block's mesh shadows into a mask of its own with the one rasteriser, whose edge tables carry over from
	// block to block as the single bake's do; then the rest of each block's bake as one job each on the pool (its
	// texture shadows into its mask, its footprints, the land's, the snow, the darkening), each lane with its own
	// texture shadows' scratch; then each put back here in their order. The bake's parts are not timed then: their whole
	// time is the caller's Prints stage
	std::vector<std::unique_ptr<PrintsBake>> bakes;
	bakes.reserve(blocks.size());
	for (const auto& [index, rgba] : blocks)
	{
		if (auto bake = PrepareBake(index, rgba, pitch, {0, 0}))
		{
			bakes.push_back(std::move(bake));
		}
	}
	if (bakes.empty())
	{
		return;
	}
	const auto size = static_cast<int32_t>(bakes.front()->side);
	if (_bakeScratch == nullptr || _bakeScratch->size != size)
	{
		_bakeScratch = std::make_unique<block_texture::BakeScratch>(size);
	}
	for (auto& bake : bakes)
	{
		block_texture::BakeMeshShadows(bake->block, bake->prints->sources, *_bakeScratch, bake->mask);
	}
	if (_texturePool == nullptr)
	{
		_texturePool = MakeWorkerPool();
	}
	_laneTextureShadows.resize(std::max(_laneTextureShadows.size(), _texturePool->GetLaneCount()));
	_texturePool->ForEach(bakes.size(), [&](size_t i, size_t lane) {
		auto& bake = *bakes[i];
		block_texture::BakeRest(bake.texels, bake.block, bake.mapPosition, bake.prints->sources, size, bake.mask,
		                        _laneTextureShadows.at(lane));
	});
	for (const auto& bake : bakes)
	{
		FinishBake(*bake);
	}
}

std::optional<LandIslandInterface::BlockTileUv> LandIsland::GetBlockTile(size_t blockIndex) const
{
	if (blockIndex >= _blockTiles.size() || _blockTiles[blockIndex].page < 0 || _lowResTexture == nullptr)
	{
		return std::nullopt;
	}
	const auto& block = *_landBlocks[blockIndex].GetLndBlock();
	return BlockTileUv {.layer = static_cast<uint16_t>(_blockTiles[blockIndex].page), .origin = {block.fuLrs, block.fvLrs}};
}

std::optional<low_res::PageTile> LandIsland::GetBlockPageTile(glm::ivec2 block) const
{
	if (glm::any(glm::lessThan(block, glm::ivec2(0))) || glm::any(glm::greaterThan(block, glm::ivec2(31))))
	{
		return std::nullopt;
	}
	const auto index = BlockIndexAt(glm::u16vec2(block));
	if (index == 0 || static_cast<size_t>(index - 1) >= _blockTiles.size())
	{
		return std::nullopt;
	}
	const auto& tile = _blockTiles[index - 1];
	if (tile.page < 0 || static_cast<size_t>(tile.page) >= _lowResPages.size())
	{
		return std::nullopt;
	}
	const auto& page = _lowResPages[static_cast<size_t>(tile.page)];
	return low_res::PageTile {.page = page.texels, .width = page.width, .height = page.height, .place = tile.place};
}

void LandIsland::PlaceTiles(const LandData& data)
{
	_lowResPages.clear();
	std::vector<uint32_t> numbers;
	for (const auto& record : data.lowResolutionTextures)
	{
		// the shipped lands' pages are all 256 x 256, the one size the card's texture holds
		if (auto page = low_res::DecodePage(record);
		    page.has_value() && page->width == low_res::k_PageSize && page->height == low_res::k_PageSize)
		{
			_lowResPages.push_back(std::move(*page));
			numbers.push_back(record.header.index);
		}
	}
	_lowResPagesChanged.assign(_lowResPages.size(), true);
	_blockTiles.assign(_landBlocks.size(), {});
	if (!_lowResPages.empty())
	{
		for (size_t i = 0; i < _landBlocks.size(); ++i)
		{
			const auto& block = *_landBlocks[i].GetLndBlock();
			const auto found = std::ranges::find(numbers, block.lowResTexture);
			_blockTiles[i] = {.page = found != numbers.end() ? static_cast<int32_t>(found - numbers.begin()) : 0,
			                  .place = {.column = block.iuLrs, .row = block.ivLrs}};
		}
	}
	_lowResTexture.reset();
	if (!_lowResPages.empty())
	{
		_lowResTexture = std::make_unique<Texture2D>("LowResolutionPages");
		// an array of at least two layers, so that the shaders sample an array however many pages the land has
		_lowResTexture->Create(static_cast<uint16_t>(low_res::k_PageSize), static_cast<uint16_t>(low_res::k_PageSize),
		                       static_cast<uint16_t>(std::max<size_t>(_lowResPages.size(), 2)), TextureFormat::RGBA8,
		                       Wrapping::ClampEdge, Filter::Linear, nullptr);
	}
}

void LandIsland::RewriteTile(size_t index, std::span<const uint8_t> rgba, size_t pitch, glm::ivec2 origin)
{
	if (index >= _blockTiles.size() || _blockTiles[index].page < 0 || _texelsPerBlock != low_res::k_PageSize)
	{
		return;
	}
	// the block's texture as the game keeps it: ARGB 4444, row x holding the texels of the block's x
	constexpr size_t k_Side = low_res::k_PageSize;
	std::vector<uint16_t> texels(k_Side * k_Side);
	for (size_t z = 0; z < k_Side; ++z)
	{
		for (size_t x = 0; x < k_Side; ++x)
		{
			const size_t at = ((static_cast<size_t>(origin.y) + z) * pitch + static_cast<size_t>(origin.x) + x) * 4;
			if (at + 3 >= rgba.size())
			{
				return;
			}
			texels[x * k_Side + z] = graphics::argb4444::Pack(rgba[at], rgba[at + 1], rgba[at + 2], rgba[at + 3]);
		}
	}
	// the neighbours whose tile has been rewritten already: before and after along z, then along x
	const auto& lnd = *_landBlocks[index].GetLndBlock();
	const auto neighbour = [this](int64_t x, int64_t z) -> std::optional<low_res::NeighbourTile> {
		if (x < 0 || z < 0 || x >= _blocksPerSide || z >= _blocksPerSide)
		{
			return std::nullopt;
		}
		const auto blockIndex = BlockIndexAt(glm::u16vec2(static_cast<uint16_t>(x), static_cast<uint16_t>(z)));
		if (blockIndex == 0)
		{
			return std::nullopt;
		}
		const auto& tile = _blockTiles.at(blockIndex - 1u);
		if (!tile.rewritten || tile.page < 0)
		{
			return std::nullopt;
		}
		return low_res::NeighbourTile {.page = _lowResPages.at(static_cast<size_t>(tile.page)).texels, .place = tile.place};
	};
	const auto x = static_cast<int64_t>(lnd.blockX);
	const auto z = static_cast<int64_t>(lnd.blockZ);
	const low_res::TileNeighbours neighbours {
	    .lowerZ = neighbour(x, z - 1),
	    .higherZ = neighbour(x, z + 1),
	    .lowerX = neighbour(x - 1, z),
	    .higherX = neighbour(x + 1, z),
	};
	auto& tile = _blockTiles[index];
	auto& page = _lowResPages.at(static_cast<size_t>(tile.page));
	if (low_res::UpdateTile(page.texels, page.width, tile.place, texels, static_cast<uint32_t>(k_Side), false, neighbours))
	{
		tile.rewritten = true;
		_lowResPagesChanged[static_cast<size_t>(tile.page)] = true;
	}
}

void LandIsland::SendLowResPages()
{
	if (_lowResTexture == nullptr || !_lowResTexture->IsValid())
	{
		return;
	}
	for (size_t i = 0; i < _lowResPages.size(); ++i)
	{
		if (!_lowResPagesChanged[i])
		{
			continue;
		}
		const auto& page = _lowResPages[i];
		std::vector<uint8_t> rgba(page.texels.size() * 4);
		for (size_t t = 0; t < page.texels.size(); ++t)
		{
			const auto texel = graphics::argb4444::Unpack(page.texels[t]);
			std::ranges::copy(texel, rgba.begin() + static_cast<std::ptrdiff_t>(t * 4));
		}
		_lowResTexture->UpdateRegion(glm::u16vec2(0, 0),
		                             glm::u16vec2(static_cast<uint16_t>(page.width), static_cast<uint16_t>(page.height)),
		                             rgba.data(), static_cast<uint32_t>(rgba.size()), static_cast<uint16_t>(i));
		_lowResPagesChanged[i] = false;
	}
}

void LandIsland::RepaintAllBlockTextures()
{
	_blockTextureMarks.AllOutOfDate();
}

void LandIsland::MarkBlocksChanged(glm::ivec2 minPlace, glm::ivec2 maxPlace)
{
	// only the places of the block grid can hold a block (BlockIndexAt answers 0 past it)
	const glm::ivec2 last(static_cast<int>(_blocksPerSide) - 1);
	const auto from = glm::max(minPlace, glm::ivec2(0));
	const auto to = glm::min(maxPlace, last);
	for (int x = from.x; x <= to.x; ++x)
	{
		for (int z = from.y; z <= to.y; ++z)
		{
			if (const auto blockIndex = BlockIndexAt(glm::u16vec2(x, z)); blockIndex != 0)
			{
				_blockTextureMarks.Changed(blockIndex - 1u);
				if (_blockRevisions.size() < blockIndex)
				{
					_blockRevisions.resize(blockIndex, 0);
				}
				++_blockRevisions[blockIndex - 1u];
				++_blocksMarked;
				// for the reader that asked (the mods' plants), at most so many, then all of them
				constexpr size_t k_MostMarkedKept = 4096;
				if (_keepMarked && !_marked.overflowed)
				{
					if (_marked.places.size() < k_MostMarkedKept)
					{
						_marked.places.emplace_back(x, z);
					}
					else
					{
						_marked.overflowed = true;
						_marked.places.clear();
					}
				}
			}
		}
	}
}

void LandIsland::KeepMarkedBlocks(bool keep)
{
	if (keep != _keepMarked)
	{
		_keepMarked = keep;
		// a reader that starts reading looks at every block it holds once
		_marked = {.places = {}, .overflowed = keep};
	}
}

LandIslandInterface::MarkedBlocks LandIsland::TakeMarkedBlocks()
{
	if (!_keepMarked)
	{
		return {.places = {}, .overflowed = true};
	}
	auto taken = std::move(_marked);
	_marked = {};
	return taken;
}

uint32_t LandIsland::BlockRevision(glm::ivec2 place) const
{
	const glm::ivec2 last(static_cast<int>(_blocksPerSide) - 1);
	if (glm::any(glm::lessThan(place, glm::ivec2(0))) || glm::any(glm::greaterThan(place, last)))
	{
		return 0;
	}
	const auto blockIndex = BlockIndexAt(glm::u16vec2(place));
	return blockIndex != 0 && blockIndex <= _blockRevisions.size() ? _blockRevisions[blockIndex - 1u] : 0;
}

uint32_t LandIsland::BlockCellsRevision(size_t index) const
{
	return index < _blockCellRevisions.size() ? _blockCellRevisions[index] : 0;
}

void LandIsland::CreateBlockTexture()
{
	// The land opens with every block out of date and none painted: a block's first paint goes through the queue as
	// it is first drawn, its low-resolution tile from the land file shown until the paint finishes, as the game's
	// first draw of a block asks for its texture. The island's texture is still filled here, unseen, so that the
	// filter across block borders samples what it did
	_blockTextureMarks.Reset(_landBlocks.size());
	_blockTextureMarks.AllOutOfDate();
	_blockPainted.assign(_landBlocks.size(), 0);
	_textureQueue.Clear();
	_paintingBlocks.clear();
	const auto indexSize = _extentIndexMax - _extentIndexMin + glm::u16vec2(1, 1);
	const auto size = indexSize * _texelsPerBlock;
	const auto bytes = static_cast<uint32_t>(static_cast<size_t>(size.x) * size.y * 4);
	// bilinear like the D3D sampling of the block textures (one texture over the whole island here, so the filter
	// also runs across block borders)
	// made without texels and then filled, so that it stays updatable: a block painted again replaces only its own
	// rectangle
	_blockTexture = std::make_unique<Texture2D>("BlockTexture");
	_blockTexture->Create(size.x, size.y, 1, TextureFormat::RGBA8, Wrapping::ClampEdge, Filter::Linear, nullptr);
	// painted straight into the memory bgfx uploads, so that the texels are neither cleared first nor copied; bgfx
	// frees it after a later bgfx::frame(), so the dumps below can still read it
	const bgfx::Memory* memory = nullptr;
	std::vector<uint8_t> unsent;
	std::span<uint8_t> texels;
	if (_blockTexture->IsValid())
	{
		memory = bgfx::alloc(bytes);
		texels = std::span(memory->data, memory->size);
	}
	else
	{
		unsent.resize(bytes);
		texels = unsent;
	}
	block_texture::BuildIslandBlockTexture(*this, _extentIndexMin, indexSize, _texelsPerBlock, _noiseMap, _bumpMap,
	                                       BlockTextureSources().materials, texels);
	// the tiles stay the land file's until each block's first paint finishes
	SendLowResPages();
	if (memory != nullptr)
	{
		_blockTexture->UpdateMemory(memory);
	}

	// Debug: OPENBLACK_DUMP_COAST_ALPHA=1 (or =<file>.png) writes the alpha nibble (x 17) and OPENBLACK_DUMP_BLOCK_TEXTURE
	// the RGBA texture, x to the right and z down from the block extent minimum
	if (const char* dump = std::getenv("OPENBLACK_DUMP_COAST_ALPHA"); dump != nullptr && dump[0] != '\0')
	{
		const std::string file = std::string(dump) == "1" ? std::string("coast_alpha.png") : std::string(dump);
		std::vector<uint8_t> alpha(texels.size() / 4);
		for (size_t i = 0; i < alpha.size(); ++i)
		{
			alpha[i] = texels[i * 4 + 3];
		}
		const int ok = stbi_write_png(file.c_str(), size.x, size.y, 1, alpha.data(), size.x);
		SPDLOG_LOGGER_INFO(spdlog::get("game"),
		                   "[LandIsland] coast alpha {} x {} ({} texels per block, first block {}, {}) -> {} ({})", size.x,
		                   size.y, _texelsPerBlock, _extentIndexMin.x, _extentIndexMin.y, file, ok != 0 ? "ok" : "FAILED");
	}
	if (const char* dump = std::getenv("OPENBLACK_DUMP_BLOCK_TEXTURE"); dump != nullptr && dump[0] != '\0')
	{
		const std::string file = std::string(dump) == "1" ? std::string("block_texture.png") : std::string(dump);
		const int ok = stbi_write_png(file.c_str(), size.x, size.y, 4, texels.data(), size.x * 4);
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "[LandIsland] block texture {} x {} -> {} ({})", size.x, size.y, file,
		                   ok != 0 ? "ok" : "FAILED");
	}
}

const lnd::LNDCell& LandIsland::GetCell(const glm::u16vec2& coordinates) const
{
	const auto mapCoordinates = coordinates >> static_cast<uint16_t>(0x4);
	const auto cellCoordinates = static_cast<glm::u8vec2>(coordinates) & static_cast<uint8_t>(0xF);
	const auto cellIndex = cellCoordinates.x * 0x11u + cellCoordinates.y;

	const auto blockIndex = BlockIndexAt(mapCoordinates);

	if (blockIndex == 0)
	{
		return k_EmptyCell;
	}
	assert(_landBlocks.size() >= blockIndex);
	return _landBlocks[blockIndex - 1].GetCells()[cellIndex];
}

void LandIsland::DumpTextures() const
{
	_materialArray->DumpTexture();
}

std::vector<float> LandIsland::CreateHeightMap() const
{
	// 16x16 cells but the last is shared
	// 32x32 block grid in the original maps (512 x 512 pixels), up to 128x128 in BWLandEditor ones
	// extra pixel at the end of the map
	// Two floats per cell (x along the texture's u, z along v): the altitude in height units, and the split bit plus 2
	// where the cell's own block is. The altitudes of all 17 x 17 cells of each block, so the last row and column of
	// the map are there too (0 where there is no block, as GetAltitude gives over the sea); a block's shared last row
	// and column are written first, so a cell's own block gives its altitude, split bit and mark, as HeightAt reads its
	// base cell from its own block.
	std::vector<float> data;
	const auto extentSize = _extentIndexMax - _extentIndexMin + glm::u16vec2(1, 1);
	const auto resolution = extentSize * static_cast<uint16_t>(k_CellCount) + static_cast<uint16_t>(1);
	data.resize(static_cast<size_t>(resolution.x) * resolution.y * 2, 0.0f);

	const auto write = [&](bool sharedEdge) {
		for (const auto& block : _landBlocks)
		{
			const auto* cells = block.GetCells();
			const auto mapPos = block.GetBlockPosition() - static_cast<glm::ivec2>(_extentIndexMin);
			for (int z = 0; z <= k_CellCount; z++)
			{
				for (int x = 0; x <= k_CellCount; x++)
				{
					if ((x == k_CellCount || z == k_CellCount) != sharedEdge)
					{
						continue;
					}
					const auto cellPos = mapPos * static_cast<int>(k_CellCount) + glm::ivec2(x, z);
					if (cellPos.x >= resolution.x || cellPos.y >= resolution.y)
					{
						continue;
					}
					const auto& cell = cells[x * (k_CellCount + 1) + z];
					auto* texel = &data[(static_cast<size_t>(cellPos.y) * resolution.x + cellPos.x) * 2];
					texel[0] = static_cast<float>(GetCellAltitude(cell));
					if (!sharedEdge)
					{
						texel[1] = (cell.properties.split ? 1.0f : 0.0f) + 2.0f;
					}
				}
			}
		}
	};
	write(true);
	write(false);
	return data;
}

std::vector<uint8_t> LandIsland::CreateCellMap() const
{
	const auto extentSize = _extentIndexMax - _extentIndexMin + glm::u16vec2(1, 1);
	const auto resolution = extentSize * static_cast<uint16_t>(k_CellCount) + static_cast<uint16_t>(1);
	// Where there is no block (the open sea) the light is full (the last entry of the light table) and there is no
	// specular: colour 0, luminosity 255
	std::vector<uint8_t> data(static_cast<size_t>(resolution.x) * resolution.y * 4, 0);
	for (size_t i = 3; i < data.size(); i += 4)
	{
		data[i] = 255;
	}
	for (const auto& block : _landBlocks)
	{
		const auto blockOffset = static_cast<glm::u16vec2>(block.GetBlockPosition() * 16);
		const auto mapPos = block.GetBlockPosition() - static_cast<glm::ivec2>(_extentIndexMin);
		// 17 x 17: the last row and column are the first ones of the next block
		for (int y = 0; y <= k_CellCount; y++)
		{
			for (int x = 0; x <= k_CellCount; x++)
			{
				const auto cellPos = mapPos * static_cast<int>(k_CellCount) + glm::ivec2(x, y);
				if (cellPos.x >= resolution.x || cellPos.y >= resolution.y)
				{
					continue;
				}
				const auto& cell = GetCell(blockOffset + glm::u16vec2(x, y));
				auto* texel = &data[(static_cast<size_t>(cellPos.y) * resolution.x + cellPos.x) * 4];
				// the cell's first dword is read as a Direct3D colour: blue, green, red
				texel[0] = cell.red;
				texel[1] = cell.green;
				texel[2] = cell.blue;
				texel[3] = cell.luminosity;
			}
		}
	}
	return data;
}

void LandIsland::DumpMaps() const
{
	const auto heights = CreateHeightMap();
	std::vector<uint8_t> data(heights.size());
	std::ranges::transform(heights, data.begin(), [](float h) { return static_cast<uint8_t>(std::min(h, 255.0f)); });
	// in the working folder, as the debug window's button has always written it
	auto file =
	    Locator::filesystem::value().Open(std::filesystem::current_path() / "dump.raw", filesystem::Stream::Mode::Write);
	file->Write(data.data(), data.size() * sizeof(data[0]));
}

// ---------------------------------------------------------------------------------------------------------------------
// The island ray cast: the land's line test (land_line) over this island's cells.

std::array<uint16_t, 4> LandIslandInterface::GetCellCorners(glm::u16vec2 cell) const
{
	const auto next = [](uint16_t v) { return static_cast<uint16_t>(v + 1u); };
	return {GetCellAltitude(GetCell(cell)), GetCellAltitude(GetCell({cell.x, next(cell.y)})),
	        GetCellAltitude(GetCell({next(cell.x), cell.y})), GetCellAltitude(GetCell({next(cell.x), next(cell.y)}))};
}

std::array<uint16_t, 4> LandIsland::GetCellCorners(glm::u16vec2 cell) const
{
	const auto blockIndex = BlockIndexAt(cell >> static_cast<uint16_t>(0x4));
	if (blockIndex == 0)
	{
		return {0, 0, 0, 0};
	}
	// the cell is at (x & 15) x 17 + (z & 15) in its block; the neighbours are +1 (z) and +17 (x)
	const auto* base = &_landBlocks[blockIndex - 1].GetCells()[(cell.x & 0xFu) * 0x11u + (cell.y & 0xFu)];
	return {GetCellAltitude(base[0]), GetCellAltitude(base[1]), GetCellAltitude(base[0x11]), GetCellAltitude(base[0x12])};
}

bool LandIslandInterface::RayCastCells(float x0, float z0, float y0, float x1, float z1, float y1, glm::vec2& hit) const
{
	if (const auto found =
	        land_line::FirstHit(glm::vec3(x0, y0, z0), glm::vec3(x1, y1, z1), land_line::CellsOf(*this), GetCellsPerSide()))
	{
		hit = *found;
		return true;
	}
	return false;
}

bool LandIslandInterface::RayCast(const glm::vec3& from, const glm::vec3& to, glm::vec2& hit, const glm::vec3& camera) const
{
	if (const auto land = land_line::LandAlong(from, to, land_line::CellsOf(*this), GetCellsPerSide()))
	{
		hit = *land;
		return true;
	}
	// without land, a line going down gets its crossing of the sea's level in `hit` either way, a hit when it is near
	// enough to the camera
	const auto sea = land_line::SeaLevelAlong(from, to, camera);
	if (!sea.has_value())
	{
		return false;
	}
	hit = sea->point;
	return sea->inReach;
}

std::vector<uint8_t> LandIsland::DetailCells() const
{
	const auto extentSize = _extentIndexMax - _extentIndexMin + glm::u16vec2(1, 1);
	const auto resolution = extentSize * static_cast<uint16_t>(k_CellCount) + static_cast<uint16_t>(1);
	// where there is no block, the open sea: no detail
	std::vector<uint8_t> cells(static_cast<size_t>(resolution.x) * resolution.y * 4, 0);
	for (size_t i = 3; i < cells.size(); i += 4)
	{
		cells[i] = 255;
	}
	for (const auto& block : _landBlocks)
	{
		const auto blockOffset = static_cast<glm::u16vec2>(block.GetBlockPosition() * 16);
		const auto mapPos = block.GetBlockPosition() - static_cast<glm::ivec2>(_extentIndexMin);
		for (int y = 0; y <= k_CellCount; y++)
		{
			for (int x = 0; x <= k_CellCount; x++)
			{
				const auto cellPos = mapPos * static_cast<int>(k_CellCount) + glm::ivec2(x, y);
				if (cellPos.x >= resolution.x || cellPos.y >= resolution.y)
				{
					continue;
				}
				const auto texel = land_detail::CellTexel(GetCell(blockOffset + glm::u16vec2(x, y)), _altitudeBits);
				std::ranges::copy(texel, cells.begin() + static_cast<std::ptrdiff_t>(
				                                             (static_cast<size_t>(cellPos.y) * resolution.x + cellPos.x) * 4));
			}
		}
	}
	return cells;
}

void LandIsland::UpdateDetailCells(size_t blockIndex)
{
	if (_detail == nullptr || blockIndex >= _landBlocks.size())
	{
		return;
	}
	const auto& block = _landBlocks[blockIndex];
	const auto blockOffset = static_cast<glm::u16vec2>(block.GetBlockPosition() * 16);
	const auto mapPos = (block.GetBlockPosition() - static_cast<glm::ivec2>(_extentIndexMin)) * static_cast<int>(k_CellCount);
	constexpr int k_Side = k_CellCount + 1;
	std::vector<uint8_t> cells(static_cast<size_t>(k_Side) * k_Side * 4);
	for (int y = 0; y < k_Side; y++)
	{
		for (int x = 0; x < k_Side; x++)
		{
			const auto texel = land_detail::CellTexel(GetCell(blockOffset + glm::u16vec2(x, y)), _altitudeBits);
			std::ranges::copy(texel, cells.begin() + static_cast<std::ptrdiff_t>((y * k_Side + x) * 4));
		}
	}
	_detail->cells->UpdateRegion(glm::u16vec2(mapPos), glm::u16vec2(k_Side, k_Side), cells.data(),
	                             static_cast<uint32_t>(cells.size()));
}

void LandIsland::CreateDetail(std::string_view land,
                              const std::optional<ecs::systems::ModLandTexturesInterface::Replaced>& replaced)
{
	auto detail = std::make_unique<Detail>();
	const size_t count = _materialTexels.size() / (static_cast<size_t>(lnd::LNDMaterial::k_Width) * lnd::LNDMaterial::k_Height);
	constexpr auto k_Side = static_cast<uint16_t>(lnd::LNDMaterial::k_Width);
	uint64_t bytes = 0;
	// the materials as the block texture paints with them, 8-bit and opaque, with their mips
	std::vector<std::vector<std::vector<uint8_t>>> lows(count);
	for (size_t m = 0; m < count; ++m)
	{
		std::vector<uint8_t> rgba;
		rgba.reserve(static_cast<size_t>(k_Side) * k_Side * 4);
		const std::span<const uint16_t> texels(_materialTexels.data() + (m * k_Side * k_Side),
		                                       static_cast<size_t>(k_Side) * k_Side);
		for (const auto texel : texels)
		{
			const auto widen = [](uint32_t v) { return static_cast<uint8_t>(((v * 255U) + 15U) / 31U); };
			rgba.push_back(widen((texel >> 10U) & 31U));
			rgba.push_back(widen((texel >> 5U) & 31U));
			rgba.push_back(widen(texel & 31U));
			rgba.push_back(255);
		}
		for (auto& level : mod_texture_mips::Chain(rgba, k_Side, k_Side))
		{
			bytes += level.rgba.size();
			lows[m].push_back(std::move(level.rgba));
		}
	}
	detail->low = std::make_unique<Texture2D>("LandDetailLow");
	detail->low->CreateMippedArray(k_Side, static_cast<uint16_t>(count), Wrapping::Repeat, lows);
	// the mod's pictures, or one white texel where it changed none
	detail->high = std::make_unique<Texture2D>("LandDetailHigh");
	if (replaced.has_value() && !replaced->high.empty())
	{
		detail->high->CreateMippedArray(static_cast<uint16_t>(replaced->side), static_cast<uint16_t>(replaced->high.size()),
		                                Wrapping::Repeat, replaced->high);
		for (const auto& levels : replaced->high)
		{
			for (const auto& level : levels)
			{
				bytes += level.size();
			}
		}
	}
	else
	{
		const std::vector<std::vector<std::vector<uint8_t>>> white {{{255, 255, 255, 255}}};
		detail->high->CreateMippedArray(1, 1, Wrapping::Repeat, white);
	}
	// the table: the countries, the cone weights, then each material's repeats and its picture's layer
	auto table = land_detail::CountryTable(_countries);
	const auto cones = land_detail::ConeTable();
	table.insert(table.end(), cones.begin(), cones.end());
	std::vector<uint8_t> own(256 * 4, 0);
	for (size_t m = 0; m < count && m < 256; ++m)
	{
		own[m * 4] = m < _materialTiling.size() ? std::max<uint8_t>(_materialTiling[m], 1) : 1;
		own[(m * 4) + 1] = replaced.has_value() && m < replaced->highLayerOf.size()
		                       ? static_cast<uint8_t>(std::min<uint32_t>(replaced->highLayerOf[m], 255U))
		                       : 0;
	}
	table.insert(table.end(), own.begin(), own.end());
	const auto rows = static_cast<uint16_t>(_countries.size() + 2);
	detail->table = std::make_unique<Texture2D>("LandDetailTable");
	detail->table->Create(256, rows, 1, TextureFormat::RGBA8, Wrapping::ClampEdge, Filter::Nearest,
	                      bgfx::copy(table.data(), static_cast<uint32_t>(table.size())));
	bytes += table.size();
	// the cells and the noise
	const auto cells = DetailCells();
	const auto resolution = _cellMap->GetResolution();
	detail->cells = std::make_unique<Texture2D>("LandDetailCells");
	detail->cells->Create(resolution.x, resolution.y, 1, TextureFormat::RGBA8, Wrapping::ClampEdge, Filter::Nearest,
	                      bgfx::copy(cells.data(), static_cast<uint32_t>(cells.size())));
	bytes += cells.size();
	detail->noise = std::make_unique<Texture2D>("LandDetailNoise");
	detail->noise->Create(lnd::LNDBumpMap::k_Width, lnd::LNDBumpMap::k_Height, 1, TextureFormat::R8, Wrapping::Repeat,
	                      Filter::Nearest, bgfx::copy(_noiseMap.data(), static_cast<uint32_t>(_noiseMap.size())));
	bytes += _noiseMap.size();
	detail->textures = {
	    .high = detail->high.get(),
	    .low = detail->low.get(),
	    .table = detail->table.get(),
	    .cells = detail->cells.get(),
	    .noise = detail->noise.get(),
	    .sizes = glm::vec4(static_cast<float>(_countries.size()), static_cast<float>(rows),
	                       static_cast<float>(detail->high->GetResolution().x), 0.0f),
	};
	_detail = std::move(detail);
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "Mods: retexture: the ground's detail of {}: {} pictures, {:.1f} MB", land,
	                   replaced.has_value() ? replaced->high.size() : 0, static_cast<double>(bytes) / (1024.0 * 1024.0));
}
