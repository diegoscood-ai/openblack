/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "ModLandTextures.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <utility>

#include <LNDFile.h>
#include <spdlog/spdlog.h>
#include <stb_image_write.h>

#include "3D/LandDetail.h"
#include "3D/LandIslandInterface.h"
#include "AssetsCore.h"
#include "Graphics/ModTextureMips.h"
#include "LandTextures.h"
#include "MeshTextures.h"
#include "ModGround.h"

using namespace openblack;
using namespace openblack::ecs::systems;

namespace
{
bool IsFigure(const lnd::LNDMaterial& material)
{
	return !mod_ground::FigureBoxesOf(mod_ground::MaterialInfoOf(material).small).empty();
}

std::optional<std::vector<uint8_t>> BytesOf(const std::filesystem::path& path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file)
	{
		return std::nullopt;
	}
	return std::vector<uint8_t>(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

std::optional<assets_core::FileStat> StatOf(const std::filesystem::path& path)
{
	std::error_code error;
	const auto size = std::filesystem::file_size(path, error);
	if (error)
	{
		return std::nullopt;
	}
	const auto time = std::filesystem::last_write_time(path, error);
	if (error)
	{
		return std::nullopt;
	}
	return assets_core::FileStat {.size = size, .mtime = static_cast<int64_t>(time.time_since_epoch().count())};
}

/// Writes a file whole, into `<file>.tmp` then renamed over it
bool WriteWhole(const std::filesystem::path& path, std::string_view text)
{
	auto temporary = path;
	temporary += ".tmp";
	{
		std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
		file << text;
		if (!file)
		{
			return false;
		}
	}
	std::error_code error;
	std::filesystem::rename(temporary, path, error);
	return !error;
}

std::vector<std::string> FilesIn(const std::filesystem::path& folder)
{
	std::vector<std::string> names;
	std::error_code error;
	for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
	{
		if (it->is_regular_file(error))
		{
			names.push_back(it->path().filename().string());
		}
	}
	std::ranges::sort(names);
	return names;
}
} // namespace

ModLandTextures::ModLandTextures(std::filesystem::path modFolder, std::function<uint32_t()> cap,
                                 std::function<std::optional<ModLoaderStatus::Picture>(std::span<const uint8_t>)> decodePng,
                                 std::function<uint8_t(std::string_view)> tiling, std::function<uint32_t()> meshCap,
                                 decltype(ModLoaderStatus::encodeBc) encodeBc)
    : _modFolder(std::move(modFolder))
    , _cap(std::move(cap))
    , _decodePng(std::move(decodePng))
    , _tiling(std::move(tiling))
    , _meshCap(std::move(meshCap))
    , _encodeBc(std::move(encodeBc))
{
}

std::vector<ModLandTexturesInterface::MeshReplacement>
ModLandTextures::ReplaceMeshTextures(std::span<const MeshSource> textures,
                                     const std::function<void(size_t done, size_t total)>& whileWaiting)
{
	const uint32_t cap = _meshCap ? _meshCap() : 0;
	if (textures.empty() || !_decodePng || cap == 0)
	{
		return {};
	}
	const auto folder = _modFolder / "assets" / "textures" / "meshes";
	const auto catalogPath = folder / "catalog.tsv";
	std::optional<assets_core::Catalog> catalog;
	if (const auto bytes = BytesOf(catalogPath); bytes.has_value())
	{
		catalog = assets_core::ParseCatalog({reinterpret_cast<const char*>(bytes->data()), bytes->size()});
	}
	// the export: the textures whose files are missing, never one that is there, and the catalog
	std::vector<std::string> names;
	names.reserve(textures.size());
	std::ranges::transform(textures, std::back_inserter(names),
	                       [](const auto& texture) { return mesh_textures::FileNameOf(texture.id); });
	const auto plan = assets_core::PlanExport(names, catalog, FilesIn(folder));
	bool catalogChanged = plan.catalog;
	if (!plan.files.empty() || plan.catalog)
	{
		std::error_code made;
		std::filesystem::create_directories(folder, made);
		for (const auto& name : plan.files)
		{
			const auto texture = std::ranges::find(names, name) - names.begin();
			const auto& source = textures[static_cast<size_t>(texture)];
			const auto path = (folder / name).string();
			if (std::error_code there; std::filesystem::exists(folder / name, there))
			{
				continue;
			}
			if (stbi_write_png(path.c_str(), static_cast<int>(source.width), static_cast<int>(source.height), 4,
			                   source.rgba.data(), static_cast<int>(source.width * 4)) == 0)
			{
				SPDLOG_LOGGER_WARN(spdlog::get("game"), "Mods: retexture: cannot write {}", (folder / name).generic_string());
			}
		}
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "Mods: retexture: {} meshes' textures exported to {}", plan.files.size(),
		                   folder.generic_string());
	}
	// each texture's entry: the catalog's own (its stat as the export left it), the stat of a file just exported, or
	// none
	std::vector<assets_core::CatalogEntry> entries;
	for (const auto& texture : textures)
	{
		assets_core::CatalogEntry entry {.name = mesh_textures::FileNameOf(texture.id),
		                                 .key = mesh_textures::KeyOfRgba(texture.rgba),
		                                 .index = texture.id,
		                                 .kind = "Mesh"};
		const assets_core::CatalogEntry* kept = nullptr;
		if (catalog.has_value() && catalog->version >= assets_core::k_CatalogVersion)
		{
			const auto found = std::ranges::find(catalog->entries, entry.index, &assets_core::CatalogEntry::index);
			kept = found != catalog->entries.end() && found->key == entry.key ? &*found : nullptr;
		}
		// a file the export did not just write is hashed (CheckFile) until the catalog has its stat
		const bool exportedNow = std::ranges::find(plan.files, entry.name) != plan.files.end();
		if (const auto keep = assets_core::StatToKeep(kept, exportedNow, StatOf(folder / entry.name)); keep.has_value())
		{
			entry.size = keep->size;
			entry.mtime = keep->mtime;
			catalogChanged = catalogChanged || kept == nullptr;
		}
		entries.push_back(std::move(entry));
	}
	// the replacements: a file that differs from the export, scaled down by halves to the cap
	std::vector<MeshReplacement> replaced;
	uint64_t bytes = 0;
	size_t compressedCount = 0;
	// each file checked, read, scaled, given the original's alpha and compressed (or read from the cache) on a few
	// workers, a file at a time end to end, each result kept at its own place: the same replacements in the same order
	// however the work is shared. A log line every few files, and one when done
	std::vector<std::optional<MeshReplacement>> results(textures.size());
	std::vector<char> newStat(textures.size(), 0);
	const auto one = [&](size_t i) {
		auto& entry = entries[i];
		const auto path = folder / entry.name;
		const auto stat = StatOf(path);
		if (!stat.has_value())
		{
			return;
		}
		std::optional<ModLoaderStatus::Picture> read;
		const auto use = assets_core::CheckFile(entry, *stat, [&]() {
			const auto file = BytesOf(path);
			read = file.has_value() ? _decodePng(*file) : std::nullopt;
			return read.has_value() ? mesh_textures::KeyOfRgba(read->rgba) : std::string {};
		});
		if (use == assets_core::Use::OriginalNewStat)
		{
			entry.size = stat->size;
			entry.mtime = stat->mtime;
			newStat[i] = 1;
		}
		if (use != assets_core::Use::Replacement || !read.has_value())
		{
			return;
		}
		const auto planned = assets_core::ScaledToCap(read->width, read->height, cap);
		auto rgba = std::move(read->rgba);
		uint32_t width = read->width;
		uint32_t height = read->height;
		if (planned.width != width && width == height)
		{
			rgba = land_textures::NearestResize(rgba, width, height, planned.width);
			width = height = planned.width;
		}
		const auto& source = textures[i];
		rgba = mesh_textures::KeepOriginalAlpha(std::move(rgba), width, height, source.rgba, source.width, source.height);
		if (auto compressed = CompressedOf(rgba, width, height); compressed.has_value())
		{
			results[i] = MeshReplacement {.id = source.id,
			                              .width = width,
			                              .height = height,
			                              .alpha = compressed->alpha,
			                              .levels = std::move(compressed->levels)};
			return;
		}
		results[i] = MeshReplacement {.id = source.id, .width = width, .height = height, .rgba = std::move(rgba)};
	};
	const auto started = std::chrono::steady_clock::now();
	const size_t workers = std::clamp<size_t>(std::thread::hardware_concurrency() / 2, 1, 4);
	{
		std::atomic<size_t> next {0};
		std::atomic<size_t> done {0};
		std::vector<std::jthread> pool;
		for (size_t w = 0; w < std::min(workers, textures.size()); ++w)
		{
			pool.emplace_back([&]() {
				for (size_t i = next++; i < textures.size(); i = next++)
				{
					one(i);
					++done;
				}
			});
		}
		constexpr size_t k_LogEvery = 10;
		for (size_t logged = 0; logged < textures.size();)
		{
			const size_t now = done.load();
			if (now / k_LogEvery > logged / k_LogEvery && now < textures.size())
			{
				SPDLOG_LOGGER_INFO(spdlog::get("game"), "Mods: retexture: checking the meshes' textures, {} of {}", now,
				                   textures.size());
			}
			logged = now;
			if (now < textures.size())
			{
				if (whileWaiting)
				{
					whileWaiting(now, textures.size());
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
			}
		}
	}
	for (size_t i = 0; i < textures.size(); ++i)
	{
		catalogChanged = catalogChanged || newStat[i] != 0;
		if (!results[i].has_value())
		{
			continue;
		}
		if (results[i]->levels.empty())
		{
			bytes += results[i]->rgba.size();
		}
		else
		{
			++compressedCount;
			for (const auto& level : results[i]->levels)
			{
				bytes += level.size();
			}
		}
		replaced.push_back(std::move(*results[i]));
	}
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "Mods: retexture: the meshes' {} textures checked in {:.1f} s ({} workers)",
	                   textures.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count(),
	                   workers);
	if (catalogChanged)
	{
		std::error_code made;
		std::filesystem::create_directories(folder, made);
		static_cast<void>(WriteWhole(catalogPath, assets_core::CatalogText(entries)));
	}
	if (!replaced.empty())
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"),
		                   "Mods: retexture: {} of {} meshes' textures replaced ({} compressed), {:.1f} MB", replaced.size(),
		                   textures.size(), compressedCount, static_cast<double>(bytes) / (1024.0 * 1024.0));
	}
	return replaced;
}

