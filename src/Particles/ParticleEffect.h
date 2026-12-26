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

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <source_location>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "3D/FrameAnim.h"
#include "AtomSavedDraw.h"
#include "Common/GameRandom.h"
#include "Graphics/ShadowMakingStamp.h"
#include "ManaPathMaths.h"
#include "ParticleSpellFile.h"
#include "PlasmaCommand.h"
#include "SpellLink.h"
#include "VolumeGlow.h"

// The generic particle system: effects, their collections and atoms, and the modifier classes of the spell files.
// See docs/wiki/physics/particles.md#the-psys-in-the-world-format-step-drawing-and-water-rules.

namespace openblack::audio
{
struct ParticleSound;
}

namespace openblack::ecs::components
{
struct HighlightSparkles;
}

namespace openblack::particles::player_symbol
{
struct PlayerSymbol;
}

namespace openblack::particles
{
class Effect;
struct Atom;
struct Collection;
class Modifier;

/// How an effect is drawn: which of the three draw entries its owner calls. It decides whether each atom queues itself
/// for sorting or is drawn at once. Set where the effect is started (manager::SetDrawPath).
enum class DrawPath : uint8_t
{
	/// The effect has no Z object of its own: each sprite, each mesh (opaque ones too), each mist and each chain goes
	/// into the sort queue on its own; a SurfRevol surface is drawn at once, unsorted. The default, used by spells
	/// and nearly everything else
	Sorted,
	/// One Z object at GetOrigin, and in it every atom drawn at once in draw-walk order (CollectOrdered). Only the seed
	/// graphic on a ball or an icon and the containers whose visual info has SingleZSort set
	Queued,
	/// Every atom drawn at once in draw-walk order, where the call is: the seed's effect in the hand (inside the hand's
	/// Z object)
	Immediate,
};

/// A particle creator and its sprite form; the other kinds (point, mesh, mist, chain, light map...) derive from it in
/// their own files (ParticleRegistry.h).
struct Creator
{
	Creator() = default;
	Creator(const Creator&) = default;
	Creator(Creator&&) = default;
	Creator& operator=(const Creator&) = default;
	Creator& operator=(Creator&&) = default;
	virtual ~Creator() = default;

	enum class Kind
	{
		Point,
		Sprite,
		Mesh,  ///< Mesh creators, plain or animated-textured (Creators/Mesh.cpp)
		Chain, ///< The joints of one collection are drawn as a ribbon (Creators/Chain.cpp)
		/// The exploded pieces (Rules/ExplodeObject.h): drawn at once as world triangles, with no Z object, whatever
		/// the draw path
		MeshPiece,
		Other,
	};
	Kind kind {Kind::Point};
	std::string className;
	/// Its place among the file's objects, by which a save names it (the original's persistent id)
	uint32_t fileIndex {0};
	uint8_t r {255}, g {255}, b {255}, a {255};
	/// SpecColorR/G/B (0 by default)
	int specR {0}, specG {0}, specB {0};
	bool usePlayerColour {false};      ///< UsePlayerColor (off by default)
	float usePlayerColourBlend {1.0f}; ///< UsePlayerColorBlend (1.0 by default)
	float initialScale {1.0f};
	bool randomiseScale {false};
	// sprites
	std::string texture; ///< e.g. S_SpriteSheet3 (the .raw without extension; its alpha is <name>a.raw)
	int fileOffset {0};
	int spritesPerRow {8};
	int numFrames {1};
	int initFrame {0};
	bool randomiseInitFrame {false};
	bool randomiseFrameDirection {false};
	float frameRate {1.0f};
	bool playAnim {false};
	bool loopAnim {true};
	bool additive {true};    ///< UseAdditiveAlpha: mode 13, else mode 6
	bool writeDepth {false}; ///< MaterialUpdateZBuffer: modes 12 / 5
	int scaleAlpha {255};
	float stretch {1.0f};
	bool horizontal {false}; ///< SetHorozontal: a flat XZ quad
	bool centreAtBase {false};
	bool ignoreRotation {false};
	/// UseLandscapeColor: the sprite is drawn lit by the land's light where it is and hazed as an object there
	/// (particles::draw::LandscapeLitSprite)
	bool useLandscapeColour {false};
	float originX {0.0f}, originY {0.0f};

