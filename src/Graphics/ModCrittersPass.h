/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cmath>
#include <cstdint>

#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "ModCritters.h"
#include "ModPlants.h"
#include "Mods/Nature/Movement.h"

// The mods' critters' pass (docs/wiki/sdk/critters.md): where each critter is this frame and the row it is drawn with,
// one instanced quad each (vs_critter.sc). Drawing only: placed by a hash of its cell and kind, never from the game's
// random streams, never saved or hashed, flown by the fireflies' own loops (fire_flies::DriftOffset). Pure rules: the
// land and the time come in as reads
namespace openblack::graphics::mod_critters_pass
{

/// A cell of the land is 10 m across
inline constexpr float k_CellSize = 10.0f;

/// Each critter's state kept by its key from frame to frame, in place: a frame takes the states of those it draws (made
/// the first time), and those of the ones it did not draw are let go at its end, so nothing is made again each frame
template <typename State>
class KeptStates
{
public:
	/// The state of `key`, seen in `frame` (made when it was not kept)
	State& Of(uint64_t key, uint64_t frame)
	{
		auto& entry = _states[key];
		entry.seen = frame;
		return entry.state;
	}
	/// The state of `key` as the last frame left it, none when it was not drawn then
	[[nodiscard]] const State* Find(uint64_t key) const
	{
		const auto found = _states.find(key);
		return found != _states.end() ? &found->second.state : nullptr;
	}
	/// The states not seen in `frame` let go
	void DropUnseen(uint64_t frame)
	{
		std::erase_if(_states, [frame](const auto& entry) { return entry.second.seen != frame; });
	}
	[[nodiscard]] size_t Size() const { return _states.size(); }

private:
	struct Entry
	{
		State state {};
		uint64_t seen {0};
	};
	std::unordered_map<uint64_t, Entry> _states;
};

/// What comes near the critters this frame (the hands and the living near the camera), filed once a frame in squares of
/// k_NearSquare metres, so that a critter tests only the things in the squares within its reach. A search gives the
/// first thing in the order they were filed in that meets it, the same one a walk of the whole list would give
inline constexpr float k_NearSquare = 4.0f;
class NearGrid
{
public:
	NearGrid() = default;
	explicit NearGrid(std::span<const glm::vec3> things) { File(things); }
	/// The things filed afresh, in their order (the lists kept from frame to frame); one whose place is not a number is
	/// kept in the list but filed in no square, so no search meets it
	void File(std::span<const glm::vec3> things);
	[[nodiscard]] std::span<const glm::vec3> Things() const { return _things; }
	/// The first thing, in the filed order, in the squares within `reach` of `place` along the ground for which
	/// `meets(thing)` holds (its own test of how near); none when no thing does
	template <typename Meets>
	[[nodiscard]] std::optional<glm::vec3> FirstWithin(glm::vec3 place, float reach, Meets&& meets) const
	{
		// a place or reach that is not a number meets nothing (and is never cast to a square)
		if (!std::isfinite(place.x) || !std::isfinite(place.z) || !std::isfinite(reach))
		{
			return std::nullopt;
		}
		const auto squareOf = [](float metres) { return static_cast<int32_t>(std::floor(metres / k_NearSquare)); };
		const int32_t lowX = squareOf(place.x - reach);
		const int32_t highX = squareOf(place.x + reach);
		const int32_t lowZ = squareOf(place.z - reach);
		const int32_t highZ = squareOf(place.z + reach);
		const auto squares = static_cast<uint64_t>(highX - lowX + 1) * static_cast<uint64_t>(highZ - lowZ + 1);
		// a reach wider than the things are many: the list walked as it is
		if (squares > _filed.size())
		{
			for (const auto& thing : _things)
			{
				if (std::isfinite(thing.x) && std::isfinite(thing.z) && meets(thing))
				{
					return thing;
				}
			}
			return std::nullopt;
		}
		auto best = static_cast<uint32_t>(_things.size());
		for (int32_t x = lowX; x <= highX; ++x)
		{
			for (int32_t z = lowZ; z <= highZ; ++z)
			{
				const uint64_t square = KeyOf(x, z);
				auto at = std::ranges::lower_bound(_filed, square, {}, &Filed::square);
				for (; at != _filed.end() && at->square == square && at->index < best; ++at)
				{
					if (meets(_things[at->index]))
					{
						best = at->index;
					}
				}
			}
		}
		return best < _things.size() ? std::optional(_things[best]) : std::nullopt;
	}

private:
	struct Filed
	{
		uint64_t square {0};
		uint32_t index {0};
	};
	[[nodiscard]] static uint64_t KeyOf(int32_t x, int32_t z)
	{
		return (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32U) | static_cast<uint64_t>(static_cast<uint32_t>(z));
	}
	std::vector<glm::vec3> _things;
	/// by square, then by index
	std::vector<Filed> _filed;
};
/// How far from the camera a kind is made: the Serapeum Library's one draw distance (its `distance`, the plants' own,
/// ModScriptsInterface::PlantsView) times the kind's share (its group's `<group>_distance`, 10 to 100%, by default
/// all of it, user 2026-12-15); a firefly's insect is drawn whole within this share of its reach and fades out to it
inline constexpr float k_FireflyWholeShare = 0.5f;
/// The draw distance the pass takes when none is given (the Serapeum Library's default)
inline constexpr float k_DefaultDrawDistance = 60.0f;
/// How far from the camera a kind is made at a draw distance (a firefly's: where its insect shows at all)
[[nodiscard]] float ReachOf(const mod_critters::CritterKind& kind, float drawDistance);
/// The most critters of one kind drawn in a frame
inline constexpr size_t k_MostOfAKind = 2000;

/// How a critter's quad faces (vs_critter.sc's i_data2.x)
enum class Facing : uint8_t
{
	Camera = 0,
	Upright = 1,
	Lying = 2,
	/// a butterfly: lying flat, its two halves wings hinged on its body along its flight, turned up by its row's angle:
	/// its GIF's frames' angles (mod_critters::Frames::wingAngles) on the GIF's own delays
	Wings = 3,
};
[[nodiscard]] Facing FacingOf(mod_critters::Kind kind);

/// How high over the land a kind's middle flies, in metres (0 for those on the ground)
[[nodiscard]] float HoverOf(mod_critters::Kind kind);

/// Whether a kind lives on a ground (one of the game's terrain materials, k_ModSdkGrounds' numbers): the meadows' and
/// forests' grounds for the flying ones and the grasshoppers, dry ground for the ants
[[nodiscard]] bool LivesOn(mod_critters::Kind kind, uint32_t material);
/// Whether a kind lives on a cell: by its words when it has some (mod_plants::WordsMatch on the cell's words), else by its
/// kind's grounds (LivesOn of the cell's material)
[[nodiscard]] bool LivesOnCell(const mod_critters::CritterKind& kind, std::optional<uint32_t> material,
                               mod_plants::MaterialWord words);

/// A number from 0 to 1 by a hash of a cell, a kind and a salt, the same on every machine
[[nodiscard]] float Hash01(int32_t x, int32_t z, uint32_t kind, uint32_t salt);

/// A critter's place and what it flies by: where it is at rest (a swarm's middle with no loop), its size, its turn (0
/// to 1), its animation's phase (0 to 1 of a loop) and its loops' speeds and phases (as a firefly's, by the hash)
struct Spot
{
	glm::vec3 place {0.0f};
	float size {1.0f};
	float turn {0.0f};
	float phase {0.0f};
	float speedA {1.0f};
	float speedB {1.0f};
	std::array<float, 6> phases {};
	/// the land's slope under it along x and z (a lying one's)
	glm::vec2 slope {0.0f};
	/// its share of its size (a firefly's by its distance)
	float share {1.0f};
	/// which spot of its kind it is, the same every frame (its cell and number; a firefly's its number)
	uint64_t key {0};
	/// its share of its kind's loops (a moth at a light flies tighter ones)
	float loopShare {1.0f};
	/// a grasshopper's frame and whether it faces the other way (its jump, StepWalker), else its animation's by the time
	std::optional<uint32_t> frame;
	bool mirrored {false};
	/// a butterfly's other flowers it flies to from its own (where each is from it), and how many (StepButterfly)
	std::array<glm::vec3, 3> stops {};
	uint8_t stopCount {0};
	/// a butterfly's own flight this frame (StepButterfly): where it is drawn and its heading (radians, the picture's
	/// top along it), and whether it rests on a flower (its wings slow)
	std::optional<float> heading;
	bool resting {false};
};

/// A butterfly's flowers (user, 2026-12-16): its own and 2 or 3 other 3D flowers within this many metres of it
inline constexpr float k_WanderReach = 15.0f;
/// A butterfly's flight (user, 2026-12-16: a simple routine): it rests on a flower 2 to 6 s, its wings slow, turning
/// a little now and then; flies to the next flower (one of its stops, sometimes home) at a steady speed, its heading
/// turning at most k_ButterflyTurn a second, bobbing and weaving gently, rising mid-flight and slowing over its last
/// metre onto the flower; and flees what comes near, faster, for k_ButterflyFleeSeconds, then flies home. Its place and
/// heading run on from frame to frame, by the game's time and the hash alone
inline constexpr float k_ButterflySpeed = 2.0f;
inline constexpr float k_ButterflyFleeSpeed = 4.0f;
inline constexpr float k_ButterflyTurn = 1.83f;
inline constexpr float k_ButterflyFleeSeconds = 2.5f;
inline constexpr float k_ButterflyBob = 0.3f;
inline constexpr float k_ButterflyRise = 0.8f;
struct Butterfly
{
	enum class Phase : uint8_t
	{
		Rest,
		Fly,
		Flee,
	};
	bool made {false};
	Phase phase {Phase::Rest};
	glm::vec3 place {0.0f};
	float heading {0.0f};
	/// the rest's or the flight away's time left, the flight's time so far
	float timer {0.0f};
	float flown {0.0f};
	/// the flower it flies to (0 its own, then its stops), where its leg began, and how many legs it has flown
	uint8_t target {0};
	glm::vec3 from {0.0f};
	uint32_t legs {0};
};
/// Where a butterfly flies to: its own flower (0) or one of its stops, where it rests (at its hover height)
[[nodiscard]] glm::vec3 ButterflyTarget(const Spot& spot, uint8_t target);
/// One step of a butterfly's flight, `seconds` of the game's time (0 paused), what comes near it (the hand and the
/// living), its kind's number for the hash; the spot then drawn at its place and heading
/// A butterfly kind's own numbers for its routine (its movement's speed and rest), the routine's own by default
inline constexpr float k_ButterflyRestLeast = 2.0f;
inline constexpr float k_ButterflyRestSpread = 4.0f;
struct ButterflyNumbers
{
	float speed {k_ButterflySpeed};
	float restLeast {k_ButterflyRestLeast};
	float restSpread {k_ButterflyRestSpread};
};
/// A kind's butterfly numbers from its movement: its speed's middle, its rest's least and spread, each its own when left out
[[nodiscard]] ButterflyNumbers ButterflyNumbersOf(const mod_critters::Movement& movement);
void StepButterfly(Butterfly& butterfly, Spot& spot, float seconds, const NearGrid& near, uint32_t kindNumber,
                   const ButterflyNumbers& numbers = {});

/// The stops of the butterflies at the flowers: for each, 2 or 3 of the other flowers within k_WanderReach of its own,
/// picked by a hash of the flowers' places (so the same whatever the list's order)
void PickStops(std::vector<Spot>& spots, std::span<const glm::vec3> flowers, uint32_t kindNumber,
               class SpotCache* cache = nullptr);

/// The critters' spots on the ground kept by their cell (a kind's cell, or a tree's foot), made once as the cell comes
/// within reach (what the land, its grounds and its footprints give there), so a frame only takes those within reach
/// and animates them; let go for another land or kinds (the token), where a footprint changed (DropIn), and far from
/// the camera as they grow many
class SpotCache
{
public:
	/// A cell's spots, made by `make` the first time it is asked for (each its spot, or none where the land gives none);
	/// `make` is called only then, and nothing is made of it when the cell is kept
	template <typename Make>
	const std::vector<std::optional<Spot>>& Of(uint64_t key, glm::vec2 corner, Make&& make)
	{
		auto found = _cells.find(key);
		if (found == _cells.end())
		{
			++_made;
			found = _cells.emplace(key, Cell {.corner = corner, .spots = make()}).first;
		}
		return found->second.spots;
	}
	/// All let go when the token (the land and the kinds) is not the last one's
	void Begin(uint64_t token);
	/// The cells whose ground (10 m from their corner) meets the box let go
	void DropIn(glm::vec2 low, glm::vec2 high);
	/// The cells farther than `reach` from `eye` let go once more than `most` are kept
	void Trim(glm::vec2 eye, float reach, size_t most);
	[[nodiscard]] size_t Size() const { return _cells.size(); }
	/// A butterfly's flowers kept by its spot's key (PickStops: picked once, as it first comes), none before
	struct Stops
	{
		std::array<glm::vec3, 3> stops {};
		uint8_t count {0};
	};
	[[nodiscard]] const Stops* StopsOf(uint64_t key) const;
	void KeepStops(uint64_t key, const Stops& stops);
	/// How many cells were made so far, never counted back
	[[nodiscard]] uint64_t Made() const { return _made; }

private:
	struct Cell
	{
		glm::vec2 corner {0.0f};
		std::vector<std::optional<Spot>> spots;
	};
	std::unordered_map<uint64_t, Cell> _cells;
	std::unordered_map<uint64_t, Stops> _stops;
	uint64_t _token {0};
	uint64_t _made {0};
};

/// What the pass reads of the land: its height at a place (none off the land or over water), the terrain material of
/// a cell (k_ModSdkGrounds' numbers; none off the land)
struct Land
{
	std::function<std::optional<float>(glm::vec2)> heightAt;
	std::function<std::optional<uint32_t>(glm::ivec2)> materialAt;
	/// a cell's land words as the plants read them most (mod_plants::WordsDrawnMost), for the kinds that live by words;
	/// left empty, none
	std::function<mod_plants::MaterialWord(glm::ivec2)> wordsAt;
	/// whether the sea is near a cell (the plants' map, mod_plants::SeaNearMapOf): where the crabs live
	std::function<bool(glm::ivec2)> seaNear;
	/// whether a place is on a footprint (a building's, a field's, a print's), or with the flag on a bank too: no
	/// critter on the ground is there (the crabs keep off the footprints only)
	std::function<bool(glm::vec2, bool)> onFootprint;
	/// where the spots on the ground are kept by their cell (none: made again each call)
	SpotCache* cache {nullptr};
};

/// What the pass reads of the frame: the camera's place, the seconds of game time the critters have counted, the
/// day's and the night's shares of the sky (1 by day and 0 at night, and the other way), and where the game's awake
/// fireflies were last drawn
struct Inputs
{
	glm::vec3 eye {0.0f};
	/// the Serapeum Library's draw distance (metres), which every reach of the pass is a share of
	float drawDistance {k_DefaultDrawDistance};
	/// the share of the critters made, the plants' frame-rate share (mod_plants_pass::NextAutoShare): fewer at the
	/// cells and the flowers while the frames run over their target
	float thin {1.0f};
	float seconds {0.0f};
	float dayShare {1.0f};
	float nightShare {0.0f};
	std::span<const glm::vec3> fireflies;
	/// the feet of the 3D flowers the plants' pass drew this frame (the bees gather at them), and the night lights'
	/// flames (the moths gather at them)
	std::span<const glm::vec3> flowers;
	std::span<const glm::vec3> lights;
};

/// The share of its size a kind is drawn at by the time of day: its time's share, or 1 for one that always shows
[[nodiscard]] float TimeShare(const mod_critters::CritterKind& kind, const Inputs& inputs);

/// The most butterflies in a plant cell (10 m), and within reach, the nearest kept (user, 2026-12-16: hundreds and
/// thousands were too many)
inline constexpr size_t k_MostButterfliesACell = 2;
inline constexpr size_t k_MostButterflies = 150;
/// The butterflies kept of their spots: the nearest the camera first, at most k_MostButterfliesACell in a cell and
/// k_MostButterflies in all
void KeepNearestButterflies(std::vector<Spot>& spots, glm::vec3 eye);

/// A moth at a light flies loops this share of its kind's
inline constexpr float k_LightLoopShare = 0.4f;

/// A kind's spots this frame: a firefly's at each firefly the game drew within its reach, sized by its distance; the bees'
/// at the 3D flowers within their reach when there are any (a flower's swarm by its place's hash, its density's
/// hundredth of the flowers), else as the other kinds'; the moths' also at each night light within reach; any
/// other's in the cells within its reach of the camera on a ground it lives on, its density in a hundred cells by the
/// cell's hash, at most k_MostOfAKind
/// (into `spots`, made empty first, its room kept)
void SpotsOf(const mod_critters::CritterKind& kind, uint32_t kindNumber, const Inputs& inputs, const Land& land,
             std::vector<Spot>& spots);
[[nodiscard]] std::vector<Spot> SpotsOf(const mod_critters::CritterKind& kind, uint32_t kindNumber, const Inputs& inputs,
                                        const Land& land);

/// A spot's row (vs_critter.sc's i_data0 to i_data3): a flying one at its place plus the fireflies' loops times its
/// kind's loop, its animation's frame by the game time and its phase, a grasshopper at rest on its first frame
using Row = std::array<glm::vec4, 4>;
[[nodiscard]] Row RowOf(const mod_critters::CritterKind& kind, const Spot& spot, const Inputs& inputs);

/// A grasshopper jumps when something comes within this of it (the hand's point on the land, a villager, an animal,
/// the creature), at least this long after it last landed, its GIF played at twice its own speed (user, 2026-12-15),
/// along the camera's right or left away from what came, and lands this share of its quad's width further on
inline constexpr float k_JumpTrigger = 3.0f;
inline constexpr float k_JumpRest = 2.0f;
inline constexpr float k_JumpSpeed = 2.0f;
inline constexpr float k_JumpReach = 0.82f;

/// A butterfly or a crab flees when something comes within this of it (the hand's point on the land, a villager, an
/// animal, the creature)
inline constexpr float k_FleeTrigger = 4.0f;

/// A critter moved by a movement routine (Mods/Nature/Movement.h), kept while it is near the camera: its swimmer and the
/// point it swims about (swim), and the count of its stream's draws, so it goes on from frame to frame by the game's
/// time and its stream alone
struct Mover
{
	bool made {false};
	ecs::components::Fish swimmer {};
	glm::vec3 point {0.0f};
	float timer {0.0f};
	float clock {0.0f};
	uint32_t draws {0};
	/// a walker (walk), whether its walk is a run from something (a grasshopper's jump), the seconds it stays hidden (a
	/// crab buried), how long its run has gone, and how long since it last landed (a grasshopper's)
	mod_critters::movement::Walker walker {};
	bool running {false};
	float hidden {0.0f};
	float ran {0.0f};
	float landed {k_JumpRest};
};
/// A swimmer's numbers from its kind's movement: its speeds (0.5 to 1.5 m/s, the fish's), how far its point wanders
/// (3 m) and how near a scare it flees (k_FleeTrigger), each its movement's when given, and a bob of 0.3 m
[[nodiscard]] mod_critters::movement::SwimRoutine SwimRoutineOf(const mod_critters::Movement& movement);
inline constexpr float k_SwimReach = 3.0f;
/// A critter's stream: its kind's mod, the land, its spot's key and its kind's number
[[nodiscard]] mod_critters::movement::StreamKey StreamKeyOf(const mod_critters::CritterKind& kind, uint64_t land,
                                                            uint64_t spotKey, uint32_t kindNumber);
/// One step of a swimmer of `seconds` (0 paused: nothing moves): its point wanders about its home (the spot's place
/// as made) by the shoals' rule, what comes near scares it away as a splash scares a fish, and it swims the fish's own
/// step towards its point; the spot is then drawn where it swims, bobbing
void StepSwimmer(Mover& mover, const mod_critters::CritterKind& kind, Spot& spot, float seconds, const NearGrid& near,
                 const mod_critters::movement::StreamKey& key);
/// How long a grasshopper's jump lasts: its GIF's length at k_JumpSpeed
[[nodiscard]] float JumpSeconds(const mod_critters::Frames& frames);
/// A walker's numbers from its kind's movement: its speed, how far a walk goes (`reach`, a quarter to all of it) and its
/// pause (`rest`), each its movement's when given, and whether it walks sideways
[[nodiscard]] mod_critters::movement::WalkRoutine WalkRoutineOf(const mod_critters::Movement& movement);
/// One step of a walker of `seconds` (0 paused: nothing moves): a pause, then a walk where `allowed` lets it go; what
/// comes near makes it run off (k_RunSpeed, k_RunReach) away from it, and a crab hides when its run ends (k_CrabBuried),
/// then comes up near by its stream; the spot is drawn where it walks, on the land (`heightAt`), facing its way (across
/// it for a sideways walker, mirrored when that goes to the camera's left)
void StepWalker(Mover& mover, const mod_critters::CritterKind& kind, Spot& spot, float seconds, const NearGrid& near,
                glm::vec2 cameraRight, const std::function<std::optional<float>(glm::vec2)>& heightAt,
                const std::function<bool(glm::vec2)>& allowed, const mod_critters::movement::StreamKey& key);

/// A crab hides this long after it has run from something (user, 2026-12-15: it buries itself), then comes up within
/// this of where it hid
inline constexpr float k_CrabBuried = 8.0f;
inline constexpr float k_CrabComeUp = 6.0f;
/// A walker runs from what comes near at this speed, this far
inline constexpr float k_RunSpeed = 3.0f;
inline constexpr float k_RunReach = 2.0f;

} // namespace openblack::graphics::mod_critters_pass
