/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// plant_coverage's measure on the plants' test land (apps/lndtool/testland): its strips' cells read by the plants' own
// rules, and its text the same every time

#include <string>
#include <vector>

#include <LNDFile.h>
#include <gtest/gtest.h>

#include "ModPlants.h"

#include "../apps/lndtool/testland/PlantTestLand.h"
#include "../apps/plant_coverage/Coverage.h"

using namespace openblack;

namespace
{
/// One kind growing on the grass alone, as a meadow's grass mod has it
std::vector<mod_plants::Kind> GrassOnly()
{
	std::string error;
	auto kind = mod_plants::MakeKind("test", "grass", "assets/grass", "", "grass", "", 10, 500, 900, error);
	EXPECT_TRUE(kind.has_value()) << error;
	return {*kind};
}

plant_coverage::Report MeasureTestLand(const std::vector<mod_plants::Kind>& kinds)
{
	lnd::LNDFile land;
	lnd::plant_testland::Fill(land);
	return plant_coverage::Measure("testland", land, kinds);
}
} // namespace

TEST(PlantCoverage, TheTestLandsGrassGrowsOnItsMeadowsAlone)
{
	const auto report = MeasureTestLand(GrassOnly());
	constexpr uint64_t k_Cells = lnd::plant_testland::k_CellsAcross * lnd::plant_testland::k_CellsAlong;
	// the lake's and the sea's cells are not above the sea
	EXPECT_GT(report.aboveSea, 0u);
	EXPECT_LT(report.aboveSea, k_Cells);
	// the typed meadow and the figure's grass grow it: about two strips of nine
	EXPECT_GT(report.plantable, 0u);
	EXPECT_LT(report.plantable, report.aboveSea);
	// every other strip is bare for its ground
	EXPECT_TRUE(report.bare.contains("ground sand"));
	EXPECT_TRUE(report.bare.contains("ground snow"));
	EXPECT_TRUE(report.bare.contains("ground jungle_floor"));
	// the untyped meadow and the generic ground are the untyped materials; the figure the one figure
	std::vector<size_t> untyped;
	for (const auto& [material, cells] : report.untyped)
	{
		untyped.push_back(material);
		EXPECT_GT(cells, 0u);
	}
	EXPECT_EQ(untyped, (std::vector<size_t> {static_cast<size_t>(lnd::plant_testland::Material::UntypedMeadow),
	                                         static_cast<size_t>(lnd::plant_testland::Material::Generic)}));
	EXPECT_EQ(report.figures, (std::vector<size_t> {static_cast<size_t>(lnd::plant_testland::Material::Figure)}));
}

TEST(PlantCoverage, NoKindLeavesEveryCellBareForItsGround)
{
	const auto report = MeasureTestLand({});
	EXPECT_EQ(report.plantable, 0u);
	uint64_t bare = 0;
	for (const auto& [cause, cells] : report.bare)
	{
		EXPECT_TRUE(cause.starts_with("ground ")) << cause;
		bare += cells;
	}
	EXPECT_EQ(bare, report.aboveSea);
}

TEST(PlantCoverage, TheTextIsTheSameEveryTimeAndSaysFootprintsAreNotCounted)
{
	const std::vector<plant_coverage::Report> reports = {MeasureTestLand(GrassOnly())};
	const auto text = plant_coverage::TextOf(reports, false);
	EXPECT_EQ(plant_coverage::TextOf(std::vector<plant_coverage::Report> {MeasureTestLand(GrassOnly())}, false), text);
	EXPECT_TRUE(text.starts_with("testland: "));
	EXPECT_TRUE(text.ends_with("footprints not counted\n"));
	const auto tsv = plant_coverage::TextOf(reports, true);
	EXPECT_TRUE(tsv.starts_with("land\tabove_sea\tplantable\tshare\tbare\tuntyped\tfigures\ntestland\t"));
}
