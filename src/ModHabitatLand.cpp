/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModHabitatLand.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <utility>

#include <LNDFile.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <spdlog/spdlog.h>

#include "3D/L3DMesh.h"
#include "3D/LandBlock.h"
#include "3D/LandIslandInterface.h"
#include "Common/WorkerPool.h"
#include "Common/WorkerPools.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/Footpath.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Transform.h"
#include "ECS/LandPrints.h"
#include "ECS/Registry.h"
#include "ECS/Systems/LandMapsInterface.h"
#include "ECS/Systems/MapScriptSystemInterface.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "ECS/TerrainMaterial.h"
#include "FileSystem/FileSystemInterface.h"
#include "Locator.h"
#include "ModNatureGround.h"
#include "Resources/ResourceManager.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack;
using namespace openblack::mod_habitat;
namespace ground = openblack::mod_nature::ground;

namespace
{
/// A tile's side in metres (a block's)
constexpr float k_TileMetres = static_cast<float>(k_TileTexels) * k_TexelMetres;
/// The rows of a strip a rectangle made again in play is cut into, one a lane
constexpr int k_StripRows = 10;
/// How far a tile's remake reaches into its neighbours (texels): the fertility blur's reach and the mask's
constexpr int k_RemakeBorder = 4;

/// A material's fertility as its class was given it (a mod's, its colour's or its word's: MakeForLand), average without one
float FertilityOfClass(const ground::MaterialClass& materialClass)
{
	return materialClass.fertility >= 0.0f ? materialClass.fertility : k_AverageFertility;
}

/// The ground at a point as the land's block texture paints it: its texel's materials (the texture's own, not blended
/// between texels: the map blurs them), their fertility and the sand word's share; none where the texture is clear
GroundRead GroundAt(const ground::GroundSources& sources, glm::vec2 point)
{
	constexpr float k_BlockTexel = 10.0f / 16.0f;
	const glm::ivec2 texel(static_cast<int>(std::floor(point.x / k_BlockTexel)),
	                       static_cast<int>(std::floor(point.y / k_BlockTexel)));
	const auto mix = ground::TexelMixAt(sources, texel);
	GroundRead read;
	if (mix.clear)
	{
		return read;
	}
	for (size_t i = 0; i < mix.count; ++i)
	{
		const auto& share = mix.materials.at(i);
		const auto materialClass =
		    share.index < sources.classes.size() ? sources.classes[share.index] : ground::MaterialClass {};
		read.fertility += share.weight * FertilityOfClass(materialClass);
		read.sand += materialClass.ground == 1 ? share.weight : 0.0f;
	}
	return read;
}

size_t TileIndex(int x, int z, int tiles)
{
	return (static_cast<size_t>(x) * static_cast<size_t>(tiles)) + static_cast<size_t>(z);
}
} // namespace

LandHabitat::LandHabitat() = default;
LandHabitat::~LandHabitat() = default;

ground::GroundSources LandHabitat::Sources() const
{
	return _ground != nullptr ? _ground->Sources() : ground::GroundSources {};
}

const std::vector<Triangle>& LandHabitat::BuiltOver(glm::ivec2 tile) const
{
	static const std::vector<Triangle> k_None;
	if (tile.x < 0 || tile.y < 0 || tile.x >= _tilesASide || tile.y >= _tilesASide)
	{
		return k_None;
	}
	return _built[TileIndex(tile.x, tile.y, _tilesASide)];
}

const std::vector<PathSegment>& LandHabitat::PathsOver(glm::ivec2 tile) const
{
	static const std::vector<PathSegment> k_None;
	if (tile.x < 0 || tile.y < 0 || tile.x >= _tilesASide || tile.y >= _tilesASide)
	{
		return k_None;
	}
	return _paths[TileIndex(tile.x, tile.y, _tilesASide)];
}