	/// The creator's part of a new atom (after CommonInitNewAtom), for the classes that have one
	virtual void InitAtom(Effect& /*effect*/, Atom& /*atom*/) const {}
	/// The frame count of its atoms (the N used by frame stepping and the draw): NumFrames
	[[nodiscard]] virtual int FramesPerAtom() const { return numFrames; }
	/// A creator that only picks another one (the good/evil creator): the creator the atom really gets. Itself for the
	/// others.
	[[nodiscard]] virtual const Creator* Resolve(const Effect& /*effect*/) const { return this; }
	/// Called once per atom per effect step, at the end of the atom's own step (its drawn state and its frame step done),
	/// after its sub-collections are stepped. Nothing by default
	virtual void AfterAtomStep(Effect& /*effect*/, Atom& /*atom*/) const {}
	/// Called for each atom about to be deleted by the effect (a remove rule, the willow wisp's DieAge, a move to a group
	/// with no collection, the effect's destruction), and for the atoms of its sub-collections, which go with it. The
	/// atom is still whole. It must not add or remove atoms. Every rule class that deletes atoms itself calls it too.
	/// Nothing by default
	virtual void AtomRemoved(Effect& /*effect*/, Atom& /*atom*/) const {}
};

/// UsePlayerColor on an atom colour (r, g, b, a): the player's colour (alpha forced to 255; pure black, the neutral
/// player, becomes white), with a blend b = int(Blend x 255) & 0xFF != 255 moved towards white per channel
/// (255 + ((c - 255) b >> 8), & 0xFF), then each channel of the colour x that >> 8 (alpha too)
[[nodiscard]] std::array<uint8_t, 4> TintWithPlayerColour(std::array<uint8_t, 4> rgba, uint32_t playerArgb, float blend);

/// The emitter rules' shapes
enum class EmitterShape : uint8_t
{
	Simple,
	Disk,
	SpreadingDisk,
	Conical,
};
/// Whether an emitter may make several atoms in one step: the spreading disc always, the conical one only when its data
/// allows multiple emits, the simple and disc emitters never (one atom a step at most)
[[nodiscard]] bool EmitsSeveralAStep(EmitterShape shape, bool allowMultipleEmits);

/// Position, scale and rotation of the last two steps, lerped at draw time
struct DrawState
{
	glm::vec3 position {0.0f};
	glm::mat3 rotation {1.0f};
	float scale {1.0f};
	float stretch {1.0f};
	float alpha {255.0f};
	float frame {0.0f};
};

/// An atom's golden shower (DoShower of CreateRule_GameObjectRef): the object it stands over, none once the object is
/// let go (then nothing is drawn), and the gold scrolls' twenty sparkles (components::HighlightSparkles), made the
/// first time the atom is drawn
struct ObjectShower
{
	entt::entity object {entt::null};
	std::shared_ptr<ecs::components::HighlightSparkles> sparkles;
};

/// One particle of a collection
struct Atom
{
	Atom() = default;
	Atom(const Atom&) = delete;
	Atom(Atom&&) = delete;
	Atom& operator=(const Atom&) = delete;
	Atom& operator=(Atom&&) = delete;
	/// Its sounds lose their atom (defined in Audio/Services/SpellSounds.cpp)
	~Atom();

