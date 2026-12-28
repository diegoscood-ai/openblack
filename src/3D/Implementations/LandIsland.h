/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "3D/BlockBake.h"
#include "3D/BlockTexture.h"
#include "3D/BlockTextureQueue.h"
#include "3D/BlocksInReach.h"
#include "3D/LandBlock.h"
#include "3D/LandIslandInterface.h"
#include "3D/LowResTile.h"
#include "3D/VersionedMaps.h"
#include "ECS/Systems/ModLandTexturesInterface.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::ecs::land_prints
{
struct BakeSourcesCache;
} // namespace openblack::ecs::land_prints

namespace openblack
{
struct LandData;

class LandIsland final: public LandIslandInterface
{
public:
	explicit LandIsland(const std::filesystem::path& path);
	/// A land made in memory, as the testbed's flat land is
	explicit LandIsland(const LandData& data);
	~LandIsland() noexcept;

	void LoadFromFile(const std::filesystem::path& path);

	[[nodiscard]] float GetHeightAt(glm::vec2 vec) const override { return HeightAt(vec, true); }
	[[nodiscard]] float GetUnflattenedHeightAt(glm::vec2 vec) const override { return HeightAt(vec, false); }
	[[nodiscard]] float GetDrawnHeightAt(glm::vec2 vec) const override { return HeightAt(vec, false, true); }
	/// meshFlattening: every corner of 3 or less at 0, as the landscape mesh is drawn (GetDrawnHeightAt)
	[[nodiscard]] float HeightAt(glm::vec2 vec, bool seaFlattening, bool meshFlattening = false) const;
	/// HeightAt of a point given as its MapCoords' own 16.16 x and z
	[[nodiscard]] float HeightAtFixed(int32_t fixedX, int32_t fixedZ, bool seaFlattening, bool meshFlattening = false) const;
	[[nodiscard]] float GetHeightAtFixed(int32_t fixedX, int32_t fixedZ) const override
	{
		return HeightAtFixed(fixedX, fixedZ, true);
	}
	[[nodiscard]] glm::vec3 GetNormalAt(glm::vec2) const override;
	[[nodiscard]] const LandBlock* GetBlock(const glm::u8vec2& coordinates) const;
	[[nodiscard]] const lnd::LNDCell& GetCell(const glm::u16vec2& coordinates) const override;
	[[nodiscard]] bool HasBlockAt(const glm::u16vec2& coordinates) const override
	{
		return BlockIndexAt(coordinates >> static_cast<uint16_t>(0x4)) != 0;
	}
	[[nodiscard]] uint8_t GetAltitudeBits() const override { return _altitudeBits; }
	void SetCellAltitude(glm::u16vec2 cell, uint16_t altitude) override;
	void CommitAltitudeChanges() override;
	[[nodiscard]] uint16_t GetCellsPerSide() const override { return static_cast<uint16_t>(_blocksPerSide * k_CellCount); }
	/// From the cell's own block: its border row and column too, also where the next block is missing (the ray cell test)
	[[nodiscard]] std::array<uint16_t, 4> GetCellCorners(glm::u16vec2 cell) const override;
	void RequestBlockTextures(std::span<const glm::ivec2> drawnNearestFirst) override;
	void UpdateBlockTextures(glm::vec3 eye, int32_t detailIndex) override;
	void RepaintAllBlockTextures() override;
	void MarkBlocksChanged(glm::ivec2 minPlace, glm::ivec2 maxPlace) override;
	[[nodiscard]] uint32_t BlockRevision(glm::ivec2 place) const override;
	[[nodiscard]] uint64_t BlocksMarkedCount() const override { return _blocksMarked; }
	void KeepMarkedBlocks(bool keep) override;
	[[nodiscard]] MarkedBlocks TakeMarkedBlocks() override;
	[[nodiscard]] uint32_t BlockCellsRevision(size_t index) const override;
	[[nodiscard]] std::optional<BlockTileUv> GetBlockTile(size_t blockIndex) const override;
	[[nodiscard]] const graphics::Texture2D* GetLowResTexture() const override { return _lowResTexture.get(); }
	[[nodiscard]] std::optional<low_res::PageTile> GetBlockPageTile(glm::ivec2 block) const override;
	void SetTilesOnly(bool tilesOnly) override { _tilesOnly = tilesOnly; }
	[[nodiscard]] bool TilesOnly() const override { return _tilesOnly; }
	[[nodiscard]] bool AwaitsFirstPaint(size_t blockIndex) const override
	{
		return blockIndex < _blockPainted.size() && _blockPainted[blockIndex] == 0;
	}
	void SetShowTextureLevels(bool show) override { _showTextureLevels = show; }
	[[nodiscard]] bool ShowTextureLevels() const override { return _showTextureLevels; }
	void SetBakeLayers(uint8_t layers) override { _bakeLayers = layers; }
	[[nodiscard]] uint8_t BakeLayers() const override { return _bakeLayers; }
	[[nodiscard]] size_t BlockTextureRequests() const override { return _textureQueue.Requests().size(); }

