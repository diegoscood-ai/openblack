/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "RenderingSystem.h"

#include <cassert>
#include <cctype>
#include <cstddef>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#include <utility>

#include <entt/core/hashed_string.hpp>
#include <glm/gtx/transform.hpp>
#include <spdlog/spdlog.h>

#include "3D/Clouds.h"
#include "3D/DayNightClock.h"
#include "3D/FrameAnim.h"
#include "3D/L3DMesh.h"
#include "3D/LandIslandInterface.h"
#include "3D/LandLight.h"
#include "3D/LandLightTable.h"
#include "3D/MapCoords.h"
#include "3D/NightLights.h"
#include "3D/ObjectMatrix.h"
#include "3D/SnowCover.h"
#include "Camera/Camera.h"
#include "Common/GameRandom.h"
#include "Common/ProcessLogOnce.h"
#include "Creature/CreatureFizzLook.h"
#include "Creature/CreatureFrozenSheen.h"
#include "Creature/CreatureSpells.h"
#include "ECS/Abodes.h"
#include "ECS/AnimalAI.h"
#include "ECS/BuildingSites.h"
#include "ECS/CarriedProps.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Alpha.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/ComputerHand.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureSpells.h"
#include "ECS/Components/DetailMesh.h"
#include "ECS/Components/DrawMesh.h"
#include "ECS/Components/DrawnWith.h"
#include "ECS/Components/EnvironmentMapped.h"
#include "ECS/Components/Feature.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/Flowers.h"
#include "ECS/Components/Forest.h"
#include "ECS/Components/Hand.h"
#include "ECS/Components/HandDrawPose.h"
#include "ECS/Components/HandFxPart.h"
#include "ECS/Components/MagicShield.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Mobile.h"
#include "ECS/Components/ModDrawnDepth.h"
#include "ECS/Components/ModVariant.h"
#include "ECS/Components/MorphWithTerrain.h"
#include "ECS/Components/NeedsSorting.h"
#include "ECS/Components/NotDrawn.h"
#include "ECS/Components/ObjectColour.h"
#include "ECS/Components/OneOffSpellSeed.h"
#include "ECS/Components/Physics.h"
#include "ECS/Components/Poisoned.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/Scaffold.h"
#include "ECS/Components/SeeThrough.h"
#include "ECS/Components/SnowLevel.h"
#include "ECS/Components/SpecularColour.h"
#include "ECS/Components/SpellIcon.h"
#include "ECS/Components/Stream.h"
#include "ECS/Components/StreetLantern.h"
#include "ECS/Components/Temple.h"
#include "ECS/Components/TownDesireFlag.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/TreeRoots.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/Unlit.h"
#include "ECS/Components/VillageTotem.h"
#include "ECS/Components/Villager.h"
#include "ECS/Components/WorshipSite.h"
#include "ECS/ComputerHand.h"
#include "ECS/DrawList/DrawGate.h"
#include "ECS/DrawnMesh.h"
#include "ECS/Fields.h"
#include "ECS/Fire/FireEffect.h"
#include "ECS/GroundMarks.h"
#include "ECS/LandReseat.h"
#include "ECS/LayoutMarks.h"
#include "ECS/Life.h"
#include "ECS/MissionaryBoat.h"
#include "ECS/MobileDrawing.h"
#include "ECS/ObjectGhosts.h"
#include "ECS/ObjectPlacement.h"
#include "ECS/OutOfMapDraw.h"
#include "ECS/Registry.h"
#include "ECS/ScaffoldGhostRules.h"
#include "ECS/ShadowReceiver.h"
#include "ECS/SnowLevels.h"
#include "ECS/SuperVillager.h"
#include "ECS/Systems/DayNightClockSystemInterface.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/HeartbeatSystemInterface.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "ECS/Systems/PropRows.h"
#include "ECS/Systems/RenderFrameSystemInterface.h"
#include "ECS/Systems/VegetationInterface.h"
#include "ECS/ToBeDeleted.h"
#include "ECS/Town/Graveyard.h"
#include "ECS/Trees.h"
#include "EngineConfig.h"
#include "Fire/FireGraphic.h"
#include "Game.h"
#include "GameClock.h"
#include "Graphics/ArgbColour.h"
#include "Graphics/DebugLines.h"
#include "Graphics/DrawTiles.h"
#include "Graphics/GraphicsHandleBgfx.h"
#include "Graphics/Haze.h"
#include "Graphics/RowFrameInputs.h"
#include "Graphics/RowRefill.h"
#include "Graphics/ScaffoldGhosts.h"
#include "Graphics/ShaderManager.h"
#include "Graphics/TreeSway.h"
#include "Locator.h"
#include "Particles/Creators/Mesh.h"
#include "Particles/ParticleManager.h"
#include "Particles/Rules/SurfRevol.h"
#include "Profiler.h"
#include "RenderingSystemVerify.h"
#include "Resources/ResourcesInterface.h"
#include "Scenery/AppleBarrelDraw.h"
#include "Temple/HeartFade.h"
#include "Visual/DetailLevel.h"

using namespace openblack::ecs::systems;
using namespace openblack::ecs::components;

RenderingSystem::~RenderingSystem() = default;

namespace openblack::ecs::systems
{
/// The storages of `Components`, looked up once for a walk that adds and removes none of them (null where the registry
/// has none): Has and Get read an entity's as registry.AllOf and registry.TryGet do
template <typename... Components>
class StorageSet
{
public:
	[[nodiscard]] static StorageSet Of(const Registry& registry)
	{
		StorageSet set;
		set._sets = {registry.StorageIfAny<Components>()...};
		return set;
	}
	template <typename Component>
	[[nodiscard]] bool Has([[maybe_unused]] const Registry& registry, entt::entity entity) const
	{
		static_assert(IndexOf<Component>() < sizeof...(Components), "a component of the set");
		const bool has = Registry::Contains(_sets[IndexOf<Component>()], entity);
		assert(has == registry.AllOf<Component>(entity));
		return has;
	}
	template <typename Component>
	[[nodiscard]] const Component* Get([[maybe_unused]] const Registry& registry, entt::entity entity) const
	{
		static_assert(IndexOf<Component>() < sizeof...(Components), "a component of the set");
		const auto* found = Registry::TryGetIn<Component>(_sets[IndexOf<Component>()], entity);
		assert(found == registry.TryGet<const Component>(entity));
		return found;
	}

private:
	template <typename Component>
	[[nodiscard]] static constexpr size_t IndexOf()
	{
		constexpr std::array<bool, sizeof...(Components)> k_Same {std::is_same_v<Component, Components>...};
		for (size_t i = 0; i < k_Same.size(); ++i)
		{
			if (k_Same.at(i))
			{
				return i;
			}
		}
		return k_Same.size();
	}
	std::array<const entt::sparse_set*, sizeof...(Components)> _sets {};
};
/// The storages of the components a row's classes and parts read (RowClassesOf, RowPartsOf)
struct RowStorages:
    StorageSet<components::Alpha, components::Tree, components::Field, components::Abode, components::Feature, components::Pot,
               components::Villager, components::Creature, components::Hand, components::DeadTree, components::BigForest,
               components::MorphWithTerrain, components::NeedsSorting, components::DrawMesh, components::Unlit,
               components::Animal, components::OneOffSpellSeed, components::MagicShield, components::SpellIcon,
               components::DetailMesh, components::Temple, components::Scaffold, components::TreeRoots, components::UvScroll,
               components::SpellSeedGraphic, components::Graveyard, components::SuperVillager>
{
	[[nodiscard]] static RowStorages Of(const Registry& registry) { return {StorageSet::Of(registry)}; }
};

/// Where a row's body writes its row (RenderingSystem::WriteEntityRow): the context's lists by default, or a scratch
/// row (a check that writes a row again without touching the drawn ones). `first` is the index of the lists' first
/// entry
struct RowOutputs
{
	glm::mat4* uniforms {nullptr};
	glm::vec4* colours {nullptr};
	entt::id_type* ownMesh {nullptr};
	uint32_t* heightMapVersion {nullptr};
	std::optional<openblack::land_morph::MeltPlace>* meltPlace {nullptr};
	/// the debug boxes' rows (the uniforms' second half)
	glm::mat4* boxUniforms {nullptr};
	uint32_t first {0};

	[[nodiscard]] glm::mat4& Uniform(uint32_t idx) const { return uniforms[idx - first]; }
	[[nodiscard]] glm::vec4& Colour(uint32_t idx) const { return colours[idx - first]; }
	[[nodiscard]] entt::id_type& OwnMesh(uint32_t idx) const { return ownMesh[idx - first]; }
	[[nodiscard]] uint32_t& HeightMapVersion(uint32_t idx) const { return heightMapVersion[idx - first]; }
	[[nodiscard]] std::optional<openblack::land_morph::MeltPlace>& MeltPlace(uint32_t idx) const
	{
		return meltPlace[idx - first];
	}
	[[nodiscard]] glm::mat4& BoxUniform(uint32_t idx) const { return boxUniforms[idx - first]; }
};

/// What every row of one write walk asks the same of, looked up once at its start: the storages of the components a
/// row's light and shadow test (none while the registry has none; the walk adds no components), the missionaries'
/// boat
struct WalkFacts
{
	const entt::sparse_set* worshipSite;
	const entt::sparse_set* forest;
	const entt::sparse_set* flowers;
	const entt::sparse_set* templePart;
	const entt::sparse_set* handFxPart;
	const entt::sparse_set* desireFlag;
	const entt::sparse_set* drawnWith;
	/// the body's drawn matrix's (ecs::DrawnBodyModel)
	DrawnPoseStorages poses;
	/// missionary_boat::GetHull and missionary_boat::CarriesAnything
	entt::entity boatHull;
	bool boatCarries;
	/// (debug) OPENBLACK_ROW_TIMING=1, taken once a walk (RenderingSystem::RowTiming)
	bool rowTiming {false};
	/// (debug) where the row's parts' times go: the walk's part's (RenderingSystem::RowTiming's order)
	std::array<int64_t, 7>* timing {nullptr};
	/// the row's place in the walk (entityRows)
	uint32_t row {0};
	/// the row's classes' and parts' (RowClassesOf, RowPartsOf)
	RowStorages rows;
	/// components::ModDrawnDepth's (a mod's variant drawn lower than it stands); none without mods
	const entt::sparse_set* drawnDepth {nullptr};
	/// the draw out of the map's (out_of_map_draw::DrawnOutOfMap, HasItsOwnDraw)
	out_of_map_draw::Storages outOfMap {};
	/// the row's entity's own mesh, which the walk's view gave
	entt::id_type ownMesh {0};
	/// where the row's body puts what rows share (RowSink), put into the context after the walk's second pass
	RowSink* sink {nullptr};
	/// the rarer looks every row asks about: a village totem's, a gate's lamp's, the snow on a thing
	const entt::sparse_set* villageTotem {nullptr};
	const entt::sparse_set* gateLamp {nullptr};
	const entt::sparse_set* snowLevel {nullptr};
	/// the frame's inputs the row's write reads that are not entities, noted by the code that reads them
	graphics::row_inputs::RowInputs inputs {};
	/// where the row's body writes its row
	RowOutputs out {};
};

/// The first pass's planning of one row (RenderingSystem::PlanHeadOf)
struct RenderingSystem::RowPlanHead
{
	RowParts parts {};
	components::Mesh mesh {};
	RowRange range {RowRange::Instanced};
	/// the last walk's slot for the row's place, and the one found
	uint32_t hint {0};
	uint32_t slot {0};
	bool needsSorting {false};
	/// (debug) one of the rows OPENBLACK_ROW_TIMING times
	bool sampled {false};
};
} // namespace openblack::ecs::systems

namespace
{
using openblack::graphics::row_inputs::FrameInput;
using openblack::graphics::row_inputs::RowInputs;

/// Whether a mesh atom is drawn with DrawCutByPlane: a flag of the particle (copied from its creator), tested on both
/// the immediate and the sorted path, which then draw it cut by the plane instead of the plain draw:
/// particles::mesh_atoms::Instance::cutByPlane
[[nodiscard]] bool AtomCutByPlane(const openblack::particles::mesh_atoms::Instance& atom)
{
	return atom.cutByPlane;
}

/// A cut atom that also draws with the land colour would need the land-coloured tint under the cut's own light
/// (inferred, no effect known to set both): not ported, drawn as today
[[nodiscard]] bool AtomDrawnCut(const openblack::particles::mesh_atoms::Instance& atom)
{
	if (!AtomCutByPlane(atom))
	{
		return false;
	}
	if (atom.landscapeColour)
	{
		if (openblack::log_once::First("graphics/psys-atom-cut-with-land-colour"))
		{
			SPDLOG_LOGGER_WARN(
			    spdlog::get("graphics"),
			    "PSys mesh atom with DrawCutByPlane and DrawWithLandscapeColor: the cut is not ported, drawn uncut");
		}
		return false;
	}
	return true;
}

/// The graphics detail level the drawn models follow (the default one before the game's settings exist)
[[nodiscard]] uint8_t DetailLevelNow()
{
	return openblack::Locator::config::has_value() ? openblack::Locator::config::value().detailLevel
	                                               : openblack::graphics::detail_level::k_Default;
}

/// The model an entity's model passes draw (drawn_mesh::Of): the layout counts its ranges with it and the rows are
/// written with it, so that both find the same range. The Mesh stays the object's own (sizes, map cells, static
/// shadow, footprint)
Mesh DrawnMeshOf(const openblack::ecs::Registry& registry, entt::entity entity, const Mesh& mesh)
{
	auto drawn = openblack::ecs::drawn_mesh::Of(registry.TryGet<const DrawMesh>(entity), mesh,
	                                            registry.TryGet<const DetailMesh>(entity), DetailLevelNow());
	// a building of a mod's variant drawn whole with the variant's model (none without mods): drawing only
	if (openblack::Locator::modScripts::has_value() && registry.AllOf<openblack::ecs::components::Abode>(entity))
	{
		if (const auto* variant = registry.TryGet<const openblack::ecs::components::ModVariant>(entity); variant != nullptr)
		{
			drawn.id = openblack::ecs::drawn_mesh::VariantLook(
			    drawn.id, mesh.id, openblack::Locator::modScripts::value().VariantBuildingMesh(variant->index));
			return drawn;
		}
	}
	// a building drawn with one of the mods' looks of its mesh, by its place (none without mods): drawing only
	if (openblack::Locator::modScripts::has_value() && registry.AllOf<openblack::ecs::components::Abode>(entity))
	{
		if (const auto* transform = registry.TryGet<const Transform>(entity); transform != nullptr)
		{
			if (const auto look = openblack::Locator::modScripts::value().BuildingLook(
			        drawn.id, glm::vec2(transform->position.x, transform->position.z));
			    look.has_value())
			{
				drawn.id = *look;
			}
		}
	}
	return drawn;
}

/// Which of the draw layout's components an entity has (RowClasses)
[[nodiscard]] RowClasses RowClassesOf(const openblack::ecs::Registry& registry, entt::entity entity,
                                      const RowStorages& storages)
{
	RowClasses classes {
	    .alpha = storages.Has<Alpha>(registry, entity),
	    .tree = storages.Has<Tree>(registry, entity),
	    .field = storages.Has<Field>(registry, entity),
	    .abode = storages.Has<Abode>(registry, entity),
	    .feature = storages.Has<Feature>(registry, entity),
	    .pot = storages.Has<Pot>(registry, entity),
	    .villager = storages.Has<Villager>(registry, entity),
	    .creature = storages.Has<Creature>(registry, entity),
	    .hand = storages.Has<Hand>(registry, entity),
	    .deadTree = storages.Has<DeadTree>(registry, entity),
	    .bigForest = storages.Has<BigForest>(registry, entity),
	    .morphWithTerrain = storages.Has<MorphWithTerrain>(registry, entity),
	    .needsSorting = storages.Has<NeedsSorting>(registry, entity),
	    .drawMesh = storages.Has<DrawMesh>(registry, entity),
	    .unlit = storages.Has<Unlit>(registry, entity),
	    .animal = storages.Has<Animal>(registry, entity),
	    .orb = storages.Has<OneOffSpellSeed>(registry, entity),
	    .shield = storages.Has<MagicShield>(registry, entity),
	    .spellIcon = storages.Has<SpellIcon>(registry, entity),
	    .detailMesh = storages.Has<DetailMesh>(registry, entity),
	    .temple = storages.Has<Temple>(registry, entity),
	    .scaffold = storages.Has<Scaffold>(registry, entity),
	    .treeRoots = storages.Has<TreeRoots>(registry, entity),
	    .uvScroll = storages.Has<UvScroll>(registry, entity),
	    .spellSeedGraphic = storages.Has<SpellSeedGraphic>(registry, entity),
	    .graveyard = storages.Has<openblack::ecs::components::Graveyard>(registry, entity),
	    .superVillager = storages.Has<openblack::ecs::components::SuperVillager>(registry, entity),
	};
	return classes;
}

[[nodiscard]] RowClasses RowClassesOf(const openblack::ecs::Registry& registry, entt::entity entity)
{
	return RowClassesOf(registry, entity, RowStorages::Of(registry));
}

/// The row's components: those of its classes looked up only when it has them
[[nodiscard]] RowParts RowPartsOf(const openblack::ecs::Registry& registry, entt::entity entity, const RowClasses& classes,
                                  const RowStorages& storages)
{
	return {
	    .alpha = classes.alpha ? storages.Get<Alpha>(registry, entity) : nullptr,
	    .tree = classes.tree ? storages.Get<Tree>(registry, entity) : nullptr,
	    .field = classes.field ? storages.Get<Field>(registry, entity) : nullptr,
	    .abode = classes.abode ? storages.Get<Abode>(registry, entity) : nullptr,
	    .feature = classes.feature ? storages.Get<Feature>(registry, entity) : nullptr,
	    .animal = classes.animal ? storages.Get<Animal>(registry, entity) : nullptr,
	    .pot = classes.pot ? storages.Get<Pot>(registry, entity) : nullptr,
	    .orb = classes.orb ? storages.Get<OneOffSpellSeed>(registry, entity) : nullptr,
	    .shield = classes.shield ? storages.Get<MagicShield>(registry, entity) : nullptr,
	    .spellIcon = classes.spellIcon,
	    .villager = classes.villager,
	    .creature = classes.creature,
	    .hand = classes.hand,
	    .deadTree = classes.deadTree,
	    .bigForest = classes.bigForest,
	    .morphWithTerrain = classes.morphWithTerrain,
	    .needsSorting = classes.needsSorting,
	    .drawMesh = classes.drawMesh ? storages.Get<DrawMesh>(registry, entity) : nullptr,
	    .detailMesh = classes.detailMesh ? storages.Get<DetailMesh>(registry, entity) : nullptr,
	    .unlit = classes.unlit,
	    .temple = classes.temple ? storages.Get<Temple>(registry, entity) : nullptr,
	    .scaffold = classes.scaffold ? storages.Get<Scaffold>(registry, entity) : nullptr,
	    .treeRoots = classes.treeRoots ? storages.Get<TreeRoots>(registry, entity) : nullptr,
	    .uvScroll = classes.uvScroll ? storages.Get<UvScroll>(registry, entity) : nullptr,
	    .spellSeedGraphic = classes.spellSeedGraphic ? storages.Get<SpellSeedGraphic>(registry, entity) : nullptr,
	    .graveyard = classes.graveyard ? storages.Get<openblack::ecs::components::Graveyard>(registry, entity) : nullptr,
	    .superVillager = classes.superVillager,
	};
}

[[nodiscard]] RowParts RowPartsOf(const openblack::ecs::Registry& registry, entt::entity entity)
{
	const auto storages = RowStorages::Of(registry);
	return RowPartsOf(registry, entity, RowClassesOf(registry, entity, storages), storages);
}

/// How a model's draw takes the land light (land_light::ObjectMode): the bilinear land light and the haze for most; a
/// tree the cell-shifted light, then the haze; a worship site and a spell icon the light of their cell without haze,
/// except a burning worship site (the fire's draw: bilinear and haze); a dove the full light without haze
/// ((inferred) every species of the Dove class draws with it).
/// The partly built draw of a building is the bilinear light without the haze (with a fire only the tint): it is taken
/// while the building is drawn as a building site, which for a Feature is the ArkDryDock while not built
/// (ecs/FeatureBuild.h), and a worship site or a totem not built yet. MissionaryBoat's hull gets the bilinear light
/// before its draw and no haze. A spell icon not built yet draws nothing (icon::UpdateBuiltDraw). Pending: an
/// abode drawn as a building site without a damage mesh takes the partly built mode (below); the repair part of a
/// damaged Abode
/// (partly built draw, no haze) is merged into its damage mesh, whose pieces take the haze, so the whole keeps it
/// (approximate); the boat's sailors and deck take their colour as a set colour (DrawColoursOf); the scaffold's phantom
/// building (cell-shifted light, no haze) is not drawn by openblack; a spell icon's specular colour branch (not read)
/// A spell icon drawn with a colour at its place, which takes the bilinear light with the haze: a town centre's (its
/// centre's draw), or one with a specular colour of its own (its own draw's white tint with it)
bool IconColouredAtPlace(const openblack::ecs::Registry& registry, entt::entity entity)
{
	if (registry.AllOf<TownCentreSpellIcon>(entity))
	{
		return true;
	}
	const auto* icon = registry.TryGet<const SpellIcon>(entity);
	return icon != nullptr && icon->specularColour != 0;
}

/// Whether the row is the missionaries' boat's hull: the boat read by that row alone
[[nodiscard]] bool IsBoatHull(entt::entity entity, WalkFacts& walk)
{
	if (entity != walk.boatHull)
	{
		return false;
	}
	walk.inputs.Read(FrameInput::MissionaryBoat);
	return true;
}

/// Whether `entity` has the component of `storage` (WalkFacts), as registry.AllOf<Component>
template <typename Component>
[[nodiscard]] bool Has([[maybe_unused]] const openblack::ecs::Registry& registry, const entt::sparse_set* storage,
                       entt::entity entity)
{
	const bool has = openblack::ecs::Registry::Contains(storage, entity);
	assert(has == registry.AllOf<Component>(entity));
	return has;
}

/// `fire`: the entity's fire (fire::Find), or null
openblack::land_light::ObjectLight LandLightOf(const openblack::ecs::Registry& registry, entt::entity entity,
                                               const RowParts& parts, WalkFacts& walk,
                                               const openblack::ecs::fire::FireEffect* fire)
{
	const bool worshipSite = Has<WorshipSite>(registry, walk.worshipSite, entity);
	const auto* feature = parts.feature;
	const bool super = parts.superVillager;
	const auto* seed = parts.spellSeedGraphic;
	const auto* animal = parts.animal;
	return openblack::land_light::ObjectLightOf({
	    .tree = parts.tree != nullptr,
	    // the partly built draw: an ArkDryDock not finished, or an abode drawn as a building site (IsDrawBuilding) and
	    // no damage mesh (with a fire only the tint); the hull's light, set before its draw; a SuperVillager's HD body
	    // (ecs/SuperVillager.h): its draw takes the bilinear light again, which rewrites the colour and the specular on
	    // every path, and no haze: the haze the villager's draw put there is gone. So does one drawn with its own high
	    // mesh (no HD file): the same draw. A worship site not built yet is drawn as a building site. A ground mark (an
	    // explosion's crater, an uprooted tree's mound): the marks' own draw takes the light at its place and queues the
	    // object with no haze (ecs::ground_marks)
	    .bilinearWithoutHaze =
	        (feature != nullptr && feature->type == openblack::FeatureInfo::ArkDryDock && feature->percentBuilt < 1.0f) ||
	        (parts.abode != nullptr && openblack::ecs::abodes::IsDrawBuilding(entity) &&
	         !openblack::ecs::abodes::DrawsDestructionMesh(entity)) ||
	        IsBoatHull(entity, walk) || super || (worshipSite && !openblack::ecs::abodes::IsBuilt(entity)) ||
	        (parts.morphWithTerrain && walk.inputs.Read(FrameInput::GroundMarks, openblack::ecs::ground_marks::IsMark(entity))),
	    .worshipSite = worshipSite,
	    // a built totem building, a town's or a script's puzzle totem, takes its cell's light like a worship site
	    .totem = parts.abode != nullptr && openblack::ecs::abodes::TypeOf(entity) == openblack::AbodeType::Totem,
	    .spellIcon = parts.spellIcon,
	    // a town centre's icon, drawn by its centre with the white tint at its place, and an icon with a specular colour
	    // (its charge's), drawn so by its own draw: the bilinear light with the haze
	    .iconColouredAtPlace = parts.spellIcon && IconColouredAtPlace(registry, entity),
	    // a player seed's mesh in an icon or a one-shot orb (Worship/SpellSeedGraphic.cpp)
	    .cellSeed = seed != nullptr && seed->landCellLight,
	    .burning = fire != nullptr,
	    .flyingAnimal = animal != nullptr && openblack::ecs::animal_ai::IsFlyingSpecies(animal->type),
	});
}
/// A village totem's model: its plinth (the entity with the VillageTotem) or its icon is itself; a see-through copy of
/// either is the model it copies (the copy's DrawnWith step: 0 the plinth, 1 the icon). Nothing for anything else
std::optional<entt::entity> TotemModelOf(const openblack::ecs::Registry& registry, entt::entity entity,
                                         const openblack::ecs::systems::WalkFacts& walk)
{
	const auto* own = openblack::ecs::Registry::TryGetIn<VillageTotem>(walk.villageTotem, entity);
	assert((own != nullptr) == registry.AllOf<VillageTotem>(entity));
	if (own != nullptr)
	{
		return registry.AllOf<SeeThrough>(entity) ? std::nullopt : std::optional(entity);
	}
	const auto* with = openblack::ecs::Registry::TryGetIn<DrawnWith>(walk.drawnWith, entity);
	assert(with == registry.TryGet<const DrawnWith>(entity));
	const auto* totem =
	    with != nullptr ? openblack::ecs::Registry::TryGetIn<VillageTotem>(walk.villageTotem, with->owner) : nullptr;
	assert(totem == (with != nullptr ? registry.TryGet<const VillageTotem>(with->owner) : nullptr));
	if (totem == nullptr)
	{
		return std::nullopt;
	}
	if (!registry.AllOf<SeeThrough>(entity))
	{
		return totem->icon == entity ? std::optional(entity) : std::nullopt;
	}
	return with->step == 0 ? std::optional(with->owner) : std::optional(totem->icon);
}
/// The colour fields an object's draw leaves in its 3D object this frame (argb_colour::PackInstance*): the tint t
/// (x the land light), or a set colour (instead of it), and the specular
struct DrawColours
{
	std::optional<uint32_t> tint;
	std::optional<uint32_t> colour;
	uint32_t specular {0};
	/// The tree draw's own product after the haze, argb_colour::PackInstanceTreeTint
	bool tintAfterHaze {false};
};
/// The draw of an object with a fire, shared by DeadTree, FelledTree, Rock, MultiMapFixed, SingleMapFixed,
/// MobileObject, WorshipSite, Totem, Living and Animal, and the partly built draw (the same pair as a tint): the tint =
/// the charring grey (alpha 0xFF), the specular = the fire's glow (alpha 0xFF)
DrawColours Burning(const openblack::ecs::fire::FireEffect& fire, RowInputs& inputs)
{
	namespace argb_colour = openblack::argb_colour;
	inputs.Read(FrameInput::GameClock);
	const uint32_t grey = openblack::ecs::fire::graphic::CharringGrey(fire);
	const auto glow = openblack::ecs::fire::graphic::CharringGlow(fire, static_cast<float>(openblack::game_clock::Turn()) +
	                                                                        openblack::game_clock::TurnFraction());
	return {argb_colour::Argb(grey, grey, grey, 0xFF), std::nullopt, argb_colour::Argb(glow.r, glow.g, glow.b, 0xFF)};
}
/// The release prediction's draw of its object: with a fire the white tint and the fire's glow as the specular (not the
/// charring grey of the object's own draw), otherwise the land light alone
DrawColours PredictionColours(const openblack::ecs::fire::FireEffect* fire, RowInputs& inputs)
{
	constexpr uint32_t k_White = 0xFFFFFFFFu;
	if (fire == nullptr)
	{
		return {};
	}
	return {k_White, std::nullopt, Burning(*fire, inputs).specular};
}
/// The draw out of the map's colours (out_of_map_draw::ColoursOf): the land light alone, the fire's charring grey and
/// glow, or the poison's pair; nothing for an object drawn by its own class's draw
std::optional<DrawColours> OutOfMapColours(openblack::ecs::out_of_map_draw::Colours colours,
                                           const openblack::ecs::fire::FireEffect* fire, RowInputs& inputs)
{
	using openblack::ecs::out_of_map_draw::Colours;
	switch (colours)
	{
	case Colours::LandLight:
		return DrawColours {};
	case Colours::Burning:
		return fire != nullptr ? Burning(*fire, inputs) : DrawColours {};
	case Colours::Poisoned:
	{
		const auto poison = openblack::ecs::life::PotPoisonColours(true, false);
		return DrawColours {poison->diffuse, std::nullopt, poison->specular};
	}
	case Colours::OwnDraw:
		break;
	}
	return std::nullopt;
}
/// What each class's draw passes as its tint, set colour and specular, for the classes openblack draws
/// through the instances (the fields' and trees' own tints stay at their call sites below)
/// `fire`: the entity's fire (fire::Find), or null
DrawColours DrawColoursOf(const openblack::ecs::Registry& registry, entt::entity entity, const RowParts& parts, WalkFacts& walk,
                          const openblack::ecs::fire::FireEffect* fire)
{
	namespace argb_colour = openblack::argb_colour;
	using openblack::AnimalInfo;
	constexpr uint32_t k_White = 0xFFFFFFFFu; // the white tint: every channel x 255 / 256
	const auto specularOf = [&registry, entity]() -> std::optional<uint32_t> {
		// the living's specular colour, tested as a whole with its alpha: the heal chakra writes alpha 0xFF, so its fade
		// frames with rgb 0 keep the component and take the white tint (Particles/Rules/Heal.cpp removes it only when
		// the chakra ends)
		if (const auto* specular = registry.TryGet<const SpecularColour>(entity); specular != nullptr)
		{
			return argb_colour::Argb(specular->colour.r, specular->colour.g, specular->colour.b);
		}
		return std::nullopt;
	};
	// The power-up bands: the spell graphic sets its colour and specular; the hand FX's band writes the same fields
	// directly. (inferred) no land light runs on the hand band between those writes and its draw, so both end as a set
	// colour
	if (const auto* colour = registry.TryGet<const ObjectColour>(entity); colour != nullptr)
	{
		return {std::nullopt, argb_colour::Argb(colour->rgb[0], colour->rgb[1], colour->rgb[2]), colour->specular};
	}
	// the missionaries' boat's people and things: the colour set on them before they are drawn
	if (const auto place = walk.boatCarries ? openblack::ecs::missionary_boat::PeopleLightOf(entity) : std::nullopt;
	    place.has_value())
	{
		// (the boat read by the rows of the people and things aboard)
		walk.inputs.Read(FrameInput::MissionaryBoat);
		const auto people = openblack::ecs::missionary_boat::PeopleColoursAt(
		    walk.inputs.Read(FrameInput::LandCells, openblack::land_light::GetCells()),
		    walk.inputs.Read(FrameInput::LandLightTable, openblack::land_light::CurrentTable()), *place);
		return {std::nullopt, people.colour, people.specular};
	}
	// the town centre's draw (the icons in its slots, while the centre's life > 0): always the white tint and the
	// icon's specular colour. (inferred) this is the write the frame keeps: the slot icon's own draw is the spell
	// icon's, and whether it also runs for the slot icons in the same frame (and after the town centre's) was not read
	if (parts.spellIcon && registry.AllOf<TownCentreSpellIcon>(entity))
	{
		const auto* icon = registry.TryGet<const SpellIcon>(entity);
		return {k_White, std::nullopt, icon != nullptr ? icon->specularColour : 0u};
	}
	// a spell icon's draw (the worship site's): the white tint only with a specular colour (the colour its charge adds,
	// the whole value with its alpha tested); without one the cell's light alone, and as a building site the partly
	// built draw
	if (parts.spellIcon)
	{
		if (const auto* icon = registry.TryGet<const SpellIcon>(entity); icon != nullptr && icon->specularColour != 0)
		{
			return {k_White, std::nullopt, icon->specularColour};
		}
		return {};
	}
	// the physical shield: the white tint, specular 0
	if (const auto* shield = parts.shield; shield != nullptr && shield->kind == MagicShield::Kind::Physical)
	{
		return {k_White, std::nullopt, 0};
	}
	// the one-shot orb (in the map or out of it): (alpha & 0xFF) << 24 | 0xFFFFFF, specular 0.
	// Its alpha is the caller's components::Alpha (see argb_colour::PackInstanceTint)
	if (parts.orb != nullptr)
	{
		return {k_White, std::nullopt, 0};
	}
	if (const auto* animal = parts.animal; animal != nullptr)
	{
		// the spell wolf: the colour alpha << 24 | 0xFFFFFF (the alpha is components::Alpha here), with a fire that
		// times the charring grey in the four channels (fire::graphic::CharredColour) and the glow, else that colour and
		// the living's specular
		if (animal->type == AnimalInfo::SpellWolf)
		{
			if (fire != nullptr)
			{
				namespace fire_graphic = openblack::ecs::fire::graphic;
				auto burning = Burning(*fire, walk.inputs);
				burning.tint = fire_graphic::CharredColour(k_White, fire_graphic::CharringGrey(*fire));
				return burning;
			}
			return {k_White, std::nullopt, specularOf().value_or(0)};
		}
		// an animal: the fire first, then a specular colour with the white tint, else the land light alone
		if (fire != nullptr)
		{
			return Burning(*fire, walk.inputs);
		}
		if (const auto specular = specularOf(); specular.has_value())
		{
			return {k_White, std::nullopt, *specular};
		}
		return {};
	}
	if (parts.villager)
	{
		// a living's or villager's draw: the fire, then a specular colour with the white tint, then a poisoned one with
		// the poison's pair, else the land light alone
		if (fire != nullptr)
		{
			return Burning(*fire, walk.inputs);
		}
		if (const auto specular = specularOf(); specular.has_value())
		{
			return {k_White, std::nullopt, *specular};
		}
		if (registry.AllOf<Poisoned>(entity))
		{
			return {openblack::ecs::life::k_PoisonDiffuse, std::nullopt, openblack::ecs::life::k_PoisonSpecular};
		}
		return {};
	}
	// a pot (in the map or out of it) or a food pile: a poisoned pot without a fire takes the poison's pair, otherwise
	// the MobileObject draw (the fire's, below)
	if (const auto* pot = parts.pot; pot != nullptr)
	{
		if (const auto poison = openblack::ecs::life::PotPoisonColours(pot->poisoned, fire != nullptr); poison.has_value())
		{
			return {poison->diffuse, std::nullopt, poison->specular};
		}
	}
	// a creature's body draw: frozen and not fizzed, its colour (the land's light at its origin, hazed) times the frozen
	// tint, its specular as it is; a fizzed body keeps its own colour (creature_fizz_look::BodyFrozenTinted)
	if (parts.creature)
	{
		const auto* spells = registry.TryGet<const openblack::ecs::components::CreatureSpells>(entity);
		if (spells != nullptr && openblack::creature_fizz_look::BodyFrozenTinted(spells->fizz, spells->freeze))
		{
			return {.tint = openblack::creature_spells::FrozenTint(spells->freeze), .tintAfterHaze = true};
		}
	}
	// the other classes with a fire (Burning). (inferred) every class drawn here that can burn goes through one of
	// those draws (the fire's, the partly built one) or carries the same pair inline (the spell wolf, above); the
	// creature and the hand do not; the damaged Abode's damage mesh takes its pair in BuildingDamageSystem::AppendDamageMeshes.
	// The draw out of the map's own pair is OutOfMapColours, the physics prediction object's PredictionColours and the
	// citadel heart's draw has its own pair (WriteEntityRow)
	if (fire != nullptr && parts.tree == nullptr && parts.field == nullptr && !parts.creature && !parts.hand)
	{
		return Burning(*fire, walk.inputs);
	}
	return {};
}
/// Whether a row receives the projected shadows that fall on objects (ECS/ShadowReceiver.h)
bool ReceivesDynamicShadow(const openblack::ecs::Registry& registry, entt::entity entity, entt::id_type meshId,
                           const RowParts& parts, const WalkFacts& walk)
{
	static constexpr auto k_PowerUpBand = entt::hashed_string("Power_Up_Band");
	return openblack::ecs::shadow_receiver::Receives({
	    .powerUpBand = meshId == k_PowerUpBand.value(),
	    .tree = parts.tree != nullptr || parts.deadTree || parts.bigForest,
	    .forest = Has<Forest>(registry, walk.forest, entity),
	    .hand = parts.hand,
	    .creature = parts.creature,
	    .orb = parts.orb != nullptr,
	    .shield = parts.shield != nullptr,
	    .flowers = Has<Flowers>(registry, walk.flowers, entity),
	    .templePart = Has<TempleInteriorPart>(registry, walk.templePart, entity),
	    .handFxPart = Has<HandFxPart>(registry, walk.handFxPart, entity),
	    .desireFlag = Has<TownDesireFlag>(registry, walk.desireFlag, entity),
	    .pot = parts.pot != nullptr ? std::optional(parts.pot->type) : std::nullopt,
	});
}
/// The land's height for the draw of what a computer hand holds, none without a land
class DrawGround final: public openblack::computer_hand::Ground
{
public:
	[[nodiscard]] float AltitudeAt(int32_t mapX, int32_t mapZ) const override
	{
		if (!openblack::Locator::terrainSystem::has_value())
		{
			return 0.0f;
		}
		return openblack::Locator::terrainSystem::value().GetHeightAt(
		    {openblack::map_coords::ToMetres(mapX), openblack::map_coords::ToMetres(mapZ)});
	}
};

/// (debug) the walk times one row in so many (RenderingSystem::RowTiming), so the timers cost little
constexpr size_t k_RowTimingEvery = 16;
/// The rows a run of the second pass writes, each run with its own lists of what its rows share: the rows' blocks
/// (to be measured against 128 and 512 with a write of the changed rows alone)
constexpr uint32_t k_RowBlock = 256;

/// Whether a switch's value turns it off: 0, false or off, in any case (an empty value too, so a script that writes the
/// name alone never runs the other side unnoticed)
[[nodiscard]] bool SwitchedOff(std::string_view value)
{
	const auto lower = [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); };
	std::string text;
	std::ranges::transform(value, std::back_inserter(text), lower);
	return text.empty() || text == "0" || text == "false" || text == "off";
}