	Collection* collection {nullptr};
	const Creator* creator {nullptr};
	/// (draw only, in no save or hash) when it was made, for the order of the shadow a CastHumanShadow atom casts
	/// (graphics::shadow_making)
	uint64_t shadowStamp {graphics::shadow_making::Stamp()};
	glm::vec3 position {0.0f}; ///< Local to the parent atom in a hierarchy
	glm::vec3 velocity {0.0f};
	glm::mat3 rotation {1.0f};
	float baseScale {1.0f}; ///< InitialScale
	float ruleScale {1.0f};
	float stretch {1.0f};
	std::array<uint8_t, 4> colour {255, 255, 255, 255}; ///< ARGB as r, g, b, a
	/// The specular, D3DCOLOR ARGB: the creator's SpecColorR/G/B, alpha 0 (0 in every dumped spell file); passed to
	/// the draw as is
	uint32_t specular {0};
	float birth {0.0f};
	bool visible {true}; ///< EventConditionAtomInUse
	float frame {0.0f};  ///< Kept in [0, 2N), like the previous step's
	float frameRate {0.0f};
	bool playAnim {false}; ///< PlayAnim: the frame is stepped only when it is set
	float gravity {1.0f};
	uint32_t random {0};
	/// When it was linked into its collection (made or moved in), counted by its effect: the draw walks a collection
	/// whose atoms were moved in from the last linked one
	uint32_t linked {0};
	uint32_t flags {0}; ///< Bit 3: deflected
	DrawState previous;
	DrawState current;
	bool drawn {false};
	/// The steps it has been taken through, up to 2: the original draws an atom only once it has been stepped twice,
	/// or after its first step when it is to be drawn then (drawOnFirstUpdate)
	uint8_t steps {0};
	/// Drawn after its first step already (the willow wisp's DrawOnFirstUpdate gives it to the atoms it makes)
	bool drawOnFirstUpdate {false};
	/// Whether the game draws it this frame, by its steps: twice, or once when it is drawn on its first update
	[[nodiscard]] bool Shown() const { return steps >= 2 || (steps == 1 && drawOnFirstUpdate); }
	/// Its last global movement: its drawn position minus the one before, none until it has been drawn twice
	[[nodiscard]] glm::vec3 LastGlobalMovement() const
	{
		return drawn ? current.position - previous.position : glm::vec3(0.0f);
	}
	/// Its drawn matrix of the last step and of this one as the original keeps them, which a save writes
	/// (Particles/AtomSavedDraw.h): taken each step beside the DrawState, the last one a copy of this one after the first
	std::array<saved_draw::SavedDraw, 2> savedDraw {};
	/// The last two bytes of its animation as a saved game holds them: memory the original's creators copy from their
	/// stack, kept as a load read them; 0xCD for an atom made in play (its bytes are whatever the original's stack held)
	std::array<uint8_t, 2> savedAnimTail {0xCD, 0xCD};
	/// A chain joint's number in its collection's chain (Collection::chainJoints), given in the order its joints are
	/// made; -1 for an atom that is no chain joint
	int chainJoint {-1};
	std::vector<std::unique_ptr<Collection>> subCollections;
	/// per-modifier data of this atom (latches, phases)
	std::unordered_map<const Modifier*, glm::vec4> data;
	/// A modifier's own data object, keyed by its modifier, destroyed with the atom (the heal chakra's lets go of its
	/// target there)
	std::unordered_map<const Modifier*, std::shared_ptr<void>> modifierData;
	/// The rules whose data the atom holds as the original makes it, in the order it was made (on each rule's first use
	/// of it); a save lists them the newest first
	std::vector<const Modifier*> dataMade;
	/// Notes the rule's data as made, once
	void NoteDataMade(const Modifier* modifier)
	{
		if (std::ranges::find(dataMade, modifier) == dataMade.end())
		{
			dataMade.push_back(modifier);
		}
	}
	/// The sounds it started, newest first (Audio/Services/SpellSounds.h)
	std::vector<std::shared_ptr<audio::ParticleSound>> sounds;
	/// A mist creator atom's mist clock (Creators/Mist.cpp): seeded when the mist is made and advanced by the draw only
	/// while it is on screen, so it is changed through the const atoms of the draw; unused by other atoms
	mutable graphics::frame_anim::MistClock mist;
	/// That mist's k (Ratio, or a random 2.5..5); unused by other atoms
	float mistK {0.0f};
	/// A mist with a land light map: the place (x, 0, z) and the alpha (0..1) of its last drawn light map stamp, which a
	/// save writes; changed through the const atoms of the draw, unset until it is first drawn
	mutable std::optional<glm::vec3> mistStampPlace;
	mutable float mistStampAlpha {1.0f};
	/// The shell it lays over an object's model, when a rule keeps it on one (VolumeGlowOnObject): it is drawn as that
	/// shell, whatever its creator, and never as a sprite, mesh or chain joint
	std::optional<particles::volume_glow::ObjectGlow> objectGlow;
	/// Its golden shower, when a rule keeps it on an object with one: drawn whatever its creator
	std::shared_ptr<ObjectShower> shower;
	/// The player's symbol it is drawn as (Particles/PlayerSymbol.h), when a rule made it one: it has no creator, and
	/// its owner draws it (the town centres' belief symbols, town_belief::Collect)
	std::shared_ptr<player_symbol::PlayerSymbol> playerSymbol;
	/// Its draw offset. Only HandDrawOffset is ported; Lightning gives one to every fork joint. The draw adds
	/// GetOffset to the atom's drawn position every frame, interpolated between the steps or not
	struct HandDrawOffset
	{
		glm::vec3 reference {0.0f};
		float weight {0.0f};
		/// The point, and the weight clamped to 0..1 (a NaN gives 0)
		void SetReference(const glm::vec3& point, float w)
		{
			reference = point;
			weight = w > 0.0f ? (w < 1.0f ? w : 1.0f) : 0.0f;
		}
		/// (the local player's hand position now - the point) x weight
		[[nodiscard]] glm::vec3 GetOffset(const glm::vec3& hand) const { return (hand - reference) * weight; }
	};
	std::optional<HandDrawOffset> drawOffset;
	/// The other draw offset: the one a ball of the fireball thrown from this computer's hand is given as it is made,
	/// from the hand to where it starts, so that it is drawn leaving the hand. It shrinks to nothing over two seconds of
	/// the frames' game time: each frame, after the draw, its age grows by the frame's ms and the offset is the first
	/// one times 1 - age x 0.5, kept in 0..1
	struct DecayingDrawOffset
	{
		glm::vec3 initial {0.0f};
		glm::vec3 current {0.0f};
		float age {0.0f};
		/// The ms of the last frame drawn with it, taken at the next frame's step (the draw comes between)
		uint32_t pendingMs {0};
		/// Which offset of its effect it is (Effect::NewDrawOffsetId): the atoms that take a parent's offset keep the
		/// parent's, as the original's atoms share one object, so a save writes it once for all of them
		uint32_t id {0};
		static constexpr float k_DecayPerSecond = 0.5f;
		[[nodiscard]] static DecayingDrawOffset From(const glm::vec3& offset) { return {.initial = offset, .current = offset}; }
		/// Once a frame before its draw: the last frame's ms go on its age, and this frame's are kept for the next one
		void Step(uint32_t frameMs)
		{
			age = static_cast<float>(pendingMs) * 0.001f + age;
			float k = 1.0f - age * k_DecayPerSecond;
			if (!(k > 0.0f)) // not above 0
			{
				k = 0.0f;
			}
			else if (!(k < 1.0f)) // not below 1
			{
				k = 1.0f;
			}
			current = glm::vec3(k * initial.x, k * initial.y, k * initial.z);
			pendingMs = frameMs;
		}
	};
	std::optional<DecayingDrawOffset> decayingOffset;
	/// An atom with no draw offset of its own takes its parent's decaying one, which then steps with it and is drawn
	/// the same, frame by frame (the trail of a ball thrown from this computer's hand). Nothing for an atom that has an
	/// offset already, or a parent without one. A hand-following offset is not shared: no trail's parent atom carries one
	void ShareDrawOffset(const Atom& parent)
	{
		if (!drawOffset.has_value() && !decayingOffset.has_value() && parent.decayingOffset.has_value())
		{
			decayingOffset = parent.decayingOffset;
		}
	}
	/// How much of its effect's draw offset (manager::SetDrawOffset) it takes: all of it unless a rule says otherwise.
	/// Not the drawOffset above, which follows the hand atom by atom
	float drawWeight {1.0f};

