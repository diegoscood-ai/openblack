/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <array>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include "3D/BlockBake.h"
#include "ECS/LandFootprintRules.h"

/// What the prints step of a land block's texture bakes, taken from the game: the objects over the block in the order
/// the game's map walk reaches them, each with its static shadow and its footprint, and the land's own footprints (the
/// river beds) (docs/wiki/world/terrain.md#the-prints-the-16th-step)
namespace openblack::ecs
{
class Registry;
}

namespace openblack::ecs::land_prints
{

/// The cells the prints step of the block at (x, z) reads, first and last each way, both included: from 4 before the
/// block to 4 past it (25 x 25), cut at 0 and at the land's last cell (`lastCell`, 511 on the original's maps)
struct CellRange
{
	glm::ivec2 first {0};
	glm::ivec2 last {0};
};
[[nodiscard]] CellRange CellsOverBlock(glm::uvec2 block, int32_t lastCell = 511);

/// The objects the prints step of the block at (x, z) reaches, each once, in its order: the cells of CellsOverBlock
/// (on the land's own last cell), x outer and z inner; in each cell the fixed list (cut at an unavailable object),
/// then the mobile list, each from its head
[[nodiscard]] std::vector<entt::entity> ObjectsOverBlock(glm::uvec2 block);

/// Everything a block's prints come from, with the storage the spans in `sources` point into
struct BlockSources
{
	block_texture::BakeSources sources;
	std::vector<block_texture::BakeObject> objects;
	std::vector<block_texture::LandPrint> landPrints;
	std::deque<std::vector<block_texture::ShadowPart>> parts;
	std::deque<std::vector<block_texture::TextureShadowPart>> alphaParts;
	std::deque<std::vector<std::array<uint16_t, 3>>> triangles;
	std::deque<std::vector<block_texture::BoneRun>> runs;
	std::deque<std::vector<std::array<float, 12>>> bones;
	/// The snow lying on the land, with the whites made from its noise; none without snow
	std::unique_ptr<block_texture::SnowLayer> snow;
	std::vector<uint8_t> whites;
};

/// A stream's print as the land keeps it: its order of making, whether it is its channel (else its bed), and where it
/// lies (object_placement::Cells)
struct StreamPrintThing
{
	uint32_t sequence {0};
	bool channel {false};
	glm::mat4 model {1.0f};

