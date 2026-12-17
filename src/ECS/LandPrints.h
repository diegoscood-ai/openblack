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
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <entt/entity/entity.hpp>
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

/// The objects the prints step of the block at (x, z) reaches, each once, in its order: the cells from 4 before the
/// block to 4 past it on each side (25 x 25, within the map), x outer and z inner; in each cell the fixed list (cut at
/// an unavailable object), then the mobile list, each from its head
[[nodiscard]] std::vector<entt::entity> ObjectsOverBlock(glm::uvec2 block);

/// Everything a block's prints come from, with the storage the spans in `sources` point into
struct BlockSources
{
	block_texture::BakeSources sources;
	std::vector<block_texture::BakeObject> objects;
	std::vector<block_texture::LandPrint> landPrints;
	std::deque<std::vector<block_texture::ShadowPart>> parts;
	std::deque<std::vector<block_texture::TextureShadowPart>> alphaParts;
	std::deque<std::vector<glm::vec3>> positions;
	std::deque<std::vector<std::array<uint16_t, 3>>> triangles;
	std::deque<std::vector<block_texture::BoneRun>> runs;
	std::deque<std::vector<std::array<float, 12>>> bones;
	/// The snow lying on the land, with the whites made from its noise; none without snow
	std::unique_ptr<block_texture::SnowLayer> snow;
	std::vector<uint8_t> whites;
};

/// The prints of the block at (x, z) from the game as it is now, the snow lying on it among them
[[nodiscard]] BlockSources SourcesFor(glm::uvec2 block, bool lowResolution);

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
};
/// The footprints and banks of each block at (x, z) from the game as it is now, the land's prints and streams read
/// once for them all. Read only, for the mods' plants, which keep off them (docs/wiki/sdk/plants.md)
[[nodiscard]] std::vector<BlockPrints> PrintsAndBanksOver(std::span<const glm::uvec2> blocks);
/// What the blocks' footprints are read from besides the objects over them: the land's prints, and its streams' beds
/// and channels on the ground, made again only as the streams change (their token), so a reader of many blocks over
/// many frames (the mods' plants) walks and cuts the streams once, not at each read
struct PrintSources
{
	std::vector<land_footprints::GroundPrintThing> things;
	std::vector<std::pair<glm::vec4, std::vector<glm::vec2>>> beds;
	std::vector<std::pair<glm::vec4, std::vector<glm::vec2>>> channels;
	std::optional<uint64_t> riversToken;
};
/// The sources up to date with the game as it is now: the prints read again (a walk of the prints alone), the streams'
/// beds and channels only when RiverBedsToken moved
void RefreshPrintSources(PrintSources& sources);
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
/// (debug) The same footprints, each with what it is: its owner's kind (abode, field, feature, tree, a print or
/// another object) and its mesh's name, and its triangles; for the plants' readout
struct FootprintOwner
{
	std::string what;
	std::vector<glm::vec2> triangles;
};
[[nodiscard]] std::vector<FootprintOwner> FootprintsOver(glm::uvec2 block);

/// The things that show only as prints (components::GroundPrint), as the land's list of prints holds them
[[nodiscard]] std::vector<land_footprints::GroundPrintThing> GroundPrintThings(const Registry& registry);

/// Makes a thing show only as a print of its model on the land, as the holder of a singing stone is made: its model is
/// not drawn, and the land takes its print where it stands, unless an older print of the same model lies at the same
/// place, and marks out of date the blocks the print reaches
void MakeGroundPrint(entt::entity thing);

} // namespace openblack::ecs::land_prints
