/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ShadowList.h"

#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <filesystem>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include <LNDFile.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <spdlog/spdlog.h>
#include <stb_image_write.h>

#include "3D/Clouds.h"
#include "3D/L3DMesh.h"
#include "3D/L3DSubMesh.h"
#include "3D/LandBlock.h"
#include "3D/LandIslandInterface.h"
#include "Debug/DebugEnv.h"
#include "Debug/TraceLog.h"
#include "ECS/Abodes.h"
#include "ECS/Animations.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Alpha.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/AnimatedStatic.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/DynamicShadow.h"
#include "ECS/Components/Feature.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/Fixed.h"
#include "ECS/Components/Flowers.h"
#include "ECS/Components/Forest.h"
#include "ECS/Components/Fragment.h"
#include "ECS/Components/Hand.h"
#include "ECS/Components/Mobile.h"
#include "ECS/Components/NotDrawn.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/SkeletalAnimation.h"
#include "ECS/Components/Temple.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/Villager.h"
#include "ECS/MobileDrawing.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/Registry.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/RenderingSystemInterface.h"
#include "ECS/Systems/VegetationInterface.h"
#include "ECS/ToBeDeleted.h"
#include "EngineConfig.h"
#include "Graphics/Argb4444.h"
#include "Graphics/CreatureShadow.h"
#include "Graphics/Haze.h"
#include "Graphics/ModelLight.h"
#include "Graphics/TreeSway.h"
#include "Locator.h"
#include "Particles/Creators/Mesh.h"
#include "Particles/ParticleEffect.h"
#include "Physics/TurnRules.h"
#include "Profiler.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack;
using namespace openblack::graphics;
using namespace openblack::graphics::shadow_list;

namespace
{
/// The hand's texture size and density (k_HandShadowAsOriginal): the original's 32 x 32 with half rows; openblack's
/// old 64 x 64 at full density with the flag off
constexpr int k_HandTexels = k_HandShadowAsOriginal ? shadow_math::k_Texels : 64;
constexpr bool k_HandHalfRows = k_HandShadowAsOriginal;
constexpr bool k_HandHoldsInShadow = k_HandShadowAsOriginal;

/// A physics object gets a projected shadow when its shadow is chroma-keyed (IsChroma), when it casts a shadow on the
/// texture or when it is animated: the casters of a static shadow (the prints step's, ecs::land_prints) and the
/// villagers and animals
bool IsChroma(const ecs::Registry& registry, entt::entity entity);

bool CastsPhysicsShadow(const ecs::Registry& registry, entt::entity entity)
{
	using namespace ecs::components;
	// building fragments: their shadow-on-texture flag is cleared
	if (registry.AnyOf<Fragment>(entity))
	{
		return false;
	}
	// the shadow-on-texture flag is also off for what is not drawn and for an Abode not built yet: the same rule as
	// the prints step's casters'
	if (!ecs::abodes::CastsShadowOnTexture(entity))
	{
		return false;
	}
	// chroma first: the trees, dead trees and the hand's food pot
	if (IsChroma(registry, entity) || registry.AnyOf<Villager, Animal>(entity))
	{
		return true;
	}
	return registry.AnyOf<Fixed, MobileStatic, MobileObject, Tree, Abode, Feature, BigForest>(entity) &&
	       !registry.AnyOf<Pot, AnimatedStatic, Flowers, DeadTree, Field, Creature, Hand, Alpha, TempleInteriorPart>(entity);
}

/// The instance matrix as a plain affine matrix: the columns' w carry other data (docs/wiki/project/internals.md#render);
/// a tree the GPU sways leant as it is drawn (tree_sway::RowMatrix, by the frame's `leans`)
glm::mat4 InstanceMatrix(const glm::mat4& instance, const tree_sway::Leans& leans)
{
	glm::mat4 matrix = tree_sway::RowMatrix(instance, leans);
	matrix[0].w = 0.0f;
	matrix[1].w = 0.0f;
	matrix[2].w = 0.0f;
	matrix[3].w = 1.0f;
	return matrix;
}

/// Whether the object's shadow is chroma-keyed (drawn from its texture's alpha): set by trees, big forests, dead trees
/// (a felled tree keeps its dead tree here) and the pot of info 12 (HandFood); field crops clear it
bool IsChroma(const ecs::Registry& registry, entt::entity entity)
{
	using namespace ecs::components;
	if (registry.AnyOf<Tree, BigForest, DeadTree>(entity))
	{
		return true;
	}
	const auto* pot = registry.TryGet<const Pot>(entity);
	return pot != nullptr && pot->type == PotInfo::HandFood;
}

/// The chroma shadow drawn textured into the 16-bit target: every sub-mesh with the LOD 0 bit, not the boned ones,
/// each primitive with the 64 x 64 map of its texture through the object's matrix (no bones)
void RenderChroma(const L3DMesh& mesh, const glm::mat4& matrix, const shadow_math::Projection& projection,
                  const shadow_math::Box& box, std::vector<uint16_t>& target, int side)
{
	shadow_math::ChromaEdgeTables edges;
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		if (subMesh->IsPhysics() || (subMesh->GetFlags().lodMask & 1) != 1 || subMesh->GetFlags().hasBones)
		{
			continue;
		}
		const auto& local = subMesh->GetSkinLocalPositions();
		const auto& uvs = subMesh->GetCollisionUVs();
		const auto& collision = subMesh->GetCollisionIndices();
		std::vector<glm::vec4> table(local.size()); // the projected vertices
		for (size_t i = 0; i < local.size(); ++i)
		{
			table[i] = shadow_math::ChromaVertex(projection, box, matrix, local[i], i < uvs.size() ? uvs[i] : glm::vec2(0.0f));
		}
		const auto& primitives = subMesh->GetPrimitives();
		const auto& ranges = subMesh->GetCollisionRanges();
		for (size_t p = 0; p < primitives.size() && p < ranges.size(); ++p)
		{
			// (inferred) a primitive whose skin is not the mesh's own (a shared texture) has no map here: skipped
			const auto* map = mesh.GetShadowAlphaMap(primitives[p].skinID);
			if (map == nullptr)
			{
				continue;
			}
			const auto end = std::min<size_t>(collision.size(), size_t {ranges[p].first} + ranges[p].second);
			for (size_t i = ranges[p].first; i + 2 < end; i += 3) // its triangles
			{
				if (collision[i] >= table.size() || collision[i + 1] >= table.size() || collision[i + 2] >= table.size())
				{
					continue; // (port guard)
				}
				shadow_math::ChromaTriangle({table[collision[i]], table[collision[i + 1]], table[collision[i + 2]]}, *map,
				                            target, side, edges);
			}
		}
	}
}

