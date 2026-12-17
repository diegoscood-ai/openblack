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

#include <map>
#include <span>
#include <string>
#include <vector>

#include <LNDFile.h>

#include "3D/LandIslandInterface.h"
#include "ModPlants.h"
#include "ModPlantsLand.h"

/// How much of a land the mods' plants cover (docs/wiki/sdk/plants.md#coverage): every cell above the sea, its plants
/// grown and kept by the plants' own rules (mod_plants::AroundOf, PlantsOf, KeptPlantFoot, the renderer's), at the full
/// density and the kinds' own settings. No game, no drawing: the land read from its file
namespace openblack::plant_coverage
{

/// A land's coverage
struct Report
{
	std::string land;
	/// the cells whose middle is above the sea, and those of them where at least one plant is kept
	uint64_t aboveSea {0};
	uint64_t plantable {0};
	/// the bare cells above the sea by cause: "ground <name>" (no kind grows on its ground and sound), or the rule that
	/// dropped most of its plants ("figure", "slope", "biome", "sea")
	std::map<std::string, uint64_t> bare;
	/// each material of no ground type (the editor-made lands' 7967), by its index, with the cells drawn with it
	std::map<size_t, uint64_t> untyped;
	/// the materials the figure rule flags (mod_ground::FigureBoxesOf), by their indices
	std::vector<size_t> figures;
};

/// The coverage of a land with the kinds given
[[nodiscard]] Report Measure(const std::string& name, const lnd::LNDFile& land, std::span<const mod_plants::Kind> kinds);

/// The reports as text, one land after another, every list sorted, so the same lands give the same text: a table of
/// lines, or with `tsv` one row a land (land, above sea, plantable, its share in thousandths, the bare causes, the
/// untyped materials, the figure materials). Both end with "footprints not counted"
[[nodiscard]] std::string TextOf(std::span<const Report> reports, bool tsv);

} // namespace openblack::plant_coverage