void LandHabitat::ReadPaint()
{
	_paint = {};
	_fertilityFeather.clear();
	_vegetationFeather.clear();
	if (!Locator::filesystem::has_value() || !Locator::mapScriptSystem::has_value())
	{
		return;
	}
	auto& fileSystem = Locator::filesystem::value();
	auto path = std::filesystem::path(Locator::mapScriptSystem::value().Globals().landscapeFile);
	if (path.empty())
	{
		return;
	}
	path.replace_extension(".habitat");
	const auto found = filesystem::FileSystemInterface::FixPath(path);
	if (!fileSystem.Exists(found))
	{
		SPDLOG_LOGGER_DEBUG(spdlog::get("game"), "Habitat: no painted habitat ({})", path.generic_string());
		return;
	}
	std::string error;
	const auto bytes = fileSystem.ReadAll(found);
	auto file = HabitatFileOf(bytes, error);
	if (!file.has_value())
	{
		SPDLOG_LOGGER_WARN(spdlog::get("game"), "Habitat: {} is not read: {}", path.generic_string(), error);
		return;
	}
	_paint = std::move(*file);
	std::string ids;
	for (const auto& channel : _paint.channels)
	{
		const auto painted = std::ranges::count_if(channel.plane, [](uint8_t v) { return v != 0; });
		ids += (ids.empty() ? "" : ", ") + std::string(channel.id.data(), 4) + " " + std::to_string(painted);
	}
	if (const auto* fertility = _paint.Channel("FERT"); fertility != nullptr)
	{
		_fertilityFeather = FeatherOf(fertility->plane);
	}
	if (const auto* vegetation = _paint.Channel("NOVG"); vegetation != nullptr)
	{
		_vegetationFeather = FeatherOf(vegetation->plane);
	}
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "Habitat: the painted habitat {} read, vertices painted: {}", path.generic_string(),
	                   ids);
}

