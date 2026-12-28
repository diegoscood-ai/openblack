/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The lightning bolt's rules (the bolt and its two power-ups, the weather's strike, the storm): the lightning rule
// picks the objects inside a cone in front of the hand and each step grows a tree of forks (chains of joints,
// Creators/Chain.cpp) to the ones it strikes: a trunk that splits in two until every branch holds one target (Fork).
// It drops a light map and sends the spell a "landed" event at each struck tip, which is what burns and kills; with no
// spell behind it the tip applies the weather lightning effect itself (Lightning.h). Two
// bolts cast from the hand that meet are linked (FindClash): both trunks end at the clash point, where a glow sits, and
// the older one goes on from there, three times as thick, to its target. The strike rule turns the storms' queued
// fork strikes into strike atoms (LightningStrike.h). An object struck for the first time since the targets were
// searched is queued for its electric arcs (ParticleArcRules.h). See docs/wiki/magic/fireball-and-lightning.md#lightning.

#include "Lightning.h"

#include <cmath>
#include <cstdlib>

#include <algorithm>
#include <bit>
#include <chrono>
#include <memory>
#include <numbers>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/vec3.hpp>
#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "Audio/Services/SpellSounds.h"
#include "Camera/Camera.h"
#include "Debug/DebugEnv.h"
#include "Debug/TraceLog.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/SpellSeed.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Villager.h"
#include "ECS/Map.h"
#include "ECS/MapCells.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/Registry.h"
#include "ECS/Systems/CreatureFizzSystemInterface.h"
#include "ECS/Systems/ParticleSystemInterface.h"
#include "ECS/ToBeDeleted.h"
#include "ECS/Villager/VillagerScript.h"
#include "GameClock.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Particles/LightningMaths.h"
#include "Particles/ParticleArcRules.h"
#include "Particles/ParticleEffect.h"
#include "Particles/ParticleManager.h"
#include "Particles/ParticleManagerState.h"
#include "Particles/ParticleRegistry.h"
#include "Particles/ParticleSpellFile.h"
#include "Particles/Rules/LightningStrike.h"
#include "Particles/Rules/Shield.h"
#include "Particles/SoundAction.h"
#include "Particles/SpellLink.h"

using namespace openblack;
using namespace openblack::particles;

namespace
{
/// The margin of the fork's shield test and of FindIntersect
constexpr float k_ShieldMargin = 2.5f;

float LandAt(float x, float z)
{
	return Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetHeightAt(glm::vec2(x, z)) : 0.0f;
}

/// The objects of one 10 m map cell in the original's order (the fixed list, then the mobile one, each from its head;
/// ecs::map_cells); nothing outside the map
void CellObjects(const map_coords::MapCoords& coords, std::vector<entt::entity>& out)
{
	out.clear();
	if (!map_coords::InBounds(coords, ecs::map_cells::MapSide()))
	{
		return;
	}
	out = ecs::map_cells::ObjectsInCell(map_coords::Cell(coords));
}

/// The effect's random stream (game or local): 0 for n == 0 without a draw, else a draw modulo n as an UNSIGNED
/// number: a negative n draws from 0 .. 2^32 - |n| - 1, kept in a signed int (INT_MIN, the truncation of an infinite
/// step count, gives 0 .. 2^31 - 1)
int32_t RandomBelow(Effect& effect, int32_t n)
{
	return effect.Rand(n);
}

/// Not being deleted (ecs::IsAvailable), and for a villager its final state is not DYING
/// (ecs::villager::IsAvailable)
bool IsAvailable(entt::entity object)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!ecs::IsAvailable(object))
	{
		return false;
	}
	return !registry.AllOf<ecs::components::Villager>(object) || ecs::villager::IsAvailable(object);
}

/// A spell seed is never struck (the bolt must not shoot at the miracle icons lying about)
bool CanBeStruck(entt::entity object)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!ecs::IsAvailable(object) || !registry.AllOf<ecs::components::Transform>(object))
	{
		return false;
	}
	return !registry.AllOf<ecs::components::SpellSeed>(object);
}

/// How far a creature has fizzed out of sight (0 in full sight; 0 without the fizz service, as in the tests)
float FizzOf(entt::entity creature)
{
	return Locator::creatureFizzSystem::has_value() ? Locator::creatureFizzSystem::value().FizzOf(creature) : 0.0f;
}

/// The bits of the particle allocator's fill, which the original's data holds where nothing has set it
constexpr uint32_t k_AllocatorFill = 0xCDCDCDCDu;

/// One thing the bolt may strike this cast
struct Target
{
	entt::entity object {entt::null}; ///< null: a ground point
	glm::vec3 ground {0.0f};
	bool isObject {false};
	bool active {false};       ///< it may be struck
	bool lightMapDone {false}; ///< its arcs are asked for
	/// Written when the targets are found and at each strike, ticked down every step but never read to skip a
	/// target: kept as data only
	int cooldown {0};
	/// The game turn an object target was found (its pointer's turn, which a save writes); 0 for a ground point
	uint32_t turn {0};

	/// An object's tip is its MapCoords as a point (the land's height plus its altitude) raised by GetHeight; a ground
	/// point is itself
	[[nodiscard]] glm::vec3 Tip() const
	{
		if (!isObject)
		{
			return ground;
		}
		auto& registry = Locator::entitiesRegistry::value();
		if (!ecs::IsAvailable(object) || !registry.AllOf<ecs::components::Transform>(object))
		{
			return ground;
		}
		auto tip = map_coords::ToWorld(ecs::object::MapCoordsOf(object));
		tip.y = ecs::object::GetHeight(object) + tip.y;
		return tip;
	}
};

/// What Link does to the bolt's fork 0, done by that bolt's own next step
enum class GlowChange
{
	None,
	Add,    ///< A CommonGlowGroup sub-collection on its last joint when it has none
	Remove, ///< Every sub-collection of its last joint goes
};

/// What the rule keeps for one collection between steps
struct Data
{
	uint32_t key {0};              ///< the port's name of it (DataFor)
	uint32_t link {0};             ///< the bolt this one is linked to (it aims at that one's clash), 0 none
	uint32_t linkedBy {0};         ///< the bolt linked to this one, 0 none
	glm::vec3 origin {0.0f};       ///< where the forks start (the gesture position, or the parent atom)
	glm::vec3 searchOrigin {0.0f}; ///< the origin of the last target search
	glm::vec3 centroid {0.0f};     ///< the targets' tips summed over their number (FindTargets)
	float heading {0.0f};          ///< atan2(cameraForward.z, cameraForward.x)
	/// The most objects a search takes: MaxLightningObjects for the first search, then the count of targets the first
	/// search left, which every later search keeps to (0 before the first search)
	int searchLimit {0};
	bool first {true};             ///< the fork structure is not built yet
	bool fromHand {false};         ///< the rule's CastingFromHand when the data was made
	float life {0.0f};             ///< the age since the last target search (reset by FindTargets)
	/// |centroid - origin| (FindTargets), 1.0 until the first search
	float centroidDistance {1.0f};
	std::vector<Target> targets;
	std::vector<int> striking; ///< the targets picked this step
	/// The most targets picked a step: the search's count, at most MaxLightningObjectsAtOnce (set by each search)
	int atOnce {0};
	/// The lists of targets the forks of a step take, each search making 2 x atOnce + 2 empty ones: the first holds the
	/// step's picks, and each split or clash takes the next free ones; emptied at each step that lays forks
	std::vector<std::vector<int>> lists;
	/// The next free list and the next free fork, both 1 as a step lays its forks; until one does, the fill of the
	/// particle allocator the original's data is made in
	int nextList {static_cast<int>(k_AllocatorFill)};
	int nextFork {static_cast<int>(k_AllocatorFill)};
	/// The fork the step picks at random among twice their number, which nothing reads (-1: none, or no step yet)
	int pickedFork {-1};
	/// The collection the rule steps, which a save names
	const Collection* collection {nullptr};
	float forkScale {1.0f};    ///< ForkScale x FP_ForkScale
	uint32_t createdTurn {0};  ///< the game turn the data was made
	/// the clash point, when another bolt is linked to this one (FindClash); until then the allocator's fill
	glm::vec3 clash {std::bit_cast<float>(k_AllocatorFill)};
	Atom* root {nullptr};      ///< the single atom of the collection; its sub-collections are the forks
	// port bookkeeping: the effect that steps it (to send the linked bolt's events), the turn of its last step and the
	// glow Link asked for
	Effect* effect {nullptr};
	uint32_t effectId {0};
	uint32_t steppedTurn {0};
	GlowChange glow {GlowChange::None};
	int glowGroup {-1};
	// (no wall clock is kept: the data leaves with its collection, by its DataLife)
};