/// One caster's part of the silhouette: its projected points and its primitives' triangles into them
struct Silhouette
{
	std::vector<glm::vec2> points;
	struct Primitive
	{
		size_t first;
		size_t count;
		bool bothFaces;
		bool halfRows;
	};
	std::vector<uint16_t> indices;
	std::vector<Primitive> primitives;
};

/// The caster or the held object: every sub-mesh with the LOD 0 bit projected, each vertex by its bone (the skinned
/// branch) or the object's matrix. Each bone's matrix times the object's is made once per caster, not once per vertex:
/// the same product of the same two matrices, so every vertex is projected exactly as before. `boneMatrices` is the
/// list's scratch, cleared for each caster
void ProjectCaster(const L3DMesh& mesh, const glm::mat4& instance, const glm::mat4* bones, size_t boneCount,
                   const shadow_math::Projection& projection, bool halfRows, shadow_math::Box& box, Silhouette& out,
                   std::vector<glm::mat4>& boneMatrices)
{
	boneMatrices.clear();
	if (bones != nullptr && boneCount > 0)
	{
		for (size_t bone = 0; bone < boneCount; ++bone)
		{
			boneMatrices.push_back(instance * bones[bone]);
		}
	}
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		if (subMesh->IsPhysics() || (subMesh->GetFlags().lodMask & 1) != 1)
		{
			continue;
		}
		const auto& local = subMesh->GetSkinLocalPositions();
		const auto& skin = subMesh->GetSkinBones();
		const auto& collision = subMesh->GetCollisionIndices();
		const size_t base = out.points.size();
		if (base + local.size() > 0xFFFF)
		{
			continue; // (port guard) the raster's 16-bit indices
		}
		// a rigid sub-mesh takes the object's matrix alone, even inside a boned mesh (its own bones flag)
		const bool skinned = subMesh->GetFlags().hasBones && bones != nullptr && boneCount > 0;
		for (size_t i = 0; i < local.size(); ++i)
		{
			const auto bone = i < skin.size() && skin[i] < boneCount ? skin[i] : 0;
			const auto& matrix = skinned ? boneMatrices[bone] : instance;
			out.points.push_back(shadow_math::Project(projection, matrix, local[i], box));
		}
		// the file's triangles of each primitive (GetCollisionRanges)
		const auto& primitives = subMesh->GetPrimitives();
		const auto& ranges = subMesh->GetCollisionRanges();
		for (size_t p = 0; p < primitives.size() && p < ranges.size(); ++p)
		{
			const size_t first = out.indices.size();
			const auto end = std::min<size_t>(collision.size(), size_t {ranges[p].first} + ranges[p].second);
			for (size_t i = ranges[p].first; i < end; ++i)
			{
				out.indices.push_back(static_cast<uint16_t>(base + collision[i]));
			}
			// both faces with a two-sided material or a mist caster (no mist gets a projected shadow)
			out.primitives.push_back({first, out.indices.size() - first, primitives[p].twoSided, halfRows});
		}
	}
}

/// The land's blocks' facts, in the land's order; how many blocks were walked
size_t ReadBlockFacts(const LandIslandInterface& island, std::vector<BlockFact>& facts)
{
	facts.clear();
	for (const auto& block : island.GetBlocks())
	{
		const auto& lnd = block.GetLndBlock();
		facts.push_back({.mapPosition = block.GetMapPosition(),
		                 .highestAltitude = lnd ? static_cast<float>(static_cast<int32_t>(lnd->highestAltitude)) : 0.0f});
	}
	return facts.size();
}

