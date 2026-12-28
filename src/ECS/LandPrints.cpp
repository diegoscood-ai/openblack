/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LandPrints.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <span>
#include <unordered_set>
#include <utility>

#include <entt/core/hashed_string.hpp>
#include <glm/mat4x4.hpp>

#include "3D/AffineMatrix.h"
#include "3D/L3DMesh.h"
#include "3D/LandBlock.h"
#include "3D/LandIslandInterface.h"
#include "3D/ObjectMatrix.h"
#include "3D/PickMask.h"
#include "3D/SnowCover.h"
#include "ECS/Abodes.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Alpha.h"
#include "ECS/Components/AnimatedStatic.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/Feature.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/Fixed.h"
#include "ECS/Components/Flowers.h"
#include "ECS/Components/Forest.h"
#include "ECS/Components/GroundPrint.h"
#include "ECS/Components/Hand.h"
#include "ECS/Components/MagicTree.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Mobile.h"
#include "ECS/Components/NotDrawn.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/Stream.h"
#include "ECS/Components/Temple.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/Villager.h"
#include "ECS/Components/WorshipSite.h"
#include "ECS/LandFootprintRules.h"
#include "ECS/LandPrintMarks.h"
#include "ECS/MapCells.h"
#include "ECS/MobileDrawing.h"
#include "ECS/ObjectPlacement.h"
#include "ECS/Registry.h"
#include "ECS/Systems/SnowSystemInterface.h"
#include "FileSystem/FileSystemInterface.h"
#include "Locator.h"
#include "Resources/ResourcesInterface.h"