/// What this module keeps between calls (Locator::particleSystem)
struct LightningState
{
	/// The data of a live collection, keyed as the fireball's balls are: a float in the slot names it, so nothing
	/// dangles when the collection goes. The original keeps them in a global list, newest first, and a
	/// collection's data leaves it when the data is destroyed with its collection. Here an entry leaves with its
	/// collection too, by the DataLife kept on the collection: never by age, so a bolt that waits turns between its
	/// steps (a storm's cloud gather's) keeps its targets and its links, and a save always finds it
	uint32_t nextKey {1};
	std::unordered_map<uint32_t, Data> data {};
	std::vector<uint32_t> order {}; ///< the keys, newest first
	/// For a load: each restored bolt's key by its data's number in the saved game, and the links it waits for
	std::unordered_map<uint32_t, uint32_t> loadedKeys {};
	std::vector<std::pair<uint32_t, lightning::LoadedBoltNumbers>> loadedLinks {};
};

LightningState& LightningData()
{
	return openblack::Locator::particleSystem::value().Module<LightningState>();
}

Data* Find(uint32_t key)
{
	auto& state = LightningData();
	if (key == 0)
	{
		return nullptr;
	}
	const auto it = state.data.find(key);
	return it != state.data.end() ? &it->second : nullptr;
}

Effect* EffectOf(const Data& data);

/// The bolt's root atom is still its collection's (a remove rule may have taken it)
[[nodiscard]] bool RootValid(const Data& data)
{
	return data.collection != nullptr && data.root != nullptr && !data.collection->atoms.empty() &&
	       data.collection->atoms.front().get() == data.root;
}

/// The collection is in the effect's tree
[[nodiscard]] bool Holds(const Effect& effect, const Collection& collection)
{
	const auto within = [&collection](const auto& self, const std::vector<std::unique_ptr<Collection>>& list) -> bool {
		for (const auto& candidate : list)
		{
			if (candidate.get() == &collection)
			{
				return true;
			}
			for (const auto& atom : candidate->atoms)
			{
				if (self(self, atom->subCollections))
				{
					return true;
				}
			}
		}
		return false;
	};
	return within(within, effect.GetRoots());
}

/// What Link asked for the bolt's fork 0, on the last joint of the first fork: a CommonGlowGroup sub-collection drawn
/// without interpolation on a joint with none (a group of -1 is skipped), or every sub-collection of that joint goes
void ChangeGlow(Effect& effect, Data& data)
{
	const auto change = data.glow;
	data.glow = GlowChange::None;
	if (change == GlowChange::None || !RootValid(data) || data.root->subCollections.empty() ||
	    data.root->subCollections.front()->atoms.empty())
	{
		return;
	}
	auto& joint = *data.root->subCollections.front()->atoms.back();
	if (change == GlowChange::Remove)
	{
		for (const auto& sub : joint.subCollections)
		{
			for (const auto& atom : sub->atoms)
			{
				effect.NotifyAtomRemoved(*atom);
			}
		}
		joint.subCollections.clear();
		return;
	}
	if (joint.subCollections.empty() && data.glowGroup != -1)
	{
		effect.AddSubCollections(joint, {data.glowGroup});
		if (!joint.subCollections.empty())
		{
			joint.subCollections.back()->flags &= static_cast<uint8_t>(~2u);
		}
	}
}

/// The glow change on the bolt's atoms at once, when its effect is running and still holds its collection
void ChangeGlowNow(Data& bolt)
{
	if (bolt.glow == GlowChange::None || bolt.collection == nullptr)
	{
		return;
	}
	if (auto* effect = EffectOf(bolt); effect != nullptr && Holds(*effect, *bolt.collection))
	{
		ChangeGlow(*effect, bolt);
	}
}

/// `bolt` is linked to `other`, or unlinked with 0. The old partner forgets it (linkedBy = 0); a new link gives the
/// other linkedBy = bolt. Linking from none puts a CommonGlowGroup collection on the last joint of the bolt's fork 0,
/// unlinking takes that joint's sub-collections off, both at once on the bolt's atoms, as the original, from whichever
/// bolt's step links them. (openblack) a bolt whose effect is not known to be running keeps the change for its own
/// next step
void Link(Data& bolt, uint32_t other, int group)
{
	if (bolt.link == other)
	{
		return;
	}
	if (auto* old = Find(bolt.link); old != nullptr)
	{
		old->linkedBy = 0;
	}
	if (other == 0)
	{
		if (bolt.link != 0)
		{
			bolt.glow = GlowChange::Remove;
		}
		bolt.link = 0;
		ChangeGlowNow(bolt);
		return;
	}
	if (auto* target = Find(other); target != nullptr)
	{
		target->linkedBy = bolt.key;
	}
	if (bolt.link == 0)
	{
		bolt.glow = GlowChange::Add;
		bolt.glowGroup = group;
	}
	bolt.link = other;
	ChangeGlowNow(bolt);
}

/// The data goes: a bolt linked to this one is unlinked and the one this is linked to forgets it; then it leaves the
/// list
void Destroy(Data& data)
{
	if (auto* by = Find(data.linkedBy); by != nullptr)
	{
		Link(*by, 0, -1);
	}
	if (auto* to = Find(data.link); to != nullptr)
	{
		to->linkedBy = 0;
	}
	std::erase(LightningData().order, data.key);
}

Data& DataFor(Effect& effect, Collection& collection, Collection::Slot& slot, bool fromHand)
{
	auto& state = LightningData();
	const auto turn = game_clock::Turn();
	// The data is the collection's for its whole life: made at the rule's first call on it, it leaves only with the
	// collection (DataLife, kept on it), as the original's lightning collection data is destroyed with its
	// collection. A slot whose key the collection's life does not hold (a copied collection's) makes its own,
	// with a life of its own
	auto key = static_cast<uint32_t>(slot.extra.x);
	const auto life = collection.modifierData.find(slot.modifier);
	const bool held = life != collection.modifierData.end() && life->second != nullptr &&
	                  std::static_pointer_cast<const lightning::DataLife>(life->second)->key == key;
	if (key == 0 || !state.data.contains(key) || !held)
	{
		key = state.nextKey++ & 0xFFFFFF;
		slot.extra.x = static_cast<float>(key);
		auto& created = state.data[key];
		created = Data {};
		created.key = key;
		created.fromHand = fromHand;
		created.createdTurn = turn;
		state.order.insert(state.order.begin(), key);
		collection.modifierData.insert_or_assign(slot.modifier, std::make_shared<lightning::DataLife>(key));
	}
	// Before, an entry also left once its collection had not been stepped this turn nor the last, or for ten seconds
	// of the wall clock: a storm's lightning waiting between its cloud's strikes lost its targets and links and was
	// made afresh at its next step, and a save made meanwhile found its collection naming data that was gone and
	// was refused. Keeping it for the collection's life is the original's; the turn of its last step is still kept
	// for the linked bolt's events (EffectOf), and nothing here reads the wall clock, so a slow frame or a pause
	// changes nothing
	auto& data = state.data[key];
	data.collection = &collection;
	data.steppedTurn = turn;
	data.effect = &effect;
	data.effectId = manager::IdOf(&effect);
	return data;
}

/// The effect of a linked bolt, for its events (the collection's manager). A running
/// effect is checked against the manager; one the manager does not run (the tests) only by its step this turn
Effect* EffectOf(const Data& data)
{
	if (data.effect == nullptr)
	{
		return nullptr;
	}
	if (data.effectId != 0)
	{
		return manager::Find(data.effectId) == data.effect ? data.effect : nullptr;
	}
	return data.steppedTurn == game_clock::Turn() ? data.effect : nullptr;
}

