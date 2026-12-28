/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <array>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Windowing/WindowingInterface.h"

namespace openblack
{

enum class GraphicsBackend : uint8_t
{
	Noop,
	Direct3D12,
	Metal,
	Vulkan,
};

/// Backend names accepted on the command line; each name appears once
inline constexpr std::array<std::pair<std::string_view, GraphicsBackend>, 4> k_GraphicsBackendStringLookup {{
    {"Noop", GraphicsBackend::Noop},
    {"Direct3D12", GraphicsBackend::Direct3D12},
    {"Metal", GraphicsBackend::Metal},
    {"Vulkan", GraphicsBackend::Vulkan},
}};

/// The mind file LOAD_MY_CREATURE reads in Scripts/CreatureMind when nothing else is given: the creature of the
/// game folder's first profile, so that every run loads the same one
inline constexpr std::string_view k_DefaultProfileCreatureFile = "C4ba71b36.erc";

struct EngineConfig
{
	bool wireframe {false};
	/// The game's villager names display, which the Show Villager Names key turns on and off (Gui/VillagerLabels.h)
	bool showVillagerNames {false};
	/// The game's switch for every villager's details, which the Show Villager Details key turns on and off when the hand
	/// is over no living thing (Gui/VillagerLabels.h)
	bool showVillagerDetails {false};
	/// The debug overlay over every villager (Game > Villagers > Overlay), with its states and debug lines
	bool showVillagerOverlay {false};
	bool debugVillagerNames {false};
	bool debugVillagerStates {false};

	/// The Creature Cave's ImGui screen of the creature's facts and lessons, a debugging aid shown only when asked for
	bool showCreatureCaveScreen {false};