void BuildBlocks(const LandIslandInterface& island, const FrameInputs& inputs, Blocks& blocks, std::span<const BlockFact> facts,
                 std::span<const ecs::draw_list::GroupCull> verdicts)
{
	// the land's blocks a side: 16 cells a block
	FillBlocks(facts, (static_cast<int>(island.GetCellsPerSide()) + 15) / 16, inputs, blocks, verdicts);
}
} // namespace

void openblack::graphics::shadow_list::FillBlocks(std::span<const BlockFact> facts, int side, const FrameInputs& inputs,
                                                  Blocks& blocks, std::span<const ecs::draw_list::GroupCull> verdicts)
{
	const bool grouped = verdicts.size() == facts.size();
	size_t index = 0;
	blocks.side = std::max(side, 0);
	blocks.states.assign(static_cast<size_t>(blocks.side) * static_cast<size_t>(blocks.side), {});
	for (const auto& fact : facts)
	{
		const auto verdict = grouped ? verdicts[index] : ecs::draw_list::GroupCull::Mixed;
		++index;
		const auto mapPosition = fact.mapPosition;
		const int bx = static_cast<int>(mapPosition.x / shadow_math::k_BlockSize);
		const int bz = static_cast<int>(mapPosition.y / shadow_math::k_BlockSize);
		if (bx < 0 || bz < 0 || bx >= blocks.side || bz >= blocks.side)
		{
			continue; // (port guard)
		}
		const float height = fact.highestAltitude;
		// (a group culled whole or wholly in view gives the block its visibility; any other block its own corners')
		const auto visible = [&]() {
			if (verdict != ecs::draw_list::GroupCull::Mixed)
			{
				return verdict == ecs::draw_list::GroupCull::Inside;
			}
			return shadow_math::BlockVisible(haze::BlockCorners(mapPosition, height, inputs.landRef), inputs.worldToClipping,
			                                 inputs.nearW);
		};
		// the centre: x, z + 80; y 0 with LandRef, else h 0.67 0.5
		const glm::vec3 centre(mapPosition.x + 80.0f, inputs.landRef ? 0.0f : height * 0.67f * 0.5f, mapPosition.y + 80.0f);
		const float dx = centre.x - inputs.camera.x;
		const float dy = centre.y - inputs.camera.y;
		const float dz = centre.z - inputs.camera.z;
		shadow_math::BlockState state {
		    .exists = true,
		    .visible = visible(),
		};
		// (inferred: no visible effect) the original keeps an invisible block's old distance; here every block's is fresh
		state.distance = std::sqrt(dz * dz + dy * dy + dx * dx);
		blocks.states[(static_cast<size_t>(bx) * static_cast<size_t>(blocks.side)) + static_cast<size_t>(bz)] = state;
	}
}

void List::MakeFactGroups(bool landRef)
{
	// each group of 4 x 4 blocks, by the blocks' places on the grid, in the order its first fact comes
	std::map<std::pair<int, int>, size_t> groupOf;
	_groupBoxes.clear();
	_groupMembers.clear();
	for (size_t i = 0; i < _blockFacts.size(); ++i)
	{
		const auto& fact = _blockFacts[i];
		const std::pair key {static_cast<int>(fact.mapPosition.x / shadow_math::k_BlockSize) / ecs::draw_list::k_GroupSide,
		                     static_cast<int>(fact.mapPosition.y / shadow_math::k_BlockSize) / ecs::draw_list::k_GroupSide};
		const auto corners = haze::BlockCorners(fact.mapPosition, fact.highestAltitude, landRef);
		auto [it, made] = groupOf.try_emplace(key, _groupBoxes.size());
		if (made)
		{
			_groupBoxes.push_back({.min = corners[0], .max = corners[0]});
			_groupMembers.emplace_back();
		}
		auto& box = _groupBoxes[it->second];
		for (const auto& corner : corners)
		{
			box.min = glm::min(box.min, corner);
			box.max = glm::max(box.max, corner);
		}
		_groupMembers[it->second].push_back(static_cast<uint32_t>(i));
	}
	_groupsLandRef = landRef;
	_factVerdicts.assign(_blockFacts.size(), ecs::draw_list::GroupCull::Mixed);
}

