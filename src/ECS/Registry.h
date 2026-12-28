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
#include <atomic>
#include <memory>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include <entt/core/type_info.hpp>
#include <entt/entity/entity.hpp>
#include <entt/entity/helper.hpp>
#include <entt/entity/registry.hpp>

#include "ECS/DrawLayoutComponents.h"
#include "ECS/MapCellsComponents.h"
#include "ECS/MemberListKind.h"

namespace openblack
{
class Camera;
}

namespace openblack::graphics
{
class DebugLines;
class ShaderManager;
} // namespace openblack::graphics

namespace openblack::ecs::member_lists
{
struct Lists;
} // namespace openblack::ecs::member_lists

namespace openblack::ecs
{
struct RegistryContext;

/// (openblack engine) The other entities a drawn row's write reads, recorded while it runs: an edge from the row's
/// entity (`reader`) to each entity it reads through the registry, so the rows to write again when an entity changes
/// are found by the code that reads, not by a list (Registry::RecordReads)
struct RowReads
{
	entt::entity reader {entt::null};
	std::vector<std::pair<entt::entity, entt::entity>> edges;

	void Note(entt::entity source)
	{
		if (source != reader && source != entt::null)
		{
			edges.emplace_back(reader, source);
		}
	}
};

class Registry
{
public:
	Registry();
	/// The reads on this thread noted in `reads` while the scope lasts (a row's write): every read of an entity's
	/// components or validity through the registry on that thread; the one noted before is noted again after it,
	/// however the scope ends. None is noted by default
	class RecordReadsScope
	{
	public:
		explicit RecordReadsScope(RowReads* reads) noexcept
		    : _previous(t_rowReads)
		{
			s_recordingScopes.fetch_add(1, std::memory_order_relaxed);
			t_rowReads = reads;
		}
		~RecordReadsScope()
		{
			t_rowReads = _previous;
			s_recordingScopes.fetch_sub(1, std::memory_order_relaxed);
		}
		RecordReadsScope(const RecordReadsScope&) = delete;
		RecordReadsScope& operator=(const RecordReadsScope&) = delete;
		RecordReadsScope(RecordReadsScope&&) = delete;
		RecordReadsScope& operator=(RecordReadsScope&&) = delete;

