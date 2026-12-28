/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LandTextures.h"

#include <cstring>

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <utility>

#include "AssetsCore.h"
#include "ModSdk/ModSdkScripts.h"
#include "Sha1.h"

using namespace openblack;

std::string land_textures::KeyOf(const lnd::LNDMaterial& material)
{
	const auto* bytes = reinterpret_cast<const uint8_t*>(material.texels.data());
	return sha1::HexOf(sha1::Of({bytes, sizeof(material.texels)}));
}

std::vector<uint8_t> land_textures::RgbaOf(const lnd::LNDMaterial& material)
{
	// each 5-bit channel v as round(v x 255 / 31), the 8-bit value nearest the shader's 5-bit unorm v / 31 (bit
	// replication, (v << 3) | (v >> 2), is one off at 3, 7, 24 and 28); the top 5 bits are still v
	static constexpr auto k_Widened = [] {
		std::array<uint8_t, 32> widened {};
		for (uint32_t v = 0; v < 32; ++v)
		{
			widened.at(v) = static_cast<uint8_t>(((v * 255U) + 15U) / 31U);
		}
		return widened;
	}();
	const auto widen = [](uint16_t value) { return k_Widened.at(value & 31U); };
	std::vector<uint8_t> rgba;
	rgba.reserve(material.texels.size() * 4);
	for (const auto& texel : material.texels)
	{
		rgba.push_back(widen(texel.r));
		rgba.push_back(widen(texel.g));
		rgba.push_back(widen(texel.b));
		rgba.push_back(texel.a != 0 ? 255 : 0);
	}
	return rgba;
}

std::optional<std::string> land_textures::KeyOfRgba(std::span<const uint8_t> rgba, uint32_t width, uint32_t height)
{
	if (width != lnd::LNDMaterial::k_Width || height != lnd::LNDMaterial::k_Height ||
	    rgba.size() != static_cast<size_t>(width) * height * 4)
	{
		return std::nullopt;
	}
	auto material = std::make_unique<lnd::LNDMaterial>();
	for (size_t i = 0; i < material->texels.size(); ++i)
	{
		auto& texel = material->texels[i];
		texel.r = static_cast<uint16_t>(rgba[i * 4] >> 3);
		texel.g = static_cast<uint16_t>(rgba[(i * 4) + 1] >> 3);
		texel.b = static_cast<uint16_t>(rgba[(i * 4) + 2] >> 3);
		texel.a = static_cast<uint16_t>(rgba[(i * 4) + 3] >= 128 ? 1 : 0);
	}
	return KeyOf(*material);
}

std::optional<std::vector<uint16_t>> land_textures::TexelsOfRgba(std::span<const uint8_t> rgba, uint32_t width, uint32_t height)
{
	if (width != lnd::LNDMaterial::k_Width || height != lnd::LNDMaterial::k_Height ||
	    rgba.size() != static_cast<size_t>(width) * height * 4)
	{
		return std::nullopt;
	}
	std::vector<uint16_t> texels(static_cast<size_t>(width) * height);
	for (size_t i = 0; i < texels.size(); ++i)
	{
		lnd::LNDMaterial::B5G5R5A1 texel {.b = static_cast<uint16_t>(rgba[(i * 4) + 2] >> 3),
		                                  .g = static_cast<uint16_t>(rgba[(i * 4) + 1] >> 3),
		                                  .r = static_cast<uint16_t>(rgba[i * 4] >> 3),
		                                  .a = static_cast<uint16_t>(rgba[(i * 4) + 3] >= 128 ? 1 : 0)};
		std::memcpy(&texels[i], &texel, sizeof(texel));
	}
	return texels;
}

