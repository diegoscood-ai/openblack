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
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/mat4x4.hpp>

#include "3D/AllMeshes.h"
#include "Common/WorkerPool.h"
#include "Common/WorkerPools.h"
#include "ECS/Components/Mesh.h"
#include "ECS/ComputerHand.h"
#include "ECS/Registry.h"
#include "Graphics/Haze.h"
#include "Graphics/RowFrameInputs.h"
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
	/// each row's tree sway (0 none, 1 the GPU's, 2 the CPU's), by its place in the walk less firstRow
	std::vector<uint8_t> sway;
	/// the places in the walk of the rows this list set holds, first and end: its lists hold only theirs, kept until
	/// the next write of those rows (the lists keyed by a row's index or entity are told apart by them, the others carry
	/// the row's place)
	uint32_t firstRow {0};
	uint32_t endRow {0};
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
		instances.clear();
		gpuSwayedTrees = 0;
		cpuSwayedTrees = 0;
		sway.clear();
		firstRow = 0;
		endRow = 0;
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
	/// the frame's inputs its planning read (graphics::row_inputs)
	graphics::row_inputs::Mask inputs;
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
	/// (the frame's rows are written again: a refill, not a new layout)
	void PropsChanged() override
	{
		_propsChanged = true;
		_renderContext.dirty = true;
	}
	/// (every row of the frame is walked again: the rows before the props' block do not keep their places)
	void PropGoneMovedOthers() override
	{
		_propsMovedOthers = true;
		LayoutMarksUnsure();
	}
	/// After a checked walk that fitted: each prop mesh's range's desc takes the count of rows the walk filled it with
	void FollowSpareCounts();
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
	/// the bounding box row), from the components the walk looked up for it (`parts`). (openblack engine, Motor
	/// GPU 1) the fast path (step 2b) calls it again for the rows that change. `walk`: what the walk looked up once
	/// The first pass's work for one drawn entity: its row's classes and parts, its range slot and index in walk order
	/// (the range's next), added to the planned rows and the entity rows; `fits` turned off by a refill (`check`) that
	/// finds no room for it
	void PlanRow(const ecs::Registry& registry, entt::entity entity, const components::Mesh& intactMesh,
	             const components::Transform& transform, WalkFacts& walk, bool check, bool& fits, uint8_t level);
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
	/// The other entities each row's write read (Registry::RecordReads): the first pass's and each run's of the
	/// second, merged after it into the edges by source (the entity read, then the row's entity), once each, so the rows
	/// that read an entity are found when it changes
	ecs::RowReads _planReads;
	std::vector<ecs::RowReads> _partReads;
	std::vector<std::pair<entt::entity, entt::entity>> _readsBySource;
	/// (debug, OPENBLACK_INSTANCE_VERIFY=1) the writes since the edges' kinds were last logged
	uint32_t _readsLogWrites {0};
	void MergeRowReads();
	/// The frame's inputs the rows read that are not entities (graphics::row_inputs): their versions, noted once a write
	/// at its start (the trees' brightness once the first pass has taken it), and the inputs each row's write read, by
	/// the planned row as the runs wrote them, then by the row's place in the walk (entityRows) after the pass
	graphics::row_inputs::FrameInputs _frameInputs;
	std::vector<graphics::row_inputs::Mask> _plannedInputs;
	std::vector<graphics::row_inputs::Mask> _rowFrameInputs;
	/// (the bytes of the inputs kept in maps and lists, laid out in order for their note, kept for their room)
	std::vector<uint32_t> _inputBytes;
	/// (debug, the instance verify) the land cells' copies and change count at the last note
	std::vector<uint8_t> _landCellsVerifyTexels;
	uint64_t _landCellsVerifyChanges {0};
	/// Notes every input's value but the trees' brightness, at the start of a write
	void NoteFrameInputs();
	/// The rows' masks by their place in the walk, and the profile's counts
	void MergeRowFrameInputs();
	/// (debug, the profile window) each row's entity by its place in the walk, as the last write with its frame inputs
	/// noted left it
	std::vector<entt::entity> _rowEntitiesKept;
	/// (debug, the profile window) each entity's draw tile at the last estimate, by entity index
	std::vector<uint32_t> _lastTiles;
	/// (debug, the profile window) the rows a write of the changed rows alone would write this frame: the last write's
	/// rows whose entity is marked, that read a marked entity, or one of whose frame inputs moved (every row for a write
	/// of the layout, `refill` false, or a mark naming no entity)
	void CountRowEstimate(bool refill);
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
	std::optional<std::vector<uint8_t>> _landBlocks;
	/// its blocks a side (land_light::BlocksASideOf)
	int _landBlocksASide {32};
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
		/// of them, the carried props' (counted in a range with spare room only)
		uint32_t props {0};
		/// of them, those not drawn with the environment map (no components::EnvironmentMapped; spare room only)
		uint32_t unmapped {0};
		/// the rows it has room for: its count, or more for a range of a mesh with carried props (the props' spare room)
		uint32_t capacity;
		/// a range with the props' spare room: filled to at most its capacity, its desc's count following
		bool spare;
	};
	/// Every entity range of the draw lists, made at the start of each walk from them: by RowRange, then by mesh id
	std::vector<InstanceSlots> _instanceSlots;
	/// Whether a range filled by the walk is one a layout made now would give: filled to its count, or a range with spare
	/// room holding a carried prop, within its room and drawn with the environment map as it was laid out
	[[nodiscard]] bool SlotFitsLayout(const InstanceSlots& rows) const;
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

	/// (on by default; OPENBLACK_ROWS_INCREMENTAL=0 turns it off) A refill that writes only the rows whose entity was marked,
	/// that read a marked entity, or one of whose frame inputs moved (graphics::row_refill), into the places and lists the last
	/// write left (docs/wiki/rendering/object-draw-list.md). False, with nothing written, when it cannot: the whole refill runs
	/// then
	/// `limit`: only the rows before it (the carried props' frame, WritePropsFrom writes the rest); with `writtenIdx`,
	/// the written rows' indices are given back and the upload's test is left to the caller
	bool WriteChangedRows(const ecs::Registry& registry, bool drawBoundingBox,
	                      uint32_t limit = std::numeric_limits<uint32_t>::max(), std::vector<uint32_t>* writtenIdx = nullptr);
	/// A frame whose carried props came or went, after WriteChangedRows wrote the changed rows before `from` (`written`
	/// their indices): the rows from `from` (the block holding the first prop) planned and written again, every row's
	/// list kept before it and made again from it, as a whole walk leaves them (docs/wiki/rendering/object-draw-list.md).
	/// False when a range has no room or a kept row's thing changed: the caller lays everything out again
	bool WritePropsFrom(const ecs::Registry& registry, bool drawBoundingBox, uint32_t from, std::vector<uint32_t> written);
	/// What the last whole write leaves for WriteChangedRows: each row's place by its index and by its entity, the
	/// blocks' land light folds
	void KeepForChangedRows();
	/// The first pass's planning of one row (PlanHeadOf)
	struct RowPlanHead;
	/// The facts every row's write takes, once a write
	[[nodiscard]] WalkFacts WalkFactsOf(const ecs::Registry& registry);
	/// The first pass's planning of one row: its classes and parts, its drawn model, its range and slot
	[[nodiscard]] RowPlanHead PlanHeadOf(const ecs::Registry& registry, entt::entity entity, const components::Mesh& intactMesh,
	                                     WalkFacts& walk, uint8_t level, uint32_t row, bool freshClasses = false);
	/// A row set's instance entries into entityInstances (MergeRowSink's part)
	void MergeRowInstances(const RowSink& sink);
	/// (debug, --debug, a write of the changed rows alone) a few rows it did not write, written again into scratch
	/// rows and compared with the drawn ones: a difference is a change no mark named
	void SampleUnwrittenRows(const ecs::Registry& registry, const WalkFacts& walk, std::span<const uint8_t> written);
	/// Where a scratch row's entries differ from the drawn ones (the maps by index, its instance entry, its mesh's land
	/// light): none when they agree
	[[nodiscard]] std::string DrawnEntriesDiffer(const RowSink& scratch, uint32_t row, uint32_t idx, entt::entity entity) const;
	/// The snapshot a write of the changed rows alone is compared with the whole refill by
	/// (OPENBLACK_ROWS_INCREMENTAL_VERIFY=1)
	struct ChangedRowsSnapshot;
	[[nodiscard]] std::unique_ptr<ChangedRowsSnapshot> SnapshotChangedRows() const;
	void CompareChangedRows(const ChangedRowsSnapshot& written, const ecs::Registry& registry);
	/// (OPENBLACK_ROWS_INCREMENTAL_VERIFY=1) what a write of the changed rows alone keeps for the next, taken before the
	/// whole refill that checks it and put back after, so the writes of the changed rows alone go on from each other as
	/// in play while the whole refill is only drawn and compared
	struct ChangedRowsChain;
	[[nodiscard]] std::unique_ptr<ChangedRowsChain> TakeChangedRowsChain() const;
	/// (debug, OPENBLACK_INSTANCE_VERIFY=1) the members the instance check's build writes that a later walk reads
	struct WalkState;
	[[nodiscard]] std::unique_ptr<WalkStateKept> KeepWalkState() const override;
	void PutBackWalkState(WalkStateKept& kept) override;
	void PutBackChangedRowsChain(ChangedRowsChain& chain);
	/// (OPENBLACK_ROWS_INCREMENTAL_VERIFY=1) a carried props' frame's lists by place (WritePropsFrom), taken before the
	/// whole refill that checks it, against the whole refill's: the first difference logged
	void ComparePropsChain(const ChangedRowsChain& props) const;
	/// this frame's rows were written by WritePropsFrom (the verify compares its lists), from that row
	bool _propsPathWritten {false};
	uint32_t _propsFrom {0};
	/// (debug) the props' verify differences logged
	mutable uint32_t _propsChainLogged {0};
	[[nodiscard]] bool ClearsRowColoursItself() const override;
	bool _keptForChangedRows {false};
	/// the frame's inputs were noted this frame by a write of the changed rows alone (WriteChangedRows)
	bool _inputsNoted {false};
	uint32_t _keptBlocks {0};
	/// the last write of the changed rows alone: the rows it wrote, the inputs that moved
	std::vector<uint8_t> _changedRows;
	graphics::row_inputs::Mask _changedMoved {0};
	bool _anyTreeKept {false};
	std::vector<uint32_t> _rowOfIdx;
	std::vector<uint32_t> _rowOfEntityIndex;
	std::vector<std::unique_ptr<RowSink>> _patchSinks;
	std::vector<ecs::RowReads> _patchReads;
	uint32_t _changedRowsLogged {0};
	/// (debug) the sampled check's differences logged, apart from the verify's, so neither hides the other
	uint32_t _checkedRowsLogged {0};
	/// (debug) the most of each kind of difference logged in a run
	static constexpr uint32_t k_DifferencesLogged = 200;
	uint32_t _sampleSeed {20261218u};
	/// Each row's entity and its classes as the last walks found them, by its place in the walk (entityRows)
	std::vector<std::pair<entt::entity, RowClasses>> _rowClasses;
	/// Every row's classes are to be found again (a new registry, the instance check's build): the next walk empties
	/// _rowClasses first
	bool _rowClassesStale {true};
	/// A carried prop was made or gone since the last write (PropsChanged)
	bool _propsChanged {false};
	/// A carried prop's destroy moved another thing's walk place since the last write (PropGoneMovedOthers)
	bool _propsMovedOthers {false};
	/// The first row of the last whole walk's carried props (they are walked last), none while no whole walk kept one
	uint32_t _firstPropRow {std::numeric_limits<uint32_t>::max()};
	/// The rows of each opaque instanced range of a mesh with carried props, its spare room included, by mesh id (made
	/// with the draw lists); the other ranges have room for their count alone
	std::unordered_map<entt::id_type, uint32_t> _slotCapacity;
	/// The entities whose own classes may have changed since the walk that last found them (RowClassesChangedFor), by
	/// entity index (the entity itself, null for none), and the indices marked
	std::vector<entt::entity> _classMarks;
	std::vector<uint32_t> _classMarkList;
	[[nodiscard]] bool ClassesMarked(entt::entity entity) const;
};
} // namespace openblack::ecs::systems