/// A refill writes only the changed rows (RenderingSystem::WriteChangedRows), unless OPENBLACK_ROWS_INCREMENTAL is 0,
/// false or off (debug: every row at every refill, the A/B's and the checks' other side); OPENBLACK_ROWS_INCREMENTAL_VERIFY=1
/// checks each such write against the whole refill. The side that runs is logged once, at the first refill
[[nodiscard]] bool RowsIncrementalVerifyOn()
{
	static const bool k_On = [] {
		const char* value = std::getenv("OPENBLACK_ROWS_INCREMENTAL_VERIFY");
		return value != nullptr && value[0] == '1';
	}();
	return k_On;
}
[[nodiscard]] bool RowsIncrementalOn()
{
	static const bool k_On = [] {
		const char* value = std::getenv("OPENBLACK_ROWS_INCREMENTAL");
		const bool on = value == nullptr || !SwitchedOff(value) || RowsIncrementalVerifyOn();
		if (const auto logger = spdlog::get("graphics"))
		{
			SPDLOG_LOGGER_INFO(logger, "Rows: a refill writes {}", on ? "the changed rows alone" : "every row");
		}
		return on;
	}();
	return k_On;
}
/// (debug) OPENBLACK_ROWS_INCREMENTAL_SHARE=<percent>: the most rows, in hundredths of all, a write of the changed rows
/// alone takes; above it the whole refill runs (to be measured: every write while it is 100)
[[nodiscard]] double RowsIncrementalShare()
{
	static const double k_Share = [] {
		const char* value = std::getenv("OPENBLACK_ROWS_INCREMENTAL_SHARE");
		return value != nullptr ? std::clamp(std::atof(value), 0.0, 100.0) / 100.0 : 1.0;
	}();
	return k_Share;
}
/// The rows the debug mode's check writes again each write of the changed rows alone
constexpr size_t k_SampledRows = 16;

/// (debug) whether OPENBLACK_ROW_TIMING=1 times the entity walks' parts (RenderingSystem::RowTiming)
bool RowTimingOn()
{
	static const bool k_On = [] {
		const char* value = std::getenv("OPENBLACK_ROW_TIMING");
		return value != nullptr && value[0] == '1';
	}();
	return k_On;
}

/// (debug, OPENBLACK_INSTANCE_VERIFY=1) what the second pass of the walk must leave as it was: the registry's storages
/// (the pass only reads; a storage made while threads read the registry is a race) and the game's random seeds and
/// draw counts (a draw there would follow the threads' order)
struct PassUntouched
{
	size_t storages {0};
	openblack::GameRandomSeeds seeds {};
	uint32_t crtSeed {0};
	uint32_t outsideStepDraws {0};

	[[nodiscard]] static PassUntouched Of(const openblack::ecs::Registry& registry)
	{
		PassUntouched now;
		registry.EachStorage([&now](auto, const auto&) { ++now.storages; });
		if (openblack::Locator::gameRandom::has_value())
		{
			const auto& random = openblack::Locator::gameRandom::value();
			now.seeds = random.Current();
			now.crtSeed = random.CrtSeed();
			now.outsideStepDraws = random.OutsideStepDraws();
		}
		return now;
	}
	[[nodiscard]] bool operator==(const PassUntouched& other) const
	{
		return storages == other.storages && seeds.synced == other.seeds.synced && seeds.local == other.seeds.local &&
		       crtSeed == other.crtSeed && outsideStepDraws == other.outsideStepDraws;
	}
};

/// (debug) a part's time added to `into` when it ends; nothing when `into` is null
class PartTimer
{
public:
	explicit PartTimer(int64_t* into)
	    : _into(into)
	    , _start(into != nullptr ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point {})
	{
	}
	PartTimer(const PartTimer&) = delete;
	PartTimer& operator=(const PartTimer&) = delete;
	~PartTimer() { Stop(); }
	void Stop()
	{
		if (_into != nullptr)
		{
			*_into += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - _start).count();
			_into = nullptr;
		}
	}

private:
	int64_t* _into;
	std::chrono::steady_clock::time_point _start;
};
} // namespace

void RenderingSystem::BeginPrepareDraw()
{
	// which blocks the land has, for where the rows' land light is the full light
	_landBlocks.reset();
	if (Locator::terrainSystem::has_value())
	{
		_landBlocks = land_light::BlocksOf(Locator::terrainSystem::value());
		_landBlocksASide = land_light::BlocksASideOf(Locator::terrainSystem::value());
	}
	// What each computer player's hand holds is drawn where its hand was as its last turn of steps began, through the
	// map grid (computer_hand::HeldDrawPoint); the frame's game time goes by only while it holds something. With the View
	// menu's smooth drawing (not as the original) it slides there from where the hand was a turn before
	std::vector<entt::entity> heldBefore;
	heldBefore.reserve(_computerHeld.size());
	for (const auto& [entity, point] : _computerHeld)
	{
		heldBefore.push_back(entity);
	}
	_computerHeld.clear();
	if (Locator::entitiesRegistry::has_value())
	{
		const auto& registry = std::as_const(Locator::entitiesRegistry::value());
		const DrawGround ground;
		const auto frameMs = openblack::game_clock::FrameGameMs();
		const bool smooth = Locator::config::has_value() && Locator::config::value().smoothDrawing;
		registry.Each<const ComputerHand>(
		    [this, &registry, &ground, frameMs, smooth](entt::entity player, const ComputerHand& hand) {
			    auto& draw = _computerHeldDraws[player];
			    if (hand.heldObject == entt::null || !registry.Valid(hand.heldObject))
			    {
				    return;
			    }
			    openblack::computer_hand::NewTurnsOfTheHand(draw, hand.turnStartPoint, hand.stepTurns - draw.turnsSeen, smooth);
			    draw.turnsSeen = hand.stepTurns;
			    const auto point = openblack::computer_hand::HeldDrawPoint(draw, frameMs);
			    _computerHeld.emplace_back(hand.heldObject, openblack::computer_hand::OnTheMapGrid(point, ground));
		    });
		std::erase_if(_computerHeldDraws, [&registry](const auto& entry) {
			return !registry.Valid(entry.first) || !registry.AllOf<ComputerHand>(entry.first);
		});
	}
	// a thing a computer player's hand took up or let go of is drawn at its own place again or at the hand's: its row
	// read whether it was held only while it was, so the change names it
	for (const auto entity : heldBefore)
	{
		if (std::ranges::find(_computerHeld, entity, &std::pair<entt::entity, glm::vec3>::first) == _computerHeld.end())
		{
			SetDirty(entity);
		}
	}
	for (const auto& [entity, point] : _computerHeld)
	{
		if (std::ranges::find(heldBefore, entity) == heldBefore.end())
		{
			SetDirty(entity);
		}
	}
	// the totems' lights the last frame left, for this frame's see-through copies
	for (const auto& [entity, light] : _totemLightsNow)
	{
		_totemLights.insert_or_assign(entity, light);
	}
	_totemLightsNow.clear();
	// the sizes the last frame's draw left the scaffolds on building sites at, which this frame draws them at
	_scaffoldSizes = std::exchange(_scaffoldSizesNow, {});
	if (Locator::entitiesRegistry::has_value())
	{
		const auto& registry = std::as_const(Locator::entitiesRegistry::value());
		std::erase_if(_totemLights, [&registry](const auto& entry) { return !registry.Valid(entry.first); });
	}
	_treeBrightness.reset();
	// the citadel hearts' own specular colours: this frame's rows take what the last frame's draw left (none once a heart
	// is no longer being destroyed, as its end clears it), and from three and a half seconds into its destruction each
	// heart's draw leaves its god's colour by the heartbeat for the next
	if (Locator::entitiesRegistry::has_value())
	{
		const auto& registry = std::as_const(Locator::entitiesRegistry::value());
		std::erase_if(_heartSpeculars, [&registry](const auto& entry) {
			const auto* temple = registry.Valid(entry.first) ? registry.TryGet<const Temple>(entry.first) : nullptr;
			return temple == nullptr || !temple->destroying;
		});
		_heartSpecularsDrawn = _heartSpeculars;
		const float turnFraction = openblack::game_clock::TurnFraction();
		registry.Each<const Temple>([this, turnFraction](entt::entity heart, const Temple& temple) {
			if (!temple.destroying)
			{
				return;
			}
			const float pulse = Locator::heartbeatSystem::has_value()
			                        ? Locator::heartbeatSystem::value().Pulse(temple.owner, turnFraction)
			                        : 0.0f;
			if (const auto specular = openblack::heart_fade::Specular(
			        temple.destructionClock, pulse,
			        openblack::particles::surf_revol::PlayerColour(static_cast<int>(temple.owner)));
			    specular.has_value())
			{
				_heartSpeculars.insert_or_assign(heart, *specular);
			}
		});
	}
	_dayNightClock = Locator::dayNightClock::has_value() ? &Locator::dayNightClock::value().Clock() : nullptr;
}

void RenderingSystem::SetLayoutDirty()
{
	// (a row's classes are its own entity's: they are found again for the entities that change, RowClassesChangedFor)
	RenderingSystemCommon::SetLayoutDirty();
}

void RenderingSystem::RowClassesChangedFor(entt::entity entity)
{
	if (entity == entt::null)
	{
		_rowClassesStale = true;
		return;
	}
	const auto index = static_cast<size_t>(entt::to_entity(entity));
	if (index >= _classMarks.size())
	{
		_classMarks.resize(index + 1, entt::null);
	}
	if (_classMarks[index] == entt::null)
	{
		_classMarkList.push_back(static_cast<uint32_t>(index));
	}
	else if (ecs::layout_marks::IndexReuseMakesClassesStale(_classMarks[index], entity,
	                                                        [this](entt::entity marked) { return MadeSinceLastWrite(marked); }))
	{
		// two entities of one index marked (one gone, another made), the first maybe with a row: every row's classes
		// are found again
		_rowClassesStale = true;
	}
	_classMarks[index] = entity;
}

bool RenderingSystem::ClassesMarked(entt::entity entity) const
{
	const auto index = static_cast<size_t>(entt::to_entity(entity));
	return index < _classMarks.size() && _classMarks[index] == entity;
}

void RenderingSystem::SetRowClassesStale()
{
	_rowClassesStale = true;
}

