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
#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <spdlog/common.h>

#include "Common/LoadTimer.h"
#include "Debug/TestbedOptions.h"
#include "ECS/CreatureCurse.h"
#include "ECS/SavedWorldLoad.h"
#include "ECS/StatisticsRules.h"
#include "ECS/Systems/LandSystemInterface.h"
#include "EngineConfig.h"
#include "GameClock.h"
#include "GameFrameOrder.h"
#include "GameTurnOrder.h"
#include "Gui/EndGameBoxRules.h"
#include "Gui/LoadingScreenRules.h"
#include "Gui/SkirmishBox.h"
#include "Gui/SkirmishBoxRules.h"
#include "Gui/VillagerLabels.h"
#include "Hand/HandTricons.h"
#include "Input/DoubleClickBox.h"
#include "Input/InputRecording.h"
#include "Input/KeyDoubleClick.h"
#include "Input/MouseButtons.h"
#include "Input/ShortcutKeys.h"
#include "LandLoad.h"
#include "LaunchOptions.h"
#include "Simulation/TurnBody.h"
#include "Simulation/WorldStart.h"
#include "Story/NewGameChoice.h"
#include "Windowing/WindowingInterface.h" // For DisplayMode

union SDL_Event;

namespace openblack
{
/// The start level when none is asked for (--start-level): the land a new game starts on, which the map script names
constexpr std::string_view k_DefaultStartLevel = "Land1.txt";

namespace player_profiles
{
struct Settings;
}
namespace online
{
class LocalHost;
struct StartData;
} // namespace online
namespace gui
{
class GameInterface;
class LoadingScreen;
} // namespace gui
namespace engine
{
struct FrameSnapshot;
}
namespace graphics
{
struct ObjectListFrame;
struct OverlayFrame;
}

enum class LoggingSubsystem : uint8_t
{
	game,
	input,
	graphics,
	scripting,
	audio,
	pathfinding,
	ai,