void LandHabitat::MakeForLand(const std::function<void()>& between)
{
	const auto start = std::chrono::steady_clock::now();
	auto& island = Locator::terrainSystem::value();
	const auto& maps = Locator::landMaps::value().Maps();
	_madeFrom = &maps;
	const int cells = island.GetCellsPerSide();
	const int side = static_cast<int>(static_cast<float>(cells) * 10.0f / k_TexelMetres);
	// fresh water: its drawn shore's pieces and the rivers' water (the streams' channels), as WaterlineAt reads them
	std::vector<Segment> freshShore;
	std::vector<Triangle> rivers;
	if (maps.shore != nullptr)
	{
		for (size_t i = 0; i + 1 < maps.shore->ends.size(); i += 2)
		{
			freshShore.push_back({maps.shore->ends[i], maps.shore->ends[i + 1]});
		}
	}
	if (maps.bedIndex != nullptr)
	{
		for (const auto& triangle : maps.bedIndex->triangles)
		{
			rivers.push_back({triangle.a, triangle.b, triangle.c});
		}
	}
	// the sea: the drawn shore of the water that is not fresh, the same marching squares over the fresh map turned over
	const mod_nature_land::LandReads reads {
	    .cell = [&island](glm::u16vec2 at) -> const lnd::LNDCell* {
		    return ecs::terrain_material::HasLandBlock(&island, at) ? &island.GetCell(at) : nullptr;
	    },
	    .altitude = [&island](const lnd::LNDCell& landCell) { return island.GetCellAltitude(landCell); },
	    .side = cells,
	};
	std::vector<bool> notFresh(maps.fresh.size());
	for (size_t i = 0; i < maps.fresh.size(); ++i)
	{
		notFresh[i] = !maps.fresh[i];
	}
	_seaShore = mod_nature_land::ShoreIndexOf(
	    [&reads](int x, int z) { return mod_nature_land::DrawnCornerHeight(reads, x, z); }, notFresh, cells, 10.0f);
	std::vector<Segment> seaShore;
	for (size_t i = 0; i + 1 < _seaShore.ends.size(); i += 2)
	{
		seaShore.push_back({_seaShore.ends[i], _seaShore.ends[i + 1]});
	}
	// the two fields side by side on the lanes, each made alone (the same values as one after the other)
	if (_pool == nullptr)
	{
		_pool = MakeWorkerPool();
	}
	std::vector<float> fresh;
	std::vector<float> sea;
	_pool->ForEach(2, [&](size_t index, size_t /*lane*/) {
		if (index == 0)
		{
			fresh = DistanceField(side, k_TexelMetres, freshShore, rivers, k_MostMetres);
		}
		else
		{
			sea = DistanceField(side, k_TexelMetres, seaShore, {}, k_MostMetres);
		}
	});
	// the land's painted water, where it paints, over its feather (WETS as the metres to fresh water, SALT to the sea)
	ReadPaint();
	for (const auto& [id, field] : {std::pair {"WETS", &fresh}, std::pair {"SALT", &sea}})
	{
		const auto* channel = _paint.Channel(id);
		if (channel == nullptr)
		{
			continue;
		}
		const auto feather = FeatherOf(channel->plane);
		for (int x = 0; x < side; ++x)
		{
			for (int z = 0; z < side; ++z)
			{
				const glm::vec2 centre((static_cast<float>(x) + 0.5f) * k_TexelMetres,
				                       (static_cast<float>(z) + 0.5f) * k_TexelMetres);
				const auto painted = PaintedAt(channel->plane, feather, centre);
				auto& metres = (*field)[(static_cast<size_t>(x) * static_cast<size_t>(side)) + static_cast<size_t>(z)];
				metres += (MetresOfPainted(painted.value) - metres) * painted.weight;
			}
		}
	}
	_map = MapOf(side, fresh, sea);
	// the ground's sources, by each material's words as the land resolved them
	std::vector<ground::MaterialClass> classes;
	if (Locator::modScripts::has_value())
	{
		// each material's words, and its fertility: a mod's for its texture, else by its texels' colour, else its ground
		// word's as the habitat's data gives it (the sand still told by its word)
		const auto& scripts = Locator::modScripts::value();
		const auto colour = island.GetMaterialColourFertility();
		const auto byWord = scripts.GroundWordFertility();
		for (const auto& words : scripts.MaterialWordsOfLand())
		{
			const auto index = classes.size();
			float fertility = words.words.fertility >= 0 ? static_cast<float>(words.words.fertility) / 100.0f
			                                             : (index < colour.size() ? colour[index] : -1.0f);
			if (fertility < 0.0f && words.groundWordIndex >= 0 && static_cast<size_t>(words.groundWordIndex) < byWord.size() &&
			    byWord[static_cast<size_t>(words.groundWordIndex)].has_value())
			{
				fertility = *byWord[static_cast<size_t>(words.groundWordIndex)];
			}
			classes.push_back({.biome = static_cast<int8_t>(words.biomeWordIndex),
			                   .ground = static_cast<int8_t>(words.groundWordIndex),
			                   .fertility = fertility});
		}
	}
	_ground = std::make_unique<ground::LandGround>(ground::GroundOfLand(island, std::move(classes)));
	_sources = std::make_unique<ecs::land_prints::PrintSources>();
	_tilesASide = (side + k_TileTexels - 1) / k_TileTexels;
	const auto tiles = static_cast<size_t>(_tilesASide) * static_cast<size_t>(_tilesASide);
	_printsSeen.assign(tiles, 0);
	_cellsSeen.assign(tiles, 0);
	_built.assign(tiles, {});
	_sparse.assign(tiles, {});
	_paths.assign(tiles, {});
	_blockOf.assign(tiles, -1);
	const auto& blocks = island.GetBlocks();
	for (size_t i = 0; i < blocks.size(); ++i)
	{
		const auto place = blocks[i].GetBlockPosition();
		if (place.x >= 0 && place.y >= 0 && place.x < _tilesASide && place.y < _tilesASide)
		{
			_blockOf[TileIndex(place.x, place.y, _tilesASide)] = static_cast<int>(i);
		}
	}
	_waterMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
	if (between)
	{
		between();
	}
	// every tile, read here, built on the lanes
	_tilesMade = 0;
	_tilesMs = 0.0;
	const std::vector<bool> all(tiles, true);
	ReadBuilt(all);
	_footpathsSeen = FootpathsNow();
	ReadPaths();
	std::vector<Made> rects;
	for (int x = 0; x < _tilesASide; ++x)
	{
		for (int z = 0; z < _tilesASide; ++z)
		{
			const auto at = TileIndex(x, z, _tilesASide);
			if (_blockOf[at] >= 0)
			{
				_printsSeen[at] = island.BlockRevision({x, z});
				_cellsSeen[at] = island.BlockCellsRevision(static_cast<size_t>(_blockOf[at]));
				rects.push_back(
				    {.least = glm::ivec2(x, z) * k_TileTexels, .most = (glm::ivec2(x, z) * k_TileTexels) + (k_TileTexels - 1)});
			}
		}
	}
	BuildRects(rects);
	_marksSeen = island.BlocksMarkedCount();
	_heightsSeen = island.HeightMapVersion();
	SPDLOG_LOGGER_INFO(spdlog::get("game"),
	                   "Habitat: made for the land, {} x {} texels, the water in {:.0f} ms ({} fresh shore pieces, {} "
	                   "river triangles, {} sea shore pieces), {} tiles in {:.0f} ms on {} lanes",
	                   side, side, _waterMs, freshShore.size(), rivers.size(), seaShore.size(), rects.size(), _tilesMs,
	                   _pool->GetLaneCount());
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "Habitat: {} path segments from {} footpaths", _pathsCount, _footpathsSeen.first);
}

