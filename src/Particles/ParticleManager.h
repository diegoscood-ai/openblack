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

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/vec3.hpp>

#include "3D/MapCoords.h"
#include "Enums.h"
#include "ParticleEffect.h"

namespace openblack::particles
{

/// The running effects and the script's spot visuals (CHL SPECIAL_EFFECT_*)
namespace manager
{
/// The draw path of the effects (particles::DrawPath, ParticleEffect.h)
using DrawPath = particles::DrawPath;

/// While false, the renderer still draws every effect as one Z object at its origin (Collect, CollectChains,
/// surf_revol::Collect with their origin key), Mist.cpp hands every mist to mists::Submit and RenderingSystem routes the
/// PSys mesh atoms as before (opaque / translucent / cut ranges). Set to true together with the Renderer side that reads
/// CollectSorted / CollectQueued / HandEffects and RenderContext::particleAtoms: then only the Sorted mists go to
/// mists::Submit and RenderingSystem puts every PSys mesh atom in RenderContext::particleAtomDrawDescs, out of the old
/// ranges.
inline constexpr bool k_DrawByPath = true;

/// An effect from a spell file (e.g. "SF_Smoke"); 0 if the file is missing. Its draw path is DrawPath::Sorted, as a
/// spell draws it, until SetDrawPath changes it. `type` is the effect's NET_GAME_TYPE: Synced for a spell's own effect
/// and the spot visuals, Local for the others (Effect)
uint32_t Start(const std::string& file, glm::vec3 origin, float magnitude,
               game_random::particles::NetGameType type = game_random::particles::NetGameType::Local);
/// The same with a file already parsed (File::Parse, the tests); 0 for nullptr
uint32_t Start(std::shared_ptr<const File> file, glm::vec3 origin, float magnitude,
               game_random::particles::NetGameType type = game_random::particles::NetGameType::Local);
void CloseDown(uint32_t id);
void SetOrigin(uint32_t id, glm::vec3 origin);
/// The process info an effect the turn steps reads at its next steps, such as where the hand it follows is
void SetProcessInfo(uint32_t id, const ProcessInfo& info);
/// A running effect's magnitude from its next step on, as its owner sets it each frame (the gesture chain follows the
/// size its creature has grown to); nothing for an effect not running
void SetMagnitude(uint32_t id, float magnitude);

/// An effect for a spell: the spell owns the effect and steps it itself once per turn with its process info, so
/// ProcessTurn leaves it alone. 0 if the file is missing.
uint32_t StartForSpell(const std::string& file, glm::vec3 origin, glm::vec3 direction, float magnitude, SpellSink* sink,
                       game_random::particles::NetGameType type = game_random::particles::NetGameType::Local);
/// The spell's step: one step of dt with that info; false once it is finished, and then it is gone. While paused
/// (State::paused) the info is kept but nothing steps
bool ProcessForSpell(uint32_t id, const ProcessInfo& info, float dt);
/// An effect stepped as it is drawn: one step of dt with the info it has. Its owner steps it from then on, so ProcessTurn
/// leaves it alone, and it is drawn where this step left it (SetPerFrame). False once it is finished or missing, and
/// then it is gone. While paused (State::paused) it is taken by its owner but nothing steps
bool ProcessByFrame(uint32_t id, float dt);
/// Deletes the effect (when its spell is deleted or finished)
void Delete(uint32_t id);
/// An effect stepped every frame (with the frame's game time: the in-hand and the utility effects): drawn where its
/// last step left it, not interpolated over the game turn
void SetPerFrame(uint32_t id);
/// Whether the effect's owner draws it: an effect that is not drawn is left out of every draw list (Collect,
/// CollectChains, CollectSorted, CollectQueued, HandEffects) but still steps. Every effect is drawn until told
/// otherwise, and the flag stays until changed. Nothing for a missing id
void SetDrawn(uint32_t id, bool drawn);
/// The effect is one of the temple's rooms: the draw lists collect it only for the temple's frame
/// (FrameInputs::inTemple), and no longer for the world's. Nothing for a missing id
void SetInTemple(uint32_t id);
/// The effect is drawn by its spell's own draw, which the game runs once the other effects, the sheets of light, the
/// leash target marker and the shields' domes are drawn: the spell's effect, a storm's and a flock's cast effects, a
/// physical shield's. The renderer queues its elements after those. Nothing for a missing id
void SetDrawnBySpell(uint32_t id);
/// Whether SetDrawnBySpell marked the effect; false for a missing id
[[nodiscard]] bool DrawnBySpell(uint32_t id);
/// How the effect's owner draws it (sorted, queued or immediate): set once where the effect is started. Sorted for a
/// missing id
void SetDrawPath(uint32_t id, DrawPath path);
[[nodiscard]] DrawPath GetDrawPath(uint32_t id);
/// Moves what the effect draws by the offset, each atom and chain joint by the offset times its atom's draw weight
/// (Atom::drawWeight, 1 unless a rule says otherwise): the miracle in the hand following the hand between steps. Moved:
/// the sprites, meshes, mists, other atoms and chain joints that Collect, CollectChains, CollectSorted, CollectQueued
/// and HandEffects give. Not moved: the mesh pieces and surface-of-revolution atoms, drawn from the atom itself
/// (SortedFrame::atOnce), a Queued effect's sort key (its origin) and the town belief. Zero until set; nothing for a
/// missing id
void SetDrawOffset(uint32_t id, glm::vec3 offset);
/// A spot visual's draw path from its info's SingleZSort: 1 draws its effect as one Z object (Queued), else Sorted
[[nodiscard]] DrawPath SpotVisualDrawPath(uint32_t singleZSort);
/// nullptr when gone
[[nodiscard]] Effect* Find(uint32_t id);
/// The id of a running effect (0 if it is not one)
[[nodiscard]] uint32_t IdOf(const Effect* effect);

/// A spot visual: SPOT_VISUAL index (into the spot visual info), its duration in game turns (none: the entry's own
/// life; < 0: forever; else that many Process turns, 0 closing it at the first one), an owner object it follows and
/// whose loss ends it. Returns the container object for the script (deleting it closes the effect), or entt::null.
/// `magnitude` is the effect's magnitude (and scale): 1 for the scripts, 8 for the smoke of Explosion.
entt::entity StartSpotVisual(int spotVisual, glm::vec3 position, std::optional<int> turns, entt::entity owner,
                             float magnitude = 1.0f);
/// Closes down a container made by StartSpotVisual (nothing for entt::null)
void CloseSpotVisual(entt::entity object);
/// An effect a saved game's load made again (Effect::Restore), taken into the engine as it is: its new id; 0 for none
uint32_t Adopt(std::unique_ptr<Effect> effect);
/// An effect a saved game's load made again for a spell, taken in as StartForSpell keeps a spell's: stepped by its
/// spell, the sink its rules ask about the spell (none for a physical shield's). Its new id; 0 for none
uint32_t AdoptForSpell(std::unique_ptr<Effect> effect, SpellSink* sink);
/// A spot visual's container a saved game kept, made again at the head of the containers with an adopted effect, as
/// StartSpotVisual makes one but with nothing started: its object (a script's handle to it) at its place, the thing it
/// hangs on, whether it had one, its turns left, its strength, its spot visual's particle type and its effect's draw
/// path by the entry's SingleZSort the save kept; none for an effect the engine does not have
entt::entity RestoreContainer(uint32_t effect, const map_coords::MapCoords& coords, entt::entity owner, bool hadOwner,
                              int turns, float strength, ParticleType particleType, uint32_t singleZSort);
/// Closes down the effect of a container made by StartSpotVisual and keeps the container: its effect fades out at the
/// container's place, which may still be moved, and the container goes in the turn its effect is done (ProcessTurn).
/// Nothing for entt::null or an object that is no container
void CloseDownSpotVisual(entt::entity object);
/// Deletes a container made by StartSpotVisual at once, with its effect, which is not faded out (nothing for
/// entt::null or an object that is no container)
void DeleteSpotVisual(entt::entity object);

/// One game turn: the containers, and every effect stepped with the turn length
void ProcessTurn(float turnSeconds);
/// Once each rendered frame, paused too: every drawn effect's player symbols (Particles/PlayerSymbol.h) step their glows
/// by the frame's game milliseconds, as each symbol's draw does
void StepPlayerSymbols(float milliseconds);
/// Once a frame, before the draw: the decaying draw offsets of every effect's atoms step with the frame's game ms
void StepDrawOffsets(uint32_t frameMs);
/// OPENBLACK_TEST_PSYS: a test effect once the map is loaded
void RunDebugHooks();
void Clear();

/// What the collects read of the frame: the fraction of the game turn the effects are drawn at and the camera for the
/// town belief (none: no town belief). The draw passes its copies (DrawSceneDesc::clock and camera); the logic side and
/// the tests the live values (LiveInputs)
struct FrameInputs
{
	float turnFraction {0.0f};
	std::optional<glm::vec3> camera;
	/// the hand's position the atoms' draw offset reads (none: no hand system)
	std::optional<glm::vec3> hand;
	/// the frame of the temple's rooms rather than the world's: only the effects of the one it is are collected
	bool inTemple {false};
};
/// game_clock::TurnFraction and Locator::camera's position, now
[[nodiscard]] FrameInputs LiveInputs();

/// For the renderer: every effect with atoms to draw, interpolated since the last turn
struct Drawable
{
	glm::vec3 origin;
	std::vector<Effect::DrawAtom> atoms;
	/// The draw fraction of the step this effect is drawn with, handed down to every atom (1 for the effects that step
	/// every frame)
	float t {1.0f};
	/// The effect's draw path (SetDrawPath). A DrawableSource's drawable is Queued unless it says otherwise: one Z object
	/// at its origin (the fire's FireGraphic); the town belief is Sorted
	DrawPath path {DrawPath::Queued};
	/// The effect's id (0 for a DrawableSource's)
	uint32_t effect {0};
};
/// kind: the sprites (with the town belief sprites), or the mesh atoms (Creators/Mesh.h)
std::vector<Drawable> Collect(Creator::Kind kind = Creator::Kind::Sprite, const FrameInputs& inputs = LiveInputs());
/// Whether Collect(kind) gives an atom whose creator `accepts` takes, found without making the drawables: the running
/// effects' atoms (Effect::AnyCollected) and the DrawableSources' (the sprites' town belief is Collect's own: kind
/// Sprite collects in full)
[[nodiscard]] bool AnyCollected(Creator::Kind kind, bool (*accepts)(const Creator*), const FrameInputs& inputs = LiveInputs());
/// Collect(kind) with only the atoms whose creator `accepts` takes, made in the same order with the same values (not
/// for the sprites): for a caller that reads one creator's atoms
std::vector<Drawable> CollectOf(Creator::Kind kind, bool (*accepts)(const Creator*), const FrameInputs& inputs = LiveInputs());
/// Every chain collection of every running effect, for the ribbon pass (Creators/Chain.h, Graphics/RendererChain.cpp)
std::vector<Effect::DrawChain> CollectChains(const FrameInputs& inputs = LiveInputs());
/// Once a frame, as the frame's particles are collected for its draw: every chain joint the frame draws keeps on its chain
/// what the draw gives it (Effect::KeepDrawnJoints), for a save; nothing the game or the draw reads changes
void KeepDrawnJoints(const FrameInputs& inputs);
/// Other drawers of PSys-style sprites (the fire's FireGraphic, ECS/Fire; the gold scrolls' sparkles): Collect appends
/// what they give. A source is kept once, however often it is added
using DrawableSource = void (*)(std::vector<Drawable>& out);
void AddDrawableSource(DrawableSource source);
/// The golden showers of every drawn effect's atoms (Effect::CollectShowers), in the effects' order, onto the gold
/// scrolls' sparkle queue (ecs::script_highlight::QueueShower) before it drains: a Sorted effect's each at its own
/// place, the others' at the effect's origin, as one Z object. Nothing without a camera
void QueueShowers(const FrameInputs& inputs = LiveInputs());

/// One atom of a Sorted effect with the point of its own Z object: the renderer sorts it by zsort::Key(key, camera),
/// (x^2 + y^2) + z^2 of key - camera
struct SortedAtom
{
	glm::vec3 key;
	Effect::DrawAtom atom;
	uint32_t effect; ///< the effect's id (0: the town belief)
	float t;         ///< the effect's draw fraction (Drawable::t)
	/// Its place in the frame's walk of the Sorted effects, shared by every list (and SortedChain), so the renderer
	/// queues an effect's sprites, meshes, chains and shells in the order the walk meets them
	uint32_t walk {0};
	/// Its effect is drawn by its spell's draw (SetDrawnBySpell)
	bool bySpell {false};
};
/// One chain of a Sorted effect: its own Z object at the joint n / 2 (index (n - (n >> 31)) >> 1; only once the frame
/// has started and n != 0), drawn when the Z objects are drained
struct SortedChain
{
	glm::vec3 key;
	Effect::DrawChain chain;
	uint32_t effect;
	float t;
	uint32_t walk {0}; ///< its place in the frame's walk (SortedAtom::walk)
	bool bySpell {false}; ///< SortedAtom::bySpell
};
/// This frame's atoms of every Sorted effect, each list in effect order then the effect's own draw order
struct SortedFrame
{
	/// Kind::Sprite atoms (ParticleSpriteCreator, the town belief's symbols): key = the sprite's position, the atom's
	/// position raised by height x size x 0.5 with CentreAtBase. The town belief's ParticlePlayerSymbol: at its position
	std::vector<SortedAtom> sprites;
	/// Kind::Mesh atoms (3D objects, animated or textured, opaque or not, cut or not): key = the object's translation =
	/// the atom's position. The original's on-screen check is the renderer's test. Drawn as instances:
	/// RenderContext::particleAtoms
	std::vector<SortedAtom> meshes;
	/// MistCreator atoms: key = the mist's position = the atom's position (mist_atoms::Describe gives the MistDesc)
	std::vector<SortedAtom> mists;
	/// SurfRevol atoms: no Z object, drawn at once when the effect is drawn (whatever the draw path); the key is the
	/// atom's position, unused. Their vertices: surf_revol::Collect, matched by Surface::atom
	std::vector<SortedAtom> surfaces;
	/// The chain of each collection with two joints or more (Effect::DrawChain)
	std::vector<SortedChain> chains;
	/// The other drawn atoms (Kind::Point, light maps, the storm's carried objects...), in case a renderer wants them
	std::vector<SortedAtom> others;
	/// The atoms that lay a glowing shell over an object's model (Atom::objectGlow), whatever their creator: key = the
	/// atom's position, which the rule keeps where its object stands (particles::draw::AddShells)
	std::vector<SortedAtom> shells;
	/// The atoms drawn at once during the walk, the mesh pieces and the SurfRevol surfaces, whatever the draw path:
	/// in effect order ((inferred) g_Effects' order for the owner lists' own), then each effect's draw order; the
	/// sources' atoms (none of these kinds today) after the effects. The renderer draws them in this order, a piece by
	/// its tag in mesh_pieces' frame, a surface by Surface::atom
	std::vector<const Atom*> atOnce;
};
[[nodiscard]] SortedFrame CollectSorted(const FrameInputs& inputs = LiveInputs());

/// The list of a SortedFrame a Sorted effect's atom goes in, by its creator. The mesh pieces have no Z object and no
/// list of their own: they are only drawn at once (SortedFrame::atOnce)
enum class SortedList : uint8_t
{
	Sprites,
	Meshes,
	Mists,
	Surfaces,
	Others,
	AtOnceOnly,
};
[[nodiscard]] SortedList SortedListOf(Creator::Kind kind, bool mist, std::string_view className);
/// Whether an atom is drawn at once during the walk (SortedFrame::atOnce): the mesh pieces and the SurfRevol surfaces
[[nodiscard]] bool DrawnAtOnce(Creator::Kind kind, std::string_view className);

/// A Queued or Immediate effect: all of it drawn at once, its items in the effect's draw order (Effect::CollectOrdered:
/// sprites, meshes, mists, surfaces... of a collection, then its chain, then the child collections)
struct OrderedEffect
{
	uint32_t effect; ///< the effect's id (0 for a DrawableSource's, the fire)
	DrawPath path;
	/// The effect's origin: the key of its single Z object ((x^2 + y^2) + z^2), Queued only
	glm::vec3 origin;
	float t;
	/// item.chain >= 0: chains[item.chain], whose item.atom is its joint n / 2; else item.atom is the atom to draw (by
	/// its creator: Kind::Sprite, Kind::Mesh -> RenderContext::particleAtomIndex[item.atom.atom], MistCreator ->
	/// mist_atoms::Describe, SurfRevolCreator -> surf_revol::Surface::atom, the others not drawn)
	std::vector<Effect::OrderedItem> items;
	std::vector<Effect::DrawChain> chains;
	/// The effect is drawn by its spell's draw (SetDrawnBySpell)
	bool bySpell {false};
};
/// Every Queued effect (the seed graphic on a ball / icon, the containers) and the Queued DrawableSources (the fire),
/// one Z object each at its origin
[[nodiscard]] std::vector<OrderedEffect> CollectQueued(const FrameInputs& inputs = LiveInputs());
/// Every Immediate effect: the spell in the hand (at fraction 1), drawn inside the hand's Z object after the hand and
/// what it holds
[[nodiscard]] std::vector<OrderedEffect> HandEffects(const FrameInputs& inputs = LiveInputs());
} // namespace manager

} // namespace openblack::particles
