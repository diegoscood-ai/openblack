/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/mat4x4.hpp>

#include "3D/AllMeshes.h"
#include "Common/WorkerPool.h"
#include "Common/WorkerPools.h"
#include "ECS/Components/Mesh.h"
#include "ECS/ComputerHand.h"
#include "Graphics/Haze.h"
#include "Particles/Creators/Mesh.h"
#include "RenderingSystemCommon.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack
{
class DayNightClock;
} // namespace openblack

namespace openblack::ecs
{
class Registry;
} // namespace openblack::ecs

namespace openblack::ecs::components
{
struct Abode;
struct Alpha;
struct Animal;
struct DetailMesh;
struct DrawMesh;
struct Feature;
struct Field;
struct Graveyard;
struct MagicShield;
struct Mesh;
struct OneOffSpellSeed;
struct Pot;
struct Scaffold;
struct SpellSeedGraphic;
struct Temple;
struct Transform;
struct Tree;
struct TreeRoots;
struct UvScroll;
} // namespace openblack::ecs::components

namespace openblack::ecs::systems
{
/// The components a row asks about more than once, each looked up once per row and passed down to the helpers below
struct RowParts
{
	const components::Alpha* alpha;
	const components::Tree* tree;
	const components::Field* field;
	const components::Abode* abode;
	const components::Feature* feature;
	const components::Animal* animal;
	const components::Pot* pot;
	const components::OneOffSpellSeed* orb;
	const components::MagicShield* shield;
	bool spellIcon;
	bool villager;
	bool creature;
	bool hand;
	bool deadTree;
	bool bigForest;
	bool morphWithTerrain;
	bool needsSorting;
	const components::DrawMesh* drawMesh;
	/// a villager's, an animal's or a bird's high mesh (drawn_mesh::Of)
	const components::DetailMesh* detailMesh;
	bool unlit;
	const components::Temple* temple;
	const components::Scaffold* scaffold;
	const components::TreeRoots* treeRoots;
	const components::UvScroll* uvScroll;
	const components::SpellSeedGraphic* spellSeedGraphic;
	const components::Graveyard* graveyard;
	bool superVillager;
};

/// What a row's body writes that rows share (maps, counts), kept apart in the order the rows were written and put into
/// the context after the second pass (RenderingSystem::MergeRowSink), so that the bodies can be written in pieces
struct RowSink
{
	std::vector<std::pair<uint32_t, glm::vec3>> sortPoints;
	std::vector<std::pair<uint32_t, RenderContext::FrozenLook>> frozenLooks;
	std::vector<std::pair<uint32_t, uint8_t>> forcedAlphaRefs;
	std::vector<std::pair<uint32_t, uint8_t>> objectStatuses;
	std::vector<std::pair<entt::entity, float>> scaffoldSizes;
	std::vector<std::pair<entt::entity, graphics::haze::ObjectColours>> totemLights;
	/// each row's range slot, mesh and the land light its class takes (meshLandLight's rule replayed in order)
	struct Light
	{
		uint32_t slot;
		entt::id_type mesh;
		land_light::ObjectLight light;
	};
	std::vector<Light> lights;
	/// each row's place in the walk, entity and instance (entityInstances' and _rowInstances')
	struct Instance
	{
		uint32_t row;
		entt::entity entity;
		RenderContext::EntityInstance instance;
	};
	std::vector<Instance> instances;
	uint32_t gpuSwayedTrees {0};
	uint32_t cpuSwayedTrees {0};
	/// (a cache line's room after the counts, which every tree row writes: the next list set made after this one
	/// never shares their line)
	std::array<std::byte, 64> padding {};