/// The lightning rule
class Lightning final: public Modifier
{
public:
	explicit Lightning(const Object& object)
	    : creator(object.String("PCreator"))
	    , lightMapCreator(object.String("PCreatorLightMapAtom"))
	    , forkGroup(object.Int("ForkGroup", -1))
	    , commonGlowGroup(object.Int("CommonGlowGroup", -1))
	    , lightMapGroup(object.Int("LightMapGroup", -1))
	    , maxObjects(std::max(1, object.Int("MaxLightningObjects", 50)))
	    , minObjects(std::max(1, object.Int("MinLightningObjects", 3)))
	    , atOnce(std::max(1, object.Int("MaxLightningObjectsAtOnce", 10)))
	    , maxJoints(std::max(2, object.Int("MaxJointsPerFork", 10)))
	    , splitAngle(object.Float("SplitAngle", std::numbers::pi_v<float> / 2.0f))
	    , randomFrac(object.Float("RandomFrac", 0.1f))
	    , forkScale(object.Float("ForkScale", 1.0f))
	    , forkScaleProvider(object.String("FP_ForkScale"))
	    , averageLightmapLife(object.Float("AverageLightmapLife", 0.5f))
	    , searchRadius(object.String("SearchRadius"))
	    , defaultSearchRadius(object.Float("DefaultSearchRadius", 20.0f))
	    , castingFromHand(object.Bool("CastingFromHand", true))
	    , takeTargetsFromManager(object.Bool("TakeTargetsFromManager", false))
	    , renewTargetsOnMove(object.Bool("RenewTargetsOnMove", false))
	    , renewTargetsOnMoveFrac(object.Float("RenewTargetsOnMoveFrac", 0.5f))
	    , renewSearchEvery(object.Float("RenewSearchEvery", 1.0f))
	    , numTexturesToTile(object.Int("NumTexturesToTile", -1))
	    , sound(ReadSoundAction(object, "SoundLightning"))
	{
	}

	[[nodiscard]] bool Creates() const override { return true; }
	[[nodiscard]] RuleData SavedData() const override { return RuleData::Lightning; }

	bool ModifyCollection(Effect& effect, Collection& collection, Collection::Slot& slot) const override
	{
		// its data, made on the rule's first call
		collection.NoteDataMade(this);
		auto& data = DataFor(effect, collection, slot, castingFromHand);
		data.collection = &collection;
		data.life += effect.GetDt();
		// ForkScale x FP_ForkScale
		data.forkScale = forkScale * (forkScaleProvider.empty() ? 1.0f : effect.FloatProvider(forkScaleProvider, 1.0f));
		if (effect.Closing())
		{
			// closing down: the forks go
			for (const auto& atom : collection.atoms)
			{
				effect.NotifyAtomRemoved(*atom);
			}
			collection.atoms.clear();
			data.root = nullptr;
			data.first = true;
			return true;
		}
		// the origin is the gesture position when cast from the hand, else the parent atom; a bolt closing down keeps
		// the last ones
		data.origin = castingFromHand                ? effect.GetProcessInfo().handPos
		              : collection.parent != nullptr ? effect.GlobalPosition(*collection.parent)
		                                             : effect.GetOrigin();
		// from the hand the cone points along the camera's forward, not the hand's velocity, every step; a bolt not
		// cast from the hand points along the x axis
		data.heading = particles::maths::BoltHeading(castingFromHand, effect.GetProcessInfo().cameraForward);
		if (data.first)
		{
			// the first search takes at most MaxLightningObjects; the later ones keep to the count it left
			const bool firstSearch = data.searchLimit == 0;
			if (firstSearch)
			{
				data.searchLimit = maxObjects;
			}
			FindTargets(effect, data);
			if (firstSearch)
			{
				data.searchLimit = static_cast<int>(data.targets.size());
			}
			CreateForkStructure(effect, collection, data);
			data.first = false;
		}
		ApplyGlow(effect, collection, data);
		// the clash with another bolt
		FindClash(effect, data);
		// the targets are searched again but the fork structure built on the first step stays; when there are more
		// targets than forks the recursion simply stops
		if (Renew(effect, data))
		{
			FindTargets(effect, data);
		}
		// with SoundLightning not NO_SOUND, every step the root atom's sound of that action is started when it has none
		// while the effect is enabled, and stopped when it has one otherwise
		if (sound.action != -1 && Valid(collection, data))
		{
			auto* playing = audio::spell_sounds::GetSoundOfAction(*data.root, sound.action);
			if (effect.GetProcessInfo().enabled)
			{
				if (playing == nullptr)
				{
					audio::spell_sounds::StartSound(effect, *data.root, sound);
				}
			}
			else if (playing != nullptr)
			{
				audio::spell_sounds::StopSound(*data.root, *playing);
			}
		}
		// every fork is detached from the root at every step, whatever the state: the port hides their joints. The
		// recursion attaches the ones it uses again
		if (Valid(collection, data))
		{
			for (auto& fork : data.root->subCollections)
			{
				for (auto& atom : fork->atoms)
				{
					atom->visible = false;
				}
			}
		}
		// UpdateForkStructure only while the effect is enabled
		if (effect.GetProcessInfo().enabled)
		{
			UpdateForkStructure(effect, collection, data);
		}
		return true;
	}

private:
	/// The root atom is still the collection's (a remove rule may have taken it)
	[[nodiscard]] static bool Valid(const Collection& collection, const Data& data)
	{
		return data.root != nullptr && !collection.atoms.empty() && collection.atoms.front().get() == data.root;
	}

	/// A glow change Link kept for this bolt's own step (its effect was not known to be running then)
	static void ApplyGlow(Effect& effect, const Collection& collection, Data& data)
	{
		if (Valid(collection, data))
		{
			ChangeGlow(effect, data);
		}
		else
		{
			data.glow = GlowChange::None;
		}
	}

	/// A bolt cast from the hand that is not linked yet looks for an older one (smaller createdTurn) in the list, also
	/// cast from the hand and with targets, not linked or linked to it. With d1 = that one's centroid - its origin and
	/// d2 = its centroid - this origin, the clash point is T = its centroid - 0.7 x 0.5 x (normalize(d1) + (cos h, 0,
	/// sin h)) x min(|d1|, |d2|), h this heading. They are linked (Link(older, this, CommonGlowGroup), this clash = T)
	/// when their headings agree (cos h' cos h + sin h' sin h > 0), T is closer than SearchRadius and
	/// normalize(T - this origin) lies within 1.0367 rad of h. An older bolt that fails the test is unlinked if it was
	/// linked. The first link ends the search
	void FindClash(Effect& effect, Data& data) const
	{
		if (!data.fromHand || data.link != 0)
		{
			return;
		}
		data.clash = glm::vec3(0.0f);
		const auto order = LightningData().order; // Link does not change the list, but a copy keeps the walk simple
		for (const auto key : order)
		{
			auto* other = Find(key);
			// cast from the hand, with targets, not linked to a third one
			if (other == nullptr || !other->fromHand || other->targets.empty() || (other->link != data.key && other->link != 0))
			{
				continue;
			}
			if (other->createdTurn < data.createdTurn) // the same turn does not clash
			{
				const auto clash = particles::maths::ClashPoint(
				    {.origin = data.origin, .centroid = data.centroid, .heading = data.heading},
				    {.origin = other->origin, .centroid = other->centroid, .heading = other->heading}, SearchRadius(effect));
				if (clash.has_value())
				{
					data.clash = *clash;
					Link(*other, data.key, commonGlowGroup);
					return;
				}
			}
			if (other->link != 0)
			{
				Link(*other, 0, -1);
			}
		}
	}

	/// The turns of AverageLightmapLife seconds, truncated, passed to RandomBelow as it is (a 0 ms turn gives +inf, which
	/// truncates to INT_MIN)
	[[nodiscard]] int LightmapSteps() const
	{
		return map_coords::FtoL(averageLightmapLife /
		                        (static_cast<float>(game_clock::MsPerTurn()) * game_clock::k_SecondsPerMs));
	}