std::optional<mesh_textures::Compressed> ModLandTextures::CompressedOf(std::span<const uint8_t> rgba, uint32_t width,
                                                                       uint32_t height) const
{
	if (!_encodeBc || width == 0 || height == 0 || width > UINT16_MAX || height > UINT16_MAX)
	{
		return std::nullopt;
	}
	// kept by its texels' key and size, so a picture is compressed once, until it changes
	const auto folder = _modFolder / "cache" / "bc";
	const auto path = folder / mesh_textures::CacheNameOf(mesh_textures::KeyOfRgba(rgba), width, height);
	if (const auto file = BytesOf(path); file.has_value())
	{
		if (auto kept = mesh_textures::UnpackCompressed(*file, width, height); kept.has_value())
		{
			return kept;
		}
	}
	// the same levels the uncompressed path draws, each compressed
	mesh_textures::Compressed picture {.width = width, .height = height, .alpha = mesh_textures::HasAlpha(rgba)};
	for (const auto& level :
	     graphics::mod_texture_mips::Chain(rgba, static_cast<uint16_t>(width), static_cast<uint16_t>(height)))
	{
		auto blocks = _encodeBc(level.rgba, level.width, level.height, picture.alpha);
		if (!blocks.has_value() || blocks->size() != mesh_textures::CompressedBytes(level.width, level.height, picture.alpha))
		{
			return std::nullopt;
		}
		picture.levels.push_back(std::move(*blocks));
	}
	std::error_code made;
	std::filesystem::create_directories(folder, made);
	const auto packed = mesh_textures::PackCompressed(picture);
	if (!WriteWhole(path, {reinterpret_cast<const char*>(packed.data()), packed.size()}))
	{
		SPDLOG_LOGGER_WARN(spdlog::get("game"), "Mods: retexture: cannot write {}", path.generic_string());
	}
	return picture;
}

