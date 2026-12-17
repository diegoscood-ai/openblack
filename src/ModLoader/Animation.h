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

#include <optional>
#include <span>
#include <vector>

#include "Preview.h"

// A mod's animated picture (an animated GIF, the critters' insects): its frames packed in one atlas, which the game
// draws a frame of at a time. Pure: frames in, the atlas out (the GIF's decoding is Preview.cpp's)
namespace mod_loader
{

/// The most frames an atlas holds across; more go on the next rows
inline constexpr uint32_t k_AnimationColumns = 8;
/// The most frames an animation may have
inline constexpr uint32_t k_MostAnimationFrames = 256;

/// An animation: its atlas (the frames left to right, `columns` across, then row by row, each frame where its number
/// puts it), one frame's size, the number of frames and each frame's delay in thousandths of a second
struct Animation
{
	Picture atlas;
	uint32_t frameWidth {0};
	uint32_t frameHeight {0};
	uint32_t columns {0};
	uint32_t frames {0};
	std::vector<uint32_t> delays;
};

/// The frames of a picture with no see-through pixel in its first frame given a see-through background: every pixel
/// of any frame of the first frame's top-left colour made see-through. A picture whose first frame has see-through
/// pixels of its own is left as it is. `frames` holds `count` frames of `width` by `height` RGBA pixels back to back
void KeyBackground(std::span<uint8_t> frames, uint32_t width, uint32_t height, uint32_t count);

/// The frames, as KeyBackground takes them, packed in an atlas k_AnimationColumns across at most (as many as there are
/// frames when fewer), with their delays; a delay of 0 or less taken as 100 ms, as browsers draw such GIFs
[[nodiscard]] Animation PackFrames(std::span<const uint8_t> frames, uint32_t width, uint32_t height,
                                   std::span<const int> delays);

/// A GIF file's animation: its frames as the GIF composes them, KeyBackground and PackFrames; nothing when the bytes
/// are not a GIF that decodes, it has more than k_MostAnimationFrames frames, or its atlas would have a side larger
/// than k_MostPreviewSide (decoded in Preview.cpp, with the PNGs)
[[nodiscard]] std::optional<Animation> DecodeGif(std::span<const uint8_t> bytes);

} // namespace mod_loader