	bool viewDetailOverlay {false};
	/// Debug mode (--debug): openblack's own debug bar, menus, windows and readouts are drawn; without it the game plays
	/// as the original, with only the chosen differences (CLAUDE.md, Testing; Debug/FrameCounter.h)
	bool debugMode {false};
	/// The frames per second and the time of a frame in the screen's top-right corner while playing in debug mode (the
	/// View > Overlays switch, on); never drawn in a run of the checks (checkRun)
	bool showFrameCounter {true};
	/// A run of the checks rather than a person playing (Debug/FrameCounter.h), found once at start-up
	bool checkRun {false};
	/// The frame cap of normal play (60 frames a second, Common/FramePace.h) in the debug mode too: the View > Renderer
	/// switch, off. Never in a run of the checks
	bool frameCapInDebug {false};
	bool drawSky {true};
	bool drawWater {true};
	/// the mods' grass drawn (docs/wiki/sdk/grass.md; the debug Mods menu); nothing without a mod's grass
	bool drawModGrass {true};
	/// the mods' grass bends round the villagers, animals and creature near the camera (graphics::grass_bend; the debug
	/// Mods menu); the hand's bend is the grass's own either way
	bool modGrassBend {true};
	/// (debug) The SDK probe: what the mods, the SDK's host and the native side hold logged some frames after each land
	/// loaded (mod_sdk_probe), so a run over many lands shows what grows: --mod-sdk-probe or the debug Mods menu, debug
	/// mode only, off by default
	bool modSdkProbe {false};
	/// (debug) With the SDK probe, each class of the game's natives timed against the land (--mod-native-bench): for the
	/// cost limits' charges, a measurement run's only (it makes and lets go things, and moves a town's stores and back)
	bool modNativeBench {false};
	/// The mods' ground-type overlay: each cell around the camera's focus in its ground's colour, and its names
	/// (Debug/ModGroundOverlay.h; the debug bar's Mods menu, only with the mod loader)
	bool showModGround {false};
	bool showModGroundNames {false};
	/// The ground probe (Debug/GroundProbe.h): a readout by the cursor of the ground under it as the mods' nature reads it;
	/// the debug bar's Mods menu, only with the mod loader, off
	bool showGroundProbe {false};
	/// The land words view (Debug/ModGroundOverlay.h's WordsView): off, each cell's biome word, its ground word, or both
	/// (the biome filled, the ground in stripes), the words the plants grow by; the debug bar's Mods menu, off
	int modLandWords {0};
	/// The land words view over the camera's whole view, coarser squares far out, rather than 120 m about the focus
	/// (debug only, off)
	bool modLandWordsWide {false};
	/// The grass habitat view (Debug/HabitatView.h's Show): off, the rows' outcome, or one of the habitat map's
	/// values; the debug bar's Mods menu (or --habitat-view), only with the mod loader, debug only, off
	int modHabitat {0};
	/// The list's tail is drawn where nothing places it, as before its order was known (the Fidelity A/B > Not as the original
	/// when on switch)
	bool objectTailUnplaced {false};
	/// The flying physics objects wholly under the water are drawn, as before the original's rule (the Fidelity A/B > Not as
	/// the original when on switch)
	bool drawSunkPhysicsObjects {false};
	/// The flying things with a boned model that are not alive are drawn without the quarter turn, as before the
	/// original's rule (the Fidelity A/B > Not as the original when on switch)
	bool physicsBonedThingsDrawnUnturned {false};
	/// The worship icons' charge, the seed graphics' holder effects (in the icons and in the orbs in the map) and the
	/// vortexes' effects over the land are stepped every frame, as before the original's rule; off, only on the frames the
	/// object draw list drew their icon or orb on the screen, or called the vortex's draw (the Fidelity A/B > Not as the
	/// original when on switch)
	bool effectsSteppedEveryFrame {false};
	/// The snow over a broken building's model and its pieces, as the original draws it; off, none (the Fidelity A/B > Drawing
	/// switch)
	bool drawBrokenModelSnow {true};
	/// Debug, not as the original: every fire's flames, steam, smoke and light map move on each frame, its object drawn
	/// or not; off, only a drawn fire's do, with the original's catch-up after a long time unseen (the Fidelity A/B > Not as
	/// the original when on switch)
	bool stepUndrawnFires {false};
	/// Debug, not as the original: the animals and birds, and what the other gods' hands hold, are drawn moving smoothly
	/// between turns, where the original draws them a turn at a time; off, everything is drawn by the original's rule.
	/// It changes only what is drawn
	bool smoothDrawing {false};
	/// The depth-sorted blended models of the flying physics objects (a thrown one-shot orb's bubble) are drawn, as the
	/// original's physics list queues them; off, they are left out, as before (the Fidelity A/B > Drawing switch)
	bool queuePhysicsBlended {true};
	/// The local player's creature is mirrored in the sea (the View > Drawing switch)
	bool drawCreatureReflection {true};
	/// A blow a temple's heart passes on to a building strikes a random point of its surface, multiplied by the heart's
	/// info, as the original's does (the Fidelity A/B > Logic switch); off, at the body's centre as any other blow, for
	/// comparison
	bool heartBlowAtSurfacePoint {true};
	/// A graveyard's graves are drawn as its burials show them, as the original does (the Fidelity A/B > Drawing switch)
	bool drawGraves {true};
	/// The glow over a hand holding a miracle is drawn, as the original does (the Hand menu's switch)
	bool drawHandGlow {true};
	/// A test of the held miracle's glow (the Hand menu's switch, off by default): its redraw over the hand passes
	/// every depth, so a redraw the hand's own depth rejects shows whole (fork issue #317)
	bool handGlowDepthAlways {false};
	/// (debug) the game pauses in its next turn, where a script's pause is given, then this goes back to false (the
	/// debug bar's Game > Game Speed trigger)
	bool pauseInNextTurn {false};
	/// A village totem's see-through copy takes the colour its solid totem was drawn with (the Fidelity A/B > Drawing switch)
	bool totemCopyTakesSolidLight {true};
	/// A freeze phial is drawn in its frozen look, tinted and iced by its pulse, as the original draws it (the Fidelity A/B >
	/// Drawing switch); off, as any other phial, for comparison
	bool freezePhialFrozenLook {true};
	/// The flock miracle's wolves play their own clips, as the original's (the run while moving, dying and dead); off, the
	/// plain wolf's, for comparison
	bool spellWolfOwnClips {true};
	/// What a creature puts down or tosses aside leaves its hand turning once about the vertical, as the original's (the
	/// Fidelity A/B > Logic switch); off, with no spin, for comparison
	bool creatureLetGoSpins {true};
	/// The hand's body is lit by the posed models' own rule, as the original lights it (the Fidelity A/B > Drawing switch);
	/// off, by the other models' rule, for comparison
	bool handTakesPosedLight {true};
	/// A creature's body is lit by the posed models' own rule, as the original lights it (the Fidelity A/B > Drawing switch);
	/// off, by the other models' rule, for comparison. Its eyes keep the other models' rule
	bool creatureTakesPosedLight {true};
	/// Inside the citadel and while the falling spell's film plays, the atmosphere's frame update (the storms' flashes,
	/// the rain's streaks and the falling snow) steps by the frame's real time, as the original (the Weather menu's
	/// switch); off, by the game time, which the film's pause stops, for comparison
	bool atmosRealTimeOutsideWorld {true};
	/// A fizzing creature is drawn at its place in the land's draw list, so the solid things after it there are hidden
	/// where its static wrote its depth (the Fidelity A/B > Drawing switch); off, among the solid things, for comparison
	bool fizzingCreatureKeepsListOrder {true};
	/// The renderer's 2D overlays take the original's half pixel, and the boxes of its box draw their corners' half pixel
	/// (the Fidelity A/B > Drawing "2D half pixel" switch); off, they stand at their pixels, for comparison
	bool overlayHalfPixel {true};
	/// The 3D views land their points half a pixel right and down, where the original's Direct3D 7 puts them (the
	/// Fidelity A/B > Drawing "3D half pixel" switch); off, at the renderer's own pixel centres, for comparison
	bool worldHalfPixel {true};
	/// Where the original's game logic has a known bug that an imported piece fixed, take the fix instead of the
	/// original's behaviour (the Game menu's switch). Off: the game behaves as the original, which every check
	/// expects
	bool fixVanillaBugs {false};
	/// The Soccer Add-On is installed (a chosen difference, 2026-11-02: as if it were, outside network games only, as
	/// the original's switch): the setting the game reads once as it starts into footballEnabled
	bool footballAddOn {true};
	/// The game has football: towns may want and build a pitch from eight scaffolds, and a town's pitch takes its turn
	/// in the town's. Set once as the game starts from footballAddOn, as the original reads its switch
	/// (ecs::football_rules::EnabledAtGameStart); the Game menu's switch turns it off, as the original without the
	/// add-on
	bool footballEnabled {false};
	/// A villager put down by the temple's heart can become its builder, and a builder sets to work on any fixed thing
	/// it was put down by, as the original (the Fidelity A/B > Logic switch); off, only an abode going up takes builders
	bool disciplesBuildAnyFixedThing {true};
	/// The falling spell film's copy of the creature is drawn over the film (the Fidelity A/B > Drawing switch; its colours and
	/// its random draws are made either way)
	bool drawFallingCreature {true};
	bool drawIsland {true};
	bool drawEntities {true};
	bool drawSprites {true};
	bool drawBoundingBoxes {false};
	bool drawFootpaths {false};
	bool drawStreams {false};
	/// The temples' leash posts are drawn (the Citadel debug window's switch; their spin moves on either way)
	bool drawLeashPosts {true};
	/// The columns of light over the village centres and the temples are drawn (the Citadel debug window's switch)
	bool drawLightColumns {true};
	/// The temple's rooms fade with their depth fog (the Citadel debug window's switch; off draws them as they were
	/// drawn without it)
	bool drawTempleFog {true};
	/// The player's worshippers come into the temple with the player and walk about it, as the game has them (the
	/// Citadel debug window's switch; off, nobody comes in and the game's local random numbers are not drawn for them)
	bool templePeople {true};
	/// Those worshippers are drawn, as the game draws them; off, they still walk and their clips still play, unseen (the
	/// View > Drawing switch)
	bool drawTemplePeople {true};
	/// The fight's panel is drawn during a fight (the creature spawner's Fight switch)
	bool drawFightPanel {true};
	/// The creature's status panel is drawn while the hand holds a creature or Creature Mode follows one (the creature
	/// spawner's Fight tab)
	bool drawCreaturePanel {true};
	/// The renderer draws only the map's objects the object draw list draws this frame, as the original (the Land
	/// Island debug window's switch)
	bool drawFollowsList {true};
	/// At the top detail level the models are drawn by their distance bands, finer near and coarser further off
	/// (graphics::mesh_detail, the user's choice of 2026-12-17; the debug bar's View > Detail switch)
	bool drawByDistance {true};
	/// The hand mesh is a left hand, which Black & White mirrors into a right hand as it loads the hand, and back to a
	/// left hand only when the player's profile asks for one
	bool rightHandedHand {true};
	/// The loading screens are drawn: the tips screen and the please-wait banner (--skip-loading-screens and the debug
	/// bar's switch turn them off). Off, the lands load, the loading time counts and the tip is picked as with them
	bool drawLoadingScreens {true};
	/// The logo pictures played at this game's start-up (--skip-logos); they play only then
	bool startupLogos {true};
	/// The Lionhead logo the game loop's first pass plays (the debug bar's switch; --skip-logos leaves it out too)
	bool inLoopLogo {true};

