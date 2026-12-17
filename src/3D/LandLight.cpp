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
constexpr int k_MapCells = 0x200;   ///< cells 0..0x1FF along each axis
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
	if (cell.x < 0 || cell.y < 0 || cell.x >= k_MapCells || cell.y >= k_MapCells)
	{
		return false;
	}
	return cells.blocks.at(static_cast<size_t>(cell.x >> 4) * 32 + static_cast<size_t>(cell.y >> 4)) != 0;
}

glm::ivec2 land_light::BlockOf(glm::ivec2 cell) noexcept
{
	return {cell.x >> 4, cell.y >> 4};
}

bool land_light::BlockDrawn(const Cells& cells, glm::ivec2 block) noexcept
{
	if (block.x < 0 || block.y < 0 || block.x >= 32 || block.y >= 32)
	{
		return false;
	}
	if (cells.drawn.empty())
	{
		return true;
	}
	const auto slot = static_cast<size_t>(block.x) * 32 + static_cast<size_t>(block.y);
	return slot < cells.drawn.size() && cells.drawn[slot] != 0;
}

bool land_light::CellIn(const Cells& cells, glm::ivec2 block, glm::ivec2 cell, uint32_t& dword) noexcept
{
	if (block.x < 0 || block.y < 0 || block.x >= 32 || block.y >= 32 ||
	    cells.blocks.at(static_cast<size_t>(block.x) * 32 + static_cast<size_t>(block.y)) == 0)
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
	if (cell.x < 0 || cell.y < 0 || cell.x >= k_MapCells || cell.y >= k_MapCells)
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

std::vector<uint8_t> land_light::Luminosity()
{
	const auto& cells = RenderFrame().GetLandCells();
	std::vector<uint8_t> out(cells.cells.size());
	for (size_t i = 0; i < out.size(); ++i)
	{
		out[i] = static_cast<uint8_t>(cells.cells[i] >> 24u);
	}
	return out;
}

std::vector<uint8_t> land_light::UndrawnLuminosity()
{
	const auto& cells = RenderFrame().GetLandCells();
	std::vector<uint8_t> out(cells.undrawn.size());
	for (size_t i = 0; i < out.size(); ++i)
	{
		out[i] = static_cast<uint8_t>(cells.undrawn[i] >> 24u);
	}
	return out;
}

void land_light::SetLuminosity(const std::vector<uint8_t>& luminosity, const std::vector<uint8_t>& undrawn)
{
	RenderFrame().SetLandLuminosity(luminosity, undrawn);
}

std::vector<uint8_t> land_light::TexelsOf(const Cells& cells)
{
	constexpr auto k_Side = static_cast<size_t>(k_BlockCopiesSide);
	// a missing block's copies and the cells off the map: colour 0, luminosity 255
	std::vector<uint8_t> out(k_Side * k_Side * 4, 0);
	for (size_t i = 0; i < k_Side * k_Side; ++i)
	{
		out[i * 4 + 3] = 0xFF;
	}
	for (int bx = 0; bx < 32; ++bx)
	{
		for (int bz = 0; bz < 32; ++bz)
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
	constexpr auto k_Side = static_cast<size_t>(k_BlockCopiesSide);
	out.resize(k_Side * k_Side * 4);
	// (each row compared with the previous texels while it is still near, until one differs)
	bool differs = previous.size() != out.size();
	constexpr size_t k_RowBytes = k_Side * 4;
	// each block's kind once: 0 missing, 1 drawn, 2 not drawn (CellIn: an undrawn block's copies are `undrawn` where it
	// holds the cell)
	std::array<uint8_t, 32 * 32> kinds {};
	for (int bx = 0; bx < 32; ++bx)
	{
		for (int bz = 0; bz < 32; ++bz)
		{
			const auto slot = (static_cast<size_t>(bx) * 32) + static_cast<size_t>(bz);
			kinds.at(slot) = cells.blocks.at(slot) == 0 ? 0 : BlockDrawn(cells, {bx, bz}) ? 1 : 2;
		}
	}
	// each texel column's cell in the window along x, or -1 off it: texel x = block x * 17 + i holds cell x block x * 16 + i
	std::array<int, k_Side> localXs {};
	for (size_t tx = 0; tx < k_Side; ++tx)
	{
		const auto bx = static_cast<int>(tx) / k_BlockCells;
		const int localX = (bx * 16) + (static_cast<int>(tx) % k_BlockCells) - cells.firstCell.x;
		localXs.at(tx) = localX < 0 || localX >= cells.size.x ? -1 : localX;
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
				const auto kind = kinds[(tx / k_BlockCells * 32) + static_cast<size_t>(bz)];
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
	constexpr size_t k_MostParts = (k_Side + k_RowsAPart - 1) / k_RowsAPart;
	const bool inRuns = pool != nullptr && pool->GetLaneCount() > 1 && k_Side >= 2 * k_RowsAPart;
	const size_t parts = inRuns ? k_MostParts : 1;
	std::array<uint8_t, k_MostParts> partDiffers {};
	const auto runPart = [&](size_t part, size_t /*lane*/) {
		const size_t firstRow = inRuns ? part * k_RowsAPart : 0;
		const size_t endRow = inRuns ? std::min(firstRow + k_RowsAPart, k_Side) : k_Side;
		partDiffers.at(part) = writeRows(firstRow, endRow) ? 1 : 0;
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

bool land_light::WriteTexels(std::vector<uint8_t>& out, std::span<const uint8_t> previous, WorkerPool* pool)
{
	return WriteTexels(RenderFrame().GetLandCells(), out, previous, pool);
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

std::array<uint8_t, 32 * 32> land_light::BlocksOf(const LandIslandInterface& island)
{
	std::array<uint8_t, 32 * 32> blocks {};
	for (const auto& block : island.GetBlocks())
	{
		if (!block.GetLndBlock())
		{
			continue;
		}
		const glm::ivec2 position = block.GetBlockPosition();
		if (position.x >= 0 && position.y >= 0 && position.x < 32 && position.y < 32)
		{
			blocks.at(static_cast<size_t>(position.x) * 32 + static_cast<size_t>(position.y)) = 1;
		}
	}
	return blocks;
}

bool land_light::FullLightAt(std::span<const uint8_t> blocks, glm::vec2 xz) noexcept
{
	const glm::ivec2 cell(static_cast<int>(xz.x * k_CellScale), static_cast<int>(xz.y * k_CellScale));
	if (cell.x < 0 || cell.y < 0 || cell.x >= k_MapCells || cell.y >= k_MapCells)
	{
		return true;
	}
	const auto slot = static_cast<size_t>(cell.x >> 4) * 32 + static_cast<size_t>(cell.y >> 4);
	return slot >= blocks.size() || blocks[slot] == 0;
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
                                                                ObjectLight drawLight) noexcept
{
	if (!landscapeColour)
	{
		return std::nullopt;
	}
	const auto light = AtItsPlace(drawLight, fullLight);
	if (light.mode == drawLight.mode)
	{
		return std::nullopt;
	}
	return light;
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
                            std::vector<uint32_t>& cells)
{
	// The bpp per mode (modes 1..8: 3, 1, 1, 1, 1, 1, 1, 4); only 1 and 2 stamp
	if ((stamp.mode != 1 && stamp.mode != 2) || stamp.texels == nullptr || stamp.pitch < 2)
	{
		return;
	}
	const auto placement = land_colour_stamps::Place(glm::vec2(stamp.position.x, stamp.position.z));
	const int ix = placement.cell.x;
	const int iz = placement.cell.y;
	// The stamp covers pitch - 1 cells each way, clipped to the 0x200 cells and to the copies' window
	const int count = stamp.pitch - 1;
	const int iFirst = std::max({0, -ix, firstCell.x - ix});
	const int iEnd = std::min({count, k_MapCells - ix, firstCell.x + size.x - ix});
	const int jFirst = std::max({0, -iz, firstCell.y - iz});
	const int jEnd = std::min({count, k_MapCells - iz, firstCell.y + size.y - iz});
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
	const int iFirst = std::max({0, -ix, cells.firstCell.x - ix});
	const int iEnd = std::min({count, k_MapCells - ix, cells.firstCell.x + cells.size.x - ix});
	const int jFirst = std::max({0, -iz, cells.firstCell.y - iz});
	const int jEnd = std::min({count, k_MapCells - iz, cells.firstCell.y + cells.size.y - iz});
	if (iFirst >= iEnd || jFirst >= jEnd)
	{
		return false;
	}
	// the blocks [b * 16, b * 16 + 16] (each block's 17 cells, as StampedCellsInto marks them) that meet them
	const auto blocksOf = [](int first, int end) {
		const int low = first <= k_BlockCells - 1 ? 0 : (first - (k_BlockCells - 1) + 15) / 16;
		const int high = std::min((end - 1) / 16, 31);
		return std::pair(low, high);
	};
	const auto [xLow, xHigh] = blocksOf(ix + iFirst, ix + iEnd);
	const auto [zLow, zHigh] = blocksOf(iz + jFirst, iz + jEnd);
	for (int x = xLow; x <= xHigh; ++x)
	{
		for (int z = zLow; z <= zHigh; ++z)
		{
			const auto slot = static_cast<size_t>(x) * 32 + static_cast<size_t>(z);
			if (slot < drawnBlocks.size() && drawnBlocks[slot] != 0 && slot < cells.blocks.size() && cells.blocks[slot] != 0)
			{
				return true;
			}
		}
	}
	return false;
}

void land_light::ApplyStamps(std::span<const uint8_t> drawnBlocks)
{
	RenderFrame().ApplyLandStamps(drawnBlocks);
}

namespace
{
/// Each cell index of the block in `slot`'s 17 x 17 cells within the cells' window
template <typename Visit>
void ForBlockCells(const land_light::Cells& cells, size_t slot, size_t count, Visit visit)
{
	const glm::ivec2 first = glm::ivec2(static_cast<int>(slot / 32), static_cast<int>(slot % 32)) * 16 - cells.firstCell;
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
                                    std::vector<uint16_t>& marked, bool& whole)
{
	if (drawnBlocks.empty())
	{
		stamped = cells.covered;
		marked.clear();
		whole = true;
		return cells.blocks.size();
	}
	size_t written = marked.size();
	if (whole || stamped.size() != cells.covered.size())
	{
		stamped.assign(cells.covered.size(), 0);
		whole = false;
	}
	else
	{
		// the last frame's marks, the only cells not 0
		for (const auto slot : marked)
		{
			ForBlockCells(cells, slot, stamped.size(), [&](size_t index) { stamped[index] = 0; });
		}
	}
	marked.clear();
	for (size_t slot = 0; slot < drawnBlocks.size() && slot < cells.blocks.size(); ++slot)
	{
		if (!Stamped(cells, drawnBlocks, slot))
		{
			continue;
		}
		ForBlockCells(cells, slot, stamped.size(), [&](size_t index) { stamped[index] = cells.covered.at(index); });
		marked.push_back(static_cast<uint16_t>(slot));
	}
	return written + marked.size();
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