	/// The whole frame its draw shows at the draw fraction t (0..1 of the step since the last one, the t of Collect):
	/// the frame lerped between the last two steps (frame_anim::ParticleFrameLerp), then looped within its creator's
	/// frames or clamped to the last (ParticleFrameIndex), as the sprite and mesh draws pick it. 0 without a creator
	[[nodiscard]] int DrawnFrame(float t) const;
	/// The clip time of that frame in whole ms, for a clip of clipMs (AnimCycleTime): the time an animated particle's
	/// draw poses its clip at
	[[nodiscard]] int32_t DrawnClipMs(int32_t clipMs, float t) const;
};

/// One live instance of a group
struct Collection
{
	int group {0};
	Atom* parent {nullptr};
	float birth {0.0f};
	float alpha {255.0f};
	/// Flags (3 when made). Bit 0x02: the atoms are drawn interpolated between the last two steps (without it the
	/// current state is drawn as is). Lightning clears it on its forks. Bit 0x04: it should be emitting
	/// (CollectionShouldBeEmitting), set by TownCentreBelief on its fight sparkles
	uint8_t flags {3};
	bool hierarchy {false};
	/// An atom was moved in (MoveToBaseGroup) at the front of its atoms, so they are no longer in the order they were
	/// linked in
	bool relinked {false};
	/// The chain of a collection of chain joints: its v-scroll (frame_anim::ChainScroll, advanced by the draw, so
	/// changed through the const collections of the draw) and its rate, set only by SimpleBeam and Plasma (the
	/// latter not ported); 0 for the others
	mutable float chainScroll {0.0f};
	float chainScrollRate {0.0f};
	/// The chain's texture repeats along the ribbon when a rule rewrites them (Lightning's NumTexturesToTile); -1:
	/// the creator's
	int chainTextures {-1};
	/// A chain joint as the frame's draw last left it, which a save writes: its drawn place (with its draw offset), its
	/// drawn scale, its colour with the drawn alpha through the effect's (ARGB), its specular, and whether it has been
	/// drawn. All zero until its atom is first drawn; a joint whose atom is gone keeps what it had
	struct ChainJoint
	{
		glm::vec3 position {0.0f};
		float scale {0.0f};
		uint32_t colour {0};
		uint32_t specular {0};
		bool drawn {false};
	};
	/// The chain's joints, one for each chain joint made in the collection (Atom::chainJoint), kept by the frame's draw
	/// (Effect::KeepDrawnJoints, so changed through the const collections of the draw), and whether any has been drawn
	mutable std::vector<ChainJoint> chainJoints;
	mutable bool chainDrawn {false};
	/// The creator of the chain's joints (the chain copies its layout), from its first joint; none for a collection with
	/// no chain
	const Creator* chainCreator {nullptr};
	std::vector<std::unique_ptr<Atom>> atoms;
	struct Slot
	{
		const Modifier* modifier {nullptr};
		bool attached {true};
		glm::vec4 state {0.0f}; ///< per-collection data: emitter timing and counts
		glm::vec4 extra {0.0f}; ///< more of it (WillowWisp: the amount emitted and the atoms made)
		bool first {true};
		/// an object the rule made and must close later (Explosion: the beam's particle container); 0xFFFFFFFF =
		/// none (entt::null)
		uint32_t object {0xFFFFFFFFu};
	};
	std::vector<Slot> modifiers;
	/// A modifier's collection data, found by its modifier (CloudGather, Tornado and its sub-collections' data),
	/// destroyed with the collection
	std::unordered_map<const Modifier*, std::shared_ptr<void>> modifierData;
	/// The rules whose data the collection holds as the original makes it, in the order it was made (on each rule's
	/// first use of it); a save lists them the newest first
	std::vector<const Modifier*> dataMade;
	/// Notes the rule's data as made, once
	void NoteDataMade(const Modifier* modifier)
	{
		if (std::ranges::find(dataMade, modifier) == dataMade.end())
		{
			dataMade.push_back(modifier);
		}
	}
};

/// A modifier's data object on a collection, made on the first call
template <class T>
T& CollectionDataOf(Collection& collection, const Modifier* modifier)
{
	auto& slot = collection.modifierData[modifier];
	if (slot == nullptr)
	{
		slot = std::make_shared<T>();
	}
	return *std::static_pointer_cast<T>(slot);
}

/// The same for an atom's data object
template <class T>
T& AtomDataOf(Atom& atom, const Modifier* modifier)
{
	auto& slot = atom.modifierData[modifier];
	if (slot == nullptr)
	{
		slot = std::make_shared<T>();
	}
	return *std::static_pointer_cast<T>(slot);
}

/// The data a rule keeps on a collection or an atom, by the class a saved game writes it as: none for a rule that
/// keeps none (or whose data is not written from openblack yet)
enum class RuleData : uint8_t
{
	None,
	Emitter,      ///< the emitters': the next emission time, the count emitted, whether the first update is to come
	Trail,        ///< the trail's: whether the first update is to come, the places it has kept
	HandSprinkle, ///< the hand's sprinkle's: whether the first update is to come, its age (slot.extra.x)
	TargetAtoms,  ///< the atoms at a target's: the turn it took its target at (slot.extra.x's bits), the target
	SoundAtom,    ///< an atom's sound rule's: whether it has started its sound (the atom's data x)
	SimpleBeam,   ///< the simple beam's: on its atom its object, turn and two ends; on each beam its number and key points
	/// the vortex attract rule's, on each particle it carries (vortex_attract::AtomData)
	VortexAttract,
	/// the mana path rule's, on each spark: its path and how far along it the spark is (mana_path::AtomData)
	ManaPath,
	/// the glowing shell's, on each atom it keeps on an object: the object and the turn it was last found there
	/// (volume_glow::AtomData)
	VolumeGlow,
	/// the plasma's, on each carrier atom: the arc it was asked to fire (PlasmaCommand)
	Plasma,
	/// the belief sprite's, on each sprite: where it started and its start alpha (belief_sprite::AtomData)
	BeliefSprite,
	/// the creature spell wisps': on its collection where the creature and the hand were and the wisps due and made, on
	/// each wisp its angles, rates and size (creature_spell::WispsData, WispData)
	CreatureSpellWisps,
	/// the orient-with-velocity rule's, on each sprite: its first step, its smoothed velocity and its rate
	/// (orient_velocity::AtomData)
	OrientSpriteWithVelocity,
	/// the creature spells' first rule's, on its collection: its first update, its creature and the turn it was last
	/// found available (creature_spell::CreatureHeld)
	CreatureSpell,
	/// the creature spells' hearts' and steam's, on their collections: the atoms due and made (creature_spell::AtomsMade)
	CreatureSpellCompassion,
	CreatureSpellFreeze,
	/// the itch's, on its collection: its first update
	CreatureSpellItch,
	/// the sphere surface tracer's and the forest path's, on each atom: its first step and three angles
	/// (sphere_angles::AtomData)
	SphereSurfaceTracer,
	ForestPath,
	/// the flocking rule's, on its collection: the flock's velocity (slot.state)
	Flocking,
	/// the cloud mover's, on its collection: whether its first call is to come
	CloudMover,
	/// the cloud gather's, on each cloud: its place round the gather, its lightning's flash and its height
	/// (storm::CloudData); on its collection its counts, times, spin, switches and lightning (storm::CloudGatherValues)
	CloudGather,
	/// the tornado's: on its collection its first update, base, top, their velocities, scale, strength, alpha, fade and
	/// close-down (storm::TornadoData); on its debris and flying collections the atoms made and due
	/// (storm::TornadoEmitterData); on each flying atom its state, rise and spin (storm::TornadoFlyingData)
	Tornado,
	/// the lightning sprite emitter's, on its collection: the flash's start, whether it lights, the next sprite's due
	/// time, the sprites made and whether its first update is to come (storm_flash::State)
	LightningSprite,
	/// the sound removal's, on each atom: whether it has stopped the atom's sound (the atom's data x)
	SoundRemoval,
	/// the sub-collections rule's, on each atom: whether it has put its groups under the atom (the atom's data x)
	SubCollectionsAdded,
	/// the lightning's, on its collection: the bolt's targets, its forks and its links (lightning::SavedBolt)
	Lightning,
	/// the explosion's, on its collection: its blast's state, its targets and its beam's spot visual
	/// (explosion::BlastData)
	Explosion,
	/// the fireball's rule's, on each atom: whether its first update is to come (the atom's data y), its ball (the key in
	/// the atom's data x) and the turn its ball was last found there (fireball_rules::BallData)
	FireBall,
	/// the fade-out-once-its-condition-holds rule's, on each atom: whether the condition has held, and the age, alpha
	/// and scale it started fading from (fade_out::AtomData)
	FadeOut,
	/// the willow wisp's, on its collection: the parent's last place (slot.state xyz), the atoms due (slot.extra.x) and
	/// made (slot.extra.y) and whether its first update is to come (slot.first)
	WillowWisp,
};

namespace fade_out
{
/// The fade-out rule's data on an atom, as the original keeps it
struct AtomData
{
	bool conditionMet {false};
	float startTime {0.0f};
	float startAlpha {0.0f};
	float startScale {0.0f};