namespace
{

void Upload(ShadowInfo& shadow)
{
	const auto side = static_cast<uint16_t>(shadow.texels);
	if (!shadow.texture.IsValid())
	{
		// cleared to 0; no tiling (CLAMP)
		shadow.texture.Reset(bgfx::createTexture2D(side, side, false, 1, bgfx::TextureFormat::R8,
		                                           BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, nullptr));
		bgfx::setName(shadow.texture.Get(), "ShadowInfo");
	}
	const auto* memory = bgfx::alloc(static_cast<uint32_t>(side) * side);
	for (size_t i = 0; i < shadow.texels16.size() && i < memory->size; ++i)
	{
		memory->data[i] = argb4444::Expand(shadow.texels16[i]); // the ARGB4444 alpha nibble as D3D samples it
	}
	bgfx::updateTexture2D(shadow.texture.Get(), 0, 0, 0, 0, side, side, memory);
}

/// OPENBLACK_DUMP_SHADOWS=<dir>: each texture x 8 as a PNG, once per 300 frames
void Dump(const ShadowInfo& shadow, int frame, size_t index)
{
	const char* dir = std::getenv("OPENBLACK_DUMP_SHADOWS");
	if (dir == nullptr || frame % 300 != 0)
	{
		return;
	}
	constexpr int k_Zoom = 8;
	const int side = shadow.texels * k_Zoom;
	std::vector<uint8_t> pixels(static_cast<size_t>(side * side));
	for (int y = 0; y < side; ++y)
	{
		for (int x = 0; x < side; ++x)
		{
			pixels[static_cast<size_t>(y * side + x)] =
			    argb4444::Expand(shadow.texels16[static_cast<size_t>((y / k_Zoom) * shadow.texels + x / k_Zoom)]);
		}
	}
	const auto path = std::filesystem::path(dir) / ("shadow_" + std::to_string(frame) + "_" + std::to_string(index) + "_" +
	                                                std::to_string(static_cast<uint32_t>(shadow.caster)) + ".png");
	stbi_write_png(path.string().c_str(), side, side, 1, pixels.data(), side);
}
} // namespace

List::List() = default;

List::~List()
{
	Clear();
}

ShadowInfo& List::Add(entt::entity caster, Update update, LightKind light, bool onObjects, bool halfRows, int texels)
{
	ShadowInfo shadow {
	    .caster = caster,
	    .update = update,
	    .light = light,
	    .emitter = update == Update::Generic,
	    .onObjects = onObjects,
	    .halfRows = halfRows,
	    .texels = texels,
	};
	shadow.texels16.assign(static_cast<size_t>(texels * texels), 0);
	return _shadows.emplace_front(std::move(shadow)); // the new one becomes the head
}

void shadow_list::OrderNewEntries(std::list<ShadowInfo>& shadows, size_t count)
{
	count = std::min(count, shadows.size());
	std::list<ShadowInfo> made;
	made.splice(made.begin(), shadows, shadows.begin(), std::next(shadows.begin(), static_cast<std::ptrdiff_t>(count)));
	// std::list::sort is stable: of equal stamps the producers' order stays
	made.sort([](const ShadowInfo& a, const ShadowInfo& b) { return a.made > b.made; });
	shadows.splice(shadows.begin(), made);
}

bool shadow_list::CastsWhileListed(const ecs::Registry& registry, entt::entity caster, Update update)
{
	return update != Update::Complex || !registry.AllOf<ecs::components::NotDrawn>(caster);
}

std::vector<entt::entity> shadow_list::TemporaryShadowsInMakingOrder(const ecs::Registry& registry,
                                                                     std::span<const entt::entity> superVillagers)
{
	std::vector<entt::entity> made;
	for (const auto thing : superVillagers | std::views::reverse)
	{
		if (registry.Valid(thing) && registry.AllOf<ecs::components::DynamicShadow>(thing) &&
		    !registry.AllOf<ecs::components::Unavailable>(thing))
		{
			made.push_back(thing);
		}
	}
	return made;
}

void List::Remove(entt::entity caster)
{
	// the entry's texture goes with it
	_shadows.remove_if([caster](const ShadowInfo& shadow) { return shadow.caster == caster; });
}

void List::Clear()
{
	_shadows.clear(); // each entry's texture goes with it
	std::ranges::fill(_blocks.states, shadow_math::BlockState {});
}