	// Debug
	void DumpTextures() const override;
	void DumpMaps() const override;

private:
	/// The land from its data; name only for the log
	void Build(const LandData& data, const std::string& name);
	[[nodiscard]] std::vector<float> CreateHeightMap() const;
	/// Index + 1 of the block at these block coordinates, 0 where there is none
	[[nodiscard]] uint16_t BlockIndexAt(glm::u16vec2 blockCoordinates) const;
	[[nodiscard]] std::vector<uint8_t> CreateCellMap() const;
	/// Builds the block texture of the whole island (BlockTexture.h); OPENBLACK_DUMP_COAST_ALPHA writes it to a PNG
	void CreateBlockTexture();
	/// What the block texture is painted from
	[[nodiscard]] block_texture::Sources BlockTextureSources() const;
	std::vector<LandBlock> _landBlocks;
	std::vector<lnd::LNDCountry> _countries;
	std::vector<LandMaterialInfo> _materialInfo;

	/// Index + 1 of the block at (x * _blocksPerSide + z), 0 where there is none; built from the blocks' own
	/// coordinates because the header table only covers 32 x 32 blocks and 255 indices (BWLandEditor maps go beyond)
	std::vector<uint16_t> _blockIndexLookup;
	/// The blocks by the 160 m square of their map position, made as the land opens (BlocksNear)
	blocks_in_reach::Grid _blocksNear;
	uint16_t _blocksPerSide {32};
	uint8_t _altitudeBits {8};
	/// The blocks whose altitudes changed since the last CommitAltitudeChanges, by index
	std::vector<size_t> _changedBlocks;
	/// The altitudes' edits: each cell's altitude set and each commit counted, never going back (AltitudeEdits), and the
	/// count at the last commit. A change is open, and was announced (ecs::events::LandAltitudesChanging), while they
	/// differ
	uint64_t _altitudeEdits {0};
	uint64_t _altitudeEditsCommitted {0};
	/// Per block: its texture is out of date, and it has been drawn since the land opened
	block_texture::BlockMarks _blockTextureMarks;
	/// each block's count of the times it was marked changed (BlockRevision), by its index
	std::vector<uint32_t> _blockRevisions;
	/// how many times a block was marked changed, all blocks together (BlocksMarkedCount)
	uint64_t _blocksMarked {0};
	/// the block places marked since the reader last took them, kept only while one asked (KeepMarkedBlocks)
	bool _keepMarked {false};
	MarkedBlocks _marked;
	/// each block's count of the altitudes set in the cells its mesh reads (BlockCellsRevision), by its index
	std::vector<uint32_t> _blockCellRevisions;
	/// Each block has had its first paint, through the queue (until then it shows its tile)
	std::vector<uint8_t> _blockPainted;
	/// The block textures waiting to be painted again, and the steps of the last frame's work
	block_texture::TextureQueue _textureQueue;
	std::vector<block_texture::Step> _textureSteps;
	/// A request's own texture while its strips are painted (RGBA8, rows along z): the block's texture keeps showing
	/// until the request finishes
	struct PaintingBlock
	{
		uint16_t block;
		std::vector<uint8_t> rgba;
	};
	std::vector<PaintingBlock> _paintingBlocks;
	/// The frame's strips to paint, kept for their room, and the pool they are painted on (made at the first)
	std::vector<block_texture::BoxJob> _stripJobs;
	std::unique_ptr<WorkerPool> _texturePool;
	/// The frame's blocks whose prints are baked, and each lane's texture shadows' scratch when several are baked on the
	/// pool
	std::vector<std::pair<size_t, std::span<uint8_t>>> _printsBlocks;
	std::vector<block_texture::TextureShadowScratch> _laneTextureShadows;
	/// The prints step's scratch (the shadow mask and its rasteriser), and (debug) the layers it bakes
	std::unique_ptr<block_texture::BakeScratch> _bakeScratch;
	uint8_t _bakeLayers {block_texture::k_BakeAll};
	/// what the prints step takes from the whole land (its own prints, the snow's whites), kept from one block's bake to
	/// the next and made again only when they change (ecs::land_prints::SourcesFor)
	std::unique_ptr<ecs::land_prints::BakeSourcesCache> _bakeSources;
	/// whether this frame's steps brought it up to date (UpdateBlockTextures), else a bake makes its own afresh
	bool _bakeSourcesFresh {false};
	/// The block's prints baked into its texels as the prints step does it: RGBA8 of ARGB4444, `pitch` texels a row,
	/// the block's first texel at `origin`
	void BakeBlock(size_t index, std::span<uint8_t> rgba, size_t pitch, glm::ivec2 origin);
	/// A block's prints bake, in three parts: made ready on the calling thread, baked on any, put back on the calling
	/// one (LandIsland.cpp)
	struct PrintsBake;
	[[nodiscard]] std::unique_ptr<PrintsBake> PrepareBake(size_t index, std::span<uint8_t> rgba, size_t pitch,
	                                                      glm::ivec2 origin);
	void FinishBake(const PrintsBake& bake);
	/// The frame's blocks' prints, each (block, its texels at origin 0, 0): one as BakeBlock, several on the pool
	void BakeBlocks(std::span<const std::pair<size_t, std::span<uint8_t>>> blocks, size_t pitch);
	/// (debug) every block's tile only; each block tinted by its texture level
	bool _tilesOnly {false};
	bool _showTextureLevels {false};
	/// The corners SetCellAltitude changed since the last CommitAltitudeChanges
	std::optional<CornerBox> _changedCorners;
	/// The land file's low-resolution pages (ARGB 4444), and which of them changed since they were last sent to the card
	std::vector<low_res::Page> _lowResPages;
	std::vector<bool> _lowResPagesChanged;
	/// The pages on the card, one layer each (RGBA8, each nibble x 17); none without pages
	std::unique_ptr<graphics::Texture2D> _lowResTexture;
	/// Each block's tile: the page it is on (none: -1), where on it, and whether it has been rewritten since the land
	/// opened
	struct BlockTile
	{
		int32_t page {-1};
		low_res::TilePlace place;
		bool rewritten {false};
	};
	std::vector<BlockTile> _blockTiles;
	/// The pages and each block's tile, from the land file: a block's page is the one of the number it names, the first
	/// page when there is none of that number
	void PlaceTiles(const LandData& data);
	/// A block's tile rewritten from its finished texture (RGBA8 of ARGB 4444, rows along z, `pitch` texels a row, the
	/// block's first texel at `origin`), as every paint of a block ends: its page is then out of date
	void RewriteTile(size_t index, std::span<const uint8_t> rgba, size_t pitch, glm::ivec2 origin);
	/// The changed pages to the card
	void SendLowResPages();