namespace openblack::ecs::land_prints
{
namespace
{
using namespace components;

constexpr int32_t k_CellsPerBlock = 16;
constexpr int32_t k_Margin = 4;
/// the original's maps' last cell
constexpr int32_t k_LastCell = 511;

std::array<float, 12> Rows(const glm::mat4& m)
{
	// right, up, forward and position: the matrix's columns
	return {m[0][0], m[0][1], m[0][2], m[1][0], m[1][1], m[1][2], m[2][0], m[2][1], m[2][2], m[3][0], m[3][1], m[3][2]};
}

// The classes the original bakes a static shadow for (set as their 3D object is made), without the ones that turn it
// off, and not for a building not built yet. A thing that shows only as a print is never reached by the original's map
// walk: it bakes neither its shadow nor its own footprint
bool CastsShadow(const Registry& registry, entt::entity entity)
{
	if (registry.AllOf<GroundPrint>(entity))
	{
		return false;
	}
	// (the citadel's heart and its worship sites are Fixed classes too, citadel parts)
	const bool shadowClass =
	    registry.AnyOf<Tree, Abode, Feature, BigForest, Fixed, MobileStatic, MobileObject, CitadelHeart, WorshipSite>(entity);
	const bool noShadowClass =
	    registry.AnyOf<Pot, DeadTree, Field, Villager, Creature, Hand, Alpha, AnimatedStatic, Flowers, TempleInteriorPart>(
	        entity);
	return shadowClass && !noShadowClass && abodes::CastsShadowOnTexture(entity);
}

// The texture's 64 x 64 alpha a primitive draws with: the mesh's own skin's, else the pack's texture of that id; none
// untextured
const uint8_t* AlphaOf(const graphics::L3DMesh& mesh, uint32_t skin)
{
	if (const auto* map = mesh.GetShadowAlphaMap(skin); map != nullptr)
	{
		return map->data();
	}
	const auto& masks = Locator::resources::value().GetPickMasks();
	if (mesh.GetSkins().contains(skin) || !masks.Contains(skin))
	{
		return nullptr;
	}
	return masks.Handle(skin)->cells.data();
}

std::vector<std::array<uint16_t, 3>> TrianglesOf(std::span<const uint16_t> indices, std::pair<uint32_t, uint32_t> range)
{
	std::vector<std::array<uint16_t, 3>> out;
	const auto end = std::min<size_t>(indices.size(), size_t {range.first} + range.second);
	for (size_t i = range.first; i + 2 < end; i += 3)
	{
		out.push_back({indices[i], indices[i + 1], indices[i + 2]});
	}
	return out;
}

void AddShadowParts(BlockSources& out, block_texture::BakeObject& object, const graphics::L3DMesh& mesh, const glm::mat4& model)
{
	auto& parts = out.parts.emplace_back();
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		// every sub-mesh but the physics ones and those with a status, whatever its level of detail
		const auto flags = subMesh->GetFlags();
		if (subMesh->IsPhysics() || flags.status != 0)
		{
			continue;
		}
		// (the mesh's own positions: it outlives the bake)
		const auto& positions = subMesh->GetSkinLocalPositions();
		const auto& primitives = subMesh->GetPrimitives();
		const auto& ranges = subMesh->GetCollisionRanges();
		std::span<const block_texture::BoneRun> runs;
		std::span<const std::array<float, 12>> bones;
		if (flags.hasBones && mesh.IsBoned())
		{
			auto& boneRows = out.bones.emplace_back();
			for (const auto& bone : mesh.GetBoneMatrices())
			{
				boneRows.push_back(Rows(model * bone));
			}
			auto& boneRuns = out.runs.emplace_back();
			for (const auto bone : subMesh->GetSkinBones())
			{
				if (boneRuns.empty() || boneRuns.back().bone != bone)
				{
					boneRuns.push_back({.count = 0, .bone = bone});
				}
				++boneRuns.back().count;
			}
			runs = boneRuns;
			bones = boneRows;
		}
		for (size_t p = 0; p < primitives.size() && p < ranges.size(); ++p)
		{
			const auto& triangles = out.triangles.emplace_back(TrianglesOf(subMesh->GetCollisionIndices(), ranges[p]));
			parts.push_back({.vertices = positions,
			                 .triangles = triangles,
			                 .doubleSided = primitives[p].twoSided,
			                 .runs = runs,
			                 .bones = bones});
		}
	}
	object.shadow = parts;
}

void AddAlphaParts(BlockSources& out, block_texture::BakeObject& object, const graphics::L3DMesh& mesh)
{
	auto& parts = out.alphaParts.emplace_back();
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		// the first level of detail's drawn sub-meshes; a skinned one draws none
		const auto flags = subMesh->GetFlags();
		if ((flags.lodMask & 1) != 1 || subMesh->IsPhysics() || flags.hasBones)
		{
			continue;
		}
		// (the mesh's own positions: it outlives the bake)
		const auto& positions = subMesh->GetSkinLocalPositions();
		// (the box of the same positions, for every part of the sub-mesh)
		const auto box = block_texture::BoxOf(positions);
		const auto& primitives = subMesh->GetPrimitives();
		const auto& ranges = subMesh->GetCollisionRanges();
		for (size_t p = 0; p < primitives.size() && p < ranges.size(); ++p)
		{
			const auto* alpha = AlphaOf(mesh, primitives[p].skinID);
			if (alpha == nullptr)
			{
				continue;
			}
			const auto& triangles = out.triangles.emplace_back(TrianglesOf(subMesh->GetCollisionIndices(), ranges[p]));
			parts.push_back({.positions = positions,
			                 .uvs = subMesh->GetCollisionUVs(),
			                 .triangles = triangles,
			                 .alpha = std::span(alpha, 64 * 64),
			                 .box = box});
		}
	}
	object.alphaShadow = parts;
}

// The footprint of a mesh of the game's meshes, as the bake prints it
std::optional<FootprintShape> FootprintOfMesh(entt::id_type id)
{
	const auto& meshes = Locator::resources::value().GetMeshes();
	if (!meshes.Contains(id) || meshes.Handle(id)->GetFootprints().empty())
	{
		return std::nullopt;
	}
	const auto& footprint = meshes.Handle(id)->GetFootprints()[0];
	return FootprintShape {.picture = footprint.Picture(), .corners = footprint.corners};
}