void RenderingSystem::PrepareDrawDescs(bool drawBoundingBox)
{
	// the rows move: what a write of the changed rows alone gave the upload to test is no longer theirs
	NewLayout();
	// (the props' coming and going is taken by this layout)
	_propsChanged = false;
	_propsMovedOthers = false;
	const auto& registry = Locator::entitiesRegistry::value();
	// OPENBLACK_INSTANCE_VERIFY's build, which a refill's rows are compared with, finds every row's classes again
	// (RenderingSystemCommon marks them before it); any other build keeps those of the rows whose entities did not change

	// Count number of instances
	uint32_t instanceCount = 0;
	// by mesh id: the ranges' offsets follow from the meshes and their counts alone, never from the order the walk met
	// them (so a carried props' frame, keeping the ranges it has, keeps those a layout made now would give)
	std::map<entt::id_type, std::pair<uint32_t, bool>> meshIds;
	std::unordered_map<entt::id_type, uint32_t> translucentIds;
	// fading meshes that follow the land (fields, piles) keep doing it while they fade (per mesh: any of its entities)
	std::unordered_map<entt::id_type, bool> translucentMorph;

	// The count starts at 0: seeding it with the sub-mesh index miscounted every mesh drawn from another sub-mesh than
	// the first, and a whole-mesh draw (-1) wrapped to 0 instances, so its row was read from stale instance data
	// A mesh is drawn with the environment map when every entity drawn with it has components::EnvironmentMapped
	std::unordered_map<entt::id_type, bool> environmentMapped;
	const auto markEnvironment = [&environmentMapped, &registry](entt::id_type meshId, entt::entity entity) {
		const bool mapped = entity != entt::null && registry.AllOf<EnvironmentMapped>(entity);
		const auto [found, added] = environmentMapped.try_emplace(meshId, mapped);
		found->second = found->second && mapped;
	};
	auto prep = [&meshIds, &instanceCount, &markEnvironment](const Mesh& mesh, bool morphWithTerrain, entt::entity entity) {
		auto count = meshIds.insert(std::make_pair(mesh.id, std::make_pair(0u, morphWithTerrain)));
		count.first->second.first++;
		instanceCount++;
		markEnvironment(mesh.id, entity);
	};
	// the meshes of the villagers' carried props, whose ranges keep spare room (prop_rows::Capacity)
	std::unordered_set<entt::id_type> propMeshes;

	// (the model passes count the drawn model, DrawnMeshOf; components::NotDrawn is out of them)
	registry.Each<const Mesh, const Transform>(
	    [&prep, &registry, &propMeshes](entt::entity entity, const Mesh& mesh, const Transform& /*unused*/) {
		    const auto& drawn = DrawnMeshOf(registry, entity, mesh);
		    prep(drawn, false, entity);
		    if (registry.AllOf<CarriedProp>(entity))
		    {
			    propMeshes.insert(drawn.id);
		    }
	    },
	    entt::exclude<MorphWithTerrain, TempleInteriorPart, Alpha, NotDrawn, NeedsSorting, Unavailable>);
	registry.Each<const Mesh, const Transform, const MorphWithTerrain>(
	    [&prep, &registry](entt::entity entity, const Mesh& mesh, const Transform& /*unused*/,
	                       const MorphWithTerrain& /*unused*/) { prep(DrawnMeshOf(registry, entity, mesh), true, entity); },
	    // TempleInteriorPart as the write walk below: a row counted and never written keeps an earlier frame's matrix
	    entt::exclude<TempleInteriorPart, Alpha, NotDrawn, NeedsSorting, Unavailable>);
	// the opaque ones with components::NeedsSorting (the held object): their own range, queued like a mesh that asks
	// to be sorted; following the land per mesh, as the others
	std::unordered_map<entt::id_type, std::pair<uint32_t, bool>> sortedOpaqueIds;
	registry.Each<const Mesh, const Transform, const NeedsSorting>(
	    [&registry, &sortedOpaqueIds, &instanceCount, &markEnvironment](entt::entity entity, const Mesh& mesh,
	                                                                    const Transform& /*unused*/) {
		    const auto drawn = DrawnMeshOf(registry, entity, mesh).id;
		    markEnvironment(drawn, entity);
		    auto count = sortedOpaqueIds.insert(std::make_pair(drawn, std::make_pair(0u, false)));
		    count.first->second.first++;
		    count.first->second.second = count.first->second.second || registry.AllOf<MorphWithTerrain>(entity);
		    ++instanceCount;
	    },
	    entt::exclude<TempleInteriorPart, Alpha, NotDrawn, Unavailable>);
	registry.Each<const Mesh, const Transform, const Alpha>(
	    [&registry, &translucentIds, &translucentMorph, &instanceCount,
	     &markEnvironment](entt::entity entity, const Mesh& mesh, const Transform& /*unused*/, const Alpha& /*unused*/) {
		    const auto drawn = DrawnMeshOf(registry, entity, mesh).id;
		    markEnvironment(drawn, entity);
		    ++translucentIds[drawn];
		    translucentMorph[drawn] = translucentMorph[drawn] || registry.AllOf<MorphWithTerrain>(entity);
		    ++instanceCount;
	    },
	    entt::exclude<TempleInteriorPart, NotDrawn, Unavailable>);

	// the particle effects' mesh atoms: opaque ones with the meshes, translucent ones with the fading meshes
	CollectMeshAtoms();
	// the opaque ones drawn with DrawCutByPlane get their own ranges (cutAtomDrawDescs), the translucent ones stay sorted.
	// Once the renderer draws by path (particles::manager::k_DrawByPath) all of them go to particleAtomDrawDescs instead: a
	// Sorted one is its own Z object at its translation, opaque or cut alike, a Queued / Immediate one an item of its effect
	// (RenderContext::particleAtoms)
	std::unordered_map<entt::id_type, uint32_t> cutAtomIds;
	std::map<entt::id_type, uint32_t> particleAtomIds;
	for (const auto& atom : _particleMeshes)
	{
		// a particle effect's mesh is never environment-mapped
		markEnvironment(atom.meshId, entt::null);
		if constexpr (openblack::particles::manager::k_DrawByPath)
		{
			++particleAtomIds[atom.meshId];
		}
		else if (atom.translucent)
		{
			++translucentIds[atom.meshId];
			translucentMorph.try_emplace(atom.meshId, false);
		}
		else if (AtomDrawnCut(atom))
		{
			++cutAtomIds[atom.meshId];
		}
		else
		{
			auto count = meshIds.insert(std::make_pair(atom.meshId, std::make_pair(0u, false)));
			count.first->second.first++;
		}
		++instanceCount;
	}

	// each prop mesh's spare room: the last layout's while its rows still fit it (so a layout made again of the same
	// things, the instance check's, lays the ranges out alike), else a quarter more than its rows (prop_rows::Capacity)
	std::unordered_map<entt::id_type, uint32_t> capacities;
	for (const auto meshId : propMeshes)
	{
		if (const auto found = meshIds.find(meshId); found != meshIds.end())
		{
			const auto count = found->second.first;
			const auto last = _slotCapacity.find(meshId);
			const auto capacity =
			    last != _slotCapacity.end() && last->second >= count ? last->second : prop_rows::Capacity(count);
			capacities.emplace(meshId, capacity);
			instanceCount += capacity - count;
		}
	}
	_slotCapacity = std::move(capacities);

	if (drawBoundingBox)
	{
		instanceCount *= 2;
	}

	// Recreate instancing uniform buffer if it is too small
	if (_renderContext.instanceUniforms.size() < instanceCount)
	{
		// Grow with headroom: particles change the instance count every frame, and each resize reallocates.
		ResizeInstances(instanceCount + instanceCount / 2 + 256);
	}

	// Determine uniform buffer offsets and instance count for draw
	uint32_t offset = 0;
	_renderContext.instancedDrawDescs.clear();
	for (const auto& [meshId, desc] : meshIds)
	{
		_renderContext.instancedDrawDescs.emplace(std::piecewise_construct, std::forward_as_tuple(meshId),
		                                          std::forward_as_tuple(offset, desc.first, desc.second));
		// a prop mesh's range keeps room after its rows: a prop made takes a row there with no new layout; its count
		// stays the rows drawn
		if (const auto capacity = _slotCapacity.find(meshId); capacity != _slotCapacity.end())
		{
			offset += capacity->second;
			continue;
		}
		offset += desc.first;
	}
	_renderContext.translucentDrawDescs.clear();
	_renderContext.additiveInstances.clear();
	for (const auto& [meshId, count] : translucentIds)
	{
		_renderContext.translucentDrawDescs.emplace(std::piecewise_construct, std::forward_as_tuple(meshId),
		                                            std::forward_as_tuple(offset, count, translucentMorph[meshId]));
		offset += count;
	}
	_renderContext.sortedOpaqueDrawDescs.clear();
	for (const auto& [meshId, desc] : sortedOpaqueIds)
	{
		_renderContext.sortedOpaqueDrawDescs.emplace(std::piecewise_construct, std::forward_as_tuple(meshId),
		                                             std::forward_as_tuple(offset, desc.first, desc.second));
		offset += desc.first;
	}
	_renderContext.environmentMappedMeshes.clear();
	for (const auto& [meshId, mapped] : environmentMapped)
	{
		if (mapped)
		{
			_renderContext.environmentMappedMeshes.insert(meshId);
		}
	}
	_renderContext.cutAtomDrawDescs.clear();
	_renderContext.cutAtomInstances.clear();
	for (const auto& [meshId, count] : cutAtomIds)
	{
		_renderContext.cutAtomDrawDescs.emplace(std::piecewise_construct, std::forward_as_tuple(meshId),
		                                        std::forward_as_tuple(offset, count, false));
		offset += count;
	}
	// the PSys mesh atoms last, in a range of their own: their count changes every frame, and the entities' ranges
	// before them do not move with it (RefillKeepingDescs lays them out again)
	_entityRowsEnd = offset;
	LayOutAtoms(particleAtomIds);
}

void RenderingSystem::CollectMeshAtoms()
{
	// the particle effects' mesh atoms, then the objects' ghosts drawn the same way (ecs::object_ghosts) and the
	// see-through ghost of a held scaffold's building (graphics::scaffold_ghosts), each a Z object of its own; the ones
	// whose mesh did not load are left out
	_particleMeshes = openblack::particles::mesh_atoms::Collect();
	auto ghosts = openblack::ecs::object_ghosts::Instances();
	_particleMeshes.insert(_particleMeshes.end(), std::make_move_iterator(ghosts.begin()),
	                       std::make_move_iterator(ghosts.end()));
	auto scaffoldGhosts = openblack::graphics::scaffold_ghosts::Instances();
	_particleMeshes.insert(_particleMeshes.end(), std::make_move_iterator(scaffoldGhosts.begin()),
	                       std::make_move_iterator(scaffoldGhosts.end()));
	// the apple barrel and its worm by the local player's storage pit (Scenery/AppleBarrelDraw.h)
	auto appleBarrel = openblack::apple_barrel::DrawnThisFrame();
	_particleMeshes.insert(_particleMeshes.end(), std::make_move_iterator(appleBarrel.begin()),
	                       std::make_move_iterator(appleBarrel.end()));
	std::erase_if(_particleMeshes,
	              [](const auto& atom) { return !openblack::Locator::resources::value().GetMeshes().Contains(atom.meshId); });
}

void RenderingSystem::LayOutAtoms(const std::map<entt::id_type, uint32_t>& particleAtomIds)
{
	uint32_t offset = _entityRowsEnd;
	_renderContext.particleAtomDrawDescs.clear();
	for (const auto& [meshId, count] : particleAtomIds)
	{
		_renderContext.particleAtomDrawDescs.emplace(std::piecewise_construct, std::forward_as_tuple(meshId),
		                                             std::forward_as_tuple(offset, count, false));
		offset += count;
	}
}

/// One entity's instance row: the write walk's body, moved unchanged
void RenderingSystem::WriteEntityRow(const ecs::Registry& registry, entt::entity entity, const RowParts& parts, WalkFacts& walk,
                                     const Mesh& mesh, const Transform& transform, uint32_t idx, bool drawBoundingBox)
{
	const auto* alpha = parts.alpha;
	// the fire is asked once for the row's light and colours
	const auto* fire = ecs::fire::Find(entity);
	// (an entity's own fire: read by the rows of the entities that have one)
	if (fire != nullptr)
	{
		walk.inputs.Read(FrameInput::FireStore);
	}
	// an orb's sort point, the one the context's sort points take for the row's index
	std::optional<glm::vec3> ownSortPoint;

	// villagers and animals are drawn where ECS/MobileDrawing puts them this frame (between turns, turning, on the slope)
	// a moving physics object at its pose between the last two turns (ECS/Physics), before all that;
	// with the slope shear, and a SuperVillager's own turn of its copy (ecs::DrawnBodyModel: ecs::DrawnModel, shared
	// with CarriedProps and the SuperVillagers)
	// T(p) R S with the position straight into the translation, as the original sets its matrices. It was
	// R T(p R) S, whose translation is R R^T p: a few ulp off p for a rotation, but far from it for the matrices that
	// are not one (the hand's bands while they fly, HandMagicFX SetTransform;
	// the props of villagers on a slope, CarriedProps; the map shield between two turns, DrawPhysical)
	// the drawing's own pose: smooth between turns (openblack's chosen difference, ECS/MobileDrawing.h)
	const bool timed = walk.rowTiming && (walk.row % k_RowTimingEvery) == 0;
	PartTimer matrixTime(timed ? &(*walk.timing)[2] : nullptr);
	auto modelMatrix = openblack::ecs::DrawnBodyModel(registry, entity, transform, openblack::ecs::PoseOf::Drawing, walk.poses);
	// a mod's variant drawn lower than it stands (sdk.world.set_drawn_depth): this matrix alone, not the placement the
	// game's logic reads
	if (const auto* depth = ecs::Registry::TryGetIn<ModDrawnDepth>(walk.drawnDepth, entity); depth != nullptr)
	{
		modelMatrix[3].y -= depth->metres;
	}
	// a scaffold on a building site is drawn at the size the last frame's draw left it, and this frame's draw leaves it
	// its plan's size less one and a half times the share built for the next (ecs::scaffold_ghost::ScaleOnSite)
	if (const auto* scaffold = parts.scaffold;
	    scaffold != nullptr && scaffold->site != entt::null && scaffold->phantomMesh != 0)
	{
		walk.inputs.Read(FrameInput::ScaffoldSizes);
		if (const auto drawn = _scaffoldSizes.find(entity); drawn != _scaffoldSizes.end() && transform.scale.x != 0.0f)
		{
			modelMatrix = modelMatrix * glm::scale(glm::mat4(1.0f), glm::vec3(drawn->second / transform.scale.x));
		}
		// its building's ghost is placed at its map place every draw: one the land changed under while it stayed stands
		// at the altitude it was put at over the ground under it now
		if (const auto kept = openblack::ecs::land_reseat::KeptAltitude(registry, entity, transform.position);
		    kept.has_value() && openblack::Locator::terrainSystem::has_value())
		{
			walk.inputs.Read(FrameInput::Terrain);
			modelMatrix[3].y =
			    openblack::Locator::terrainSystem::value().GetHeightAt(glm::vec2(transform.position.x, transform.position.z)) +
			    *kept;
		}
		const auto building = openblack::ecs::building_sites::GetBuilding(scaffold->site);
		if (const auto* plan = registry.Valid(building) ? registry.TryGet<const Transform>(building) : nullptr; plan != nullptr)
		{
			walk.sink->scaffoldSizes.emplace_back(
			    entity,
			    openblack::ecs::scaffold_ghost::ScaleOnSite(openblack::ecs::abodes::GetPercentBuilt(building), plan->scale.x));
		}
	}
	// a tree's roots (drawn by the tree's draw): the tree's drawn matrix copied, its nine rotation elements times
	// TreeRoots::factor = 0.15 x the mesh extent, the translation as it is (glm::scale on the right touches columns 0-2
	// only). They are only drawn from a live tree (also out of the map and in the physics): with the tree gone they
	// are not drawn until HandTrees' erase_if destroys them. A zero matrix: the row is still counted and written
	// (count == write), and its triangles collapse, so nothing is rasterised
	if (const auto* roots = parts.treeRoots; roots != nullptr)
	{
		modelMatrix = openblack::ecs::IsAvailable(roots->tree) && registry.AllOf<Transform>(roots->tree)
		                  ? openblack::ecs::DrawnModel(registry, roots->tree, false) *
		                        glm::scale(glm::mat4(1.0f), glm::vec3(roots->factor))
		                  : glm::mat4(0.0f);
	}
	// the one-shot orb is drawn turned to the camera (Magic/Core/OneOffSpellSeed.cpp)
	if (const auto* orb = parts.orb; orb != nullptr)
	{
		// at its drawn place: in the hand, the hand's
		modelMatrix = glm::scale(glm::translate(openblack::ecs::DrawnPosition(registry, entity) + orb->facingOffset) *
		                             glm::mat4(orb->facing),
		                         transform.scale);
		if (alpha != nullptr)
		{
			walk.sink->sortPoints.emplace_back(idx, orb->sortPoint);
			ownSortPoint = orb->sortPoint;
		}
	}

	// a thing a computer player's hand holds is drawn at its own point for it, turned and scaled as it is
	const auto held = std::ranges::find(_computerHeld, entity, &std::pair<entt::entity, glm::vec3>::first);
	const bool computerHeld = held != _computerHeld.end();
	if (computerHeld)
	{
		// (read by the rows of the things held)
		walk.inputs.Read(FrameInput::ComputerHeld);
		modelMatrix[3] = glm::vec4(held->second, 1.0f);
	}

	matrixTime.Stop();
	walk.out.Uniform(idx) = modelMatrix;
	// the row's land light goes in its own instance (below), so that two kinds drawn with one mesh (a dead or felled
	// tree, drawn with the bilinear light, on a living tree's mesh; a burning worship site beside another) each take
	// theirs. The mesh keeps one mode for the rows with none of their own and the readout: a special mode over the plain
	// the hand's release prediction's object, drawn at its predicted pose: the prediction's own draw lights it with the
	// land's bilinear light at its place and the haze whatever its class, and gives a burning one the white tint and its
	// fire's glow (PredictionColours, below). (not read) a predicted tree, dead tree or forest keeps its own draw
	const bool predicted =
	    !parts.unlit && Locator::dynamicsSystem::has_value() && Locator::dynamicsSystem::value().IsPredictionObject(entity);
	// (the prediction read by its object's row alone: a prediction begun or ended marks its object's row)
	if (predicted)
	{
		walk.inputs.Read(FrameInput::Prediction);
	}
	// an object drawn out of the map (held by a hand or a creature, in the physics, carried by a tornado or a vortex) is
	// drawn by the draw out of the map, not by its class's own: the land's bilinear light at its place and the haze, and
	// that draw's own colours (OutOfMapColours, below), unless its class draws itself there (out_of_map_draw)
	const auto outOfMap =
	    predicted ? openblack::ecs::out_of_map_draw::Colours::OwnDraw
	              : openblack::ecs::out_of_map_draw::ColoursOf({
	                    .outOfMap = openblack::ecs::out_of_map_draw::DrawnOutOfMap(walk.outOfMap, entity, computerHeld),
	                    .ownDraw = parts.hand || openblack::ecs::out_of_map_draw::HasItsOwnDraw(walk.outOfMap, entity),
	                    .pot = parts.pot != nullptr,
	                    .poisoned = parts.pot != nullptr && parts.pot->poisoned,
	                    .burning = fire != nullptr,
	                });
	const bool drawnOutOfMap = outOfMap != openblack::ecs::out_of_map_draw::Colours::OwnDraw;
	PartTimer lightTime(timed ? &(*walk.timing)[3] : nullptr);
	const auto light = predicted || drawnOutOfMap ? openblack::land_light::ObjectLightOf({})
	                                              : LandLightOf(registry, entity, parts, walk, fire);
	lightTime.Stop();
	PartTimer instanceTime(timed ? &(*walk.timing)[5] : nullptr);
	// the entity's own model: the Mesh, which the pose, the pick, the shadow, the reflection and the culling read
	const RenderContext::EntityInstance instance {mesh.id, idx, parts.morphWithTerrain,
	                                              ReceivesDynamicShadow(registry, entity, mesh.id, parts, walk), walk.ownMesh};
	// (the three row lists are sized for every planned row before the second pass)
	walk.out.OwnMesh(idx) = instance.ownMeshId;
	// the land a snapshot morphable is melted on: the height map of before the land first changed since it was made
	const auto* morph = parts.morphWithTerrain ? registry.TryGet<const MorphWithTerrain>(entity) : nullptr;
	walk.out.HeightMapVersion(idx) =
	    morph != nullptr && morph->heightMapVersion.has_value() ? *morph->heightMapVersion : RenderContext::k_CurrentHeightMap;
	// and the place it is melted at, for one moved off the place it was made on
	const bool moved = morph != nullptr && morph->meltPlace.has_value() &&
	                   land_morph::MeltPlaceOf(ecs::object_placement::OwnOf(registry, entity).cells) != *morph->meltPlace;
	walk.out.MeltPlace(idx) = moved ? morph->meltPlace : std::nullopt;
	// the entity's entry kept in place from the last walk, or made (the ones no longer drawn go after the walk)
	// (through the last walk's pointer to it while this row was the same entity)
	walk.sink->instances.push_back({.row = walk.row, .entity = entity, .instance = instance});
	if (alpha != nullptr)
	{
		walk.out.Uniform(idx)[0][3] = 1.0f - glm::clamp(alpha->value, 0.0f, 1.0f);
	}
	// The w of the second column carries the texture offset (components::UvScroll): v + 4 x u in 1/256 steps
	if (const auto* scroll = parts.uvScroll; scroll != nullptr)
	{
		walk.out.Uniform(idx)[1][3] = openblack::graphics::frame_anim::PackUvOffset(scroll->u, scroll->v);
	}
	// The object's colour fields (colour, specular, window) in the fifth column (argb_colour::PackInstance*):
	// the class's own pair (DrawColoursOf), then the fields' and trees' tints below
	instanceTime.Stop();
	PartTimer coloursTime(timed ? &(*walk.timing)[4] : nullptr);
	auto colours = DrawColoursOf(registry, entity, parts, walk, fire);
	coloursTime.Stop();
	PartTimer tailTime(timed ? &(*walk.timing)[6] : nullptr);
	// a citadel heart's draw: its land light times its tint, white with its alpha, and its own specular colour as the
	// last frame's draw left it, whatever burns on it (heart_fade)
	if (const auto* temple = parts.temple; temple != nullptr)
	{
		walk.inputs.Read(FrameInput::HeartSpeculars);
		const auto specular = _heartSpecularsDrawn.find(entity);
		colours = {openblack::heart_fade::Tint(temple->fadeAlpha), std::nullopt,
		           specular != _heartSpecularsDrawn.end() ? specular->second : 0};
	}
	// a village totem's plinth and icon leave the land's light at their origin, hazed at its depth, for their
	// see-through copy, which is drawn with what they were left with the last frame they were drawn, or white with no
	// specular before they have been drawn
	if (const auto source = TotemModelOf(registry, entity, walk); source.has_value())
	{
		if (!registry.AllOf<SeeThrough>(entity))
		{
			const glm::vec3 origin(modelMatrix[3]);
			// (land_light::At reads the frame's cells with the table)
			walk.inputs.Read(FrameInput::LandCells);
			const auto sample = openblack::land_light::At(
			    walk.inputs.Read(FrameInput::LandLightTable, openblack::land_light::CurrentTable()), {origin.x, origin.z});
			const float depth =
			    Locator::camera::has_value()
			        ? graphics::haze::Depth(walk.inputs.Read(FrameInput::CameraView, Locator::camera::value().GetViewMatrix(
			                                                                             Camera::Interpolation::Current)),
			                                origin)
			        : 0.0f;
			walk.sink->totemLights.emplace_back(
			    entity, graphics::haze::LitAndHazed(walk.inputs.Read(FrameInput::HazeFrame, graphics::haze::Frame()), depth,
			                                        sample.diffuse, sample.specular));
		}
		else if (!Locator::config::has_value() ||
		         walk.inputs.Read(FrameInput::Config, Locator::config::value().totemCopyTakesSolidLight))
		{
			walk.inputs.Read(FrameInput::TotemLights);
			const auto totemLight = _totemLights.find(*source);
			const auto taken = graphics::haze::TakenFrom(totemLight != _totemLights.end()
			                                                 ? std::optional<graphics::haze::ObjectColours>(totemLight->second)
			                                                 : std::nullopt);
			colours = {std::nullopt, taken.colour, taken.specular};
		}
	}
	// a Norse gate's lamp: the gate's draw lights it at the land under the gate and hazes it at the gate's depth, then
	// hands both its lamps that colour and specular as they are, so the lamps take no light or haze of their own
	// (a gate's lamp only: the rows without one are told by the walk's storage)
	assert((ecs::Registry::TryGetIn<components::GateLamp>(walk.gateLamp, entity) != nullptr) ==
	       registry.AllOf<components::GateLamp>(entity));
	if (const auto gate = ecs::Registry::TryGetIn<components::GateLamp>(walk.gateLamp, entity) != nullptr
	                          ? openblack::ecs::draw_gate::LampLightOrigin(registry, entity)
	                          : std::nullopt;
	    gate.has_value())
	{
		// (land_light::At reads the frame's cells with the table)
		walk.inputs.Read(FrameInput::LandCells);
		const auto sample = openblack::land_light::At(
		    walk.inputs.Read(FrameInput::LandLightTable, openblack::land_light::CurrentTable()), {gate->x, gate->z});
		const float depth = Locator::camera::has_value()
		                        ? graphics::haze::Depth(
		                              walk.inputs.Read(FrameInput::CameraView,
		                                               Locator::camera::value().GetViewMatrix(Camera::Interpolation::Current)),
		                              *gate)
		                        : 0.0f;
		const auto lit = graphics::haze::LitAndHazed(walk.inputs.Read(FrameInput::HazeFrame, graphics::haze::Frame()), depth,
		                                             sample.diffuse, sample.specular);
		colours = {std::nullopt, lit.colour, lit.specular};
	}
	// the freeze phial's frozen look (components::SpellSeedGraphic::frozenLook): the land's light at its place, hazed,
	// times the frozen tint at its pulse is the colour it is drawn in; the ice drawn over it after takes that light
	// before the tint (Renderer::DrawFrozenSheen)
	if (const auto* seed = parts.spellSeedGraphic; seed != nullptr && seed->frozenLook.has_value())
	{
		const glm::vec3 origin(modelMatrix[3]);
		// (land_light::At reads the frame's cells with the table)
		walk.inputs.Read(FrameInput::LandCells);
		const auto sample = openblack::land_light::At(
		    walk.inputs.Read(FrameInput::LandLightTable, openblack::land_light::CurrentTable()), {origin.x, origin.z});
		const float depth = Locator::camera::has_value()
		                        ? graphics::haze::Depth(
		                              walk.inputs.Read(FrameInput::CameraView,
		                                               Locator::camera::value().GetViewMatrix(Camera::Interpolation::Current)),
		                              origin)
		                        : 0.0f;
		const auto lit = graphics::haze::LitAndHazed(walk.inputs.Read(FrameInput::HazeFrame, graphics::haze::Frame()), depth,
		                                             sample.diffuse, sample.specular);
		const auto look = openblack::creature_frozen_sheen::ObjectLookOf(lit.colour, *seed->frozenLook);
		colours = {std::nullopt, look.colour, lit.specular};
		walk.sink->frozenLooks.emplace_back(idx, RenderContext::FrozenLook {.amount = *seed->frozenLook, .colour = look.ice});
	}
	// a field's draw: the tint by growth (specular 0), and with a fire that colour x
	// the charring grey in the four channels (MultiplyArgbShift8) and the glow; and the ripe field's sway, a shear of its up
	// axis along world z (only the drawn matrix: the original restores it after queuing the draw)
	if (const auto* field = parts.field; field != nullptr)
	{
		const auto colour = ecs::FieldDrawColour(*field);
		// the blended colour's alpha 0xFF
		const uint32_t tint = argb_colour::Argb(colour.r, colour.g, colour.b, 0xFF);
		if (fire != nullptr)
		{
			colours = Burning(*fire, walk.inputs);
			colours.tint = argb_colour::MultiplyArgbShift8(tint, *colours.tint);
		}
		else
		{
			colours = {tint, std::nullopt, 0};
		}
		if (field->growth >= Field::k_AgeRecolt)
		{
			// slot: bits 16-19 of the field's address in the original, any stable per-field number here
			const auto slot = (static_cast<uint32_t>(entt::to_integral(entity)) * 2654435761u) >> 28u;
			auto& fieldRow = walk.out.Uniform(idx);
			walk.inputs.Read(FrameInput::VegetationSway);
			fieldRow = Locator::vegetation::value().GetFieldMatrix(fieldRow, transform.scale.y, static_cast<uint8_t>(slot));
		}
		// the sink its last draw worked out, in the drawn matrix only
		walk.out.Uniform(idx)[3][1] += field->drawnRise;
	}
	// a tree's draw (with the sway tables made before it): the wind sway, the up axis's x = scale x 0 and z = scale x
	// the lean of the tree's slot, only the drawn matrix. A tree bent away from a passing object (worked out in
	// ecs::UpdateTreeBends) draws that bend instead of the sway: the drawn matrix turned about its base, the crown leaning
	// along the bend direction. Only the MATRIX: not for a tree the hand poses (the tug's matrix overwrites it after
	// the tree's draw; a held one is drawn out of the map, which never sets it), nor for one in the physics or one a
	// vortex or a tornado carries (out of the map too, at the particle's matrix). The colour below is every path's, in
	// the map or out of it. A tree out of the physics is upright with its yaw only, so its sway lands on a vertical up
	const auto* coloured = parts.tree;
	// asked only for a tree, the one reader below
	// (ecs::TreeDrawnInTheMap through the walk's storages of the draw out of the map: in the hand, in the physics or
	// carried by a tornado)
	const auto inStorage = [entity](const entt::sparse_set* storage) { return ecs::Registry::Contains(storage, entity); };
	const bool drawnByHandOrPhysics =
	    coloured != nullptr &&
	    (inStorage(walk.outOfMap.outOfMap[0]) || inStorage(walk.outOfMap.outOfMap[1]) || inStorage(walk.outOfMap.outOfMap[3]));
	assert(drawnByHandOrPhysics == (coloured != nullptr && !ecs::TreeDrawnInTheMap(registry, entity)));
	if (coloured != nullptr)
	{
		// every RGB channel of the tree's colour times the frame's brightness / 256
		// (ecs::TreeBrightness, ScaleRgbShift8KeepAlpha), carried as a grey tint like the fields'. Asked at the first
		// tree, then kept for the PrepareDraw
		// (taken before the second pass when a planned row is a tree)
		assert(_treeBrightness.has_value());
		walk.inputs.Read(FrameInput::TreeBrightness);
		const auto grey = static_cast<uint32_t>(*_treeBrightness);
		colours.tint = argb_colour::Argb(grey, grey, grey, 0xFF);
		colours.tintAfterHaze = true;
	}
	if (const auto* tree = coloured; tree != nullptr && !drawnByHandOrPhysics && tree->bendAngle != 0.0f)
	{
		const glm::vec3 away(tree->bendDirection.x, 0.0f, tree->bendDirection.y);
		// (inferred) the tree draw's turn is not checked against this +angle about up x away
		const auto bend =
		    glm::mat3(glm::rotate(glm::mat4(1.0f), tree->bendAngle, glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), away)));
		auto& bentRow = walk.out.Uniform(idx);
		for (int column = 0; column < 3; ++column)
		{
			const auto turned = bend * glm::vec3(bentRow[column]);
			bentRow[column] = glm::vec4(turned, bentRow[column][3]);
		}
	}
	else if (const auto* swayTree = coloured; swayTree != nullptr && !drawnByHandOrPhysics)
	{
		// the tree's own slot, round(yAngle x 16 / 2pi) & 15: trees facing the same way sway together
		const auto slot = swayTree->windSlot;
		auto& swayRow = walk.out.Uniform(idx);
		// an upright opaque tree drawn in the map, its up axis (0, scale y, 0), is leant by the GPU (tree_sway): its row
		// names its slot and keeps its axis, the shader's z = scale y x the lean the same multiply as here. A fading or queued
		// one (its box culled on the CPU), one predicted or held by a computer player keeps the CPU's lean
		const bool gpuSway = alpha == nullptr && !parts.needsSorting && !predicted && !computerHeld && swayRow[1][0] == 0.0f &&
		                     swayRow[1][2] == 0.0f && swayRow[1][1] == transform.scale.y;
		if (gpuSway)
		{
			swayRow[2][3] = graphics::tree_sway::LaneOf(slot);
			++walk.sink->gpuSwayedTrees;
			if (const auto at = walk.row - walk.sink->firstRow; at < walk.sink->sway.size())
			{
				walk.sink->sway[at] = 1;
			}
		}
		else
		{
			++walk.sink->cpuSwayedTrees;
			if (const auto at = walk.row - walk.sink->firstRow; at < walk.sink->sway.size())
			{
				walk.sink->sway[at] = 2;
			}
			swayRow[1][0] = 0.0f;
			// (the walk's lean of the slot: VegetationInterface::GetLean's, taken at its start)
			walk.inputs.Read(FrameInput::TreeLeans);
			swayRow[1][2] = transform.scale.y * _renderContext.treeLeans.at(slot % _renderContext.treeLeans.size());
		}
	}
	// the fire part of a tree's draw (a tree with a FireEffect, ECS/Fire/FireGraphic): its colour x the burnt grey (the
	// tint, as the field's), and below 0.2 life it shrinks to 5 x life across (the matrix rows 0 and 2, not its
	// height). Only the tree's draws (in the map and out of it) do it: a burning DeadTree takes the shared fire draw
	// (DrawColoursOf)
	// (TreeDrawColour has a colour only for a tree with a fire)
	if (parts.tree != nullptr && fire != nullptr)
	{
		// (the fire's tree colour is capped by the trees' brightness)
		walk.inputs.Read(FrameInput::TreeBrightness);
		if (const auto colour = ecs::fire::graphic::TreeDrawColour(entity); colour.has_value())
		{
			colours.tint = argb_colour::Argb(colour->r, colour->g, colour->b, 0xFF);
			colours.tintAfterHaze = true;
			// and while it is drawn, the ALPHAREF of its alpha tested primitives is forced: the foliage thins out
			if (const auto ref = ecs::fire::graphic::TreeAlphaRef(entity); ref.has_value())
			{
				walk.sink->forcedAlphaRefs.emplace_back(idx, *ref);
			}
			if (const auto shrink = ecs::fire::graphic::BurntTreeWidth(ecs::life::LifeOf(entity)); shrink.has_value())
			{
				for (const int axis : {0, 2})
				{
					auto& column = walk.out.Uniform(idx)[axis];
					column = glm::vec4(glm::vec3(column) * *shrink, column.w);
				}
			}
		}
	}
	if (predicted)
	{
		colours = PredictionColours(fire, walk.inputs);
	}
	else if (const auto drawn = OutOfMapColours(outOfMap, fire, walk.inputs); drawn.has_value())
	{
		colours = *drawn;
	}
	auto& lh3d = walk.out.Colour(idx);
	// off the map or in a missing block the light the row is drawn at is the full light, as the land light sampler
	// gives it (land_light::At); the one-shot orb's at its sort point, where it takes its land light
	// (the row's own sort point, the one the sort points hold for its index)
	const glm::vec4 drawnAt = ownSortPoint.has_value() ? glm::vec4(*ownSortPoint, 1.0f) : walk.out.Uniform(idx)[3];
	walk.inputs.Read(FrameInput::LandBlocks);
	const bool fullLight =
	    _landBlocks.has_value() && land_light::FullLightAt(_landBlocksASide, *_landBlocks, {drawnAt.x, drawnAt.z});
	argb_colour::PackInstanceLandLight(lh3d, land_light::RowLightCode(land_light::AtItsPlace(light, fullLight)));
	if (colours.tint.has_value() && colours.tintAfterHaze)
	{
		argb_colour::PackInstanceTreeTint(lh3d, *colours.tint);
	}
	else if (colours.tint.has_value())
	{
		argb_colour::PackInstanceTint(lh3d, *colours.tint);
	}
	else if (colours.colour.has_value())
	{
		argb_colour::PackInstanceColour(lh3d, *colours.colour);
	}
	argb_colour::PackInstanceSpecular(lh3d, colours.specular);
	// the trees, dead trees and big forests: their colour as it is, without the model light
	if (parts.unlit)
	{
		argb_colour::PackInstanceUnlit(lh3d);
	}
	// an abode's draw: the window colour of a house's lit windows at night, 0 otherwise; lit only with someone inside:
	// presentAtHome && it is night to the eye
	if (const auto* abode = parts.abode;
	    abode != nullptr && walk.inputs.Read(FrameInput::DayNightClock, _dayNightClock) != nullptr)
	{
		argb_colour::PackInstanceWindow(
		    lh3d, night_lights::WindowColour(*_dayNightClock, transform.position, abode->presentAtHome != 0));
	}
	// a citadel heart drawn see-through as it is destroyed: the snow lying on it thins with its drawn alpha
	// (heart_fade::SnowLevel, in vs_object)
	if (const auto* temple = parts.temple;
	    temple != nullptr && openblack::heart_fade::TurnsSeeThrough(temple->fadeAlpha, temple->destroying))
	{
		argb_colour::PackInstanceSnowAlpha(lh3d, openblack::heart_fade::DrawnAlpha(temple->fadeAlpha));
	}
	// the snow the object's draws in the map have given it (ecs::snow_levels); one with none yet is measured at once
	// (snow_levels::LevelOf through the walk's storage)
	const auto* snowLevel = ecs::Registry::TryGetIn<components::SnowLevel>(walk.snowLevel, entity);
	assert((snowLevel != nullptr ? std::optional(snowLevel->level) : std::nullopt) ==
	       openblack::ecs::snow_levels::LevelOf(registry, entity));
	if (snowLevel != nullptr)
	{
		argb_colour::PackInstanceSnowLevel(lh3d, snowLevel->level);
	}
	// the creature, the birds and a villager drawn in high detail for a cut scene never show the snow lying under them
	// (snow_cover::TakesSnow)
	if (!openblack::snow_cover::TakesSnow({
	        .creature = parts.creature,
	        .bird = parts.animal != nullptr && openblack::ecs::animal_ai::IsDoveClass(parts.animal->type),
	        .superVillager = parts.superVillager,
	    }))
	{
		argb_colour::PackInstanceNoSnow(lh3d);
	}
	// a graveyard's graves: the parts of its model up to its graves stage, drawn over the rest (graphics::mesh_status)
	if (const auto* graveyard = parts.graveyard; graveyard != nullptr && graveyard->gravesStage != 0)
	{
		walk.sink->objectStatuses.emplace_back(idx, graveyard->gravesStage);
	}
	if (drawBoundingBox)
	{
		auto l3dMesh = Locator::resources::value().GetMeshes().Handle(mesh.id);
		auto box = l3dMesh->GetBoundingBox();
		auto boxMatrix = modelMatrix * glm::translate(box.Center()) * glm::scale(box.Size());
		walk.out.BoxUniform(idx) = boxMatrix;
	}
}