	[[nodiscard]] float SearchRadius(const Effect& effect) const
	{
		return searchRadius.empty() ? defaultSearchRadius : effect.FloatProvider(searchRadius, defaultSearchRadius);
	}

	/// The targets are searched again when RenewSearchEvery > 0 and the age since the last search is past it, or with
	/// RenewTargetsOnMove when the origin moved more than RenewTargetsOnMoveFrac x SearchRadius from where it was
	/// searched
	[[nodiscard]] bool Renew(const Effect& effect, const Data& data) const
	{
		if (renewSearchEvery > 0.0f && data.life > renewSearchEvery)
		{
			return true;
		}
		if (!renewTargetsOnMove)
		{
			return false;
		}
		// d = searchOrigin - origin squared as (dz dz + dy dy) + dx dx, against (R x frac)^2: no root
		const auto d = data.searchOrigin - data.origin;
		const float distanceSq = (d.z * d.z + d.y * d.y) + d.x * d.x;
		const float limit = SearchRadius(effect) * renewTargetsOnMoveFrac;
		return limit * limit < distanceSq;
	}

	/// The three target modes, tested in this order (CastingFromHand, then TakeTargetsFromManager): from the hand (the
	/// cone), from the manager's spell targets and around the parent atom (the storm: no cone, a circle of the radius)
	void FindTargets(Effect& effect, Data& data) const
	{
		data.targets.clear();
		data.life = 0.0f;
		data.searchOrigin = data.origin;
		if (castingFromHand)
		{
			SearchAround(effect, data, true);
		}
		else if (takeTargetsFromManager)
		{
			TakeManagerTargets(effect, data);
		}
		else
		{
			SearchAround(effect, data, false);
		}
		// the ground points fill every mode; only from the hand are they aimed along the heading
		AddGroundPoints(effect, data, castingFromHand);
		if (castingFromHand)
		{
			StrikeOnlyCreatures(data);
		}
		// every target starts with cooldown = RandomBelow(LightmapSteps())
		// with it, centroid = the tips of every target summed, x 1 / their number, and
		// centroidDistance = sqrt((dz dz + dy dy) + dx dx) from the origin to it
		const auto steps = LightmapSteps();
		glm::vec3 sum(0.0f);
		for (auto& target : data.targets)
		{
			target.cooldown = RandomBelow(effect, steps);
			sum += target.Tip();
		}
		const float inverse = 1.0f / static_cast<float>(data.targets.size());
		data.centroid = glm::vec3(inverse * sum.x, sum.y * inverse, sum.z * inverse);
		const auto d = data.centroid - data.origin;
		data.centroidDistance = std::sqrt((d.z * d.z + d.y * d.y) + d.x * d.x);
		// the most targets a step picks, and the lists its forks take
		data.atOnce = std::min(static_cast<int>(data.targets.size()), atOnce);
		data.lists.assign(static_cast<size_t>(2 * data.atOnce + 2), {});
	}

	/// The spiral of 4 ceil(R/10)^2 cells around the origin; an object counts when it is available, not a spell seed,
	/// and its horizontal direction is inside the cone of half-angle SplitAngle about the heading. Without `cone`:
	/// ceil(R/10)^2 cells only (no x4), and an object counts when dx^2 + dz^2 < R^2. dx, dz are the object's MapCoords
	/// in metres minus the origin
	void SearchAround(Effect& effect, Data& data, bool cone) const
	{
		const float radius = SearchRadius(effect);
		const size_t cells = cone ? particles::maths::StrikeSearchCells(radius) : particles::maths::CloudSearchCells(radius);
		const float limit = std::cos(splitAngle);
		const glm::vec2 heading(std::cos(data.heading), std::sin(data.heading));
		// the origin's MapCoords (ToFixed of x and z), walked by a Spiral from dir = count = 1, one cell at a time
		auto cell = map_coords::FromMetres(glm::vec2(data.origin.x, data.origin.z));
		map_coords::Spiral spiral;
		std::vector<entt::entity> objects;
		for (size_t i = 0; i < cells && static_cast<int>(data.targets.size()) < data.searchLimit; ++i)
		{
			CellObjects(cell, objects);
			for (const auto object : objects)
			{
				if (static_cast<int>(data.targets.size()) >= data.searchLimit)
				{
					break;
				}
				// available, then the own cell and not a spell seed
				if (!IsAvailable(object) || !CanBeStruck(object))
				{
					continue;
				}
				const auto& transform = Locator::entitiesRegistry::value().Get<const ecs::components::Transform>(object);
				// only in the cell its own MapCoords is in, so an object listed in several cells is found once
				const auto own = ecs::object::MapCoordsOf(object);
				if (!ecs::map_cells::IsOwnCell(own, map_coords::Cell(cell)))
				{
					continue;
				}
				float dx = map_coords::ToMetres(own.x) - data.origin.x;
				float dz = map_coords::ToMetres(own.z) - data.origin.z;
				bool outside = false;
				if (cone)
				{
					// (dx, 0, dz) normalised unless it is zero, then counted when
					// dx cos(heading) + sin(heading) dz > cos(SplitAngle)
					if (dx != 0.0f || dz != 0.0f)
					{
						const float inverse = 1.0f / std::sqrt(dx * dx + dz * dz);
						dx = dx * inverse;
						dz = dz * inverse;
					}
					outside = !(dx * heading.x + heading.y * dz > limit);
				}
				else
				{
					// dz dz + dx dx < R R
					outside = !(dz * dz + dx * dx < radius * radius);
				}
				if (outside)
				{
					continue;
				}
				data.targets.push_back(
				    {object, transform.position, true, true, false, 0, static_cast<uint32_t>(game_clock::Turn())});
			}
			map_coords::AddCells(cell, spiral.Next());
		}
	}

	/// The manager's spell targets, every one taken out, kept as ground places (a point, no object) when within the
	/// search radius across the land: no cap and no other filter
	void TakeManagerTargets(Effect& effect, Data& data) const
	{
		const auto places = lightning::TakeTargetPlaces(effect);
		for (const auto& place : lightning::PlacesInReach(places, data.origin, SearchRadius(effect)))
		{
			data.targets.push_back({entt::null, place, false, true, false, 0});
		}
	}

	/// From the hand, once the ground points are added: when any target is a creature less than half fizzed out of
	/// sight, every target, ground points included, becomes one of those creatures in turn
	/// (particles::maths::CreatureRetargets). Only the object changes: each target keeps its ground point and flags
	static void StrikeOnlyCreatures(Data& data)
	{
		auto& registry = Locator::entitiesRegistry::value();
		std::vector<bool> inSight;
		inSight.reserve(data.targets.size());
		for (const auto& target : data.targets)
		{
			inSight.push_back(target.isObject && target.object != entt::null && registry.Valid(target.object) &&
			                  registry.AllOf<ecs::components::Creature>(target.object) && FizzOf(target.object) < 0.5f);
		}
		const auto retargets = particles::maths::CreatureRetargets(inSight);
		if (retargets.empty())
		{
			return;
		}
		std::vector<entt::entity> objects;
		objects.reserve(data.targets.size());
		for (const auto& target : data.targets)
		{
			objects.push_back(target.object);
		}
		for (size_t i = 0; i < data.targets.size(); ++i)
		{
			data.targets[i].object = objects[retargets[i]];
			data.targets[i].isObject = true;
			data.targets[i].turn = static_cast<uint32_t>(game_clock::Turn());
		}
	}

	/// When fewer than MinLightningObjects were found, the rest are ground points at heading + rand(pi/4) and
	/// rand(0.6 R) away, two metres above the land. Not `aimed` (the storm): at rand(2 pi) instead
	void AddGroundPoints(Effect& effect, Data& data, bool aimed) const
	{
		const float radius = SearchRadius(effect);
		while (static_cast<int>(data.targets.size()) < minObjects)
		{
			const float angle = aimed ? data.heading + effect.Random(std::numbers::pi_v<float> / 4.0f)
			                          : effect.Random(2.0f * std::numbers::pi_v<float>);
			const float distance = effect.Random(0.6f * radius);
			const glm::vec3 point(data.origin.x + distance * std::cos(angle), 0.0f, data.origin.z + distance * std::sin(angle));
			// the land's height at the point's MapCoords (ToFixed), + 2; x and z stay the float point
			const float ground = map_coords::ToWorld(map_coords::FromMetres(glm::vec2(point.x, point.z))).y;
			data.targets.push_back({entt::null, glm::vec3(point.x, ground + 2.0f, point.z), false, true, false, 0});
		}
	}

