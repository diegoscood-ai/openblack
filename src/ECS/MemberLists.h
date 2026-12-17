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
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include <entt/entity/entity.hpp>

#include "ECS/MemberListKind.h"

namespace openblack::ecs
{
class Registry;
}

/// Lists of the things that belong to another (a town's villagers, abodes and fields, a forest's trees, a reaction's
/// villager followers), each in the order a walk over its component meets them. A list is made again from that walk
/// whenever its own change count in the registry has moved: its component made, replaced or gone (the registry's
/// signals), the registry emptied, or a write in place of the number it is listed by, which bumps the count
/// (Registry::MembersChanged). So a read gives exactly what the walk would. A read may make a list again, so they are
/// read on the logic thread only, never from the draw's workers. OPENBLACK_MEMBER_LISTS_VERIFY=1 compares every read
/// list with a fresh walk and logs a difference
namespace openblack::ecs::member_lists
{

/// The count and storage size a list was made at
struct Stamp
{
	uint64_t changes;
	size_t size;
	bool operator==(const Stamp&) const = default;
};

/// A list's members by the number they are listed by (an entity's integral value, a town's or a forest's number, or a
/// field's signed town number widened), each in walk order
struct Entry
{
	std::optional<Stamp> stamp;
	std::unordered_map<uint64_t, std::vector<entt::entity>> byKey;
};

struct Lists
{
	std::array<Entry, k_ListCount> entries;
};

[[nodiscard]] constexpr uint64_t KeyOf(entt::entity entity) noexcept
{
	return static_cast<uint64_t>(entt::to_integral(entity));
}
[[nodiscard]] constexpr uint64_t KeyOf(uint32_t number) noexcept
{
	return number;
}
[[nodiscard]] constexpr uint64_t KeyOf(int number) noexcept
{
	return static_cast<uint64_t>(static_cast<int64_t>(number));
}

/// A list's members of one key, in walk order; valid until the next change
[[nodiscard]] std::span<const entt::entity> Of(const Registry& registry, List list, uint64_t key);
/// The list a fresh walk makes now, whatever the count says
[[nodiscard]] Entry Walk(const Registry& registry, List list);
/// Whether the kept list is the fresh walk's, order included
[[nodiscard]] bool MatchesWalk(const Registry& registry, List list);

} // namespace openblack::ecs::member_lists

namespace openblack::ecs::town_census
{
/// The town's villagers, in the order a walk over the villagers meets them; valid until the next change
[[nodiscard]] inline std::span<const entt::entity> PeopleOf(const Registry& registry, entt::entity town)
{
	return member_lists::Of(registry, member_lists::List::TownPeople, member_lists::KeyOf(town));
}
/// The abodes with this town number, in the order a walk over the abodes meets them; valid until the next change
[[nodiscard]] inline std::span<const entt::entity> AbodesOf(const Registry& registry, uint32_t townId)
{
	return member_lists::Of(registry, member_lists::List::TownAbodes, member_lists::KeyOf(townId));
}
/// The fields with this town number, in the order a walk over the fields meets them; valid until the next change
[[nodiscard]] inline std::span<const entt::entity> FieldsOf(const Registry& registry, int townId)
{
	return member_lists::Of(registry, member_lists::List::TownFields, member_lists::KeyOf(townId));
}
} // namespace openblack::ecs::town_census

namespace openblack::ecs::forest_census
{
/// The forest's trees, in the order a walk over the trees meets them; valid until the next change
[[nodiscard]] inline std::span<const entt::entity> TreesOf(const Registry& registry, uint32_t forestId)
{
	return member_lists::Of(registry, member_lists::List::ForestTrees, member_lists::KeyOf(forestId));
}
} // namespace openblack::ecs::forest_census

namespace openblack::ecs::follower_census
{
/// The reaction's villager followers, in the order a walk over the slots meets them; valid until the next change
[[nodiscard]] inline std::span<const entt::entity> FollowersOf(const Registry& registry, uint32_t reaction)
{
	return member_lists::Of(registry, member_lists::List::ReactionFollowers, member_lists::KeyOf(reaction));
}
} // namespace openblack::ecs::follower_census