	void Clear()
	{
		sortPoints.clear();
		frozenLooks.clear();
		forcedAlphaRefs.clear();
		objectStatuses.clear();
		scaffoldSizes.clear();
		totemLights.clear();
		lights.clear();
		instances.clear();
		gpuSwayedTrees = 0;
		cpuSwayedTrees = 0;
	}
};

/// A row the walk's first pass placed (its slot and index, in walk order), for the second pass to write its body
struct PlannedRow
{
	entt::entity entity;
	const components::Transform* transform;
	RowParts parts;
	/// its drawn model (drawn_mesh::Of) and its own Mesh's id
	components::Mesh mesh;
	entt::id_type ownMesh;
	uint32_t slot;
	uint32_t idx;
	/// its place in the walk (entityRows)
	uint32_t row;
	/// (debug) one of the rows OPENBLACK_ROW_TIMING times
	bool sampled;
};
struct WalkFacts;

/// Which of the draw layout's components (ecs::k_ChangesDrawLayout) a row's entity has, as the write walk reads them,
/// and of the rarer ones it asks every row about (ecs::k_ChangesRowClasses). They change only with a layout mark
/// (SetLayoutDirty) or a rarer one gained or lost (SetRowClassesStale), so a refill takes them from the last walk's row
struct RowClasses
{
	bool alpha;
	bool tree;
	bool field;
	bool abode;
	bool feature;
	bool pot;
	bool villager;
	bool creature;
	bool hand;
	bool deadTree;
	bool bigForest;
	bool morphWithTerrain;
	bool needsSorting;
	bool drawMesh;
	/// components::Unlit: the row is not shaded by the model light (argb_colour::PackInstanceUnlit)
	bool unlit;
	// the rarer ones
	bool animal;
	bool orb;
	bool shield;
	bool spellIcon;
	bool detailMesh;
	bool temple;
	bool scaffold;
	bool treeRoots;
	bool uvScroll;
	bool spellSeedGraphic;
	bool graveyard;
	bool superVillager;
};

class RenderingSystem final: public RenderingSystemCommon
{
public:
	~RenderingSystem();
	/// Also marks the rows' classes stale: the next walk finds them again
	void SetLayoutDirty() override;
	/// The rows' classes stale: the next walk finds them again (the draw lists stay)
	void SetRowClassesStale() override;

private:
	void PrepareDrawDescs(bool drawBoundingBox) override;
	void PrepareDrawUploadUniforms(bool drawBoundingBox) override;
	/// The instances written again into the ranges of the last PrepareDrawDescs: the entities' rows by the same walk,
	/// which must fill every range to its count and no more (else false: the draw lists are made again), then this
	/// frame's PSys mesh atoms laid out again in their range after the entities'
	[[nodiscard]] bool RefillKeepingDescs() override;
	/// Takes what every row reads and the PrepareDraw does not change, once: the physics objects' flying state, the
	/// held object, the day and night clock (the tree brightness at the first tree)
	void BeginPrepareDraw() override;
	/// The entities' rows (the drawn ones, their static shadows, the footprint-only ones). `check` (a refill): false
	/// when an entity has no room left in its range or a range is not filled to its count
	bool WriteEntityRows(bool drawBoundingBox, bool check);
	/// The PSys mesh atoms' rows, in particleAtomDrawDescs
	void WriteAtomRows();

	/// The entity ranges of the draw lists, in the order _instanceSlots keeps them
	enum class RowRange : uint8_t
	{
		Instanced,     ///< instancedDrawDescs
		Translucent,   ///< translucentDrawDescs
		SortedOpaque,  ///< sortedOpaqueDrawDescs
	};
	static constexpr size_t k_RowRanges = 3;
	/// No range: a mesh not in the draw lists, or no hint
	static constexpr uint32_t k_NoSlot = 0xFFFFFFFFu;
	/// _instanceSlots made again from the current draw lists, every range with no row written yet
	void LayOutSlots();
	/// The slot of a mesh's range of the given kind, or k_NoSlot. `hint`, a slot to try first (the last walk's for the
	/// row at the same place), is taken only when it is that kind's range of that mesh
	[[nodiscard]] uint32_t FindSlot(RowRange range, entt::id_type meshId, uint32_t hint) const;
	/// _particleMeshes: this frame's PSys mesh atoms and object ghosts whose meshes are loaded
	void CollectMeshAtoms();
	/// particleAtomDrawDescs from the atoms' counts by mesh, from the end of the entities' rows
	void LayOutAtoms(const std::map<entt::id_type, uint32_t>& particleAtomIds);
	/// The write walk's body for one entity: its row `idx` (instanceUniforms / instanceColours, entityInstances,
	/// meshLandLight, the bounding box row), from the components the walk looked up for it (`parts`). (openblack engine, Motor
	/// GPU 1) the fast path (step 2b) calls it again for the rows that change. `walk`: what the walk looked up once
	void WriteEntityRow(const ecs::Registry& registry, entt::entity entity, const RowParts& parts, WalkFacts& walk,
	                    const components::Mesh& mesh, const components::Transform& transform, uint32_t idx,
	                    bool drawBoundingBox);
	/// The classes of the walk's row `row`, an `entity`: the last walk's when that row was the same entity and no layout
	/// mark came since, else found again and kept for the next walk
	void RowClassesChangedFor(entt::entity entity) override;
	[[nodiscard]] RowClasses ClassesOfRow(const ecs::Registry& registry, uint32_t row, entt::entity entity,
	                                      const WalkFacts& walk);