std::vector<uint8_t> ModLandTextures::TilingOf(std::string_view land, std::span<const lnd::LNDMaterial> materials)
{
	if (materials.empty() || !_tiling)
	{
		return {};
	}
	const auto stem = std::filesystem::path(land).stem().string();
	const std::array lands {land_textures::LandMaterials {.land = stem, .materials = materials}};
	const auto catalogs = land_textures::Catalogs(lands, &IsFigure);
	return land_textures::TilingOf(catalogs.front().rows, _tiling(catalogs.front().folder));
}

std::vector<ModLandTexturesInterface::CatalogTexture> ModLandTextures::CatalogOf(std::string_view folder) const
{
	const auto relative = std::filesystem::path("assets") / "textures" / "lands" / std::string(folder);
	const auto path = _modFolder / relative;
	// the folder's files as they are now: the textures kept from the last read while none changed
	const auto files = FilesIn(path);
	std::vector<std::pair<std::string, std::pair<uint64_t, int64_t>>> stats;
	stats.reserve(files.size());
	for (const auto& file : files)
	{
		const auto stat = StatOf(path / file);
		stats.emplace_back(file, stat.has_value() ? std::pair(stat->size, stat->mtime) : std::pair<uint64_t, int64_t>(0, 0));
	}
	if (const auto kept = _catalogs.find(folder); kept != _catalogs.end() && kept->second.stats == stats)
	{
		return kept->second.textures;
	}
	auto& keep = _catalogs[std::string(folder)];
	keep.stats = std::move(stats);
	keep.textures = ReadCatalog(path, relative);
	return keep.textures;
}