	bool operator==(const AtomData&) const = default;
};
/// The data of the fade-out rule on the atom once the rule has made it; none for another rule or before its first call
[[nodiscard]] std::optional<AtomData> DataOf(const Atom& atom, const Modifier& rule);
/// The data put back on the atom, noted as made; false for another rule
bool RestoreData(Atom& atom, const Modifier& rule, const AtomData& data);
} // namespace fade_out

/// A collection modifier (Group, Condition, RemoveOnCloseDown) and the event conditions / float providers it uses
class Modifier
{
public:
	virtual ~Modifier() = default;
	/// The data it keeps, as a save writes it
	[[nodiscard]] virtual RuleData SavedData() const { return RuleData::None; }
	int group {-1};
	/// Its place among the file's objects, by which a save names it (the original's persistent id)
	uint32_t fileIndex {0};
	bool removeOnCloseDown {false};
	std::string condition;
	/// true while it creates atoms (a create rule or emitter: `finished()` waits for them, mask 4)
	[[nodiscard]] virtual bool Creates() const { return false; }
	/// a class the port doesn't run yet (a spell's effect counts it as a creator until it closes, see AnyCreatorLeft)
	[[nodiscard]] virtual bool Unported() const { return false; }
	/// modifier flag 2 without 4: an effect with no atoms is not finished while it is attached and the effect is not
	/// closing (HealSpellChakra sets 6 and clears 4: it waits for targets)
	[[nodiscard]] virtual bool KeepsAlive() const { return false; }
	/// ModifyAtomCollection; false detaches it from this collection
	virtual bool ModifyCollection(Effect& effect, Collection& collection, Collection::Slot& slot) const;
	/// ModifyAtomCore; false deletes the atom (remove rules)
	virtual bool ModifyAtom(Effect& /*effect*/, Atom& /*atom*/, Collection::Slot& /*slot*/) const { return true; }
};

/// One effect started from a spell file
class Effect
{
public:
	/// `type` is its NET_GAME_TYPE: picks the random stream of the effect's draws (game_random::particles)
	Effect(std::shared_ptr<const File> file, glm::vec3 origin, float magnitude,
	       game_random::particles::NetGameType type = game_random::particles::NetGameType::Local);
	~Effect();

	/// One step of dt seconds
	void Step(float dt);
	/// What its owner runs each time: one step, two on the effect's first process
	void Process(float dt);
	/// Starts closing down
	void CloseDown();
	[[nodiscard]] bool Finished() const;
	[[nodiscard]] bool Closing() const { return _closing; }
	[[nodiscard]] bool DeleteOnCloseDown() const { return _deleteOnCloseDown; }

	void SetOrigin(glm::vec3 origin) { _origin = origin; }
	/// The hand gives the in-hand effect its scale every frame
	void SetMagnitude(float magnitude) { _magnitude = magnitude; }
	[[nodiscard]] glm::vec3 GetOrigin() const { return _origin; }
	[[nodiscard]] float GetAge() const { return _age; }
	[[nodiscard]] float GetCloseAge() const { return _closeAge; }
	[[nodiscard]] float GetMagnitude() const { return _magnitude; }
	[[nodiscard]] float GetDt() const { return _dt; }
	[[nodiscard]] const File& GetFile() const { return *_file; }

