/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Coverage.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <format>

#include <glm/vec2.hpp>

#include "3D/LandHeights.h"
#include "3D/MapCoords.h"
#include "ModGround.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack;

namespace
{
/// The editor-made lands' material type, of no ground
constexpr uint16_t k_UntypedType = 7967;
constexpr int k_CellsPerBlock = 16;

/// The land's blocks by their place, as the land finds them
class Blocks
{
public:
	explicit Blocks(const lnd::LNDFile& land)
	    : _land(land)
	{
		for (size_t i = 0; i < land.GetBlocks().size(); ++i)
		{
			const auto& block = land.GetBlocks()[i];
			_at.try_emplace({block.blockX, block.blockZ}, i);
		}
	}

	/// A cell, with its block's next row and column beside it (the block keeps 17 x 17); none off the blocks
	[[nodiscard]] const lnd::LNDCell* CellAt(int x, int z) const
	{
		if (x < 0 || z < 0)
		{
			return nullptr;
		}
		const auto found = _at.find({static_cast<uint32_t>(x / k_CellsPerBlock), static_cast<uint32_t>(z / k_CellsPerBlock)});
		if (found == _at.end())
		{
			return nullptr;
		}
		const auto& cells = _land.GetBlocks()[found->second].cells;
		return &cells.at(static_cast<size_t>(((x % k_CellsPerBlock) * (k_CellsPerBlock + 1)) + (z % k_CellsPerBlock)));
	}

	[[nodiscard]] uint16_t Altitude(const lnd::LNDCell& cell) const { return cell.Altitude(_land.GetAltitudeBits()); }

	/// The land's height at a point, as the land's own lookup has it (LandIsland::HeightAtFixed): its cell's four
	/// corners and split, sea level flattened
	[[nodiscard]] float HeightAt(glm::vec2 point) const
	{
		const auto fixedX = map_coords::ToFixed(point.x);
		const auto fixedZ = map_coords::ToFixed(point.y);
		const auto* base = CellAt(map_coords::SignedCellOf(fixedX), map_coords::SignedCellOf(fixedZ));
		if (base == nullptr)
		{
			return 0.0f;
		}
		const land_heights::CellCorners corners {.u00 = Altitude(base[0]),
		                                         .u01 = Altitude(base[1]),
		                                         .u10 = Altitude(base[k_CellsPerBlock + 1]),
		                                         .u11 = Altitude(base[k_CellsPerBlock + 2]),
		                                         .split = base[0].properties.split != 0};
		return land_heights::AltitudeInCell(static_cast<uint32_t>(fixedX) & 0xFFFFu, static_cast<uint32_t>(fixedZ) & 0xFFFFu,
		                                    corners, true);
	}

private:
	const lnd::LNDFile& _land;
	std::map<std::pair<uint32_t, uint32_t>, size_t> _at;
};

std::string GroundName(uint32_t material)
{
	return material < k_ModSdkGrounds.size() ? k_ModSdkGrounds.at(material) : "material " + std::to_string(material);
}
} // namespace