	// Renderer, Dynamics
public:
	[[nodiscard]] std::vector<LandBlock>& GetBlocks() override { return _landBlocks; }
	[[nodiscard]] const std::vector<LandBlock>& GetBlocks() const override { return _landBlocks; }
	void BlocksNear(glm::vec2 eye, float reach, std::vector<size_t>& out) const override;
	[[nodiscard]] const std::vector<lnd::LNDCountry>& GetCountries() const override { return _countries; }
	[[nodiscard]] const std::vector<LandMaterialInfo>& GetMaterialInfo() const override { return _materialInfo; }

	[[nodiscard]] const graphics::Texture2D& GetAlbedoArray() const override { return *_materialArray; }
	[[nodiscard]] const graphics::Texture2D& GetBump() const override { return *_textureBumpMap; }
	[[nodiscard]] const graphics::Texture2D& GetSmallBump() const override { return *_smallBump; }
	[[nodiscard]] const graphics::Texture2D& GetHeightMap() const override { return _heightMaps.Current(); }
	[[nodiscard]] uint32_t HeightMapVersion() const override { return _heightMaps.Version(); }
	[[nodiscard]] uint64_t AltitudeEdits() const override { return _altitudeEdits; }
	[[nodiscard]] const graphics::Texture2D& GetHeightMapAt(uint32_t version) const override { return _heightMaps.At(version); }
	[[nodiscard]] const graphics::Texture2D& GetCellMap() const override { return *_cellMap; }
	[[nodiscard]] const graphics::Texture2D* GetBlockTexture() const override { return _blockTexture.get(); }
	[[nodiscard]] std::span<const std::string> GetMaterialNames() const override { return _materialNames; }
	[[nodiscard]] std::span<const std::string> GetMaterialKeys() const override { return _materialKeys; }
	[[nodiscard]] std::span<const float> GetMaterialColourFertility() const override { return _materialFertility; }
	[[nodiscard]] const LandDetailTextures* GetDetail() const override
	{
		return _detail != nullptr ? &_detail->textures : nullptr;
	}

