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

#include <memory>

#include <entt/core/fwd.hpp>
#include <entt/entity/entity.hpp>

namespace openblack::physics::damage
{
class Mesh;
}

namespace openblack::ecs::components
{
/// An abode's destruction mesh: a building a rock knocked pieces out of, drawn from its damage mesh.
struct BuildingDamage
{
	/// never changed once set (openblack, for the draw snapshot): an impact or a merge makes a new damage mesh and puts it
	/// here (BuildingDamageSystem.cpp), so a DamageMeshDraw taken earlier keeps the old one
	std::shared_ptr<const openblack::physics::damage::Mesh> mesh;
	/// the damage mesh's last hitter (the pass-through pair of an abode's physics impact; setting up the physics object
	/// clears it). Kept here so that the damage mesh stays unchanged; it goes with the damage mesh (RemoveDamage)
	entt::entity lastHitter {entt::null};
	entt::id_type intactMesh {0}; ///< the building's own mesh: its Mesh component, which the damage never changes
	/// the damage mesh's model (damage::Mesh::BuildMesh, with the partly built draw over it), drawn as the building's
	/// components::DrawMesh while that DrawMesh holds this id. Kept here as well because the DrawMesh can be taken away
	/// without erasing it (abodes::RedrawConstruction's Remove before its on_destroy sink is connected): physics erases
	/// it again (a no-op once OnDrawMeshDestroyed has done it)
	entt::id_type generatedMesh {0};
	bool morphed {false}; ///< it had MorphWithTerrain (the damage mesh bakes the morph in)
	/// the damage mesh a saved game put back, while it is the building's: a save writes it as its record kept it (its
	/// two words no blow writes, which openblack does not hold); nothing else reads it
	const openblack::physics::damage::Mesh* loaded {nullptr};
};

/// A loaded abode whose record keeps a destruction mesh the load could not put back (its material not found in the
/// abode's model): a save writes its record's mesh as kept, rather than none
struct UnrestoredDestructionMesh
{
};

/// Fragment (a kind of rock): a piece knocked off a building. It only hits the landscape, cannot be picked
/// up, and vanishes after 100 turns per triangle.
struct Fragment
{
	std::shared_ptr<const openblack::physics::damage::Mesh> mesh; ///< set as the fragment is made, freed at its deletion
	entt::entity parent {entt::null};
	entt::id_type generatedMesh {0};
	int turnsLeft {0};
	float area {0.0f};
	/// The index in the game's mesh list of the building's mesh as the piece broke off it, which a save keeps for the
	/// piece's materials
	uint32_t meshIndex {0};
};

/// A game turn off a fragment's time, as the game counts it: one less, wrapping as the game's whole number does, and
/// its time up only when the count comes to exactly 0. A piece starts at 100 a triangle or more; a count of 0 or below
/// (only from a saved game) goes on down and is never up
[[nodiscard]] constexpr bool CountDownFragment(int& turnsLeft)
{
	turnsLeft = static_cast<int>(static_cast<uint32_t>(turnsLeft) - 1u);
	return turnsLeft == 0;
}
} // namespace openblack::ecs::components
