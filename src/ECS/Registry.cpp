/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Registry.h"

#include <algorithm>
#include <string>
#include <vector>

#include <fmt/format.h>

#include "ECS/CarriedProps.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/CarriedByTornado.h"
#include "ECS/Components/ChimneySmoke.h"
#include "ECS/Components/CreatureBodyPlacement.h"
#include "ECS/Components/CreatureFartSmoke.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/HandDrawPose.h"
#include "ECS/Components/LastDrawnMatrix.h"
#include "ECS/Components/LivingReaction.h"
#include "ECS/Components/MagicShield.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/ObjectMatrix.h"
#include "ECS/Components/Physics.h"
#include "ECS/Components/PlacedAt.h"
#include "ECS/Components/SpellIcon.h"
#include "ECS/Components/StreetLantern.h"
#include "ECS/Components/Temple.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/Villager.h"
#include "ECS/MemberLists.h"
#include "ECS/ObjectCreationIndex.h"
#include "ECS/RegistryContext.h"
#include "ECS/Systems/MapCellsSystemInterface.h"
#include "ECS/Systems/PlacementLogInterface.h"
#include "ECS/Systems/PropRows.h"
#include "Locator.h"
#include "Profiler.h"
#include "Systems/RenderingSystemInterface.h"

namespace openblack::ecs
{

namespace
{
/// A thing is put where it is made: given its first position, it is placed there
void PlaceWhereMade(entt::registry& registry, entt::entity entity)
{
	registry.emplace_or_replace<components::PlacedAt>(entity, registry.get<components::Transform>(entity).position);
}

/// A thing's pickable geometry made, replaced or gone (its place, its mesh, its creature body's or its held pose, its
/// drawn matrix gone): the placement log is told (ECS/Systems/PlacementLogInterface.h); nothing logic reads
void PlacementChanged(entt::registry& /*registry*/, entt::entity entity)
{
	if (Locator::placementLog::has_value())
	{
		Locator::placementLog::value().Moved(entity);
	}
}

/// The placement log is told of each component of a thing's pickable geometry made, replaced or gone
template <typename Component>
void ConnectPlacement(entt::registry& registry)
{
	registry.on_construct<Component>().template connect<&PlacementChanged>();
	registry.on_update<Component>().template connect<&PlacementChanged>();
	registry.on_destroy<Component>().template connect<&PlacementChanged>();
}

/// A thing given its creation index (made, or a saved game's load giving back the saved one after the thing was made and
/// filed): its map link keeps it, which the turn sync's removals are ordered by, even once the thing is gone
void CreationIndexGiven(entt::registry& registry, entt::entity entity)
{
	if (!Locator::mapCellsSystem::has_value())
	{
		return;
	}
	if (auto* link = Locator::mapCellsSystem::value().LinkOf(entity); link != nullptr)
	{
		link->created = static_cast<int64_t>(registry.get<components::ObjectCreationIndex>(entity).value);
	}
}
} // namespace

namespace
{
/// The storages of what the draw itself writes, made with the registry's so the draw makes none: the smoke's draw moves
/// its puffs on (the original's smoke draw) through a writable view over the smokes, and a temple's lamps, each with its
/// lantern light, are made on its first frame drawn lit (worship::citadel_lanterns); the street lanterns' too, whose
/// destroy the village lights listen to from a lamp's light added (VillageLightSystem::AddLight)
void MakeDrawWrittenStorages(entt::registry& registry)
{
	registry.storage<components::ChimneySmoke>();
	registry.storage<components::CreatureFartSmoke>();
	registry.storage<components::CitadelLamp>();
	registry.storage<components::LanternLight>();
	registry.storage<components::StreetLantern>();
}
} // namespace

Registry::Registry()
    : _memberLists(std::make_unique<member_lists::Lists>())
{
	_registry.ctx().emplace<RegistryContext>();
	// the views' exclude<Unavailable> would create it lazily (the draw's or the logic's first): it exists from the
	// start, so Debug/StateHash's "pools" do not depend on which views ran
	_registry.storage<components::Unavailable>();
	// where each thing was last put, given as its position is (its storage made with the registry's, for the same reason)
	_registry.storage<components::PlacedAt>();
	MakeDrawWrittenStorages(_registry);
	// Each entity made is counted as it is made, however it is made
	_registry.on_construct<entt::entity>().connect<&Registry::EntityMade>(*this);
	_registry.on_construct<components::Transform>().connect<&PlaceWhereMade>();
	_registry.on_construct<components::ObjectCreationIndex>().connect<&CreationIndexGiven>();
	_registry.on_update<components::ObjectCreationIndex>().connect<&CreationIndexGiven>();
	// the placement log (the hand's pick): a thing's place, mesh, creature body and held pose made, replaced or gone, and
	// its drawn matrix gone (the matrix kept each frame tells it itself, only when it moved: object_placement)
	ConnectPlacement<components::Transform>(_registry);
	ConnectPlacement<components::Mesh>(_registry);
	ConnectPlacement<components::CreatureBodyPlacement>(_registry);
	ConnectPlacement<components::HandDrawPose>(_registry);
	// a thing placed again (object_placement::PlaceAgain, after a turn or a size written in place)
	ConnectPlacement<components::ObjectMatrix>(_registry);
	// the kinds the pick keeps apart, tested where they are at each pick, as they move every turn or frame: a thing
	// becoming or ceasing to be one is told, so it changes sides at the pick's next take (taken up or let go by a
	// creature, in the physics, carried by a tornado or by a villager, a spell seed's graphic or band, a shield)
	ConnectPlacement<components::HeldByCreature>(_registry);
	ConnectPlacement<components::InPhysics>(_registry);
	ConnectPlacement<components::CarriedByTornado>(_registry);
	ConnectPlacement<components::CarriedProp>(_registry);
	ConnectPlacement<components::SpellSeedGraphic>(_registry);
	ConnectPlacement<components::SpellSeedBand>(_registry);
	ConnectPlacement<components::MagicShield>(_registry);
	_registry.on_destroy<components::LastDrawnMatrix>().connect<&PlacementChanged>();
	// the member lists: each list's component made, replaced or gone moves that list's count only
	ConnectMemberList<components::Villager, member_lists::List::TownPeople>();
	ConnectMemberList<components::Abode, member_lists::List::TownAbodes>();
	ConnectMemberList<components::Field, member_lists::List::TownFields>();
	ConnectMemberList<components::Tree, member_lists::List::ForestTrees>();
	ConnectMemberList<components::LivingReaction, member_lists::List::ReactionFollowers>();
}

Registry::~Registry() = default;

entt::entity Registry::Create()
{
	auto entity = _registry.create();
	// an id a script variable still names is let go at once, uncounted: the same id comes back with the next version
	while (!_scriptNames.empty() && _scriptNames.contains(entity))
	{
		_registry.storage<entt::entity>().erase(entity);
		--_entitiesMade;
		entity = _registry.create();
	}
	return entity;
}

void Registry::EntityMade(entt::registry& /*registry*/, entt::entity entity)
{
	++_entitiesMade;
	if (Locator::rendereringSystem::has_value())
	{
		Locator::rendereringSystem::value().EntityMade(entity);
	}
}

void Registry::AddScriptName(entt::entity entity)
{
	++_scriptNames[entity];
}

void Registry::RemoveScriptName(entt::entity entity)
{
	if (const auto it = _scriptNames.find(entity); it != _scriptNames.end() && --it->second == 0)
	{
		_scriptNames.erase(it);
	}
}

uint32_t Registry::ScriptNames(entt::entity entity) const
{
	const auto it = _scriptNames.find(entity);
	return it != _scriptNames.end() ? it->second : 0;
}

void Registry::Release(entt::entity entity)
{
	MapCellsLinkChanged(entity);
	ENTT_ASSERT(_registry.orphan(entity), "Non-orphan entity");
	++_readabilityChanges;
	_registry.storage<entt::entity>().erase(entity);
}

void Registry::Destroy(entt::entity entity)
{
	// an entity gone changes the order of the components' storages: the draw lists are made again
	Dirty("Destroy", {}, 0, true, entity);
	MapCellsLinkChanged(entity);
	++_readabilityChanges;
	_registry.destroy(entity);
}

std::string Registry::DescribeForProfile(entt::entity entity) const
{
	if (!_registry.valid(entity))
	{
		return "(gone)";
	}
	std::vector<std::string_view> names;
	for (auto [id, storage] : _registry.storage())
	{
		if (!storage.contains(entity))
		{
			continue;
		}
		auto name = storage.type().name();
		if (const auto colons = name.rfind("::"); colons != std::string_view::npos)
		{
			name.remove_prefix(colons + 2);
		}
		if (name != "Transform")
		{
			names.push_back(name);
		}
	}
	std::ranges::sort(names);
	std::string text;
	for (const auto name : names)
	{
		text += text.empty() ? "" : "+";
		text += name;
	}
	return text.empty() ? "(no components)" : text;
}

RegistryContext& Registry::Context()
{
	return _registry.ctx().get<RegistryContext>();
}

const RegistryContext& Registry::Context() const
{
	return _registry.ctx().get<const RegistryContext>();
}

void Registry::Reset()
{
	Dirty("Reset", {}, 0, true);
	++_readabilityChanges;
	for (auto& changes : _memberChanges)
	{
		++changes;
	}
	// the entities made from now on may have the ids and versions of those gone: every row's classes are found again,
	// and every object in the map cells is tested again at their next sync
	RowClassesChanged();
	MapCellsAllLinksChanged();
	// every thing goes: the pick files everything again (told first, so the things' going is not listed one by one)
	if (Locator::placementLog::has_value())
	{
		Locator::placementLog::value().Everything();
	}
	_registry.clear();
	_registry.ctx().erase<RegistryContext>();
	_registry.ctx().emplace<RegistryContext>();
	_registry.storage<components::Unavailable>(); // as in the constructor (clear() keeps it; explicit anyway)
	_registry.storage<components::PlacedAt>();
	MakeDrawWrittenStorages(_registry);
	_entitiesMade = 0;
};

void Registry::SetDirty(std::source_location where)
{
	Dirty(where.file_name(), {}, where.line());
}

void Registry::SetDirty(entt::entity entity, std::source_location where)
{
	Dirty(where.file_name(), {}, where.line(), false, entity);
}

void Registry::TellPlacement(entt::entity entity) const
{
	if (Locator::placementLog::has_value())
	{
		Locator::placementLog::value().Moved(entity);
	}
}

void Registry::SetDirty(std::span<const entt::entity> entities, std::source_location where)
{
	if (entities.empty())
	{
		return;
	}
	// counted by the profile once, as one mark of the list
	Dirty(where.file_name(), {}, where.line(), false, entities.front());
	if (Locator::rendereringSystem::has_value())
	{
		for (const auto entity : entities.subspan(1))
		{
			Locator::rendereringSystem::value().SetDirty(entity);
		}
	}
}

void Registry::SetDrawDirty(std::source_location where)
{
	if (Locator::profiler::has_value() && Locator::profiler::value().Counting())
	{
		Locator::profiler::value().CountDirty(where.file_name(), {}, where.line(), false);
	}
	if (Locator::rendereringSystem::has_value())
	{
		Locator::rendereringSystem::value().SetDrawDirty();
	}
}

void Registry::SetLayoutDirty(std::source_location where)
{
	Dirty(where.file_name(), {}, where.line(), true);
}

void Registry::MapCellsLinkChanged(entt::entity entity)
{
	if (Locator::mapCellsSystem::has_value())
	{
		Locator::mapCellsSystem::value().LinkChanged(entity);
	}
}

void Registry::MapCellsAllLinksChanged()
{
	if (Locator::mapCellsSystem::has_value())
	{
		Locator::mapCellsSystem::value().AllLinksChanged();
	}
}

void Registry::RowClassesChangedFor(entt::entity entity)
{
	if (Locator::rendereringSystem::has_value())
	{
		Locator::rendereringSystem::value().RowClassesChangedFor(entity);
	}
}

void Registry::RowClassesChanged()
{
	if (Locator::rendereringSystem::has_value())
	{
		Locator::rendereringSystem::value().SetRowClassesStale();
	}
}

void Registry::Dirty(std::string_view where, std::string_view what, uint32_t line, bool layout, entt::entity subject)
{
	// a villager's carried prop made, changed or gone is not a change of the draw layout: its rows are walked after every
	// other thing's and its mesh's range keeps room for it, so the draw is told the props changed (CarriedProps.cpp
	// tells it too, where props are made and gone) and the rows are written again into the ranges they have
	// (a removal from a live prop is not: a component of the draw layout taken from it, its CarriedProp included, takes
	// it out of the props' walk or moves another thing's place in a storage, which the props' rows walked again alone do
	// not follow, so the draw lists are made again, as for any other thing; nothing removes one today)
	const bool prop = layout && where != "Remove" && subject != entt::null && _registry.valid(subject) &&
	                  _registry.all_of<components::CarriedProp>(subject);
	const bool layoutMark = layout && !prop;
	// a prop destroyed: its storages fill its place with their last entries, so the walk of the other things (by their
	// meshes and transforms) moves when such a last entry is not a prop; their rows are then all walked again
	if (prop && where == "Destroy" && Locator::rendereringSystem::has_value())
	{
		const auto keepsPlaces = [this, subject](entt::id_type type) {
			const auto* storage = _registry.storage(type);
			if (storage == nullptr || !storage->contains(subject) || storage->empty())
			{
				return true;
			}
			const auto last = storage->data()[storage->size() - 1];
			return systems::prop_rows::DestroyKeepsOtherPlaces(storage->index(subject), storage->size(),
			                                                   _registry.all_of<components::CarriedProp>(last));
		};
		if (!keepsPlaces(entt::type_hash<components::Mesh>::value()) ||
		    !keepsPlaces(entt::type_hash<components::Transform>::value()))
		{
			Locator::rendereringSystem::value().PropGoneMovedOthers();
		}
	}
	// (openblack engine) the profile counts them by caller, and names the object of a rebuild's first layout change:
	// one destroyed now, one gaining a component at the rebuild (when it is made)
	if (Locator::profiler::has_value() && Locator::profiler::value().Counting())
	{
		auto& profiler = Locator::profiler::value();
		if (layoutMark && subject != entt::null && profiler.WantsLayoutObject())
		{
			if (where == "Destroy")
			{
				profiler.NameLayoutObject(fmt::format("Destroy {}", DescribeForProfile(subject)));
			}
			else
			{
				profiler.SetLayoutEntity(entt::to_integral(subject), fmt::format("{} {}:{}", where, what, line));
			}
		}
		// the first layout change's object destroyed before the rebuild could name it: named now, as it goes, with the
		// change that first marked it
		else if (layoutMark && where == "Destroy" && subject != entt::null &&
		         profiler.LayoutEntityToName() == std::optional(entt::to_integral(subject)))
		{
			profiler.NameLayoutObject(fmt::format("(made, then destroyed before the rebuild: {}; first change {})",
			                                      DescribeForProfile(subject), profiler.LayoutChangeToName()));
		}
		profiler.CountDirty(where, what, line, layoutMark, !layoutMark && subject == entt::null);
	}
	if (Locator::rendereringSystem::has_value())
	{
		if (prop)
		{
			Locator::rendereringSystem::value().PropsChanged();
		}
		else if (layoutMark)
		{
			if (subject != entt::null)
			{
				Locator::rendereringSystem::value().SetLayoutDirtyFor(subject);
			}
			else
			{
				Locator::rendereringSystem::value().SetLayoutDirty();
			}
		}
		else if (subject != entt::null)
		{
			// its row alone changed
			Locator::rendereringSystem::value().SetDirty(subject);
		}
		else
		{
			Locator::rendereringSystem::value().SetDirty();
		}
	}
}
} // namespace openblack::ecs
