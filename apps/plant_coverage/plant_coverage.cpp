/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// plant_coverage <lnd>... --mods <folder> [--tsv]: how much of each land the mods' plants cover (Coverage.h). The kinds
// are the switched-on mods' of the mods folder, read through the mod loader library as the game reads them; the lands
// are only read

#include <cstdio>
#include <cstdlib>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <LNDFile.h>

#include "Coverage.h"
#include "ModPlants.h"
#include "ModSdk/ModLoader.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack;

namespace
{
void Log(void* /*context*/, const char* modId, const char* line)
{
	std::fprintf(stderr, "%s: %s\n", modId != nullptr ? modId : "", line != nullptr ? line : "");
}

/// The switched-on mods' plant kinds, as the game makes them (ModScripts::LoadPlants), at their own settings
std::vector<mod_plants::Kind> KindsOf(const std::string& modsFolder)
{
	std::vector<mod_plants::Kind> kinds;
	const ModSdkHost host {.context = nullptr, .log = &Log};
	auto* scripts = ModLoader_StartScripts(modsFolder.c_str(), &host);
	if (scripts == nullptr)
	{
		return kinds;
	}
	ModLoader_EachPlant(
	    scripts,
	    [](const char* modId, const char* name, const char* texture, const char* mesh, const char* grounds, const char* near,
	       int64_t density, int64_t sizeLeast, int64_t sizeMost, int flat, int tinted, int shape, int64_t maxSlope,
	       int groundColour, int64_t saturation, const char* group, int64_t nearFreshWater, const char* biomes,
	       int biomeReplace, int desertLand, void* context) {
		    std::string error;
		    if (auto kind = mod_plants::MakeKind(modId, name, texture, mesh, grounds, near, density, sizeLeast, sizeMost, error,
		                                         flat != 0, tinted != 0, shape, maxSlope, groundColour, saturation,
		                                         group != nullptr ? group : "", nearFreshWater, biomes != nullptr ? biomes : "",
		                                         biomeReplace != 0, desertLand != 0);
		        kind.has_value())
		    {
			    static_cast<std::vector<mod_plants::Kind>*>(context)->push_back(std::move(*kind));
		    }
		    else
		    {
			    std::fprintf(stderr, "%s: the plant is left out\n", error.c_str());
		    }
	    },
	    &kinds);
	ModLoader_StopScripts(scripts);
	return kinds;
}
} // namespace

int main(int argc, char* argv[])
{
	std::vector<std::filesystem::path> lands;
	std::string modsFolder;
	bool tsv = false;
	for (int i = 1; i < argc; ++i)
	{
		const std::string_view arg = argv[i];
		if (arg == "--mods" && i + 1 < argc)
		{
			modsFolder = argv[++i];
		}
		else if (arg == "--tsv")
		{
			tsv = true;
		}
		else
		{
			lands.emplace_back(arg);
		}
	}
	if (lands.empty() || modsFolder.empty())
	{
		std::fprintf(stderr, "usage: plant_coverage <lnd>... --mods <folder> [--tsv]\n");
		return EXIT_FAILURE;
	}
	const auto kinds = KindsOf(modsFolder);
	std::fprintf(stderr, "%zu plant kinds\n", kinds.size());
	std::vector<plant_coverage::Report> reports;
	int status = EXIT_SUCCESS;
	for (const auto& path : lands)
	{
		lnd::LNDFile land;
		if (const auto result = land.Open(path); result != lnd::LNDResult::Success)
		{
			std::fprintf(stderr, "%s: %s\n", path.string().c_str(), std::string(lnd::ResultToStr(result)).c_str());
			status = EXIT_FAILURE;
			continue;
		}
		reports.push_back(plant_coverage::Measure(path.stem().string(), land, kinds));
	}
	std::fputs(plant_coverage::TextOf(reports, tsv).c_str(), stdout);
	return status;
}