void List::Frame(const FrameInputs& inputs)
{
	++_frame;
	if (!Locator::terrainSystem::has_value() || !Locator::rendereringSystem::has_value() ||
	    !Locator::entitiesRegistry::has_value())
	{
		Clear();
		return;
	}
	const auto& registry = Locator::entitiesRegistry::value();
	const auto& renderCtx = Locator::rendereringSystem::value().GetContext();
	const auto& meshes = Locator::resources::value().GetMeshes();
	// the wind's leans the rows were written with, for the casters the shader sways (tree_sway::RowMatrix)
	const tree_sway::Leans& leans = renderCtx.treeLeans;
	const auto& island = Locator::terrainSystem::value();
	// the blocks' facts once a land, then the blocks' states, which the creature's reflection reads too, with or without
	// shadows
	const auto& landBlocks = island.GetBlocks();
	if (_factsLand != landBlocks.data() || _factsSize != landBlocks.size() ||
	    _factsGeneration != Clouds::GetLandscapeGeneration())
	{
		const auto walked = ReadBlockFacts(island, _blockFacts);
		_factsLand = landBlocks.data();
		_factsSize = landBlocks.size();
		_factsGeneration = Clouds::GetLandscapeGeneration();
		_groupsStale = true;
		if (Locator::profiler::has_value())
		{
			Locator::profiler::value().CountBlockFacts(0, walked);
		}
	}
	// the facts' groups of 4 x 4 blocks, made again with the facts or for the other land reflection, then this frame's
	// verdict of each group (draw_list::CullGroup, the blocks' own BlockVisible past its margin)
	if (_groupsStale || _groupsLandRef != inputs.landRef)
	{
		MakeFactGroups(inputs.landRef);
		_groupsStale = false;
	}
	const auto build = [&]() {
		for (size_t group = 0; group < _groupBoxes.size(); ++group)
		{
			const auto verdict = ecs::draw_list::CullGroup(_groupBoxes[group], inputs.worldToClipping, inputs.nearW);
			for (const auto i : _groupMembers[group])
			{
				_factVerdicts[i] = verdict;
			}
		}
		BuildBlocks(island, inputs, _blocks, _blockFacts, _factVerdicts);
		// (debug, OPENBLACK_BLOCK_CULL_VERIFY=1) the blocks' states again, each block by its own corners
		static const bool k_Verify = [] {
			const char* value = std::getenv("OPENBLACK_BLOCK_CULL_VERIFY");
			return value != nullptr && value[0] == '1';
		}();
		if (k_Verify)
		{
			Blocks own;
			BuildBlocks(island, inputs, own, _blockFacts, {});
			for (size_t i = 0; i < own.states.size() && i < _blocks.states.size(); ++i)
			{
				if (own.states[i].visible != _blocks.states[i].visible && _cullVerifyLogged < 20)
				{
					++_cullVerifyLogged;
					SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "Shadow block cull verify: block {} differs from its own cull",
					                   i);
				}
			}
		}
	};
	if (Locator::profiler::has_value())
	{
		const auto section = Locator::profiler::value().BeginScoped(Profiler::Stage::ShadowsBlocks);
		build();
	}
	else
	{
		build();
	}

	// ---- the producers ----
	for (auto& shadow : _shadows)
	{
		shadow.seen = false;
	}
	const auto find = [this](entt::entity caster) -> ShadowInfo* {
		for (auto& shadow : _shadows)
		{
			if (shadow.caster == caster)
			{
				return &shadow;
			}
		}
		return nullptr;
	};
	// the entries made this frame, each at the head as it is, with the moment its caster got it: put in that order once
	// every producer has run (OrderNewEntries)
	size_t added = 0;
	const auto want = [&](entt::entity caster, Update update, LightKind light, bool onObjects, bool halfRows, int texels,
	                      uint64_t made = 0) -> ShadowInfo& {
		auto* shadow = find(caster);
		if (shadow == nullptr || shadow->light != light || shadow->texels != texels)
		{
			Remove(caster);
			shadow = &Add(caster, update, light, onObjects, halfRows, texels);
			shadow->made = made;
			++added;
		}
		shadow->onObjects = onObjects;
		shadow->seen = true;
		return *shadow;
	};
	// the hand: its dynamic shadow is always on in the original's data; it is drawn over the objects too
	if (Locator::handSystem::has_value())
	{
		const auto hand = Locator::handSystem::value().GetPlayerHands()[0];
		// its entry is kept while it is hidden, as the original's complex update only clears it then: a hidden hand casts
		// no shadow (the update below)
		if (registry.Valid(hand))
		{
			auto& shadow = want(hand, Update::Complex, LightKind::Hand, true, k_HandHalfRows, k_HandTexels);
			// the held object, when it is drawn in the hand: the seeds that are only an effect in the hand have no mesh
			// drawn, so no instance
			// the object the hand's shadow carries, from its pick-up when it is drawn in the hand (none after a load); its
			// own dynamic shadow is off while held, back on when thrown
			const auto held = Locator::handSystem::value().GetShadowCarriedObject();
			shadow.held =
			    k_HandHoldsInShadow && held.has_value() && renderCtx.entityInstances.contains(*held) ? *held : entt::null;
		}
	}
	// the creatures: complex casters, made as the hand's shadow is, so drawn over the objects too and with half rows.
	// Each creature's entry is made as the creature is (the original makes it with its 3D body, at the head of the list)
	// and kept in its place in the frames the creature is not drawn, when the update only leaves it off. Through the
	// const registry, so a land without a creature gains no storage
	registry.Each<const ecs::components::Creature>([&](entt::entity entity, const ecs::components::Creature& /*creature*/) {
		want(entity, Update::Complex, LightKind::Creature, true, CreatureShadow::k_HalfRows, CreatureShadow::k_Texels);
	});
	// the flying physics objects (the resting proxies are skipped); one wholly under the water keeps the shadow it had,
	// not updated, and gets none if it had none
	const bool updateSunk = Locator::config::has_value() && Locator::config::value().drawSunkPhysicsObjects;
	Locator::dynamicsSystem::value().ForEachEntry([&](const ecs::PhysicsEntry& object) {
		if (object.body.resting || !ecs::IsAvailable(object.entity) || !CastsPhysicsShadow(registry, object.entity))
		{
			return;
		}
		const bool sunk = !updateSunk && physics::turn::SunkOutOfSight(object.body.Centre().y, object.body.Radius());
		switch (shadow_math::PhysicsShadowStepOf(sunk, find(object.entity) != nullptr))
		{
		case shadow_math::PhysicsShadowStep::None:
			return;
		case shadow_math::PhysicsShadowStep::Keep:
		{
			auto* kept = find(object.entity);
			kept->seen = true;
			kept->frozen = true;
			return;
		}
		case shadow_math::PhysicsShadowStep::Update:
			// not over the objects, vertical light
			want(object.entity, Update::Generic, LightKind::Vertical, false, false, shadow_math::k_Texels, object.shadowStamp)
			    .frozen = false;
			return;
		}
	});
	// the hand's release prediction: while it is active its object, drawn at the predicted pose, casts from a shadow of its
	// own made the first frame it is drawn and gone when the prediction ends (not over the objects, vertical light)
	if (const auto predicted = Locator::dynamicsSystem::value().GetPredictionObject();
	    predicted.has_value() && renderCtx.entityInstances.contains(*predicted))
	{
		// made by the draw itself, after everything the turns made: the newest of the frame
		want(*predicted, Update::Generic, LightKind::Vertical, false, false, shadow_math::k_Texels,
		     std::numeric_limits<uint64_t>::max())
		    .frozen = false;
	}
	// the super villagers' temporary shadows (the sun's light, on the land only), each made at the head of the list as its
	// villager became one
	for (const auto thing : TemporaryShadowsInMakingOrder(registry, inputs.superVillagers))
	{
		const auto& dynamic = registry.Get<const ecs::components::DynamicShadow>(thing);
		want(thing, Update::Generic, dynamic.useSun ? LightKind::Sun : LightKind::Vertical, dynamic.onObjects, false,
		     shadow_math::k_Texels, dynamic.made);
	}
	// the other objects with a holder of their own (the launched boat: the sun's light, drawn over the objects)
	registry.Each<const ecs::components::DynamicShadow>(
	    [&](entt::entity entity, const ecs::components::DynamicShadow& dynamic) {
		    if (std::ranges::find(inputs.superVillagers, entity) != inputs.superVillagers.end())
		    {
			    return;
		    }
		    want(entity, Update::Generic, dynamic.useSun ? LightKind::Sun : LightKind::Vertical, dynamic.onObjects, false,
		         shadow_math::k_Texels, dynamic.made);
	    },
	    entt::exclude<ecs::components::Unavailable>);
	// the particle mesh atoms with CastHumanShadow: made with the particle (not over the objects, vertical light), its
	// object given by the atom's draw and taken out with the particle; the atoms Collect met this frame
	for (const auto& atom : particles::mesh_atoms::HumanShadows())
	{
		auto found = std::ranges::find(_shadows, static_cast<const void*>(atom.atom), &ShadowInfo::particleAtom);
		ShadowInfo* shadow = found != _shadows.end() ? &*found : nullptr;
		if (shadow == nullptr)
		{
			shadow = &Add(entt::null, Update::Generic, LightKind::Vertical, false, false, shadow_math::k_Texels);
			shadow->particleAtom = atom.atom;
			shadow->made = atom.atom->shadowStamp;
			++added;
		}
		shadow->particleMesh = atom.meshId;
		shadow->particleMatrix = atom.model;
		shadow->particleScale = atom.scale;
		shadow->seen = true;
	}
	OrderNewEntries(_shadows, added);
	for (auto it = _shadows.begin(); it != _shadows.end();)
	{
		if (!it->seen)
		{
			it = _shadows.erase(it); // its texture goes with it
		}
		else
		{
			++it;
		}
	}
	if (_shadows.empty())
	{
		return;
	}

	// ---- the updates ----
	const shadow_math::BlockAt blockAt = [this](int x, int z) { return _blocks.At(x, z); };
	const int cellLimit = static_cast<int>(island.GetCellsPerSide()) - 1; // 511 in the original's 512 cells
	std::optional<ecs::PoseMap> ownPoses;
	const auto& poses = inputs.poses != nullptr ? *inputs.poses : ownPoses.emplace(ecs::PosesByInstance(renderCtx));
	const bool trace = debug_env::TraceLogs(debug_env::ShadowTrace() && _frame % 60 == 0, "graphics");
	size_t index = 0;
	for (auto& shadow : _shadows)
	{
		++index;
		// kept as it was: drawn on unchanged
		if (shadow.frozen)
		{
			continue;
		}
		// a particle atom's shadow is updated with its object, never an entity's
		const bool atomCaster = shadow.particleAtom != nullptr;
		const auto instance = atomCaster ? renderCtx.entityInstances.end() : renderCtx.entityInstances.find(shadow.caster);
		// a hidden complex caster (the hand, a creature) keeps its entry and casts nothing, as the original's complex update
		if (!CastsWhileListed(registry, shadow.caster, shadow.update) ||
		    (atomCaster ? !meshes.Contains(shadow.particleMesh)
		                : instance == renderCtx.entityInstances.end() || !meshes.Contains(instance->second.ownMeshId) ||
		                      instance->second.index >= renderCtx.instanceUniforms.size()))
		{
			shadow.active = false; // (inferred) not drawn this frame: like a hidden object in the complex update
			if (trace)
			{
				SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "shadow {} caster {}: not drawn", index,
				                   static_cast<uint32_t>(shadow.caster));
			}
			continue;
		}
		shadow.active = true;
		const auto meshId = atomCaster ? shadow.particleMesh : instance->second.ownMeshId;
		const auto mesh = meshes.Handle(meshId);
		// a SuperVillager's shadow takes its own matrix, not the turned copy its body is drawn with
		const auto matrix =
		    atomCaster ? shadow.particleMatrix
		               : ecs::ShadowCasterModel(registry, shadow.caster,
		                                        InstanceMatrix(renderCtx.instanceUniforms[instance->second.index], leans));
		const glm::vec3 position(matrix[3]); // the drawn (interpolated) matrix
		const auto* transform = atomCaster ? nullptr : registry.TryGet<const ecs::components::Transform>(shadow.caster);
		// the object's scale (a particle atom's: its drawn scale)
		const float scale = atomCaster ? shadow.particleScale : transform != nullptr ? transform->scale.x : 1.0f;
		const float radius = ecs::object::MeshHalfDiagonal(meshId); // the mesh's radius
		const float ground = island.GetHeightAt(glm::vec2(position.x, position.z));

		// the generic / complex update's fade and alpha
		const float fade = shadow_math::Fade(position, ground, inputs.camera, scale, radius, blockAt, cellLimit);
		shadow.alpha = shadow.update == Update::Generic ? shadow_math::AlphaGeneric(fade, shadow.baseAlpha)
		                                                : shadow_math::AlphaComplex(fade, shadow.baseAlpha);
		if (shadow.alpha == 0)
		{
			if (trace)
			{
				SPDLOG_LOGGER_INFO(
				    spdlog::get("graphics"),
				    "shadow {} caster {}: alpha 0, at ({:.1f}, {:.1f}, {:.1f}) ground {:.1f} scale {:.2f} radius {:.2f}", index,
				    static_cast<uint32_t>(shadow.caster), position.x, position.y, position.z, ground, scale, radius);
			}
			continue;
		}
		glm::vec3 light {0.0f}; // every LightKind sets it below (MSVC C4701 does not see the switch is complete)
		switch (shadow.light)
		{
		case LightKind::Vertical:
			light = shadow_math::LightGeneric(position, false);
			break;
		case LightKind::Sun:
			light = shadow_math::LightGeneric(position, true);
			break;
		case LightKind::Hand:
			light = shadow_math::LightHand(position);
			break;
		case LightKind::Creature:
			light = CreatureShadow::LightPoint(model_light::Light(), position, radius * scale);
			break;
		}
		shadow.projection = shadow_math::MakeProjection(position, light);
		if (shadow.light == LightKind::Hand && !k_HandShadowAsOriginal)
		{
			// k_HandShadowAsOriginal off: the look of the hand's shadow before the list, to compare: projected from the
			// light onto the ground under the hand, s = (ground - Ly) / (y - Ly) (the old vs_dynamic_shadow_instanced).
			// The projection's t = -Ly / (h - Ly) with h = y - base gives the same with the base at the ground and the
			// light's y taken from it. The original's base is the hand's own y.
			shadow.projection.baseY = ground;
			shadow.projection.light.y = light.y - ground;
		}
		shadow.box = {};

		// the caster's bones: the hand's, a posed model's, or the mesh's rest pose
		const glm::mat4* bones = nullptr;
		bool handInWorld = false;
		size_t boneCount = 0;
		// a particle atom's object is a static object: it has no pose, so its vertices take the matrix alone
		if (mesh->IsBoned() && !atomCaster)
		{
			const std::vector<glm::mat4>* handBones = nullptr;
			if (shadow.light == LightKind::Hand && Locator::handSystem::has_value())
			{
				handBones = Locator::handSystem::value().GetWorldBoneMatrices();
			}
			if (handBones != nullptr && handBones->size() == mesh->GetBoneMatrices().size())
			{
				// the hand's bones in the world, the hand's matrix already in them
				bones = handBones->data();
				boneCount = handBones->size();
				handInWorld = true;
			}
			else
			{
				bones = mesh->GetBoneMatrices().data();
				auto count = static_cast<uint8_t>(std::min<size_t>(255, mesh->GetBoneMatrices().size()));
				// a SuperVillager's shadow takes the pose of its own clip at its own time, not the cross-fade its body is
				// drawn with
				const auto* animation = registry.TryGet<const ecs::components::SkeletalAnimation>(shadow.caster);
				if (animation != nullptr && !animation->drawnPose.empty() && !ecs::PoseBones(*animation).empty())
				{
					const ecs::PoseMap own {{instance->second.index, ecs::PoseRef {.bones = &ecs::PoseBones(*animation)}}};
					ecs::UsePose(own, instance->second.index, *mesh, bones, count);
				}
				else
				{
					ecs::UsePose(poses, instance->second.index, *mesh, bones, count);
				}
				boneCount = count;
			}
		}
		Silhouette silhouette;
		ProjectCaster(*mesh, handInWorld ? glm::mat4(1.0f) : matrix, bones, boneCount, shadow.projection, shadow.halfRows,
		              shadow.box, silhouette, _boneMatrices);
		const size_t casterPrimitives = silhouette.primitives.size();

		// the held object: its own base y, its pose, the same light and box, full density
		const L3DMesh* heldMesh = nullptr;
		glm::mat4 heldMatrix(1.0f);
		shadow_math::Projection heldProjection = shadow.projection;
		if (shadow.held != entt::null)
		{
			const auto heldInstance = renderCtx.entityInstances.find(shadow.held);
			if (heldInstance != renderCtx.entityInstances.end() && meshes.Contains(heldInstance->second.ownMeshId) &&
			    heldInstance->second.index < renderCtx.instanceUniforms.size())
			{
				// its own mesh, not a finer one drawn in the world
				heldMesh = meshes.Handle(heldInstance->second.ownMeshId).operator->();
				heldMatrix = InstanceMatrix(renderCtx.instanceUniforms[heldInstance->second.index], leans);
				heldProjection.baseY = heldMatrix[3].y;
				const glm::mat4* heldBones = nullptr;
				uint8_t heldCount = 0;
				if (heldMesh->IsBoned())
				{
					heldBones = heldMesh->GetBoneMatrices().data();
					heldCount = static_cast<uint8_t>(std::min<size_t>(255, heldMesh->GetBoneMatrices().size()));
					ecs::UsePose(poses, heldInstance->second.index, *heldMesh, heldBones, heldCount);
				}
				ProjectCaster(*heldMesh, heldMatrix, heldBones, heldCount, heldProjection, false, shadow.box, silhouette,
				              _boneMatrices);
			}
		}
		if (silhouette.points.empty() || !(shadow.box.x1 > shadow.box.x0) || !(shadow.box.z1 > shadow.box.z0))
		{
			shadow.alpha = 0; // (port guard) nothing to divide the grid by
			continue;
		}

		// the grid, then a chroma caster drawn textured into a 16-bit render (its raster skipped) and its held object
		// dropped, else the raster; the held object the same way; the resolve, the chroma blur and the baked fade
		shadow_math::ToGrid(shadow.box, silhouette.points, shadow.texels);
		shadow_math::Coverage coverage(shadow.texels);
		const auto raster = [&](size_t first, size_t last) {
			for (size_t p = first; p < last; ++p)
			{
				const auto& primitive = silhouette.primitives[p];
				shadow_math::RasterTriangles(
				    silhouette.points, std::span<const uint16_t>(silhouette.indices).subspan(primitive.first, primitive.count),
				    primitive.bothFaces, primitive.halfRows, coverage);
			}
		};
		std::vector<uint16_t> rendered; // the 16-bit render target, cleared
		// a particle atom's object is never chroma
		const bool chroma = !atomCaster && IsChroma(registry, shadow.caster);
		if (chroma)
		{
			rendered.assign(static_cast<size_t>(shadow.texels) * static_cast<size_t>(shadow.texels), 0);
			RenderChroma(*mesh, matrix, shadow.projection, shadow.box, rendered, shadow.texels);
			heldMesh = nullptr;
		}
		else
		{
			raster(0, casterPrimitives);
		}
		if (heldMesh != nullptr)
		{
			if (IsChroma(registry, shadow.held))
			{
				rendered.resize(static_cast<size_t>(shadow.texels) * static_cast<size_t>(shadow.texels), 0);
				// with the shadow's own base, not the held object's: the textured draw reads the shadow's base y
				RenderChroma(*heldMesh, heldMatrix, shadow.projection, shadow.box, rendered, shadow.texels);
			}
			else
			{
				raster(casterPrimitives, silhouette.primitives.size());
			}
		}
		shadow_math::Resolve(coverage, shadow.texels16);
		if (!rendered.empty())
		{
			shadow_math::ChromaFilter(rendered, shadow.texels16);
		}
		shadow_math::BakeAlpha(shadow.texels16, shadow.alpha);

		// the land draw's t': H = the caster's altitude for an emitter, else the caster's y
		shadow.landT = shadow_math::LandProjectionFactor(shadow.projection.baseY, light.y,
		                                                 shadow.emitter ? ground : shadow.projection.baseY);
		Upload(shadow);
		Dump(shadow, _frame, index);
		if (trace)
		{
			SPDLOG_LOGGER_INFO(
			    spdlog::get("graphics"),
			    "shadow {} caster {} light {} alpha {} fade {:.1f} box ({:.2f}, {:.2f})..({:.2f}, {:.2f}) kMin {:.1f} "
			    "t' {:.5f} max n {} points {}",
			    index, static_cast<uint32_t>(shadow.caster), static_cast<int>(shadow.light), shadow.alpha, fade, shadow.box.x0,
			    shadow.box.z0, shadow.box.x1, shadow.box.z1, shadow.box.kMin, shadow.landT,
			    *std::max_element(shadow.texels16.begin(), shadow.texels16.end()), silhouette.points.size());
		}
	}
}
