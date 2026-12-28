/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModGroundWords.h"

#include <algorithm>
#include <array>
#include <filesystem>

#include "3D/LandIslandInterface.h"
#include "LandTextures.h"
#include "ModGround.h"
#include "ModGroundColour.h"

using namespace openblack;

std::optional<mod_ground_words::GroundWords> mod_ground_words::GroundWordsOf(const ModLoaderScripts* scripts,
                                                                             ModLoaderEachGroundWordsFn eachGroundWords,
                                                                             std::string_view texture)
{
	if (scripts == nullptr || eachGroundWords == nullptr)
	{
		return std::nullopt;
	}
	struct Found
	{
		std::string_view texture;
		std::optional<GroundWords> words;
	} found {.texture = texture};
	eachGroundWords(
	    scripts,
	    [](const char* modId, const char* named, const char* biome, const char* ground, int fertility, void* context) {
		    // the last mod's in the load order for the same texture: a later mod's words over the library's own
		    auto& into = *static_cast<Found*>(context);
		    if (into.texture != named)
		    {
			    return;
		    }
		    // each word what the mods' reads take it for (k_ModSdkBiomeWords, k_ModSdkGroundWords)
		    const auto indexOf = [](std::string_view word, std::span<const ModSdkWord> words,
		                            std::span<const char* const> names) {
			    const auto found = std::ranges::find_if(words, [word](const ModSdkWord& one) { return word == one.word; });
			    if (found == words.end())
			    {
				    return -1;
			    }
			    const auto named = std::ranges::find(names, std::string_view(found->means));
			    return named != names.end() ? static_cast<int>(named - names.begin()) : -1;
		    };
		    into.words = GroundWords {.biome = indexOf(biome, k_ModSdkBiomeWords, k_ModSdkBiomes),
		                              .ground = indexOf(ground, k_ModSdkGroundWords, k_ModSdkGrounds),
		                              .biomeWord = biome,
		                              .groundWord = ground,
		                              .mod = modId,
		                              .fertility = fertility};
	    },
	    &found);
	return found.words;
}

mod_ground_words::MaterialWords mod_ground_words::WordsOfTexture(const ModLoaderScripts* scripts,
                                                                 ModLoaderEachGroundWordsFn eachGroundWords,
                                                                 std::string_view name, std::string_view key)
{
	using WordsSource = ecs::systems::ModScriptsInterface::WordsSource;
	MaterialWords material;
	if (auto named = GroundWordsOf(scripts, eachGroundWords, name); named.has_value())
	{
		material = {.words = std::move(*named), .source = WordsSource::Name};
	}
	else if (auto keyed = key.empty() ? std::nullopt : GroundWordsOf(scripts, eachGroundWords, key); keyed.has_value())
	{
		const bool library = keyed->mod == ecs::systems::ModScriptsInterface::k_LibraryMod;
		material = {.words = std::move(*keyed), .source = library ? WordsSource::LibraryDefault : WordsSource::ModKey};
	}
	// each word's own index in the SDK's lists
	const auto indexIn = [](std::string_view word, std::span<const ModSdkWord> words) {
		const auto found = std::ranges::find_if(words, [word](const ModSdkWord& one) { return word == one.word; });
		return found != words.end() ? static_cast<int>(found - words.begin()) : -1;
	};
	material.biomeWordIndex = indexIn(material.words.biomeWord, k_ModSdkBiomeWords);
	material.groundWordIndex = indexIn(material.words.groundWord, k_ModSdkGroundWords);
	return material;
}

mod_ground_words::NamesAndKeys mod_ground_words::NamesAndKeysOf(std::string_view landName,
                                                                std::span<const lnd::LNDMaterial> materials)
{
	const std::array lands {
	    land_textures::LandMaterials {.land = std::filesystem::path(landName).stem().string(), .materials = materials}};
	const auto catalogs = land_textures::Catalogs(lands, [](const lnd::LNDMaterial& material) {
		return !mod_ground::FigureBoxesOf(mod_ground::MaterialInfoOf(material).small).empty();
	});
	NamesAndKeys found {.names = std::vector<std::string>(materials.size()),
	                    .keys = std::vector<std::string>(materials.size()),
	                    .fertility = {}};
	// each material's colour, from the texels its key is made of
	constexpr uint32_t k_MaterialSide = 256;
	for (const auto& material : materials)
	{
		found.fertility.push_back(mod_ground_colour::FertilityOf(
		    mod_ground_colour::SharesOf(land_textures::RgbaOf(material), k_MaterialSide, k_MaterialSide)));
	}
	for (const auto& row : catalogs.front().rows)
	{
		if (row.index < found.names.size())
		{
			found.names[row.index] = std::filesystem::path(row.name).stem().string();
			found.keys[row.index] = row.key;
		}
	}
	return found;
}

