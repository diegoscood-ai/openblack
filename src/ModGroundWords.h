/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <LNDFile.h>

#include "ECS/Systems/ModScriptsInterface.h"
#include "ModNatureLand.h"
#include "ModSdk/ModSdkScripts.h"

namespace openblack::mod_ground_words
{

using GroundWords = ecs::systems::ModScriptsInterface::GroundWords;
using MaterialWords = ecs::systems::ModScriptsInterface::MaterialWords;

/// The words the mods give a land texture by its catalog name or key (sdk.define.ground_words), as `eachGroundWords`
/// gives them: the last mod's in the load order for the same texture (a later mod's over the library's own), each word
/// what the mods' reads take it for (k_ModSdkBiomeWords, k_ModSdkGroundWords); none where no mod names it
[[nodiscard]] std::optional<GroundWords> GroundWordsOf(const ModLoaderScripts* scripts,
                                                       ModLoaderEachGroundWordsFn eachGroundWords, std::string_view texture);
/// A land material's words: by its texture's name on this land, else by its key (the same texture's words on every
/// land), and where they came from, with each word's own index in the SDK's lists
[[nodiscard]] MaterialWords WordsOfTexture(const ModLoaderScripts* scripts, ModLoaderEachGroundWordsFn eachGroundWords,
                                           std::string_view name, std::string_view key);
/// Each of a land's materials' catalog name (its texture file's stem) and key (land_textures::Catalogs), by material
/// index, as the game's land keeps them for the mods' ground words; empty for a material the catalog leaves out
struct NamesAndKeys
{
	std::vector<std::string> names;
	std::vector<std::string> keys;
	/// each material's fertility by its texels' colour (mod_ground_colour), by material index
	std::vector<float> fertility;
};
[[nodiscard]] NamesAndKeys NamesAndKeysOf(std::string_view landName, std::span<const lnd::LNDMaterial> materials);

} // namespace openblack::mod_ground_words