	/// The mesh atoms of the particle effects this frame (Particles/Creators/Mesh.h), drawn as instances of their mesh
	std::vector<particles::mesh_atoms::Instance> _particleMeshes;
	/// The first row after the entities' ranges: where the PSys mesh atoms' range starts
	uint32_t _entityRowsEnd {0};
	/// The walk's first pass's rows, kept between walks for their room
	std::vector<PlannedRow> _plannedRows;
	/// The second pass's shared writes, one list set per part of the pass (the rows cut into as many runs as it has
	/// threads), kept for their room
	/// (each made on its own, so that two runs written on two threads at once never share a cache line)
	std::vector<std::unique_ptr<RowSink>> _rowSinks;
	/// (debug, OPENBLACK_ROW_TIMING=1) each part's times, added up after the pass
	std::vector<std::array<int64_t, 7>> _partTimings;
	/// the pool the second pass's parts run on (MakeWorkerPool: its threads shared with the other pools), made at the
	/// first walk
	std::unique_ptr<WorkerPool> _walkPool;
	/// (debug, OPENBLACK_INSTANCE_VERIFY=1) the walks whose second pass made a storage or drew a random number, logged
	uint32_t _passTouchedLogged {0};
	/// Puts the second pass's shared writes into the context, in the rows' order
	void MergeRowSink(const RowSink& sink);
	/// (debug, OPENBLACK_ROW_TIMING=1: diagnostic only, never on in a speed run) the entity walks' time by part, in
	/// nanoseconds, of one row in 16: the rows' classes, parts and ranges; the whole row's writing; within it its matrix,
	/// its land light, its colours, the instance's bookkeeping between them and the rest after the colours. Logged every
	/// 600 walks, scaled to every row
	struct RowTiming
	{
		std::array<int64_t, 7> ns {};
		uint64_t rows {0};
		uint32_t walks {0};
	};
	RowTiming _rowTiming;
	/// (debug, OPENBLACK_REFILL_TRACE=1) the refills that found an entity with no room in its range, logged
	uint32_t _refillMissesLogged {0};
	/// The land's blocks this PrepareDraw (land_light::BlocksOf); none without a land
	std::optional<std::array<uint8_t, 32 * 32>> _landBlocks;
	/// The things the computer players' hands hold and the points they are drawn at this frame (none casts a static
	/// shadow), taken once per PrepareDraw
	std::vector<std::pair<entt::entity, glm::vec3>> _computerHeld;
	/// Each computer player's draw of what its hand holds, by the player's entity, kept from frame to frame
	std::unordered_map<entt::entity, computer_hand::HeldDraw> _computerHeldDraws;
	/// The colour and specular each village totem's plinth and icon were drawn with (the land's light at its origin,
	/// hazed at its depth), as the last frame that drew them left them, for its see-through copy; and this frame's
	std::unordered_map<entt::entity, graphics::haze::ObjectColours> _totemLights;
	std::unordered_map<entt::entity, graphics::haze::ObjectColours> _totemLightsNow;
	/// Each citadel heart's own specular colour (heart_fade::Specular): what the last frame's draw left, which this
	/// frame's rows take, and what this frame's draw leaves for the next
	std::unordered_map<entt::entity, uint32_t> _heartSpeculars;
	std::unordered_map<entt::entity, uint32_t> _heartSpecularsDrawn;
	/// The size each scaffold on a building site was left at by the last frame's draw, which this frame draws it at, and
	/// what this frame's draw leaves for the next (ecs::scaffold_ghost::ScaleOnSite)
	std::unordered_map<entt::entity, float> _scaffoldSizes;
	std::unordered_map<entt::entity, float> _scaffoldSizesNow;
	/// The trees' brightness this frame (ecs::TreeBrightness), asked at the first tree of a PrepareDraw
	std::optional<uint8_t> _treeBrightness;
	/// The day and night clock (the abodes' window colour), or null without one; taken once per PrepareDraw
	const DayNightClock* _dayNightClock {nullptr};
	/// Where the next row of a mesh goes in one of its ranges: the range and how many rows this walk wrote into it
	struct InstanceSlots
	{
		entt::id_type meshId;
		uint32_t offset;
		uint32_t count;
		uint32_t filled;
	};
	/// Every entity range of the draw lists, made at the start of each walk from them: by RowRange, then by mesh id
	std::vector<InstanceSlots> _instanceSlots;
	/// Where each RowRange starts in _instanceSlots (and, last, its end)
	std::array<uint32_t, k_RowRanges + 1> _rangeBegin {};
	/// The slot the last walk gave each row, by its place in the walk (entityRows), tried first for the row at the same
	/// place
	std::vector<uint32_t> _rowSlots;
	/// Each row's entity and its entry in entityInstances as the last walks left them, by its place in the walk
	/// (entityRows): the map keeps its entries in place until one is erased, which drops these (ForgetInstanceEntries)
	std::vector<std::pair<entt::entity, RenderContext::EntityInstance*>> _rowInstances;
	/// The kept pointers go, and RenderContext::shadowReceiverEntries is made again from the map
	void ForgetInstanceEntries() override;
	/// RenderContext::shadowReceiverEntries made again from entityInstances
	void MakeShadowReceiverEntries();
	/// An entry was added or erased, or an entry's receivesDynamicShadow changed, since shadowReceiverEntries was made
	bool _shadowReceiversStale {true};
	/// Each row's entity and its classes as the last walks found them, by its place in the walk (entityRows)
	std::vector<std::pair<entt::entity, RowClasses>> _rowClasses;
	/// Every row's classes are to be found again (a new registry, the instance check's build): the next walk empties
	/// _rowClasses first
	bool _rowClassesStale {true};
	/// The entities whose own classes may have changed since the walk that last found them (RowClassesChangedFor), by
	/// entity index (the entity itself, null for none), and the indices marked
	std::vector<entt::entity> _classMarks;
	std::vector<uint32_t> _classMarkList;
	[[nodiscard]] bool ClassesMarked(entt::entity entity) const;
};
} // namespace openblack::ecs::systems