void RenderingSystem::PrepareDrawUploadUniforms(bool drawBoundingBox)
{
	WriteEntityRows(drawBoundingBox, false);
	WriteAtomRows();
	// Copied, not referenced: bgfx reads the memory a frame later, after a resize may have freed it.
	UploadInstances();
}

void RenderingSystem::MergeRowSink(const RowSink& sink)
{
	for (const auto& [index, point] : sink.sortPoints)
	{
		_renderContext.sortPoints.Append(index, point);
	}
	for (const auto& [index, look] : sink.frozenLooks)
	{
		_renderContext.frozenLooks.Append(index, look);
	}
	for (const auto& [index, ref] : sink.forcedAlphaRefs)
	{
		_renderContext.forcedAlphaRefs.Append(index, ref);
	}
	for (const auto& [index, status] : sink.objectStatuses)
	{
		_renderContext.objectStatuses.Append(index, status);
	}
	for (const auto& [entity, size] : sink.scaffoldSizes)
	{
		_scaffoldSizesNow.insert_or_assign(entity, size);
	}
	for (const auto& [entity, colours] : sink.totemLights)
	{
		_totemLightsNow.insert_or_assign(entity, colours);
	}
	MergeRowInstances(sink);
	_renderContext.gpuSwayedTrees += sink.gpuSwayedTrees;
	_renderContext.cpuSwayedTrees += sink.cpuSwayedTrees;
}

void RenderingSystem::MergeRowInstances(const RowSink& sink)
{
	// each row's entity's entry, kept in place from the last walk or made (the ones no longer drawn go after the walk),
	// through the last walk's pointer to it while the row was the same entity
	for (const auto& [row, entity, instance] : sink.instances)
	{
		if (row >= _rowInstances.size())
		{
			_rowInstances.resize(row + 1, {entt::null, nullptr});
		}
		auto& [rowEntity, kept] = _rowInstances[row];
		if (rowEntity != entity || kept == nullptr)
		{
			const auto [found, made] = _renderContext.entityInstances.try_emplace(entity, instance);
			rowEntity = entity;
			kept = &found->second;
			_shadowReceiversStale = _shadowReceiversStale || made;
		}
		assert(kept == &_renderContext.entityInstances.at(entity));
		_shadowReceiversStale = _shadowReceiversStale || kept->receivesDynamicShadow != instance.receivesDynamicShadow;
		*kept = instance;
	}
}

bool RenderingSystem::RefillKeepingDescs()
{
	const bool propsFrame = _propsChanged;
	const bool written = WriteEntityRows(false, true);
	_propsChanged = false;
	_propsMovedOthers = false;
	// (the profile) a frame whose carried props came or went: written again into its ranges, or laid out again
	if (propsFrame)
	{
		Locator::profiler::value().CountPropsFrame(written);
	}
	if (!written)
	{
		Locator::profiler::value().CountDrawRefillMiss(false);
		NewLayout();
		return false;
	}
	// the atoms of this frame, in their range after the entities' if the instances have room for them
	CollectMeshAtoms();
	if (_entityRowsEnd + _particleMeshes.size() > _renderContext.instanceUniforms.size())
	{
		Locator::profiler::value().CountDrawRefillMiss(true);
		NewLayout();
		return false;
	}
	std::map<entt::id_type, uint32_t> particleAtomIds;
	for (const auto& atom : _particleMeshes)
	{
		++particleAtomIds[atom.meshId];
	}
	LayOutAtoms(particleAtomIds);
	WriteAtomRows();
	UploadInstances();
	return true;
}

WalkFacts RenderingSystem::WalkFactsOf(const ecs::Registry& registry)
{
	WalkFacts walk {
	    .worshipSite = registry.StorageIfAny<WorshipSite>(),
	    .forest = registry.StorageIfAny<Forest>(),
	    .flowers = registry.StorageIfAny<Flowers>(),
	    .templePart = registry.StorageIfAny<TempleInteriorPart>(),
	    .handFxPart = registry.StorageIfAny<HandFxPart>(),
	    .desireFlag = registry.StorageIfAny<TownDesireFlag>(),
	    .drawnWith = registry.StorageIfAny<DrawnWith>(),
	    .poses = DrawnPoseStorages::Of(registry),
	    .boatHull = ecs::missionary_boat::GetHull(),
	    .boatCarries = ecs::missionary_boat::CarriesAnything(),
	    .rows = RowStorages::Of(registry),
	    .drawnDepth = registry.StorageIfAny<ModDrawnDepth>(),
	    .outOfMap = out_of_map_draw::Storages::Of(registry),
	    .villageTotem = registry.StorageIfAny<VillageTotem>(),
	    .gateLamp = registry.StorageIfAny<GateLamp>(),
	    .snowLevel = registry.StorageIfAny<SnowLevel>(),
	};
	walk.timing = &_rowTiming.ns;
	walk.rowTiming = RowTimingOn();
	return walk;
}

RenderingSystem::RowPlanHead RenderingSystem::PlanHeadOf(const ecs::Registry& registry, entt::entity entity,
                                                         const Mesh& intactMesh, WalkFacts& walk, uint8_t level, uint32_t row,
                                                         bool freshClasses)
{
	RowPlanHead head;
	head.sampled = walk.rowTiming && (row % k_RowTimingEvery) == 0;
	PartTimer classesTime(head.sampled ? &_rowTiming.ns[0] : nullptr);
	// the frame inputs this row reads, from its classes and parts on
	walk.inputs.Start();
	// (freshClasses: found again from the components, not the kept ones: the debug check of rows not written)
	head.parts = RowPartsOf(
	    registry, entity, freshClasses ? RowClassesOf(registry, entity, walk.rows) : ClassesOfRow(registry, row, entity, walk),
	    walk.rows);
	// the drawn model, as the layout counted it (drawn_mesh::Of); the static shadow below keeps the whole one
	head.mesh = openblack::ecs::drawn_mesh::Of(head.parts.drawMesh, intactMesh, head.parts.detailMesh,
	                                           walk.inputs.Read(FrameInput::Config, level));
	const auto* alpha = head.parts.alpha;
	head.needsSorting = head.parts.needsSorting;
	const bool sortedOpaque = alpha == nullptr && head.needsSorting;
	head.range = alpha != nullptr ? RowRange::Translucent : sortedOpaque ? RowRange::SortedOpaque : RowRange::Instanced;
	// the last walk's ranges for the row at this place in the walk: the same entity's while the walk is the same
	head.hint = row < _rowSlots.size() ? _rowSlots[row] : k_NoSlot;
	head.slot = FindSlot(head.range, head.mesh.id, head.hint);
	classesTime.Stop();
	return head;
}

void RenderingSystem::PlanRow(const ecs::Registry& registry, entt::entity entity, const Mesh& intactMesh,
                              const Transform& transform, WalkFacts& walk, bool check, bool& fits, uint8_t level)
{
	if (check && !fits)
	{
		return;
	}
	_planReads.reader = entity;
	// the row's place in the walk, by which the last walk's ranges and classes are kept
	const auto row = static_cast<uint32_t>(_renderContext.entityRows.size());
	const auto head = PlanHeadOf(registry, entity, intactMesh, walk, level, row);
	const auto& parts = head.parts;
	const Mesh& mesh = head.mesh;
	const bool sampled = head.sampled;
	const bool needsSorting = head.needsSorting;
	const auto range = head.range;
	const auto hint = head.hint;
	const uint32_t slot = head.slot;
	if (check && (slot == k_NoSlot || _instanceSlots[slot].filled >= _instanceSlots[slot].capacity))
	{
		// (debug, OPENBLACK_REFILL_TRACE=1) which entity found no room, the first 40 and then one in 100
		static const bool k_RefillTrace = [] {
			const char* value = std::getenv("OPENBLACK_REFILL_TRACE");
			return value != nullptr && value[0] == '1';
		}();
		if (k_RefillTrace && (_refillMissesLogged < 40 || _refillMissesLogged % 100 == 0))
		{
			const auto hinted = hint < _instanceSlots.size() ? _instanceSlots[hint].meshId : entt::id_type {0};
			SPDLOG_LOGGER_INFO(spdlog::get("game"),
			                   "Refill miss {}: entity {} row {}, its mesh {} (own {}), range {}, {}; the row's last mesh {}",
			                   _refillMissesLogged, entt::to_integral(entity), row, mesh.id, intactMesh.id,
			                   static_cast<int>(range),
			                   slot == k_NoSlot ? std::string("no range of that mesh")
			                                    : fmt::format("its range full ({} of {})", _instanceSlots[slot].filled,
			                                                  _instanceSlots[slot].count),
			                   hinted);
		}
		++_refillMissesLogged;
		fits = false;
		return;
	}
	// (a rebuild's ranges were just made by the same walk, so it always finds one)
	if (slot == k_NoSlot)
	{
		return;
	}
	auto& rows = _instanceSlots[slot];
	const uint32_t idx = rows.offset + rows.filled;
	// (a range with spare room: the carried props in it, without which a layout made now gives it none)
	if (rows.spare)
	{
		rows.props += registry.AllOf<CarriedProp>(entity) ? 1 : 0;
		rows.unmapped += registry.AllOf<EnvironmentMapped>(entity) ? 0 : 1;
	}
	if (needsSorting)
	{
		_renderContext.sortedInstances.insert(idx);
	}
	// the row's body is written by the second pass, below, in this walk's order
	_plannedRows.push_back({.entity = entity,
	                        .transform = &transform,
	                        .parts = parts,
	                        .mesh = mesh,
	                        .ownMesh = intactMesh.id,
	                        .slot = slot,
	                        .idx = idx,
	                        .row = row,
	                        .sampled = sampled,
	                        .inputs = walk.inputs.Taken()});
	const auto* drawnWith = ecs::Registry::TryGetIn<DrawnWith>(walk.drawnWith, entity);
	assert(drawnWith == registry.TryGet<const DrawnWith>(entity));
	_renderContext.entityRows.push_back({.entity = entity,
	                                     .index = idx,
	                                     .drawnBy = drawnWith != nullptr ? drawnWith->owner : entity,
	                                     .step = drawnWith != nullptr ? drawnWith->step : uint8_t {2}});
	if (row < _rowSlots.size())
	{
		_rowSlots[row] = slot;
	}
	else
	{
		_rowSlots.push_back(slot);
	}
	rows.filled++;
}

namespace
{
/// `kept`'s entries of the rows not written again, with `patch`'s (the rows written again) in the rows' order where
/// the order is kept
void SpliceRowSink(RowSink& kept, const RowSink& patch, std::span<const uint8_t> written, std::span<const uint32_t> rowOfIdx,
                   std::span<const uint32_t> rowOfEntityIndex)
{
	const auto writtenRow = [&written](uint32_t row) { return row < written.size() && written[row] != 0; };
	const auto writtenIdx = [&](uint32_t idx) { return idx < rowOfIdx.size() && writtenRow(rowOfIdx[idx]); };
	const auto writtenEntity = [&](entt::entity entity) {
		const auto index = static_cast<size_t>(entt::to_entity(entity));
		return index < rowOfEntityIndex.size() && writtenRow(rowOfEntityIndex[index]);
	};
	const auto byIdx = [&](auto& list, const auto& added) {
		std::erase_if(list, [&](const auto& entry) { return writtenIdx(entry.first); });
		list.insert(list.end(), added.begin(), added.end());
	};
	byIdx(kept.sortPoints, patch.sortPoints);
	byIdx(kept.frozenLooks, patch.frozenLooks);
	byIdx(kept.forcedAlphaRefs, patch.forcedAlphaRefs);
	byIdx(kept.objectStatuses, patch.objectStatuses);
	const auto byEntity = [&](auto& list, const auto& added) {
		std::erase_if(list, [&](const auto& entry) { return writtenEntity(entry.first); });
		list.insert(list.end(), added.begin(), added.end());
	};
	byEntity(kept.scaffoldSizes, patch.scaffoldSizes);
	byEntity(kept.totemLights, patch.totemLights);
	// the instances in the rows' order
	const auto byRow = [&](auto& list, const auto& added) {
		std::erase_if(list, [&](const auto& entry) { return writtenRow(entry.row); });
		const auto middle = static_cast<std::ptrdiff_t>(list.size());
		list.insert(list.end(), added.begin(), added.end());
		std::inplace_merge(list.begin(), list.begin() + middle, list.end(),
		                   [](const auto& a, const auto& b) { return a.row < b.row; });
	};
	byRow(kept.instances, patch.instances);
	// the sway kinds of the rows written again, then the counts
	for (uint32_t row = patch.firstRow; row < patch.endRow; ++row)
	{
		const auto at = row - kept.firstRow;
		if (writtenRow(row) && at < kept.sway.size() && row - patch.firstRow < patch.sway.size())
		{
			kept.sway[at] = patch.sway[row - patch.firstRow];
		}
	}
	kept.gpuSwayedTrees = static_cast<uint32_t>(std::ranges::count(kept.sway, uint8_t {1}));
	kept.cpuSwayedTrees = static_cast<uint32_t>(std::ranges::count(kept.sway, uint8_t {2}));
}

/// A map's entries as a vector sorted by key, to compare two maps whatever their order
template <typename Map>
[[nodiscard]] auto SortedEntries(const Map& map)
{
	std::vector<std::pair<typename Map::key_type, typename Map::mapped_type>> out(map.begin(), map.end());
	std::ranges::sort(out, {}, [](const auto& entry) {
		if constexpr (std::is_same_v<typename Map::key_type, entt::entity>)
		{
			return entt::to_integral(entry.first);
		}
		else
		{
			return entry.first;
		}
	});
	return out;
}
} // namespace

void RenderingSystem::KeepForChangedRows()
{
	const auto& rows = _renderContext.entityRows;
	_rowOfIdx.assign(_renderContext.instanceUniforms.size(), std::numeric_limits<uint32_t>::max());
	size_t indices = 0;
	for (const auto& row : rows)
	{
		indices = std::max(indices, static_cast<size_t>(entt::to_entity(row.entity)) + 1);
	}
	_rowOfEntityIndex.assign(indices, std::numeric_limits<uint32_t>::max());
	for (uint32_t row = 0; row < rows.size(); ++row)
	{
		if (rows[row].index < _rowOfIdx.size())
		{
			_rowOfIdx[rows[row].index] = row;
		}
		_rowOfEntityIndex[static_cast<size_t>(entt::to_entity(rows[row].entity))] = row;
	}
	_anyTreeKept = std::ranges::any_of(_plannedRows, [](const PlannedRow& planned) { return planned.parts.tree != nullptr; });
	_keptBlocks = std::max(1u, (static_cast<uint32_t>(_plannedRows.size()) + k_RowBlock - 1) / k_RowBlock);
	_keptForChangedRows = true;
}

