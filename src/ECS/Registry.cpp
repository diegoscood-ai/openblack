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

#include "ECS/Components/Abode.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/LivingReaction.h"
#include "ECS/Components/PlacedAt.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/Villager.h"
#include "ECS/MemberLists.h"
#include "ECS/ObjectCreationIndex.h"
#include "ECS/RegistryContext.h"
#include "ECS/Systems/MapCellsSystemInterface.h"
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

Registry::Registry()
    : _memberLists(std::make_unique<member_lists::Lists>())
{
	_registry.ctx().emplace<RegistryContext>();
	// the views' exclude<Unavailable> would create it lazily (the draw's or the logic's first): it exists from the
	// start, so Debug/StateHash's "pools" do not depend on which views ran
	_registry.storage<components::Unavailable>();
	// where each thing was last put, given as its position is (its storage made with the registry's, for the same reason)
	_registry.storage<components::PlacedAt>();
	// Each entity made is counted as it is made, however it is made
	_registry.on_construct<entt::entity>().connect<&Registry::EntityMade>(*this);
	_registry.on_construct<components::Transform>().connect<&PlaceWhereMade>();
	_registry.on_construct<components::ObjectCreationIndex>().connect<&CreationIndexGiven>();
	_registry.on_update<components::ObjectCreationIndex>().connect<&CreationIndexGiven>();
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
	_registry.clear();
	_registry.ctx().erase<RegistryContext>();
	_registry.ctx().emplace<RegistryContext>();
	_registry.storage<components::Unavailable>(); // as in the constructor (clear() keeps it; explicit anyway)
	_registry.storage<components::PlacedAt>();
	_entitiesMade = 0;
};

void Registry::SetDirty(std::source_location where)
{
	Dirty(where.file_name(), {}, where.line());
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
	// (openblack engine) the profile counts them by caller, and names the object of a rebuild's first layout change:
	// one destroyed now, one gaining a component at the rebuild (when it is made)
	if (Locator::profiler::has_value() && Locator::profiler::value().Counting())
	{
		auto& profiler = Locator::profiler::value();
		if (layout && subject != entt::null && profiler.WantsLayoutObject())
		{
			if (where == "Destroy")
			{
				profiler.NameLayoutObject(fmt::format("Destroy {}", DescribeForProfile(subject)));
			}
			else
			{
				profiler.SetLayoutEntity(entt::to_integral(subject));
			}
		}
		profiler.CountDirty(where, what, line, layout);
	}
	if (Locator::rendereringSystem::has_value())
	{
		if (layout)
		{
			Locator::rendereringSystem::value().SetLayoutDirty();
		}
		else
		{
			Locator::rendereringSystem::value().SetDirty();
		}
	}
}
} // namespace openblack::ecs