	/// One atom in the collection, with two fork sub-collections per target (the ForkGroup list of 2N), each holding
	/// MaxJointsPerFork chain joints
	void CreateForkStructure(Effect& effect, Collection& collection, Data& data) const
	{
		for (const auto& atom : collection.atoms)
		{
			effect.NotifyAtomRemoved(*atom);
		}
		collection.atoms.clear();
		const std::vector<int> groups(particles::maths::ForkCount(atOnce, data.targets.size()), forkGroup);
		auto& root = effect.NewAtom(collection, effect.FindCreator(creator), {});
		root.visible = false; // (inferred) the root itself is not drawn: it only carries the forks
		effect.AddSubCollections(root, groups);
		const auto* joints = effect.FindCreator(creator);
		// cast from the player's own hand (HandOffset), every joint of every fork gets a draw offset, so the bolt's
		// start follows the hand between the steps
		const bool offset = HandOffset(effect);
		for (auto& fork : root.subCollections)
		{
			// the forks are drawn as the last step left them, not interpolated, so each step the bolt jumps to its new
			// shape
			fork->flags &= static_cast<uint8_t>(~2u);
			for (int i = 0; i < maxJoints; ++i)
			{
				auto& joint = effect.NewAtom(*fork, joints, {});
				if (offset)
				{
					joint.drawOffset.emplace();
				}
			}
		}
		data.root = &root;
	}

	/// CastingFromHand and the spell cast by this player's own hand (true without a spell)
	[[nodiscard]] bool HandOffset(const Effect& effect) const { return castingFromHand && effect.IsMyInterfaceCasting(); }

	/// The cooldowns tick down, a set of targets is picked, and the recursion (Fork) lays the joints of their forks out
	/// and fires the events
	void UpdateForkStructure(Effect& effect, Collection& collection, Data& data) const
	{
		if (!Valid(collection, data))
		{
			data.first = true; // the atoms went (a remove rule): build them again next step
			return;
		}
		// the cooldown counts down; nothing reads it to skip a target
		for (auto& target : data.targets)
		{
			if (target.cooldown > 0)
			{
				--target.cooldown;
			}
		}
		// the lists are emptied at every step; the picks go into the first
		for (auto& list : data.lists)
		{
			list.clear();
		}
		data.striking.clear();
		const auto total = static_cast<int>(data.targets.size());
		if (data.linkedBy != 0 || data.link != 0)
		{
			// a bolt in a clash strikes ONE target, the first active one from RandomBelow(N) on
			const int start = effect.Rand(total);
			for (int i = 0; i < total; ++i)
			{
				const int index = (start + i) % total;
				if (data.targets[static_cast<size_t>(index)].active)
				{
					data.striking.push_back(index);
					break;
				}
			}
		}
		else if (total > 0)
		{
			// each active target with probability min(MaxLightningObjectsAtOnce, (N + 1) / 2) / N, until that many
			// are picked
			const int limit = std::min(data.atOnce, (total + 1) / 2);
			const float probability = static_cast<float>(limit) / static_cast<float>(total);
			for (int i = 0; i < total && static_cast<int>(data.striking.size()) < limit; ++i)
			{
				if (data.targets[static_cast<size_t>(i)].active && effect.Random(1.0f) < probability)
				{
					data.striking.push_back(i);
				}
			}
		}
		KeepList(data, 0, data.striking);
		// no forks or no target picked, no recursion (and so nothing drawn this step)
		if (data.root->subCollections.empty() || data.striking.empty())
		{
			return;
		}
		// fork 0 is the trunk, the next free fork is 1, the next free list is 1 (the first holds the picks), depth 0,
		// scale 1.0. The fork RandomBelow(2 x forks) names, or none, is kept, though the recursion never reads it
		data.nextList = 1;
		const auto forks = static_cast<int32_t>(data.root->subCollections.size());
		const int picked = effect.Rand(2 * forks);
		data.pickedFork = picked < forks ? picked : -1;
		size_t nextFork = 1;
		size_t used = 0;
		Fork(effect, data, 0, *data.root->subCollections.front(), data.origin, data.striking, 1.0f, nextFork, used);
		data.nextFork = static_cast<int>(nextFork);
		if (debug_env::TraceLogs(debug_env::SpellTrace()))
		{
			SPDLOG_LOGGER_INFO(spdlog::get("game"),
			                   "Lightning {}: {} targets ({} objects), {} struck, {} of {} forks drawn from ({:.1f}, {:.1f}, "
			                   "{:.1f}) heading {:.2f} rad, fork scale {:.2f}, link {} linked by {} clash ({:.1f}, {:.1f}, "
			                   "{:.1f})",
			                   data.key, total, std::ranges::count_if(data.targets, [](const Target& t) { return t.isObject; }),
			                   data.striking.size(), used, data.root->subCollections.size(), data.origin.x, data.origin.y,
			                   data.origin.z, data.heading, data.forkScale, data.link, data.linkedBy, data.clash.x,
			                   data.clash.y, data.clash.z);
		}
	}