	private:
		RowReads* _previous;
	};
	/// Whether a storage (StorageIfAny's) holds `entity`, the read noted as AllOf's is
	[[nodiscard]] static bool Contains(const entt::sparse_set* storage, entt::entity entity)
	{
		NoteRead(entity);
		return storage != nullptr && storage->contains(entity);
	}
	/// A read of `entity` noted, when a row's write records
	static void NoteRead(entt::entity entity) noexcept
	{
		// no scope open on any thread (all of the game's logic): one plain load, no thread-local lookup
		if (s_recordingScopes.load(std::memory_order_relaxed) == 0) [[likely]]
		{
			return;
		}
		if (t_rowReads != nullptr)
		{
			t_rowReads->Note(entity);
		}
	}
	/// A new entity, never with an id a script variable still names (AddScriptName)
	entt::entity Create();
	template <typename It>
	void Create(It first, It last)
	{
		_registry.create(first, last);
		for (; first != last; ++first)
		{
			if (_scriptNames.contains(*first))
			{
				_registry.storage<entt::entity>().erase(*first);
				--_entitiesMade;
				*first = Create();
			}
		}
	}
	/// A script variable takes the entity's id (a script reference). While any variable names an id, no new entity is
	/// given it, even once its own entity has gone: a script's name for a thing names no other thing while a variable
	/// holds it. An id comes back with a new version when its entity goes, and entt's versions come round again after
	/// 4095 reuses, so without this a gone thing's id could name a later one
	void AddScriptName(entt::entity entity);
	/// A script variable lets go of the id; the count never goes below nothing
	void RemoveScriptName(entt::entity entity);
	/// How many script variables name the id
	[[nodiscard]] uint32_t ScriptNames(entt::entity entity) const;
	/// A count that moves on with every change that may change whether a thing is read in the map cells (its entity
	/// gone, an Unavailable or a CarriedByTornado gained or lost): a reader keeping what the filter let through keeps
	/// it while the count stands (map_cells::ReadableKey)
	[[nodiscard]] uint64_t ReadabilityChanges() const { return _readabilityChanges; }
	/// A list's change count (member_lists): it moves on with every change of the list's members, its component made,
	/// replaced or gone, the registry emptied, and every write in place of the number a member is listed by (which must
	/// tell it, MembersChanged). The list kept is made again when it moves
	[[nodiscard]] uint64_t MemberChanges(member_lists::List list) const { return _memberChanges.at(static_cast<size_t>(list)); }
	/// A member's town, forest or reaction was written in place: the list it is listed in is made again at its next
	/// read
	void MembersChanged(member_lists::List list) { ++_memberChanges.at(static_cast<size_t>(list)); }
	/// The member lists kept, made again from walks when their counts move (member_lists); kept by the registry, not
	/// its context, which a saved game's load makes afresh
	[[nodiscard]] member_lists::Lists& MemberLists() const { return *_memberLists; }
	virtual void Release(entt::entity entity);
	template <typename It>
	void Release(It first, It last)
	{
		++_readabilityChanges;
		for (auto it = first; it != last; ++it)
		{
			MapCellsLinkChanged(*it);
		}
		ENTT_ASSERT(std::all_of(first, last, [](const auto entt) { return orphan(entt); }), "Non-orphan entity");
		_registry.storage<entt::entity>().erase(std::move(first), std::move(last));
	}
	virtual void Destroy(entt::entity entity);
	/// (debug, the profile) the entity's components' names, sorted, Transform left out; "(gone)" for one not valid
	[[nodiscard]] std::string DescribeForProfile(entt::entity entity) const;
	template <typename It>
	void Destroy(It first, It last)
	{
		Dirty("Destroy", {}, 0, true);
		++_readabilityChanges;
		for (auto it = first; it != last; ++it)
		{
			MapCellsLinkChanged(*it);
		}
		_registry.destroy(first, last);
	}
	template <typename Component, typename... Args>
	decltype(auto) Assign(entt::entity entity, [[maybe_unused]] Args&&... args)
	{
		ComponentsChanged<Component>("Assign", true, entt::null, entity);
		CountReadability<Component>();
		NoteRowClasses<Component>(entity, true);
		NoteMapCells<Component>(entity, true);
		return _registry.emplace<Component>(entity, std::forward<Args>(args)...);
	}
	template <typename Component, typename... Args>
	decltype(auto) AssignOrReplace(entt::entity entity, [[maybe_unused]] Args&&... args)
	{
		// a component replaced keeps the entity's place in the draw lists: only one gained changes them
		const bool gained = !_registry.all_of<Component>(entity);
		ComponentsChanged<Component>("AssignOrReplace", gained, entt::null, entity);
		CountReadability<Component>();
		if (gained)
		{
			NoteRowClasses<Component>(entity, true);
			NoteMapCells<Component>(entity, true);
		}
		return _registry.emplace_or_replace<Component>(entity, std::forward<Args>(args)...);
	}
	template <typename Component, typename... Other>
	decltype(auto) Remove(entt::entity entity)
	{
		// only a component the entity has, removed, changes the draw lists
		ComponentsChanged<Component, Other...>("Remove", false, entity);
		CountReadability<Component, Other...>();
		NoteRowClasses<Component, Other...>(entity, false);
		NoteMapCells<Component, Other...>(entity, false);
		return _registry.remove<Component, Other...>(entity);
	}
	/// For simulation-only components the renderer never reads: like Assign / AssignOrReplace / Remove, without
	/// rebuilding the drawn instances
	template <typename Component, typename... Args>
	decltype(auto) AssignState(entt::entity entity, Args&&... args)
	{
		static_assert(!k_ChangesRowClasses<Component>,
		              "a component the rows' classes keep goes through Assign, AssignOrReplace or Remove");
		CountReadability<Component>();
		NoteRowClasses<Component>(entity, true);
		NoteMapCells<Component>(entity, true);
		return _registry.emplace<Component>(entity, std::forward<Args>(args)...);
	}
	template <typename Component, typename... Args>
	decltype(auto) AssignOrReplaceState(entt::entity entity, Args&&... args)
	{
		static_assert(!k_ChangesRowClasses<Component>,
		              "a component the rows' classes keep goes through Assign, AssignOrReplace or Remove");
		CountReadability<Component>();
		if (!_registry.all_of<Component>(entity))
		{
			NoteRowClasses<Component>(entity, true);
			NoteMapCells<Component>(entity, true);
		}
		return _registry.emplace_or_replace<Component>(entity, std::forward<Args>(args)...);
	}
	template <typename Component>
	decltype(auto) RemoveState(entt::entity entity)
	{
		NoteMapCells<Component>(entity, false);
		static_assert(!k_ChangesRowClasses<Component>,
		              "a component the rows' classes keep goes through Assign, AssignOrReplace or Remove");
		CountReadability<Component>();
		NoteRowClasses<Component>(entity, false);
		return _registry.remove<Component>(entity);
	}
	template <typename After, typename Before, typename... Args>
	decltype(auto) SwapComponents(entt::entity entity, [[maybe_unused]] Before previousComponent,
	                              [[maybe_unused]] Args&&... args)
	{
		Remove<Before>(entity);
		return Assign<After>(entity, std::forward<Args>(args)...);
	}
	/// The drawn instances are written again at the next PrepareDraw, into the ranges they have
	/// (RenderingSystemInterface::SetDirty): for a change of what the drawn entities look like or where they are, not of
	/// which entities are drawn. `where`: the caller, counted by the profile (OPENBLACK_PROFILE, Profiler::CountDirty).
	/// (Not virtual: a default argument)
	void SetDirty(std::source_location where = std::source_location::current());
	/// The same for one entity whose look or place changed (its row alone), or for a few
	void SetDirty(entt::entity entity, std::source_location where = std::source_location::current());
	void SetDirty(std::span<const entt::entity> entities, std::source_location where = std::source_location::current());
	/// The placement log (the hand's pick, ECS/Systems/PlacementLogInterface.h) told that a thing's place, turn or scale
	/// is written in place: `value` given back, so the write keeps its one line
	/// (`transform.scale = registry.Placed(entity, glm::vec3(size));`). Nothing logic reads
	template <typename T>
	const T& Placed(entt::entity entity, const T& value) const
	{
		TellPlacement(entity);
		return value;
	}
	/// The same before writes through a thing's Transform, the thing given back
	/// (`auto& transform = registry.Get<Transform>(registry.Moving(entity));`)
	entt::entity Moving(entt::entity entity) const
	{
		TellPlacement(entity);
		return entity;
	}
	/// The same before a thing's place is written by a call that tells the pick but not the draw, the thing given back
	/// (`map_cells::MoveMapObject(registry.Redrawing(entity), point);`)
	entt::entity Redrawing(entt::entity entity, std::source_location where = std::source_location::current())
	{
		SetDirty(entity, where);
		TellPlacement(entity);
		return entity;
	}
	/// The same, and the thing's row written again at the next PrepareDraw (SetDirty): for a place, turn or scale written
	/// in place that the draw reads (`transform.scale = registry.Redrawn(entity, glm::vec3(size));`)
	template <typename T>
	const T& Redrawn(entt::entity entity, const T& value, std::source_location where = std::source_location::current())
	{
		SetDirty(entity, where);
		TellPlacement(entity);
		return value;
	}
	void TellPlacement(entt::entity entity) const;
	/// The draw is prepared again for what it writes whatever the rows (the effects' mesh atoms), no entity's row named
	void SetDrawDirty(std::source_location where = std::source_location::current());
	/// The draw lists are made again at the next PrepareDraw (RenderingSystemInterface::SetLayoutDirty): for an entity
	/// drawn with another mesh than its range's, which a component replaced in place does not say. `where` as SetDirty's
	void SetLayoutDirty(std::source_location where = std::source_location::current());
	virtual RegistryContext& Context();
	[[nodiscard]] virtual const RegistryContext& Context() const;
	virtual void Reset();
	template <typename Component>
	size_t Size()
	{
		return _registry.storage<Component>().size();
	}
	template <typename... Components>
	[[nodiscard]] bool AllOf(entt::entity entity) const
	{
		NoteRead(entity);
		return _registry.all_of<Components...>(entity);
	}
	template <typename... Components>
	[[nodiscard]] bool AnyOf(entt::entity entity) const
	{
		NoteRead(entity);
		return _registry.any_of<Components...>(entity);
	}
	template <typename... Components>
	decltype(auto) Get(entt::entity entity)
	{
		NoteRead(entity);
		return _registry.get<Components...>(entity);
	}
	template <typename... Components>
	[[nodiscard]] decltype(auto) Get(entt::entity entity) const
	{
		NoteRead(entity);
		return _registry.get<Components...>(entity);
	}
	template <typename... Components>
	decltype(auto) TryGet(entt::entity entity)
	{
		NoteRead(entity);
		return _registry.try_get<Components...>(entity);
	}
	template <typename... Components>
	[[nodiscard]] decltype(auto) TryGet(entt::entity entity) const
	{
		NoteRead(entity);
		return _registry.try_get<Components...>(entity);
	}
	template <typename... Components>
	[[nodiscard]] decltype(auto) Front() const
	{
		return _registry.view<Components...>().front();
	}
	template <typename... Components, typename... Exclude, typename Func>
	decltype(auto) Each(Func func, Exclude... exclude)
	{
		return _registry.view<Components...>(exclude...).each(func);
	}
	template <typename... Components, typename... Exclude, typename Func>
	[[nodiscard]] decltype(auto) Each(Func func, Exclude... exclude) const
	{
		return _registry.view<Components...>(exclude...).each(func);
	}
	template <typename Component>
	[[nodiscard]] decltype(auto) ToEntity(const Component& component) const
	{
		const auto* storage = _registry.template storage<Component>();
		return entt::to_entity(*storage, component);
	}
	/// The entity a component the registry holds belongs to; entt::null for one it does not hold (no storage of its
	/// type, or not in it)
	template <typename Component>
	[[nodiscard]] entt::entity EntityOf(const Component& component) const
	{
		const auto* storage = _registry.template storage<Component>();
		return storage != nullptr ? entt::to_entity(*storage, component) : entt::entity {entt::null};
	}
	template <typename Dst, typename Src>
	decltype(auto) As(Src& component)
	{
		return Get<Dst>(ToEntity(component));
	}
	template <typename Dst, typename Src>
	decltype(auto) As(const Src& component) const
	{
		return Get<Dst>(ToEntity(component));
	}
	template <typename... Components>
	[[nodiscard]] decltype(auto) Size() const
	{
		return _registry.view<Components...>().size();
	}
	[[nodiscard]] decltype(auto) Valid(entt::entity entity) const
	{
		NoteRead(entity);
		return _registry.valid(entity);
	}
	/// (openblack) every storage of the registry with its type id: the entities' own first (entt keeps it apart from
	/// the components'), then the components' in the registry's order (Debug/StateHash.h)
	/// A component's storage, null while the registry has none (a const look makes none)
	template <typename Component>
	[[nodiscard]] const entt::sparse_set* StorageIfAny() const
	{
		return _registry.storage(entt::type_hash<Component>::value());
	}
	/// TryGet in a storage StorageIfAny<Component> gave (null: none)
	template <typename Component>
	[[nodiscard]] static const Component* TryGetIn(const entt::sparse_set* storage, entt::entity entity)
	{
		NoteRead(entity);
		return storage != nullptr && storage->contains(entity)
		           ? &static_cast<const entt::storage_for_t<Component>&>(*storage).get(entity)
		           : nullptr;
	}
	template <typename Func>
	void EachStorage(Func func) const
	{
		func(entt::type_hash<entt::entity>::value(), *_registry.storage<entt::entity>());
		for (auto [id, storage] : _registry.storage())
		{
			func(id, storage);
		}
	}
	/// Told whenever an entity gains a component
	template <typename Component>
	[[nodiscard]] decltype(auto) OnConstruct()
	{
		return _registry.on_construct<Component>();
	}
	/// entt's on_destroy sink of a component (Remove, Destroy and Reset publish it)
	template <typename Component>
	[[nodiscard]] decltype(auto) OnDestroy()
	{
		return _registry.on_destroy<Component>();
	}
	/// Every entity made since the registry was last emptied, those destroyed since too: the statistics' count of the
	/// objects made on the land
	[[nodiscard]] uint32_t GetEntitiesMade() const noexcept { return _entitiesMade; }
	/// The count of the entities made is told by the registry it holds, so it is neither copied nor moved
	Registry(const Registry&) = delete;
	Registry& operator=(const Registry&) = delete;
	virtual ~Registry();

protected:
	entt::registry _registry;

private:
	/// the reads being noted on this thread (RecordReads)
	static inline thread_local RowReads* t_rowReads = nullptr;
	/// the recording scopes open on every thread; a thread's own scope is counted before its reads, so a zero
	/// read on a thread means no scope of its own is open
	static inline std::atomic<int> s_recordingScopes {0};
	/// Counts every entity made, and tells the draw of it (RenderingSystemInterface::EntityMade)
	void EntityMade(entt::registry& registry, entt::entity entity);
	/// A change of a component the map cells' readers' filter reads (k_ChangesMapReadability), counted
	template <typename... Components>
	void CountReadability()
	{
		if constexpr ((k_ChangesMapReadability<Components> || ...))
		{
			++_readabilityChanges;
		}
	}
	/// Every change that may change whether a thing is read in the map cells: an entity gone or let go, an Unavailable
	/// or a CarriedByTornado gained or lost (Registry's own writes, which are every write), the registry emptied
	uint64_t _readabilityChanges {0};
	template <member_lists::List k_List>
	void MemberChanged(entt::registry& /*registry*/, entt::entity /*entity*/)
	{
		++_memberChanges.at(static_cast<size_t>(k_List));
	}
	template <typename Component, member_lists::List k_List>
	void ConnectMemberList()
	{
		_registry.on_construct<Component>().template connect<&Registry::MemberChanged<k_List>>(*this);
		_registry.on_update<Component>().template connect<&Registry::MemberChanged<k_List>>(*this);
		_registry.on_destroy<Component>().template connect<&Registry::MemberChanged<k_List>>(*this);
	}
	/// Each member list's change count
	std::array<uint64_t, member_lists::k_ListCount> _memberChanges {};
	std::unique_ptr<member_lists::Lists> _memberLists;