	bool operator==(const StreamPrintThing&) const = default;
};
/// The land's streams' prints, as the registry holds them (the available ones, in its order)
[[nodiscard]] std::vector<StreamPrintThing> StreamPrintThings(const Registry& registry);
/// A mesh's footprint as the bake prints it: its picture and the corners of its triangles on the mesh (x and z)
struct FootprintShape
{
	block_texture::PrintPicture picture;
	std::span<const glm::vec2> corners;
};
/// A mesh's footprint by its id, none for a mesh with none
using FootprintOf = std::function<std::optional<FootprintShape>(entt::id_type mesh)>;
/// The land's own prints in the order the bake prints them: the things that show only as prints (GroundPrintOrder,
/// the newest first, each with its mesh's footprint), then the streams' channels and beds, the newest first (each
/// segment's channel went in before its bed), from their meshes' footprints `bed` and `channel` (none to leave them out)
[[nodiscard]] std::vector<block_texture::LandPrint>
LandPrintsOf(std::span<const land_footprints::GroundPrintThing> things, std::span<const StreamPrintThing> streams,
             const FootprintOf& footprintOf, std::optional<FootprintShape> bed, std::optional<FootprintShape> channel);

/// What a block's bake takes from the whole land, kept from one block's bake to the next and made anew with each land:
/// the land's own prints, made again only when the things they come from changed (by value; RefreshBakeSources, once a
/// frame before its bakes), and the snow's whites, made once (from the game's own noise, which no land changes)
struct BakeSourcesCache
{
	std::vector<land_footprints::GroundPrintThing> things;
	std::vector<StreamPrintThing> streams;
	std::vector<block_texture::LandPrint> prints;
	bool made {false};
	std::vector<uint8_t> whites;
};
/// The cache's land prints up to date with the game as it is now (RefreshLandPrints of its ground prints and streams):
/// once a frame, before the frame's bakes, which share them; true when made again
bool RefreshBakeSources(BakeSourcesCache& cache);
/// The land's prints up to date with those things: LandPrintsOf of them, made again only when they changed; true when
/// made again
bool RefreshLandPrints(BakeSourcesCache& cache, std::vector<land_footprints::GroundPrintThing> things,
                       std::vector<StreamPrintThing> streams, const FootprintOf& footprintOf, std::optional<FootprintShape> bed,
                       std::optional<FootprintShape> channel);

/// The prints of the block at (x, z) from the game as it is now, the snow lying on it among them; with a cache kept by
/// the caller, the land's prints as the frame's RefreshBakeSources left them and the snow's whites from it (the same
/// prints in the same order, the same whites)
[[nodiscard]] BlockSources SourcesFor(glm::uvec2 block, bool lowResolution, BakeSourcesCache* cache = nullptr);

/// A block's footprints and its banks, each its own triangles on the ground (x and z, three corners a triangle)
struct BlockPrints
{
	/// the footprints the prints step prints from the objects over it (buildings, fields, features and the rest whose
	/// mesh carries a footprint), of the things that show only as prints (the land's list of prints), and the river beds
	/// over it (data\river2.l3d's footprint along each stream's segment, the width the land draws the river with), each
	/// through its placement, so a turned one keeps its shape
	std::vector<glm::vec2> prints;
	/// the same footprints but the river beds, with the streams' channels (their water, river's footprint) in their
	/// place: what keeps the plants that grow by the water's edge (a kind of near_fresh_water) off, so they may stand on
	/// a bed's strip beside the water but not in it
	std::vector<glm::vec2> banks;
	/// the footprints alone, with neither the river beds nor the streams' channels: what stands on the ground (the
	/// grass's building mask), but the temple's
	std::vector<glm::vec2> built;
	/// the temple's footprint, where the grass grows sparse rather than not at all (its courtyard)
	std::vector<glm::vec2> sparse;
};
/// The footprints and banks of each block at (x, z) from the game as it is now, the land's prints and streams read
/// once for them all. Read only, for the mods' plants, which keep off them (docs/wiki/sdk/plants.md)
[[nodiscard]] std::vector<BlockPrints> PrintsAndBanksOver(std::span<const glm::uvec2> blocks);
/// What the blocks' footprints are read from besides the objects over them: the land's prints, and its streams' beds
/// and channels on the ground, made again only as the streams change (their token), so a reader of many blocks over
/// many frames (the mods' plants) walks and cuts the streams once, not at each read
struct PrintSources
{
	/// the land's prints as last read, and of them those the land took (printed), in the order they were made: each one's
	/// name and triangles on the ground, and by a block's id (x << 16 | z) those whose triangles meet it (PrintsByBlock),
	/// made again only as the prints change, so a block's read takes its own prints alone (each print's triangles from
	/// its mesh's footprint, which is fixed once the game has started: data mods replace files only at start-up); and
	/// whether the index was made at all
	std::vector<land_footprints::GroundPrintThing> things;
	bool indexed {false};
	std::vector<std::string> printedNames;
	std::vector<std::vector<glm::vec2>> printed;
	std::unordered_map<uint32_t, std::vector<uint32_t>> printedByBlock;
	std::vector<std::pair<glm::vec4, std::vector<glm::vec2>>> beds;
	std::vector<std::pair<glm::vec4, std::vector<glm::vec2>>> channels;
	std::optional<uint64_t> riversToken;
	/// how many times the prints were indexed again (the frame stats tell a refresh that did from one that only
	/// compared)
	uint64_t indexes {0};
};
/// The sources up to date with the game as it is now: the prints read again (a walk of the prints alone) and indexed by
/// block again only when they changed, the streams' beds and channels only when RiverBedsToken moved
void RefreshPrintSources(PrintSources& sources);
/// Each print (its triangles on the ground, x and z) by the blocks its triangles' bounds meet (a block's id x << 16 | z,
/// 160 m a side), the blocks held within the land's, 0 to `lastBlock` each way (as its readers hold the blocks they read,
/// so a print off the land's edge is read with the edge's block): its index in each one's list, in the prints' order
[[nodiscard]] std::unordered_map<uint32_t, std::vector<uint32_t>> PrintsByBlock(std::span<const std::vector<glm::vec2>> prints,
                                                                                int lastBlock);
/// PrintsAndBanksOver from sources kept by the reader (RefreshPrintSources), the same footprints and banks
[[nodiscard]] std::vector<BlockPrints> PrintsAndBanksOver(std::span<const glm::uvec2> blocks, const PrintSources& sources);
/// Every stream channel's triangles on the ground (the water: river's footprint), x and z, three corners a triangle
[[nodiscard]] std::vector<glm::vec2> RiverChannelTriangles();
/// Every river bed's triangles on the ground (x and z, three corners a triangle), as BlockPrints::prints holds
/// them: the land's streams, which its script makes, for the plants' fresh water
[[nodiscard]] std::vector<glm::vec2> RiverBedTriangles();
/// A number that changes as the land's river beds do (their count and their order), so a reader keeping something
/// made from them knows to make it again
[[nodiscard]] uint64_t RiverBedsToken();
/// Whether an object is vegetation, whose footprint keeps no plant off (land_footprints::KeepsPlantsOff): a tree (live,
/// dead, felled or magic) or a big forest, the forest's model whose one footprint quad covers all its trees (made by
/// archetypes::BigForestArchetype with components::BigForest; components::Forest is the forest system's own record)
[[nodiscard]] bool IsVegetation(const Registry& registry, entt::entity entity);
/// The same footprints, each with what it is: its owner's kind (temple, abode, field, feature, tree, a print or another
/// object)
/// and its mesh's name, and its triangles (PrintsAndBanksOver tells the river beds' apart by it)
struct FootprintOwner
{
	std::string what;
	std::vector<glm::vec2> triangles;
};

/// The things that show only as prints (components::GroundPrint), as the land's list of prints holds them
[[nodiscard]] std::vector<land_footprints::GroundPrintThing> GroundPrintThings(const Registry& registry);

/// Makes a thing show only as a print of its model on the land, as the holder of a singing stone is made: its model is
/// not drawn, and the land takes its print where it stands, unless an older print of the same model lies at the same
/// place, and marks out of date the blocks the print reaches
void MakeGroundPrint(entt::entity thing);

} // namespace openblack::ecs::land_prints