// The land's own prints from the game as it is now (LandPrintsOf of its things and streams)
std::vector<block_texture::LandPrint> LandPrintsNow(const Registry& registry)
{
	return LandPrintsOf(GroundPrintThings(registry), StreamPrintThings(registry), &FootprintOfMesh,
	                    FootprintOfMesh(entt::hashed_string("river2").value()),
	                    FootprintOfMesh(entt::hashed_string("river").value()));
}
// The snow lying on the land, when there is some: its depths, the noise its edges are ragged by (snowmap.raw) and the
// whites made from the noise, 14 or 15 a nibble, as the snow cover makes them
void AddSnow(BlockSources& out, BakeSourcesCache* cache)
{
	if (!Locator::snowSystem::has_value() || !Locator::snowSystem::value().HasSnow())
	{
		return;
	}
	auto& fileSystem = Locator::filesystem::value();
	const auto& noise =
	    resources::LoadOptionalBlob(Locator::resources::value().GetBlobs(),
	                                fileSystem.GetPath<filesystem::Path::WeatherSystem>() / "snowmap.raw", "snow's noise");
	constexpr size_t k_NoiseTexels = 256 * 256;
	if (noise.size() < k_NoiseTexels)
	{
		return;
	}
	// (the whites depend on the noise alone, the game's own file, which no land changes: with a cache, made once for
	// it, the cache made anew with each land)
	auto& whites = cache != nullptr ? cache->whites : out.whites;
	if (cache == nullptr || whites.size() != k_NoiseTexels)
	{
		whites.resize(k_NoiseTexels);
		for (size_t i = 0; i < k_NoiseTexels; ++i)
		{
			whites[i] = snow_cover::LandWhite(noise[i]);
		}
	}
	out.snow = std::make_unique<block_texture::SnowLayer>(block_texture::SnowLayer {
	    .depths = Locator::snowSystem::value().GetDepths(), .noise = std::span(noise).first(k_NoiseTexels), .whites = whites});
}
} // namespace

std::vector<land_footprints::GroundPrintThing> GroundPrintThings(const Registry& registry)
{
	std::vector<land_footprints::GroundPrintThing> things;
	registry.Each<const GroundPrint, const Mesh>([&things](const GroundPrint& print, const Mesh& mesh) {
		things.push_back({.mesh = mesh.id, .placement = print.placement, .made = print.made, .printed = print.printed});
	});
	return things;
}

std::vector<StreamPrintThing> StreamPrintThings(const Registry& registry)
{
	std::vector<StreamPrintThing> streams;
	registry.Each<const StreamFootprint, const Transform>(
	    [&](entt::entity entity, const StreamFootprint& stream, const Transform& /*transform*/) {
		    streams.push_back(
		        {.sequence = stream.sequence, .channel = stream.channel, .model = object_placement::Cells(registry, entity)});
	    },
	    entt::exclude<Unavailable>);
	return streams;
}