std::vector<uint8_t> land_textures::NearestResize(std::span<const uint8_t> rgba, uint32_t width, uint32_t height, uint32_t side)
{
	std::vector<uint8_t> resized(static_cast<size_t>(side) * side * 4);
	for (uint32_t y = 0; y < side; ++y)
	{
		const auto from = static_cast<uint32_t>((static_cast<uint64_t>(y) * height) / side);
		for (uint32_t x = 0; x < side; ++x)
		{
			const auto at = static_cast<uint32_t>((static_cast<uint64_t>(x) * width) / side);
			const auto source = (static_cast<size_t>(from) * width + at) * 4;
			const auto target = (static_cast<size_t>(y) * side + x) * 4;
			for (size_t c = 0; c < 4; ++c)
			{
				resized[target + c] = rgba[source + c];
			}
		}
	}
	return resized;
}

bool land_textures::IsGameLand(std::string_view stem)
{
	const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
	return std::ranges::any_of(k_ModSdkLands, [&](const ModSdkLand& land) {
		const std::string_view file = land.file;
		return file.size() == stem.size() && std::ranges::equal(file, stem, {}, lower, lower);
	});
}

std::optional<std::filesystem::path> land_textures::LandFileOf(std::string_view stem)
{
	const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
	for (const auto& land : k_ModSdkLands)
	{
		const std::string_view file = land.file;
		if (file.size() == stem.size() && std::ranges::equal(file, stem, {}, lower, lower))
		{
			return std::filesystem::path(land.folder) / (std::string(land.file) + ".lnd");
		}
	}
	return std::nullopt;
}

std::string land_textures::ReadableLandName(std::string_view stem)
{
	// the game's lands, by their files' stems (the SDK's one table)
	const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
	for (const auto& land : k_ModSdkLands)
	{
		const std::string_view file = land.file;
		if (file.size() == stem.size() && std::ranges::equal(file, stem, {}, lower, lower))
		{
			return land.name;
		}
	}
	// another land's stem in CamelCase: each run of letters and digits a word, its first letter capital
	std::string name;
	bool wordStart = true;
	for (const auto c : stem)
	{
		const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
		const bool digit = c >= '0' && c <= '9';
		if (!letter && !digit)
		{
			wordStart = true;
			continue;
		}
		name.push_back(wordStart && c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c);
		wordStart = false;
	}
	return name.empty() ? std::string("Land") : name;
}

std::optional<std::string> land_textures::CatalogNameOf(std::string_view file, std::span<const std::string> names)
{
	const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
	const auto named = [&](std::string_view name) {
		return std::ranges::find_if(names, [&](const std::string& one) {
			return one.size() == name.size() && std::ranges::equal(one, name, {}, lower, lower);
		});
	};
	if (const auto own = named(file); own != names.end())
	{
		return *own;
	}
	if (const auto words = file.find('_'); words != std::string_view::npos && words > 0)
	{
		if (const auto rest = named(file.substr(words + 1)); rest != names.end())
		{
			return *rest;
		}
	}
	return std::nullopt;
}

std::string_view land_textures::KindOf(uint16_t type)
{
	// the land material types (TerrainMaterialType): 1 and 2 the waters, 12 small rocks in shallow water; 3 to 6 the
	// earths; 7 and 8 the sands; 9 to 17 the gravels and rocks; 18 to 26 the grasses and growth; 27 to 30 snow and ice
	if (type == 1 || type == 2 || type == 12)
	{
		return "Water";
	}
	if (type >= 3 && type <= 6)
	{
		return "Earth";
	}
	if (type == 7 || type == 8)
	{
		return "Sand";
	}
	if (type >= 9 && type <= 17)
	{
		return "Rock";
	}
	if (type >= 18 && type <= 26)
	{
		return "Grass";
	}
	if (type >= 27 && type <= 30)
	{
		return "Snow";
	}
	return "Ground";
}

