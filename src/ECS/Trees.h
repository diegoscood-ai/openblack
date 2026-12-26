/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <functional>
#include <numbers>
#include <optional>
#include <span>
#include <vector>

#include <entt/fwd.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/MapCoords.h"
#include "Enums.h"

namespace openblack::ecs
{
class Registry;

/// Once per game turn: a tree that belongs to a forest and has not reached its maximum size grows every growTurns
/// turns. Only forests process their trees in the original, so the script's forest-less trees (every tree of Land 1 and
/// Land 2) never grow.
void ProcessTreesTurn(uint32_t turn);

/// How much a tree grows on its grow turn: growthAmount x (1 + 0.01 x rainMultiplier x rain) x (1 + 0.5 x
/// landAlignment), rain (the larger of raining and snowing) and alignment both taken at the tree. Rain is the 0..127
/// byte and the land alignment is -1..1, so the worst land halves the growth and the best adds half.
[[nodiscard]] float TreeGrowthAmount(float growthAmount, float rainMultiplier, float rain, float landAlignment);

/// The wood a big forest holds as it is made: its info's wood value, as it is, at its scale; a row of 0 holds none
[[nodiscard]] constexpr float BigForestStartWood(uint32_t woodValue, float scale)
{
	return static_cast<float>(woodValue) * scale;
}

/// Per frame: the brightness of every tree this frame and the leaf rustle of the tall ones next to the camera. The
/// bends are UpdateTreeBends, later in the frame.
void UpdateTrees(float seconds);

/// Per frame, after the hand's frame update and placement and before the draw is prepared: which trees lean away from
/// the object in the hand, the physics objects in flight and the player's creature, by how much, and the rubbing sound
/// of a bend that starts. Only the drawn matrix reads the bends.
void UpdateTreeBends();

/// A thing that bends the trees this frame: where it is drawn and how far across the ground it reaches
struct TreeBendSource
{
	entt::entity entity;
	glm::vec3 position;
	float radius;
};

/// Which source marks a tree this frame: the last one, other than the tree itself, whose 3 x 3 map cells (10 x 10)
/// round it hold the tree. The frame gives the sources in the order it marks with them: the object in the hand, the
/// physics objects in flight, then the player's creature. Pure
[[nodiscard]] std::optional<size_t> MarkingBendSource(entt::entity tree, glm::vec2 treeXZ,
                                                      std::span<const TreeBendSource> sources);

/// The object in the player's hand bends the trees round it only while the hand is drawn: a hand put away (its
/// invisible state, as while a script's cinema bars make the interface inactive) bends none with what it holds. The
/// held object that bends them this frame, if any.
[[nodiscard]] constexpr std::optional<entt::entity> HeldBendSource(std::optional<entt::entity> held, bool handPutAway)
{
	return handPutAway ? std::nullopt : held;
}

/// Every RGB channel of a tree's colour is multiplied by this / 256: 200 (looking against the light) to 255. Only
/// trees use it.
[[nodiscard]] uint8_t TreeBrightness();

/// Whether a tree is drawn in the map, where its draw sways it in the wind or bends it away from what passes: not while
/// it is drawn out of the map, at the matrix something else gives it, as the hand holds it, the physics flies it or a
/// particle carries it (a vortex or a tornado), whose draw leaves that matrix as it is
[[nodiscard]] bool TreeDrawnInTheMap(const Registry& registry, entt::entity tree);

/// Grows by `amount` up to maxSize (raising maxSize first when `raiseMax`), and re-registers the obstacle circle for
/// the new scale. Returns how much it actually grew.
float GrowTree(entt::entity tree, float amount, bool raiseMax);

/// A forest at `centre` with that id (0 takes the counter's id, a given id raises the counter past it when the counter
/// is below it, so two forests may share an id; CREATE_FOREST and a fallen tree's new forest). Returns its key in the
/// forest list, which the trees name it by.
uint32_t CreateForest(uint32_t id, glm::vec3 centre);
/// The forest's player (components::Forest's), set on its own entity: a forest miracle's caster
void SetForestPlayer(uint32_t forestId, PlayerNames player);

/// Whether the forest of that key still exists.
[[nodiscard]] bool IsInForest(uint32_t forestId);

/// The forest a tree of the script's forest id joins (CREATE_TREE / CREATE_NEW_TREE): the key of the newest forest with
/// that id, as the original walks its forest list from the newest, else 0 (no forest).
[[nodiscard]] uint32_t ResolveForestId(int32_t scriptForestId);

/// Whether a land script's CREATE_NEW_TREE makes a non-scenic tree: only when its non-scenic number is 1; any other
/// number, -1 included, leaves the tree scenic.
[[nodiscard]] constexpr bool ScriptTreeIsNonScenic(int32_t scriptNumber)
{
	return scriptNumber == 1;
}

/// The forest a town's replanted trees join (the original keeps a list of forests per town, and a fallen tree joins
/// the last of them). Creates one at `at` the first time the town needs it.
uint32_t TownForestId(uint32_t townId, glm::vec3 at);

/// A forest tree's turn on its growth counter: it ticks down before it is read, and the turn it reaches 0 the tree is
/// due and it starts again from `growTurns`. A counter drawn 0 as the tree was made first wraps round, so that tree
/// waits 65536 turns. True when the tree is due.
[[nodiscard]] bool TickGrowCounter(uint16_t& counter, uint16_t growTurns);

/// Moves a tree into a forest (out of the old one, into the new one; 0 = none), where it joins the forest's lists
/// (JoinForestList).
void SetTreeForest(entt::entity tree, uint32_t forestId);
/// The tree joins its forest's lists as the game adds a tree to a forest: its growing trees when it was made to grow
/// and is still short of its full size, else its grown ones, met after the trees as near already there. Nothing for a
/// tree in no forest.
void JoinForestList(entt::entity tree);
/// The tree joins the list of its forest asked for, met after the trees as near already there (a load puts each tree
/// back in the list its forest's record has it in, in that order)
void ListInForest(entt::entity tree, bool growing);
/// The forest's growing or grown trees, nearest its centre first and, of those as near, the one listed first
[[nodiscard]] std::vector<entt::entity> ListedTrees(uint32_t forestId, bool growing);

/// The angle from one ring of spots round a parent tree to the next: a sixteenth of a half turn, as a float
constexpr float k_TreeRingStep = std::numbers::pi_v<float> / 16.0f;

/// Whether a forest plants a tree this turn: its attempts, times a twentieth of its grown trees (at most 1), times the
/// turns since any forest last planted one, times a three-hundredth, multiplied in the original's order (the turns by
/// the three-hundredth, by the share, then by the attempts), above `threshold` (2000 + rand(1000)), and it has a grown
/// tree
[[nodiscard]] bool ForestPlantsATree(float attempts, size_t grownTrees, float turnsSinceLastTree, float threshold);
/// How many of the grown trees nearest the forest's centre the new tree's parent is drawn from: rand(n / 2 + 1), so
/// always one of the n
[[nodiscard]] constexpr uint32_t ParentTreeDraws(size_t grownTrees)
{
	return static_cast<uint32_t>(grownTrees / 2 + 1);
}
/// The spot for a sapling next to a tree: 32 rings from `angle`, k_TreeRingStep apart, and at each a whole radius from
/// `ringRadius` (5 - 9 m), then (r + 2) mod 10, five tries; the first spot `isFree` takes, none when nothing fits
[[nodiscard]] std::optional<map_coords::MapCoords>
FindTreeSpot(const map_coords::MapCoords& origin, float angle, const std::function<uint32_t()>& ringRadius,
             const std::function<bool(const map_coords::MapCoords&)>& isFree);

/// Whether a sapling may stand at a spot: no fixed object's collide data touches it (`collideWithFixed`, the map cells'
/// collide bits there), or else its cell is water; `isWater` is asked only in that case. There is no land test
[[nodiscard]] bool TreeSpotIsFree(uint32_t collideWithFixed, const std::function<bool()>& isWater);

/// A ring's first radius round the parent tree, in whole metres, from the game's random whole numbers (`random(n)` in
/// [0, n)): 5 + random(5), so 5 to 9
[[nodiscard]] uint32_t TreeRingRadiusOf(const std::function<uint32_t(uint32_t)>& random);

/// A sapling's look as it is planted: its y angle, the size it grows to and the size it starts at
struct SaplingLook
{
	float yAngle {0.0f};
	float maxSize {0.0f};
	float size {0.0f};
};

/// A sapling's look from the game's random floats (`random(n)` in [0, n)), drawn in the game's order: its y angle
/// random(2 pi), then the size it grows to 0.8 + random(0.4); it starts at 0.1
[[nodiscard]] SaplingLook SaplingLookOf(const std::function<float(float)>& random);

/// Plants a sapling of `parent`'s type next to it, at FindTreeSpot's spot from a random angle (free means no fixed
/// object there, or a water cell: there is no land test); the new tree is size 0.1, grows to 0.8 + rand(0.4), at a
/// random angle, in the forest. Returns the tree or entt::null when nothing fits.
entt::entity PlantTreeNear(uint32_t forestId, entt::entity parent);
/// A tree a forest has grown counts for the winning condition of the player of most influence at it, but the neutral
/// player; none (no tree made) counts nothing
void CountTreeGrown(entt::entity tree);
/// A tree the player's water spell has grown counts for that player's winning condition (only in a network game, for a
/// player given that condition)
void CountTreeGrownBy(PlayerNames player);

/// The tree's side of the water miracle: a growing tree grows by waterMultiplier x growAmount; with `raiseMaximum`
/// (the spell subtype 0x17) a full grown one also grows, by half that times GetDistanceModifier(size, 3), past its
/// maximum. A full grown tree of a forest watered without it, more than 40 turns after the last new tree of the world,
/// plants a sapling next to itself (returned; the caller gives the player the good alignment and the 0xE statistic).
entt::entity ApplyWaterSpell(entt::entity tree, bool raiseMaximum);

/// Every tree of the forest grows by `amount` (GrowTree with no raise of the maximum); returns the sum of what they
/// grew.
float GrowAllTrees(uint32_t forestId, float amount);

/// Every tree of the forest shrinks by `amount` (a tree that would reach 0 is deleted and adds nothing); returns the
/// sum of what they shrank.
float ShrinkAllTrees(uint32_t forestId, float amount);

/// The height (mesh height x scale) of the forest's tallest tree, 0 if it has none.
[[nodiscard]] float TallestTreeHeight(uint32_t forestId);

/// The forests in the order of the original's list: the newest first (the tiger and wolf lair searches walk it)
[[nodiscard]] std::vector<uint32_t> ForestsNewestFirst();

/// Its centre (the position it was created at)
[[nodiscard]] glm::vec3 ForestCentre(uint32_t forestId);

/// How many trees it has, grown and growing
[[nodiscard]] size_t ForestTreeCount(uint32_t forestId);

/// Its grown list: nearest its centre first (the list is kept sorted by distance to the centre; equal distances keep
/// the order they joined in)
[[nodiscard]] std::vector<entt::entity> GrownTreesByDistance(uint32_t forestId);
/// Every tree of it, in the order the forest numbers them: its growing list first, then its grown list, each nearest
/// its centre first (equal distances keep the order they joined in). A growing tree goes to the grown list only as the
/// forests' turn finds its growth over
[[nodiscard]] std::vector<entt::entity> ForestTreesGrowingFirst(uint32_t forestId);

/// How a tree goes: Removed, the entity is destroyed (DeleteTree); BecameDeadTree, the tree is deleted but the entity
/// stays as the dead tree that took over its 3D object, fire included (FellTree, or a tree that falls and lands). The
/// dead tree takes the fire over, so a listener keeps it for BecameDeadTree.
enum class TreeDeletion
{
	Removed,
	BecameDeadTree,
};

/// Called with each tree (or dead tree) just before it goes: fire, reactions, the hand and the like clean up after
/// it.
using TreeDeletedListener = std::function<void(entt::entity, TreeDeletion)>;

/// Tells the listeners (for code that turns a Tree into a DeadTree itself, like the hand's MakeDeadTree)
void NotifyTreeDeleted(entt::entity tree, TreeDeletion how);
void AddTreeDeletedListener(TreeDeletedListener listener);

/// A tree or dead tree: out of its forest, out of the physics, the listeners told, and gone.
/// A tree marked for deletion that waits on the dead list, as the original's Tree::ToBeDeleted: its deletion listeners
/// told, then out of its forest (its two lists) and so out of the game's tree list; its cells, its mark and its
/// destruction are the dead list's
void MarkTreeDeleted(entt::entity tree);
void DeleteTree(entt::entity tree);

/// Every tree of both its lists deleted (ToBeDeleted: each waits on the dead list), then the forest itself leaves the
/// forest list.
void DeleteForest(uint32_t forestId);

/// A tree: life x wood value multiplier (1) x woodValue x scale x the land balance's wood value; a dead tree: life x
/// woodValue x scale^3 (the original cubes the scale there).
[[nodiscard]] float TreeWoodValue(entt::entity tree);

/// The default WOOD resource: a tree, TreeWoodValue truncated (store_rules::TreeWood); a dead tree, woodValue x its wood
/// multiplier (1, copied from the tree) x scale, truncated (store_rules::DeadTreeWood): no life, no land balance. What a
/// store gets for it.
[[nodiscard]] uint32_t TreeWood(entt::entity tree);

/// n wood taken from a dead tree; with no more than n left it is deleted and gives what it had, otherwise it SHRINKS:
/// its scale becomes (wood - n) / (woodValue x multiplier). Returns what was taken.
uint32_t RemoveWood(entt::entity deadTree, uint32_t amount);

/// The log a villager carries it as: a tree, its info's carriedType; a dead tree, 0-3 when its mesh is one of the four
/// carried logs (MeshPack 406 / 347 / 348 / 349), else the tree info's carriedType; a big forest, its info's
/// carriedType.
[[nodiscard]] CarriedTreeType TreeCarriedType(entt::entity tree);

/// Reaction 12 (REACT_TO_WOOD) for a new dead tree made from a standing tree, with the dead tree's player: every such
/// dead tree tells the villagers near it "wood here". Only that path makes it: a dropped log and the scripts' dead trees
/// get none. Called by FellTree (the neutral player) and by the hand's MakeDeadTree for a thrown tree that ends its
/// flight as a dead tree (the player that threw it, else none). Returns the reaction id
uint32_t CreateDeadTreeReaction(entt::entity deadTree, PlayerNames player);
/// A tree that ends its flight as a dead tree (the hand's throw): the dead tree takes over the tree's 3D object, fire
/// and wood value multiplier and is made for `player`, the tree is deleted (its listeners told, out of the map), and the
/// dead tree's creation ends in reaction 12 with `player`. The caller puts the dead tree back in the map
void TreeBecomesDeadTree(entt::entity tree, PlayerNames player);
/// A dead tree that lands: the rock landing, then reaction 12 with the player that threw it (the hand's player, else
/// none): a log that lands tells the villagers again. Not for a felled tree (its landing only fixes it in place).
/// Called by the dead tree's end of physics, after the object's end: with a body (PhysicsGameHooks::EndPhysics,
/// `throwerPlayer` is PhysicsEntry::throwerPlayer, who threw it directly or through what it hit) and with none (a
/// particle system let it go: no player)
uint32_t DeadTreeEndPhysicsReaction(entt::entity deadTree, std::optional<PlayerNames> throwerPlayer);

/// The player a felled tree is made with: the neutral player, whoever the forester works for. Both of its "wood here"
/// reactions carry it
inline constexpr PlayerNames k_FelledTreePlayer = PlayerNames::NEUTRAL;

/// Called only by a forester chopping the tree: the tree becomes a felled
/// DeadTree with its mesh, thrown into the physics by the forester: velocity 0.2 x its height along the direction from
/// the forester to the tree, spin 0.4 rad/s about the tree's own axis (cos a, 0, sin a) (body space: the fall depends on
/// its yaw),
/// adjusted to the ground. Returns the felled tree (the same entity) or entt::null.
entt::entity FellTree(entt::entity tree, entt::entity chopper);

/// The log a loaded villager drops: a dead Pine of no player, life 1.0, tilted pi/2 about x, with `mesh` as its mesh
/// and `woodMultiplier`. Not put into physics here (the caller does). Trees have no owner.
entt::entity CreateDroppedLog(glm::vec3 position, uint32_t mesh, float woodMultiplier);

/// The object's 2D radius (scale x the larger of the mesh's half extents in x and z): ecs::object::Get2DRadius, with
/// the class overrides
[[nodiscard]] float Object2DRadius(entt::entity object);

/// Where `who` stands to work on the tree: the tree's position plus, towards `who`, who's 2D radius + 0.9
[[nodiscard]] glm::vec3 TreeWorkingPos(entt::entity tree, entt::entity who);

/// The tree a villager finds near it: the 9 cells around `who` in spiral order ((0,0) (-1,0) (-1,-1) (0,-1) (1,-1)
/// (1,0) (1,1) (0,1) (-1,1)), in each only the FIRST tree of the cell, and none from a cell whose first tree is marked
/// indestructible (as a script marks one); the nearest by Dist2D(who, its working position), from 99999. No other
/// rule (no distance limit, no scenic bit, no size, no forest). entt::null when none; the caller tells "touching" (10)
/// from "found" (1) with IsTouching.
[[nodiscard]] entt::entity FindTreeNearVillager(entt::entity who);

/// The BigForest it belongs to (entt::null if none) and whether it is its town's scenic forest
[[nodiscard]] entt::entity ForestBigForest(uint32_t forestId);
void SetForestBigForest(uint32_t forestId, entt::entity bigForest);
[[nodiscard]] bool IsScenicForest(uint32_t forestId);

/// The forest's wood: its BigForest's wood value (life x wood) plus every tree's TreeWoodValue
[[nodiscard]] float ForestWood(uint32_t forestId);

/// Of the heads of its two lists (grown and growing, each sorted by distance to the centre) the one nearer the centre;
/// the grown one on a tie. entt::null when it has none.
[[nodiscard]] entt::entity ForestCentreTree(uint32_t forestId);

/// Over the forest list, the forest whose CENTRE is nearest `at` within `max` (max
/// shrinks to the best so far); onlyEmpty: no trees and no BigForest; otherwise at least one tree (BigForest and scenic
/// not looked at)
[[nodiscard]] std::optional<uint32_t> FindForest(glm::vec3 at, float max, bool onlyEmpty);

/// The town's scenic forest (made at `townCentre` if the town has
/// none) takes every tree within 250 + 10 m of the town centre (a spiral over the cells that stops at the first cell
/// farther than that) that has no forest, or whose forest is scenic and whose tree is nearer the town centre than that
/// forest's centre. It does not add the forest to the town list (AssignForestsToTown does).
void MakeScenicForest(uint32_t townId, glm::vec3 townCentre);

/// The town's forest list cleared and filled again with every forest whose nearest point (a BigForest's nearest edge,
/// otherwise its centre) is within the town info's maxDistanceForTownForest (250) of `reference` (the town's storage
/// pit, or its temporary store point) and that has wood (ForestWood > 0). Called when the town features are assigned
/// (after MakeScenicForest, for every town) and when a scaffold founds a new town; not when trees are made or
/// planted.
void AssignForestsToTown(uint32_t townId, glm::vec3 reference);

/// The town's forests (head first: new ones are inserted at the head)
[[nodiscard]] std::vector<uint32_t> TownForests(uint32_t townId);

/// Over the town's list, the forest nearest `at` (a BigForest's nearest edge, 0 when `at` is inside its 2D radius,
/// else its centre) within 250; a non-scenic one wins, the scenic forest only when there is no other. No wood check
/// here.
[[nodiscard]] std::optional<uint32_t> FindNearestForestToPos(uint32_t townId, glm::vec3 at);

/// Its position plus, towards `who`, 0.5 x its 2D radius
[[nodiscard]] glm::vec3 BigForestArrivePos(entt::entity bigForest, entt::entity who);

/// WOOD only: n / life wood taken; when it has no more than that, it gives what it had (its wood value, truncated) and
/// is deleted; otherwise its wood goes down, and once its wood value is more than 250 away from life x scale x
/// woodValue it is rescaled to wood value / (life x woodValue) and a sapling is planted at its edge (up to 10 random
/// angles at its radius, on land with no object nearer than 4; a Pine of its forest, size 0.05, maximum
/// 0.75 + rand(0.5), random angle).
uint32_t BigForestRemoveWood(entt::entity bigForest, uint32_t amount);

/// On map load: the forests go with the map.
void ClearForests();

} // namespace openblack::ecs