	_count
};

constexpr static std::array<std::string_view, static_cast<size_t>(LoggingSubsystem::_count)> k_LoggingSubsystemStrs {
    "game",        //
    "input",       //
    "graphics",    //
    "scripting",   //
    "audio",       //
    "pathfinding", //
    "ai",          //
};

struct Arguments
{
	std::string executablePath;
	int windowWidth;
	int windowHeight;
	bool vsync {true};
	/// Whether the system was told, at start-up, never to slow the game down in the background (power_throttling)
	bool powerThrottlingOff {false};
	uint8_t detailLevel {4};
	/// Whether the detail level was given on the command line, which then wins over the one kept for the computer
	bool detailLevelGiven {false};
	openblack::windowing::DisplayMode displayMode;
	GraphicsBackend graphicsBackend;
	/// The Black & White folder (game_path::Choose)
	std::filesystem::path gamePath;
	float guiScale;
	uint32_t numFramesToSimulate;
	std::string logFile;
	std::array<spdlog::level::level_enum, k_LoggingSubsystemStrs.size()> logLevels;
	std::string startLevel;
	std::string creatureFile {k_DefaultProfileCreatureFile};
	/// --profile-folder: the player profiles kept in this folder, as a player's are, whatever the run
	std::optional<std::filesystem::path> profileFolder;
	/// --replay-input / --record-input (test runs): the raw input played from, or recorded to, a file from the first
	/// frame on (Input/InputReplay.h)
	std::optional<std::filesystem::path> replayInput;
	std::optional<std::filesystem::path> recordInput;
	/// --resume-input (developer tool): the raw input played from a file from the first frame on, then the player's own
	/// (with --record-input, recorded into a new file that starts with the played events)
	std::optional<std::filesystem::path> resumeInput;
	/// Start on the flat testbed rather than startLevel
	bool startTestbed {false};
	/// A testbed scenario to run as the game starts, by its id, and how to measure its crowd if it has one; it starts
	/// the game on the testbed
	std::optional<ScenarioRequest> scenario;
	/// Log frame time statistics every so many frames, never when 0
	uint32_t frameStatsInterval {0};
	/// With the frame statistics, the GPU time of each render view
	bool frameStatsViews {false};
	/// The SDK probe's log lines after each land (debug mode only)
	bool modSdkProbe {false};
	/// The natives' timings after the probe (debug mode only, a measurement run's)
	bool modNativeBench {false};
	/// Play the pre-intro film at start-up, as on a first run
	bool preIntro {false};
	/// Leave out the logo pictures at start-up
	bool skipLogos {false};
	/// Debug mode (--debug): openblack's own debug bar, menus, windows and readouts; without it the game plays as the
	/// original, with only the chosen differences
	bool debugMode {false};
	/// The debug bar's repair switch for saves holding repeated building signs, on from the start (--repair-repeated-signs)
	bool repairRepeatedSigns {false};
	/// The debug bar's repair switch for saves holding the script's switches off from a new game made before the fix, on
	/// from the start (--repair-script-switches)
	bool repairScriptSwitches {false};
	/// The debug bar's repair switch for saves holding the land balance as never written (all 0, as openblack wrote it
	/// before its saves wrote it), on from the start (--repair-land-balance)
	bool repairLandBalance {false};
	/// The debug bar's repair switch for saves holding the camera help as never written (three zeros, as openblack wrote
	/// it before its saves wrote it), on from the start (--repair-camera-help)
	bool repairCameraHelp {false};
	/// The debug bar's repair switch for saves holding a town's spell icons as an empty list while its centre names some
	/// (as openblack wrote a loaded town before), on from the start (--repair-town-spell-icons)
	bool repairTownSpellIcons {false};
	/// The debug bar's grass habitat view, on from the start in debug mode (--habitat-view: its name, empty for off)
	std::string habitatView;
	/// Leave out the logo of the game loop's start
	bool skipInLoopLogo {false};
	/// Draw no loading screen
	bool skipLoadingScreens {false};
	std::optional<std::pair</* frame number */ uint32_t, /* output */ std::filesystem::path>> requestScreenshot;
	/// --scenarios: the scenarios run one after the other in this launch, each a new game; the first is `scenario`, with
	/// its frames and screenshot in numFramesToSimulate and requestScreenshot
	std::vector<ScenarioListEntry> scenarioList;
	/// The seed of every random number openblack's own generators draw, and the date pinned, for a deterministic run;
	/// none for a seed of the machine's and the wall clock's date
	std::optional<uint32_t> seed;
	/// --skip-opening: the start-of-game question answered at once, or asked; none to start as the game does
	std::optional<new_game_choice::NewGameStart> newGameStart;
	/// The game's VERSION switch: mpver.txt written in the working folder as the game starts (version_file)
	bool writeVersionFile {false};
	/// The program's own file, which the version's checksum is the sum of
	std::filesystem::path programFile;
	/// The game's NOLOADMUSIC switch: none of the music is loaded, so no music plays
	bool noLoadMusic {false};
	/// The game's SETTINGS: switch: the settings file read as the game starts, empty for none (settings_file)
	std::string settingsFile;
	/// The game's NEWGAME and SKIRMISH switches: how the first game starts (launch_options::StartModeOf)
	launch_options::StartMode startMode {launch_options::StartMode::Usual};
};

class Camera;

namespace ecs::draw_list
{
class KeptBlocks;
}

class Game:
    public ecs::systems::LandViewInterface,
    public simulation::TurnViewInterface,
    public simulation::WorldDataViewInterface
{
public:
	/// The scheduler's turn (game_clock::k_SchedulerMsPerTurn), for the debug view
	static constexpr auto k_TurnDuration = std::chrono::milliseconds(game_clock::k_SchedulerMsPerTurn);
	static constexpr float k_TurnDurationMultiplierSlow = 2.0f;
	static constexpr float k_TurnDurationMultiplierNormal = 1.0f;
	static constexpr float k_TurnDurationMultiplierFast = 0.5f;

	explicit Game(Arguments&& args) noexcept;
	virtual ~Game() noexcept;

	bool ProcessEvents(const SDL_Event& event) noexcept;
	bool GameLogicLoop() noexcept;
	/// The view's part of a step of the turn (Simulation/TurnBody.h)
	void PlayViewStep(game_turn::Step step, glm::vec3 cameraPosition) override;
	/// The frames each second that the statistics of the game keep
	[[nodiscard]] int32_t FrameRate() const override { return _statisticsFrameRate.Rate(); }
	bool Update() noexcept;
	/// What several steps of the frame share
	struct FrameState
	{
		/// The frame's real time, or the fixed step's
		std::chrono::microseconds deltaTime {0};
		/// The object draw list's near clip, from the camera drawn the frame before
		float drawListNearClip {0.0f};
	};
	/// One step of the frame (GameFrameOrder.h); false ends the frame, as when the game stops
	bool PlayFrameStep(game_frame::Step step, FrameState& frameState) noexcept;
	/// One frame of Run, in this order: the end of the frame's logic into `out` (the overlays, the
	/// SuperVillagers' frame, the camera copy, the clocks, the hand, the draw's flags and this frame's screenshot
	/// request; then PreDraw), the draw from `in` only, what runs between the draw and Frame() (the map-cycle hook; a
	/// later sync point), then Frame(), the stale request cleared and the frame counted (Locator::screenshotRequest)
	void LogicFrame(engine::FrameSnapshot& out, uint32_t timeMs);
	/// The camera's helper icons by the hand for the frame's overlays: faded and laid out once a frame, after the rest of
	/// the overlays; with no camera or hand, the interface put away, inside the temple or under a box they are not
	/// drawn and their strengths stay as they were
	void FillHandTricons(bool boxActive, graphics::OverlayFrame& out);
	/// The villagers' names this frame: placed as the land's object draw list drew the villagers (`listDrew`) at the
	/// names display's size, then the display steps on a frame that draws the land (Gui/VillagerLabels.h)
	void PlaceVillagerNames(bool listDrew, bool landDrawn);
	void DrawFrame(const engine::FrameSnapshot& in);
	void LateLogic();
	void FinishFrame();
	bool Initialize() noexcept;
	/// Runs the game to its end: the start, the frames, and the end (and again for a restart, or for each entry of a
	/// --scenarios list)
	bool Run() noexcept;

	/// What the start of a run gives
	enum class RunStart
	{
		Play,   ///< The game is ready for its frames
		Failed, ///< The game cannot start
	};
	/// The part of Run before the first frame: the first land (LoadStartLand) and the start of the game loop
	[[nodiscard]] RunStart StartRun() noexcept;
	/// One frame of the game loop. Returns false when the game ends after this frame (the frame limit or a quit)
	[[nodiscard]] bool RunFrame() noexcept;
	/// The part of Run after the last frame
	void EndRun() noexcept;

	/// The vortices' crossing file's folder (the current player's saved games) and whether a run may write it, as a land
	/// starts or a saved game is loaded
	void UseVortexCrossingFolder();

	/// Loads a land from its map script. The tips screen shows while it loads, as for a new game; a script's own map
	/// command shows the "please wait" banner instead, after five seconds. A script's change of land (scriptLandChange)
	/// leaves a player inside the temple inside it. A skirmish's land is a skirmish from before its script runs
	bool LoadMap(const std::filesystem::path& path, loading::LoadingClock::Mode look = loading::LoadingClock::Mode::Tips,
	             bool scriptLandChange = false, bool skirmish = false) noexcept;
	/// The testbed: a flat land made in memory, with no map script, its player's influence over the middle
	void LoadTestbed() noexcept;
	/// The same with its plane at that altitude, for a hand demo recorded with the camera close to the ground
	void LoadTestbed(uint8_t planeAltitude) noexcept;
	/// LOAD_MAP: a script's change of land, by the map script's path in the game folder, at once (from inside the
	/// script's step, as the original changes land inside the call)
	bool ChangeLand(const std::filesystem::path& scriptPath) noexcept;
	/// The skirmish box's Start Game: the land loaded as a skirmish, and the player's creature brought at the first turn.
	/// Whether it loaded
	bool StartSkirmish(const std::filesystem::path& land) noexcept;
	/// A network game's start, with the lobby's choices the host sent: the map's land unpacked from the Online Maps folder
	/// and loaded as no skirmish, then every active player given the conditions the host ticked and the time limit set.
	/// Whether it loaded
	bool StartNetworkGame(const online::StartData& start) noexcept;
	/// Once a frame after the packets' flush: the network game takes in the host's messages, and once the host starts
	/// the game its land is loaded and play begins
	void UpdateNetworkGame() noexcept;
	/// Loads a saved game of the current profile from its slot, as the original's load does so far: the scripts restart,
	/// the map is cleared, the saved land's file opens, the scripts' machine comes back from its file, then the turn,
	/// the seeds, the time of day and the clock. Of the world's objects, the forests, their big forests and their trees come
	/// back so far. Whether it loaded
	bool LoadSavedGame(uint32_t slot) noexcept;
	/// Of every class of the last saved game loaded, how many records it held and how many the load made
	[[nodiscard]] const ecs::saved_world_load::Census& GetSavedGameCensus() const noexcept { return _savedGameCensus; }
	/// The quick load key's last outcome in words, for the debug bar: empty before the key is first pressed
	[[nodiscard]] std::string_view GetQuickLoadReadout() const noexcept { return _quickLoadReadout; }
	[[nodiscard]] std::string_view GetHandLoadReadout() const noexcept { return _handLoadReadout; }
	/// The new player's box over the game, as the Players page's Create New Player brings it up (and the debug bar's
	/// Players menu); Cancel shows only when it may and someone has a profile
	void AskForAnotherPlayer(bool canCancel);
	/// The game's VERSION switch's file: mpver.txt in the working folder as the program started, holding its checksum
	/// (version_file). Whether it was written
	bool WriteVersionFile() const noexcept;
	/// (debug) The game loop's first pass's logo again, at the start of the next frame, as it played then
	void AskForInLoopLogo() noexcept { _inLoopLogoAsked = true; }
	/// (debug) The "Saving..." banner a save shows, at the start of the next frame, with the whole screen darkened
	void AskForSavingBanner() noexcept { _savingBannerAsked = true; }
	/// The debug bar's repair switch for saves holding repeated building signs (off by default)
	[[nodiscard]] bool RepairsRepeatedSigns() const noexcept { return _repairRepeatedSigns; }
	void SetRepairRepeatedSigns(bool on) noexcept { _repairRepeatedSigns = on; }
	[[nodiscard]] bool RepairsScriptSwitches() const noexcept { return _repairScriptSwitches; }
	void SetRepairScriptSwitches(bool on) noexcept { _repairScriptSwitches = on; }
	[[nodiscard]] bool RepairsLandBalance() const noexcept { return _repairLandBalance; }
	void SetRepairLandBalance(bool on) noexcept { _repairLandBalance = on; }
	[[nodiscard]] bool RepairsCameraHelp() const noexcept { return _repairCameraHelp; }
	void SetRepairCameraHelp(bool on) noexcept { _repairCameraHelp = on; }
	[[nodiscard]] bool RepairsTownSpellIcons() const noexcept { return _repairTownSpellIcons; }
	void SetRepairTownSpellIcons(bool on) noexcept { _repairTownSpellIcons = on; }
	/// LOAD_LANDSCAPE: it uses only the Locator's services, no Game state
	static void LoadLandscape(const std::filesystem::path& path);
	/// What a landscape's open does once its land is in place: the walkable mask, the player, the bookmarks and the
	/// island's rigid bodies
	static void SetUpLandscape();
	/// (debug, with the mod loader) the game's and its mods' memory, sampled once a second and logged once a land is
	/// 600 frames old (ModMemory.h)
	static void SampleModMemory() noexcept;

	/// A new game's player starts as good or evil as their profile last kept them
	static void StartPlayerAtProfileAlignment();
	/// Every so often as they play, the player's alignment is kept with their profile for their next new game
	void KeepAlignmentInProfile();
	/// The detail level kept for this computer by the options last time, taken at start-up
	static void TakeKeptDetailLevel();
	/// The detail level left in the options, kept for this computer's next start
	static void KeepDetailLevel(uint8_t level);

	/// SET_GAME_TIME: the day / night clock and the sky (Locator), no Game state
	static void SetTime(float time) noexcept;
	/// The turn length multiplier (2 = slow, 0.5 = fast): the game speed is set to the speed-up factor 1 / it
	void SetGameSpeed(float multiplier) { game_clock::SetTurnMultiplier(multiplier); }
	[[nodiscard]] float GetGameSpeed() const { return game_clock::TurnMultiplier(); }

	/// The game turn (game_clock::Turn): it goes up at the start of the turn
	[[nodiscard]] uint32_t GetTurn() const { return game_clock::Turn(); }
	[[nodiscard]] bool IsPaused() const { return game_clock::IsPaused(); }
	/// The wall clock time between the last two turns (debug view only)
	[[nodiscard]] std::chrono::duration<float, std::milli> GetDeltaTime() const { return _turnDeltaTime; }
	/// How far the current game turn is, 0..0.99 (game_clock::TurnFraction): kept while paused
	[[nodiscard]] float GetTurnFraction() const { return game_clock::TurnFraction(); }
	/// What the object draw list left out of the last frame's draw (debug readout only); null outside Run
	[[nodiscard]] const graphics::ObjectListFrame* GetObjectListFrame() const { return _objectListFrame; }
	/// The strengths of the camera's helper icons by the hand (pitch, rotate, zoom, cross), for the debug readout
	[[nodiscard]] const hand_tricons::Fades& GetHandTriconFades() const { return _handTriconFades; }

	/// OPENBLACK_TEST_TEXT_SHOT (openblack only): when (SDL ticks) to take the screenshot, and where
	std::optional<uint32_t> _textShotAtMs;
	std::string _textShotPath;

	/// The in-game interface (its menus and dialogs), none before it is made
	[[nodiscard]] gui::GameInterface* GetInterface() const { return _interface.get(); }

private:
	/// What the game shows as it starts, before it loads the rest: the logo pictures
	void PlayStartupScreens();
	/// What follows once the audio has started: the pre-intro film, asked for or on a first run, and the tips screen
	/// fading in, which stays up while the game loads
	void ContinueStartupScreens() override;
	/// Picks the tip of the day and makes its picture; the first time, fades the tips screen in over a second
	void StartTipOfTheDay();
	/// The tips screen, or the banner, shows while a land loads, drawn again at the loading's redraw points
	void BeginLoadingScreen(loading::LoadingClock::Mode look);
	/// A redraw point inside the loading: the tips screen is drawn and shown if it is due
	/// `status`: a mod's load step's line under the tip (Locator::modLoadSteps), empty without one
	void RenderLoadingFrame(std::u16string_view status = {});
	/// The loading is over: its tip goes before the first frame of the game
	void EndLoadingScreen();
	/// The logo film's two pictures, each fading in and out, any key or mouse button hurrying them on. False when the
	/// window is being closed
	bool PlayLogoScreens();
	/// The pre-intro film in its own loop with the trailer's music, until its last frame or a key. False when the window
	/// is being closed
	bool PlayPreIntro();
	/// The game loop's first pass: the Lionhead logo (in_loop_logo, GameInLoopLogo.cpp), once, unless a recording is
	/// to be replayed, the logos are left out (--skip-logos) or the debug bar's switch is off. The recording's event
	/// of it when it played, for a recording being made
	std::optional<input::recording::Event> StartInLoopLogo(bool replaying);
	/// The logo with its sound, until a key, the left or right button or its end; then the input cleared, the temple's
	/// fade put at rest and the game timer started again from the turn. Its frames; none when it can't be shown
	std::optional<uint32_t> PlayInLoopLogo();
	/// A recording made while the logo played: its draws from the C runtime's random stream, without the logo
	void SpendRecordedLogo();
	/// Whether the player has a profile. A first start has none: the pre-intro plays, the tips start from the first, the
	/// intro can't be skipped and the new player's box asks for a name before the first land. A run of the checks
	/// always has its run profile
	[[nodiscard]] static bool HasPlayerProfiles() noexcept;
	/// A first start: the new player's box asks for the player's name before the first land loads, over the swirling
	/// backdrop, in a loop of its own outside the game's frames. At once when a player has a profile (every run of the
	/// checks)
	void AskForNewPlayer();
	/// Draws one frame outside the game's loop over a black screen and shows it
	void PresentStartupFrame(const std::function<void(glm::u16vec2 resolution)>& draw);
	/// The "Saving..." banner over the frame on the screen, shown at once, as a save into a slot starts writing
	void PresentSavingBanner(uint32_t slot);

	/// The state a game starts with, before anything else: the script fade, the day / night clock, the map script's
	/// globals, the frame count with its screenshot request, and the camera with the draw's copy of it
	void StartGameState(const std::optional<std::pair<uint32_t, std::filesystem::path>>& screenshot);
	/// The game timer at speed 1, paused until a land is loaded; the fixed step's ticks from 0
	static void StartClock();
	/// What the game gives the engine's services once they are made: the testbed's host, and its handlers of the land
	/// changes and the window's events
	void ConnectToEngine();
	/// The in-game menus, greeting the player by OPENBLACK_PLAYER_NAME or the login name (openblack has no profiles),
	/// and the temple, the Creature Cave and the hand that write with them
	void CreateInterface();
	/// A step of the start is done: the start-up's timer logs it
	void StartupStep(std::string_view step) override { _startupTimer->Step(step); }
	/// The in-game menus, as CreateInterface makes them
	void MakeInterface() override { CreateInterface(); }
	/// The audio's start: its banks, the voice table and the music player
	void StartAudio() override;
	/// The tips screen drawn with its loading bar moved on, the window's events pumped (a retexture mod's compression)
	void LoadingFrame(std::u16string_view status) override;
	/// With info.dat read: the game music, the guidance's lists, the spooky voices, the advisors and the help system
	void StartHelp() override;
	/// The start of Run: the first land (or the testbed, or a list's land run) with its rigid bodies, the challenge
	/// script, the test hooks, the map's acceleration structure, the views and the time of day. False when the land or
	/// the script cannot be read
	bool LoadStartLand() noexcept;
	/// Run's frames, from frame 0 until the frame limit or a quit: StartRun, RunFrame until it ends, EndRun. False when
	/// the run cannot start
	bool PlayRun() noexcept;
	/// A new game in the same process, as a new program would start it, in two halves. EndGame: the last game's
	/// services go, but for what a process makes once (the window, the renderer, the file system, the asset caches and
	/// info.dat's values stay)
	void EndGame() noexcept;
	/// StartNewGame: the services are made again in the program's order, with a new registry, the clock, the frame
	/// count and the seeds as at the program's start, the configuration as the command line made it, and the
	/// renderer's and the Game's own state as new. Then Run's land loads as at the program's start: the scenario, if
	/// any, is handed out at its first frame. False when a service cannot be made
	bool StartNewGame(std::optional<ScenarioRequest> scenario, uint32_t frames,
	                  const std::optional<std::pair<uint32_t, std::filesystem::path>>& screenshot) noexcept;
	/// Run with --scenarios: each entry's land and frames, the entries after the first each in a new game (EndGame,
	/// then StartNewGame). None of them may write into the game's folder: such a list is refused before it starts.
	/// The log marks each entry's start and end; each takes its own state hash. A quit ends the list
	bool RunScenarioList() noexcept;
	/// The game ends and the next one starts, with these frames and shot; a recording playing plays on through it
	bool StartAgain(uint32_t frames, const std::optional<std::pair<uint32_t, std::filesystem::path>>& screenshot) noexcept;
	/// The shutdown of what the game started over the services, before they go: the audio, the interface, the advisors'
	/// spirits and the help system
	void ShutDownGame();

	/// The land system, which loads a land in three steps around the map script, with this game as its view
	ecs::systems::LandSystemInterface& Land();
	void RestartHandIcons() override;
	/// The scripts' restart, at a new game and a playground's start, never at a land change
	void ResetScripts() override;
	void RestartScriptProgram() override;
	/// The part of the scripts' restart that the Gods' Playground's restart on its free play does too: the hand demo,
	/// the intro's things, the interface interaction, the hidden sun and the sound confirmation
	void CleanScriptsForRestart();
	/// Escape on the Gods' Playground (input/PlaygroundEscape.h): true when the island takes the key
	/// Escape once the game is over: the game's requester asks its question (input::game_over_escape)
	bool GameOverEscape();
	bool PlaygroundEscape();
	/// The Gods' Playground's restart on its free play, at the end of the turn in which Escape stopped a lesson
	void RestartPlaygroundScripts();
	/// The quick load key went down: the quick load is asked for when allowed, and the outcome kept and logged
	void QuickLoadKeyPressed();
	/// The quick load a turn's packet asked for: the quick save's slot loaded through LoadSavedGame
	void RunQuickLoad();
	/// Before a slot loads: when its save was made with other mods than run now (docs/wiki/sdk/mods.md), the menu asks
	/// first whether to load it anyway, and true is given (the load waits for the answer); false when the mods are the
	/// same, as with no mods on either side, and the load goes on
	bool AskAboutSavedMods(uint32_t slot);
	void RestartTurnClock() override;

	/// When the game was launched
	const LoadTimer::Clock::time_point _launchTime {LoadTimer::Clock::now()};
	/// Times the start of the game, from its launch to the first frame drawn on the first land
	std::optional<LoadTimer> _startupTimer;

	/// The in-game menus' choices (Gui/GameInterface): the escape menu's actions, the SkipBox's answer; a box pauses
	/// the game while it is open (game_clock::Pause)
	void HandleInterfaceAction();
	/// The options the player keeps with their profile take effect: the help level, the texts shown, where the newest
	/// goes and the read speed, the tooltips and the creature help. The hand stays as the menu's box sets it
	void ApplyPlayerSettings(const player_profiles::Settings& settings);
	/// The Players page lists the profiles, the one played picked
	void RefreshPlayersPage();
	/// Another profile is played: the menu and the options follow it, and the help record is read from its file
	void PlayerProfileChanged();
	/// The action map takes every action's key and button from the Controls page, those it holds otherwise only
	void TakeControlBindings();
	/// The Controls page and the action map take the profile played's bindings, the defaults where it keeps none
	void TakeProfileControls();
	/// The profile's own symbol pictures read again (3D/PlayerOwnSymbols.h), and the symbols' textures made again from
	/// their files when a picture changed: as the menu's main page or the Players page shows and as another profile is
	/// played
	void ReadOwnSymbolsAgain();
	/// The player's creature takes the name the profile played gives it
	void NameCreatureAfterProfile();
	/// The Players page's Restart and Start a New Game: the game ends and a new one starts, as the profile now played,
	/// up to its run (PlayRun loads its first land). False when it cannot
	bool RestartForProfile() noexcept;
	/// Start Skirmish Game, and every way out of a skirmish: the game ends at once, and the next start shows the
	/// skirmish box before any land
	void EndGameForSkirmishBox();
	/// The skirmish box over the front end's backdrop, before any land: the land of the playground folder Start Game
	/// picks, none for Back (the story) or a window closed
	std::optional<std::filesystem::path> AskForSkirmishLand();
	/// Join Online Game: the game ends at once, and the next start shows the multiplayer screens before any land
	void EndGameForMultiplayerScreens();
	/// The multiplayer screens between two games, from the box of the connections on; the game goes back to the story
	/// when the player leaves them
	void RunMultiplayerScreens();
	/// The end of a skirmish: the boxes the turns of the frame open, and the player's choice in the end box
	void FollowGameEnd();
	/// The interface's panels this frame, after the hand's update: the fight's health and stamina while a fight is on,
	/// and the status of the creature the hand holds or Creature Mode follows; neither in the temple
	void UpdateHandInterface();
	/// The keys for the temple's rooms, every frame: outside they take the player into the temple at a room, inside
	/// they cut to it
	void ProcessTempleRoomKeys();
	/// The temple's own turn while the world is paused inside it: the temple's help scripts, the audio game turn, the
	/// room's tooltip and the help system's turn
	void ProcessTempleTurn();
	/// When the temple's turns are due, kept from one visit to the next
	game_clock::PausedTurnTimer _pausedTurn;
	/// The options screen's one-press actions: the temple and realm keys, the villagers' names
	input::ShortcutKeys _shortcutKeys;
	std::unique_ptr<gui::GameInterface> _interface;
	/// The screens drawn as the game starts, none without a window
	std::unique_ptr<gui::LoadingScreen> _loadingScreen;
	/// The window was closed during the start-up screens: the rest of them are left out
	bool _startupClosing {false};
	/// What is drawn at the loading's redraw points, nothing while not loading
	std::optional<loading::LoadingClock::Mode> _loadingLook;
	/// The tips screen has faded in once: later loads show it at once
	bool _tipFadedIn {false};
	/// a land was loaded with mods: their load steps that need the placed camera run at its first frame
	bool _modCameraStepsDue {false};
	bool _menuWasOpen {false};
	/// The menu asked for the game to start again as the profile played: the frames end, and Run starts it
	bool _restartRequested {false};
	/// The start again is the Players page's, for the profile picked there (not Start Game's): leaving the game then
	/// saves only into the profile the page was opened with (save_triggers::ExitSaveProfileOf)
	bool _restartForProfile {false};
	/// The profile played as the Players page was last opened in this game, empty when it was not
	std::u16string _profileAtPlayersPage;
	/// The next game start asks for the profile's automatic save: the program's start and a restart as another profile
	/// is picked do, a new game asked for and a skirmish do not (startup::StartOf)
	bool _autoSaveAsked {true};
	/// The scripts' state of a loaded game: the machine's file, and the machine's value of each place of the scripts'
	/// object table the world file held (ECS/SavedScriptObjects.h)
	struct LoadedScripts
	{
		std::filesystem::path file;
		std::vector<uint32_t> places;
		/// The script's curse of the creature the game object kept, put back once the scripts are
		ecs::saved_game_load::CreatureCurse creatureCurse;
	};
	/// The start's load of the automatic save is going on: its scripts wait for the machine
	bool _startLoading {false};
	/// The scripts' state the start's load of the automatic save read: the scripts' machine, made ready after the first
	/// land, takes it back then, once, in place of starting the story
	std::optional<LoadedScripts> _startLoadScripts;
	/// The game started from the automatic save: the main menu opens once the in-loop logo has played
	bool _mainMenuAtStart {false};
	/// The system asked the game to quit (the window closed): taken at the stop check once no cinematic holds the screen
	bool _systemQuit {false};
	/// The program itself asked to quit (a check run's end): the quit event that follows ends the frames at once
	bool _quitNow {false};
	/// The held quit was logged once (the readout of the wait)
	bool _systemQuitHeldLogged {false};
	/// (test runs) A --scenarios entry's game starts again inside the entry: it starts as a run with no scenario does
	bool _restartInEntry {false};
	/// The game was started again (StartAgain): its run's start does not start the recording playing over
	bool _startedAgain {false};
	/// The lands the skirmish box shows, in the order of its list
	std::vector<gui::skirmish_box::Land> _skirmishLands;
	/// The game ended for the skirmish box, or the launch's SKIRMISH switch: the next start shows it before any land,
	/// when a player profile exists
	bool _skirmishBoxDue {false};
	/// Join Online Game was chosen: the next start shows the multiplayer screens
	bool _multiplayerScreensDue {false};
	/// The host of the network game this computer hosts, beside its game; none otherwise
	std::unique_ptr<online::LocalHost> _localHost;
	/// The skirmish's first turn brings the player's creature from the profile, as the start's packet does
	bool _skirmishCreatureDue {false};
	/// What the end boxes of this computer keep between turns
	end_game_box::State _endGameBoxState;
	/// Whether the open menu paused the game, which closing it gives back: not inside the temple, which holds the pause
	bool _menuPaused {false};
	/// One of the Gods' Playground's lessons is running: Escape on the island stops it
	bool _playgroundLessonRunning {false};
	/// Escape stopped a lesson: the island's scripts restart at the end of the turn
	bool _playgroundRestartRequested {false};
	/// The question whether to leave the Gods' Playground was answered yes: this slot loads at the next frame's start
	std::optional<uint32_t> _playgroundLeaveSlotDue;
	/// When the escape menu last closed (SDL_GetTicks), for Escape's 300 ms debounce
	uint32_t _menuClosedTicks {0xFFFFFFFFu}; ///< No debounce before the first close
	/// The frame rate the game's statistics take, over a few seconds of frames drawn, and the frames drawn
	statistics::FrameRateMeter _statisticsFrameRate;
	uint32_t _statisticsFrames {0};

	/// path to Lionhead Studios Ltd/Black & White folder
	const std::filesystem::path _gamePath;

	std::filesystem::path _startMap;
	/// No start level was asked for: each game starts on the land the map script names (MapScriptLand), _startMap
	/// when it names none
	bool _startOnMapScriptLand {false};
	/// --pre-intro: the pre-intro film plays at start-up, as on a first run
	bool _preIntro {false};
	/// --skip-logos: no logo pictures at start-up
	bool _skipLogos {false};
	/// The game loop's first pass has been: its logo plays only then
	bool _inLoopLogoDone {false};
	/// (debug) the debug bar asked for the logo again, at the next frame's start
	bool _inLoopLogoAsked {false};
	/// (debug) the debug bar asked for the saving banner, at the next frame's start
	bool _savingBannerAsked {false};
	bool _repairRepeatedSigns {false};
	bool _repairScriptSwitches {false};
	bool _repairLandBalance {false};
	bool _repairCameraHelp {false};
	bool _repairTownSpellIcons {false};
	/// Started on the testbed (--testbed or --scenario): no map script and no story
	bool _startTestbed {false};
	/// Whether the land played keeps the player's alignment with their profile (any land of a game, never the testbed),
	/// and the game turn it was last kept at: a new game starts it again from nothing
	bool _keepsProfileAlignment {false};
	uint32_t _alignmentKeptTurn {0};
	/// The detail level was given on the command line: the one kept for the computer is not read
	bool _detailLevelGiven {false};
	/// The scenario asked for on the command line, until the scenarios' window takes it as the game starts
	std::optional<ScenarioRequest> _scenarioRequest;
	/// --seed: the run's seed, and the date pinned
	std::optional<uint32_t> _seed;
	/// --skip-opening: the start-of-game question answered at once (no SkipBox, no pause), or asked as always
	std::optional<new_game_choice::NewGameStart> _newGameStart;
	/// The last saved game loaded: of every class, how many records it held and how many the load made
	ecs::saved_world_load::Census _savedGameCensus;
	/// The quick load's packet was applied: the quick save's slot loads at the next frame's start
	bool _quickLoadDue {false};
	/// The save game room's load was answered yes: its slot loads at the next frame's start
	std::optional<uint32_t> _roomLoadDue;
	/// The slot whose save's mods the menu asks about, and, once the player said to load it anyway, the slot to load at
	/// the next frame's start; that load shows no notice of its mods after
	std::optional<uint32_t> _savedModsSlot;
	std::optional<uint32_t> _savedModsLoadDue;
	bool _savedModsAnswered {false};
	/// The quick load key's last outcome in words (the debug bar's readout)
	std::string _quickLoadReadout;
	/// (debug) What the last saved game's load put back into the hand
	std::string _handLoadReadout;
	/// --profile-folder: the player profiles kept there, as a player's are, whatever the run
	std::optional<std::filesystem::path> _profileFolder;
	/// --replay-input / --record-input: the raw input played or recorded from the first frame of the run
	std::optional<std::filesystem::path> _replayInput;
	std::optional<std::filesystem::path> _recordInput;
	/// --resume-input: played from the first frame of the run, then the player takes over
	std::optional<std::filesystem::path> _resumeInput;
	/// The program's working directory as it started: its Profiles folder keeps a player's profiles
	std::filesystem::path _workingFolder;
	/// The game's VERSION switch, and the program's own file the version's checksum is the sum of
	bool _writeVersionFile {false};
	std::filesystem::path _programFile;
	/// The game's NOLOADMUSIC switch: no music bank is registered
	bool _noLoadMusic {false};
	/// The game's SETTINGS: switch's file, and the quest folder the challenge program is read from, the one it gives
	/// (read once as the game starts) or the game's own
	std::string _settingsFile;
	std::string _questFolder;
	/// The challenge program the game read as it started, which every later start of the script program reads again;
	/// none until it is read (a skirmish reads none)
	std::optional<std::filesystem::path> _scriptProgramPath;
	/// The land run of a --scenarios list this game plays, taken from its request as its land loads (LoadStartLand);
	/// none in any other game
	std::optional<LandRun> _landRun;
	/// OPENBLACK_TEST_MENU_AT's frame, read once as the program makes the Game (nothing changes the variable while it
	/// runs): every game opens the escape menu at that frame of its own run, unless its land run gives its own menu=
	const std::optional<uint32_t> _testMenuAt;
	/// --scenarios: the scenarios this launch runs one after the other, the first included
	std::vector<ScenarioListEntry> _scenarioList;
	/// (openblack) whether a land was loaded already: only the first one keeps the start-up seeds (game_random)
	bool _firstMapLoaded {false};

	std::chrono::steady_clock::time_point _lastGameLoopTime;
	std::chrono::steady_clock::duration _turnDeltaTime;
	/// The real mouse buttons and motion the hand reads (Input/MouseButtons)
	input::MouseButtonsState _mouseButtons;
	/// The timing of the presses of a key bound to the Action, for its own double click (Input/KeyDoubleClick)
	input::key_double_click::State _actionKeyDoubleClick;
	/// The timing of the presses of a key bound to the Move, for its own double click, the camera's (Input/KeyDoubleClick)
	input::key_double_click::State _moveKeyDoubleClick;
	/// The dialogue's click (help::dialogue_click) since the help system's last interface pass
	bool _dialogueClick {false};
	input::MouseMotionState _mouseMotion;
	/// Whether the window is minimised, which holds the game loop until it is restored (Windowing/WindowAway.h)
	bool _windowAway {false};
	/// The window's quick row of presses as the system counts it, and the system's double-click box (Input/DoubleClickBox.h)
	input::double_click::Row _clickRow;
	input::double_click::Box _clickBox {input::double_click::SystemBox()};
	/// The camera the draw reads: Locator::camera copied at the end of every frame's logic (Run)
	std::unique_ptr<Camera> _drawCamera;
	/// This frame's Update ran the object draw list
	bool _objectListRan {false};
	/// The draw list's land blocks, collected once a land (ecs::draw_list::KeptBlocks)
	std::unique_ptr<ecs::draw_list::KeptBlocks> _drawListBlocks;
	/// The scripts that can take a challenge's picture, by script id (ecs::challenge_pictures::ScriptsThatSnapshot),
	/// found each time the scripts' program is read
	std::vector<bool> _snapshotScripts;
	/// Whether the last frame's logic asked for the frames to be kept (a debug log line when it changes)
	bool _keepingShownFrames {false};
	/// Finds them in the program the scripts' machine holds now
	void FindSnapshotScripts() noexcept;
	/// What the frames of the game loop keep from one frame to the next, from the start of the loop to its end
	struct FrameLoop;
	std::unique_ptr<FrameLoop> _frameLoop;
	/// The camera's helper icons by the hand: each one's strength, and the rotate arrow's turn, kept from frame to
	/// frame (a hand demo's recording sets the turn too)
	hand_tricons::Fades _handTriconFades {};
	float _handTriconAngle {0.0f};
	/// The player's camera's input gate, which a new player's camera opens
	hand_tricons::InputGate _handTriconInputGate {};
	/// How far the villagers' names display has grown in, 0 to 1, and the names the land's draw placed this frame, from
	/// left to right (Gui/VillagerLabels.h)
	float _villagerNameFade {0.0f};
	std::vector<gui::villager_labels::Label> _villagerNames;
	/// The side of the hand demo's mouse, which changes only past a third of the screen
	bool _handDemoMouseOnLeft {false};
	/// The milliseconds the red cross is held back for, and the hand's count of hold-backs last seen
	int32_t _handCrossHeldMs {0};
	uint32_t _handCrossHoldBacks {0};
	/// The snapshot's object draw list part, while Run's snapshot lives
	const graphics::ObjectListFrame* _objectListFrame {nullptr};

	/// What the debug windows and the testbed's scenarios reach of the game, handed to them as the game initializes
	class GameHostOfGame;
	std::unique_ptr<GameHostOfGame> _gameHost;
	/// The time the last frame moved the game on by: the fixed step with OPENBLACK_FIXED_FRAME_MS, else the frame's own
	std::chrono::microseconds _frameDelta {0};
	/// The configuration as the command line made it, which a new game starts from
	EngineConfig _startConfig;
	/// With --scenarios: the debug windows' settings file as the launch found it, which every new game's debug GUI
	/// starts from, as a new launch would
	std::optional<std::string> _debugGuiStartSettings;
	/// The C runtime's seed right before the program's first land, once it is kept: a new game's start-up draws the
	/// same, so it is back at this seed before its own first land
	std::optional<uint32_t> _startCrtSeed;
};
} // namespace openblack
