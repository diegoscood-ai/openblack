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

#include <bitset>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The mods' critters (docs/wiki/sdk/critters.md): insects drawn over the land from animated GIFs, drawing only. Their
// kinds as the game keeps them, and the pure rules of their frames. No game state is read or written here
struct ModSdkCritterMovement;

namespace openblack::mod_critters
{

/// What a critter is
enum class Kind : uint8_t
{
	Bees,
	Flies,
	Moths,
	Ants,
	Grasshopper,
	Firefly,
	Butterflies,
	Crabs,
};

/// When a critter shows
enum class When : uint8_t
{
	Always,
	Day,
	Night,
};

/// A critter's animation as the texture cache holds it: its atlas `<mod>:<animation>`, a frame's size in pixels, the
/// frames across the atlas and its rows, and each frame's delay in thousandths of a second
struct Frames
{
	std::string texture;
	uint32_t frameWidth {0};
	uint32_t frameHeight {0};
	uint32_t columns {1};
	uint32_t rows {1};
	std::vector<uint32_t> delays;
	/// the frame whose seen pixels span the widest (a butterfly's wings most open: the frame its two hinged wings take)
	uint32_t widest {0};
	/// the body's width in pixels, flat between the wings: the narrowest frame's core, its columns at least half as
	/// seen as its most seen one (a butterfly's about none, a firefly's glowing abdomen wide)
	uint32_t bodyWidth {0};
	/// each frame's wings' angle over flat (radians), as a top view draws the flap foreshortened: acos of its seen
	/// width less the body's over the widest's less the body's (the hinged wings take them in turn, on the GIF's own
	/// delays)
	std::vector<float> wingAngles;
};
/// Each frame's seen width in pixels: the columns from the first to the last that hold a pixel at least half seen
/// (`rgba` the atlas, width by height)
[[nodiscard]] std::vector<uint32_t> SeenWidthsOf(const Frames& frames, std::span<const uint8_t> rgba, uint32_t width,
                                                 uint32_t height);
/// The body's width in the narrowest frame (by `widths`): its columns' seen pixels counted, the span of those at least
/// half as seen as its most seen column
[[nodiscard]] uint32_t BodyWidthOf(const Frames& frames, std::span<const uint8_t> rgba, uint32_t width, uint32_t height,
                                   std::span<const uint32_t> widths);
/// The frames' widest (`widest`) and each frame's wings' angle (`wingAngles`) from their seen widths and the body's
void ReadWings(Frames& frames, std::span<const uint32_t> widths, uint32_t bodyWidth = 0);

/// The routine a critter kind moves by (sdk.define.critter's `movement.routine`): its kind's own, or a movement routine
/// of Mods/Nature/Movement.h
enum class Routine : uint8_t
{
	Own,
	Swim,
	Hover,
	Walk,
};
/// A kind's movement numbers as its mod gave them, each none for its kind's own: speed (metres a second), its loops' size
/// (a share of the fireflies'), rest (seconds), how far it goes from its place and how near a scare it flees (metres),
/// and whether it faces across its way
struct Movement
{
	Routine routine {Routine::Own};
	std::optional<float> speedLeast;
	std::optional<float> speedMost;
	std::optional<float> loop;
	std::optional<float> restLeast;
	std::optional<float> restMost;
	std::optional<float> reach;
	std::optional<float> flee;
	std::optional<bool> sideways;
};

/// A critter kind as its mod defined it (sdk.define.critter), its sizes in metres and its density in a hundred cells
struct CritterKind
{
	std::string mod;
	std::string name;
	std::string animation;
	Kind kind {Kind::Flies};
	std::string colour;
	float density {0.0f};
	float sizeLeast {0.0f};
	float sizeMost {0.0f};
	/// its loops' size, a share of the fireflies'
	float loop {1.0f};
	When when {When::Day};
	std::string group;
	/// its share of the Serapeum Library's draw distance (its group's `<group>_distance`, percent, 10 to 100)
	float distanceShare {1.0f};
	Frames frames;
	/// the land words it lives on (`words`; k_ModSdkBiomeWords' and k_ModSdkGroundWords' indices), each set none for any;
	/// with none at all, its kind's own grounds
	std::bitset<16> wordBiomes;
	std::bitset<16> wordGrounds;
	/// its movement (`movement`)
	Movement movement;

	/// It lives by its words
	[[nodiscard]] bool ByWords() const noexcept { return wordBiomes.any() || wordGrounds.any(); }
};

/// A kind's words and movement as its mod gave them (ModSdkCritterMovement: word bits, thousandths, -1 for its own), set
/// on it
void ApplyMovement(CritterKind& kind, const ModSdkCritterMovement& movement);

/// A kind from what its mod gave (ModLoaderCritterFn's), its sizes and loop from thousandths; nothing, with why in
/// `error`, for a kind or a time the game does not know
[[nodiscard]] std::optional<CritterKind> MakeKind(std::string_view mod, std::string_view name, std::string_view animation,
                                                  std::string_view kind, std::string_view colour, int64_t density,
                                                  int64_t sizeLeast, int64_t sizeMost, int64_t loop, int when,
                                                  std::string_view group, std::string& error);

/// The frame an animation shows `seconds` of game time after its start (to the nearest thousandth), its delays looped:
/// 0 when it has none
[[nodiscard]] uint32_t FrameAt(std::span<const uint32_t> delays, float seconds);

/// Where a frame lies in its atlas, as texture coordinates: its left, top, width and height (0 to 1)
struct FrameBox
{
	float u {0.0f};
	float v {0.0f};
	float width {1.0f};
	float height {1.0f};
};
[[nodiscard]] FrameBox BoxOf(const Frames& frames, uint32_t frame);

} // namespace openblack::mod_critters
