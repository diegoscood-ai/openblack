/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <type_traits>

namespace openblack::ecs::components
{
struct Abode;
struct CarriedByTornado;
struct Unavailable;
struct Alpha;
struct AnimatedStatic;
struct BigForest;
struct Creature;
struct DeadTree;
struct DetailMesh;
struct DrawMesh;
struct EnvironmentMapped;
struct Feature;
struct Field;
struct Fixed;
struct Flowers;
struct Hand;
struct Mesh;
struct MobileObject;
struct MobileStatic;
struct MorphWithTerrain;
struct NeedsSorting;
struct NotDrawn;
struct Pot;
struct TempleInteriorPart;
struct Transform;
struct Tree;
struct Unavailable;
struct Unlit;
struct Villager;
// the rows' rarer parts (k_ChangesRowClasses)
struct Animal;
struct Graveyard;
struct MagicShield;
struct OneOffSpellSeed;
struct Scaffold;
struct SpellIcon;
struct SpellSeedGraphic;
struct SuperVillager;
struct Temple;
struct TreeRoots;
struct UvScroll;
} // namespace openblack::ecs::components

namespace openblack::ecs
{

/// The components the draw lists are made from (systems::RenderingSystem): which entities are drawn, in which range,
/// with which mesh, which of them cast a static shadow, and which the model light leaves alone. An entity gaining or
/// losing one of them has the draw lists made again; any other change only has the instances written again into the
/// ranges they already have.
template <typename Component>
constexpr bool k_ChangesDrawLayout = [] {
	using namespace components;
	using C = std::remove_cv_t<Component>;
	// the ranges and the drawn mesh
	return std::is_same_v<C, Mesh> || std::is_same_v<C, Transform> || std::is_same_v<C, DrawMesh> ||
	       std::is_same_v<C, DetailMesh> || std::is_same_v<C, MorphWithTerrain> || std::is_same_v<C, TempleInteriorPart> ||
	       std::is_same_v<C, Alpha> || std::is_same_v<C, NotDrawn> || std::is_same_v<C, NeedsSorting> ||
	       std::is_same_v<C, Unavailable> ||
	       // the static shadow casters
	       std::is_same_v<C, Fixed> || std::is_same_v<C, MobileStatic> || std::is_same_v<C, MobileObject> ||
	       std::is_same_v<C, Tree> || std::is_same_v<C, Abode> || std::is_same_v<C, Feature> || std::is_same_v<C, BigForest> ||
	       std::is_same_v<C, Pot> || std::is_same_v<C, AnimatedStatic> || std::is_same_v<C, DeadTree> ||
	       std::is_same_v<C, Field> || std::is_same_v<C, Villager> || std::is_same_v<C, Creature> || std::is_same_v<C, Hand> ||
	       std::is_same_v<C, Flowers> ||
	       // the rows not shaded by the model light (RowClasses::unlit)
	       std::is_same_v<C, Unlit> ||
	       // the meshes drawn with the environment map (RenderContext::environmentMappedMeshes)
	       std::is_same_v<C, EnvironmentMapped>;
}();

/// Whether any of these components changes the draw layout
template <typename... Components>
constexpr bool k_AnyChangesDrawLayout = (k_ChangesDrawLayout<Components> || ...);

/// The rarer components the instances' write walk asks every row about (systems::RowClasses): whether a row's entity
/// has one is kept with the row's classes, so an entity gaining or losing one has the rows' classes found again (the
/// draw lists stay). They are only ever assigned and removed through Registry's Assign, AssignOrReplace and Remove,
/// never their State forms, which tell no one
template <typename Component>
constexpr bool k_ChangesRowClasses = [] {
	using namespace components;
	using C = std::remove_cv_t<Component>;
	return std::is_same_v<C, Animal> || std::is_same_v<C, OneOffSpellSeed> || std::is_same_v<C, MagicShield> ||
	       std::is_same_v<C, SpellIcon> || std::is_same_v<C, DetailMesh> || std::is_same_v<C, Temple> ||
	       std::is_same_v<C, Scaffold> || std::is_same_v<C, TreeRoots> || std::is_same_v<C, UvScroll> ||
	       std::is_same_v<C, SpellSeedGraphic> || std::is_same_v<C, Graveyard> || std::is_same_v<C, SuperVillager>;
}();

/// Every component a drawn row's classes are made of (systems::RowClasses, RenderingSystem's RowClassesOf): an
/// entity gaining or losing one, through any of Registry's writes, has its own row's classes found again
template <typename Component>
constexpr bool k_InRowClasses = [] {
	using namespace components;
	using C = std::remove_cv_t<Component>;
	return std::is_same_v<C, Alpha> || std::is_same_v<C, Tree> || std::is_same_v<C, Field> || std::is_same_v<C, Abode> ||
	       std::is_same_v<C, Feature> || std::is_same_v<C, Pot> || std::is_same_v<C, Villager> || std::is_same_v<C, Creature> ||
	       std::is_same_v<C, Hand> || std::is_same_v<C, DeadTree> || std::is_same_v<C, BigForest> ||
	       std::is_same_v<C, MorphWithTerrain> || std::is_same_v<C, NeedsSorting> || std::is_same_v<C, DrawMesh> ||
	       std::is_same_v<C, Unlit> || std::is_same_v<C, DetailMesh> || k_ChangesRowClasses<C>;
}();

/// The components the map cells' readers' filter reads (map_cells::IsReadable): gaining or losing one changes whether
/// a thing is read in its cells, and Registry counts it (Registry::ReadabilityChanges)
template <typename Component>
constexpr bool k_ChangesMapReadability = [] {
	using namespace components;
	using C = std::remove_cv_t<Component>;
	return std::is_same_v<C, Unavailable> || std::is_same_v<C, CarriedByTornado>;
}();

} // namespace openblack::ecs
