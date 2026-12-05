/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureFizzLook.h"

#include <cmath>

#include <algorithm>

namespace openblack::creature_fizz_look
{

namespace
{
constexpr uint8_t k_Gone = 255;
constexpr float k_ScrollAcrossPerSecond = 0.1f;
constexpr float k_ScrollDownPerSecond = 0.2f;
/// How far a creature fizzes out before its hair and its reflection are gone
constexpr float k_ExtrasGoneFizz = 0.2f;

float Slide(float at, float perSecond, float seconds)
{
	// Worked in double precision, as the game works it, before it is stored again
	return static_cast<float>(std::fmod(static_cast<double>(at) + static_cast<double>(perSecond) * seconds, 1.0));
}
} // namespace

uint8_t Level(float fizz)
{
	return static_cast<uint8_t>(static_cast<double>(std::clamp(fizz, 0.0f, 1.0f)) * 255.0);
}

bool Drawn(float fizz)
{
	return Level(fizz) != k_Gone;
}

bool Fizzing(float fizz)
{
	return fizz > 0.0f && Drawn(fizz);
}

bool IceDrawn(float /*fizz*/, float freeze)
{
	return freeze > 0.0f;
}

uint8_t StaticThreshold(uint8_t level)
{
	// The depth pass's alpha reference is the level, unchanged
	return level;
}

float BodyAlpha(uint8_t level)
{
	return static_cast<float>(k_Gone - level) / 255.0f;
}

glm::vec2 Scroll(glm::vec2 scroll, float seconds)
{
	return {Slide(scroll.x, k_ScrollAcrossPerSecond, seconds), Slide(scroll.y, k_ScrollDownPerSecond, seconds)};
}

bool HairShown(float fizz, float freeze)
{
	return fizz < k_ExtrasGoneFizz && freeze < k_ExtrasGoneFizz;
}

bool EyesFizz(float fizz, float freeze)
{
	return freeze == 0.0f && Fizzing(fizz);
}

bool SeamsBlended(float freeze)
{
	// frozen strictly above 0 turns them off; 0, below or not a number keeps them
	return !(0.0f < freeze);
}

bool BodyFrozenTinted(float fizz, float freeze)
{
	return 0.0f < freeze && fizz <= 0.0f;
}

bool EyeballTintedApart(float fizz, float freeze)
{
	// a frozen eye is drawn tinted whatever the fizz; it shares the body's row only while that row is tinted
	return 0.0f < freeze && !BodyFrozenTinted(fizz, freeze);
}

bool EyelidsWhite(float freeze)
{
	return freeze == 1.0f;
}

bool ReflectionShown(float fizz)
{
	return fizz < k_ExtrasGoneFizz;
}

} // namespace openblack::creature_fizz_look