std::vector<ModLandTexturesInterface::CatalogTexture> ModLandTextures::ReadCatalog(const std::filesystem::path& path,
                                                                                   const std::filesystem::path& relative) const
{
	std::vector<CatalogTexture> textures;
	const auto bytes = BytesOf(path / "catalog.tsv");
	if (!bytes.has_value())
	{
		return textures;
	}
	const auto catalog = assets_core::ParseCatalog({reinterpret_cast<const char*>(bytes->data()), bytes->size()});
	std::vector<std::string> names;
	std::ranges::transform(catalog.entries, std::back_inserter(names), [](const auto& entry) { return entry.name; });
	// each texture's file: the one the user renamed with words before its name, else its own
	std::map<std::string, std::string, std::less<>> fileOf;
	for (const auto& file : FilesIn(path))
	{
		if (const auto name = land_textures::CatalogNameOf(file, names);
		    name.has_value() && (!fileOf.contains(*name) || file.size() > fileOf.at(*name).size()))
		{
			fileOf[*name] = file;
		}
	}
	for (const auto& entry : catalog.entries)
	{
		const auto file = fileOf.contains(entry.name) ? fileOf.at(entry.name) : entry.name;
		CatalogTexture texture {.file = (relative / file).generic_string(), .name = entry.name, .key = entry.key};
		// changed when its stat differs from the export's and its pixels from the texture's
		if (const auto stat = StatOf(path / file); stat.has_value() && _decodePng)
		{
			texture.edited = assets_core::CheckFile(entry, *stat, [&]() {
				                 const auto read = BytesOf(path / file);
				                 const auto picture = read.has_value() ? _decodePng(*read) : std::nullopt;
				                 const auto key = picture.has_value()
				                                      ? land_textures::KeyOfRgba(picture->rgba, picture->width, picture->height)
				                                      : std::nullopt;
				                 return key.value_or(std::string {});
			                 }) == assets_core::Use::Replacement;
		}
		textures.push_back(std::move(texture));
	}
	return textures;
}

bool ModLandTextures::Exported(std::string_view land) const
{
	const auto folder = land_textures::ReadableLandName(std::filesystem::path(land).stem().string());
	std::error_code error;
	return std::filesystem::is_regular_file(_modFolder / "assets" / "textures" / "lands" / folder / "catalog.tsv", error);
}

void ModLandTextures::Export(std::string_view land, std::span<const lnd::LNDMaterial> materials)
{
	// the land's making's own export; what it reads of the land's pictures is dropped (the last land's stays its own
	// once that land is made again)
	auto bytes = _bytes;
	auto replaced = _replaced;
	auto refusals = std::move(_refusals);
	static_cast<void>(Replace(land, materials));
	_bytes = bytes;
	_replaced = replaced;
	_refusals = std::move(refusals);
}