bool RenderingSystem::WriteChangedRows(const ecs::Registry& registry, bool drawBoundingBox, uint32_t limit,
                                       std::vector<uint32_t>* writtenIdx)
{
	auto& profiler = Locator::profiler::value();
	const auto rows = static_cast<uint32_t>(_renderContext.entityRows.size());
	using Outcome = Profiler::ChangedRows;
	if (!_keptForChangedRows || _renderContext.dirtyAll || _rowClassesStale || rows == 0 || _plannedRows.size() != rows ||
	    _rowEntitiesKept.size() != rows || _rowFrameInputs.size() != rows || _keptBlocks > _rowSinks.size())
	{
		profiler.CountChangedRows(Outcome::NotKept, 0);
		return false;
	}
	// what a whole write takes first that the rows read: the leans, the frame's inputs, the trees' brightness
	if (Locator::vegetation::has_value())
	{
		const auto& vegetation = Locator::vegetation::value();
		_renderContext.treeLeans =
		    graphics::tree_sway::LeansOf([&vegetation](uint8_t slot) { return vegetation.GetLean(slot); });
	}
	NoteFrameInputs();
	_inputsNoted = true;
	if (_anyTreeKept && !_treeBrightness.has_value())
	{
		_treeBrightness = ecs::TreeBrightness();
	}
	_frameInputs.NoteValues(FrameInput::TreeBrightness, _treeBrightness.has_value(), _treeBrightness.value_or(uint8_t {0}));
	CountRowEstimate(true);
	// what every row reads: a change writes every row
	constexpr auto k_EveryRow =
	    graphics::row_inputs::BitOf(FrameInput::Config) | graphics::row_inputs::BitOf(FrameInput::Terrain) |
	    graphics::row_inputs::BitOf(FrameInput::ModLooks) | graphics::row_inputs::BitOf(FrameInput::LandBlocks);
	const auto moved = _frameInputs.Moved();
	if ((moved & k_EveryRow) != 0)
	{
		profiler.CountChangedRows(Outcome::EveryRow, 0);
		return false;
	}
	auto toWrite =
	    graphics::row_refill::Of({.entities = _rowEntitiesKept, .inputs = _rowFrameInputs, .readsBySource = _readsBySource},
	                             _renderContext.dirtyEntities, moved);
	// (a carried props' frame) the rows from `limit` on are planned and written again by WritePropsFrom
	for (uint32_t row = limit; row < toWrite.rows.size(); ++row)
	{
		toWrite.rows[row] = 0;
	}
	if (static_cast<double>(toWrite.Count()) > RowsIncrementalShare() * rows)
	{
		profiler.CountChangedRows(Outcome::OverShare, 0);
		return false;
	}
	profiler.BeginSummed(Profiler::Stage::DrawRowsPlan);
	const uint8_t level = DetailLevelNow();
	auto walk = WalkFactsOf(registry);
	// the rows written again, planned again: the same slot, range and model as the last write planned, or the whole
	// refill (a change of the layout no mark named)
	std::vector<uint32_t> written;
	for (uint32_t row = 0; row < rows; ++row)
	{
		if (toWrite.rows[row] != 0)
		{
			written.push_back(row);
		}
	}
	// planned into a list of their own, kept only once every row passed (a bailout leaves the last write's plan whole)
	struct Replanned
	{
		uint32_t row;
		PlannedRow planned;
		entt::entity drawnBy;
		uint8_t step;
	};
	std::vector<Replanned> replanned;
	replanned.reserve(written.size());
	bool anyTree = false;
	ecs::RowReads planReads;
	{
		const ecs::Registry::RecordReadsScope recording(&planReads);
		for (const auto row : written)
		{
			const auto entity = _rowEntitiesKept[row];
			// (the row's own reads from its first: its validity read noted as the last row's was a false edge)
			planReads.reader = entity;
			if (!registry.Valid(entity) || !registry.AllOf<Mesh, Transform>(entity))
			{
				profiler.EndSummed(Profiler::Stage::DrawRowsPlan);
				profiler.CountChangedRows(Outcome::EntityGone, 0);
				return false;
			}
			const auto& intactMesh = registry.Get<const Mesh>(entity);
			const auto head = PlanHeadOf(registry, entity, intactMesh, walk, level, row);
			const auto& kept = _plannedRows[row];
			if (head.slot != kept.slot || head.mesh.id != kept.mesh.id ||
			    head.needsSorting != _renderContext.sortedInstances.contains(kept.idx))
			{
				profiler.EndSummed(Profiler::Stage::DrawRowsPlan);
				profiler.CountChangedRows(Outcome::PlanMoved, 0);
				return false;
			}
			auto planned = kept;
			planned.transform = &registry.Get<const Transform>(entity);
			planned.parts = head.parts;
			planned.mesh = head.mesh;
			planned.ownMesh = intactMesh.id;
			planned.sampled = head.sampled;
			planned.inputs = walk.inputs.Taken();
			anyTree = anyTree || head.parts.tree != nullptr;
			const auto* drawnWith = ecs::Registry::TryGetIn<DrawnWith>(walk.drawnWith, entity);
			replanned.push_back({.row = row,
			                     .planned = planned,
			                     .drawnBy = drawnWith != nullptr ? drawnWith->owner : entity,
			                     .step = drawnWith != nullptr ? drawnWith->step : uint8_t {2}});
		}
	}
	for (const auto& [row, planned, drawnBy, step] : replanned)
	{
		_plannedRows[row] = planned;
		auto& entityRow = _renderContext.entityRows[row];
		entityRow.drawnBy = drawnBy;
		entityRow.step = step;
	}
	// a written row that is a tree reads the trees' brightness: taken if no kept row was a tree (a tree is a layout
	// change, so this is a guard)
	if (anyTree && !_treeBrightness.has_value())
	{
		_treeBrightness = ecs::TreeBrightness();
		_frameInputs.NoteValues(FrameInput::TreeBrightness, true, *_treeBrightness);
		_anyTreeKept = true;
	}
	profiler.EndSummed(Profiler::Stage::DrawRowsPlan);
	profiler.BeginSummed(Profiler::Stage::DrawRowsWrite);
	// what a whole write clears first: the atoms' poses and colours (theirs written after), the rows written again's
	// colours
	_renderContext.instancePoses.clear();
	if (_entityRowsEnd < _renderContext.instanceColours.size())
	{
		std::fill(_renderContext.instanceColours.begin() + _entityRowsEnd, _renderContext.instanceColours.end(),
		          glm::vec4(0.0f));
	}
	for (const auto row : written)
	{
		_renderContext.instanceColours[_plannedRows[row].idx] = glm::vec4(0.0f);
	}
	// the blocks the rows written again are in, each written into a list set of its own
	std::vector<uint32_t> blocks;
	for (const auto row : written)
	{
		if (blocks.empty() || blocks.back() != row / k_RowBlock)
		{
			blocks.push_back(row / k_RowBlock);
		}
	}
	while (_patchSinks.size() < blocks.size())
	{
		_patchSinks.push_back(std::make_unique<RowSink>());
	}
	_patchReads.resize(std::max(_patchReads.size(), blocks.size()));
	walk.out = {
	    .uniforms = _renderContext.instanceUniforms.data(),
	    .colours = _renderContext.instanceColours.data(),
	    .ownMesh = _renderContext.rowOwnMesh.data(),
	    .heightMapVersion = _renderContext.rowHeightMapVersion.data(),
	    .meltPlace = _renderContext.rowMeltPlace.data(),
	    .boxUniforms = _renderContext.instanceUniforms.data() + _renderContext.instanceUniforms.size() / 2,
	};
	if (_walkPool == nullptr)
	{
		_walkPool = MakeWorkerPool();
	}
	if (_walkPool->GetLaneCount() > 1)
	{
		ecs::ground_marks::MakeState();
	}
	_partTimings.assign(std::max(_partTimings.size(), blocks.size()), {});
	const auto writeBlock = [&](size_t part) {
		const uint32_t block = blocks[part];
		WalkFacts own = walk;
		auto& sink = *_patchSinks[part];
		sink.Clear();
		sink.firstRow = block * k_RowBlock;
		sink.endRow = std::min(rows, sink.firstRow + k_RowBlock);
		sink.sway.assign(sink.endRow - sink.firstRow, 0);
		own.sink = &sink;
		own.timing = &_partTimings[part];
		auto& reads = _patchReads[part];
		reads.edges.clear();
		const ecs::Registry::RecordReadsScope recording(&reads);
		const auto first = std::ranges::lower_bound(written, sink.firstRow);
		for (auto it = first; it != written.end() && *it < sink.endRow; ++it)
		{
			const auto& planned = _plannedRows[*it];
			reads.reader = planned.entity;
			own.row = planned.row;
			own.ownMesh = planned.ownMesh;
			own.inputs.Start(planned.inputs);
			WriteEntityRow(registry, planned.entity, planned.parts, own, planned.mesh, *planned.transform, planned.idx,
			               drawBoundingBox);
			_rowFrameInputs[*it] = own.inputs.Taken();
		}
	};
	_walkPool->ForEach(blocks.size(), [&writeBlock](size_t part, size_t /*lane*/) { writeBlock(part); });
	profiler.EndSummed(Profiler::Stage::DrawRowsWrite);
	profiler.BeginSummed(Profiler::Stage::DrawRowsTail);
	// the reads: the written rows' old edges out, their new ones in, in one pass
	{
		std::vector<uint8_t> readerWritten(_rowOfEntityIndex.size(), 0);
		for (const auto row : written)
		{
			readerWritten[static_cast<size_t>(entt::to_entity(_rowEntitiesKept[row]))] = 1;
		}
		std::vector<std::pair<entt::entity, entt::entity>> added;
		const auto add = [&added](const ecs::RowReads& reads) {
			for (const auto& [reader, source] : reads.edges)
			{
				added.emplace_back(source, reader);
			}
		};
		add(planReads);
		for (size_t part = 0; part < blocks.size(); ++part)
		{
			add(_patchReads[part]);
		}
		graphics::row_refill::PatchReads(_readsBySource, readerWritten, std::move(added));
	}
	// the maps by index: the written rows' entries out, their new ones in (nothing done for a map neither touches)
	const auto patchMap = [&]<typename Map, typename List>(Map& map, const List RowSink::*list) {
		std::vector<uint32_t> removed;
		for (const auto row : written)
		{
			if (map.contains(_plannedRows[row].idx))
			{
				removed.push_back(_plannedRows[row].idx);
			}
		}
		std::vector<typename Map::value_type> added;
		for (size_t part = 0; part < blocks.size(); ++part)
		{
			const auto& entries = (*_patchSinks[part]).*list;
			added.insert(added.end(), entries.begin(), entries.end());
		}
		map.Patch(std::move(removed), std::move(added));
	};
	patchMap(_renderContext.sortPoints, &RowSink::sortPoints);
	patchMap(_renderContext.frozenLooks, &RowSink::frozenLooks);
	patchMap(_renderContext.forcedAlphaRefs, &RowSink::forcedAlphaRefs);
	patchMap(_renderContext.objectStatuses, &RowSink::objectStatuses);
	// the instance entries of the rows written again, then each touched block's kept lists spliced
	for (size_t part = 0; part < blocks.size(); ++part)
	{
		MergeRowInstances(*_patchSinks[part]);
		SpliceRowSink(*_rowSinks[blocks[part]], *_patchSinks[part], toWrite.rows, _rowOfIdx, _rowOfEntityIndex);
	}
	// from every block's kept lists (few entries): the scaffolds' sizes and the totems' lights this frame leaves, and the
	// sway counts
	_renderContext.gpuSwayedTrees = 0;
	_renderContext.cpuSwayedTrees = 0;
	for (uint32_t block = 0; block < _keptBlocks; ++block)
	{
		const auto& sink = *_rowSinks[block];
		for (const auto& [entity, size] : sink.scaffoldSizes)
		{
			_scaffoldSizesNow.insert_or_assign(entity, size);
		}
		for (const auto& [entity, colours] : sink.totemLights)
		{
			_totemLightsNow.insert_or_assign(entity, colours);
		}
		_renderContext.gpuSwayedTrees += sink.gpuSwayedTrees;
		_renderContext.cpuSwayedTrees += sink.cpuSwayedTrees;
	}
	if (_shadowReceiversStale)
	{
		MakeShadowReceiverEntries();
	}
	// the marked entities' classes are found (a whole walk's own rule); on a carried props' frame the rows from `limit`
	// are planned again after this, so their marks are kept for that walk, which clears them all
	if (writtenIdx == nullptr)
	{
		for (const auto index : _classMarkList)
		{
			_classMarks[index] = entt::null;
		}
		_classMarkList.clear();
	}
	// the upload tests only the rows written again and the atoms' (written at every refill after the entities'), unless
	// the verify's whole refill follows, whose upload tests every row; a carried props' frame gives the written rows'
	// indices to WritePropsFrom, which tests its own with them
	if (writtenIdx != nullptr)
	{
		writtenIdx->clear();
		for (const auto row : written)
		{
			writtenIdx->push_back(_plannedRows[row].idx);
		}
	}
	else if (!RowsIncrementalVerifyOn())
	{
		std::vector<graphics::instance_upload::Run> tested;
		for (const auto row : written)
		{
			const auto idx = _plannedRows[row].idx;
			if (!tested.empty() && tested.back().first + tested.back().count == idx)
			{
				++tested.back().count;
			}
			else
			{
				tested.push_back({.first = idx, .count = 1});
			}
		}
		tested.push_back({.first = _entityRowsEnd,
		                  .count = static_cast<uint32_t>(_renderContext.instanceUniforms.size()) -
		                           std::min(_entityRowsEnd, static_cast<uint32_t>(_renderContext.instanceUniforms.size()))});
		TestOnlyAtUpload(std::move(tested));
	}
	_changedRows = toWrite.rows;
	_changedMoved = moved;
	profiler.CountChangedRows(Outcome::Written, written.size());
	profiler.EndSummed(Profiler::Stage::DrawRowsTail);
	// (the rows from `limit` on are not yet written on a carried props' frame: none sampled)
	if (writtenIdx == nullptr && Locator::config::has_value() && Locator::config::value().debugMode)
	{
		SampleUnwrittenRows(registry, walk, toWrite.rows);
	}
	return true;
}

bool RenderingSystem::WritePropsFrom(const ecs::Registry& registry, bool drawBoundingBox, uint32_t from,
                                     std::vector<uint32_t> written)
{
	auto& profiler = Locator::profiler::value();
	const auto oldRows = static_cast<uint32_t>(_renderContext.entityRows.size());
	const uint32_t firstProp = std::min(_firstPropRow, oldRows);
	from = std::min(from, firstProp);
	// the things before the props in the props' first block, in their places (no other thing came or went: that is a
	// new layout), and every row's thing from `from` on as the last walk left them (their reads go below)
	const std::vector<entt::entity> keptThings(_rowEntitiesKept.begin() + from, _rowEntitiesKept.begin() + firstProp);
	const std::vector<entt::entity> oldThings(_rowEntitiesKept.begin() + from, _rowEntitiesKept.begin() + oldRows);
	for (const auto entity : keptThings)
	{
		if (!registry.Valid(entity) || !registry.AllOf<Mesh, Transform>(entity) ||
		    registry.AnyOf<TempleInteriorPart, NotDrawn, Unavailable, CarriedProp>(entity))
		{
			return false;
		}
	}
	// (debug, OPENBLACK_ROWS_INCREMENTAL_VERIFY=1) no row before `from` is a carried prop: the props are walked last
	if (RowsIncrementalVerifyOn())
	{
		for (uint32_t row = 0; row < from; ++row)
		{
			if (registry.Valid(_rowEntitiesKept[row]) && registry.AllOf<CarriedProp>(_rowEntitiesKept[row]))
			{
				if (auto logger = spdlog::get("game"); logger != nullptr && _propsChainLogged < 20)
				{
					++_propsChainLogged;
					SPDLOG_LOGGER_WARN(logger, "Rows verify: row {} before the props' first block {} is a carried prop", row,
					                   from);
				}
				break;
			}
		}
	}
	// the rows from `from` on out: their sorted instances, their plans and their places, and their colours cleared, as
	// the whole refill clears every colour (a gone prop's place left as spare room keeps none)
	for (uint32_t row = from; row < oldRows; ++row)
	{
		_renderContext.sortedInstances.erase(_plannedRows[row].idx);
		_renderContext.instanceColours[_plannedRows[row].idx] = glm::vec4(0.0f);
	}
	_plannedRows.resize(from);
	_renderContext.entityRows.resize(from);
	// the ranges as laid out (a props' range with its room), each filled with the rows kept
	LayOutSlots();
	for (const auto& planned : _plannedRows)
	{
		++_instanceSlots[planned.slot].filled;
	}
	// the first pass from `from`: the things kept in the props' first block, then the props, as a whole walk takes them
	bool fits = true;
	const uint8_t level = DetailLevelNow();
	auto walk = WalkFactsOf(registry);
	profiler.BeginSummed(Profiler::Stage::DrawRowsPlan);
	_planReads.edges.clear();
	{
		const ecs::Registry::RecordReadsScope recording(&_planReads);
		for (const auto entity : keptThings)
		{
			// (the thing named the reader before its mesh and transform are read for the plan: those reads are its own, not
			// a read of it by the row before, which a whole walk, given them by its view, never notes)
			_planReads.reader = entity;
			PlanRow(registry, entity, registry.Get<const Mesh>(entity), registry.Get<const Transform>(entity), walk, true, fits,
			        level);
		}
		registry.Each<const CarriedProp, const Mesh, const Transform>(
		    [&](entt::entity entity, const CarriedProp&, const Mesh& intactMesh, const Transform& transform) {
			    PlanRow(registry, entity, intactMesh, transform, walk, true, fits, level);
		    },
		    entt::exclude<TempleInteriorPart, NotDrawn, Unavailable>);
	}
	profiler.EndSummed(Profiler::Stage::DrawRowsPlan);
	if (!fits || !_renderContext.cutAtomDrawDescs.empty() ||
	    !std::ranges::all_of(_instanceSlots, [this](const InstanceSlots& rows) { return SlotFitsLayout(rows); }))
	{
		return false;
	}
	const auto rowCount = static_cast<uint32_t>(_plannedRows.size());
	_firstPropRow = from + static_cast<uint32_t>(keptThings.size());
	// the second pass over the blocks from `from` on (`from` starts one), as a whole walk writes them
	profiler.BeginSummed(Profiler::Stage::DrawRowsWrite);
	const uint32_t parts = std::max(1u, (rowCount + k_RowBlock - 1) / k_RowBlock);
	const uint32_t firstPart = from / k_RowBlock;
	while (_rowSinks.size() < parts)
	{
		_rowSinks.push_back(std::make_unique<RowSink>());
	}
	_partTimings.resize(std::max<size_t>(_partTimings.size(), parts));
	_partReads.resize(std::max<size_t>(_partReads.size(), parts));
	_plannedInputs.resize(rowCount, 0);
	for (uint32_t part = firstPart; part < parts; ++part)
	{
		_partReads[part].edges.clear();
		_partTimings[part] = {};
	}
	if (_walkPool == nullptr)
	{
		_walkPool = MakeWorkerPool();
	}
	if (_walkPool->GetLaneCount() > 1)
	{
		ecs::ground_marks::MakeState();
	}
	walk.out = {
	    .uniforms = _renderContext.instanceUniforms.data(),
	    .colours = _renderContext.instanceColours.data(),
	    .ownMesh = _renderContext.rowOwnMesh.data(),
	    .heightMapVersion = _renderContext.rowHeightMapVersion.data(),
	    .meltPlace = _renderContext.rowMeltPlace.data(),
	    .boxUniforms = _renderContext.instanceUniforms.data() + _renderContext.instanceUniforms.size() / 2,
	};
	uint32_t end = 0;
	for (uint32_t i = from; i < rowCount; ++i)
	{
		end = std::max(end, _plannedRows[i].idx + 1);
		_renderContext.instanceColours[_plannedRows[i].idx] = glm::vec4(0.0f);
	}
	if (_renderContext.rowOwnMesh.size() < end)
	{
		_renderContext.rowOwnMesh.resize(end, 0);
	}
	if (_renderContext.rowHeightMapVersion.size() < end)
	{
		_renderContext.rowHeightMapVersion.resize(end, RenderContext::k_CurrentHeightMap);
	}
	if (_renderContext.rowMeltPlace.size() < end)
	{
		_renderContext.rowMeltPlace.resize(end);
	}
	walk.out.ownMesh = _renderContext.rowOwnMesh.data();
	walk.out.heightMapVersion = _renderContext.rowHeightMapVersion.data();
	walk.out.meltPlace = _renderContext.rowMeltPlace.data();
	const auto writePart = [this, &registry, &walk, drawBoundingBox, rowCount](uint32_t part) {
		WalkFacts own = walk;
		auto& sink = *_rowSinks[part];
		sink.Clear();
		own.sink = &sink;
		own.timing = &_partTimings[part];
		const uint32_t begin = std::min(rowCount, part * k_RowBlock);
		const uint32_t stop = std::min(rowCount, begin + k_RowBlock);
		if (begin < stop)
		{
			sink.firstRow = _plannedRows[begin].row;
			sink.endRow = _plannedRows[stop - 1].row + 1;
			sink.sway.assign(sink.endRow - sink.firstRow, 0);
		}
		auto& reads = _partReads[part];
		const ecs::Registry::RecordReadsScope recording(&reads);
		for (uint32_t i = begin; i < stop; ++i)
		{
			const auto& planned = _plannedRows[i];
			reads.reader = planned.entity;
			own.row = planned.row;
			own.ownMesh = planned.ownMesh;
			own.inputs.Start(planned.inputs);
			WriteEntityRow(registry, planned.entity, planned.parts, own, planned.mesh, *planned.transform, planned.idx,
			               drawBoundingBox);
			_plannedInputs[i] = own.inputs.Taken();
		}
	};
	_walkPool->ForEach(parts - firstPart, [&writePart, firstPart](size_t part, size_t /*lane*/) {
		writePart(firstPart + static_cast<uint32_t>(part));
	});
	profiler.EndSummed(Profiler::Stage::DrawRowsWrite);
	profiler.BeginSummed(Profiler::Stage::DrawRowsTail);
	// the reads: the old rows' from `from` on out (by reader), the gone props' as sources too, the new rows' in
	{
		size_t indices = _rowOfEntityIndex.size();
		for (const auto entity : oldThings)
		{
			indices = std::max(indices, static_cast<size_t>(entt::to_entity(entity)) + 1);
		}
		for (uint32_t i = from; i < rowCount; ++i)
		{
			indices = std::max(indices, static_cast<size_t>(entt::to_entity(_plannedRows[i].entity)) + 1);
		}
		std::vector<uint8_t> readerWritten(indices, 0);
		for (const auto entity : oldThings)
		{
			readerWritten[static_cast<size_t>(entt::to_entity(entity))] = 1;
		}
		for (uint32_t i = from; i < rowCount; ++i)
		{
			readerWritten[static_cast<size_t>(entt::to_entity(_plannedRows[i].entity))] = 1;
		}
		std::vector<std::pair<entt::entity, entt::entity>> added;
		const auto add = [&added](const ecs::RowReads& reads) {
			for (const auto& [reader, source] : reads.edges)
			{
				added.emplace_back(source, reader);
			}
		};
		add(_planReads);
		for (uint32_t part = firstPart; part < parts; ++part)
		{
			add(_partReads[part]);
		}
		graphics::row_refill::PatchReads(_readsBySource, readerWritten, std::move(added));
		std::unordered_set<entt::entity> gone;
		for (const auto entity : oldThings)
		{
			if (!registry.Valid(entity))
			{
				gone.insert(entity);
			}
		}
		if (!gone.empty())
		{
			std::erase_if(_readsBySource, [&gone](const auto& edge) { return gone.contains(edge.first); });
		}
		// (a whole walk's own: the next one makes it anew)
		_planReads.edges.clear();
	}
	// each row's frame inputs and thing by its place: the rows before `from` as the changed rows' write left them
	_rowFrameInputs.resize(rowCount, 0);
	_rowEntitiesKept.resize(from);
	for (uint32_t i = from; i < rowCount; ++i)
	{
		_rowFrameInputs[i] = _plannedInputs[i];
		_rowEntitiesKept.push_back(_plannedRows[i].entity);
	}
	// what rows share, from every block's list set: the kept blocks' as the changed rows' write spliced them
	_renderContext.sortPoints.clear();
	_renderContext.frozenLooks.clear();
	_renderContext.forcedAlphaRefs.clear();
	_renderContext.objectStatuses.clear();
	_renderContext.gpuSwayedTrees = 0;
	_renderContext.cpuSwayedTrees = 0;
	_scaffoldSizesNow.clear();
	_totemLightsNow.clear();
	if (_rowInstances.size() > from)
	{
		_rowInstances.resize(from);
	}
	for (uint32_t part = 0; part < parts; ++part)
	{
		MergeRowSink(*_rowSinks[part]);
	}
	_renderContext.sortPoints.Seal();
	_renderContext.frozenLooks.Seal();
	_renderContext.forcedAlphaRefs.Seal();
	_renderContext.objectStatuses.Seal();
	// the entries of the props gone, and the shadows' entries that pointed at them
	if (_renderContext.entityInstances.size() != _renderContext.entityRows.size())
	{
		std::unordered_set<entt::entity> drawn;
		drawn.reserve(_renderContext.entityRows.size());
		for (const auto& row : _renderContext.entityRows)
		{
			drawn.insert(row.entity);
		}
		std::erase_if(_renderContext.entityInstances, [&drawn](const auto& entry) { return !drawn.contains(entry.first); });
		ForgetInstanceEntries();
	}
	if (_shadowReceiversStale)
	{
		MakeShadowReceiverEntries();
	}
	if (_rowClasses.size() > rowCount)
	{
		_rowClasses.resize(rowCount);
	}
	KeepForChangedRows();
	// the rows changed this frame: the changed rows' write's before `from`, every row from it
	_changedRows.resize(rowCount, 0);
	std::fill(_changedRows.begin() + from, _changedRows.end(), uint8_t {1});
	// the upload tests the rows written in either step and the atoms'
	if (!RowsIncrementalVerifyOn())
	{
		for (uint32_t i = from; i < rowCount; ++i)
		{
			written.push_back(_plannedRows[i].idx);
		}
		std::ranges::sort(written);
		const auto [last, stop] = std::ranges::unique(written);
		written.erase(last, stop);
		std::vector<graphics::instance_upload::Run> tested;
		for (const auto idx : written)
		{
			if (!tested.empty() && tested.back().first + tested.back().count == idx)
			{
				++tested.back().count;
			}
			else
			{
				tested.push_back({.first = idx, .count = 1});
			}
		}
		tested.push_back({.first = _entityRowsEnd,
		                  .count = static_cast<uint32_t>(_renderContext.instanceUniforms.size()) -
		                           std::min(_entityRowsEnd, static_cast<uint32_t>(_renderContext.instanceUniforms.size()))});
		TestOnlyAtUpload(std::move(tested));
	}
	FollowSpareCounts();
	// every marked entity's classes are found now: the rows before `from` the changed rows' write planned again, the
	// rows from it this walk
	for (const auto index : _classMarkList)
	{
		_classMarks[index] = entt::null;
	}
	_classMarkList.clear();
	profiler.CountPropsPath(true, false, rowCount - from);
	profiler.EndSummed(Profiler::Stage::DrawRowsTail);
	return true;
}

