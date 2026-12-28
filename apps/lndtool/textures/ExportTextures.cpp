/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ExportTextures.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <vector>

#include <LNDFile.h>
#include <stb_image_write.h>

#include "3D/LandIslandInterface.h"
#include "LandTextures.h"
#include "ModGround.h"

using namespace openblack;

namespace
{
// a figure by the engine's own rule (mod_ground::FigureBoxesOf)
bool IsFigure(const lnd::LNDMaterial& material)
{
	return !mod_ground::FigureBoxesOf(mod_ground::MaterialInfoOf(material).small).empty();
}
} // namespace

bool lnd::export_textures::Export(std::span<const std::filesystem::path> lands, const std::filesystem::path& out,
                                  std::string& error, std::string& summary)
{
	std::vector<std::filesystem::path> ordered(lands.begin(), lands.end());
	std::ranges::sort(ordered, [](const auto& a, const auto& b) { return a.filename().string() < b.filename().string(); });
	std::vector<LNDFile> files(ordered.size());
	std::vector<land_textures::LandMaterials> materials;
	for (size_t i = 0; i < ordered.size(); ++i)
	{
		if (const auto result = files[i].Open(ordered[i]); result != LNDResult::Success)
		{
			error = ordered[i].string() + ": " + std::string(ResultToStr(result));
			return false;
		}
		materials.push_back({.land = ordered[i].stem().string(), .materials = files[i].GetMaterials()});
	}
	const auto catalogs = land_textures::Catalogs(materials, &IsFigure);
	size_t written = 0;
	for (size_t land = 0; land < catalogs.size(); ++land)
	{
		const auto& catalog = catalogs[land];
		const auto folder = out / catalog.folder;
		std::error_code made;
		std::filesystem::create_directories(folder, made);
		std::set<std::string> done;
		for (const auto& row : catalog.rows)
		{
			// a texture two of the land's materials share is written once
			if (!done.insert(row.name).second)
			{
				continue;
			}
			const auto path = (folder / row.name).string();
			const auto rgba = land_textures::RgbaOf(materials[land].materials[row.index]);
			if (stbi_write_png(path.c_str(), LNDMaterial::k_Width, LNDMaterial::k_Height, 4, rgba.data(),
			                   LNDMaterial::k_Width * 4) == 0)
			{
				error = "cannot write " + path;
				return false;
			}
			++written;
		}
		std::ofstream file(folder / "catalog.tsv", std::ios::binary | std::ios::trunc);
		file << land_textures::CatalogText(catalog);
		if (!file)
		{
			error = "cannot write " + (folder / "catalog.tsv").string();
			return false;
		}
	}
	summary = std::to_string(written) + " textures in " + std::to_string(catalogs.size()) + " land folders";
	return true;
}