	/// Wait for the screen's refresh before each frame, as the original does by default (--no-vsync turns it off)
	bool vsync {true};
	/// (openblack engine) The system was told at start-up never to slow the game down while its window is in the
	/// background (power_throttling); the profiler window's readout
	bool powerThrottlingOff {false};
	/// (openblack debug) Four-sample multisampling of the back buffer; the original draws with none (the View > Renderer
	/// switch, off)
	bool multisampling {false};
	/// The original's graphics detail level 0..6 (graphics::detail_level); 4 is the original's default
	uint8_t detailLevel {4};
	/// The half-size pictures of the detail levels 0 and 1 (graphics::detail_level::HalfSizePictures), taken from the level
	/// the game starts at and kept all game, as the original sets its low-resolution textures only as it starts: a level
	/// chosen later (the Options page, the debug bar) changes the rest of the detail but not the pictures' size
	bool halfSizePictures {false};
	/// The profile's creature: a mind file in Scripts/CreatureMind, which the original names in the profile's
	/// registry entry. Empty for a profile with no creature
	std::string profileCreatureFile {k_DefaultProfileCreatureFile};
	bool running {false};

	float skyAlignment {0.0f};
	float bumpMapStrength {1.0f};
	float smallBumpMapStrength {1.0f};

	float cameraXFov {70.0f};
	float cameraNearClip {1.0f};
	/// None, as the game's projection: the sky's dome round the map and the sea to its horizon stay whole however high
	/// the camera goes
	float cameraFarClip {std::numeric_limits<float>::infinity()};

	float guiScale {1.0f};

	/// Music main volume 0..127: the AudioMusicMasterVolume value of the BWSetup registry key, applied as the music
	/// main volume; 127 without the key. Not saved yet (openblack has no settings file for it).
	uint32_t audioMusicMainVolume {0x7F};
	/// Sample main volume 0..127 (every effect and voice): the AudioSampleMasterVolume value of BWSetup, applied as the
	/// sample main volume; 127 without the key. Not saved yet (openblack has no settings file for it).
	uint32_t audioSampleMainVolume {0x7F};

	GraphicsBackend graphicsBackend {GraphicsBackend::Noop};
	glm::u16vec2 resolution {256, 256};
	windowing::DisplayMode displayMode {windowing::DisplayMode::Windowed};

	uint32_t numFramesToSimulate {0};
	/// Log frame time statistics every so many frames, never when 0
	uint32_t frameStatsInterval {0};
	/// With the frame statistics, the GPU time of each render view and the render thread's submit time of each
	bool frameStatsViews {false};
};
} // namespace openblack