namespace
{
/// (the rows' debug check and verify) two rows' matrices the same as the rows' tells see them: each cell's bits equal,
/// or both cells zero, so a 0 and a -0, which draw alike and which no tell counts as a change, are no difference
[[nodiscard]] bool SameMatrix(const glm::mat4& a, const glm::mat4& b) noexcept
{
	for (int column = 0; column < 4; ++column)
	{
		for (int cell = 0; cell < 4; ++cell)
		{
			const float x = a[column][cell];
			const float y = b[column][cell];
			if (std::bit_cast<uint32_t>(x) != std::bit_cast<uint32_t>(y) && !(x == 0.0f && y == 0.0f))
			{
				return false;
			}
		}
	}
	return true;
}

/// (the debug check of rows not written) the cells of a row's matrix that differ, kept and written again, each with
/// its bits: a value equal to the other (a 0 and a -0) differs in its bits alone
std::string MatrixCellsDiffer(const glm::mat4& kept, const glm::mat4& now)
{
	std::string out;
	for (int column = 0; column < 4; ++column)
	{
		for (int cell = 0; cell < 4; ++cell)
		{
			const float a = kept[column][cell];
			const float b = now[column][cell];
			if (std::bit_cast<uint32_t>(a) != std::bit_cast<uint32_t>(b))
			{
				out += fmt::format("{}[{}][{}] {} ({:#010x}) kept, {} ({:#010x}) now", out.empty() ? "" : "; ", column, cell, a,
				                   std::bit_cast<uint32_t>(a), b, std::bit_cast<uint32_t>(b));
			}
		}
	}
	return out;
}

/// (the debug check of rows not written) where a row's entries of what rows share differ between its block's kept list
/// set and a scratch one written again: none when they are the same
std::string SinkEntriesDiffer(const RowSink& kept, const RowSink& scratch, uint32_t row, uint32_t idx, entt::entity entity)
{
	const auto ofKey = [](const auto& list, auto key) {
		std::vector<std::decay_t<decltype(list.front())>> out;
		std::ranges::copy_if(list, std::back_inserter(out), [key](const auto& entry) { return entry.first == key; });
		return out;
	};
	const auto bytesEqual = [](const auto& a, const auto& b) {
		return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(a.front())) == 0);
	};
	const auto instanceOf = [row](const RowSink& sink) {
		const auto found = std::ranges::find(sink.instances, row, &RowSink::Instance::row);
		return found != sink.instances.end() ? std::optional(*found) : std::nullopt;
	};
	const auto keptInstance = instanceOf(kept);
	const auto scratchInstance = instanceOf(scratch);
	const bool sameInstance =
	    keptInstance.has_value() == scratchInstance.has_value() &&
	    (!keptInstance.has_value() ||
	     (keptInstance->entity == scratchInstance->entity &&
	      keptInstance->instance.meshId == scratchInstance->instance.meshId &&
	      keptInstance->instance.index == scratchInstance->instance.index &&
	      keptInstance->instance.morphWithTerrain == scratchInstance->instance.morphWithTerrain &&
	      keptInstance->instance.receivesDynamicShadow == scratchInstance->instance.receivesDynamicShadow &&
	      keptInstance->instance.ownMeshId == scratchInstance->instance.ownMeshId));
	const auto keptSway = row - kept.firstRow < kept.sway.size() ? kept.sway[row - kept.firstRow] : uint8_t {0};
	if (!bytesEqual(ofKey(kept.sortPoints, idx), ofKey(scratch.sortPoints, idx)))
	{
		return "its sort point";
	}
	if (!bytesEqual(ofKey(kept.frozenLooks, idx), ofKey(scratch.frozenLooks, idx)))
	{
		return "its frozen look";
	}
	// (by value: an index and a byte leave padding between them that no write sets)
	if (ofKey(kept.forcedAlphaRefs, idx) != ofKey(scratch.forcedAlphaRefs, idx))
	{
		return "its forced alpha reference";
	}
	if (ofKey(kept.objectStatuses, idx) != ofKey(scratch.objectStatuses, idx))
	{
		const auto statusOf = [idx](const RowSink& sink) {
			const auto found = std::ranges::find(sink.objectStatuses, idx, &std::pair<uint32_t, uint8_t>::first);
			return found != sink.objectStatuses.end() ? static_cast<int>(found->second) : -1;
		};
		return fmt::format("its status ({} kept, {} now)", statusOf(kept), statusOf(scratch));
	}
	if (!bytesEqual(ofKey(kept.scaffoldSizes, entity), ofKey(scratch.scaffoldSizes, entity)) ||
	    !bytesEqual(ofKey(kept.totemLights, entity), ofKey(scratch.totemLights, entity)))
	{
		return "its scaffold size or totem light";
	}
	if (!sameInstance)
	{
		return "its instance entry";
	}
	if (scratch.sway.empty() || keptSway != scratch.sway.front())
	{
		return "its sway";
	}
	return {};
}
} // namespace

std::string RenderingSystem::DrawnEntriesDiffer(const RowSink& scratch, uint32_t row, uint32_t idx, entt::entity entity) const
{
	// each map by index: the scratch row's entry (its last), and the drawn one
	const auto byIdx = [idx](const auto& map, const auto& list) {
		const auto found = map.find(idx);
		const auto last = std::find_if(list.rbegin(), list.rend(), [idx](const auto& entry) { return entry.first == idx; });
		const bool inScratch = last != list.rend();
		if (inScratch != (found != map.end()))
		{
			return false;
		}
		return !inScratch || std::memcmp(&last->second, &found->second, sizeof(found->second)) == 0;
	};
	if (!byIdx(_renderContext.sortPoints, scratch.sortPoints) || !byIdx(_renderContext.frozenLooks, scratch.frozenLooks) ||
	    !byIdx(_renderContext.forcedAlphaRefs, scratch.forcedAlphaRefs) ||
	    !byIdx(_renderContext.objectStatuses, scratch.objectStatuses))
	{
		return "a drawn sort point, frozen look, forced alpha reference or status";
	}
	if (const auto instance = std::ranges::find(scratch.instances, row, &RowSink::Instance::row);
	    instance != scratch.instances.end())
	{
		const auto drawn = _renderContext.entityInstances.find(entity);
		if (drawn == _renderContext.entityInstances.end() || drawn->second.meshId != instance->instance.meshId ||
		    drawn->second.index != instance->instance.index ||
		    drawn->second.morphWithTerrain != instance->instance.morphWithTerrain ||
		    drawn->second.receivesDynamicShadow != instance->instance.receivesDynamicShadow ||
		    drawn->second.ownMeshId != instance->instance.ownMeshId)
		{
			return "the drawn instance entry";
		}
	}
	return {};
}

void RenderingSystem::SampleUnwrittenRows(const ecs::Registry& registry, const WalkFacts& walk,
                                          std::span<const uint8_t> written)
{
	const auto rows = static_cast<uint32_t>(_plannedRows.size());
	const uint8_t level = DetailLevelNow();
	// (the renderer's own stream, never the game's)
	std::minstd_rand random(_sampleSeed++);
	for (size_t sample = 0; sample < k_SampledRows && rows > 0; ++sample)
	{
		const auto row = static_cast<uint32_t>(random() % rows);
		if (row < written.size() && written[row] != 0)
		{
			continue;
		}
		const auto entity = _rowEntitiesKept[row];
		if (!registry.Valid(entity) || !registry.AllOf<Mesh, Transform>(entity))
		{
			continue;
		}
		const auto& kept = _plannedRows[row];
		// planned again (the kept plan's pointers may be stale), into a scratch row and list set: the drawn ones are
		// only read
		WalkFacts own = walk;
		const auto head = PlanHeadOf(registry, entity, registry.Get<const Mesh>(entity), own, level, row, true);
		glm::mat4 uniform {0.0f};
		glm::mat4 box {0.0f};
		glm::vec4 colour {0.0f};
		entt::id_type ownMesh {0};
		uint32_t heightMapVersion {0};
		std::optional<land_morph::MeltPlace> meltPlace;
		RowSink scratch;
		scratch.firstRow = row;
		scratch.endRow = row + 1;
		scratch.sway.assign(1, 0);
		own.out = {.uniforms = &uniform,
		           .colours = &colour,
		           .ownMesh = &ownMesh,
		           .heightMapVersion = &heightMapVersion,
		           .meltPlace = &meltPlace,
		           .boxUniforms = &box,
		           .first = kept.idx};
		own.sink = &scratch;
		own.timing = nullptr;
		own.rowTiming = false;
		own.row = row;
		own.ownMesh = registry.Get<const Mesh>(entity).id;
		own.inputs.Start(own.inputs.Taken());
		WriteEntityRow(registry, entity, head.parts, own, head.mesh, registry.Get<const Transform>(entity), kept.idx, false);
		const auto idx = kept.idx;
		std::string what;
		if (head.slot != kept.slot || head.mesh.id != kept.mesh.id ||
		    head.needsSorting != _renderContext.sortedInstances.contains(idx))
		{
			what = "plan";
		}
		else if (!SameMatrix(uniform, _renderContext.instanceUniforms[idx]))
		{
			what = "matrix";
		}
		else if (std::memcmp(&colour, &_renderContext.instanceColours[idx], sizeof(colour)) != 0)
		{
			what = "colours";
		}
		else if (ownMesh != _renderContext.rowOwnMesh[idx] || heightMapVersion != _renderContext.rowHeightMapVersion[idx] ||
		         meltPlace != _renderContext.rowMeltPlace[idx])
		{
			what = "own mesh, height map version or melt place";
		}
		else if (const auto block = row / k_RowBlock; block < _keptBlocks && block < _rowSinks.size())
		{
			what = SinkEntriesDiffer(*_rowSinks[block], scratch, row, idx, entity);
		}
		if (what.empty())
		{
			what = DrawnEntriesDiffer(scratch, row, idx, entity);
		}
		if (!what.empty() && _checkedRowsLogged < k_DifferencesLogged)
		{
			++_checkedRowsLogged;
			SPDLOG_LOGGER_WARN(spdlog::get("graphics"),
			                   "Rows incremental check: row {} not written again differs ({}): entity {} ({}), its inputs "
			                   "{:#x}, moved {:#x}",
			                   row, what, entt::to_integral(entity), registry.DescribeForProfile(entity), _rowFrameInputs[row],
			                   _changedMoved);
			if (what == "matrix")
			{
				SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "Rows incremental check: row {} matrix cells: {}; {}", row,
				                   MatrixCellsDiffer(_renderContext.instanceUniforms[idx], uniform),
				                   openblack::ecs::DescribeDrawnPose(registry, entity));
			}
		}
	}
}

/// What a write of the changed rows alone left, to compare with the whole refill's
struct RenderingSystem::ChangedRowsSnapshot
{
	uint32_t end {0};
	std::vector<glm::mat4> uniforms;
	std::vector<glm::vec4> colours;
	std::vector<entt::id_type> ownMesh;
	std::vector<uint32_t> heightMapVersion;
	std::vector<std::optional<land_morph::MeltPlace>> meltPlace;
	std::vector<RenderContext::EntityRow> entityRows;
	std::vector<std::pair<entt::entity, RenderContext::EntityInstance>> entityInstances;
	std::vector<uint32_t> sortedInstances;
	graphics::RowMap<glm::vec3> sortPoints;
	graphics::RowMap<RenderContext::FrozenLook> frozenLooks;
	graphics::RowMap<uint8_t> forcedAlphaRefs;
	graphics::RowMap<uint8_t> objectStatuses;
	std::vector<std::pair<entt::entity, float>> scaffoldSizes;
	std::vector<std::pair<entt::entity, graphics::haze::ObjectColours>> totemLights;
	uint32_t gpuSwayedTrees {0};
	uint32_t cpuSwayedTrees {0};
	/// the debug boxes' rows (the uniforms' second half) and the dynamic shadows' receivers
	std::vector<glm::mat4> boxUniforms;
	std::vector<entt::entity> shadowReceivers;
};

struct RenderingSystem::ChangedRowsChain
{
	std::vector<PlannedRow> plannedRows;
	std::vector<RowSink> sinks;
	std::vector<std::pair<entt::entity, entt::entity>> readsBySource;
	std::vector<graphics::row_inputs::Mask> rowFrameInputs;
	std::vector<entt::entity> rowEntitiesKept;
	std::vector<uint32_t> rowOfIdx;
	std::vector<uint32_t> rowOfEntityIndex;
	bool anyTreeKept {false};
	uint32_t keptBlocks {0};
	bool keptForChangedRows {false};
};

std::unique_ptr<RenderingSystem::ChangedRowsChain> RenderingSystem::TakeChangedRowsChain() const
{
	auto chain = std::make_unique<ChangedRowsChain>();
	chain->plannedRows = _plannedRows;
	for (uint32_t block = 0; block < _keptBlocks && block < _rowSinks.size(); ++block)
	{
		chain->sinks.push_back(*_rowSinks[block]);
	}
	chain->readsBySource = _readsBySource;
	chain->rowFrameInputs = _rowFrameInputs;
	chain->rowEntitiesKept = _rowEntitiesKept;
	chain->rowOfIdx = _rowOfIdx;
	chain->rowOfEntityIndex = _rowOfEntityIndex;
	chain->anyTreeKept = _anyTreeKept;
	chain->keptBlocks = _keptBlocks;
	chain->keptForChangedRows = _keptForChangedRows;
	return chain;
}

void RenderingSystem::PutBackChangedRowsChain(ChangedRowsChain& chain)
{
	_plannedRows = std::move(chain.plannedRows);
	while (_rowSinks.size() < chain.sinks.size())
	{
		_rowSinks.push_back(std::make_unique<RowSink>());
	}
	for (size_t block = 0; block < chain.sinks.size(); ++block)
	{
		*_rowSinks[block] = std::move(chain.sinks[block]);
	}
	_readsBySource = std::move(chain.readsBySource);
	_rowFrameInputs = std::move(chain.rowFrameInputs);
	_rowEntitiesKept = std::move(chain.rowEntitiesKept);
	_rowOfIdx = std::move(chain.rowOfIdx);
	_rowOfEntityIndex = std::move(chain.rowOfEntityIndex);
	_anyTreeKept = chain.anyTreeKept;
	_keptBlocks = chain.keptBlocks;
	_keptForChangedRows = chain.keptForChangedRows;
}

// What the instance check's build (a whole layout and walk) writes of the walk's own state and a later walk reads:
// kept before the check and put back after it, so the walk after a check goes on from the build that is drawn. The
// rest of what that build writes needs no putting back: the context's lists the check puts back itself (the others
// the walk writes are put back here); the entries' pointers (_rowInstances) are forgotten after it; the scratch every
// walk fills anew before reading it (_planReads, _partReads, _partTimings, _patchSinks, _patchReads, _changedRows,
// _changedMoved, _walkPool); what the frame's start made and the check's walk rebuilds alike from the same registry
// (_particleMeshes, _landBlocks, _landBlocksASide); the upload's tested runs and layout count, which the check's
// layout drops (the upload after it then tests every row, as after any layout); the props' path's own (_propsChanged,
// cleared by the drawn build before the check; _propsFrom and _propsPathWritten, set only by a refill's props frame,
// which the check's whole layout never takes); and the debug counters and timings (the logged counts,
// _propsChainLogged, _rowTiming, _sampleSeed)
struct RenderingSystem::WalkState final: WalkStateKept
{
	std::unique_ptr<ChangedRowsChain> chain;
	std::vector<RowSink> allSinks;
	std::vector<graphics::row_inputs::Mask> plannedInputs;
	std::vector<InstanceSlots> instanceSlots;
	std::array<uint32_t, k_RowRanges + 1> rangeBegin {};
	std::vector<uint32_t> rowSlots;
	uint32_t entityRowsEnd {0};
	std::vector<std::pair<entt::entity, RowClasses>> rowClasses;
	bool rowClassesStale {true};
	std::vector<entt::entity> classMarks;
	std::vector<uint32_t> classMarkList;
	graphics::row_inputs::FrameInputs frameInputs;
	std::vector<uint32_t> inputBytes;
	std::vector<uint8_t> landCellsVerifyTexels;
	uint64_t landCellsVerifyChanges {0};
	std::vector<uint32_t> lastTiles;
	bool inputsNoted {false};
	std::optional<uint8_t> treeBrightness;
	std::unordered_map<entt::entity, graphics::haze::ObjectColours> totemLightsNow;
	std::unordered_map<entt::entity, float> scaffoldSizesNow;
	bool shadowReceiversStale {true};
	// each prop mesh's spare room, as the drawn layout set it
	std::unordered_map<entt::id_type, uint32_t> slotCapacity;
	// the props' first row in the drawn walk, from which a props' frame plans the rows again
	uint32_t firstPropRow {std::numeric_limits<uint32_t>::max()};
	// the context's lists the walk writes that the check does not put back (by instance index, or the frame's)
	decltype(RenderContext::rowOwnMesh) rowOwnMesh;
	decltype(RenderContext::rowMeltPlace) rowMeltPlace;
	decltype(RenderContext::rowHeightMapVersion) rowHeightMapVersion;
	decltype(RenderContext::objectStatuses) objectStatuses;
	decltype(RenderContext::frozenLooks) frozenLooks;
	decltype(RenderContext::forcedAlphaRefs) forcedAlphaRefs;
	decltype(RenderContext::gpuSwayedTrees) gpuSwayedTrees;
	decltype(RenderContext::cpuSwayedTrees) cpuSwayedTrees;
	decltype(RenderContext::treeLeans) treeLeans;
	decltype(RenderContext::environmentMappedMeshes) environmentMappedMeshes;
};

std::unique_ptr<RenderingSystemCommon::WalkStateKept> RenderingSystem::KeepWalkState() const
{
	auto kept = std::make_unique<WalkState>();
	kept->chain = TakeChangedRowsChain();
	for (const auto& sink : _rowSinks)
	{
		kept->allSinks.push_back(*sink);
	}
	kept->plannedInputs = _plannedInputs;
	kept->instanceSlots = _instanceSlots;
	kept->rangeBegin = _rangeBegin;
	kept->rowSlots = _rowSlots;
	kept->entityRowsEnd = _entityRowsEnd;
	kept->rowClasses = _rowClasses;
	kept->rowClassesStale = _rowClassesStale;
	kept->classMarks = _classMarks;
	kept->classMarkList = _classMarkList;
	kept->frameInputs = _frameInputs;
	kept->inputBytes = _inputBytes;
	kept->landCellsVerifyTexels = _landCellsVerifyTexels;
	kept->landCellsVerifyChanges = _landCellsVerifyChanges;
	kept->lastTiles = _lastTiles;
	kept->inputsNoted = _inputsNoted;
	kept->treeBrightness = _treeBrightness;
	kept->totemLightsNow = _totemLightsNow;
	kept->scaffoldSizesNow = _scaffoldSizesNow;
	kept->shadowReceiversStale = _shadowReceiversStale;
	kept->slotCapacity = _slotCapacity;
	kept->firstPropRow = _firstPropRow;
	kept->rowOwnMesh = _renderContext.rowOwnMesh;
	kept->rowMeltPlace = _renderContext.rowMeltPlace;
	kept->rowHeightMapVersion = _renderContext.rowHeightMapVersion;
	kept->objectStatuses = _renderContext.objectStatuses;
	kept->frozenLooks = _renderContext.frozenLooks;
	kept->forcedAlphaRefs = _renderContext.forcedAlphaRefs;
	kept->gpuSwayedTrees = _renderContext.gpuSwayedTrees;
	kept->cpuSwayedTrees = _renderContext.cpuSwayedTrees;
	kept->treeLeans = _renderContext.treeLeans;
	kept->environmentMappedMeshes = _renderContext.environmentMappedMeshes;
	return kept;
}

void RenderingSystem::PutBackWalkState(WalkStateKept& kept)
{
	auto& state = static_cast<WalkState&>(kept);
	PutBackChangedRowsChain(*state.chain);
	// every block's sink, the kept blocks' included (the chain's), as the drawn build left them
	while (_rowSinks.size() < state.allSinks.size())
	{
		_rowSinks.push_back(std::make_unique<RowSink>());
	}
	for (size_t block = 0; block < state.allSinks.size(); ++block)
	{
		*_rowSinks[block] = std::move(state.allSinks[block]);
	}
	_plannedInputs = std::move(state.plannedInputs);
	_instanceSlots = std::move(state.instanceSlots);
	_rangeBegin = state.rangeBegin;
	_rowSlots = std::move(state.rowSlots);
	_entityRowsEnd = state.entityRowsEnd;
	_rowClasses = std::move(state.rowClasses);
	_rowClassesStale = state.rowClassesStale;
	_classMarks = std::move(state.classMarks);
	_classMarkList = std::move(state.classMarkList);
	_frameInputs = std::move(state.frameInputs);
	_inputBytes = std::move(state.inputBytes);
	_landCellsVerifyTexels = std::move(state.landCellsVerifyTexels);
	_landCellsVerifyChanges = state.landCellsVerifyChanges;
	_lastTiles = std::move(state.lastTiles);
	_inputsNoted = state.inputsNoted;
	_treeBrightness = state.treeBrightness;
	_totemLightsNow = std::move(state.totemLightsNow);
	_scaffoldSizesNow = std::move(state.scaffoldSizesNow);
	_shadowReceiversStale = state.shadowReceiversStale;
	_slotCapacity = std::move(state.slotCapacity);
	_firstPropRow = state.firstPropRow;
	_renderContext.rowOwnMesh = std::move(state.rowOwnMesh);
	_renderContext.rowMeltPlace = std::move(state.rowMeltPlace);
	_renderContext.rowHeightMapVersion = std::move(state.rowHeightMapVersion);
	_renderContext.objectStatuses = std::move(state.objectStatuses);
	_renderContext.frozenLooks = std::move(state.frozenLooks);
	_renderContext.forcedAlphaRefs = std::move(state.forcedAlphaRefs);
	_renderContext.gpuSwayedTrees = std::move(state.gpuSwayedTrees);
	_renderContext.cpuSwayedTrees = std::move(state.cpuSwayedTrees);
	_renderContext.treeLeans = std::move(state.treeLeans);
	_renderContext.environmentMappedMeshes = std::move(state.environmentMappedMeshes);
}