	// ---- the spell link (SpellLink.h) ----
	/// Created with a spell: the rules' events go to it; sends event 1
	void SetSink(SpellSink* sink);
	[[nodiscard]] SpellSink* GetSink() const { return _sink; }
	/// The process info of this step (the spell passes its own), its camera's forward kept across the land only
	void SetProcessInfo(const ProcessInfo& info)
	{
		_info = info;
		_info.cameraForward = FlatHeading(info.cameraForward);
	}
	[[nodiscard]] const ProcessInfo& GetProcessInfo() const { return _info; }
	/// To the spell, 0 without one
	int SendSpellEvent(const SpellEventInfo& event) const;
	/// The spell's level, -1 without one
	[[nodiscard]] int PowerUpLevel() const { return _sink != nullptr ? _sink->PowerUpLevel() : -1; }
	/// The spell's, and true for an effect without a spell
	[[nodiscard]] bool IsMyInterfaceCasting() const { return _sink == nullptr || _sink->IsMyInterfaceCasting(); }
	/// The spell's, false without a spell
	[[nodiscard]] bool IsHumanPlayerCasting() const { return _sink != nullptr && _sink->IsHumanPlayerCasting(); }
	/// The spell's targets, read by the target rules (heal chakra, flocks)
	void AddTarget(entt::entity target) { _targets.push_back(target); }
	/// The last one added, taken out (entt::null when there is none)
	entt::entity TakeTarget()
	{
		if (_targets.empty())
		{
			return entt::null;
		}
		const auto target = _targets.back();
		_targets.pop_back();
		return target;
	}
	[[nodiscard]] const std::vector<entt::entity>& GetTargets() const { return _targets; }
	/// Target points, e.g. a shield's impacts for its sparks. The target count includes points and objects; a point is
	/// taken before an object.
	void AddTargetPoint(const glm::vec3& point) { _targetPoints.push_back(point); }
	bool TakeTargetPoint(glm::vec3& out)
	{
		if (_targetPoints.empty())
		{
			return false;
		}
		out = _targetPoints.back();
		_targetPoints.pop_back();
		return true;
	}
	[[nodiscard]] size_t TargetPointCount() const { return _targetPoints.size(); }
	/// The plasma beams the effect is asked to fire (a temple heart's, a creature swap's), for its Plasma rule: taken
	/// the last one first
	void AddPlasma(const PlasmaCommand& plasma) { _plasmas.push_back(plasma); }
	std::optional<PlasmaCommand> TakePlasma()
	{
		if (_plasmas.empty())
		{
			return std::nullopt;
		}
		const auto plasma = _plasmas.back();
		_plasmas.pop_back();
		return plasma;
	}
	[[nodiscard]] size_t PlasmaCount() const { return _plasmas.size(); }
	/// The motes of prayer power a worship site's miracle sends it, for its mana path rule to let out: taken the last one
	/// first
	void AddSpellPoint(const mana_path::Spark& point) { _spellPoints.push_back(point); }
	std::optional<mana_path::Spark> TakeSpellPoint()
	{
		if (_spellPoints.empty())
		{
			return std::nullopt;
		}
		const auto point = _spellPoints.back();
		_spellPoints.pop_back();
		return point;
	}
	[[nodiscard]] size_t SpellPointCount() const { return _spellPoints.size(); }
	/// The direction the effect was created with (the spell's)
	void SetDirection(glm::vec3 direction) { _direction = direction; }
	[[nodiscard]] glm::vec3 GetDirection() const { return _direction; }
	/// The casting player (the good/evil creators and colours read it)
	void SetPlayer(int player) { _player = player; }
	[[nodiscard]] int GetPlayer() const { return _player; }
	/// The draw's alpha (0..255; the physical shield sets it): the drawn atoms' alpha x this / 255
	void SetGlobalAlpha(float alpha) { _globalAlpha = alpha; }
	[[nodiscard]] float GetGlobalAlpha() const { return _globalAlpha; }