plant_coverage::Report plant_coverage::Measure(const std::string& name, const lnd::LNDFile& land,
                                               std::span<const mod_plants::Kind> kinds)
{
	Report report {.land = name};
	const Blocks blocks(land);
	std::vector<LandMaterialInfo> materials;
	for (const auto& material : land.GetMaterials())
	{
		materials.push_back(mod_ground::MaterialInfoOf(material));
	}
	std::vector<std::vector<bool>> figures;
	for (size_t i = 0; i < materials.size(); ++i)
	{
		figures.push_back(mod_ground::FigureBoxesOf(materials[i].small));
		if (std::ranges::any_of(figures.back(), [](bool box) { return box; }))
		{
			report.figures.push_back(i);
		}
	}
	const auto& countries = land.GetCountries();
	mod_plants::LandReads reads {.material = [&blocks, &countries, &materials](glm::u16vec2 at) -> uint32_t {
		                             // the cell's ground as the game reads it: its second drawn material's type (no deep
		                             // snow on a land read from its file), 1 for none
		                             const auto* cell = blocks.CellAt(at.x, at.y);
		                             if (cell == nullptr || cell->properties.country >= countries.size())
		                             {
			                             return 1;
		                             }
		                             const auto altitude = std::min<uint16_t>(blocks.Altitude(*cell), 255);
		                             const auto index = countries[cell->properties.country].materials.at(altitude).indices[1];
		                             return index < materials.size() ? materials[index].type : 1;
	                             },
	                             .cell = [&blocks](glm::u16vec2 at) { return blocks.CellAt(at.x, at.y); },
	                             .altitude = [&blocks](const lnd::LNDCell& cell) { return blocks.Altitude(cell); },
	                             // the land's noise, as the island keeps it: x times 256 plus z, the cell's place
	                             // taken by its low byte
	                             .noise = [&land](glm::u16vec2 at) -> uint8_t {
		                             return land.GetExtra().noise.texels.at(static_cast<size_t>(at.x & 0xFFU) * 256 +
		                                                                    (at.y & 0xFFU));
	                             },
	                             .heightAt = [&blocks](glm::vec2 point) { return blocks.HeightAt(point); },
	                             .countries = countries,
	                             .materials = materials};
	// where the sea is near and whether the land is a desert land, as the plants' pass reads them once a land
	const auto seaNear = mod_plants::SeaNearMapOf(reads);
	reads.seaNear = [&seaNear, side = static_cast<size_t>(reads.side)](glm::u16vec2 at) {
		const auto index = (static_cast<size_t>(at.x) * side) + at.y;
		return index < seaNear.size() && seaNear[index];
	};
	reads.desertLand = mod_plants::DesertLandOf(reads);
	// the fresh water's reach the kinds need, as the plants' pass takes it
	float farthest = 0.0f;
	bool anyBiomes = false;
	for (const auto& kind : kinds)
	{
		farthest = std::max(farthest, kind.nearFreshWater);
		anyBiomes = anyBiomes || kind.biomes.any();
	}
	if (anyBiomes)
	{
		farthest = std::max(farthest, mod_biomes::k_ShoreDistance);
	}
	const int reach = static_cast<int>(std::ceil(farthest / 10.0f));
	std::vector<mod_plants::Plant> plants;
	for (const auto& block : land.GetBlocks())
	{
		for (int cx = 0; cx < k_CellsPerBlock; ++cx)
		{
			for (int cz = 0; cz < k_CellsPerBlock; ++cz)
			{
				const auto cell = glm::u16vec2(static_cast<uint16_t>((block.blockX * k_CellsPerBlock) + cx),
				                               static_cast<uint16_t>((block.blockZ * k_CellsPerBlock) + cz));
				const auto middle = (glm::vec2(cell) + 0.5f) * 10.0f;
				if (!mod_plants::AboveTheSea(blocks.HeightAt(middle)))
				{
					continue;
				}
				++report.aboveSea;
				const auto* landCell = blocks.CellAt(cell.x, cell.y);
				const auto drawn = mod_ground::DrawnOf(
				    *landCell, mod_ground::DrawnEntry(blocks.Altitude(*landCell), reads.noise(glm::u16vec2(cell))), countries,
				    materials);
				if (drawn.secondIndex.has_value() && materials[*drawn.secondIndex].type == k_UntypedType)
				{
					++report.untyped[*drawn.secondIndex];
				}
				const auto around = mod_plants::AroundOf(cell, reads, reach);
				plants.clear();
				mod_plants::PlantsOf(cell, kinds, around, 1.0f, plants);
				if (plants.empty())
				{
					++report.bare["ground " + GroundName(reads.material(cell))];
					continue;
				}
				std::map<mod_plants::PlantDrop, uint64_t> drops;
				bool kept = false;
				for (const auto& plant : plants)
				{
					const auto foot = mod_plants::KeptPlantFoot(kinds[plant.kind], plant, cell, around, reads, figures);
					if (foot.why == mod_plants::PlantDrop::Kept)
					{
						kept = true;
						break;
					}
					++drops[foot.why];
				}
				if (kept)
				{
					++report.plantable;
					continue;
				}
				// the rule that dropped most of its plants, the first checked on a tie
				const auto most =
				    std::ranges::max_element(drops, [](const auto& a, const auto& b) { return a.second < b.second; });
				constexpr std::array<const char*, 5> k_Rules = {"kept", "figure", "sea", "slope", "biome"};
				++report.bare[k_Rules.at(static_cast<size_t>(most->first))];
			}
		}
	}
	return report;
}

std::string plant_coverage::TextOf(std::span<const Report> reports, bool tsv)
{
	std::vector<const Report*> sorted;
	for (const auto& report : reports)
	{
		sorted.push_back(&report);
	}
	std::ranges::sort(sorted, {}, [](const Report* report) { return report->land; });
	std::string text;
	if (tsv)
	{
		text += "land\tabove_sea\tplantable\tshare\tbare\tuntyped\tfigures\n";
	}
	for (const auto* report : sorted)
	{
		const auto share = report->aboveSea == 0 ? 0 : (report->plantable * 1000) / report->aboveSea;
		// the bare causes, most cells first, then by name
		std::vector<std::pair<std::string, uint64_t>> bare(report->bare.begin(), report->bare.end());
		std::ranges::sort(
		    bare, [](const auto& a, const auto& b) { return a.second != b.second ? a.second > b.second : a.first < b.first; });
		std::string causes;
		for (const auto& [cause, cells] : bare)
		{
			causes += std::format("{}{} {}", causes.empty() ? "" : ", ", cause, cells);
		}
		std::string untyped;
		for (const auto& [material, cells] : report->untyped)
		{
			untyped += std::format("{}{} ({} cells)", untyped.empty() ? "" : ", ", material, cells);
		}
		std::string figures;
		for (const auto material : report->figures)
		{
			figures += std::format("{}{}", figures.empty() ? "" : ", ", material);
		}
		if (tsv)
		{
			text += std::format("{}\t{}\t{}\t{}\t{}\t{}\t{}\n", report->land, report->aboveSea, report->plantable, share,
			                    causes, untyped, figures);
			continue;
		}
		text += std::format("{}: {} of {} cells above the sea plantable ({}.{}%)\n", report->land, report->plantable,
		                    report->aboveSea, share / 10, share % 10);
		text += "  bare: " + (causes.empty() ? std::string("none") : causes) + "\n";
		text += "  untyped materials: " + (untyped.empty() ? std::string("none") : untyped) + "\n";
		text += "  figure materials: " + (figures.empty() ? std::string("none") : figures) + "\n";
	}
	text += "footprints not counted\n";
	return text;
}
