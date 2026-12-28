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
struct AnimatedStatic;
struct Animal;
struct Ball;
struct BigForest;
struct CarriedByTornado;
struct Creature;
struct DeadTree;
struct Feature;
struct Field;
struct FireFlyObject;
struct FishFarm;
struct Flowers;
struct Fragment;
struct GroundPrint;
struct InPhysics;
struct LandscapeVortex;
struct MagicFireBall;
struct MagicShield;
struct MagicTree;
struct Mesh;
struct MobileObject;
struct MobileStatic;
struct OneOffSpellSeed;
struct Pot;
struct RewardOnLand;
struct ScriptHighlight;
struct Shark;
struct SpellIcon;
struct SpellSeed;
struct StreetLantern;
struct TeleportStone;
struct Temple;
struct TownDesireFlag;
struct Transform;
struct Tree;
struct Unavailable;
struct VillageTotem;
struct Villager;
struct WalkPath;
struct WorshipSite;
struct WorshipTotem;
} // namespace openblack::ecs::components

namespace openblack::ecs
{
/// The components whose presence the map cells' turn sync reads of a filed object (map_cells::Sync's first pass:
/// whether it is still available, carried, and of its kind). An entity gaining or losing one has its map link marked
/// changed (MapCellsSystemInterface::LinkChanged), so the next sync tests it again; the others it leaves as they were
template <typename Component>
constexpr bool k_ReadByMapCellsSync = [] {
	using namespace components;
	using C = std::remove_cv_t<Component>;
	return std::is_same_v<C, Transform> || std::is_same_v<C, Unavailable> || std::is_same_v<C, CarriedByTornado> ||
	       std::is_same_v<C, MagicFireBall> || std::is_same_v<C, SpellSeed> || std::is_same_v<C, FishFarm> ||
	       std::is_same_v<C, Abode> || std::is_same_v<C, Field> || std::is_same_v<C, Feature> ||
	       std::is_same_v<C, AnimatedStatic> || std::is_same_v<C, Flowers> || std::is_same_v<C, MobileStatic> ||
	       std::is_same_v<C, DeadTree> || std::is_same_v<C, BigForest> || std::is_same_v<C, VillageTotem> ||
	       std::is_same_v<C, WorshipSite> || std::is_same_v<C, WorshipTotem> || std::is_same_v<C, Temple> ||
	       std::is_same_v<C, SpellIcon> || std::is_same_v<C, TeleportStone> || std::is_same_v<C, Fragment> ||
	       std::is_same_v<C, Tree> || std::is_same_v<C, MagicTree> || std::is_same_v<C, MagicShield> ||
	       std::is_same_v<C, ScriptHighlight> || std::is_same_v<C, Villager> || std::is_same_v<C, Animal> ||
	       std::is_same_v<C, Creature> || std::is_same_v<C, StreetLantern> || std::is_same_v<C, Pot> ||
	       std::is_same_v<C, OneOffSpellSeed> || std::is_same_v<C, MobileObject> || std::is_same_v<C, Ball> ||
	       std::is_same_v<C, Shark> || std::is_same_v<C, WalkPath> || std::is_same_v<C, RewardOnLand> ||
	       std::is_same_v<C, InPhysics> || std::is_same_v<C, LandscapeVortex> || std::is_same_v<C, TownDesireFlag> ||
	       std::is_same_v<C, GroundPrint> || std::is_same_v<C, FireFlyObject> || std::is_same_v<C, Mesh>;
}();
} // namespace openblack::ecs