	// used by the modifiers
	/// A random float on the active stream (0 outside a step)
	[[nodiscard]] float Random(float max, std::source_location where = std::source_location::current());
	/// Random(b - a) + a
	[[nodiscard]] float Random(float a, float b, std::source_location where = std::source_location::current());
	/// 0 .. n - 1 (0 for 0)
	[[nodiscard]] int32_t Rand(int32_t n, std::source_location where = std::source_location::current());
	/// A point in the unit ball
	[[nodiscard]] glm::vec3 RandomInBall(std::source_location where = std::source_location::current());
	[[nodiscard]] game_random::particles::NetGameType NetType() const { return _netType; }
	[[nodiscard]] float FloatProvider(const std::string& name, float fallback) const;
	[[nodiscard]] bool ConditionForCollection(const std::string& name, const Collection& collection) const;
	[[nodiscard]] bool ConditionForAtom(const std::string& name, const Atom& atom) const;
	[[nodiscard]] const Creator* FindCreator(const std::string& name) const;
	/// The common atom init + the creator's: a new atom in the collection, with its NextGroups sub-collections
	Atom& NewAtom(Collection& collection, const Creator* creator, const std::vector<int>& nextGroups);
	/// New sub-collections of these groups under the atom
	void AddSubCollections(Atom& atom, const std::vector<int>& groups);
	/// A new atom in the first root collection of that group (the lightning's light maps go
	/// into their InitiallyCreated group, not under the fork). nullptr when that group has no root collection.
	Atom* NewAtomInGroup(int group, const Creator* creator);
	/// The atom leaves its collection for the first root collection of that group, where it keeps its position,
	/// velocity and data (the tornado's flung objects). With no such collection the original leaves it in none (never
	/// updated nor drawn again): (approximate) here it is deleted. Call it only while `from` is not being iterated.
	void MoveToBaseGroup(Collection& from, const Atom& atom, int group);
	/// The atom is about to be deleted: its creator's AtomRemoved, then the same for each atom of its sub-collections,
	/// in list order. Call it right before an atom goes
	void NotifyAtomRemoved(Atom& atom);
	[[nodiscard]] glm::vec3 SpawnPosition(const Collection& collection) const;
	[[nodiscard]] glm::vec3 GlobalPosition(const Atom& atom) const;
	/// A point of the collection's frame. In a hierarchy the frame is the product of the local matrices (rotation,
	/// scale, position) of the ancestor atoms whose group is flagged in Hierarchies; outside one, the world.
	[[nodiscard]] glm::vec3 LocalToGlobal(const Collection& collection, const glm::vec3& local) const;
	[[nodiscard]] glm::vec3 GlobalToLocal(const Collection& collection, const glm::vec3& global) const;
	/// The scale of an atom's frame: baseScale x ruleScale, the Y axis also x the stretch
	[[nodiscard]] static glm::vec3 FrameScale(const Atom& atom);
	[[nodiscard]] float AtomAge(const Atom& atom) const { return _age - atom.birth; }
	[[nodiscard]] float CollectionAge(const Collection& collection) const { return _age - collection.birth; }
	/// The collections of the groups it creates at its start, each with its atoms and their sub-collections
	[[nodiscard]] const std::vector<std::unique_ptr<Collection>>& GetRoots() const { return _roots; }
	/// What a saved game keeps of an effect as a whole, which a load puts back
	struct SavedState
	{
		glm::vec3 origin {0.0f};
		float magnitude {1.0f};
		float age {0.0f};
		float closeAge {0.0f};
		bool closing {false};
		float globalAlpha {255.0f};
		glm::vec3 direction {0.0f};
		ProcessInfo info {};
		int player {-1};
		size_t atomCount {0};
		std::vector<entt::entity> targets;
	};
	/// Puts back what a saved game kept: its values, and its collections in place of those it was made with; it goes on
	/// from them, its next process a single step
	void Restore(const SavedState& state, std::vector<std::unique_ptr<Collection>> roots);
	/// A new collection of the group under the atom (none for a root) as the effect makes one, its rules in the
	/// group's order, its birth now; its other values are the caller's
	[[nodiscard]] std::unique_ptr<Collection> NewCollection(int group, Atom* parent) const;
	/// The rule and the creator at a place among the file's objects; none when there is no such one
	[[nodiscard]] const Modifier* ModifierAtFileIndex(uint32_t index) const;
	[[nodiscard]] const Creator* CreatorAtFileIndex(uint32_t index) const;
	/// The point creator the group's rules make their atoms with, when the file names exactly one; none otherwise
	[[nodiscard]] const Creator* PointCreatorOf(int group) const;
	/// Whether the atoms of the group pass their frame down to their sub-collections (the file's Hierarchies)
	/// A new decaying draw offset's id in this effect (Atom::DecayingDrawOffset::id)
	[[nodiscard]] uint32_t NewDrawOffsetId() { return ++_drawOffsetIds; }
	[[nodiscard]] bool PassesFrame(int group) const
	{
		return group >= 0 && static_cast<size_t>(group) < _hierarchies.size() && _hierarchies.at(static_cast<size_t>(group));
	}