	[[nodiscard]] U16Extent2 GetIndexExtent() const override { return U16Extent2 {_extentIndexMin, _extentIndexMax}; }
	[[nodiscard]] Extent2 GetExtent() const override { return Extent2 {_extentMin, _extentMax}; }

	uint8_t GetNoise(glm::u8vec2 pos) override;

private:
	std::unique_ptr<graphics::Texture2D> _materialArray;
	std::unique_ptr<graphics::Texture2D> _countryLookup;

	/// The height map, and those the altitude changes replaced (version n is the map before the n+1th change)
	VersionedMaps<graphics::Texture2D> _heightMaps;
	std::unique_ptr<graphics::Texture2D> _cellMap;
	std::unique_ptr<graphics::Texture2D> _blockTexture;
	uint16_t _texelsPerBlock {256};
	std::unique_ptr<graphics::Texture2D> _textureNoiseMap;
	std::unique_ptr<graphics::Texture2D> _textureBumpMap;
	std::shared_ptr<graphics::Texture2D> _smallBump; ///< from the texture cache

	glm::u16vec2 _extentIndexMin;
	glm::u16vec2 _extentIndexMax;
	glm::vec2 _extentMin;
	glm::vec2 _extentMax;

	std::array<uint8_t, 256 * 256> _noiseMap;
	std::array<uint8_t, 256 * 256> _bumpMap {};
	std::vector<uint16_t> _materialTexels; ///< the LND material textures one after another, raw B5G5R5 [x * 256 + z]
	/// each material's catalog name and key (GetMaterialNames), only with the mods' scripts
	std::vector<std::string> _materialNames;
	std::vector<std::string> _materialKeys;
	std::vector<float> _materialFertility;
	/// a retexture mod's repeats of each material over a block, which the ground's detail draws; empty without one
	std::vector<uint8_t> _materialTiling;
	/// the ground's detail (LandDetailTextures), with a retexture mod's pictures or tiling only
	struct Detail
	{
		std::unique_ptr<graphics::Texture2D> high;
		std::unique_ptr<graphics::Texture2D> low;
		std::unique_ptr<graphics::Texture2D> table;
		std::unique_ptr<graphics::Texture2D> cells;
		std::unique_ptr<graphics::Texture2D> noise;
		LandDetailTextures textures;
	};
	std::unique_ptr<Detail> _detail;
	/// Makes the ground's detail textures from the land's materials as the block texture paints with them, the mod's
	/// pictures and the tiling; logs their bytes once
	void CreateDetail(std::string_view land, const std::optional<ecs::systems::ModLandTexturesInterface::Replaced>& replaced);
	/// The detail's cells (land_detail::CellTexel) over the cell map
	[[nodiscard]] std::vector<uint8_t> DetailCells() const;
	/// The detail's cells of a block's 17 by 17 again, after its altitudes changed
	void UpdateDetailCells(size_t blockIndex);
};
} // namespace openblack

/*
LH3DIsland methods:
AdjustAlti((void *))
BuildSoundTGA((char *))
Create((void))
CreateCommonPart((void))
CreateSmallBump((void))
Draw((void))
DrawUnderWater((void))
GetAltitude((LH3DMapCoords const &))
GetAltitudeAndSetColorSpecular((LH3DMapCoords const &,ulong *,ulong *))
GetCell((long,long))
GetColorAndSpecular((LH3DMapCoords const &,ulong *,ulong *))
GetColorAndSpecular((LHPoint const *,ulong *,ulong *))
GetCountry((long,long,uchar &))
GetFogValue((LHPoint const *,ulong,ulong *))
GetIndex((long,long))
GetNormal((LH3DMapCoords const &,LHPoint *))
GetTerrainMaterial((ulong,ulong))
IsCompressed((void))
LoadFromDisk((char *))
PreDraw((void))
RayCast((LHPoint const &,LHPoint const &,float *,float *))
RayCastFrom2DPoint((LHCoord const &,float *,float *,bool,float))
RayCastInternal((float,float,float,float,float,float))
Release((void))
ReleaseSmallBump((void))
RequestUpdateAllTextures((void))
SaveOnDisk((char *))
SetColor((long,long,uchar))
SetCountry((long,long,long))
SetFileToLoad((char *))
SetFogColor((float,float,float,ulong))
SetFogMinMax((float,float))
SetHeightAsByte((long,long,long))
UseLowResTexture((int))
*/
