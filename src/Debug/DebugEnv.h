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
#include <cstdlib>

#include <optional>
#include <string>

// The debug trace switches that several files read: each is on while its OPENBLACK_*_TRACE environment variable is
// set, whatever its value. Read on every call; a caller that keeps the answer keeps it itself.

namespace openblack::debug_env
{

/// An environment variable read once, when it is made: a hook that runs every turn keeps one in a static instead of
/// searching the environment each time (nothing changes an OPENBLACK_* variable while the game runs). It keeps a copy
/// of the value, because getenv's pointer may not outlive a later change of the environment
class Variable
{
public:
	explicit Variable(const char* name)
	{
		if (const char* value = std::getenv(name); value != nullptr)
		{
			_value = value;
		}
	}
	/// The value as getenv gave it, or nullptr when the variable was not set
	[[nodiscard]] const char* Get() const { return _value ? _value->c_str() : nullptr; }

private:
	std::optional<std::string> _value;
};

/// OPENBLACK_ANIM_TRACE: the traces of the animation sound and effect cues
[[nodiscard]] inline bool AnimTrace()
{
	return std::getenv("OPENBLACK_ANIM_TRACE") != nullptr;
}

/// OPENBLACK_CREATURE_CLIP_TRACE: one line each time a creature's body action is replaced by another or ends, with how
/// far through its animation it was
[[nodiscard]] inline bool CreatureClipTrace()
{
	return std::getenv("OPENBLACK_CREATURE_CLIP_TRACE") != nullptr;
}

/// OPENBLACK_CREATURE_LOOK_TRACE: every 10 turns, where each creature's head looks (the point, or none for straight
/// ahead) and the head's turn and tilt it has come to, in degrees
[[nodiscard]] inline bool CreatureLookTrace()
{
	return std::getenv("OPENBLACK_CREATURE_LOOK_TRACE") != nullptr;
}

/// OPENBLACK_TOWN_ATTACK_TRACE: each attack a town keeps, its aggressor, aggression, burn, crush and hit
[[nodiscard]] inline bool TownAttackTrace()
{
	return std::getenv("OPENBLACK_TOWN_ATTACK_TRACE") != nullptr;
}

/// OPENBLACK_ANIMAL_TRACE: the traces of the animals' AI, lairs and wall hugging
[[nodiscard]] inline bool AnimalTrace()
{
	return std::getenv("OPENBLACK_ANIMAL_TRACE") != nullptr;
}

/// OPENBLACK_CREATURE_STEP_TRACE: a creature's agenda as its mind thinks each turn: every change of its step, and every
/// turn of a step done with its hands, with the hands' state and whether the body is busy or moving; and, on each change,
/// where its mind turn stops before its agenda (held, fighting, knocked out, passing out, paused, following the leash)
/// or that it thinks
[[nodiscard]] inline bool CreatureStepTrace()
{
	return std::getenv("OPENBLACK_CREATURE_STEP_TRACE") != nullptr;
}

/// OPENBLACK_CREATURE_ROUTE_TRACE: each route search of a creature's walk that ends with no route: where from and to,
/// whether it was given up or failed, the best plan's state, the worst cost it turned down and the plans that ran (a
/// readout, off by default)
[[nodiscard]] inline bool CreatureRouteTrace()
{
	return std::getenv("OPENBLACK_CREATURE_ROUTE_TRACE") != nullptr;
}

/// OPENBLACK_CREATURE_ROUTE_DUMP=<folder>: each route search of a creature's walk that ends with no route writes the
/// obstacles its follower holds then, with its start, destination, margin and longest route, to a numbered CSV file in
/// the folder (a readout, off by default); null when unset
[[nodiscard]] inline const char* CreatureRouteDumpFolder()
{
	const char* folder = std::getenv("OPENBLACK_CREATURE_ROUTE_DUMP");
	return folder != nullptr && *folder != '\0' ? folder : nullptr;
}

/// OPENBLACK_CREATURE_ROUTE_DUMP_ALL: with OPENBLACK_CREATURE_ROUTE_DUMP, every route search of a creature's walk that
/// ends is dumped, a found one with its route's stretches too (a readout, off by default)
[[nodiscard]] inline bool CreatureRouteDumpAll()
{
	return std::getenv("OPENBLACK_CREATURE_ROUTE_DUMP_ALL") != nullptr;
}

/// OPENBLACK_FIGHT_STAGE_TRACE: each fighter's fight stage, its fighter's state, its turn to face's phase, its heading,
/// where it stands and its set-up look (0 about, 1 the other, 2 its partner), every turn its stage and its duel run (a
/// readout, off by default)
[[nodiscard]] inline bool FightStageTrace()
{
	return std::getenv("OPENBLACK_FIGHT_STAGE_TRACE") != nullptr;
}

/// OPENBLACK_INTERFACE_CREATURE_TRACE: the first frames the interface shows a creature over itself (the statistics
/// box's creatures, the tattoo editor's body): the primitives submitted to its view, the last one's state, the view's
/// place on the window
[[nodiscard]] inline bool InterfaceCreatureTrace()
{
	return std::getenv("OPENBLACK_INTERFACE_CREATURE_TRACE") != nullptr;
}

/// OPENBLACK_TATTOO_BODY_DEPTH_ALWAYS: the tattoo editor's body drawn with no depth test, over whatever the dialog's space
/// holds (a test of whether its depth hides it)
[[nodiscard]] inline bool TattooBodyDepthAlways()
{
	return std::getenv("OPENBLACK_TATTOO_BODY_DEPTH_ALWAYS") != nullptr;
}

/// OPENBLACK_VORTEX_TRACE: each vortex made, and each change in whether its effects over the land are stepped
[[nodiscard]] inline bool VortexTrace()
{
	return std::getenv("OPENBLACK_VORTEX_TRACE") != nullptr;
}

/// OPENBLACK_ATMOS_TRACE: the traces of the atmosphere sound banks
[[nodiscard]] inline bool AtmosTrace()
{
	return std::getenv("OPENBLACK_ATMOS_TRACE") != nullptr;
}

/// OPENBLACK_AUDIO_TRACE: the traces of the audio engine and its banks
[[nodiscard]] inline bool AudioTrace()
{
	return std::getenv("OPENBLACK_AUDIO_TRACE") != nullptr;
}

/// OPENBLACK_GESTURE_TRACE: the traces of the gestures
[[nodiscard]] inline bool GestureTrace()
{
	return std::getenv("OPENBLACK_GESTURE_TRACE") != nullptr;
}

/// OPENBLACK_CREATURE_DANCE_TRACE: one line for each villager of a creature's dance that walks to its place from
/// where a walk to the dance ends (a readout, off by default)
[[nodiscard]] inline bool CreatureDanceTrace()
{
	return std::getenv("OPENBLACK_CREATURE_DANCE_TRACE") != nullptr;
}

/// OPENBLACK_GUIDANCE_TRACE: the traces of the guidance voices
[[nodiscard]] inline bool GuidanceTrace()
{
	return std::getenv("OPENBLACK_GUIDANCE_TRACE") != nullptr;
}

/// OPENBLACK_HAND_GLOW_DEPTH_ALWAYS: the held miracle's glow passes every depth (EngineConfig::handGlowDepthAlways), for
/// a run that cannot reach the debug menu
[[nodiscard]] inline bool HandGlowDepthAlways()
{
	return std::getenv("OPENBLACK_HAND_GLOW_DEPTH_ALWAYS") != nullptr;
}

/// OPENBLACK_HAND_GLOW_OFF: the held miracle's glow is not drawn (EngineConfig::drawHandGlow off), for a run that
/// cannot reach the debug menu
[[nodiscard]] inline bool HandGlowOff()
{
	return std::getenv("OPENBLACK_HAND_GLOW_OFF") != nullptr;
}

/// OPENBLACK_FOLLOW_CAMERA_TRACE: the creature follow's place against the camera fence, once a second
[[nodiscard]] inline bool FollowCameraTrace()
{
	return std::getenv("OPENBLACK_FOLLOW_CAMERA_TRACE") != nullptr;
}

/// OPENBLACK_TILED_LAND=<n> (debug mode only, 2 to 4): every land loaded from a file is laid n x n times
/// (tiled_land::Tiled), a land of n x 32 blocks a side for timing the engine; 1 (the land as it is) otherwise. Never a
/// reference, never in a check's run
[[nodiscard]] inline uint16_t TiledLandCopies(bool debugMode)
{
	const char* value = std::getenv("OPENBLACK_TILED_LAND");
	if (!debugMode || value == nullptr || value[0] < '2' || value[0] > '4' || value[1] != '\0')
	{
		return 1;
	}
	return static_cast<uint16_t>(value[0] - '0');
}

/// OPENBLACK_HAND_TRACE: the traces of the hand
[[nodiscard]] inline bool HandTrace()
{
	return std::getenv("OPENBLACK_HAND_TRACE") != nullptr;
}

/// OPENBLACK_MUSIC_TRACE: the traces of the music
[[nodiscard]] inline bool MusicTrace()
{
	return std::getenv("OPENBLACK_MUSIC_TRACE") != nullptr;
}

/// OPENBLACK_PHYSICS_TRACE: the traces of the physics objects
[[nodiscard]] inline bool PhysicsTrace()
{
	return std::getenv("OPENBLACK_PHYSICS_TRACE") != nullptr;
}

/// OPENBLACK_VIRTUAL_INFLUENCE_TRACE: once a second while the hand is out of its player's influence, what its draw of
/// the virtual influence finds (the hand's draw, the strength, the last place in) and whether it showed anything
[[nodiscard]] inline bool VirtualInfluenceTrace()
{
	return std::getenv("OPENBLACK_VIRTUAL_INFLUENCE_TRACE") != nullptr;
}

/// OPENBLACK_PSYS_SOUND_TRACE: the traces of the particle effects' sounds
[[nodiscard]] inline bool ParticleSoundTrace()
{
	return std::getenv("OPENBLACK_PSYS_SOUND_TRACE") != nullptr;
}

/// OPENBLACK_PSYS_HEIGHT_TRACE: each particle atom the first time a height rule holds it: its effect, group, world height
/// and the land's height under it
[[nodiscard]] inline bool ParticleHeightTrace()
{
	return std::getenv("OPENBLACK_PSYS_HEIGHT_TRACE") != nullptr;
}

/// OPENBLACK_SHADOW_TRACE: the traces of the shadows
[[nodiscard]] inline bool ShadowTrace()
{
	return std::getenv("OPENBLACK_SHADOW_TRACE") != nullptr;
}

/// OPENBLACK_SPELL_TRACE: the traces of the spells
[[nodiscard]] inline bool SpellTrace()
{
	return std::getenv("OPENBLACK_SPELL_TRACE") != nullptr;
}

/// OPENBLACK_TELEPORT_TRACE: the traces of the teleport
[[nodiscard]] inline bool TeleportTrace()
{
	return std::getenv("OPENBLACK_TELEPORT_TRACE") != nullptr;
}

/// OPENBLACK_TEXT_TRACE: the traces of the help texts
[[nodiscard]] inline bool TextTrace()
{
	return std::getenv("OPENBLACK_TEXT_TRACE") != nullptr;
}

/// OPENBLACK_TOWN_TRACE: the traces of the towns
[[nodiscard]] inline bool TownTrace()
{
	return std::getenv("OPENBLACK_TOWN_TRACE") != nullptr;
}

/// OPENBLACK_VILLAGER_DEATH_CAUSE: one line for each villager killed by an effect (a blow, a crush, a spell) or landing
/// dead from a throw, with the thing that did it
[[nodiscard]] inline bool VillagerDeathCause()
{
	return std::getenv("OPENBLACK_VILLAGER_DEATH_CAUSE") != nullptr;
}

/// OPENBLACK_WEATHER_TRACE: the traces of the weather
[[nodiscard]] inline bool WeatherTrace()
{
	return std::getenv("OPENBLACK_WEATHER_TRACE") != nullptr;
}

/// OPENBLACK_SWEEP_TRACE: one line every frame with the input frame (the one an input recording's steps count), the
/// cursor's pixel in the window and the object the hand's tooltips take as under it, so that a sweep of the pointer
/// ties the frame, the pixel and the object together
[[nodiscard]] inline bool SweepTrace()
{
	return std::getenv("OPENBLACK_SWEEP_TRACE") != nullptr;
}

/// The sweep trace's line: "Sweep: frame F cursor (X, Y) under O"
[[nodiscard]] inline std::string SweepLine(uint32_t frame, int32_t x, int32_t y, uint32_t object)
{
	return "Sweep: frame " + std::to_string(frame) + " cursor (" + std::to_string(x) + ", " + std::to_string(y) + ") under " +
	       std::to_string(object);
}

} // namespace openblack::debug_env