	/// One fork of the tree, from `origin` to the split point of
	/// its targets, then two child forks from there, or the strike when it has a single target
	void Fork(Effect& effect, Data& data, int depth, Collection& fork, const glm::vec3& origin, const std::vector<int>& targets,
	          float scale, size_t& nextFork, size_t& used) const
	{
		// no fork (the structure ran out) or no target: nothing. The `joints < 2` is a port guard (MaxJointsPerFork
		// < 2): the original goes on with 0 atoms and would read the child origin from a null atom, and divides by
		// n - 1 = 0 with 1; no spell file gives fewer than 2
		const auto joints = static_cast<int>(fork.atoms.size());
		if (targets.empty() || joints < 2)
		{
			return;
		}
		// the fork is attached to the root again: from here it is drawn, with the joints the last step that laid it
		// out left, even when this one returns before laying it out (a missing draw offset; in the original also the
		// land)
		for (auto& atom : fork.atoms)
		{
			atom->visible = true;
		}
		++used;
		// cast from the player's own hand (HandOffset), each joint's draw offset gets SetReference with this step's origin
		// and the weight w - w i / (n - 1), w = 1 on the trunk (depth 0) and 0 on the child forks; a joint without one
		// ends the fork
		if (HandOffset(effect))
		{
			const float w = depth == 0 ? 1.0f : 0.0f;
			const float inverse = 1.0f / (static_cast<float>(joints) - 1.0f);
			for (int i = 0; i < joints; ++i)
			{
				auto& atom = *fork.atoms[static_cast<size_t>(i)];
				if (!atom.drawOffset.has_value())
				{
					return;
				}
				atom.drawOffset->SetReference(data.origin, -w * static_cast<float>(i) * inverse + w);
			}
		}

		// the centroid of the list: the tips of its active targets summed, over the list's size
		glm::vec3 centroid(0.0f);
		for (const int index : targets)
		{
			const auto& target = data.targets[static_cast<size_t>(index)];
			if (target.active)
			{
				centroid += target.Tip();
			}
		}
		centroid /= static_cast<float>(targets.size());
		// stop: the fork ends where it is laid out (no children, no strike); clashChild: the clash fork follows;
		// childScale: the scale the children get
		bool stop = false;
		bool clashChild = false;
		float childScale = scale;
		glm::vec3 split = centroid;
		const auto* linked = Find(data.link);
		if (depth == 0 && data.linkedBy != 0)
		{
			// a bolt another one is linked to ends its trunk at its own clash point
			split = data.clash;
			stop = true;
		}
		else if (depth == 0 && linked != nullptr)
		{
			// a bolt linked to another one ends its trunk at that one's clash point, and the fork after it gets the
			// scale x 3 (set by no property)
			split = linked->clash;
			childScale = scale * particles::maths::k_ClashForkScale;
			clashChild = true;
		}
		else if (targets.size() >= 2)
		{
			// with two or more targets the fork stops at origin + (centroid - origin) x (0.2 + rand(0.4)); with one it
			// goes all the way to it
			const float f = 0.2f + effect.Random(0.4f);
			split = origin + (centroid - origin) * f;
		}
		// LandIslandInterface::RayCast(origin, split): the RAY from the origin through the split point to the map's
		// edge, or its y = 0 point within 7500 m of the camera. When it meets the land closer to the origin in x z than
		// the split point, `(hz - oz)^2 + (hx - ox)^2 < (sz - oz)^2 + (sx - ox)^2`, the whole fork ends: it is not laid
		// out again (it keeps the joints of the last step), no children, no strike, no shield test
		if (Locator::terrainSystem::has_value())
		{
			// the camera for the y = 0 point; (openblack) the origin when there is no camera (tests)
			const glm::vec3 camera = Locator::camera::has_value() ? Locator::camera::value().GetOrigin() : origin;
			glm::vec2 land(0.0f);
			if (Locator::terrainSystem::value().RayCast(origin, split, land, camera))
			{
				const float splitX = split.x - origin.x;
				const float splitZ = split.z - origin.z;
				const float landX = land.x - origin.x;
				const float landZ = land.y - origin.z;
				if (landZ * landZ + landX * landX < splitZ * splitZ + splitX * splitX)
				{
					if (debug_env::TraceLogs(debug_env::SpellTrace()))
					{
						SPDLOG_LOGGER_INFO(spdlog::get("game"),
						                   "Lightning {}: fork at depth {} from ({:.1f}, {:.1f}, {:.1f}) cut by the land at "
						                   "({:.1f}, {:.1f}) before its split point ({:.1f}, {:.1f}, {:.1f})",
						                   data.key, depth, origin.x, origin.y, origin.z, land.x, land.y, split.x, split.y,
						                   split.z);
					}
					return;
				}
			}
		}

		// a split point inside a shield (margin 2.5): the segment's way in (FindIntersect from the origin), a HitSpell
		// event there {no movement, strength 1 (2 when linked), no shield test, target = the shield's spell} to this
		// bolt's spell; a 0 (the shield held) ends the fork there (split = the hit, stop). The shield gets its spark
		// either way
		if (const auto* sphere = shields::FindShieldContainingPoint(split, k_ShieldMargin); sphere != nullptr)
		{
			glm::vec3 hit = split;
			shields::FindIntersect(*sphere, origin, split, k_ShieldMargin, hit);
			const SpellEventInfo event {.type = SpellEventInfo::Type::HitSpell,
			                            .position = hit,
			                            .velocity = glm::vec3(0.0f),
			                            .strength = (data.link != 0 ? particles::maths::k_ClashStrength : 1.0f) * 1.0f,
			                            .checkShields = false,
			                            .target = shields::SpellOf(*sphere)};
			if (effect.SendSpellEvent(event) == 0)
			{
				split = hit;
				stop = true;
			}
			shields::AddImpactTarget(*sphere, hit);
		}

		// the fork's scale runs from S / (depth + 1) to S / (depth + 2), S = scale x ForkScale x FP_ForkScale
		const float s = scale * data.forkScale;
		const float scaleFrom = s / static_cast<float>(depth + 1);
		const float scaleTo = s / static_cast<float>(depth + 2);
		const auto direction = split - origin;
		// sqrt((dz dz + dy dy) + dx dx), in this order
		const float length = std::sqrt((direction.z * direction.z + direction.y * direction.y) + direction.x * direction.x);
		// with NumTexturesToTile != -1 the fork's chain is cut in max(1, trunc(NumTexturesToTile x length /
		// centroidDistance)) repeats; centroidDistance is the distance from the origin to the targets' centroid
		// (FindTargets). The strike's and the storm's files give 15
		if (numTexturesToTile != -1)
		{
			fork.chainTextures =
			    std::max(1, map_coords::FtoL(static_cast<float>(numTexturesToTile) * length / data.centroidDistance));
		}
		// the alpha is 255 only when the scale is > 1 (a clash), else 128 + RandomBelow(127)
		const bool opaque = scale > 1.0f;
		const float step = 1.0f / static_cast<float>(joints - 1);
		for (int i = 0; i < joints; ++i)
		{
			auto& atom = *fork.atoms[static_cast<size_t>(i)];
			const float t = static_cast<float>(i) * step;
			// origin + (split - origin) x i / (n - 1)
			auto position = origin + direction * t;
			if (i != 0 && i != joints - 1)
			{
				// the inner joints move by (rand(2 RandomFrac) - RandomFrac) x length in X and Z
				position.x += (effect.Random(2.0f * randomFrac) - randomFrac) * length;
				position.z += (effect.Random(2.0f * randomFrac) - randomFrac) * length;
			}
			atom.position = position;
			atom.ruleScale = scaleFrom + (scaleTo - scaleFrom) * t;
			// the colour's alpha byte: 255, or RandomBelow(127) + 128
			atom.colour[3] = opaque ? 255 : static_cast<uint8_t>(effect.Rand(0x7F) + 0x80);
		}
		const glm::vec3 end = fork.atoms.back()->position; // the last joint
		if (targets.size() >= 2 && !stop)
		{
			// the targets are split by the sign of dot((tip - split).xz, (centroid - origin).xz):
			// > 0 to the first list, else to the second
			std::vector<int> ahead;
			std::vector<int> behind;
			const glm::vec2 axis(centroid.x - origin.x, centroid.z - origin.z);
			for (const int index : targets)
			{
				const auto tip = data.targets[static_cast<size_t>(index)].Tip();
				const float dot = (tip.x - split.x) * axis.x + (tip.z - split.z) * axis.y;
				(dot > 0.0f ? ahead : behind).push_back(index);
			}
			// an empty list takes the last target of the other
			if (ahead.empty())
			{
				ahead.push_back(behind.back());
				behind.pop_back();
			}
			else if (behind.empty())
			{
				behind.push_back(ahead.back());
				ahead.pop_back();
			}
			// the two lists are the next two free ones
			KeepList(data, data.nextList, ahead);
			KeepList(data, data.nextList + 1, behind);
			data.nextList += 2;
			// each list gets the next free fork, depth first, with childScale; when the forks run out the recursion
			// stops there
			for (const auto* list : {&ahead, &behind})
			{
				if (nextFork >= data.root->subCollections.size())
				{
					return;
				}
				auto& child = *data.root->subCollections[nextFork++];
				Fork(effect, data, depth + 1, child, end, *list, childScale, nextFork, used);
			}
			return;
		}
		if (targets.size() == 1 && clashChild)
		{
			// the linked bolt goes on from the clash point to its one target: a new list with it, the next free fork
			// (none: stop), depth + 1, the scale x 3 (so opaque and thick)
			KeepList(data, data.nextList++, targets);
			if (nextFork >= data.root->subCollections.size())
			{
				return;
			}
			auto& child = *data.root->subCollections[nextFork++];
			Fork(effect, data, depth + 1, child, end, targets, childScale, nextFork, used);
			return;
		}
		// ended by a clash or a shield
		if (stop)
		{
			return;
		}
		// one target: the strike
		StrikeTarget(effect, data, data.targets[static_cast<size_t>(targets.front())], centroid);
	}

	/// A list of targets kept in the data's lists at its place, for a save (none past their number)
	static void KeepList(Data& data, int place, const std::vector<int>& list)
	{
		if (place >= 0 && place < static_cast<int>(data.lists.size()))
		{
			data.lists[static_cast<size_t>(place)] = list;
		}
	}

