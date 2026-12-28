/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "MemberLists.h"

#include <cstdlib>
#include <cstring>

#include <spdlog/spdlog.h>

#include "ECS/Components/Abode.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/LivingReaction.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Villager.h"
#include "ECS/Registry.h"

namespace openblack::ecs::member_lists
{
namespace
{

using components::Abode;
using components::Field;
using components::LivingReaction;
using components::Tree;
using components::Villager;

[[nodiscard]] size_t SizeOf(const Registry& registry, List list)
{
	switch (list)
	{
	case List::TownPeople:
		return registry.Size<const Villager>();
	case List::TownAbodes:
		return registry.Size<const Abode>();
	case List::TownFields:
		return registry.Size<const Field>();
	case List::ForestTrees:
		return registry.Size<const Tree>();
	case List::ReactionFollowers:
		return registry.Size<const LivingReaction>();
	case List::Count:
		break;
	}
	return 0;
}

[[nodiscard]] bool VerifyOn()
{
	static const bool k_On = [] {
		const char* value = std::getenv("OPENBLACK_MEMBER_LISTS_VERIFY");
		return value != nullptr && std::strcmp(value, "1") == 0;
	}();
	return k_On;
}

Entry& Current(const Registry& registry, List list)
{
	auto& entry = registry.MemberLists().entries.at(static_cast<size_t>(list));
	const Stamp stamp {.changes = registry.MemberChanges(list), .size = SizeOf(registry, list)};
	if (entry.stamp != stamp)
	{
		entry.byKey = std::move(Walk(registry, list).byKey);
		entry.stamp = stamp;
	}
	else if (VerifyOn() && entry.byKey != Walk(registry, list).byKey)
	{
		SPDLOG_LOGGER_ERROR(spdlog::get("game"),
		                    "Member lists: list {} differs from a fresh walk (a write in place of what it is listed by did "
		                    "not bump its count)",
		                    static_cast<int>(list));
	}
	return entry;
}

} // namespace

Entry Walk(const Registry& registry, List list)
{
	Entry entry;
	const auto add = [&entry](uint64_t key, entt::entity entity) { entry.byKey[key].push_back(entity); };
	switch (list)
	{
	case List::TownPeople:
		registry.Each<const Villager>(
		    [&](entt::entity entity, const Villager& villager) { add(KeyOf(villager.town), entity); });
		break;
	case List::TownAbodes:
		registry.Each<const Abode>([&](entt::entity entity, const Abode& abode) { add(KeyOf(abode.townId), entity); });
		break;
	case List::TownFields:
		registry.Each<const Field>([&](entt::entity entity, const Field& field) { add(KeyOf(field.town), entity); });
		break;
	case List::ForestTrees:
		registry.Each<const Tree>([&](entt::entity entity, const Tree& tree) { add(KeyOf(tree.forestId), entity); });
		break;
	case List::ReactionFollowers:
		registry.Each<const LivingReaction>(
		    [&](entt::entity entity, const LivingReaction& slot) { add(KeyOf(slot.reaction), entity); });
		break;
	case List::Count:
		break;
	}
	return entry;
}

bool MatchesWalk(const Registry& registry, List list)
{
	return registry.MemberLists().entries.at(static_cast<size_t>(list)).byKey == Walk(registry, list).byKey;
}

std::span<const entt::entity> Of(const Registry& registry, List list, uint64_t key)
{
	const auto& byKey = Current(registry, list).byKey;
	const auto found = byKey.find(key);
	return found != byKey.end() ? std::span<const entt::entity>(found->second) : std::span<const entt::entity> {};
}

} // namespace openblack::ecs::member_lists