void RenderingSystem::ComparePropsChain(const ChangedRowsChain& props) const
{
	// the first list that differs, with its place
	std::string what;
	const auto rows = std::min(props.plannedRows.size(), _plannedRows.size());
	if (props.plannedRows.size() != _plannedRows.size())
	{
		what = fmt::format("planned rows: {}, then {} (the whole refill's)", props.plannedRows.size(), _plannedRows.size());
	}
	for (size_t i = 0; i < rows && what.empty(); ++i)
	{
		const auto& a = props.plannedRows[i];
		const auto& b = _plannedRows[i];
		if (a.entity != b.entity || a.slot != b.slot || a.idx != b.idx || a.row != b.row)
		{
			what = fmt::format("planned row {}: entity {} slot {} index {}, then entity {} slot {} index {}", i,
			                   entt::to_integral(a.entity), a.slot, a.idx, entt::to_integral(b.entity), b.slot, b.idx);
		}
	}
	const auto first = [](const auto& a, const auto& b) -> std::optional<size_t> {
		if (a.size() != b.size())
		{
			return std::min(a.size(), b.size());
		}
		for (size_t i = 0; i < a.size(); ++i)
		{
			if (!(a[i] == b[i]))
			{
				return i;
			}
		}
		return std::nullopt;
	};
	const auto list = [&](std::string_view name, const auto& a, const auto& b) {
		if (what.empty())
		{
			if (const auto at = first(a, b); at.has_value())
			{
				what = fmt::format("{} at {} ({} entries, then {})", name, *at, a.size(), b.size());
			}
		}
	};
	list("the reads by source", props.readsBySource, _readsBySource);
	// (the frame inputs from the props' first block on: a row before it not written again keeps those it read when it
	// last was, as every write of the changed rows alone leaves them)
	const auto inputsFrom = [this](const auto& inputs) {
		return std::vector<graphics::row_inputs::Mask>(inputs.begin() + std::min<size_t>(_propsFrom, inputs.size()),
		                                               inputs.end());
	};
	list("the rows' frame inputs", inputsFrom(props.rowFrameInputs), inputsFrom(_rowFrameInputs));
	list("the rows' things", props.rowEntitiesKept, _rowEntitiesKept);
	list("the rows by index", props.rowOfIdx, _rowOfIdx);
	list("the rows by thing", props.rowOfEntityIndex, _rowOfEntityIndex);
	if (what.empty() && props.keptBlocks != _keptBlocks)
	{
		what = fmt::format("the kept blocks: {}, then {}", props.keptBlocks, _keptBlocks);
	}
	if (what.empty() || _propsChainLogged >= 20)
	{
		return;
	}
	++_propsChainLogged;
	if (auto logger = spdlog::get("game"); logger != nullptr)
	{
		SPDLOG_LOGGER_WARN(logger, "Rows verify: a carried props' frame left {} other than the whole refill", what);
	}
}

std::unique_ptr<RenderingSystem::ChangedRowsSnapshot> RenderingSystem::SnapshotChangedRows() const
{
	auto snapshot = std::make_unique<ChangedRowsSnapshot>();
	const auto end = std::min<size_t>(_entityRowsEnd, _renderContext.instanceUniforms.size());
	snapshot->end = static_cast<uint32_t>(end);
	snapshot->uniforms.assign(_renderContext.instanceUniforms.begin(), _renderContext.instanceUniforms.begin() + end);
	snapshot->colours.assign(_renderContext.instanceColours.begin(), _renderContext.instanceColours.begin() + end);
	const auto upTo = [end](const auto& list) { return std::min(end, list.size()); };
	snapshot->ownMesh.assign(_renderContext.rowOwnMesh.begin(),
	                         _renderContext.rowOwnMesh.begin() + upTo(_renderContext.rowOwnMesh));
	snapshot->heightMapVersion.assign(_renderContext.rowHeightMapVersion.begin(),
	                                  _renderContext.rowHeightMapVersion.begin() + upTo(_renderContext.rowHeightMapVersion));
	snapshot->meltPlace.assign(_renderContext.rowMeltPlace.begin(),
	                           _renderContext.rowMeltPlace.begin() + upTo(_renderContext.rowMeltPlace));
	snapshot->entityRows = _renderContext.entityRows;
	snapshot->entityInstances = SortedEntries(_renderContext.entityInstances);
	snapshot->sortedInstances.assign(_renderContext.sortedInstances.begin(), _renderContext.sortedInstances.end());
	std::ranges::sort(snapshot->sortedInstances);
	snapshot->sortPoints = _renderContext.sortPoints;
	snapshot->frozenLooks = _renderContext.frozenLooks;
	snapshot->forcedAlphaRefs = _renderContext.forcedAlphaRefs;
	snapshot->objectStatuses = _renderContext.objectStatuses;
	snapshot->scaffoldSizes = SortedEntries(_scaffoldSizesNow);
	snapshot->totemLights = SortedEntries(_totemLightsNow);
	snapshot->gpuSwayedTrees = _renderContext.gpuSwayedTrees;
	snapshot->cpuSwayedTrees = _renderContext.cpuSwayedTrees;
	const auto half = _renderContext.instanceUniforms.size() / 2;
	const auto boxEnd = std::min(_renderContext.instanceUniforms.size(), half + end);
	snapshot->boxUniforms.assign(_renderContext.instanceUniforms.begin() + static_cast<std::ptrdiff_t>(half),
	                             _renderContext.instanceUniforms.begin() + static_cast<std::ptrdiff_t>(boxEnd));
	for (const auto& [entity, instance] : _renderContext.shadowReceiverEntries)
	{
		snapshot->shadowReceivers.push_back(entity);
	}
	return snapshot;
}

void RenderingSystem::CompareChangedRows(const ChangedRowsSnapshot& written, const ecs::Registry& registry)
{
	// the first difference: a row's (with why it was or was not written again), else a list's
	std::string what;
	uint32_t row = std::numeric_limits<uint32_t>::max();
	// the place of a row-by-place difference, when the first difference is one
	std::optional<size_t> at;
	const auto end = std::min<size_t>(written.end, _renderContext.instanceUniforms.size());
	for (size_t idx = 0; idx < end && what.empty(); ++idx)
	{
		const bool uniform = !SameMatrix(written.uniforms[idx], _renderContext.instanceUniforms[idx]);
		const bool colour = std::memcmp(&written.colours[idx], &_renderContext.instanceColours[idx], sizeof(glm::vec4)) != 0;
		const bool others = (idx < written.ownMesh.size() && written.ownMesh[idx] != _renderContext.rowOwnMesh[idx]) ||
		                    (idx < written.heightMapVersion.size() &&
		                     written.heightMapVersion[idx] != _renderContext.rowHeightMapVersion[idx]) ||
		                    (idx < written.meltPlace.size() && written.meltPlace[idx] != _renderContext.rowMeltPlace[idx]);
		if (uniform || colour || others)
		{
			what = uniform ? "matrix" : colour ? "colours" : "own mesh, height map version or melt place";
			row = idx < _rowOfIdx.size() ? _rowOfIdx[idx] : std::numeric_limits<uint32_t>::max();
			at = idx;
		}
	}
	const auto sameRows = [&]() {
		if (written.entityRows.size() != _renderContext.entityRows.size())
		{
			return false;
		}
		for (size_t i = 0; i < written.entityRows.size(); ++i)
		{
			const auto& a = written.entityRows[i];
			const auto& b = _renderContext.entityRows[i];
			if (a.entity != b.entity || a.index != b.index || a.drawnBy != b.drawnBy || a.step != b.step)
			{
				return false;
			}
		}
		return true;
	};
	const auto sameInstances = [&]() {
		const auto now = SortedEntries(_renderContext.entityInstances);
		return std::ranges::equal(written.entityInstances, now, [](const auto& a, const auto& b) {
			return a.first == b.first && a.second.meshId == b.second.meshId && a.second.index == b.second.index &&
			       a.second.morphWithTerrain == b.second.morphWithTerrain &&
			       a.second.receivesDynamicShadow == b.second.receivesDynamicShadow && a.second.ownMeshId == b.second.ownMeshId;
		});
	};
	const auto sameMap = [](const auto& a, const auto& b, auto equal) {
		return std::ranges::equal(
		    a, b, [&equal](const auto& x, const auto& y) { return x.first == y.first && equal(x.second, y.second); });
	};
	const auto bytes = [](const auto& a, const auto& b) { return std::memcmp(&a, &b, sizeof(a)) == 0; };
	std::vector<uint32_t> sorted(_renderContext.sortedInstances.begin(), _renderContext.sortedInstances.end());
	std::ranges::sort(sorted);
	if (what.empty())
	{
		what =
		    !sameRows()                                                      ? "entity rows"
		    : !sameInstances()                                               ? "entity instances"
		    : written.sortedInstances != sorted                              ? "sorted instances"
		    : !sameMap(written.sortPoints, _renderContext.sortPoints, bytes) ? "sort points"
		    : !sameMap(written.frozenLooks, _renderContext.frozenLooks,
		               [](const auto& a, const auto& b) { return a.amount == b.amount && a.colour == b.colour; })
		        ? "frozen looks"
		    : !sameMap(written.forcedAlphaRefs, _renderContext.forcedAlphaRefs, std::equal_to<>()) ? "forced alpha refs"
		    : !sameMap(written.objectStatuses, _renderContext.objectStatuses, std::equal_to<>())   ? "statuses"
		    : !sameMap(written.scaffoldSizes, SortedEntries(_scaffoldSizesNow), std::equal_to<>()) ? "scaffold sizes"
		    : !sameMap(written.totemLights, SortedEntries(_totemLightsNow),
		               [](const auto& a, const auto& b) { return a.colour == b.colour && a.specular == b.specular; })
		        ? "totem lights"
		    : written.gpuSwayedTrees != _renderContext.gpuSwayedTrees || written.cpuSwayedTrees != _renderContext.cpuSwayedTrees
		        ? "sway counts"
		        : "";
	}
	if (what.empty())
	{
		const auto half = _renderContext.instanceUniforms.size() / 2;
		const bool boxes =
		    written.boxUniforms.size() <= _renderContext.instanceUniforms.size() - half &&
		    (written.boxUniforms.empty() || std::memcmp(written.boxUniforms.data(), &_renderContext.instanceUniforms[half],
		                                                written.boxUniforms.size() * sizeof(glm::mat4)) == 0);
		std::vector<entt::entity> receivers;
		for (const auto& [entity, instance] : _renderContext.shadowReceiverEntries)
		{
			receivers.push_back(entity);
		}
		what = !boxes ? "debug boxes" : receivers != written.shadowReceivers ? "shadow receivers" : "";
	}
	if (what.empty() || _changedRowsLogged >= k_DifferencesLogged)
	{
		return;
	}
	++_changedRowsLogged;
	if (row < _rowEntitiesKept.size())
	{
		const auto entity = _rowEntitiesKept[row];
		const bool wasWritten = row < _changedRows.size() && _changedRows[row] != 0;
		SPDLOG_LOGGER_WARN(spdlog::get("graphics"),
		                   "Rows incremental verify: row {} differs ({}), {} written again: entity {} ({}), its inputs "
		                   "{:#x}, moved {:#x}",
		                   row, what, wasWritten ? "it was" : "it was not", entt::to_integral(entity),
		                   registry.DescribeForProfile(entity), _rowFrameInputs[row], _changedMoved);
	}
	else
	{
		// a place no row holds (a range's spare room) names its index and both values; a list names itself
		if (at.has_value() && what == "colours")
		{
			const auto& a = written.colours[*at];
			const auto& b = _renderContext.instanceColours[*at];
			SPDLOG_LOGGER_WARN(
			    spdlog::get("graphics"),
			    "Rows incremental verify: the colours differ at index {}, no row's (spare room): ({}, {}, {}, {}), "
			    "then ({}, {}, {}, {}) (the whole refill's)",
			    *at, a.x, a.y, a.z, a.w, b.x, b.y, b.z, b.w);
			return;
		}
		SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "Rows incremental verify: the {} differ{}", what,
		                   at.has_value() ? fmt::format(" at index {}, no row's", *at) : std::string {});
	}
}

bool RenderingSystem::ClearsRowColoursItself() const
{
	return RowsIncrementalOn();
}

bool RenderingSystem::WriteEntityRows(bool drawBoundingBox, bool check)
{
	const auto& registry = Locator::entitiesRegistry::value();
	// a refill (`check`) that finds an entity the draw lists have no room for
	bool fits = true;
	// a refill of the changed rows alone (unless OPENBLACK_ROWS_INCREMENTAL=0), else the whole refill below
	std::unique_ptr<ChangedRowsSnapshot> changedRows;
	std::unique_ptr<ChangedRowsChain> changedRowsChain;
	if (check && RowsIncrementalOn())
	{
		// a frame whose carried props came or went: the changed rows before the props' first block alone, then every
		// row from that block on planned and written again (WritePropsFrom; the rows before it keep their places, the
		// props being walked last); else, or when the changed rows alone cannot, every row again into the ranges it has
		// (the props' spare room takes them)
		bool written = false;
		if (_propsChanged)
		{
			if (_propsMovedOthers)
			{
				// a prop's destroy moved another thing's walk place (before the props' block, maybe): every row again
				Locator::profiler::value().CountPropsPathMoved();
			}
			else if (_firstPropRow <= _renderContext.entityRows.size() && !_renderContext.dirtyAll && !_rowClassesStale &&
			         !drawBoundingBox)
			{
				const auto from = prop_rows::FirstBlockRow(_firstPropRow, k_RowBlock);
				std::vector<uint32_t> writtenIdx;
				if (WriteChangedRows(registry, drawBoundingBox, from, &writtenIdx))
				{
					if (!WritePropsFrom(registry, drawBoundingBox, from, std::move(writtenIdx)))
					{
						// no room for the props, or a kept row's thing changed: laid out again by the caller
						// (the frame's inputs are noted already: the whole layout's walk does not note them again)
						Locator::profiler::value().CountPropsPath(false, true, 0);
						return false;
					}
					written = true;
					_propsPathWritten = RowsIncrementalVerifyOn();
					_propsFrom = from;
				}
				else
				{
					Locator::profiler::value().CountPropsPath(false, false, 0);
				}
			}
		}
		else
		{
			written = WriteChangedRows(registry, drawBoundingBox);
		}
		if (written)
		{
			if (!RowsIncrementalVerifyOn())
			{
				_inputsNoted = false;
				return true;
			}
			// (OPENBLACK_ROWS_INCREMENTAL_VERIFY=1) the whole refill after it, which is the one drawn, compared at the end
			changedRows = SnapshotChangedRows();
			changedRowsChain = TakeChangedRowsChain();
			_scaffoldSizesNow.clear();
			_totemLightsNow.clear();
		}
		// the whole refill's colours from nothing, as PrepareDraw clears them without the flag
		std::fill(_renderContext.instanceColours.begin(), _renderContext.instanceColours.end(), glm::vec4(0.0f));
	}

	// the ranges of the draw lists, each with the rows this walk has written into it so far
	LayOutSlots();
	// the rows' classes the last walks found, unless an entity may have gained or lost one since
	if (_rowClassesStale)
	{
		_rowClasses.clear();
		_rowClassesStale = false;
	}
	// the marks this walk answers; those made during it stay for the next
	const auto marks = std::move(_classMarkList);
	_classMarkList.clear();
	_renderContext.instancePoses.clear();
	_renderContext.sortPoints.clear();
	_renderContext.forcedAlphaRefs.clear();
	_renderContext.objectStatuses.clear();
	_renderContext.frozenLooks.clear();

	// Set transforms for instanced draw at offsets: each entity's row and its static shadow's, kept in entityRows
	_renderContext.entityRows.clear();
	_renderContext.sortedInstances.clear();
	_renderContext.gpuSwayedTrees = 0;
	_renderContext.cpuSwayedTrees = 0;
	// the leans the rows are swayed by, the GPU's and the CPU's alike, taken as the rows are written
	if (Locator::vegetation::has_value())
	{
		const auto& vegetation = Locator::vegetation::value();
		_renderContext.treeLeans =
		    graphics::tree_sway::LeansOf([&vegetation](uint8_t slot) { return vegetation.GetLean(slot); });
	}
	// the frame's inputs the rows read that are not entities, each one's version moved only when its value changed:
	// for the write of the changed rows alone, its verify, or the draw rows' own profile counts
	// (OPENBLACK_PROFILE_ROWS); otherwise the game pays nothing for them
	const bool noteInputs = Locator::profiler::value().CountingRows() || instance_verify::Enabled() || RowsIncrementalOn();
	// (the frame's inputs noted once a frame: a write of the changed rows alone that gave way, or that the verify
	// follows, noted them already)
	const bool notedAlready = std::exchange(_inputsNoted, false);
	if (!noteInputs)
	{
		_rowEntitiesKept.clear();
	}
	else if (!notedAlready)
	{
		NoteFrameInputs();
		CountRowEstimate(check);
	}
	const uint8_t level = DetailLevelNow();
	auto walk = WalkFactsOf(registry);
	// (debug, OPENBLACK_PROFILE) the three parts' wall times
	auto& profiler = Locator::profiler::value();
	profiler.BeginSummed(Profiler::Stage::DrawRowsPlan);
	// the first pass: each drawn entity's row, its slot and its index in walk order (the ranges filled as they are
	// taken); the second writes each row's body
	_plannedRows.clear();
	// the other entities each row's planning reads, noted as it reads them
	_planReads.edges.clear();
	std::optional<ecs::Registry::RecordReadsScope> planRecording(std::in_place, &_planReads);
	const auto planRow = [this, &registry, &fits, check, level, &walk](entt::entity entity, const Mesh& intactMesh,
	                                                                   const Transform& transform) {
		PlanRow(registry, entity, intactMesh, transform, walk, check, fits, level);
	};
	// the villagers' carried props after every other thing: made and gone as the villagers take up and put down their
	// tools, they then move only the walk's last places, and their rows fill the end of their meshes' ranges
	registry.Each<const Mesh, const Transform>(planRow, entt::exclude<TempleInteriorPart, NotDrawn, Unavailable, CarriedProp>);
	// (the carried props' first row, from which a props' frame plans the rows again)
	const auto propsFrom = static_cast<uint32_t>(_renderContext.entityRows.size());
	registry.Each<const CarriedProp, const Mesh, const Transform>(
	    [&planRow](entt::entity entity, const CarriedProp&, const Mesh& intactMesh, const Transform& transform) {
		    planRow(entity, intactMesh, transform);
	    },
	    entt::exclude<TempleInteriorPart, NotDrawn, Unavailable>);
	planRecording.reset();
	// (none if the walk stopped: a layout follows)
	_firstPropRow = fits ? propsFrom : std::numeric_limits<uint32_t>::max();
	// before the second pass, what its rows share and would otherwise make as they go: the row lists' room for every
	// planned row (each written at its own index), and the trees' brightness of the frame (TreeBrightness, the same for
	// every tree)
	uint32_t end = 0;
	bool anyTree = false;
	for (const auto& planned : _plannedRows)
	{
		end = std::max(end, planned.idx + 1);
		anyTree = anyTree || planned.parts.tree != nullptr;
	}
	if (_renderContext.rowOwnMesh.size() < end)
	{
		_renderContext.rowOwnMesh.resize(end, 0);
	}
	if (_renderContext.rowHeightMapVersion.size() < end)
	{
		_renderContext.rowHeightMapVersion.resize(end, RenderContext::k_CurrentHeightMap);
	}
	if (_renderContext.rowMeltPlace.size() < end)
	{
		_renderContext.rowMeltPlace.resize(end);
	}
	if (anyTree && !_treeBrightness.has_value())
	{
		_treeBrightness = ecs::TreeBrightness();
	}
	if (noteInputs)
	{
		_frameInputs.NoteValues(FrameInput::TreeBrightness, _treeBrightness.has_value(), _treeBrightness.value_or(uint8_t {0}));
	}
	profiler.EndSummed(Profiler::Stage::DrawRowsPlan);
	profiler.BeginSummed(Profiler::Stage::DrawRowsWrite);
	// the second pass: each planned row's body, in the first pass's order (a refill that found no room has planned the
	// rows before the one that found none, which are written as before). The rows are cut into runs (one with one
	// thread, a few per thread with more; the walk's pool), each with its own copy of the walk's facts, its own lists of
	// what rows share and its own times; the runs' lists go into the context after the pass in the runs' order, which
	// is the rows' order, so any number of threads gives the same context as one
	// (the walk's pool, its threads shared with the other systems' pools: WorkerPools, OPENBLACK_WALK_THREADS; with
	// none, the calling thread's alone)
	if (_walkPool == nullptr)
	{
		_walkPool = MakeWorkerPool();
	}
	const auto threads = static_cast<uint32_t>(_walkPool->GetLaneCount());
	const auto rowCount = static_cast<uint32_t>(_plannedRows.size());
	// the runs, taken as the threads come free (a thread on a slower core takes fewer): the rows' blocks (k_RowBlock
	// rows each, the last shorter), each keeping its own lists so a write of the changed rows alone can redo only the
	// blocks it touches
	const uint32_t parts = std::max(1u, (rowCount + k_RowBlock - 1) / k_RowBlock);
	while (_rowSinks.size() < parts)
	{
		_rowSinks.push_back(std::make_unique<RowSink>());
	}
	_partTimings.assign(parts, {});
	_partReads.resize(std::max<size_t>(_partReads.size(), parts));
	// the frame's inputs each planned row reads, written by the run that writes the row
	if (noteInputs)
	{
		_plannedInputs.assign(rowCount, 0);
	}
	for (uint32_t part = 0; part < parts; ++part)
	{
		_partReads[part].edges.clear();
	}
	if (threads > 1)
	{
		// the lazily made state a row reads (the ground marks'), made here so the threads only read it
		ecs::ground_marks::MakeState();
	}
	// the rows are written into the context's lists (their room made above)
	walk.out = {
	    .uniforms = _renderContext.instanceUniforms.data(),
	    .colours = _renderContext.instanceColours.data(),
	    .ownMesh = _renderContext.rowOwnMesh.data(),
	    .heightMapVersion = _renderContext.rowHeightMapVersion.data(),
	    .meltPlace = _renderContext.rowMeltPlace.data(),
	    .boxUniforms = _renderContext.instanceUniforms.data() + _renderContext.instanceUniforms.size() / 2,
	};
	const auto writePart = [this, &registry, &walk, drawBoundingBox, rowCount, noteInputs](uint32_t part) {
		WalkFacts own = walk;
		auto& sink = *_rowSinks[part];
		sink.Clear();
		own.sink = &sink;
		own.timing = &_partTimings[part];
		const uint32_t begin = std::min(rowCount, part * k_RowBlock);
		const uint32_t end = std::min(rowCount, begin + k_RowBlock);
		if (begin < end)
		{
			sink.firstRow = _plannedRows[begin].row;
			sink.endRow = _plannedRows[end - 1].row + 1;
			sink.sway.assign(sink.endRow - sink.firstRow, 0);
		}
		// the other entities each row reads, noted on this run's thread
		auto& reads = _partReads[part];
		const ecs::Registry::RecordReadsScope recording(&reads);
		for (uint32_t i = begin; i < end; ++i)
		{
			const auto& planned = _plannedRows[i];
			reads.reader = planned.entity;
			own.row = planned.row;
			own.ownMesh = planned.ownMesh;
			own.inputs.Start(planned.inputs);
			PartTimer rowTime(planned.sampled ? &(*own.timing)[1] : nullptr);
			WriteEntityRow(registry, planned.entity, planned.parts, own, planned.mesh, *planned.transform, planned.idx,
			               drawBoundingBox);
			if (noteInputs)
			{
				_plannedInputs[i] = own.inputs.Taken();
			}
		}
	};
	const auto untouched =
	    instance_verify::Enabled() ? std::optional<PassUntouched>(PassUntouched::Of(registry)) : std::nullopt;
	_walkPool->ForEach(parts, [&writePart](size_t part, size_t /*lane*/) { writePart(static_cast<uint32_t>(part)); });
	profiler.EndSummed(Profiler::Stage::DrawRowsWrite);
	profiler.BeginSummed(Profiler::Stage::DrawRowsTail);
	// (debug, OPENBLACK_INSTANCE_VERIFY=1) the pass made no storage and drew no random number
	if (untouched.has_value() && !(*untouched == PassUntouched::Of(registry)))
	{
		if (auto logger = spdlog::get("game"); logger && _passTouchedLogged < 20)
		{
			++_passTouchedLogged;
			SPDLOG_LOGGER_WARN(logger, "Instance verify: the entity walk's rows made a storage or drew a random number");
		}
	}
	MergeRowReads();
	if (noteInputs)
	{
		MergeRowFrameInputs();
	}
	for (uint32_t part = 0; part < parts; ++part)
	{
		MergeRowSink(*_rowSinks[part]);
		for (size_t k = 0; k < _rowTiming.ns.size(); ++k)
		{
			_rowTiming.ns[k] += _partTimings[part][k];
		}
	}
	// the rows' values by instance index, sorted once (the last of a row's kept, as each run's were assigned in turn)
	_renderContext.sortPoints.Seal();
	_renderContext.frozenLooks.Seal();
	_renderContext.forcedAlphaRefs.Seal();
	_renderContext.objectStatuses.Seal();
	// (debug, OPENBLACK_ROW_TIMING=1) every 600 walks, a walk's time by part
	if (RowTimingOn())
	{
		_rowTiming.rows += _renderContext.entityRows.size();
		if (++_rowTiming.walks == 600)
		{
			const double walks = _rowTiming.walks;
			// one row in k_RowTimingEvery was timed: scaled to every row
			const auto ms = [walks](int64_t ns) { return static_cast<double>(ns) * k_RowTimingEvery / 1e6 / walks; };
			SPDLOG_LOGGER_INFO(spdlog::get("game"),
			                   "Rows timing: a walk of {:.0f} rows: classes and ranges {:.3f} ms, rows written {:.3f} ms "
			                   "(their matrices {:.3f}, land light {:.3f}, instance {:.3f}, colours {:.3f}, the rest after "
			                   "the colours {:.3f})",
			                   static_cast<double>(_rowTiming.rows) / walks, ms(_rowTiming.ns[0]), ms(_rowTiming.ns[1]),
			                   ms(_rowTiming.ns[2]), ms(_rowTiming.ns[3]), ms(_rowTiming.ns[5]), ms(_rowTiming.ns[4]),
			                   ms(_rowTiming.ns[6]));
			_rowTiming = {};
		}
	}
	// the entries of the entities this walk did not draw go: each drawn entity wrote its one entry, so the map holds
	// exactly them when its size is theirs (the same entries as a map emptied and filled again)
	if (_renderContext.entityInstances.size() != _renderContext.entityRows.size())
	{
		std::unordered_set<entt::entity> drawn;
		drawn.reserve(_renderContext.entityRows.size());
		for (const auto& row : _renderContext.entityRows)
		{
			drawn.insert(row.entity);
		}
		std::erase_if(_renderContext.entityInstances, [&drawn](const auto& entry) { return !drawn.contains(entry.first); });
		ForgetInstanceEntries();
	}
	if (_shadowReceiversStale)
	{
		MakeShadowReceiverEntries();
	}

	// a walk that went through every row has found every marked entity's classes; the rows past its end are gone (a
	// row kept is always one the last whole walk wrote). One that stopped keeps its marks for the walk after it
	if (fits)
	{
		for (const auto index : marks)
		{
			if (std::ranges::find(_classMarkList, index) == _classMarkList.end())
			{
				_classMarks[index] = entt::null;
			}
		}
		if (_rowClasses.size() > _renderContext.entityRows.size())
		{
			_rowClasses.resize(_renderContext.entityRows.size());
		}
	}
	else
	{
		_classMarkList.insert(_classMarkList.end(), marks.begin(), marks.end());
	}
	// what a later write of the changed rows alone takes from this whole one
	if (RowsIncrementalOn())
	{
		_keptForChangedRows = false;
		if (noteInputs && fits)
		{
			KeepForChangedRows();
		}
		if (changedRows != nullptr)
		{
			CompareChangedRows(*changedRows, registry);
			// (a carried props' frame) every row's list the props' write kept or made, against the whole refill's
			if (std::exchange(_propsPathWritten, false) && fits)
			{
				ComparePropsChain(*changedRowsChain);
			}
			// the next write of the changed rows alone goes on from this one's, not from the whole refill's; unless the
			// whole refill found no room (a re-layout follows, which moves the rows' places): then nothing is kept
			if (noteInputs && fits)
			{
				PutBackChangedRowsChain(*changedRowsChain);
			}
		}
	}
	profiler.EndSummed(Profiler::Stage::DrawRowsTail);
	if (!check)
	{
		return true;
	}
	// every range filled to its count, a prop mesh's to at most its room: the draw lists a rebuild would make now are
	// these ones, but for the props' spare room. (Every range has at least one row, and a row found no range only with
	// fits false, so this is "each mesh written as many times as its range counts, and no other mesh")
	const bool filledAsLaidOut =
	    fits && std::ranges::all_of(_instanceSlots, [this](const InstanceSlots& rows) { return SlotFitsLayout(rows); }) &&
	    _renderContext.cutAtomDrawDescs.empty();
	if (filledAsLaidOut)
	{
		FollowSpareCounts();
	}
	return filledAsLaidOut;
}