	/// The tip of a fork: the cooldown, the light map atom at the list's centroid, the object's arcs once 0.2 s passed
	/// since the search and the event that actually damages
	void StrikeTarget(Effect& effect, Data& data, Target& target, const glm::vec3& centroid) const
	{
		// cooldown = RandomBelow(LightmapSteps()); data only
		const auto steps = LightmapSteps();
		target.cooldown = RandomBelow(effect, steps);
		if (lightMapGroup >= 0)
		{
			if (auto* atom = effect.NewAtomInGroup(lightMapGroup, effect.FindCreator(lightMapCreator)); atom != nullptr)
			{
				// the original blits the light map into the landscape's light texture under the point, so it always
				// ends up on the ground however high the tip is; the +0.1 is the port's (inferred)
				atom->position = glm::vec3(centroid.x, LandAt(centroid.x, centroid.z) + 0.1f, centroid.z);
			}
		}
		// once per target, when the search is older than 0.2 s: an object struck gets its electric arcs, when its model
		// is not animated
		if (!target.lightMapDone && data.life > 0.2f)
		{
			target.lightMapDone = true;
			if (target.isObject)
			{
				object_arcer::Queue(target.object);
			}
		}
		// a Landed SpellEventInfo at the target's tip, no movement, no shield test; strength 1, 2 when the bolt is
		// linked to another one
		const SpellEventInfo event {.type = SpellEventInfo::Type::Landed,
		                            .position = target.Tip(),
		                            .velocity = glm::vec3(0.0f),
		                            .strength = data.link != 0 ? particles::maths::k_ClashStrength : 1.0f,
		                            .checkShields = false};
		// without a spell (a storm's fork strike, a script's lightning strike) the weather lightning effect around the
		// tip instead; the original has a switch for it that is always on
		const auto* info = Locator::infoConstants::has_value() ? &Locator::infoConstants::value() : nullptr;
		if (auto values = particles::lightning::StrikeTip(effect.GetSink(), event, info); values.has_value())
		{
			ApplyNoSpellTip(*values, target.Tip());
		}

		// the same event also goes to the manager of the bolt this one is linked to
		if (const auto* linked = Find(data.link); linked != nullptr)
		{
			if (auto* other = EffectOf(*linked); other != nullptr)
			{
				other->SendSpellEvent(event);
			}
		}
	}

	/// The weather lightning effect at the tip; nothing without the game's entities (a test)
	static void ApplyNoSpellTip(ecs::effects::EffectValues& values, const glm::vec3& tip)
	{
		if (!Locator::entitiesRegistry::has_value())
		{
			return;
		}
		const LandIslandInterface* island = Locator::terrainSystem::has_value() ? &Locator::terrainSystem::value() : nullptr;
		values.ApplyEffectToMapPos(particles::lightning::TipMapPosition(island, tip));
	}

	std::string creator;
	std::string lightMapCreator;
	int forkGroup;
	int commonGlowGroup;
	int lightMapGroup;
	int maxObjects;
	int minObjects;
	int atOnce;
	int maxJoints;
	float splitAngle;
	float randomFrac;
	float forkScale;
	std::string forkScaleProvider;
	float averageLightmapLife;
	std::string searchRadius;
	float defaultSearchRadius;
	bool castingFromHand;
	bool takeTargetsFromManager;
	bool renewTargetsOnMove;
	float renewTargetsOnMoveFrac;
	float renewSearchEvery;
	int numTexturesToTile; ///< -1 by default
	SoundAction sound;
};

/// A strike atom's data: its point and its life. It counts itself in the live strikes while its atom lives
struct StrikeData
{
	StrikeData(const glm::vec3& at, uint32_t& liveCount)
	    : point(at)
	    , live(&liveCount)
	{
		++*live;
	}
	~StrikeData() { --*live; }
	StrikeData(const StrikeData&) = delete;
	StrikeData& operator=(const StrikeData&) = delete;
	StrikeData(StrikeData&&) = delete;
	StrikeData& operator=(StrikeData&&) = delete;

	glm::vec3 point;
	float life {0.0f};
	uint32_t* live;
};

/// The strike rule (the strike effect only, the weather's fork lightning, queued by the storms): each step it
/// empties the strike queue from its last point. While fewer than 50 strikes live, a point becomes an atom there with
/// its NextGroups (where the strike's lightning rule lives), a life of 0.4 + rand(0.4) s and SOUND_SPELL_LIGHTNING,
/// delayed and on the ground, whose size is the next draw. Then every strike older than its life goes. It never
/// detaches, so the utility effect lives on with no atoms
class LightningStrike final: public Modifier
{
public:
	explicit LightningStrike(const Object& object)
	    : creator(object.String("PCreator"))
	    , nextGroups(object.IntArray("NextGroups"))
	    , sound(ReadSoundAction(object, "SoundLightning"))
	{
	}
	[[nodiscard]] bool Creates() const override { return true; }
	bool ModifyCollection(Effect& effect, Collection& collection, Collection::Slot& /*slot*/) const override
	{
		// without a creator it detaches, leaving the queue as it is
		const auto* atomCreator = effect.FindCreator(creator);
		if (atomCreator == nullptr)
		{
			return false;
		}
		auto& state = openblack::Locator::particleSystem::value().GetState();
		while (!state.strikeQueue.empty())
		{
			const lightning_strike::Queued queued = state.strikeQueue.back();
			state.strikeQueue.pop_back();
			if (state.strikeAtoms >= lightning_strike::k_MaxStrikes)
			{
				continue; // dropped: no atom and no draw
			}
			auto& atom = effect.NewAtom(collection, atomCreator, nextGroups);
			auto data = std::make_shared<StrikeData>(queued.point, state.strikeAtoms);
			data->life = effect.Random(lightning_strike::k_MinLife, lightning_strike::k_MaxLife);
			atom.modifierData[this] = std::move(data);
			atom.position = queued.point;
			audio::spell_sounds::StartSound(effect, atom, lightning_strike::StrikeSound(sound, effect.Random(1.0f)));
		}
		// the strikes past their life go, with their forks. Only this rule makes the atoms of its group in the game's
		// files, so every atom here has its data
		std::erase_if(collection.atoms, [&effect, this](const std::unique_ptr<Atom>& atom) {
			const auto it = atom->modifierData.find(this);
			if (it == atom->modifierData.end())
			{
				return false;
			}
			if (!(effect.AtomAge(*atom) > std::static_pointer_cast<const StrikeData>(it->second)->life))
			{
				return false;
			}
			effect.NotifyAtomRemoved(*atom);
			return true;
		});
		return true;
	}
	std::string creator;
	std::vector<int> nextGroups;
	SoundAction sound;
};
} // namespace

std::optional<lightning::SavedBolt> openblack::particles::lightning::SavedBoltOf(const Collection& collection,
                                                                                 const Modifier& rule)
{
	if (dynamic_cast<const Lightning*>(&rule) == nullptr || !Locator::particleSystem::has_value())
	{
		return std::nullopt;
	}
	const auto slot = std::ranges::find(collection.modifiers, &rule, &Collection::Slot::modifier);
	const auto* data = slot != collection.modifiers.end() ? Find(static_cast<uint32_t>(slot->extra.x)) : nullptr;
	if (data == nullptr)
	{
		return std::nullopt;
	}
	const auto collectionOf = [](uint32_t key) -> const Collection* {
		const auto* other = Find(key);
		return other != nullptr ? other->collection : nullptr;
	};
	const auto effectOf = [](uint32_t key) -> uint32_t {
		const auto* other = Find(key);
		return other != nullptr ? other->effectId : 0;
	};
	SavedBolt saved {.link = collectionOf(data->link),
	                 .linkedBy = collectionOf(data->linkedBy),
	                 .linkEffect = effectOf(data->link),
	                 .linkedByEffect = effectOf(data->linkedBy),
	                 .origin = data->origin,
	                 .searchOrigin = data->searchOrigin,
	                 .centroid = data->centroid,
	                 .heading = data->heading,
	                 .first = data->first,
	                 .fromHand = data->fromHand,
	                 .life = data->life,
	                 .centroidDistance = data->centroidDistance,
	                 .searchLimit = data->searchLimit,
	                 .atOnce = data->atOnce,
	                 .lists = data->lists,
	                 .nextList = data->nextList,
	                 .nextFork = data->nextFork,
	                 .forkScale = data->forkScale,
	                 .createdTurn = data->createdTurn,
	                 .clash = data->clash,
	                 .collection = data->collection};
	for (const auto& target : data->targets)
	{
		saved.targets.push_back({.object = target.object,
		                         .turn = target.turn,
		                         .point = target.ground,
		                         .isObject = target.isObject,
		                         .active = target.active,
		                         .lightMapDone = target.lightMapDone,
		                         .cooldown = target.cooldown});
	}
	// the forks: the root's collections, each left off the root unless a step's forks took it (its joints are drawn)
	if (data->root != nullptr && !collection.atoms.empty() && collection.atoms.front().get() == data->root)
	{
		for (const auto& fork : data->root->subCollections)
		{
			const bool taken = !fork->atoms.empty() && fork->atoms.front()->visible;
			saved.forks.emplace_back(fork.get(), !taken);
		}
		if (data->pickedFork >= 0 && data->pickedFork < static_cast<int>(data->root->subCollections.size()))
		{
			saved.pickedFork = data->root->subCollections[static_cast<size_t>(data->pickedFork)].get();
		}
	}
	return saved;
}