std::vector<block_texture::LandPrint> LandPrintsOf(std::span<const land_footprints::GroundPrintThing> things,
                                                   std::span<const StreamPrintThing> streams, const FootprintOf& footprintOf,
                                                   std::optional<FootprintShape> bed, std::optional<FootprintShape> channel)
{
	std::vector<block_texture::LandPrint> prints;
	// the prints of the things that show only as prints, as the land keeps them: the newest first, each mixing its
	// colour into the land. They are made after the land's rivers, so they come before them
	for (const auto index : land_footprints::GroundPrintOrder(things))
	{
		const auto& thing = things[index];
		const auto footprint = footprintOf(thing.mesh);
		if (!footprint.has_value())
		{
			continue;
		}
		prints.push_back({
		    .picture = footprint->picture,
		    .placement = thing.placement,
		    .mode = block_texture::PrintMode::Colour,
		    .strength = 0x100,
		    .box = land_footprints::GroundPrintBox(footprint->corners, thing.placement),
		});
	}
	// the river beds and their channels, as the land keeps its own footprints: the newest first (each segment's channel
	// went in before its bed); a channel lowers the land's alpha
	std::vector<std::pair<uint32_t, block_texture::LandPrint>> ordered;
	for (const auto& stream : streams)
	{
		const auto& footprint = stream.channel ? channel : bed;
		if (!footprint.has_value())
		{
			continue;
		}
		glm::vec4 box {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
		               std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
		for (const auto& corner : footprint->corners)
		{
			const auto world = stream.model * glm::vec4(corner.x, 0.0f, corner.y, 1.0f);
			box = {std::min(box.x, world.x), std::min(box.y, world.z), std::max(box.z, world.x), std::max(box.w, world.z)};
		}
		ordered.emplace_back(stream.sequence,
		                     block_texture::LandPrint {
		                         .picture = footprint->picture,
		                         .placement = Rows(stream.model),
		                         .mode = stream.channel ? block_texture::PrintMode::Alpha : block_texture::PrintMode::Colour,
		                         .strength = 0x100,
		                         .box = box,
		                     });
	}
	std::ranges::sort(ordered, std::greater {}, &std::pair<uint32_t, block_texture::LandPrint>::first);
	for (auto& [sequence, print] : ordered)
	{
		prints.push_back(print);
	}
	return prints;
}

bool RefreshBakeSources(BakeSourcesCache& cache)
{
	if (!Locator::entitiesRegistry::has_value() || !Locator::resources::has_value())
	{
		return false;
	}
	const auto& registry = Locator::entitiesRegistry::value();
	return RefreshLandPrints(cache, GroundPrintThings(registry), StreamPrintThings(registry), &FootprintOfMesh,
	                         FootprintOfMesh(entt::hashed_string("river2").value()),
	                         FootprintOfMesh(entt::hashed_string("river").value()));
}

bool RefreshLandPrints(BakeSourcesCache& cache, std::vector<land_footprints::GroundPrintThing> things,
                       std::vector<StreamPrintThing> streams, const FootprintOf& footprintOf, std::optional<FootprintShape> bed,
                       std::optional<FootprintShape> channel)
{
	if (cache.made && things == cache.things && streams == cache.streams)
	{
		return false;
	}
	cache.prints = LandPrintsOf(things, streams, footprintOf, bed, channel);
	cache.things = std::move(things);
	cache.streams = std::move(streams);
	cache.made = true;
	return true;
}

void MakeGroundPrint(entt::entity thing)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* mesh = registry.TryGet<const Mesh>(thing);
	const auto* transform = registry.TryGet<const Transform>(thing);
	if (mesh == nullptr || transform == nullptr)
	{
		return;
	}
	const auto things = GroundPrintThings(registry);
	uint32_t made = 0;
	for (const auto& other : things)
	{
		made = std::max(made, other.made + 1);
	}
	const auto placement = land_footprints::GroundPrintPlacement(transform->position);
	const bool printed = land_footprints::IsNewGroundPrint(things, mesh->id, placement);
	registry.AssignOrReplace<GroundPrint>(thing, GroundPrint {.placement = placement, .made = made, .printed = printed});
	// its model is not drawn
	registry.AssignOrReplace<NotDrawn>(thing);
	if (!printed || !Locator::terrainSystem::has_value() || !Locator::resources::has_value())
	{
		return;
	}
	// the land marks out of date the blocks the print's box reaches
	const auto& meshes = Locator::resources::value().GetMeshes();
	std::span<const glm::vec2> corners;
	if (meshes.Contains(mesh->id) && !meshes.Handle(mesh->id)->GetFootprints().empty())
	{
		corners = meshes.Handle(mesh->id)->GetFootprints()[0].corners;
	}
	const auto [low, high] = land_footprints::GroundPrintBlocks(land_footprints::GroundPrintBox(corners, placement));
	Locator::terrainSystem::value().MarkBlocksChanged(low, high);
}

CellRange CellsOverBlock(glm::uvec2 block, int32_t lastCell)
{
	const int32_t first = static_cast<int32_t>(block.x) * k_CellsPerBlock - k_Margin;
	const int32_t firstZ = static_cast<int32_t>(block.y) * k_CellsPerBlock - k_Margin;
	return {
	    .first = {std::max(first, 0), std::max(firstZ, 0)},
	    .last = {std::min(first + k_CellsPerBlock + 2 * k_Margin, lastCell),
	             std::min(firstZ + k_CellsPerBlock + 2 * k_Margin, lastCell)},
	};
}