	uint32_t _entitiesMade {0};
	/// The ids the script variables name, with how many name each; kept across lands, as the scripts' variables are
	std::unordered_map<entt::entity, uint32_t> _scriptNames;
	/// Assign / AssignOrReplace / Remove: a component of the draw layout (k_ChangesDrawLayout) gained (`gained`) or,
	/// for a removal from `entity`, one it has, has the draw lists made again; anything else only the instances
	/// written again. `subject`: the entity a gain is made on, only named by the profile (else `entity`)
	template <typename... Components>
	void ComponentsChanged(std::string_view operation, bool gained, entt::entity entity = entt::null,
	                       entt::entity subject = entt::null)
	{
		using First = std::tuple_element_t<0, std::tuple<Components...>>;
		const bool layout =
		    gained ? k_AnyChangesDrawLayout<Components...>
		           : entity != entt::null && ((k_ChangesDrawLayout<Components> && _registry.all_of<Components>(entity)) || ...);
		Dirty(operation, entt::type_name<First>::value(), 0, layout, subject != entt::null ? subject : entity);
		// (a part a row's classes keep, gained or lost: that entity's row's classes are found again, NoteRowClasses)
	}
	/// A component a drawn row's classes are made of (k_InRowClasses) gained (`gained`, never called for one replaced) or,
	/// for a removal, one the entity has lost: that entity's row's classes are found again at the next walk
	/// (RenderingSystemInterface::RowClassesChangedFor)
	template <typename... Components>
	void NoteRowClasses(entt::entity entity, bool gained)
	{
		if constexpr ((k_InRowClasses<Components> || ...))
		{
			if (gained || ((k_InRowClasses<Components> && _registry.all_of<Components>(entity)) || ...))
			{
				RowClassesChangedFor(entity);
			}
		}
	}
	/// A component the map cells' turn sync reads (k_ReadByMapCellsSync) gained (`gained`) or, for a removal, one the
	/// entity has lost: its map link is tested again at the next sync (MapCellsSystemInterface::LinkChanged)
	template <typename... Components>
	void NoteMapCells(entt::entity entity, bool gained)
	{
		if constexpr ((k_ReadByMapCellsSync<Components> || ...))
		{
			if (gained || ((k_ReadByMapCellsSync<Components> && _registry.all_of<Components>(entity)) || ...))
			{
				MapCellsLinkChanged(entity);
			}
		}
	}
	/// The entity's map link, if it has one, is tested again at the next sync; every link for MapCellsAllLinksChanged
	void MapCellsLinkChanged(entt::entity entity);
	void MapCellsAllLinksChanged();
	void RowClassesChangedFor(entt::entity entity);
	/// The rows' classes found again at the next walk (RenderingSystemInterface::SetRowClassesStale)
	void RowClassesChanged();
	/// SetDirty, by `where` / `what` / `line` (Profiler::CountDirty); `layout`: the draw lists are made again
	/// (RenderingSystemInterface::SetLayoutDirty); `subject`: the entity changed, which the profile names when it is the
	/// first layout change since the last rebuild (an entity destroyed at once, one gaining a component at the rebuild)
	void Dirty(std::string_view where, std::string_view what, uint32_t line, bool layout = false,
	           entt::entity subject = entt::null);
};

} // namespace openblack::ecs