bool openblack::particles::lightning::RestoreBolt(Collection& collection, const Modifier& rule, const SavedBolt& bolt,
                                                  const LoadedBoltNumbers& numbers)
{
	const auto slot = std::ranges::find(collection.modifiers, &rule, &Collection::Slot::modifier);
	if (dynamic_cast<const Lightning*>(&rule) == nullptr || slot == collection.modifiers.end() ||
	    !Locator::particleSystem::has_value())
	{
		return false;
	}
	auto& state = LightningData();
	const auto key = state.nextKey++ & 0xFFFFFF;
	slot->extra.x = static_cast<float>(key);
	auto& data = state.data[key];
	data = Data {};
	data.key = key;
	data.origin = bolt.origin;
	data.searchOrigin = bolt.searchOrigin;
	data.centroid = bolt.centroid;
	data.heading = bolt.heading;
	data.searchLimit = bolt.searchLimit;
	data.first = bolt.first;
	data.fromHand = bolt.fromHand;
	data.life = bolt.life;
	data.centroidDistance = bolt.centroidDistance;
	for (const auto& target : bolt.targets)
	{
		data.targets.push_back({.object = target.object,
		                        .ground = target.point,
		                        .isObject = target.isObject,
		                        .active = target.active,
		                        .lightMapDone = target.lightMapDone,
		                        .cooldown = target.cooldown,
		                        .turn = target.turn});
	}
	data.atOnce = bolt.atOnce;
	data.lists = bolt.lists;
	data.striking = bolt.lists.empty() ? std::vector<int> {} : bolt.lists.front();
	data.nextList = bolt.nextList;
	data.nextFork = bolt.nextFork;
	data.forkScale = bolt.forkScale;
	data.createdTurn = bolt.createdTurn;
	data.clash = bolt.clash;
	data.collection = &collection;
	data.root = collection.atoms.empty() ? nullptr : collection.atoms.front().get();
	if (data.root != nullptr)
	{
		const auto& forks = data.root->subCollections;
		const auto picked = std::ranges::find_if(forks, [&bolt](const auto& fork) { return fork.get() == bolt.pickedFork; });
		data.pickedFork = bolt.pickedFork != nullptr && picked != forks.end() ? static_cast<int>(picked - forks.begin()) : -1;
		// a fork the step left off the root is not drawn, as the step leaves it
		for (size_t i = 0; i < forks.size() && i < bolt.forks.size(); ++i)
		{
			if (bolt.forks[i].second)
			{
				for (auto& atom : forks[i]->atoms)
				{
					atom->visible = false;
				}
			}
		}
	}
	// stepped this turn, so that it stays until its effect steps it again
	data.steppedTurn = static_cast<uint32_t>(game_clock::Turn());
	collection.modifierData.insert_or_assign(&rule, std::make_shared<DataLife>(key));
	state.order.insert(state.order.begin(), key);
	if (numbers.number != 0)
	{
		state.loadedKeys.insert_or_assign(numbers.number, key);
	}
	if (numbers.link != 0 || numbers.linkedBy != 0)
	{
		state.loadedLinks.emplace_back(key, numbers);
	}
	collection.NoteDataMade(&rule);
	return true;
}

void openblack::particles::lightning::LinkLoadedBolts()
{
	if (!Locator::particleSystem::has_value())
	{
		return;
	}
	auto& state = LightningData();
	const auto keyOf = [&state](uint32_t number) {
		const auto found = state.loadedKeys.find(number);
		return number != 0 && found != state.loadedKeys.end() ? found->second : uint32_t {0};
	};
	for (const auto& [key, numbers] : state.loadedLinks)
	{
		if (auto* data = Find(key); data != nullptr)
		{
			data->link = keyOf(numbers.link);
			data->linkedBy = keyOf(numbers.linkedBy);
		}
	}
	state.loadedKeys.clear();
	state.loadedLinks.clear();
}

void openblack::particles::lightning_strike::Queue(const glm::vec3& point, float radius)
{
	if (!openblack::Locator::particleSystem::has_value())
	{
		return;
	}
	openblack::Locator::particleSystem::value().GetState().strikeQueue.push_back({point, radius});
}

void openblack::particles::lightning_strike::Clear()
{
	if (openblack::Locator::particleSystem::has_value())
	{
		openblack::Locator::particleSystem::value().GetState().strikeQueue.clear();
	}
}

size_t openblack::particles::lightning_strike::QueuedCount()
{
	return openblack::Locator::particleSystem::has_value()
	           ? openblack::Locator::particleSystem::value().GetState().strikeQueue.size()
	           : 0;
}

void openblack::particles::RegisterLightningRules()
{
	RegisterModifier("UR_Lightning", MakeModifierOf<Lightning>);
	RegisterModifier("UR_LightningStrike", MakeModifierOf<LightningStrike>);
}

openblack::ecs::effects::EffectValues openblack::particles::lightning::NoSpellTipValues(const InfoConstants& info)
{
	return ecs::effects::EffectValues::FromEffectInfo(info.effect.at(static_cast<size_t>(EffectInfo::WeatherLightning)));
}

glm::vec3 openblack::particles::lightning::TipMapPosition(const LandIslandInterface* island, const glm::vec3& tip)
{
	// only the altitude: the effect rounds x and z to map coordinates itself, and a second rounding may lose a unit
	const auto coords = map_coords::FromWorld(island, tip);
	return {tip.x, coords.altitude, tip.z};
}

std::optional<openblack::ecs::effects::EffectValues>
openblack::particles::lightning::StrikeTip(SpellSink* sink, const SpellEventInfo& event, const InfoConstants* info)
{
	if (sink != nullptr)
	{
		sink->SpellEvent(event);
		return std::nullopt;
	}
	if (info == nullptr)
	{
		return std::nullopt;
	}
	return NoSpellTipValues(*info);
}

std::vector<glm::vec3> openblack::particles::lightning::TakeTargetPlaces(Effect& effect)
{
	auto& registry = Locator::entitiesRegistry::value();
	std::vector<glm::vec3> places;
	places.reserve(effect.TargetPointCount() + effect.GetTargets().size());
	glm::vec3 point(0.0f);
	while (effect.TargetPointCount() + effect.GetTargets().size() > 0)
	{
		if (!effect.TakeTargetPoint(point))
		{
			// an object without a place leaves the point as the target before it left it
			const auto object = effect.TakeTarget();
			if (registry.Valid(object) && registry.AllOf<ecs::components::Transform>(object))
			{
				point = map_coords::ToWorld(ecs::object::MapCoordsOf(object));
			}
		}
		places.push_back(point);
	}
	return places;
}

std::vector<glm::vec3> openblack::particles::lightning::PlacesInReach(std::span<const glm::vec3> places,
                                                                      const glm::vec3& origin, float radius)
{
	const float limit = radius * radius;
	std::vector<glm::vec3> kept;
	for (const auto& place : places)
	{
		const float dx = place.x - origin.x;
		const float dz = place.z - origin.z;
		if (dz * dz + dx * dx < limit)
		{
			kept.push_back(place);
		}
	}
	return kept;
}

openblack::particles::lightning::DataLife::~DataLife()
{
	if (!Locator::particleSystem::has_value())
	{
		return;
	}
	auto& state = LightningData();
	if (const auto found = state.data.find(key); found != state.data.end())
	{
		Destroy(found->second);
		state.data.erase(found);
	}
}