std::optional<ModLandTexturesInterface::Replaced> ModLandTextures::Replace(std::string_view land,
                                                                           std::span<const lnd::LNDMaterial> materials)
{
	_bytes = 0;
	_replaced = 0;
	_refusals.clear();
	// the cap is 0 with the mod's lands switch off: the land's own textures, nothing exported
	const uint32_t cap = _cap ? _cap() : assets_core::k_DefaultCap;
	if (materials.empty() || !_decodePng || cap == 0)
	{
		return std::nullopt;
	}
	const auto stem = std::filesystem::path(land).stem().string();
	const std::array lands {land_textures::LandMaterials {.land = stem, .materials = materials}};
	const auto catalogs = land_textures::Catalogs(lands, &IsFigure);
	const auto& rows = catalogs.front().rows;
	if (!land_textures::IsGameLand(stem) && _named.insert(stem).second)
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "Mods: retexture: {} is not one of the game's lands; its textures are {}/",
		                   stem, catalogs.front().folder);
	}
	const auto lands_ = _modFolder / "assets" / "textures" / "lands";
	const auto folder = lands_ / catalogs.front().folder;
	const auto catalogPath = folder / "catalog.tsv";

	// the catalog as the folder has it, if any
	std::optional<assets_core::Catalog> catalog;
	if (const auto bytes = BytesOf(catalogPath); bytes.has_value())
	{
		catalog = assets_core::ParseCatalog({reinterpret_cast<const char*>(bytes->data()), bytes->size()});
	}
	// the export: the textures whose files are missing, never one that is there, and the catalog
	std::vector<std::string> names;
	names.reserve(rows.size());
	std::ranges::transform(rows, std::back_inserter(names), [](const auto& row) { return row.name; });
	// the folder's files by the catalog's names they stand for: a file the user renamed with words before its name
	// (<Words>_<name>, serapeum_library.names) is still its texture's
	std::map<std::string, std::string, std::less<>> fileOf;
	std::vector<std::string> present;
	for (const auto& file : FilesIn(folder))
	{
		const auto name = land_textures::CatalogNameOf(file, names);
		present.push_back(name.value_or(file));
		if (name.has_value() && (!fileOf.contains(*name) || file.size() > fileOf.at(*name).size()))
		{
			fileOf[*name] = file;
		}
	}
	const auto fileFor = [&fileOf](const std::string& name) { return fileOf.contains(name) ? fileOf.at(name) : name; };
	const auto plan = assets_core::PlanExport(names, catalog, present);
	bool catalogChanged = plan.catalog;
	if (!plan.files.empty() || plan.catalog)
	{
		std::error_code made;
		std::filesystem::create_directories(folder, made);
		for (const auto& name : plan.files)
		{
			const auto row = std::ranges::find(rows, name, &land_textures::CatalogRow::name);
			const auto rgba = land_textures::RgbaOf(materials[row->index]);
			const auto path = (folder / name).string();
			if (std::error_code there; std::filesystem::exists(folder / name, there))
			{
				continue;
			}
			if (stbi_write_png(path.c_str(), lnd::LNDMaterial::k_Width, lnd::LNDMaterial::k_Height, 4, rgba.data(),
			                   lnd::LNDMaterial::k_Width * 4) == 0)
			{
				SPDLOG_LOGGER_WARN(spdlog::get("game"), "Mods: retexture: cannot write {}", (folder / name).generic_string());
			}
		}
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "Mods: retexture: {} textures of {} exported to {}", plan.files.size(), stem,
		                   folder.generic_string());
	}
	// each material's entry: the catalog's own (its stat as the export left it), the stat of a file just exported, or
	// none
	std::vector<assets_core::CatalogEntry> entries;
	for (const auto& row : rows)
	{
		assets_core::CatalogEntry entry {.name = row.name, .key = row.key, .index = row.index, .kind = row.kind};
		const assets_core::CatalogEntry* kept = nullptr;
		if (catalog.has_value() && catalog->version >= assets_core::k_CatalogVersion)
		{
			const auto found = std::ranges::find(catalog->entries, row.index, &assets_core::CatalogEntry::index);
			kept = found != catalog->entries.end() && found->key == row.key ? &*found : nullptr;
		}
		// a file the export did not just write is hashed (CheckFile) until the catalog has its stat
		const bool exportedNow = std::ranges::find(plan.files, row.name) != plan.files.end();
		if (const auto keep = assets_core::StatToKeep(kept, exportedNow, StatOf(folder / fileFor(row.name))); keep.has_value())
		{
			entry.size = keep->size;
			entry.mtime = keep->mtime;
			catalogChanged = catalogChanged || kept == nullptr;
		}
		entries.push_back(std::move(entry));
	}

	// the replacements: a file of the land's folder that differs from the export, else one of assets/textures/lands/_all
	const auto allFolder = lands_ / std::string(land_textures::k_AllLands);
	std::map<std::string, std::string, std::less<>> allKeys;
	if (const auto bytes = BytesOf(allFolder / "catalog.tsv"); bytes.has_value())
	{
		allKeys = land_textures::KeysByName({reinterpret_cast<const char*>(bytes->data()), bytes->size()});
	}
	const auto allFiles = FilesIn(allFolder);
	const auto ofAll = land_textures::ReplacementsOf(allFiles, allKeys);
	struct Loaded
	{
		size_t index;
		ModLoaderStatus::Picture picture;
		uint32_t side;
	};
	std::vector<Loaded> loaded;
	std::set<std::string> decoded;
	for (auto& entry : entries)
	{
		std::optional<ModLoaderStatus::Picture> picture;
		const auto path = folder / fileFor(entry.name);
		if (const auto stat = StatOf(path); stat.has_value())
		{
			std::optional<ModLoaderStatus::Picture> read;
			const auto use = assets_core::CheckFile(entry, *stat, [&]() {
				const auto bytes = BytesOf(path);
				read = bytes.has_value() ? _decodePng(*bytes) : std::nullopt;
				const auto key =
				    read.has_value() ? land_textures::KeyOfRgba(read->rgba, read->width, read->height) : std::nullopt;
				return key.value_or(std::string {});
			});
			if (use == assets_core::Use::OriginalNewStat)
			{
				entry.size = stat->size;
				entry.mtime = stat->mtime;
				catalogChanged = true;
			}
			else if (use == assets_core::Use::Replacement && read.has_value())
			{
				picture = std::move(read);
			}
		}
		if (!picture.has_value())
		{
			if (const auto found = ofAll.find(entry.key); found != ofAll.end())
			{
				if (const auto bytes = BytesOf(allFolder / found->second); bytes.has_value())
				{
					picture = _decodePng(*bytes);
				}
			}
		}
		if (picture.has_value())
		{
			// drawn at its own size up to the cap; another shape is left out, saying why
			if (const auto side = land_detail::SideOf(picture->width, picture->height, cap); side.has_value())
			{
				loaded.push_back({.index = entry.index, .picture = std::move(*picture), .side = *side});
			}
			else
			{
				_refusals.push_back(fileFor(entry.name) + ": " + side.error());
				SPDLOG_LOGGER_WARN(spdlog::get("game"), "Mods: retexture: {}: {}, left out", path.generic_string(),
				                   side.error());
			}
		}
	}
	if (catalogChanged)
	{
		std::error_code made;
		std::filesystem::create_directories(folder, made);
		static_cast<void>(WriteWhole(catalogPath, assets_core::CatalogText(entries)));
	}
	if (loaded.empty())
	{
		return std::nullopt;
	}

	// the pictures: each at the largest one's side, a smaller one scaled up linearly, with its mips; and each at the
	// land's 256 by 256 for the block texture
	uint32_t side = 0;
	for (const auto& one : loaded)
	{
		side = std::max(side, one.side);
	}
	Replaced replaced {.side = side};
	replaced.highLayerOf.assign(materials.size(), 0);
	replaced.small.resize(materials.size());
	for (const auto& one : loaded)
	{
		const auto& picture = one.picture;
		auto atSide =
		    picture.width == side ? picture.rgba : land_detail::LinearResize(picture.rgba, picture.width, picture.height, side);
		// the ground is opaque: the block texture's alpha is the coast's, so the mips average every texel alike
		for (size_t t = 3; t < atSide.size(); t += 4)
		{
			atSide[t] = 255;
		}
		auto& levels = replaced.high.emplace_back();
		for (auto& level : graphics::mod_texture_mips::Chain(atSide, static_cast<uint16_t>(side), static_cast<uint16_t>(side)))
		{
			_bytes += level.rgba.size();
			levels.push_back(std::move(level.rgba));
		}
		replaced.highLayerOf.at(one.index) = static_cast<uint32_t>(replaced.high.size());
		replaced.small.at(one.index) =
		    picture.width == lnd::LNDMaterial::k_Width
		        ? picture.rgba
		        : land_detail::LinearResize(picture.rgba, picture.width, picture.height, lnd::LNDMaterial::k_Width);
	}
	replaced.replacedCount = loaded.size();
	_replaced = loaded.size();
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "Mods: retexture: {} of {} textures of {} replaced, at {} x {}, {:.1f} MB",
	                   loaded.size(), materials.size(), stem, side, side, static_cast<double>(_bytes) / (1024.0 * 1024.0));
	return replaced;
}
