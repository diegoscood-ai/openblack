/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LandLight.h"

#include <cmath>
#include <cstring>

#include <algorithm>
#include <array>
#include <utility>

#include <LNDFile.h>
#include <glm/common.hpp>
#include <spdlog/spdlog.h>

#include "3D/LandBlock.h"
#include "3D/LandColourStamps.h"
#include "3D/LandIslandInterface.h"
#include "3D/LandLightTable.h"
#include "Common/StringUtils.h"
#include "Common/WorkerPool.h"
#include "ECS/Systems/RenderFrameSystemInterface.h"
#include "FileSystem/FileSystemInterface.h"
#include "Graphics/Texture2D.h"
#include "Locator.h"
#include "Resources/ResourcesInterface.h"

namespace openblack
{
namespace
{
constexpr int k_ShadowFloor = 0x30; ///< the darkest a shadow stamp makes a cell
constexpr float k_CellScale = 0.1f;

/// What the renderer keeps from frame to frame (Locator::renderFrameSystem)
openblack::ecs::systems::RenderFrameSystemInterface& RenderFrame()
{
	return openblack::Locator::renderFrameSystem::value();
}

/// The colour and the light of a cell's dword
uint32_t ColourOf(uint32_t dword)
{
	return dword | 0xFF000000u;
}
uint32_t LightOf(const LandLightTable& table, uint32_t dword)
{
	return table.GetRaw(dword >> 24u);
}

/// The 4 cells lerped along z (wz) and then along x (wx), the colours and the lights
land_light::Sample Bilinear(const LandLightTable& table, uint32_t c00, uint32_t c01, uint32_t c10, uint32_t c11, int wx, int wz)
{
	const auto mix = [wx, wz](uint32_t a00, uint32_t a01, uint32_t a10, uint32_t a11) {
		return land_light::LerpBytes(land_light::LerpBytes(a00, a01, wz), land_light::LerpBytes(a10, a11, wz), wx);
	};
	land_light::Sample sample;
	// The colours and the lights, each | 0xFF000000
	sample.specular = mix(ColourOf(c00), ColourOf(c01), ColourOf(c10), ColourOf(c11)) | 0xFF000000u;
	sample.diffuse = mix(LightOf(table, c00), LightOf(table, c01), LightOf(table, c10), LightOf(table, c11)) | 0xFF000000u;
	return sample;
}

/// The 4 cells from (ix, iz); false when the cell is off the map or in no block
bool FourCells(const land_light::Cells& cells, glm::ivec2 cell, std::array<uint32_t, 4>& out)
{
	if (!land_light::HasBlock(cells, cell))
	{
		return false;
	}
	// the first cell's block's 17 x 17 hold the neighbours z + 1, x + 1 and both: all four are read from its copies,
	// its edge included
	const auto block = land_light::BlockOf(cell);
	const std::array<glm::ivec2, 4> offsets = {glm::ivec2(0, 0), glm::ivec2(0, 1), glm::ivec2(1, 0), glm::ivec2(1, 1)};
	for (size_t i = 0; i < offsets.size(); ++i)
	{
		if (!land_light::CellIn(cells, block, cell + offsets.at(i), out.at(i)))
		{
			return false;
		}
	}
	return true;
}

/// The cell map index of a global cell; nothing off the map
std::optional<size_t> MapIndex(const land_light::Cells& cells, glm::ivec2 cell)
{
	const glm::ivec2 local = cell - cells.firstCell;
	if (local.x < 0 || local.y < 0 || local.x >= cells.size.x || local.y >= cells.size.y)
	{
		return std::nullopt;
	}
	return static_cast<size_t>(local.y) * static_cast<size_t>(cells.size.x) + static_cast<size_t>(local.x);
}

/// A stamp's texels over the cells of its clipped range (land_light::ApplyStamp): `origin` is its first cell in the
/// copies' window, `range` its first and end texel rows (i, along x) and columns (j, along z). Mode 2 (one byte a texel)
/// darkens the luminosity, mode 1 (three bytes) adds or keeps the brighter colour
template <int Mode>
void StampCells(const land_light::Stamp& stamp, glm::ivec2 weight, glm::ivec2 origin, int width, std::array<int, 4> range,
                const std::vector<uint8_t>& covered, std::vector<uint32_t>& cells)
{
	constexpr size_t k_Bpp = Mode == 1 ? 3 : 1;
	const auto row = static_cast<size_t>(stamp.pitch) * k_Bpp;
	const auto lerp = [](int a, int b, int w) { return a + (((b - a) * w) >> 8); };
	const auto alpha = static_cast<uint32_t>(stamp.alpha);
	const auto [iFirst, iEnd, jFirst, jEnd] = range;
	// along the cells' rows (z outer, x inner), so the cells are read and written in their order: each cell of the
	// clipped range is a texel of its own (x = origin.x + i, z = origin.y + j, both within the window), read from the
	// stamp's texels alone, so the order within the stamp leaves every cell as it was
	for (int j = jFirst; j < jEnd; ++j)
	{
		const auto at = static_cast<size_t>(j) * k_Bpp;
		for (int i = iFirst; i < iEnd; ++i)
		{
			const uint8_t* rowAt = stamp.texels + static_cast<size_t>(i) * row;
			const uint8_t* rowNext = rowAt + row;
			const auto index =
			    static_cast<size_t>(origin.y + j) * static_cast<size_t>(width) + static_cast<size_t>(origin.x + i);
			if (index >= cells.size() || index >= covered.size() || covered[index] == 0)
			{
				continue;
			}
			auto& cell = cells[index];
			const auto bilinear = [&](size_t c) {
				const int r1 = lerp(rowAt[at + c], rowAt[at + k_Bpp + c], weight.y);
				const int r2 = lerp(rowNext[at + c], rowNext[at + k_Bpp + c], weight.y);
				return lerp(r1, r2, weight.x) & 0xFF;
			};
			if constexpr (Mode == 2)
			{
				// Shadow: darkens the luminosity, never below the floor
				const int r = bilinear(0);
				int v = 255 - static_cast<int>((static_cast<uint32_t>(255 - r) * alpha) / 255u);
				v = std::max(v, k_ShadowFloor);
				const auto luminosity = static_cast<int>(cell >> 24u);
				if (v < luminosity)
				{
					cell = (cell & 0x00FFFFFFu) | static_cast<uint32_t>(v) << 24u;
				}
			}
			else
			{
				// Light: texel byte c into the cell's byte 2 - c
				for (size_t c = 0; c < 3; ++c)
				{
					const int r = bilinear(c);
					const auto v = static_cast<int>((static_cast<uint32_t>(r) * alpha) / 255u);
					const uint32_t shift = static_cast<uint32_t>(2 - c) * 8u;
					const auto old = static_cast<int>((cell >> shift) & 0xFFu);
					const int value = stamp.keepBrighter != 0 ? std::max(old, v) : std::min(old + v, 255);
					cell = (cell & ~(0xFFu << shift)) | static_cast<uint32_t>(value) << shift;
				}
			}
		}
	}
}

} // namespace

const LandLightTable& land_light::CurrentTable() noexcept
{
	return RenderFrame().GetLandLightTable();
}

uint32_t land_light::FullLight(const LandLightTable& table) noexcept
{
	return table.GetRaw(255);
}

glm::vec4 land_light::SeaColour(const LandLightTable& table) noexcept
{
	return glm::vec4(table.GetColour(255), 1.0f);
}

uint32_t land_light::LerpBytes(uint32_t a, uint32_t b, int w) noexcept
{
	uint32_t out = 0;
	for (const uint32_t shift : {16u, 8u, 0u})
	{
		const auto from = static_cast<int32_t>((a >> shift) & 0xFFu);
		const auto to = static_cast<int32_t>((b >> shift) & 0xFFu);
		// arithmetic shift: floor((to - from) w / 256), what the logical shr and the mask leave in the byte
		out |= static_cast<uint32_t>((from + (((to - from) * w) >> 8)) & 0xFF) << shift;
	}
	return out;
}

const land_light::Cells& land_light::GetCells() noexcept
{
	return RenderFrame().GetLandCells();
}

void land_light::SetCells(Cells cells)
{
	RenderFrame().SetLandCells(std::move(cells));
}

bool land_light::HasBlock(const Cells& cells, glm::ivec2 cell) noexcept
{
	const int mapCells = cells.blocksASide * 16;
	if (cell.x < 0 || cell.y < 0 || cell.x >= mapCells || cell.y >= mapCells)
	{
		return false;
	}
	const auto slot = BlockSlot(cells.blocksASide, BlockOf(cell));
	return slot.has_value() && *slot < cells.blocks.size() && cells.blocks[*slot] != 0;
}

glm::ivec2 land_light::BlockOf(glm::ivec2 cell) noexcept
{
	return {cell.x >> 4, cell.y >> 4};
}

bool land_light::BlockDrawn(const Cells& cells, glm::ivec2 block) noexcept
{
	const auto slot = BlockSlot(cells.blocksASide, block);
	if (!slot.has_value())
	{
		return false;
	}
	if (cells.drawn.empty())
	{
		return true;
	}
	return *slot < cells.drawn.size() && cells.drawn[*slot] != 0;
}

bool land_light::CellIn(const Cells& cells, glm::ivec2 block, glm::ivec2 cell, uint32_t& dword) noexcept
{
	const auto slot = BlockSlot(cells.blocksASide, block);
	if (!slot.has_value() || *slot >= cells.blocks.size() || cells.blocks[*slot] == 0)
	{
		return false;
	}
	// one of the block's 17 x 17: its own 16 and the first of the next block along x and z
	const glm::ivec2 inBlock = cell - block * 16;
	if (inBlock.x < 0 || inBlock.y < 0 || inBlock.x >= k_BlockCells || inBlock.y >= k_BlockCells)
	{
		return false;
	}
	const auto index = MapIndex(cells, cell);
	if (!index.has_value() || *index >= cells.cells.size() || cells.covered.at(*index) == 0)
	{
		return false;
	}
	const bool ofUndrawn = !BlockDrawn(cells, block) && *index < cells.undrawn.size();
	dword = ofUndrawn ? cells.undrawn[*index] : cells.cells[*index];
	return true;
}

bool land_light::CellAt(const Cells& cells, glm::ivec2 cell, uint32_t& dword) noexcept
{
	const int mapCells = cells.blocksASide * 16;
	if (cell.x < 0 || cell.y < 0 || cell.x >= mapCells || cell.y >= mapCells)
	{
		return false;
	}
	return CellIn(cells, BlockOf(cell), cell, dword);
}

std::vector<land_light::CellCopy> land_light::CopiesOf(const Cells& cells, glm::ivec2 cell)
{
	const auto own = BlockOf(cell);
	std::vector<glm::ivec2> holders {own};
	if ((cell.y & 15) == 0)
	{
		holders.emplace_back(own.x, own.y - 1);
	}
	if ((cell.x & 15) == 0)
	{
		holders.emplace_back(own.x - 1, own.y);
		if ((cell.y & 15) == 0)
		{
			holders.emplace_back(own.x - 1, own.y - 1);
		}
	}
	std::vector<CellCopy> copies;
	for (const auto& block : holders)
	{
		uint32_t dword = 0;
		if (CellIn(cells, block, cell, dword))
		{
			copies.push_back({.block = block, .drawn = BlockDrawn(cells, block), .dword = dword});
		}
	}
	return copies;
}

size_t land_light::SplitCells(const Cells& cells)
{
	if (cells.size.x <= 0)
	{
		return 0;
	}
	size_t split = 0;
	const auto width = static_cast<size_t>(cells.size.x);
	for (size_t i = 0; i < cells.cells.size() && i < cells.undrawn.size(); ++i)
	{
		if (cells.cells[i] == cells.undrawn[i])
		{
			continue;
		}
		const glm::ivec2 cell = cells.firstCell + glm::ivec2(static_cast<int>(i % width), static_cast<int>(i / width));
		const auto copies = CopiesOf(cells, cell);
		const bool drawn = std::ranges::any_of(copies, [](const CellCopy& copy) { return copy.drawn; });
		const bool undrawn = std::ranges::any_of(copies, [](const CellCopy& copy) { return !copy.drawn; });
		split += drawn && undrawn ? 1 : 0;
	}
	return split;
}

std::vector<uint8_t> land_light::TexelsOf(const Cells& cells)
{
	const auto k_Side = static_cast<size_t>(CopiesSide(cells.blocksASide));
	// a missing block's copies and the cells off the map: colour 0, luminosity 255
	std::vector<uint8_t> out(k_Side * k_Side * 4, 0);
	for (size_t i = 0; i < k_Side * k_Side; ++i)
	{
		out[i * 4 + 3] = 0xFF;
	}
	for (int bx = 0; bx < cells.blocksASide; ++bx)
	{
		for (int bz = 0; bz < cells.blocksASide; ++bz)
		{
			const glm::ivec2 block(bx, bz);
			for (int i = 0; i < k_BlockCells; ++i)
			{
				for (int j = 0; j < k_BlockCells; ++j)
				{
					uint32_t c = 0;
					if (!CellIn(cells, block, block * 16 + glm::ivec2(i, j), c))
					{
						continue;
					}
					const auto texel =
					    static_cast<size_t>(bz * k_BlockCells + j) * k_Side + static_cast<size_t>(bx * k_BlockCells + i);
					out[texel * 4 + 0] = static_cast<uint8_t>(c >> 16u); // red, byte 2
					out[texel * 4 + 1] = static_cast<uint8_t>(c >> 8u);
					out[texel * 4 + 2] = static_cast<uint8_t>(c);
					out[texel * 4 + 3] = static_cast<uint8_t>(c >> 24u);
				}
			}
		}
	}
	return out;
}

std::vector<uint8_t> land_light::Texels()
{
	return TexelsOf(RenderFrame().GetLandCells());
}

bool land_light::WriteTexels(const Cells& cells, std::vector<uint8_t>& out, std::span<const uint8_t> previous, WorkerPool* pool)
{
	const int blocksASide = cells.blocksASide;
	const auto k_Side = static_cast<size_t>(CopiesSide(blocksASide));
	out.resize(k_Side * k_Side * 4);
	// (each row compared with the previous texels while it is still near, until one differs)
	bool differs = previous.size() != out.size();
	const size_t k_RowBytes = k_Side * 4;
	// each block's kind once: 0 missing, 1 drawn, 2 not drawn (CellIn: an undrawn block's copies are `undrawn` where it
	// holds the cell)
	const auto sideSize = static_cast<size_t>(std::max(blocksASide, 0));
	std::vector<uint8_t> kinds(sideSize * sideSize, 0);
	for (int bx = 0; bx < blocksASide; ++bx)
	{
		for (int bz = 0; bz < blocksASide; ++bz)
		{
			const auto slot = (static_cast<size_t>(bx) * sideSize) + static_cast<size_t>(bz);
			kinds[slot] = BlockKind(cells, slot);
		}
	}
	// each texel column's cell in the window along x, or -1 off it: texel x = block x * 17 + i holds cell x block x * 16 + i
	std::vector<int> localXs(k_Side, -1);
	for (size_t tx = 0; tx < k_Side; ++tx)
	{
		const auto bx = static_cast<int>(tx) / k_BlockCells;
		const int localX = (bx * 16) + (static_cast<int>(tx) % k_BlockCells) - cells.firstCell.x;
		localXs[tx] = localX < 0 || localX >= cells.size.x ? -1 : localX;
	}
	// texel by texel along the rows, each written once: its cell's bytes red (byte 2), green, blue and the luminosity;
	// a missing block's or an uncovered cell's, colour 0 and luminosity 255. The rows in runs, on the pool's threads when
	// it has some (each run writes and compares its own rows alone; the runs' answers taken together), else all in one
	// run on the caller's: the same bytes either way
	const auto writeRows = [&](size_t firstRow, size_t endRow) {
		bool rowsDiffer = differs;
		auto* texel = out.data() + (firstRow * k_RowBytes);
		for (size_t tz = firstRow; tz < endRow; ++tz)
		{
			auto* const rowStart = texel;
			// (the row's comparison once it is written)
			const auto compareRow = [&]() {
				if (!rowsDiffer)
				{
					rowsDiffer = std::memcmp(rowStart, previous.data() + (tz * k_RowBytes), k_RowBytes) != 0;
				}
			};
			const auto bz = static_cast<int>(tz) / k_BlockCells;
			const int localZ = (bz * 16) + (static_cast<int>(tz) % k_BlockCells) - cells.firstCell.y;
			const bool rowIn = localZ >= 0 && localZ < cells.size.y;
			for (size_t tx = 0; tx < k_Side; ++tx, texel += 4)
			{
				texel[0] = 0;
				texel[1] = 0;
				texel[2] = 0;
				texel[3] = 0xFF;
				const int localX = localXs[tx];
				if (!rowIn || localX < 0)
				{
					continue;
				}
				const auto kind = kinds[(tx / k_BlockCells * sideSize) + static_cast<size_t>(bz)];
				if (kind == 0)
				{
					continue;
				}
				const auto index =
				    (static_cast<size_t>(localZ) * static_cast<size_t>(cells.size.x)) + static_cast<size_t>(localX);
				if (index >= cells.cells.size() || index >= cells.covered.size() || cells.covered[index] == 0)
				{
					continue;
				}
				const uint32_t c = kind == 2 && index < cells.undrawn.size() ? cells.undrawn[index] : cells.cells[index];
				texel[0] = static_cast<uint8_t>(c >> 16U);
				texel[1] = static_cast<uint8_t>(c >> 8U);
				texel[2] = static_cast<uint8_t>(c);
				texel[3] = static_cast<uint8_t>(c >> 24U);
			}
			compareRow();
		}
		return rowsDiffer;
	};
	// (a run of 32 rows each on a pool with threads, enough rows for two runs at least; else the one run)
	constexpr size_t k_RowsAPart = 32;
	const size_t k_MostParts = (k_Side + k_RowsAPart - 1) / k_RowsAPart;
	const bool inRuns = pool != nullptr && pool->GetLaneCount() > 1 && k_Side >= 2 * k_RowsAPart;
	const size_t parts = inRuns ? k_MostParts : 1;
	std::vector<uint8_t> partDiffers(std::max<size_t>(k_MostParts, 1), 0);
	const auto runPart = [&](size_t part, size_t /*lane*/) {
		const size_t firstRow = inRuns ? part * k_RowsAPart : 0;
		const size_t endRow = inRuns ? std::min(firstRow + k_RowsAPart, k_Side) : k_Side;
		partDiffers[part] = writeRows(firstRow, endRow) ? 1 : 0;
	};
	if (inRuns)
	{
		pool->ForEach(parts, runPart);
	}
	else
	{
		runPart(0, 0);
	}
	return std::ranges::any_of(partDiffers, [](uint8_t part) { return part != 0; });
}

void land_light::BeginFrame(const LandIslandInterface& island, uint32_t generation)
{
	auto& frame = RenderFrame();
	const auto extent = island.GetExtent();
	const auto firstCell = glm::ivec2(glm::floor(extent.minimum * k_CellScale + 0.5f));
	const auto size = glm::ivec2(island.GetCellMap().GetResolution());
	if (const auto& current = frame.GetLandCells();
	    current.island != &island || current.generation != generation || current.firstCell != firstCell || current.size != size)
	{
		Cells cells {
		    .firstCell = firstCell,
		    .size = size,
		    .island = &island,
		    .generation = generation,
		};
		const auto count = static_cast<size_t>(size.x) * static_cast<size_t>(size.y);
		// no block: full light (luminosity 255) and colour 0, like the cell map (LandIsland::CreateCellMap)
		cells.base.assign(count, 0xFF000000u);
		cells.covered.assign(count, 0);
		cells.blocksASide = BlocksASideOf(island);
		cells.blocks = BlocksOf(island);
		for (const auto& block : island.GetBlocks())
		{
			const auto& lnd = block.GetLndBlock();
			if (!lnd)
			{
				continue;
			}
			const glm::ivec2 position = block.GetBlockPosition();
			for (int x = 0; x <= 16; ++x)
			{
				for (int z = 0; z <= 16; ++z)
				{
					const glm::ivec2 local = position * 16 + glm::ivec2(x, z) - firstCell;
					if (local.x < 0 || local.y < 0 || local.x >= size.x || local.y >= size.y)
					{
						continue;
					}
					const auto& cell = lnd->cells.at(static_cast<size_t>(x) * 17 + static_cast<size_t>(z));
					const auto index =
					    static_cast<size_t>(local.y) * static_cast<size_t>(size.x) + static_cast<size_t>(local.x);
					// the first dword: blue, green, red (a D3DCOLOR), luminosity
					cells.base[index] = static_cast<uint32_t>(cell.blue) | static_cast<uint32_t>(cell.green) << 8u |
					                    static_cast<uint32_t>(cell.red) << 16u | static_cast<uint32_t>(cell.luminosity) << 24u;
					cells.covered[index] = 1;
				}
			}
		}
		frame.SetLandCells(std::move(cells));
	}
	frame.RestoreLandCells();
}

land_light::Sample land_light::At(const Cells& cells, const LandLightTable& table, glm::vec2 xz) noexcept
{
	// x 0.1 and z 0.1, truncated
	const float fx = xz.x * k_CellScale;
	const float fz = xz.y * k_CellScale;
	const glm::ivec2 cell(static_cast<int>(fx), static_cast<int>(fz));
	std::array<uint32_t, 4> c {};
	if (!FourCells(cells, cell, c))
	{
		return {FullLight(table), 0xFF000000u};
	}
	// trunc((f - trunc(f)) x 256)
	const int wx = static_cast<int>((fx - static_cast<float>(cell.x)) * 256.0f);
	const int wz = static_cast<int>((fz - static_cast<float>(cell.y)) * 256.0f);
	return Bilinear(table, c[0], c[1], c[2], c[3], wx, wz);
}

land_light::Sample land_light::At(const LandLightTable& table, glm::vec2 xz) noexcept
{
	return At(RenderFrame().GetLandCells(), table, xz);
}

bool land_light::OnTheMap(const Cells& cells, glm::vec2 xz) noexcept
{
	const glm::ivec2 cell(static_cast<int>(xz.x * k_CellScale), static_cast<int>(xz.y * k_CellScale));
	std::array<uint32_t, 4> c {};
	return FourCells(cells, cell, c);
}

int land_light::BlocksASideOf(const LandIslandInterface& island)
{
	return (static_cast<int>(island.GetCellsPerSide()) + 15) / 16;
}

std::vector<uint8_t> land_light::BlocksOf(const LandIslandInterface& island)
{
	const int side = BlocksASideOf(island);
	std::vector<uint8_t> blocks(static_cast<size_t>(side) * static_cast<size_t>(side), 0);
	for (const auto& block : island.GetBlocks())
	{
		if (!block.GetLndBlock())
		{
			continue;
		}
		const glm::ivec2 position = block.GetBlockPosition();
		if (const auto slot = BlockSlot(side, position); slot.has_value())
		{
			blocks[*slot] = 1;
		}
	}
	return blocks;
}

bool land_light::FullLightAt(int blocksASide, std::span<const uint8_t> blocks, glm::vec2 xz) noexcept
{
	const glm::ivec2 cell(static_cast<int>(xz.x * k_CellScale), static_cast<int>(xz.y * k_CellScale));
	const int side = blocksASide;
	const int mapCells = side * 16;
	if (cell.x < 0 || cell.y < 0 || cell.x >= mapCells || cell.y >= mapCells)
	{
		return true;
	}
	const auto slot = BlockSlot(side, BlockOf(cell));
	return !slot.has_value() || *slot >= blocks.size() || blocks[*slot] == 0;
}

land_light::Sample land_light::AtCellShift(const Cells& cells, const LandLightTable& table, glm::ivec2 cell) noexcept
{
	std::array<uint32_t, 4> c {};
	if (!FourCells(cells, cell, c))
	{
		return {FullLight(table), 0xFF000000u};
	}
	// The weights are CellX >> 8 and CellZ >> 8
	return Bilinear(table, c[0], c[1], c[2], c[3], cell.x >> 8, cell.y >> 8);
}

land_light::Sample land_light::AtCell(const Cells& cells, const LandLightTable& table, glm::ivec2 cell) noexcept
{
	uint32_t dword = 0;
	if (!HasBlock(cells, cell) || !CellAt(cells, cell, dword))
	{
		return {FullLight(table), 0xFF000000u};
	}
	return {LightOf(table, dword), ColourOf(dword)};
}

land_light::ObjectLight land_light::ObjectLightOf(const ObjectLightClass& object) noexcept
{
	if (object.tree)
	{
		return {ObjectMode::CellShift, true};
	}
	if (object.bilinearWithoutHaze)
	{
		return {ObjectMode::Bilinear, false};
	}
	if ((object.worshipSite || object.totem) && !object.burning)
	{
		return {ObjectMode::Cell, false};
	}
	if (object.spellIcon && object.iconColouredAtPlace)
	{
		return {};
	}
	if (object.spellIcon || object.cellSeed)
	{
		return {ObjectMode::Cell, false};
	}
	if (object.flyingAnimal)
	{
		return {ObjectMode::Full, false};
	}
	return {};
}

land_light::ObjectLight land_light::AtItsPlace(ObjectLight light, bool fullLight) noexcept
{
	if (fullLight && (light.mode == ObjectMode::Bilinear || light.mode == ObjectMode::CellShift))
	{
		light.mode = ObjectMode::Full;
	}
	return light;
}

std::optional<land_light::ObjectLight> land_light::AtomRowLight(bool landscapeColour, bool fullLight,
                                                                uint32_t sourceLightCode) noexcept
{
	if (!landscapeColour)
	{
		return std::nullopt;
	}
	const auto own = sourceLightCode != 0u ? ResolveObjectLight(0.0f, sourceLightCode) : ObjectLight {};
	return AtItsPlace(own, fullLight);
}

float land_light::DrawLightField(bool drawNoHaze, ObjectLight light) noexcept
{
	return static_cast<float>((drawNoHaze ? 1 : 0) + 2 * static_cast<int>(light.mode) + (light.haze ? 0 : 8));
}

glm::vec4 land_light::LandLightOrigin(const glm::mat4& row, bool isHand, const std::optional<glm::vec3>& lightPoint) noexcept
{
	if (lightPoint.has_value())
	{
		return {*lightPoint, 1.0f};
	}
	return isHand ? glm::vec4(glm::vec3(row[3]), 1.0f) : glm::vec4(0.0f);
}

uint32_t land_light::RowLightCode(ObjectLight light) noexcept
{
	return 1u + (light.haze ? 0u : 1u) + 2u * static_cast<uint32_t>(light.mode);
}

land_light::ObjectLight land_light::ResolveObjectLight(float drawField, uint32_t rowCode) noexcept
{
	const auto field = static_cast<uint32_t>(drawField);
	const bool drawNoHaze = (field & 1u) != 0u;
	if (rowCode != 0u)
	{
		const uint32_t code = rowCode - 1u;
		return {static_cast<ObjectMode>((code >> 1u) & 3u), !drawNoHaze && (code & 1u) == 0u};
	}
	return {static_cast<ObjectMode>((field >> 1u) & 3u), !drawNoHaze && (field & 8u) == 0u};
}

bool land_light::AddStamp(const glm::vec3& position, const uint8_t* texels, int pitch, bool centre, float alpha, int mode,
                          int keepBrighter)
{
	auto& frame = RenderFrame();
	if (frame.GetLandStamps().size() >= land_colour_stamps::k_MaxStamps)
	{
		return false;
	}
	Stamp stamp;
	// alpha x 255, clamped, truncated
	stamp.alpha = land_colour_stamps::Strength(alpha);
	stamp.position = position;
	stamp.texels = texels;
	stamp.pitch = pitch;
	stamp.mode = mode;
	stamp.keepBrighter = keepBrighter;
	if (centre)
	{
		// (pitch - 1) x 5 off x and z
		const auto corner = land_colour_stamps::CentredCorner(position, pitch);
		stamp.position.x = corner.x;
		stamp.position.z = corner.y;
	}
	frame.AddLandStamp(stamp);
	return true;
}

void land_light::ApplyStamp(const Stamp& stamp, glm::ivec2 firstCell, glm::ivec2 size, const std::vector<uint8_t>& covered,
                            std::vector<uint32_t>& cells, int mapCells)
{
	ApplyStampToRows(stamp, firstCell, size, covered, cells, {0, size.y}, mapCells);
}

void land_light::ApplyStampsInBands(std::span<const Stamp* const> stamps, glm::ivec2 firstCell, glm::ivec2 size,
                                    const std::vector<uint8_t>& covered, std::vector<uint32_t>& cells, WorkerPool* pool,
                                    int mapCells)
{
	// a band a lane, of at least 8 rows (fewer would cost more in each band's clipping than they save)
	constexpr int k_LeastBandRows = 8;
	const int lanes = pool != nullptr ? static_cast<int>(pool->GetLaneCount()) : 1;
	const int bandRows = std::max(k_LeastBandRows, (size.y + lanes - 1) / std::max(1, lanes));
	const int bands = (size.y + bandRows - 1) / bandRows;
	if (pool == nullptr || lanes < 2 || bands < 2 || stamps.empty())
	{
		for (const auto* stamp : stamps)
		{
			ApplyStampToRows(*stamp, firstCell, size, covered, cells, {0, size.y}, mapCells);
		}
		return;
	}
	pool->ForEach(static_cast<size_t>(bands), [&](size_t band, size_t /*lane*/) {
		const int first = static_cast<int>(band) * bandRows;
		const std::pair rows {first, std::min(first + bandRows, size.y)};
		for (const auto* stamp : stamps)
		{
			ApplyStampToRows(*stamp, firstCell, size, covered, cells, rows, mapCells);
		}
	});
}

void land_light::ApplyStampToRows(const Stamp& stamp, glm::ivec2 firstCell, glm::ivec2 size,
                                  const std::vector<uint8_t>& covered, std::vector<uint32_t>& cells, std::pair<int, int> rows,
                                  int mapCells)
{
	// The bpp per mode (modes 1..8: 3, 1, 1, 1, 1, 1, 1, 4); only 1 and 2 stamp
	if ((stamp.mode != 1 && stamp.mode != 2) || stamp.texels == nullptr || stamp.pitch < 2)
	{
		return;
	}
	const auto placement = land_colour_stamps::Place(glm::vec2(stamp.position.x, stamp.position.z));
	const int ix = placement.cell.x;
	const int iz = placement.cell.y;
	// The stamp covers pitch - 1 cells each way, clipped to the land's cells (0x200 on the original's maps) and to the
	// copies' window
	const int count = stamp.pitch - 1;
	const int iFirst = std::max({0, -ix, firstCell.x - ix});
	const int iEnd = std::min({count, mapCells - ix, firstCell.x + size.x - ix});
	// (the window's rows rows.first .. rows.second: origin.y + j within them, origin.y = iz - firstCell.y)
	const int jFirst = std::max({0, -iz, firstCell.y - iz, rows.first + firstCell.y - iz});
	const int jEnd = std::min({count, mapCells - iz, firstCell.y + size.y - iz, rows.second + firstCell.y - iz});
	if (stamp.mode == 2)
	{
		StampCells<2>(stamp, placement.weight, glm::ivec2(ix, iz) - firstCell, size.x, {iFirst, iEnd, jFirst, jEnd}, covered,
		              cells);
	}
	else
	{
		StampCells<1>(stamp, placement.weight, glm::ivec2(ix, iz) - firstCell, size.x, {iFirst, iEnd, jFirst, jEnd}, covered,
		              cells);
	}
}

bool land_light::StampMeetsDrawnBlocks(const Stamp& stamp, const Cells& cells, std::span<const uint8_t> drawnBlocks)
{
	if (drawnBlocks.empty())
	{
		return true;
	}
	// the stamp's cells as ApplyStamp clips them, global
	const auto placement = land_colour_stamps::Place(glm::vec2(stamp.position.x, stamp.position.z));
	const int ix = placement.cell.x;
	const int iz = placement.cell.y;
	const int count = stamp.pitch - 1;
	const int mapCells = cells.blocksASide * 16;
	const int iFirst = std::max({0, -ix, cells.firstCell.x - ix});
	const int iEnd = std::min({count, mapCells - ix, cells.firstCell.x + cells.size.x - ix});
	const int jFirst = std::max({0, -iz, cells.firstCell.y - iz});
	const int jEnd = std::min({count, mapCells - iz, cells.firstCell.y + cells.size.y - iz});
	if (iFirst >= iEnd || jFirst >= jEnd)
	{
		return false;
	}
	// the blocks [b * 16, b * 16 + 16] (each block's 17 cells, as StampedCellsInto marks them) that meet them
	const auto blocksOf = [&cells](int first, int end) {
		const int low = first <= k_BlockCells - 1 ? 0 : (first - (k_BlockCells - 1) + 15) / 16;
		const int high = std::min((end - 1) / 16, cells.blocksASide - 1);
		return std::pair(low, high);
	};
	const auto [xLow, xHigh] = blocksOf(ix + iFirst, ix + iEnd);
	const auto [zLow, zHigh] = blocksOf(iz + jFirst, iz + jEnd);
	for (int x = xLow; x <= xHigh; ++x)
	{
		for (int z = zLow; z <= zHigh; ++z)
		{
			const auto slot = (static_cast<size_t>(x) * static_cast<size_t>(cells.blocksASide)) + static_cast<size_t>(z);
			if (slot < drawnBlocks.size() && drawnBlocks[slot] != 0 && slot < cells.blocks.size() && cells.blocks[slot] != 0)
			{
				return true;
			}
		}
	}
	return false;
}

void land_light::ApplyStamps(std::span<const uint8_t> drawnBlocks, std::span<const uint16_t> drawnSlots)
{
	RenderFrame().ApplyLandStamps(drawnBlocks, drawnSlots);
}

namespace
{
/// Each cell index of the block in `slot`'s 17 x 17 cells within the cells' window
template <typename Visit>
void ForBlockCells(const land_light::Cells& cells, size_t slot, size_t count, Visit visit)
{
	const auto side = static_cast<size_t>(std::max(cells.blocksASide, 1));
	const glm::ivec2 first = glm::ivec2(static_cast<int>(slot / side), static_cast<int>(slot % side)) * 16 - cells.firstCell;
	for (int x = 0; x <= 16; ++x)
	{
		for (int z = 0; z <= 16; ++z)
		{
			const glm::ivec2 local = first + glm::ivec2(x, z);
			if (local.x < 0 || local.y < 0 || local.x >= cells.size.x || local.y >= cells.size.y)
			{
				continue;
			}
			const auto index = static_cast<size_t>(local.y) * static_cast<size_t>(cells.size.x) + static_cast<size_t>(local.x);
			if (index < count)
			{
				visit(index);
			}
		}
	}
}

[[nodiscard]] bool Stamped(const land_light::Cells& cells, std::span<const uint8_t> drawnBlocks, size_t slot)
{
	return drawnBlocks[slot] != 0 && cells.blocks.at(slot) != 0;
}
} // namespace

void land_light::StampedCellsInto(const Cells& cells, std::span<const uint8_t> drawnBlocks, std::vector<uint8_t>& stamped)
{
	if (drawnBlocks.empty())
	{
		stamped = cells.covered;
		return;
	}
	stamped.assign(cells.covered.size(), 0);
	for (size_t slot = 0; slot < drawnBlocks.size() && slot < cells.blocks.size(); ++slot)
	{
		if (!Stamped(cells, drawnBlocks, slot))
		{
			continue;
		}
		ForBlockCells(cells, slot, stamped.size(), [&](size_t index) { stamped[index] = cells.covered.at(index); });
	}
}

size_t land_light::StampedCellsKept(const Cells& cells, std::span<const uint8_t> drawnBlocks, std::vector<uint8_t>& stamped,
                                    std::vector<uint16_t>& marked, bool& whole, std::span<const uint16_t> drawnSlots,
                                    size_t* walked)
{
	if (drawnBlocks.empty())
	{
		stamped = cells.covered;
		marked.clear();
		whole = true;
		return cells.blocks.size();
	}
	if (whole || stamped.size() != cells.covered.size())
	{
		// made again: no cell marked, no block listed (a new land's cells, or the last frame marked every cell)
		stamped.assign(cells.covered.size(), 0);
		marked.clear();
		whole = false;
	}
	// this frame's marked blocks, in slot order as the last frame's list: the drawn entries given, or found among all
	std::vector<uint16_t> now;
	if (!drawnSlots.empty())
	{
		for (const auto slot : drawnSlots)
		{
			if (slot < drawnBlocks.size() && slot < cells.blocks.size() && Stamped(cells, drawnBlocks, slot))
			{
				now.push_back(slot);
			}
		}
	}
	else
	{
		for (size_t slot = 0; slot < drawnBlocks.size() && slot < cells.blocks.size(); ++slot)
		{
			if (Stamped(cells, drawnBlocks, slot))
			{
				now.push_back(static_cast<uint16_t>(slot));
			}
		}
	}
	if (walked != nullptr)
	{
		*walked = drawnSlots.empty() ? std::min(drawnBlocks.size(), cells.blocks.size()) : drawnSlots.size();
	}
	// A cell is covered's when a block marked this frame holds it, else 0 (StampedCellsInto). Between the two lists
	// only the blocks that left (cleared) and joined (marked) change; a block in both keeps its marks. A block's 17 x
	// 17 cells share their edges and corners with its 8 neighbours, so a cleared block's neighbours still marked are
	// marked again after the clears: every cell ends as clearing every last block and marking every block now gives
	const auto fill = [&](size_t slot) {
		ForBlockCells(cells, slot, stamped.size(), [&](size_t index) { stamped[index] = cells.covered.at(index); });
	};
	const auto isNow = [&now](int64_t slot) {
		return slot >= 0 && std::ranges::binary_search(now, static_cast<uint16_t>(slot));
	};
	std::vector<uint16_t> joined;
	std::vector<uint16_t> refill;
	size_t written = 0;
	const auto side = static_cast<int64_t>(std::max(cells.blocksASide, 1));
	size_t i = 0;
	size_t j = 0;
	while (i < marked.size() || j < now.size())
	{
		if (j == now.size() || (i < marked.size() && marked[i] < now[j]))
		{
			// left: cleared, and its neighbours still marked are marked again below
			ForBlockCells(cells, marked[i], stamped.size(), [&](size_t index) { stamped[index] = 0; });
			const int64_t x = marked[i] / side;
			const int64_t z = marked[i] % side;
			for (int64_t dx = -1; dx <= 1; ++dx)
			{
				for (int64_t dz = -1; dz <= 1; ++dz)
				{
					const int64_t nx = x + dx;
					const int64_t nz = z + dz;
					if ((dx != 0 || dz != 0) && nx >= 0 && nz >= 0 && nx < side && nz < side && isNow(nx * side + nz))
					{
						refill.push_back(static_cast<uint16_t>(nx * side + nz));
					}
				}
			}
			++written;
			++i;
		}
		else if (i == marked.size() || now[j] < marked[i])
		{
			joined.push_back(now[j]);
			++written;
			++j;
		}
		else
		{
			++i;
			++j;
		}
	}
	for (const auto slot : refill)
	{
		fill(slot);
	}
	for (const auto slot : joined)
	{
		fill(slot);
	}
	marked.swap(now);
	return written;
}

land_light::CellsWrite land_light::WriteCells()
{
	return RenderFrame().WriteLandCells();
}

void land_light::BlockMarks::Reset(int blocksASide)
{
	_side = std::max(blocksASide, 0);
	_flags.assign(static_cast<size_t>(_side) * static_cast<size_t>(_side), 0);
	_marked.clear();
}

void land_light::BlockMarks::Mark(size_t slot)
{
	if (slot < _flags.size() && _flags[slot] == 0)
	{
		_flags[slot] = 1;
		_marked.push_back(static_cast<uint32_t>(slot));
	}
}

void land_light::BlockMarks::MarkCells(glm::ivec2 first, glm::ivec2 last)
{
	// block b holds the cells b x 16 .. b x 16 + 16: a cell c is held by the blocks (c - 1) >> 4 .. c >> 4
	// (>> 4 rounds down, below 0 too)
	const int lowX = std::max((first.x - 1) >> 4, 0);
	const int lowZ = std::max((first.y - 1) >> 4, 0);
	const int highX = std::min(last.x >> 4, _side - 1);
	const int highZ = std::min(last.y >> 4, _side - 1);
	for (int x = lowX; x <= highX; ++x)
	{
		for (int z = lowZ; z <= highZ; ++z)
		{
			Mark((static_cast<size_t>(x) * static_cast<size_t>(_side)) + static_cast<size_t>(z));
		}
	}
}

void land_light::BlockMarks::MarkAll()
{
	for (size_t slot = 0; slot < _flags.size(); ++slot)
	{
		Mark(slot);
	}
}

void land_light::BlockMarks::Clear() noexcept
{
	for (const auto slot : _marked)
	{
		_flags[slot] = 0;
	}
	_marked.clear();
}

bool land_light::BlockMarks::Has(size_t slot) const noexcept
{
	return slot < _flags.size() && _flags[slot] != 0;
}

void land_light::RestoreBlocks(Cells& cells, std::span<const uint32_t> slots)
{
	const size_t count = std::min({cells.base.size(), cells.cells.size(), cells.undrawn.size()});
	for (const auto slot : slots)
	{
		ForBlockCells(cells, slot, count, [&](size_t index) {
			cells.cells[index] = cells.base[index];
			cells.undrawn[index] = cells.base[index];
		});
	}
}

std::optional<std::pair<glm::ivec2, glm::ivec2>> land_light::StampBox(const Stamp& stamp, glm::ivec2 firstCell, glm::ivec2 size,
                                                                      int mapCells)
{
	// (ApplyStampToRows' clipping over every row of the window)
	if ((stamp.mode != 1 && stamp.mode != 2) || stamp.texels == nullptr || stamp.pitch < 2)
	{
		return std::nullopt;
	}
	const auto placement = land_colour_stamps::Place(glm::vec2(stamp.position.x, stamp.position.z));
	const int ix = placement.cell.x;
	const int iz = placement.cell.y;
	const int count = stamp.pitch - 1;
	const int iFirst = std::max({0, -ix, firstCell.x - ix});
	const int iEnd = std::min({count, mapCells - ix, firstCell.x + size.x - ix});
	const int jFirst = std::max({0, -iz, firstCell.y - iz});
	const int jEnd = std::min({count, mapCells - iz, firstCell.y + size.y - iz});
	if (iFirst >= iEnd || jFirst >= jEnd)
	{
		return std::nullopt;
	}
	return std::pair(glm::ivec2(ix + iFirst, iz + jFirst), glm::ivec2(ix + iEnd - 1, iz + jEnd - 1));
}

uint8_t land_light::BlockKind(const Cells& cells, size_t slot) noexcept
{
	if (slot >= cells.blocks.size() || cells.blocks[slot] == 0 || cells.blocksASide <= 0)
	{
		return 0;
	}
	const auto side = static_cast<size_t>(cells.blocksASide);
	return BlockDrawn(cells, {static_cast<int>(slot / side), static_cast<int>(slot % side)}) ? 1 : 2;
}

namespace
{
/// One block's 17 x 17 texels written over `texels` where they differ, the same bytes as WriteTexels writes there;
/// whether they differed
bool WriteBlockTexels(const land_light::Cells& cells, size_t slot, uint8_t kind, std::vector<uint8_t>& texels)
{
	using land_light::k_BlockCells;
	const auto side = static_cast<size_t>(cells.blocksASide);
	const auto copiesSide = side * k_BlockCells;
	const int bx = static_cast<int>(slot / side);
	const int bz = static_cast<int>(slot % side);
	bool differs = false;
	std::array<uint8_t, static_cast<size_t>(k_BlockCells) * 4> row {};
	for (int j = 0; j < k_BlockCells; ++j)
	{
		const int localZ = (bz * 16) + j - cells.firstCell.y;
		const bool rowIn = localZ >= 0 && localZ < cells.size.y;
		for (int i = 0; i < k_BlockCells; ++i)
		{
			auto* texel = row.data() + (static_cast<size_t>(i) * 4);
			texel[0] = 0;
			texel[1] = 0;
			texel[2] = 0;
			texel[3] = 0xFF;
			const int localX = (bx * 16) + i - cells.firstCell.x;
			if (!rowIn || localX < 0 || localX >= cells.size.x || kind == 0)
			{
				continue;
			}
			const auto index = (static_cast<size_t>(localZ) * static_cast<size_t>(cells.size.x)) + static_cast<size_t>(localX);
			if (index >= cells.cells.size() || index >= cells.covered.size() || cells.covered[index] == 0)
			{
				continue;
			}
			const uint32_t c = kind == 2 && index < cells.undrawn.size() ? cells.undrawn[index] : cells.cells[index];
			texel[0] = static_cast<uint8_t>(c >> 16U);
			texel[1] = static_cast<uint8_t>(c >> 8U);
			texel[2] = static_cast<uint8_t>(c);
			texel[3] = static_cast<uint8_t>(c >> 24U);
		}
		auto* at = texels.data() + ((((static_cast<size_t>(bz) * k_BlockCells) + static_cast<size_t>(j)) * copiesSide +
		                             (static_cast<size_t>(bx) * k_BlockCells)) *
		                            4);
		if (std::memcmp(at, row.data(), row.size()) != 0)
		{
			std::memcpy(at, row.data(), row.size());
			differs = true;
		}
	}
	return differs;
}
} // namespace

bool land_light::WriteTexelBlocks(const Cells& cells, std::span<const uint32_t> restored, std::span<const uint32_t> written,
                                  std::vector<uint8_t>& texels, std::vector<uint8_t>& kinds, TexelBlocksWritten& out,
                                  WorkerPool* pool)
{
	const auto side = static_cast<size_t>(std::max(cells.blocksASide, 0));
	const size_t count = side * side;
	const auto copiesSide = static_cast<size_t>(CopiesSide(cells.blocksASide));
	out.changed.clear();
	if (texels.size() != copiesSide * copiesSide * 4)
	{
		// (the first frame, or another land's size: every texel, and the kinds they hold)
		WriteTexels(cells, texels, {}, pool);
		kinds.resize(count);
		for (size_t slot = 0; slot < count; ++slot)
		{
			kinds[slot] = BlockKind(cells, slot);
		}
		out.whole = true;
		return true;
	}
	out.whole = false;
	if (kinds.size() != count)
	{
		// (no kind a block holds: every block's kind is new)
		kinds.assign(count, 0xFF);
	}
	// the blocks that may differ, each once: put back this frame, written since, or of another kind than its texels
	out.rewrite.assign(count, 0);
	out.work.clear();
	const auto add = [&out, count](uint32_t slot) {
		if (slot < count && out.rewrite[slot] == 0)
		{
			out.rewrite[slot] = 1;
			out.work.push_back(slot);
		}
	};
	std::ranges::for_each(restored, add);
	std::ranges::for_each(written, add);
	for (size_t slot = 0; slot < count; ++slot)
	{
		const auto kind = BlockKind(cells, slot);
		if (kind != kinds[slot])
		{
			kinds[slot] = kind;
			add(static_cast<uint32_t>(slot));
		}
	}
	// by rows of blocks (z), then along x
	std::ranges::sort(out.work,
	                  [side](uint32_t a, uint32_t b) { return std::pair(a % side, a / side) < std::pair(b % side, b / side); });
	// each block writes its own texels alone: on the pool's threads when there are enough of them, the same bytes
	out.differs.assign(out.work.size(), 0);
	const auto writeOne = [&](size_t i, size_t /*lane*/) {
		const auto slot = out.work[i];
		out.differs[i] = WriteBlockTexels(cells, slot, kinds[slot], texels) ? 1 : 0;
	};
	constexpr size_t k_LeastBlocksOnThePool = 64;
	if (pool != nullptr && pool->GetLaneCount() > 1 && out.work.size() >= k_LeastBlocksOnThePool)
	{
		pool->ForEach(out.work.size(), writeOne);
	}
	else
	{
		for (size_t i = 0; i < out.work.size(); ++i)
		{
			writeOne(i, 0);
		}
	}
	for (size_t i = 0; i < out.work.size(); ++i)
	{
		if (out.differs[i] != 0)
		{
			out.changed.push_back(out.work[i]);
		}
	}
	return !out.changed.empty();
}

std::vector<land_light::TexelRect> land_light::TexelRuns(std::span<const uint32_t> changed, int blocksASide)
{
	std::vector<TexelRect> runs;
	if (blocksASide <= 0)
	{
		return runs;
	}
	const auto side = static_cast<uint32_t>(blocksASide);
	for (size_t i = 0; i < changed.size();)
	{
		const uint32_t bx = changed[i] / side;
		const uint32_t bz = changed[i] % side;
		size_t end = i + 1;
		while (end < changed.size() && changed[end] % side == bz && changed[end] / side == bx + (end - i))
		{
			++end;
		}
		runs.push_back({
		    .x = static_cast<int>(bx) * k_BlockCells,
		    .y = static_cast<int>(bz) * k_BlockCells,
		    .width = static_cast<int>(end - i) * k_BlockCells,
		    .height = k_BlockCells,
		});
		i = end;
	}
	return runs;
}

void land_light::CopyTexelRect(std::span<const uint8_t> texels, int copiesSide, const TexelRect& rect, std::span<uint8_t> out)
{
	const auto rowBytes = static_cast<size_t>(rect.width) * 4;
	for (int y = 0; y < rect.height; ++y)
	{
		const auto from =
		    ((static_cast<size_t>(rect.y + y) * static_cast<size_t>(copiesSide)) + static_cast<size_t>(rect.x)) * 4;
		std::memcpy(out.data() + (static_cast<size_t>(y) * rowBytes), texels.data() + from, rowBytes);
	}
}

std::optional<glm::ivec2> land_light::FirstDifferingBlock(std::span<const uint8_t> a, std::span<const uint8_t> b,
                                                          int blocksASide)
{
	const auto copiesSide = static_cast<size_t>(CopiesSide(blocksASide));
	if (a.size() != b.size() || a.size() != copiesSide * copiesSide * 4)
	{
		return glm::ivec2(0);
	}
	const size_t blockRow = static_cast<size_t>(k_BlockCells) * 4;
	for (int bz = 0; bz < blocksASide; ++bz)
	{
		for (int bx = 0; bx < blocksASide; ++bx)
		{
			for (int j = 0; j < k_BlockCells; ++j)
			{
				const auto at = (((static_cast<size_t>(bz) * k_BlockCells) + static_cast<size_t>(j)) * copiesSide +
				                 (static_cast<size_t>(bx) * k_BlockCells)) *
				                4;
				if (std::memcmp(a.data() + at, b.data() + at, blockRow) != 0)
				{
					return glm::ivec2(bx, bz);
				}
			}
		}
	}
	return std::nullopt;
}

void land_light::ClearStamps() noexcept
{
	RenderFrame().ClearLandStamps();
}

uint32_t land_light::StampFrame() noexcept
{
	return RenderFrame().GetLandStampFrame();
}

const std::vector<land_light::Stamp>& land_light::GetStamps() noexcept
{
	return RenderFrame().GetLandStamps();
}

std::shared_ptr<const psys::StackedBitmap> land_light::LoadBitmapFile(const std::string& path, int pitch, int bpp,
                                                                      int framesInFile, int framesInUse)
{
	if (!Locator::filesystem::has_value() || pitch <= 0 || framesInFile <= 0)
	{
		return nullptr;
	}
	auto name = path;
	std::replace(name.begin(), name.end(), '\\', '/');
	if (name.starts_with("./"))
	{
		name = name.substr(2);
	}
	if (string_utils::LowerCase(name).starts_with("data/"))
	{
		name = name.substr(5);
	}
	const auto key = string_utils::LowerCase(name) + "/" + std::to_string(pitch) + "/" + std::to_string(bpp) + "/" +
	                 std::to_string(framesInFile) + "/" + std::to_string(framesInUse);
	// once into the light bitmap cache; one that cannot be read is cached as null, so it is tried once
	auto& bitmaps = Locator::resources::value().GetLightBitmaps();
	const auto id = entt::hashed_string(("lightbitmap/" + key).c_str()).value();
	if (!bitmaps.Contains(id))
	{
		bitmaps.Load(id, resources::LightBitmapLoader::FromDiskTag {}, name, pitch, bpp, framesInFile, framesInUse);
	}
	return bitmaps.Handle(id).handle();
}

std::shared_ptr<psys::StackedBitmap> land_light::ReadBitmapFile(const std::string& name, int pitch, int bpp, int framesInFile,
                                                                int framesInUse)
{
	std::shared_ptr<psys::StackedBitmap> bitmap;
	try
	{
		auto& fileSystem = Locator::filesystem::value();
		const auto& bytes =
		    resources::LoadBlob(Locator::resources::value().GetBlobs(), fileSystem.GetPath<filesystem::Path::Data>() / name);
		if (auto loaded = psys::LoadStackedBitmap(bytes, pitch, bpp, framesInFile, framesInUse))
		{
			bitmap = std::make_shared<psys::StackedBitmap>(std::move(*loaded));
		}
		else
		{
			SPDLOG_LOGGER_WARN(spdlog::get("game"), "Land light bitmap {}: {} bytes, {} x {} x {} x {} expected", name,
			                   bytes.size(), pitch, pitch, bpp, framesInFile);
		}
	}
	catch (const std::exception& e)
	{
		SPDLOG_LOGGER_WARN(spdlog::get("game"), "Land light bitmap {}: {}", name, e.what());
	}
	return bitmap;
}

} // namespace openblack
