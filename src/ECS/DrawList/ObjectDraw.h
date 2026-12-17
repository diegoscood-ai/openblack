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

#include <entt/entity/fwd.hpp>

#include "3D/AxisAlignedBoundingBox.h"
#include "ECS/DrawList/ObjectOnScreen.h"
#include "ECS/ObjectPlacement.h"

namespace openblack::ecs
{
class Registry;
namespace components
{
struct PuzzleTotem;
}
}

namespace openblack::ecs::systems
{
class FieldSystemInterface;
}

// The Draw the object draw list calls for an object with no Draw of its own: its mesh's on-screen test, the flag the
// list keeps for the still passes. It draws nothing: the renderer draws the meshes.
namespace openblack::ecs::draw_list
{

/// The on-screen inputs of a mesh's bounding box under the object's own placement (object_placement::Of): the box's
/// centre through its cells in the original's order, its translation as the origin, and the mesh's half diagonal
/// (object::HalfDiagonal of the box's half extents) times its one scale, as the field of view's test takes them
[[nodiscard]] OnScreenInputs OnScreenInputsFrom(const object_placement::Placed& placed, const AxisAlignedBoundingBox& box,
                                                bool dontDraw);

/// The object's on-screen inputs from its placement, its Mesh's bounding box in the mesh cache and its DontDraw mark.
/// None when it has no Transform or Mesh, or the cache does not hold the mesh
[[nodiscard]] std::optional<OnScreenInputs> OnScreenInputsOf(const Registry& registry, entt::entity object);

/// OnScreenInputsOf for a pass over many objects: the storages of the components it reads are looked up once, when
/// one exists (a storage made during the pass is found at the next object), and read as the registry reads them
class OnScreenLookups
{
public:
	explicit OnScreenLookups(const Registry& registry)
	    : _registry(registry)
	{
	}
	/// OnScreenInputsOf(registry, object)
	[[nodiscard]] std::optional<OnScreenInputs> Of(entt::entity object) const;

private:
	template <typename Component>
	[[nodiscard]] const Component* Get(entt::entity object, size_t slot) const;
	template <typename Component>
	[[nodiscard]] bool Has(entt::entity object, size_t slot) const;

	const Registry& _registry;
	mutable std::array<const entt::sparse_set*, 8> _storages {};
};

/// The kinds a listed object's Draw is chosen by (a firefly, a town desire flag, a puzzle totem, a creature, a villager
/// or an animal, a fragment), for a pass over many objects: the storages are looked up once, when one exists (a storage
/// made during the pass is found at the next object), and read as the registry reads them
class DrawKindLookups
{
public:
	explicit DrawKindLookups(const Registry& registry)
	    : _registry(registry)
	{
	}
	[[nodiscard]] bool IsFireFly(entt::entity object) const;
	[[nodiscard]] bool IsDesireFlag(entt::entity object) const;
	[[nodiscard]] const components::PuzzleTotem* TotemOf(entt::entity object) const;
	[[nodiscard]] bool IsCreature(entt::entity object) const;
	/// A villager or an animal
	[[nodiscard]] bool IsMobile(entt::entity object) const;
	[[nodiscard]] bool IsFragment(entt::entity object) const;

private:
	template <typename Component>
	[[nodiscard]] const entt::sparse_set* Storage(size_t slot) const;
	template <typename Component>
	[[nodiscard]] bool Has(entt::entity object, size_t slot) const;

	const Registry& _registry;
	mutable std::array<const entt::sparse_set*, 7> _storages {};
};

/// The generic Draw's on-screen flag: the test's result, or true when there is no mesh to test, as a Draw that returns
/// before its test leaves the flag the list set
[[nodiscard]] bool DrawOnScreen(const std::optional<OnScreenInputs>& inputs, const OnScreenView& view);

/// A field's Draw (FieldSystemInterface::Draw), none for any other object: true for a crop that is hidden, which
/// returns before it is drawn and so leaves the on-screen flag the list set; for one that shows, its on-screen test at
/// the matrix it is drawn with, risen by its sink (components::Field::drawnRise)
[[nodiscard]] std::optional<bool> DrawField(const Registry& registry, systems::FieldSystemInterface& fields,
                                            entt::entity object, uint32_t frameGameMs, const OnScreenView& view);

} // namespace openblack::ecs::draw_list