void LandHabitat::ReadBuilt(const std::vector<bool>& tiles)
{
	// the footprints alone over each tile marked (no river beds, no channels: the land's block prints' `built`)
	ecs::land_prints::RefreshPrintSources(*_sources);
	std::vector<glm::uvec2> blocks;
	std::vector<size_t> indices;
	for (int x = 0; x < _tilesASide; ++x)
	{
		for (int z = 0; z < _tilesASide; ++z)
		{
			const auto at = TileIndex(x, z, _tilesASide);
			if (tiles[at])
			{
				blocks.emplace_back(static_cast<unsigned>(x), static_cast<unsigned>(z));
				indices.push_back(at);
				_built[at].clear();
				_sparse[at].clear();
			}
		}
	}
	const auto prints = ecs::land_prints::PrintsAndBanksOver(blocks, *_sources);
	for (size_t i = 0; i < prints.size() && i < indices.size(); ++i)
	{
		for (const auto& [corners, kept] :
		     {std::pair {&prints[i].built, &_built[indices[i]]}, std::pair {&prints[i].sparse, &_sparse[indices[i]]}})
		{
			for (size_t c = 0; c + 2 < corners->size(); c += 3)
			{
				kept->push_back({(*corners)[c], (*corners)[c + 1], (*corners)[c + 2]});
			}
		}
	}
	// the fields: each one's mesh's box on the ground at its place, turned and scaled as it stands (a field prints no
	// footprint on the land; its crops' plot is its mesh)
	if (!Locator::entitiesRegistry::has_value() || !Locator::resources::has_value())
	{
		return;
	}
	const auto& meshes = Locator::resources::value().GetMeshes();
	Locator::entitiesRegistry::value()
	    .Each<const ecs::components::Field, const ecs::components::Transform, const ecs::components::Mesh>(
	        [&](const ecs::components::Field& /*field*/, const ecs::components::Transform& transform,
	            const ecs::components::Mesh& mesh) {
		        if (!meshes.Contains(mesh.id))
		        {
			        return;
		        }
		        const auto box = meshes.Handle(mesh.id)->GetBoundingBox();
		        const auto corner = [&](float x, float z) {
			        const glm::vec3 world =
			            transform.position + (transform.rotation * (transform.scale * glm::vec3(x, 0.0f, z)));
			        return glm::vec2(world.x, world.z);
		        };
		        const std::array<glm::vec2, 4> quad {corner(box.minima.x, box.minima.z), corner(box.maxima.x, box.minima.z),
		                                             corner(box.maxima.x, box.maxima.z), corner(box.minima.x, box.maxima.z)};
		        const auto least = glm::min(glm::min(quad[0], quad[1]), glm::min(quad[2], quad[3]));
		        const auto most = glm::max(glm::max(quad[0], quad[1]), glm::max(quad[2], quad[3]));
		        const glm::ivec2 first(static_cast<int>(std::floor(least.x / k_TileMetres)),
		                               static_cast<int>(std::floor(least.y / k_TileMetres)));
		        const glm::ivec2 last(static_cast<int>(std::floor(most.x / k_TileMetres)),
		                              static_cast<int>(std::floor(most.y / k_TileMetres)));
		        for (int x = std::max(first.x, 0); x <= std::min(last.x, _tilesASide - 1); ++x)
		        {
			        for (int z = std::max(first.y, 0); z <= std::min(last.y, _tilesASide - 1); ++z)
			        {
				        const auto at = TileIndex(x, z, _tilesASide);
				        if (tiles[at])
				        {
					        _built[at].push_back({quad[0], quad[1], quad[2]});
					        _built[at].push_back({quad[0], quad[2], quad[3]});
				        }
			        }
		        }
	        });
}