void RenderingSystem::FollowSpareCounts()
{
	// a prop mesh's range draws the rows the walk filled it with (its desc a const value: put again, the same offset
	// and morph)
	for (auto& rows : _instanceSlots)
	{
		if (!rows.spare || rows.filled == rows.count)
		{
			continue;
		}
		const auto found = _renderContext.instancedDrawDescs.find(rows.meshId);
		if (found == _renderContext.instancedDrawDescs.end())
		{
			continue;
		}
		const auto offset = found->second.offset;
		const auto morph = found->second.morphWithTerrain;
		_renderContext.instancedDrawDescs.erase(found);
		_renderContext.instancedDrawDescs.emplace(std::piecewise_construct, std::forward_as_tuple(rows.meshId),
		                                          std::forward_as_tuple(offset, rows.filled, morph));
		rows.count = rows.filled;
	}
}

void RenderingSystem::MergeRowReads()
{
	// the edges of the first pass and of every run, by source then row, once each
	_readsBySource.clear();
	const auto add = [this](const ecs::RowReads& reads) {
		for (const auto& [reader, source] : reads.edges)
		{
			_readsBySource.emplace_back(source, reader);
		}
	};
	add(_planReads);
	for (const auto& reads : _partReads)
	{
		add(reads);
	}
	std::ranges::sort(_readsBySource, {}, [](const auto& edge) {
		return std::pair(entt::to_integral(edge.first), entt::to_integral(edge.second));
	});
	const auto [first, last] = std::ranges::unique(_readsBySource);
	_readsBySource.erase(first, last);
	auto& profiler = Locator::profiler::value();
	if (profiler.CountingRows())
	{
		const auto counting = profiler.BeginSummedScoped(Profiler::Stage::DrawRowsCounting);
		size_t sources = 0;
		for (size_t i = 0; i < _readsBySource.size(); ++i)
		{
			sources += i == 0 || _readsBySource[i].first != _readsBySource[i - 1].first ? 1 : 0;
		}
		profiler.CountRowReads(_readsBySource.size(), sources);
	}
	// (debug, OPENBLACK_INSTANCE_VERIFY=1) every 600 writes, the kinds of edge: the reader's components and the
	// source's, so a kind no one expected shows
	if (instance_verify::Enabled() && ++_readsLogWrites >= 600)
	{
		_readsLogWrites = 0;
		const auto& registry = std::as_const(Locator::entitiesRegistry::value());
		std::map<std::string, size_t> kinds;
		for (const auto& [source, reader] : _readsBySource)
		{
			++kinds[registry.DescribeForProfile(reader) + " -> " + registry.DescribeForProfile(source)];
		}
		std::string line = fmt::format("Row reads verify: {} edges, {} kinds:", _readsBySource.size(), kinds.size());
		for (const auto& [kind, count] : kinds)
		{
			line += fmt::format("\n  {} x {}", count, kind);
		}
		if (auto logger = spdlog::get("game"); logger)
		{
			SPDLOG_LOGGER_INFO(logger, "{}", line);
		}
	}
}

void RenderingSystem::NoteFrameInputs()
{
	_frameInputs.BeginWrite();
	// a value's bytes, and a list's or an array's
	const auto one = [](const auto& value) { return std::span<const std::byte>(std::as_bytes(std::span(&value, 1))); };
	const auto all = [](const auto& values) { return std::span<const std::byte>(std::as_bytes(std::span(values))); };
	// the inputs kept in maps by entity: their entries in the entities' order, each the entity then its value's words
	const auto noteByEntity = [this](FrameInput input, const auto& map, const auto& wordsOf) {
		std::vector<entt::entity> entities;
		entities.reserve(map.size());
		for (const auto& entry : map)
		{
			entities.push_back(entry.first);
		}
		std::ranges::sort(entities);
		_inputBytes.clear();
		for (const auto entity : entities)
		{
			_inputBytes.push_back(entt::to_integral(entity));
			wordsOf(map.at(entity));
		}
		_frameInputs.Note(input, {std::as_bytes(std::span(_inputBytes))});
	};
	// the camera's view
	const bool camera = Locator::camera::has_value();
	const glm::mat4 view = camera ? Locator::camera::value().GetViewMatrix(Camera::Interpolation::Current) : glm::mat4(1.0f);
	_frameInputs.NoteValues(FrameInput::CameraView, camera, view);
	// the haze and the land light's table and cells (none without the frame's renderer, as in a test)
	if (Locator::renderFrameSystem::has_value())
	{
		const auto haze = graphics::haze::Frame();
		_frameInputs.NoteValues(FrameInput::HazeFrame, haze.on, haze.nearDistance, haze.farDistance, haze.range, haze.k,
		                        haze.colour, haze.packed);
		const auto& table = land_light::CurrentTable();
		std::array<uint32_t, LandLightTable::k_Size> lights {};
		for (size_t luminosity = 0; luminosity < lights.size(); ++luminosity)
		{
			lights.at(luminosity) = table.GetRaw(luminosity);
		}
		const auto& tableHaze = table.GetHaze();
		_frameInputs.NoteValues(FrameInput::LandLightTable, lights, tableHaze.nearDistance, tableHaze.farDistance, tableHaze.k,
		                        tableHaze.colour, table.GetLandColour(), table.GetWarmColour());
		// the cells: their layout, and the count of the frames whose cells, as every block's copies hold them, moved
		// (the renderer's cell texels, compared as it writes them), in place of their bytes
		const auto& cells = land_light::GetCells();
		const uint64_t cellsChanges = Locator::renderFrameSystem::value().GetLandCellsChanges();
		_frameInputs.NoteValues(FrameInput::LandCells, cells.island, cells.generation, cells.firstCell, cells.size,
		                        cellsChanges);
		// (debug, OPENBLACK_INSTANCE_VERIFY=1) the count checked against every block's copies of the cells
		if (instance_verify::Enabled())
		{
			auto texels = land_light::TexelsOf(cells);
			if (cellsChanges == _landCellsVerifyChanges && !_landCellsVerifyTexels.empty() && texels != _landCellsVerifyTexels)
			{
				SPDLOG_LOGGER_ERROR(spdlog::get("graphics"), "Row inputs verify: the land cells moved with no change counted");
			}
			_landCellsVerifyTexels = std::move(texels);
			_landCellsVerifyChanges = cellsChanges;
		}
	}
	// the land's blocks
	const bool blocks = _landBlocks.has_value();
	_frameInputs.Note(FrameInput::LandBlocks, {one(blocks), blocks ? all(*_landBlocks) : std::span<const std::byte>()});
	// the clocks
	const bool clock = _dayNightClock != nullptr;
	_frameInputs.NoteValues(FrameInput::DayNightClock, clock, clock ? _dayNightClock->GetVisualTime() : 0.0f,
	                        clock ? _dayNightClock->GetVisualTimes() : std::array<float, 4> {});
	if (Locator::time::has_value())
	{
		_frameInputs.NoteValues(FrameInput::GameClock, openblack::game_clock::Turn(), openblack::game_clock::TurnFraction());
	}
	// the leans the trees and the fields sway by
	_frameInputs.NoteValues(FrameInput::TreeLeans, _renderContext.treeLeans);
	const bool vegetation = Locator::vegetation::has_value();
	graphics::tree_sway::Leans leans {};
	for (size_t slot = 0; vegetation && slot < leans.size(); ++slot)
	{
		leans.at(slot) = Locator::vegetation::value().GetLean(static_cast<uint8_t>(slot));
	}
	_frameInputs.NoteValues(FrameInput::VegetationSway, vegetation, leans);
	// the renderer's own state the rows read: the hearts' speculars, the computer players' held things, the scaffolds'
	// sizes and the totems' lights the last frame left
	noteByEntity(FrameInput::HeartSpeculars, _heartSpecularsDrawn,
	             [this](uint32_t specular) { _inputBytes.push_back(specular); });
	_frameInputs.Note(FrameInput::ComputerHeld, {all(_computerHeld)});
	noteByEntity(FrameInput::ScaffoldSizes, _scaffoldSizes,
	             [this](float size) { _inputBytes.push_back(std::bit_cast<uint32_t>(size)); });
	noteByEntity(FrameInput::TotemLights, _totemLights, [this](const graphics::haze::ObjectColours& light) {
		_inputBytes.push_back(light.colour);
		_inputBytes.push_back(light.specular);
	});
	// the missionaries' boat
	if (const auto boat = ecs::missionary_boat::DrawnState(); boat.has_value())
	{
		constexpr bool k_Sails = true;
		_frameInputs.Note(FrameInput::MissionaryBoat,
		                  {one(k_Sails), one(boat->hull), one(boat->mode), one(boat->hullPlace), all(boat->people)});
	}
	else
	{
		_frameInputs.NoteValues(FrameInput::MissionaryBoat, false);
	}
	// the release prediction's object
	const auto predicted =
	    Locator::dynamicsSystem::has_value() ? Locator::dynamicsSystem::value().GetPredictionObject() : std::nullopt;
	_frameInputs.NoteValues(FrameInput::Prediction, predicted.has_value(), predicted.value_or(entt::null));
	// the fires, in their list's order (none without the fires' service)
	_inputBytes.clear();
	if (Locator::fireSystem::has_value())
	{
		for (const auto* fire : ecs::fire::All())
		{
			_inputBytes.insert(_inputBytes.end(),
			                   {fire->id, entt::to_integral(fire->object), std::bit_cast<uint32_t>(fire->temperature),
			                    std::bit_cast<uint32_t>(fire->previous), std::bit_cast<uint32_t>(fire->charring),
			                    uint32_t {fire->flags}});
		}
	}
	_frameInputs.Note(FrameInput::FireStore, {all(_inputBytes)});
	// the ground marks' objects
	// (read without making the marks' state: the notes leave the game as it was)
	const auto marks = ecs::ground_marks::PeekNewestFirst();
	_frameInputs.Note(FrameInput::GroundMarks, {all(marks)});
	// the land's altitudes and the settings the rows read
	const auto* island = Locator::terrainSystem::has_value() ? &Locator::terrainSystem::value() : nullptr;
	// the land: its island, its height map's version, the landscape's generation (moved at a land's load, whose height
	// map version starts again) and its altitudes' edits (the live cells move before the height map's version does)
	_frameInputs.NoteValues(FrameInput::Terrain, island, island != nullptr ? island->HeightMapVersion() : 0u,
	                        Clouds::GetLandscapeGeneration(), island != nullptr ? island->AltitudeEdits() : uint64_t {0});
	const bool solidTotemCopies = !Locator::config::has_value() || Locator::config::value().totemCopyTakesSolidLight;
	_frameInputs.NoteValues(FrameInput::Config, DetailLevelNow(), solidTotemCopies);
	// the mods' buildings' looks, which the layout and the rows' models take (DrawnMeshOf): a count of their remakes
	_frameInputs.NoteValues(FrameInput::ModLooks,
	                        Locator::modScripts::has_value() ? Locator::modScripts::value().LooksChanges() : uint64_t {0});
}

void RenderingSystem::MergeRowFrameInputs()
{
	namespace row_inputs = graphics::row_inputs;
	// each row's inputs by its place in the walk
	_rowFrameInputs.assign(_renderContext.entityRows.size(), 0);
	for (size_t i = 0; i < _plannedRows.size(); ++i)
	{
		if (const auto row = _plannedRows[i].row; row < _rowFrameInputs.size())
		{
			_rowFrameInputs[row] = _plannedInputs[i];
		}
	}
	_rowEntitiesKept.clear();
	_rowEntitiesKept.reserve(_renderContext.entityRows.size());
	for (const auto& row : _renderContext.entityRows)
	{
		_rowEntitiesKept.push_back(row.entity);
	}
	auto& profiler = Locator::profiler::value();
	if (profiler.CountingRows())
	{
		const auto counting = profiler.BeginSummedScoped(Profiler::Stage::DrawRowsCounting);
		std::array<uint64_t, row_inputs::k_Count> readers {};
		for (const auto mask : _rowFrameInputs)
		{
			for (size_t input = 0; input < readers.size(); ++input)
			{
				readers.at(input) += (mask >> input) & 1u;
			}
		}
		profiler.CountRowFrameInputs(readers, _frameInputs.Moved());
	}
}

void RenderingSystem::CountRowEstimate(bool refill)
{
	auto& profiler = Locator::profiler::value();
	const size_t rows = _rowEntitiesKept.size();
	if (!profiler.CountingRows() || rows == 0 || _rowFrameInputs.size() != rows || _verifyWrite)
	{
		return;
	}
	const auto counting = profiler.BeginSummedScoped(Profiler::Stage::DrawRowsCounting);
	Profiler::RowEstimate estimate {.rows = rows};
	// the rows whose entity moved to another draw tile since the last write (graphics::draw_tiles): what an order by
	// tile would move
	{
		const auto& registry = std::as_const(Locator::entitiesRegistry::value());
		for (const auto entity : _rowEntitiesKept)
		{
			const auto index = static_cast<size_t>(entt::to_entity(entity));
			if (index >= _lastTiles.size())
			{
				_lastTiles.resize(index + 1, std::numeric_limits<uint32_t>::max());
			}
			const auto* transform = registry.Valid(entity) ? registry.TryGet<const Transform>(entity) : nullptr;
			if (transform == nullptr)
			{
				continue;
			}
			const auto tile = graphics::draw_tiles::TileOf(transform->position.x, transform->position.z);
			estimate.tileCrossings +=
			    _lastTiles[index] != std::numeric_limits<uint32_t>::max() && _lastTiles[index] != tile ? 1 : 0;
			_lastTiles[index] = tile;
		}
	}
	if (!refill || _renderContext.dirtyAll)
	{
		estimate.whole = true;
		estimate.unnamed = refill;
		estimate.changed = rows;
		profiler.CountRowEstimate(estimate);
		return;
	}
	// the rule a write of the changed rows alone takes (graphics::row_refill)
	const auto toWrite =
	    graphics::row_refill::Of({.entities = _rowEntitiesKept, .inputs = _rowFrameInputs, .readsBySource = _readsBySource},
	                             _renderContext.dirtyEntities, _frameInputs.Moved());
	estimate.own = toWrite.own;
	estimate.read = toWrite.read;
	estimate.inputs = toWrite.inputs;
	for (size_t input = 0; input < toWrite.byInput.size() && input < estimate.byInput.size(); ++input)
	{
		estimate.byInput.at(input) = toWrite.byInput.at(input);
	}
	estimate.changed = estimate.own + estimate.read + estimate.inputs;
	profiler.CountRowEstimate(estimate);
}

void RenderingSystem::ForgetInstanceEntries()
{
	_rowInstances.clear();
	MakeShadowReceiverEntries();
}

void RenderingSystem::MakeShadowReceiverEntries()
{
	auto& entries = _renderContext.shadowReceiverEntries;
	entries.clear();
	for (const auto& [entity, instance] : _renderContext.entityInstances)
	{
		if (instance.receivesDynamicShadow)
		{
			entries.emplace_back(entity, &instance);
		}
	}
	// by entity id: the same receivers in the same order however the map was filled (its order is its hash's and its
	// history's)
	std::ranges::sort(entries, {}, [](const auto& entry) { return entt::to_integral(entry.first); });
	_shadowReceiversStale = false;
}

RowClasses RenderingSystem::ClassesOfRow(const ecs::Registry& registry, uint32_t row, entt::entity entity,
                                         const WalkFacts& walk)
{
	if (row >= _rowClasses.size())
	{
		_rowClasses.resize(row + 1, {entt::null, {}});
	}
	auto& [rowEntity, classes] = _rowClasses[row];
	// (and found again for an entity whose own classes may have changed since)
	if (rowEntity != entity || _rowClassesStale || ClassesMarked(entity))
	{
		rowEntity = entity;
		classes = RowClassesOf(registry, entity, walk.rows);
	}
	return classes;
}

bool RenderingSystem::SlotFitsLayout(const InstanceSlots& rows) const
{
	// (a prop come or gone may turn its mesh's drawing with the environment map, which a layout sets per mesh: then a
	// layout made now differs, and the frame lays out again)
	return prop_rows::Fits(rows.filled, rows.props, rows.count, rows.capacity, rows.spare) &&
	       (!rows.spare ||
	        prop_rows::KeepsEnvironmentMap(rows.unmapped, _renderContext.environmentMappedMeshes.contains(rows.meshId)));
}

void RenderingSystem::LayOutSlots()
{
	_instanceSlots.clear();
	const std::array<const std::map<entt::id_type, const RenderContext::InstancedDrawDesc>*, k_RowRanges> descs {
	    &_renderContext.instancedDrawDescs, &_renderContext.translucentDrawDescs, &_renderContext.sortedOpaqueDrawDescs};
	for (size_t range = 0; range < descs.size(); ++range)
	{
		_rangeBegin[range] = static_cast<uint32_t>(_instanceSlots.size());
		// in the map's order: by mesh id within each range
		for (const auto& [meshId, desc] : *descs[range])
		{
			// a prop mesh's opaque range has its spare room (PrepareDrawDescs), every other its count alone
			const auto capacity = range == 0 ? _slotCapacity.find(meshId) : _slotCapacity.end();
			const bool spare = capacity != _slotCapacity.end();
			_instanceSlots.push_back({.meshId = meshId,
			                          .offset = desc.offset,
			                          .count = desc.count,
			                          .filled = 0,
			                          .props = 0,
			                          .unmapped = 0,
			                          .capacity = spare ? capacity->second : desc.count,
			                          .spare = spare});
		}
	}
	_rangeBegin[k_RowRanges] = static_cast<uint32_t>(_instanceSlots.size());
}

uint32_t RenderingSystem::FindSlot(RowRange range, entt::id_type meshId, uint32_t hint) const
{
	const auto begin = _rangeBegin[static_cast<size_t>(range)];
	const auto end = _rangeBegin[static_cast<size_t>(range) + 1];
	if (hint >= begin && hint < end && _instanceSlots[hint].meshId == meshId)
	{
		return hint;
	}
	const auto first = _instanceSlots.begin() + begin;
	const auto last = _instanceSlots.begin() + end;
	const auto found = std::ranges::lower_bound(first, last, meshId, {}, &InstanceSlots::meshId);
	return found != last && found->meshId == meshId ? static_cast<uint32_t>(found - _instanceSlots.begin()) : k_NoSlot;
}

void RenderingSystem::WriteAtomRows()
{
	// the particle effects' mesh atoms, each in its range of particleAtomDrawDescs (the draw by path; the other ranges
	// below are the old draw's, which the renderer no longer has)
	static_assert(openblack::particles::manager::k_DrawByPath, "the PSys mesh atoms have a range of their own");
	_renderContext.additiveInstances.clear();
	_renderContext.cutAtomInstances.clear();
	std::map<entt::id_type, uint32_t> translucentOffsets;
	std::map<entt::id_type, uint32_t> uniformOffsets;
	std::map<entt::id_type, uint32_t> cutAtomOffsets;
	std::map<entt::id_type, uint32_t> particleAtomOffsets;
	_renderContext.particleAtoms.clear();
	_renderContext.particleAtomIndex.clear();
	constexpr bool byPath = openblack::particles::manager::k_DrawByPath;
	for (const auto& atom : _particleMeshes)
	{
		const bool cut = AtomDrawnCut(atom);
		auto& offsets =
		    byPath ? particleAtomOffsets : (atom.translucent ? translucentOffsets : (cut ? cutAtomOffsets : uniformOffsets));
		const auto& descs =
		    byPath ? _renderContext.particleAtomDrawDescs
		           : (atom.translucent ? _renderContext.translucentDrawDescs
		                               : (cut ? _renderContext.cutAtomDrawDescs : _renderContext.instancedDrawDescs));
		const auto desc = descs.find(atom.meshId);
		if (desc == descs.end())
		{
			continue;
		}
		auto offset = offsets.insert(std::make_pair(atom.meshId, 0));
		const uint32_t idx = desc->second.offset + offset.first->second;
		_renderContext.instanceUniforms[idx] = atom.model;
		// the colour's alpha: with the global alpha table for the translucent ones, else (no SetGlobalAlpha, Mesh.h) it is
		// still the diffuse alpha the blending primitives of the mesh take
		if (const auto fade = openblack::particles::mesh_atoms::Fade(atom); fade.has_value())
		{
			_renderContext.instanceUniforms[idx][0][3] = *fade;
		}
		if (atom.additive)
		{
			_renderContext.additiveInstances.insert(idx);
		}
		if (cut && (atom.translucent || byPath))
		{
			_renderContext.cutAtomInstances.insert(idx);
		}
		if (atom.atom != nullptr)
		{
			_renderContext.particleAtomIndex.insert_or_assign(atom.atom,
			                                                  static_cast<uint32_t>(_renderContext.particleAtoms.size()));
		}
		// the key of a Sorted atom's own Z object: its translation
		_renderContext.particleAtoms.push_back({idx, atom.meshId, atom.path, atom.effect, atom.atom, glm::vec3(atom.model[3]),
		                                        atom.translucent, atom.additive, cut, atom.mode, atom.forcedAlphaRef,
		                                        atom.depthEqual, atom.texture, atom.lightPoint});
		// the atom's draw colour (the creator's colour, x the player's for UsePlayerColor): with DrawWithLandscapeColor
		// a tint by the land light, else a set colour. Its specular, read by both, is
		// particles::mesh_atoms::Instance::specular, packed below
		const uint32_t atomColour = argb_colour::Argb(atom.colour[0], atom.colour[1], atom.colour[2], 0xFF);
		auto& lh3d = _renderContext.instanceColours[idx];
		// (the land's light alone, as an object of the land, keeps the row's colour field at 0: no colour of its own)
		if (atom.landscapeColour && !atom.landLightAlone)
		{
			argb_colour::PackInstanceTint(lh3d, atomColour);
		}
		else if (!atom.landscapeColour)
		{
			argb_colour::PackInstanceColour(lh3d, atomColour);
		}
		// a particle whose creator does not ask for the dynamic lighting: its colour as it is, not shaded by the model
		// light
		if (!atom.lit)
		{
			argb_colour::PackInstanceUnlit(lh3d);
		}
		// with the land's colour, its own light, as its own draw takes it: the bilinear light with the haze (an object's
		// ghost, its object's); off the map or with its first cell in a missing block the full light, as the objects'
		// rows take it (land_light::AtomRowLight)
		const bool fullLight = atom.landscapeColour && _landBlocks.has_value() &&
		                       land_light::FullLightAt(_landBlocksASide, *_landBlocks, {atom.model[3].x, atom.model[3].z});
		if (const auto light = land_light::AtomRowLight(atom.landscapeColour, fullLight, atom.sourceLightCode);
		    light.has_value())
		{
			argb_colour::PackInstanceLandLight(lh3d, land_light::RowLightCode(*light));
		}
		// the atom's specular, into the object's specular field
		if ((atom.specular & 0x00FFFFFFu) != 0)
		{
			argb_colour::PackInstanceSpecular(lh3d, atom.specular);
		}
		if (atom.uv != glm::vec2(0.0f))
		{
			_renderContext.instanceUniforms[idx][1][3] =
			    openblack::graphics::frame_anim::PackUvOffset(atom.uv.x, atom.uv.y - std::floor(atom.uv.y));
		}
		// an animated atom's bones, drawn like a posed entity's
		if (!atom.pose.empty())
		{
			_renderContext.instancePoses.insert_or_assign(idx, atom.pose);
		}
		offset.first->second++;
	}
}