	/// Every drawn atom with its interpolated state (t: fraction of the step since the last one, 0..1)
	struct DrawAtom
	{
		const Creator* creator;
		glm::vec3 position;
		/// The drawn matrix's rows (its turn x its scale, the second row x its stretch too, in its parents' frame), as the
		/// original's draw takes them from the atom's two kept matrices
		glm::mat3 rotation;
		float scale;
		float stretch;
		float alpha;
		float frame;
		std::array<uint8_t, 3> colour;
		uint32_t specular {0}; ///< the atom's specular, not interpolated
		/// The atom it was taken from (none for the fire's and the town belief's)
		const Atom* atom {nullptr};
		/// The shell it lays over an object's model (Atom::objectGlow), set by CollectOrdered only
		std::optional<particles::volume_glow::ObjectGlow> objectGlow {};
		/// The sprite's origin it is drawn with, in place of its creator's (the fire's steam and smoke, which keep the
		/// origin of the last flame drawn)
		std::optional<glm::vec2> origin {};
	};
	/// kind: the sprites (RendererParticles.cpp) or the meshes (Creators/Mesh.cpp, drawn as instances). In draw-walk order:
	/// each collection's atoms, then each atom's children
	/// `hand` (all three collects): the hand's position the atoms' DrawOffset reads, the draw's copy
	/// (DrawSceneDesc::hand); none: Locator::handSystem's, now (the logic side, the tests)
	/// `accepts` (not for the sprites): only the atoms whose creator it takes are made, in the same order
	void Collect(float t, std::vector<DrawAtom>& out, Creator::Kind kind = Creator::Kind::Sprite,
	             const std::optional<glm::vec3>* hand = nullptr, bool (*accepts)(const Creator*) = nullptr) const;
	/// Whether Collect(t, out, kind) gives an atom (not a player's symbol) whose creator `accepts` takes, found without
	/// making the atoms: the same tests, stopping at the first
	[[nodiscard]] bool AnyCollected(float t, Creator::Kind kind, bool (*accepts)(const Creator*)) const;
	/// One chain collection: its joints in list order, drawn as a ribbon strip (Creators/Chain.h)
	struct DrawChain
	{
		const Creator* creator;
		std::vector<DrawAtom> joints;
		const Collection* collection {nullptr}; ///< the chain's collection (its scroll)
		/// The effect's origin: the key of a Queued effect's single Z object, which the ribbon is drawn inside, at once.
		/// A Sorted effect's ribbon has its own Z object at the joint n / 2 (manager::SortedChain)
		glm::vec3 origin {0.0f};
		DrawPath path {DrawPath::Sorted}; ///< its effect's (set by manager::CollectChains)
		uint32_t effect {0};              ///< its effect's id (set by manager::CollectChains)
	};
	/// Every collection made of Kind::Chain atoms, interpolated as Collect does
	void CollectChains(float t, std::vector<DrawChain>& out, const std::optional<glm::vec3>* hand = nullptr) const;
	/// One step of the draw walk: an atom (any kind but Chain) or, with chain >= 0, the ribbon chains[chain] of the
	/// collection walked
	struct OrderedItem
	{
		DrawAtom atom;
		int chain {-1};
	};
	/// Every drawn atom of every kind in draw order, per root collection: the collection's atoms in list order, then its
	/// chain (when it has two joints or more), then for each atom in turn its child collections, each walked the same
	/// way. An atom laying a glowing shell is an item of its own whatever its alpha, with its DrawAtom::objectGlow; Collect
	/// and CollectChains leave it out
	void CollectOrdered(float t, std::vector<OrderedItem>& items, std::vector<DrawChain>& chains,
	                    const std::optional<glm::vec3>* hand = nullptr) const;
	/// A drawn atom's golden shower with the alpha the draw hands it: the atom's, interpolated as CollectOrdered does,
	/// truncated to a byte, then times the effect's global alpha >> 8 unless that is 255
	struct DrawShower
	{
		std::shared_ptr<ObjectShower> shower;
		uint8_t alpha {0};
	};
	/// Every drawn atom's golden shower (Atom::shower), whatever its creator and its alpha, in CollectOrdered's order
	void CollectShowers(float t, std::vector<DrawShower>& out) const;
	/// Once a frame, as it is drawn: every chain joint drawn keeps its drawn place, scale, colour and specular on its
	/// collection's chain (Collection::chainJoints), as CollectChains draws it at t, for a save; nothing else changes
	void KeepDrawnJoints(float t, const std::optional<glm::vec3>* hand = nullptr) const;
	[[nodiscard]] size_t AtomCount() const { return _atomCount; }
	/// Once a frame: every atom's decaying draw offset steps (Atom::DecayingDrawOffset::Step) with the frame's game ms
	void StepDecayingOffsets(uint32_t frameMs);
	/// The live collections: the root ones and every atom's sub-collections, for the debug window
	[[nodiscard]] size_t CollectionCount() const;
	/// The atoms drawn from the hand: those whose decaying draw offset has not shrunk to nothing, for the debug window
	[[nodiscard]] size_t HandDrawnAtomCount() const;
	/// The modifier classes its file names that the game does not run yet, each once, in file order
	[[nodiscard]] const std::vector<std::string>& UnportedClasses() const { return _unported; }

private:
	void CreateCollection(int group, Atom* parent, std::vector<std::unique_ptr<Collection>>& into);
	void UpdateCollection(Collection& collection);
	void PostUpdate(Collection& collection, const glm::vec3& parentPosition, const glm::mat3& parentRotation,
	                const glm::vec3& parentScale, const saved_draw::SavedDraw* savedFrame);
	/// The moved atom into the collection, at the front of its atoms (the update takes it first), linked last (the draw
	/// takes it first)
	void LinkMoved(Collection& into, std::unique_ptr<Atom> atom);
	void CollectCollection(const Collection& collection, float t, std::vector<DrawAtom>& out, Creator::Kind kind,
	                       const std::optional<glm::vec3>* hand, bool (*accepts)(const Creator*)) const;
	[[nodiscard]] bool AnyCollectedOf(const Collection& collection, float t, Creator::Kind kind,
	                                  bool (*accepts)(const Creator*)) const;
	void CollectChainsOf(const Collection& collection, float t, std::vector<DrawChain>& out,
	                     const std::optional<glm::vec3>* hand) const;
	void CollectOrderedOf(const Collection& collection, float t, std::vector<OrderedItem>& items,
	                      std::vector<DrawChain>& chains, const std::optional<glm::vec3>* hand) const;
	void CollectShowersOf(const Collection& collection, float t, std::vector<DrawShower>& out) const;
	void KeepDrawnJointsOf(const Collection& collection, float t, const std::optional<glm::vec3>* hand) const;
	[[nodiscard]] bool AnyCreatorLeft(const Collection& collection) const;
	/// The atom's drawn matrix as the original's draw takes it: its two kept matrices blended at the step's fraction
	/// (saved_draw::BlendFraction) when its collection is drawn interpolated, else this step's
	[[nodiscard]] static saved_draw::SavedDraw DrawnOf(const Atom& atom, const Collection& collection, float t);
	/// DrawnOf's alpha byte alone, without blending the matrix
	[[nodiscard]] static uint8_t DrawnAlphaOf(const Atom& atom, const Collection& collection, float t);
	/// That alpha byte through the effect's own alpha
	[[nodiscard]] float DrawnAlpha(const saved_draw::SavedDraw& drawn) const;
	[[nodiscard]] float DrawnAlpha(uint8_t drawnAlpha) const;

	std::shared_ptr<const File> _file;
	std::vector<std::unique_ptr<Modifier>> _modifiers; ///< in file order
	std::vector<std::string> _unported;
	std::array<std::vector<const Modifier*>, 25> _groups;
	std::array<bool, 25> _hierarchies {};
	/// The last decaying draw offset's id (NewDrawOffsetId)
	uint32_t _drawOffsetIds {0};
	uint32_t _links {0}; ///< Atom::linked
	std::unordered_map<std::string, std::unique_ptr<Creator>> _creators;
	std::unordered_map<std::string, float> _floatValues; ///< float providers of this step
	std::vector<std::unique_ptr<Collection>> _roots;
	glm::vec3 _origin;
	float _magnitude;
	float _age {0.0f};
	float _closeAge {0.0f};
	float _dt {0.1f};
	bool _closing {false};
	bool _firstProcess {true}; ///< Its first process steps twice
	bool _deleteOnCloseDown {true};
	float _maxSpellAge {-1.0f};
	size_t _atomCount {0};
	game_random::particles::NetGameType _netType;
	SpellSink* _sink {nullptr};
	ProcessInfo _info {};
	std::vector<entt::entity> _targets;
	std::vector<glm::vec3> _targetPoints;
	std::vector<PlasmaCommand> _plasmas;
	std::vector<mana_path::Spark> _spellPoints;
	int _player {-1};
	float _globalAlpha {255.0f};
	glm::vec3 _direction {0.0f};
};

} // namespace openblack::particles