void LandHabitat::BuildRects(const std::vector<Made>& rects)
{
	const auto start = std::chrono::steady_clock::now();
	const auto sources = _ground->Sources();
	const TileReads reads {
	    .ground = [&sources](glm::vec2 point) { return GroundAt(sources, point); },
	    .slopeByte = [&sources](glm::vec2 point) { return SlopeByteOfCosine(ground::NormalAt(sources, point).y); },
	};
	// each rectangle in strips of rows, one a job; the footprints and fields of the tiles about the strip, read before
	struct Job
	{
		glm::ivec2 least;
		glm::ivec2 most;
		std::vector<Triangle> built;
		std::vector<PathSegment> paths;
		std::vector<Triangle> sparse;
	};
	std::vector<Job> jobs;
	for (const auto& rect : rects)
	{
		const int rows = rect.most.x - rect.least.x + 1;
		const int strip = rows > k_TileTexels ? k_TileTexels : (rects.size() == 1 ? k_StripRows : rows);
		for (int x = rect.least.x; x <= rect.most.x; x += strip)
		{
			Job job {.least = {x, rect.least.y},
			         .most = {std::min(rect.most.x, x + strip - 1), rect.most.y},
			         .built = {},
			         .paths = {},
			         .sparse = {}};
			const glm::ivec2 tileLeast = glm::max(glm::ivec2(0), (job.least / k_TileTexels) - 1);
			const glm::ivec2 tileMost = glm::min(glm::ivec2(_tilesASide - 1), (job.most / k_TileTexels) + 1);
			for (int tx = tileLeast.x; tx <= tileMost.x; ++tx)
			{
				for (int tz = tileLeast.y; tz <= tileMost.y; ++tz)
				{
					const auto& over = _built[TileIndex(tx, tz, _tilesASide)];
					job.built.insert(job.built.end(), over.begin(), over.end());
					const auto& paths = _paths[TileIndex(tx, tz, _tilesASide)];
					job.paths.insert(job.paths.end(), paths.begin(), paths.end());
					const auto& sparse = _sparse[TileIndex(tx, tz, _tilesASide)];
					job.sparse.insert(job.sparse.end(), sparse.begin(), sparse.end());
				}
			}
			jobs.push_back(std::move(job));
		}
	}
	// (each job writes its own texels alone; they read the land, never change it)
	_pool->ForEach(jobs.size(), [&](size_t index, size_t /*lane*/) {
		const auto& job = jobs[index];
		Over over {.built = job.built,
		           .paths = job.paths,
		           .fertility = std::nullopt,
		           .vegetation = std::nullopt,
		           .sparse = job.sparse};
		if (const auto* fertility = _paint.Channel("FERT"); fertility != nullptr)
		{
			over.fertility = PaintedPlane {.plane = fertility->plane, .feather = _fertilityFeather};
		}
		if (const auto* vegetation = _paint.Channel("NOVG"); vegetation != nullptr)
		{
			over.vegetation = PaintedPlane {.plane = vegetation->plane, .feather = _vegetationFeather};
		}
		BuildRect(_map, job.least, job.most, reads, over);
	});
	_tilesMade += rects.size();
	_tilesMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

std::pair<size_t, uint32_t> LandHabitat::FootpathsNow()
{
	if (!Locator::entitiesRegistry::has_value())
	{
		return {0, 0};
	}
	size_t count = 0;
	uint32_t newest = 0;
	Locator::entitiesRegistry::value().Each<const ecs::components::Footpath>([&](const ecs::components::Footpath& footpath) {
		++count;
		newest = std::max(newest, footpath.creationStamp);
	});
	return {count, newest};
}

std::vector<glm::ivec2> LandHabitat::ReadPaths()
{
	// each footpath's links, node to node (the paths a Living walks), at full strength and the default width; a tile
	// takes those whose box, padded by the most a path reaches (half its width and the mask's reach), meets it
	std::vector<std::vector<PathSegment>> paths(_paths.size());
	size_t count = 0;
	if (Locator::entitiesRegistry::has_value())
	{
		Locator::entitiesRegistry::value().Each<const ecs::components::Footpath>(
		    [&](const ecs::components::Footpath& footpath) {
			    for (size_t i = 0; i + 1 < footpath.nodes.size(); ++i)
			    {
				    const PathSegment segment {.a = {footpath.nodes[i].position.x, footpath.nodes[i].position.z},
				                               .b = {footpath.nodes[i + 1].position.x, footpath.nodes[i + 1].position.z},
				                               .width = k_PathWidth,
				                               .strength = 1.0f};
				    const float pad = (0.5f * segment.width) + k_BuiltReach;
				    const auto least = glm::min(segment.a, segment.b) - pad;
				    const auto most = glm::max(segment.a, segment.b) + pad;
				    for (int x = std::max(0, static_cast<int>(std::floor(least.x / k_TileMetres)));
				         x <= std::min(_tilesASide - 1, static_cast<int>(std::floor(most.x / k_TileMetres))); ++x)
				    {
					    for (int z = std::max(0, static_cast<int>(std::floor(least.y / k_TileMetres)));
					         z <= std::min(_tilesASide - 1, static_cast<int>(std::floor(most.y / k_TileMetres))); ++z)
					    {
						    paths[TileIndex(x, z, _tilesASide)].push_back(segment);
					    }
				    }
				    ++count;
			    }
		    });
	}
	std::vector<glm::ivec2> changed;
	for (int x = 0; x < _tilesASide; ++x)
	{
		for (int z = 0; z < _tilesASide; ++z)
		{
			const auto at = TileIndex(x, z, _tilesASide);
			if (paths[at] != _paths[at])
			{
				changed.emplace_back(x, z);
			}
		}
	}
	_paths = std::move(paths);
	_pathsCount = count;
	return changed;
}

std::vector<LandHabitat::Made> LandHabitat::Update()
{
	auto made = Remake();
	// a new land's whole map stands for every rectangle before it
	if (made.size() == 1 && made.front().least == glm::ivec2(0) && made.front().most == glm::ivec2(_map.side - 1))
	{
		_pending.clear();
	}
	_pending.insert(_pending.end(), made.begin(), made.end());
	return made;
}

void LandHabitat::EnsureMade(const std::function<void()>& between)
{
	if (!Locator::terrainSystem::has_value() || !Locator::landMaps::has_value())
	{
		return;
	}
	const auto& maps = Locator::landMaps::value().Maps();
	if (maps.side > 0 && (_madeFrom != &maps || _ground == nullptr))
	{
		// a new land's whole map, in place of anything made before
		MakeForLand(between);
		_pending = {Made {.least = glm::ivec2(0), .most = glm::ivec2(_map.side - 1)}};
	}
}

std::vector<LandHabitat::Made> LandHabitat::TakeMade()
{
	return std::exchange(_pending, {});
}

std::vector<LandHabitat::Made> LandHabitat::Remake()
{
	if (!Locator::terrainSystem::has_value() || !Locator::landMaps::has_value())
	{
		return {};
	}
	const auto& maps = Locator::landMaps::value().Maps();
	if (maps.side <= 0)
	{
		return {};
	}
	if (_madeFrom != &maps || _ground == nullptr)
	{
		MakeForLand();
		return {Made {.least = glm::ivec2(0), .most = glm::ivec2(_map.side - 1)}};
	}
	// nothing marked and no altitude set since the last look: nothing to read
	const auto& island = Locator::terrainSystem::value();
	const auto marks = island.BlocksMarkedCount();
	const auto heights = island.HeightMapVersion();
	const auto footpaths = FootpathsNow();
	if (marks == _marksSeen && heights == _heightsSeen && footpaths == _footpathsSeen)
	{
		return {};
	}
	_marksSeen = marks;
	_heightsSeen = heights;
	// the tiles whose paths changed (a footpath made or taken away), then those whose blocks moved
	std::vector<glm::ivec2> moved;
	if (footpaths != _footpathsSeen)
	{
		_footpathsSeen = footpaths;
		moved = ReadPaths();
	}
	for (int x = 0; x < _tilesASide; ++x)
	{
		for (int z = 0; z < _tilesASide; ++z)
		{
			const auto at = TileIndex(x, z, _tilesASide);
			if (_blockOf[at] < 0)
			{
				continue;
			}
			const auto prints = island.BlockRevision({x, z});
			const auto cellsRevision = island.BlockCellsRevision(static_cast<size_t>(_blockOf[at]));
			if (prints != _printsSeen[at] || cellsRevision != _cellsSeen[at])
			{
				_printsSeen[at] = prints;
				_cellsSeen[at] = cellsRevision;
				if (std::ranges::find(moved, glm::ivec2(x, z)) == moved.end())
				{
					moved.emplace_back(x, z);
				}
			}
		}
	}
	if (moved.empty())
	{
		return {};
	}
	// the moved tiles' footprints and fields read again; each one made again with the border of its neighbours that
	// its blur and its mask reach
	std::vector<bool> read(_built.size(), false);
	std::vector<Made> rects;
	for (const auto& tile : moved)
	{
		read[TileIndex(tile.x, tile.y, _tilesASide)] = true;
		rects.push_back(
		    {.least = glm::max(glm::ivec2(0), (tile * k_TileTexels) - k_RemakeBorder),
		     .most = glm::min(glm::ivec2(_map.side - 1), (tile * k_TileTexels) + (k_TileTexels - 1) + k_RemakeBorder)});
	}
	ReadBuilt(read);
	BuildRects(rects);
	return rects;
}
