/*******************************************************************************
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
#include <map>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <entt/entity/entity.hpp>
#include <entt/fwd.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/LandLight.h"
#include "3D/LandMorph.h"
#include "Graphics/GraphicsHandle.h"
#include "Graphics/Mesh.h"
#include "Graphics/RowMap.h"
#include "Visual/RenderModes.h"

namespace openblack::particles
{
struct Atom;
enum class DrawPath : uint8_t;
} // namespace openblack::particles

namespace openblack::ecs::systems
{
struct RenderContext
{
	RenderContext();
	~RenderContext();
	std::unique_ptr<graphics::Mesh> boundingBox;
	std::unique_ptr<graphics::Mesh> streams;
	std::unique_ptr<graphics::Mesh> footpaths;
	std::unique_ptr<graphics::Mesh> footprints;

	struct InstancedDrawDesc
	{
		InstancedDrawDesc(uint32_t offset, uint32_t count, bool morphWithTerrain)
		    : offset(offset)
		    , count(count)
		    , morphWithTerrain(morphWithTerrain)
		{
		}
		uint32_t offset;
		uint32_t count;
		bool morphWithTerrain;

		// The temple's: the world's draws leave them as they are made here and never read them
		/// The instances aren't seen in the reflection of the temple's main room
		bool hiddenFromReflection {false};
		/// The instances show the reflection through them, as the temple's floors do
		bool showsReflection {false};
		/// What their alpha over the reflection is multiplied by
		float floorOpacity {1.0f};
		/// Only the submeshes with joints are drawn, as the game draws the main room's doors
		bool onlyJoints {false};
		/// The submeshes with joints are drawn only while their joints turn: the side rooms' copies of their doors
		bool hideShutJoints {false};
		/// The instances are of a temple room the player isn't in, which gives way where it overlaps the room they are in
		bool behindCurrentRoom {false};
		/// The instances are drawn as each primitive's material says: blended and writing depth or not
		bool materialBlending {false};
		/// The instances are all blended by their materials, so they are drawn after the opaque ones
		bool translucent {false};
		/// How far the instances' textures have slid across them
		glm::vec2 uvOffset {0.0f};
		/// Textures some of the submeshes are drawn with in place of their skins, by submesh: the temple's scrolls
		std::vector<std::pair<uint32_t, graphics::TextureHandle>> subMeshTextures;
		/// The rectangles of their textures some of those submeshes are drawn through (the challenge room's pictures on
		/// their sheets), by submesh: low corner, then high corner
		std::vector<std::pair<uint32_t, glm::vec4>> subMeshUvRects;
		/// Colours added to some of the submeshes, by submesh: the temple's controls glowing under the cursor
		std::vector<std::pair<uint32_t, glm::vec3>> subMeshGlows;
		/// Submeshes left undrawn: the temple's buttons draw one of each of their pairs
		std::vector<uint32_t> hiddenSubMeshes;
		/// The submeshes that are the temple room's controls, drawn by their controls' draw data
		std::vector<uint32_t> controlSubMeshes;
		/// The submeshes that are the room's buttons held down, sunk into their panels
		std::vector<uint32_t> heldButtonSubMeshes;
	};

	/// A list of cpu-side uniforms which is refilled at every \ref PrepareDraw.
	/// This vector will resize to the number of instances it manages
	/// but in practice, it should only grow its reserved memory.
	/// If debug bounding boxes are enabled, it will double in size to fit all
	/// bounding boxes in the second half of the list.
	std::vector<glm::mat4> instanceUniforms;
	/// The fifth column of every instance (i_data4), at the same indices: the object's tint, colour and specular fields
	/// packed by argb_colour::PackInstanceTint / Colour / Specular / Window (src/Graphics/ArgbColour.h), zero for the land
	/// light alone. Zeroed before every refill; instanceUniformBuffer holds the two interleaved (80 bytes each).
	std::vector<glm::vec4> instanceColours;
	/// Stores information for rendering which is prepared at \ref PrepareDraw.
	std::map<entt::id_type, const InstancedDrawDesc> instancedDrawDescs;
	/// Same for entities with a components::Alpha (drawn blended after the opaque ones). Their opacity travels in the
	/// unused w of the first column of the model matrix, as 1 - alpha so that opaque instances keep 0 there.
	std::map<entt::id_type, const InstancedDrawDesc> translucentDrawDescs;
	/// (openblack) the opaque entities with components::NeedsSorting (the held object): their own range, queued in the
	/// Z-sorter like a mesh with the sort flag (Renderer::DrawPass)
	std::map<entt::id_type, const InstancedDrawDesc> sortedOpaqueDrawDescs;
	/// The meshes every drawn entity of which has components::EnvironmentMapped: drawn with the first environment map,
	/// each primitive as its material says (graphics::material_stages), in whichever of the ranges above
	std::unordered_set<entt::id_type> environmentMappedMeshes;
	/// Every instance of an entity with components::NeedsSorting, fading ones too: queued whatever its mesh
	std::unordered_set<uint32_t> sortedInstances;
	/// The wind's lean of each tree slot as the last walk wrote its rows (graphics::tree_sway::Leans): the shader sways
	/// the rows by these, so a frame whose rows are not written again keeps them, as the CPU's rows kept theirs
	std::array<float, 16> treeLeans {};
	/// (frame stats) the last walk's trees swayed by the GPU (tree_sway) and by the CPU
	uint32_t gpuSwayedTrees {0};
	uint32_t cpuSwayedTrees {0};
	/// The instances (indices of instanceUniforms) of those that are PSys mesh atoms with UseAdditiveAlpha: material mode
	/// 13 (SRCALPHA / ONE, no Z write), Particles/Creators/Mesh.h
	std::unordered_set<uint32_t> additiveInstances;
	/// The opaque PSys mesh atoms drawn cut by a plane (a particle flag): out of instancedDrawDescs, drawn in
	/// Renderer::DrawPass (the cut-atom loop after DrawCutAboveWater) with graphics::sea_pass::CutAtoms
	std::map<entt::id_type, const InstancedDrawDesc> cutAtomDrawDescs;
	/// The translucent ones (in translucentDrawDescs): their instance indices, drawn cut from the sorted list
	std::unordered_set<uint32_t> cutAtomInstances;
	/// Every PSys mesh atom of this frame (particles::mesh_atoms::Instance) with its effect's draw path (particles::DrawPath),
	/// in mesh_atoms::Collect's order, refilled at every PrepareDraw. Its instance is in the old ranges (instancedDrawDescs,
	/// translucentDrawDescs, cutAtomDrawDescs) while particles::manager::k_DrawByPath is false, and in particleAtomDrawDescs
	/// only once it is true. Sorted: its own Z object at `key` (opaque, translucent or cut alike); Queued / Immediate: drawn at
	/// its place in its effect's items (particles::manager::OrderedEffect, by particleAtomIndex[atom]).
	struct ParticleInstance
	{
		uint32_t index; ///< Its instance in instanceUniforms / instanceColours / instancePoses
		entt::id_type meshId;
		particles::DrawPath path;
		uint32_t effect;             ///< The effect's id (particles::manager)
		const particles::Atom* atom; ///< The atom (Effect::DrawAtom::atom)
		glm::vec3 key;          ///< The object's translation
		bool translucent;       ///< Additive or faded with the global alpha (mesh_atoms::Instance::translucent)
		bool additive;          ///< Also in additiveInstances
		bool cut;               ///< Drawn cut by a plane (sea_pass::CutAtoms); also in cutAtomInstances
		/// The render mode every material takes instead of its own (mesh_atoms::Instance::mode)
		std::optional<graphics::render_modes::Mode> mode {};
		/// mesh_atoms::Instance::forcedAlphaRef, depthEqual and texture
		std::optional<uint8_t> forcedAlphaRef {};
		bool depthEqual {false};
		std::optional<entt::id_type> texture {};
		/// mesh_atoms::Instance::lightPoint: where it takes the land's light, none at its own place
		std::optional<glm::vec3> lightPoint {};
	};
	std::vector<ParticleInstance> particleAtoms;
	/// atom -> its index in particleAtoms
	std::unordered_map<const particles::Atom*, uint32_t> particleAtomIndex;
	/// With particles::manager::k_DrawByPath: the ranges of every PSys mesh atom, drawn by none of the other loops
	std::map<entt::id_type, const InstancedDrawDesc> particleAtomDrawDescs;
	/// Blended instances sorted at another point than their model matrix's translation (the one-shot orb, whose sort key
	/// is pushed toward the camera by its radius): instance index -> the point
	graphics::RowMap<glm::vec3> sortPoints;
	/// The burning trees' instances: instance index -> the ALPHAREF their draw forces on their alpha tested primitives
	/// (fire::graphic::TreeAlphaRef), refilled at every PrepareDraw
	graphics::RowMap<uint8_t> forcedAlphaRefs;
	/// The instances of an object with a status above 0 (a graveyard's graves stage, ecs::graveyard): instance index ->
	/// the status, whose parts of the model (graphics::mesh_status) are drawn over the instance; refilled at every
	/// PrepareDraw
	graphics::RowMap<uint8_t> objectStatuses;
	/// The ice over an instance drawn in a frozen look (the freeze phial's, creature_frozen_sheen::ObjectLookOf): its frozen
	/// amount and the colour the ice is drawn in (Renderer::DrawFrozenSheen)
	struct FrozenLook
	{
		float amount;
		uint32_t colour;
	};
	/// instance index -> its frozen look's ice; refilled at every PrepareDraw
	graphics::RowMap<FrozenLook> frozenLooks;
	/// Where each entity's model matrix is this frame
	struct EntityInstance
	{
		entt::id_type meshId;
		uint32_t index;
		bool morphWithTerrain;
		/// Takes dynamic shadows (off for trees, forests, some pots...): the hand's shadow
		bool receivesDynamicShadow;
		/// Its own model (components::Mesh), which meshId differs from where a finer one is drawn
		/// (components::DetailMesh): the reflection, the shadow and the culling read it
		entt::id_type ownMeshId {0};
	};
	/// Each instance row's own model (EntityInstance::ownMeshId), 0 for a row of no entity
	std::vector<entt::id_type> rowOwnMesh;
	/// Each instance row's height map version to melt on (MorphWithTerrain::heightMapVersion), k_CurrentHeightMap for
	/// the land as it is (every row but a snapshot morphable's made before a land change)
	static constexpr uint32_t k_CurrentHeightMap = UINT32_MAX;
	std::vector<uint32_t> rowHeightMapVersion;
	/// Each instance row's place to melt at when its model was moved off the place it was made on
	/// (MorphWithTerrain::meltPlace), none for every other row
	std::vector<std::optional<land_morph::MeltPlace>> rowMeltPlace;
	std::unordered_map<entt::entity, EntityInstance> entityInstances;
	/// The entries of entityInstances that receive dynamic shadows, by entity id (never the map's order, its hash's and
	/// its history's): what the renderer's shadow receivers walk (RendererShadows.cpp). Made again by the world's
	/// RenderingSystem whenever the map gains or loses an entry or an entry's receivesDynamicShadow changes; empty for
	/// the temple's
	std::vector<std::pair<entt::entity, const EntityInstance*>> shadowReceiverEntries;
	/// Every drawn entity's rows of this layout, in the write walk's order (RenderingSystem::WriteEntityRow): what
	/// the fast path rewrites without a new layout
	struct EntityRow
	{
		entt::entity entity;
		uint32_t index;       ///< instanceUniforms / instanceColours
		/// The object whose draw draws it (components::DrawnWith), itself when none, and its step in that draw
		entt::entity drawnBy {entt::null};
		uint8_t step {2};
	};
	std::vector<EntityRow> entityRows;
	/// The bones of the instances that are not entities: the PSys mesh atoms of a ParticleAnimCreator
	/// (Particles/Creators/Mesh.h), instance index -> the bones' model matrices, refilled at every PrepareDraw
	std::unordered_map<uint32_t, std::vector<glm::mat4>> instancePoses;
	/// Not an actual vertex buffer, but a dynamic general purpose buffer which
	/// stores uniform data as a GPU-side copy of \ref _instanceUniforms and
	/// which is populated in \ref PrepareDraw and consumed in \ref DrawModels.
	/// This buffer will resize if the size of \ref _instanceUniforms exceeds
	/// its allocated size. It will never shrink.
	/// The values stored are a list of uniforms (model matrix) needed for both
	/// the instances of entities and their bounding boxes.
	graphics::DynamicVertexBufferHandle instanceUniformBuffer;

	/// The instances are written again at the next PrepareDraw (Registry::SetDirty)
	bool dirty {true};
	/// Since the last write, the entities whose rows changed (Registry::SetDirty with an entity, a component's change),
	/// each once or more, and whether a change named none (every row); kept for a write of the changed rows alone
	std::vector<entt::entity> dirtyEntities;
	bool dirtyAll {true};
	/// The draw lists are made again at the next PrepareDraw (a component of the draw layout gained or lost,
	/// ecs::k_ChangesDrawLayout); without it a dirty frame writes the instances into the ranges they have
	bool layoutDirty {true};
	bool hasBoundingBoxes {false};
};

class RenderingSystemInterface
{
public:
	/// What the drawn entities look like or where they are changed: the instances are written again
	virtual void SetDirty() = 0;
	/// What one entity looks like or where it is changed: the instances are written again (by default as SetDirty)
	virtual void SetDirty(entt::entity /*entity*/) { SetDirty(); }
	/// The draw is prepared again at the next PrepareDraw for what is written whatever the rows (the effects' mesh
	/// atoms), with no entity's row named
	virtual void SetDrawDirty() { SetDirty(); }
	/// Which entities are drawn, or with which mesh or in which range, changed: the draw lists are made again
	virtual void SetLayoutDirty() = 0;
	/// The same, by a change of `subject` (a component of the layout gained or lost, the entity made or destroyed): by
	/// default as SetLayoutDirty
	virtual void SetLayoutDirtyFor(entt::entity /*subject*/) { SetLayoutDirty(); }
	/// An entity was made (Registry::Create); nothing by default
	virtual void EntityMade(entt::entity /*entity*/) {}
	/// A rarer component a drawn entity's row is asked about (ecs::k_ChangesRowClasses) was gained or lost: the rows'
	/// classes are found again at the next write walk; nothing by default
	virtual void SetRowClassesStale() {}
	/// A villager's carried prop was made or gone (ECS/CarriedProps.h): the props' rows, walked after every other
	/// thing's, may be walked again alone; nothing by default
	virtual void PropsChanged() {}
	/// A carried prop's destroy moved another thing's place in the rows' walk (its storage filled the gap with its last
	/// entry, not a prop): the props' rows are not walked again alone this frame; nothing by default
	virtual void PropGoneMovedOthers() {}
	/// The entity gained or lost a component its row's classes are made of: its row's are found again at the next walk
	virtual void RowClassesChangedFor(entt::entity /*entity*/) {}
	virtual void PrepareDraw(bool drawBoundingBox, bool drawFootpaths, bool drawStreams) = 0;
	[[nodiscard]] virtual const RenderContext& GetContext() = 0;
	virtual ~RenderingSystemInterface() = default;
};
} // namespace openblack::ecs::systems
