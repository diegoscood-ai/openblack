/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>

#include "ECS/Systems/ModLandTexturesInterface.h"
#include "MeshTextures.h"
#include "ModLoaderStatus.h"

namespace openblack::ecs::systems
{

/// The lands source of the retexture mod (sdk.define.retexture): its folder, the size cap read from its setting, and the
/// library's PNG decoder
class ModLandTextures final: public ModLandTexturesInterface
{
public:
	/// `tiling`: the repeats the mod's settings give a land's folder name (1 to 4)
	ModLandTextures(std::filesystem::path modFolder, std::function<uint32_t()> cap,
	                std::function<std::optional<ModLoaderStatus::Picture>(std::span<const uint8_t>)> decodePng,
	                std::function<uint8_t(std::string_view)> tiling = {}, std::function<uint32_t()> meshCap = {},
	                decltype(ModLoaderStatus::encodeBc) encodeBc = {});
	[[nodiscard]] std::optional<Replaced> Replace(std::string_view land, std::span<const lnd::LNDMaterial> materials) override;
	[[nodiscard]] std::vector<uint8_t> TilingOf(std::string_view land, std::span<const lnd::LNDMaterial> materials) override;
	[[nodiscard]] bool Exported(std::string_view land) const override;
	void Export(std::string_view land, std::span<const lnd::LNDMaterial> materials) override;
	[[nodiscard]] std::vector<MeshReplacement>
	ReplaceMeshTextures(std::span<const MeshSource> textures,
	                    const std::function<void(size_t done, size_t total)>& whileWaiting) override;
	[[nodiscard]] uint64_t Bytes() const override { return _bytes; }
	[[nodiscard]] size_t ReplacedCount() const override { return _replaced; }
	[[nodiscard]] std::vector<std::string> Refusals() const override { return _refusals; }
	[[nodiscard]] std::vector<CatalogTexture> CatalogOf(std::string_view folder) const override;
	/// A land folder's catalog read from its files (CatalogOf's, uncached)
	[[nodiscard]] std::vector<CatalogTexture> ReadCatalog(const std::filesystem::path& path,
	                                                      const std::filesystem::path& relative) const;

private:
	/// A replacement compressed with its mips, from the cache or made and kept there; none without the encoder
	[[nodiscard]] std::optional<mesh_textures::Compressed> CompressedOf(std::span<const uint8_t> rgba, uint32_t width,
	                                                                    uint32_t height) const;

	std::filesystem::path _modFolder;
	std::function<uint32_t()> _cap;
	std::function<std::optional<ModLoaderStatus::Picture>(std::span<const uint8_t>)> _decodePng;
	std::function<uint8_t(std::string_view)> _tiling;
	/// the meshes' size cap from the settings, 0 with their switch off
	std::function<uint32_t()> _meshCap;
	/// the library's BC encoder: the meshes' replacements are drawn compressed, from cache/bc/; none without it
	decltype(ModLoaderStatus::encodeBc) _encodeBc;
	uint64_t _bytes {0};
	size_t _replaced {0};
	std::vector<std::string> _refusals;
	/// Each land folder's textures as CatalogOf read them, with the folder's files' names, sizes and times then: read
	/// again only when one of them changed (a file edited, added or taken away)
	struct KeptCatalog
	{
		std::vector<std::pair<std::string, std::pair<uint64_t, int64_t>>> stats;
		std::vector<CatalogTexture> textures;
	};
	mutable std::map<std::string, KeptCatalog, std::less<>> _catalogs;
	/// the lands not of the game's already named in the log
	std::set<std::string, std::less<>> _named;
};

} // namespace openblack::ecs::systems