std::vector<land_textures::LandCatalog> land_textures::Catalogs(std::span<const LandMaterials> lands,
                                                                bool (*figureOf)(const lnd::LNDMaterial& material))
{
	std::vector<LandCatalog> catalogs;
	std::map<std::string, int, std::less<>> folders;
	for (const auto& land : lands)
	{
		auto& catalog = catalogs.emplace_back();
		catalog.folder = ReadableLandName(land.land);
		if (const auto seen = ++folders[catalog.folder]; seen > 1)
		{
			catalog.folder += "-" + std::to_string(seen);
		}
		std::map<std::string, std::string, std::less<>> nameOfKey;
		std::map<std::string, int, std::less<>> counts;
		for (size_t i = 0; i < land.materials.size(); ++i)
		{
			const auto& material = land.materials[i];
			const auto key = KeyOf(material);
			const bool figure = figureOf != nullptr && figureOf(material);
			const auto kind = figure ? std::string("Figure") : std::string(KindOf(material.type));
			auto [named, added] = nameOfKey.try_emplace(key);
			if (added)
			{
				named->second = catalog.folder + "_" + kind + "_" + std::to_string(++counts[kind]) + ".png";
			}
			catalog.rows.push_back({.name = named->second, .key = key, .index = i, .kind = kind, .figure = figure});
		}
	}
	return catalogs;
}

std::vector<uint8_t> land_textures::TilingOf(std::span<const CatalogRow> rows, uint8_t repeats)
{
	if (repeats <= 1)
	{
		return {};
	}
	const auto factor = std::min<uint8_t>(repeats, 4);
	std::vector<uint8_t> tiling(rows.size(), 1);
	for (const auto& row : rows)
	{
		if (row.index < tiling.size() && !row.figure)
		{
			tiling[row.index] = factor;
		}
	}
	return tiling;
}

std::string land_textures::CatalogText(const LandCatalog& catalog)
{
	std::string text = "name\tsha1\tindex\tkind\n";
	for (const auto& row : catalog.rows)
	{
		text += row.name + "\t" + row.key + "\t" + std::to_string(row.index) + "\t" + row.kind + "\n";
	}
	return text;
}

namespace
{
bool IsKey(std::string_view text)
{
	return text.size() == 40 &&
	       std::ranges::all_of(text, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}
} // namespace

std::map<std::string, std::string, std::less<>> land_textures::KeysByName(std::string_view catalog)
{
	std::map<std::string, std::string, std::less<>> keys;
	while (!catalog.empty())
	{
		const auto end = catalog.find('\n');
		auto line = catalog.substr(0, end);
		catalog = end == std::string_view::npos ? std::string_view {} : catalog.substr(end + 1);
		if (!line.empty() && line.back() == '\r')
		{
			line.remove_suffix(1);
		}
		const auto tab = line.find('\t');
		if (tab == std::string_view::npos)
		{
			continue;
		}
		const auto rest = line.substr(tab + 1);
		const auto key = rest.substr(0, rest.find('\t'));
		if (IsKey(key))
		{
			keys.emplace(std::string(line.substr(0, tab)), std::string(key));
		}
	}
	return keys;
}

std::optional<std::string> land_textures::KeyOfFile(std::string_view fileName,
                                                    const std::map<std::string, std::string, std::less<>>& keysByName)
{
	if (const auto found = keysByName.find(fileName); found != keysByName.end())
	{
		return found->second;
	}
	// a name in another case is the same file (a disk that ignores case)
	if (const auto found = std::ranges::find_if(
	        keysByName, [fileName](const auto& named) { return assets_core::SameFileName(named.first, fileName); });
	    found != keysByName.end())
	{
		return found->second;
	}
	constexpr std::string_view k_Png = ".png";
	if (fileName.ends_with(k_Png) && IsKey(fileName.substr(0, fileName.size() - k_Png.size())))
	{
		return std::string(fileName.substr(0, fileName.size() - k_Png.size()));
	}
	return std::nullopt;
}

land_textures::Replacements land_textures::ReplacementsOf(std::span<const std::string> fileNames,
                                                          const std::map<std::string, std::string, std::less<>>& keysByName)
{
	Replacements replacements;
	for (const auto& name : fileNames)
	{
		if (const auto key = KeyOfFile(name, keysByName); key.has_value())
		{
			replacements.try_emplace(*key, name);
		}
	}
	return replacements;
}