std::vector<entt::entity> ObjectsOverBlock(glm::uvec2 block)
{
	const auto& registry = Locator::entitiesRegistry::value();
	// (the land's last cell: 511 on the original's maps)
	const int32_t lastCell =
	    Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetCellsPerSide() - 1 : k_LastCell;
	const auto cells = CellsOverBlock(block, lastCell);
	std::vector<entt::entity> objects;
	std::unordered_set<entt::entity> reached;
	const auto reach = [&](entt::entity object) {
		if (map_cells::IsReadable(object) && reached.insert(object).second)
		{
			objects.push_back(object);
		}
	};
	for (int32_t x = cells.first.x; x <= cells.last.x; ++x)
	{
		for (int32_t z = cells.first.y; z <= cells.last.y; ++z)
		{
			const glm::ivec2 cell {x, z};
			for (auto object = map_cells::FirstFixed(cell); object != entt::null; object = map_cells::GetMapChild(object, cell))
			{
				// an unavailable object ends the cell's fixed list
				if (registry.AllOf<Unavailable>(object))
				{
					break;
				}
				reach(object);
			}
			for (auto object = map_cells::FirstMobile(cell); object != entt::null;
			     object = map_cells::GetMapChild(object, cell))
			{
				reach(object);
			}
		}
	}
	return objects;
}

bool IsVegetation(const Registry& registry, entt::entity entity)
{
	return registry.AnyOf<Tree, DeadTree, FelledTree, MagicTree, BigForest>(entity);
}

namespace
{
/// The river beds' footprints: each bed segment's triangles on the ground and its box (min x, min z, max x, max z)
/// The river beds' (river2's footprint) or the channels' (river's: the water) triangles, each stream segment's with its
/// box (x0, z0, x1, z1)
/// Which part of a stream segment's print: its whole quad, the bed as the land shows it (river2's picture where its alpha
/// is not 0) or the water (river's picture where it lowers the land's alpha: below 15)
enum class RiverPart : uint8_t
{
	Quad,
	Bed,
	Water,
};

std::vector<std::pair<glm::vec4, std::vector<glm::vec2>>> RiverPrints(const Registry& registry, bool channels,
                                                                      RiverPart part = RiverPart::Quad)
{
	std::vector<std::pair<glm::vec4, std::vector<glm::vec2>>> beds;
	if (!Locator::resources::has_value())
	{
		return beds;
	}
	const auto& meshes = Locator::resources::value().GetMeshes();
	const entt::id_type id = entt::hashed_string(channels ? "river" : "river2").value();
	if (!meshes.Contains(id) || meshes.Handle(id)->GetFootprints().empty())
	{
		return beds;
	}
	const auto& footprint = meshes.Handle(id)->GetFootprints()[0];
	// the quad's own triangles, or the picture's runs of the part (land_footprints::PictureRuns), on the mesh
	std::vector<glm::vec2> corners = footprint.corners;
	if (part != RiverPart::Quad)
	{
		corners.clear();
		if (!footprint.triangles.empty())
		{
			const auto& first = footprint.triangles.front();
			const auto kept = part == RiverPart::Bed ? std::function<bool(uint8_t)>([](uint8_t alpha) { return alpha != 0; })
			                                         : std::function<bool(uint8_t)>([](uint8_t alpha) { return alpha < 15; });
			corners = land_footprints::PictureRuns(footprint.width, footprint.height, footprint.pixels,
			                                       std::span<const glm::vec2, 3>(first.corners),
			                                       std::span<const glm::vec2, 3>(first.texels), kept);
		}
	}
	registry.Each<const StreamFootprint, const Transform>(
	    [&](entt::entity entity, const StreamFootprint& stream, const Transform& /*transform*/) {
		    if (stream.channel != channels)
		    {
			    return;
		    }
		    const auto placement = Rows(object_placement::Cells(registry, entity));
		    std::vector<glm::vec2> points;
		    glm::vec4 box {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
		                   std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
		    for (const auto& corner : std::span(corners).first(corners.size() - (corners.size() % 3)))
		    {
			    const auto point = land_footprints::GroundPrintPoint(corner, placement);
			    points.push_back(point);
			    box = {std::min(box.x, point.x), std::min(box.y, point.y), std::max(box.z, point.x), std::max(box.w, point.y)};
		    }
		    beds.emplace_back(box, std::move(points));
	    },
	    entt::exclude<Unavailable>);
	return beds;
}

/// A block's square on the ground (x0, z0, x1, z1)
glm::vec4 BlockSquare(glm::uvec2 block)
{
	constexpr float k_BlockSize = 160.0f;
	return {static_cast<float>(block.x) * k_BlockSize, static_cast<float>(block.y) * k_BlockSize,
	        static_cast<float>(block.x + 1) * k_BlockSize, static_cast<float>(block.y + 1) * k_BlockSize};
}

std::vector<std::pair<glm::vec4, std::vector<glm::vec2>>> RiverBeds(const Registry& registry)
{
	return RiverPrints(registry, false);
}
} // namespace

std::vector<glm::vec2> RiverBedTriangles()
{
	std::vector<glm::vec2> triangles;
	if (!Locator::entitiesRegistry::has_value())
	{
		return triangles;
	}
	for (const auto& [box, points] : RiverBeds(Locator::entitiesRegistry::value()))
	{
		triangles.insert(triangles.end(), points.begin(), points.end());
	}
	return triangles;
}

uint64_t RiverBedsToken()
{
	uint64_t token = 0;
	if (!Locator::entitiesRegistry::has_value())
	{
		return token;
	}
	// (through the const registry: a land with no streams gains no storage of them)
	std::as_const(Locator::entitiesRegistry::value())
	    .Each<const StreamFootprint>(
	        [&token](entt::entity /*entity*/, const StreamFootprint& stream) {
		        token = (token * 0x100000001B3ULL) ^ (stream.sequence + (stream.channel ? 0x80000000ULL : 0ULL));
	        },
	        entt::exclude<Unavailable>);
	return token;
}

namespace
{
/// The footprints' owners over a block, the land's prints and river beds given, so a reader of many
/// blocks reads those once
/// A footprint's triangles on the ground through a placement (three corners a triangle)
std::vector<glm::vec2> PlacedTriangles(std::span<const glm::vec2> corners, const std::array<float, 12>& placement)
{
	std::vector<glm::vec2> points;
	for (const auto& corner : corners.first(corners.size() - (corners.size() % 3)))
	{
		points.push_back(land_footprints::GroundPrintPoint(corner, placement));
	}
	return points;
}

std::vector<FootprintOwner> OwnersOver(glm::uvec2 block, const PrintSources& sources)
{
	std::vector<FootprintOwner> owners;
	const auto& registry = Locator::entitiesRegistry::value();
	const auto& meshes = Locator::resources::value().GetMeshes();
	const auto triangles = [](std::span<const glm::vec2> corners, const std::array<float, 12>& placement) {
		return PlacedTriangles(corners, placement);
	};
	// the objects whose footprint the prints step prints: their mesh carries one, and they cast a shadow or ask
	for (const auto entity : ObjectsOverBlock(block))
	{
		const auto* mesh = registry.TryGet<const Mesh>(entity);
		if (mesh == nullptr || !registry.AllOf<Transform>(entity) || !meshes.Contains(mesh->id))
		{
			continue;
		}
		const auto& model3d = *meshes.Handle(mesh->id);
		const bool vegetation = IsVegetation(registry, entity);
		if (!land_footprints::KeepsPlantsOff(
		        model3d.PrintsFootprint(), CastsShadow(registry, entity) || land_print_marks::HasFootprintBit(registry, entity),
		        vegetation))
		{
			continue;
		}
		const char* kind = registry.AllOf<Temple>(entity)    ? "temple"
		                   : registry.AllOf<Abode>(entity)   ? "abode"
		                   : registry.AllOf<Field>(entity)   ? "field"
		                   : registry.AllOf<Feature>(entity) ? "feature"
		                                                     : "object";
		owners.push_back({.what = std::string(kind) + " " + model3d.GetDebugName(),
		                  .triangles = triangles(model3d.GetFootprints()[0].corners, Rows(DrawnBodyModel(registry, entity)))});
	}
	// the land's prints whose triangles meet the block, in the order they were made
	if (const auto found = sources.printedByBlock.find((block.x << 16U) | block.y); found != sources.printedByBlock.end())
	{
		for (const auto index : found->second)
		{
			owners.push_back({.what = sources.printedNames[index], .triangles = sources.printed[index]});
		}
	}
	// the river beds over the block: no plant on a bed, as on a field
	const auto square = BlockSquare(block);
	for (const auto& [box, points] : sources.beds)
	{
		if (box.x <= square.z && box.z >= square.x && box.y <= square.w && box.w >= square.y)
		{
			owners.push_back({.what = "river bed", .triangles = points});
		}
	}
	return owners;
}
} // namespace

std::vector<BlockPrints> PrintsAndBanksOver(std::span<const glm::uvec2> blocks)
{
	PrintSources sources;
	RefreshPrintSources(sources);
	return PrintsAndBanksOver(blocks, sources);
}

void RefreshPrintSources(PrintSources& sources)
{
	if (!Locator::entitiesRegistry::has_value() || !Locator::resources::has_value())
	{
		sources = {};
		return;
	}
	const auto& registry = Locator::entitiesRegistry::value();
	// the prints indexed by block again only as they changed: those the land took, in the order they were made
	if (auto things = GroundPrintThings(registry); !sources.indexed || things != sources.things)
	{
		sources.indexed = true;
		++sources.indexes;
		sources.things = std::move(things);
		std::vector<const land_footprints::GroundPrintThing*> order;
		for (const auto& thing : sources.things)
		{
			order.push_back(&thing);
		}
		std::ranges::stable_sort(order, {}, &land_footprints::GroundPrintThing::made);
		const auto& meshes = Locator::resources::value().GetMeshes();
		sources.printedNames.clear();
		sources.printed.clear();
		for (const auto* thing : order)
		{
			if (thing->printed && meshes.Contains(thing->mesh) && !meshes.Handle(thing->mesh)->GetFootprints().empty())
			{
				const auto& model3d = *meshes.Handle(thing->mesh);
				sources.printedNames.push_back("print " + model3d.GetDebugName());
				sources.printed.push_back(PlacedTriangles(model3d.GetFootprints()[0].corners, thing->placement));
			}
		}
		// (the land's last block each way, as its readers read them: LandBlock::k_Resolution cells a block)
		const int side = Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetCellsPerSide() : 0;
		const int cellsPerBlock = LandBlock::k_Resolution.x;
		sources.printedByBlock = PrintsByBlock(sources.printed, std::max(((side + cellsPerBlock - 1) / cellsPerBlock) - 1, 0));
	}
	if (const auto token = RiverBedsToken(); sources.riversToken != token)
	{
		sources.beds = RiverPrints(registry, false, RiverPart::Bed);
		sources.channels = RiverPrints(registry, true, RiverPart::Water);
		sources.riversToken = token;
	}
}

std::vector<BlockPrints> PrintsAndBanksOver(std::span<const glm::uvec2> blocks, const PrintSources& sources)
{
	std::vector<BlockPrints> out(blocks.size());
	if (!Locator::entitiesRegistry::has_value() || !Locator::resources::has_value())
	{
		return out;
	}
	const auto& channels = sources.channels;
	for (size_t i = 0; i < blocks.size(); ++i)
	{
		auto& [prints, banks, built, sparse] = out[i];
		for (const auto& owner : OwnersOver(blocks[i], sources))
		{
			prints.insert(prints.end(), owner.triangles.begin(), owner.triangles.end());
			if (owner.what != "river bed")
			{
				banks.insert(banks.end(), owner.triangles.begin(), owner.triangles.end());
				auto& kept = owner.what.starts_with("temple ") ? sparse : built;
				kept.insert(kept.end(), owner.triangles.begin(), owner.triangles.end());
			}
		}
		const auto square = BlockSquare(blocks[i]);
		for (const auto& [box, points] : channels)
		{
			if (box.x <= square.z && box.z >= square.x && box.y <= square.w && box.w >= square.y)
			{
				banks.insert(banks.end(), points.begin(), points.end());
			}
		}
	}
	return out;
}

std::unordered_map<uint32_t, std::vector<uint32_t>> PrintsByBlock(std::span<const std::vector<glm::vec2>> prints, int lastBlock)
{
	constexpr float k_BlockSize = 160.0f;
	std::unordered_map<uint32_t, std::vector<uint32_t>> byBlock;
	for (size_t index = 0; index < prints.size(); ++index)
	{
		const auto& points = prints[index];
		if (points.empty())
		{
			continue;
		}
		glm::vec2 low(std::numeric_limits<float>::max());
		glm::vec2 high(std::numeric_limits<float>::lowest());
		for (const auto& point : points)
		{
			low = glm::min(low, point);
			high = glm::max(high, point);
		}
		// (the blocks its bounds meet, as BlockSquare's edges meet: a print on an edge in both)
		const glm::ivec2 most(std::clamp(lastBlock, 0, 0xFFFF));
		const auto first = glm::clamp(glm::ivec2(glm::ceil(low / k_BlockSize)) - 1, glm::ivec2(0), most);
		const auto last = glm::clamp(glm::ivec2(glm::floor(high / k_BlockSize)), glm::ivec2(0), most);
		for (int x = first.x; x <= last.x; ++x)
		{
			for (int z = first.y; z <= last.y; ++z)
			{
				byBlock[(static_cast<uint32_t>(x) << 16U) | static_cast<uint32_t>(z)].push_back(static_cast<uint32_t>(index));
			}
		}
	}
	return byBlock;
}

std::vector<glm::vec2> RiverChannelTriangles()
{
	std::vector<glm::vec2> triangles;
	if (!Locator::entitiesRegistry::has_value())
	{
		return triangles;
	}
	for (const auto& [box, points] : RiverPrints(Locator::entitiesRegistry::value(), true, RiverPart::Water))
	{
		triangles.insert(triangles.end(), points.begin(), points.end());
	}
	return triangles;
}

BlockSources SourcesFor(glm::uvec2 block, bool lowResolution, BakeSourcesCache* cache)
{
	BlockSources out;
	const auto& registry = Locator::entitiesRegistry::value();
	const auto& meshes = Locator::resources::value().GetMeshes();
	for (const auto entity : ObjectsOverBlock(block))
	{
		const auto* mesh = registry.TryGet<const Mesh>(entity);
		if (mesh == nullptr || !registry.AllOf<Transform>(entity) || !meshes.Contains(mesh->id))
		{
			continue;
		}
		const bool casts = CastsShadow(registry, entity);
		const bool asks = land_print_marks::HasFootprintBit(registry, entity);
		if (!casts && !asks)
		{
			continue;
		}
		const auto& model3d = *meshes.Handle(mesh->id);
		const auto model = DrawnBodyModel(registry, entity);
		auto& object = out.objects.emplace_back();
		object.placement = Rows(model);
		object.castsShadow = casts;
		object.printsFootprint = asks;
		object.temple = registry.AllOf<Temple>(entity);
		if (model3d.PrintsFootprint())
		{
			object.footprint = model3d.GetFootprints()[0].Picture();
		}
		if (casts)
		{
			object.shadowFromAlpha = registry.AnyOf<Tree, BigForest>(entity);
			if (object.shadowFromAlpha)
			{
				AddAlphaParts(out, object, model3d);
			}
			else
			{
				AddShadowParts(out, object, model3d, model);
			}
		}
	}
	// the land's own prints: with a cache, those it keeps (RefreshBakeSources, once a frame before the frame's bakes);
	// else made now
	std::span<const block_texture::LandPrint> landPrints;
	if (cache != nullptr)
	{
		landPrints = cache->prints;
	}
	else
	{
		out.landPrints = LandPrintsNow(registry);
		landPrints = out.landPrints;
	}
	AddSnow(out, cache);
	out.sources = {.objects = out.objects, .landPrints = landPrints, .snow = out.snow.get(), .lowResolution = lowResolution};
	return out;
}

} // namespace openblack::ecs::land_prints
