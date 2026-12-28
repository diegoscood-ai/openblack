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

#include <array>
#include <filesystem>
#include <string>

#include <entt/locator/locator.hpp>

namespace openblack
{
struct EngineConfig;
class Camera;
class EventManager;
class GameRandomInterface;
enum class GraphicsBackend : uint8_t;
class LandIslandInterface;
struct LandData;
class OceanInterface;
struct ModLoaderStatus;
struct ModScriptsLibrary;
class Profiler;
class WorkerPools;
class TempleInteriorInterface;

namespace v120
{
struct InfoConstants;
}
using InfoConstants = v120::InfoConstants;

namespace chlapi
{
class CHLApi;
}

namespace debug::gui
{
class DebugGuiInterface;
}

namespace filesystem
{
class FileSystemInterface;
}

namespace graphics
{
class RendererInterface;
}

namespace input
{
class GameActionInterface;
class KeyNamesInterface;
}

namespace lhvm
{
class LHVM;
}

namespace online
{
class LanLobbyInterface;
} // namespace online
namespace player_profiles
{
struct Store;
}

namespace resources
{
class ResourcesInterface;
}

namespace windowing
{
class WindowingInterface;
enum class DisplayMode : std::uint8_t;
} // namespace windowing

namespace ecs
{
class Registry;
class MapInterface;
} // namespace ecs

namespace ecs::systems
{
class AdvisorSystemInterface;
class AlignmentSystemInterface;
class AnimalSystemInterface;
class CameraBookmarkSystemInterface;
class CameraPathSystemInterface;
class DayNightClockSystemInterface;
class CinematicDirectorSystemInterface;
class DialogueControlSystemInterface;
class RewardSystemInterface;
class ScriptControlSystemInterface;
class ScreenshotRequestSystemInterface;
class ParticleSystemInterface;
class MistSystemInterface;
class CloudSystemInterface;
class VillageLightSystemInterface;
class VillageTotemSystemInterface;
class ArtefactSystemInterface;
class HeartbeatSystemInterface;
class RenderFrameSystemInterface;
class SkyFrameSystemInterface;
class SkySystemInterface;
class LandAvoidSystemInterface;
class AudioStateInterface;
class SoundTagSystemInterface;
class WorldEffectsInterface;
class WaterRingSystemInterface;
class ChimneySmokeSystemInterface;
class RainSystemInterface;
class VegetationInterface;
class FieldSystemInterface;
class ExplosionSystemInterface;
class ScriptStateInterface;
class ScriptObjectsSystemInterface;
class CameraHelpSystemInterface;
class CameraStackInterface;
class DebugHooksInterface;
class LogOnceInterface;
class DiscipleGlowClockInterface;
class HandTapRegistryInterface;
class VideoSystemInterface;
class DynamicsSystemInterface;
class BuildingDamageSystemInterface;
class WeatherSystemInterface;
class SnowSystemInterface;
class SnowfallSystemInterface;
class CreatureModeSystemInterface;
class CreatureCaveSystemInterface;
class ObjectDrawListSystemInterface;
class PickingSystemInterface;
class AnimatedStaticSystemInterface;
class AppleBarrelSystemInterface;
class EditorSystemInterface;
class FireSystemInterface;
class ForestSystemInterface;
class GameStatsSystemInterface;
class GestureEventsInterface;
class GestureSystemInterface;
class GlintTargetsInterface;
class CreatureSpellBodiesInterface;
class HandGrabSystemInterface;
class HandSystemInterface;
class HelpProfileSystemInterface;
class HelpSpeechSystemInterface;
class HelpTextSystemInterface;
class HighDetailSystemInterface;
class WalkPathSystemInterface;
class SharkSystemInterface;
class DanceSystemInterface;
class AbodeKnockSystemInterface;
class AbodeSoundSystemInterface;
class CameraZoneSystemInterface;
class LandSystemInterface;
class CreatureCarryOverSystemInterface;
class CreatureFizzSystemInterface;
class CreaturePenSystemInterface;
class FireflySystemInterface;
class FishFarmSystemInterface;
class HandDemoSystemInterface;
class InspectorSystemInterface;
class ResourceStoreSystemInterface;
class ScriptHighlightSystemInterface;
class TattooEditorSystemInterface;
class TempleDestructionSystemInterface;
class GameEndSystemInterface;
class NetworkGameSystemInterface;
class ComputerPlayerSystemInterface;
class WorshipSiteSystemInterface;
class ModPreviewsInterface;
class ModLandTexturesInterface;
class ModLoadStepsInterface;
class LandMapsInterface;
class ModScriptsInterface;
class InfluenceSystemInterface;
class InputStateInterface;
class IntroSystemInterface;
class LandBalanceSystemInterface;
class LivingActionSystemInterface;
class MagicShieldSystemInterface;
class MagicSystemInterface;
class MapCellsSystemInterface;
class MapScriptSystemInterface;
class MapShapeProviderInterface;
class MeshBoxProviderInterface;
class MiracleFxSystemInterface;
class ObjectCreationIndexSystemInterface;
class PathfindingSystemInterface;
class PlacementLogInterface;
class ShadowMakingInterface;
class PlayerProfileSystemInterface;
class SaveGameSystemInterface;
class SavePictureSystemInterface;
class CreatureWebPageSystemInterface;
class PlayerSystemInterface;
class ReactionSystemInterface;
class RenderingSystemInterface;
class RoutePlanStateSystemInterface;
class TeleportSystemInterface;
class TempleExteriorSystemInterface;
class TipBubbleSystemInterface;
class ToBeDeletedSystemInterface;
class TornadoSystemInterface;
class TownDesireSystemInterface;
class TownStateSystemInterface;
class TownCellObjectsInterface;
class TownSystemInterface;
class TreeSystemInterface;
class TutorialSkipSystemInterface;
class VillagerBuildingSitesInterface;
class VillagerChildFactoryInterface;
class VillagerDiscipleJobsInterface;
class VillagerFieldsInterface;
class VillagerFishFarmsInterface;
class VillagerRulesInterface;
class VillagerStateSystemInterface;
class VillagerStoresInterface;
class VillagerTentQueriesInterface;
class VillagerWorldQueriesInterface;
class VillagerWorshipCheckInterface;
class VortexSystemInterface;
class WorshipStateInterface;
class CreatureAnimationSystemInterface;
class CreatureMindSystemInterface;
class CreatureLocomotionSystemInterface;
class CreatureHairSystemInterface;
class CreatureAudioSystemInterface;
class CreatureObjectActionSystemInterface;
class CreatureHandSystemInterface;
class CreatureHelpSystemInterface;
class FootprintSystemInterface;
class CreatureSkinSystemInterface;
class CreaturePhysiologySystemInterface;
class LeashSystemInterface;
class CreatureFightSystemInterface;
class TimeSystemInterface;
} // namespace ecs::systems

namespace audio
{
class AudioManagerInterface;
}

// The functions that make and take away the services the Locator holds, for the few files that start or end a game

void InitializeWindow(const std::string& title, int width, int height, windowing::DisplayMode displayMode, uint32_t extraFlags);
/// The game clock, first of all: the engine timer, the audio device and the game read it
void InitializeClock();
/// The names shown for the keys (Locator::keyNames), as the game's input decides; a test's own is kept
void InitializeKeyNames();
/// The state the game keeps for its whole life, made fresh when the Game is made (the script fade, the day / night
/// clock, the map script's globals and the frame count with its screenshot request)
void InitializeGameState();

/// Which start the services are made for
enum class StartKind : uint8_t
{
	/// A Game's own start: every service is made, as it always was
	Launch,
	/// A new game in a process whose first game has ended: what a process makes once is kept
	NewGame,
};
/// The services the simulation needs first of all, with no window, renderer or audio device: the warnings logged once,
/// the profiler, the events, the files and the random numbers. The profiler, the file system and the random number
/// manager are made at a launch, and kept by a new game
void InitializeSimulationCore(StartKind kind);
/// fontHashPermutation: the font cache's glyph hash permutation, drawn right after the atmosphere's start-up, for
/// InitializeSimulation to keep with the resources.
/// The services that show the world, made after the core services: the renderer, the debug GUI and the audio, and the
/// services made among them (the particles, the script state, the world's effects and weather and the physics), then
/// the atmosphere's start-up and the wave device. What a process makes once, the renderer, is made at a launch and kept
/// by a new game
bool InitializeEngine(StartKind kind, GraphicsBackend backend, bool vsync,
                      std::array<uint8_t, 256>& fontHashPermutation) noexcept;
/// The player profiles of the store, read and written through the file system service, made once at a launch, after
/// the game path is known and before InitializeGame; a restart and a new game keep them (a test's fake stays)
void InitializePlayerProfiles(const player_profiles::Store& store);
/// The script machine and the systems of the world; the scripts' native functions and the resources (the asset caches)
/// are made at a launch and kept by a new game, as in InitializeEngine
bool InitializeSimulation(StartKind kind, const std::array<uint8_t, 256>& fontHashPermutation) noexcept;
/// The input's action map, the first of the services of the game on the player's computer
void InitializePlayerInput();
/// The editor and the films, made after the drawing of the world
void InitializeOnlineAndTools();
/// The services of the game on the player's computer, made after the simulation's: the input's action map, the drawing
/// of the world, the editor and the films
void InitializeClient();
/// The game's services: the simulation, then the services of the game on the player's computer
bool InitializeGame(StartKind kind, const std::array<uint8_t, 256>& fontHashPermutation) noexcept;
void InitializeLevel(const std::filesystem::path& path);
/// The same services for a land made in memory, as the testbed's flat land is
void InitializeLevel(const LandData& land);
/// The mods' scripts, started through the mod loader library at start-up; no service when no switched-on mod has any
void InitializeModScripts(ModScriptsLibrary library);

/// What a shutdown takes away
enum class ShutDownScope : uint8_t
{
	/// Everything: the program is ending
	Process,
	/// Only what a game makes, before a new game starts in the same process: the window, the renderer, the file system,
	/// the resources (but for the audio's samples, which the audio's start loads with each game), the configuration,
	/// info.dat's values, the profiler, the clock, the random number manager, the scripts' native functions and the mod
	/// loader's result stay
	Game,
};
/// In the reverse order of their dependencies; a game's shutdown also takes the player system and the map, which a
/// process's shutdown leaves to the end of the program
void ShutDownServices(ShutDownScope scope = ShutDownScope::Process);

struct Locator
{
	using config = entt::locator<EngineConfig>;
	using infoConstants = entt::locator<const InfoConstants>;
	using profiler = entt::locator<Profiler>;
	using workerPools = entt::locator<WorkerPools>;
	using events = entt::locator<EventManager>;
	using windowing = entt::locator<windowing::WindowingInterface>;
	using debugGui = entt::locator<debug::gui::DebugGuiInterface>;
	using filesystem = entt::locator<filesystem::FileSystemInterface>;
	/// The warnings logged once per process, kept for the whole process
	using logOnce = entt::locator<ecs::systems::LogOnceInterface>;
	/// The clock the disciples' glows take their one cell from, kept for the whole process
	using discipleGlowClock = entt::locator<ecs::systems::DiscipleGlowClockInterface>;
	using resources = entt::locator<resources::ResourcesInterface>;
	using gameRandom = entt::locator<GameRandomInterface>;
	using time = entt::locator<ecs::systems::TimeSystemInterface>;
	using particleSystem = entt::locator<ecs::systems::ParticleSystemInterface>;
	using mistSystem = entt::locator<ecs::systems::MistSystemInterface>;
	using cloudSystem = entt::locator<ecs::systems::CloudSystemInterface>;
	using villageLightSystem = entt::locator<ecs::systems::VillageLightSystemInterface>;
	using villageTotemSystem = entt::locator<ecs::systems::VillageTotemSystemInterface>;
	using artefactSystem = entt::locator<ecs::systems::ArtefactSystemInterface>;
	/// The players' heartbeats as the temples' columns of light read them (the guidance's heart beat)
	using heartbeatSystem = entt::locator<ecs::systems::HeartbeatSystemInterface>;
	using renderFrameSystem = entt::locator<ecs::systems::RenderFrameSystemInterface>;
	using skyFrameSystem = entt::locator<ecs::systems::SkyFrameSystemInterface>;
	using landAvoidSystem = entt::locator<ecs::systems::LandAvoidSystemInterface>;
	using debugHooks = entt::locator<ecs::systems::DebugHooksInterface>;
	using scriptState = entt::locator<ecs::systems::ScriptStateInterface>;
	// the objects the scripts hold (raffclar's slot, over our ScriptHeld logic)
	using scriptObjects = entt::locator<ecs::systems::ScriptObjectsSystemInterface>;
	// what the camera lets the player do, as the scripts allow it (raffclar's slot, over our camera help)
	using cameraHelpSystem = entt::locator<ecs::systems::CameraHelpSystemInterface>;
	/// The camera's stack of modes and the camera's models kept under the new player's modes, which lived in the script
	/// camera's state
	using cameraStack = entt::locator<ecs::systems::CameraStackInterface>;
	using handTapRegistry = entt::locator<ecs::systems::HandTapRegistryInterface>;
	using videoSystem = entt::locator<ecs::systems::VideoSystemInterface>;
	using worldEffects = entt::locator<ecs::systems::WorldEffectsInterface>;
	using waterRingSystem = entt::locator<ecs::systems::WaterRingSystemInterface>;
	using chimneySmokeSystem = entt::locator<ecs::systems::ChimneySmokeSystemInterface>;
	using vegetation = entt::locator<ecs::systems::VegetationInterface>;
	using fieldSystem = entt::locator<ecs::systems::FieldSystemInterface>;
	// what explosions leave: the rubble on the land and the camera shaking (raffclar's slot, over our ground marks
	// and camera shakes)
	using explosionSystem = entt::locator<ecs::systems::ExplosionSystemInterface>;
	/// The reward chests the scripts give (raffclar's slot)
	using rewardSystem = entt::locator<ecs::systems::RewardSystemInterface>;
	// the audio service: the functions of Audio.h, over our engine (raffclar's name)
	using audio = entt::locator<audio::AudioManagerInterface>;
	using audioState = entt::locator<ecs::systems::AudioStateInterface>;
	using soundTagSystem = entt::locator<ecs::systems::SoundTagSystemInterface>;
	using dynamicsSystem = entt::locator<ecs::systems::DynamicsSystemInterface>;
	// the broken buildings and the fragments knocked off them (raffclar's slot, over our damage meshes)
	using buildingDamageSystem = entt::locator<ecs::systems::BuildingDamageSystemInterface>;
	using weatherSystem = entt::locator<ecs::systems::WeatherSystemInterface>;
	using snowSystem = entt::locator<ecs::systems::SnowSystemInterface>;
	using snowfallSystem = entt::locator<ecs::systems::SnowfallSystemInterface>;
	using rainSystem = entt::locator<ecs::systems::RainSystemInterface>;
	using terrainSystem = entt::locator<LandIslandInterface>;
	using oceanSystem = entt::locator<OceanInterface>;
	using skySystem = entt::locator<ecs::systems::SkySystemInterface>;
	using camera = entt::locator<Camera>;
	using gameActionSystem = entt::locator<input::GameActionInterface>;
	/// The names shown for the keys, made as the Game is made and kept for the whole process
	using keyNames = entt::locator<input::KeyNamesInterface>;
	using rendereringSystem = entt::locator<ecs::systems::RenderingSystemInterface>;
	using rendererInterface = entt::locator<graphics::RendererInterface>;
	using pickingSystem = entt::locator<ecs::systems::PickingSystemInterface>;
	using editorSystem = entt::locator<ecs::systems::EditorSystemInterface>;
	using creatureModeSystem = entt::locator<ecs::systems::CreatureModeSystemInterface>;
	using creatureCaveSystem = entt::locator<ecs::systems::CreatureCaveSystemInterface>;
	using cameraBookmarkSystem = entt::locator<ecs::systems::CameraBookmarkSystemInterface>;
	using cameraPathSystem = entt::locator<ecs::systems::CameraPathSystemInterface>;
	using livingActionSystem = entt::locator<ecs::systems::LivingActionSystemInterface>;
	using townSystem = entt::locator<ecs::systems::TownSystemInterface>;
	using pathfindingSystem = entt::locator<ecs::systems::PathfindingSystemInterface>;
	using entitiesRegistry = entt::locator<ecs::Registry>;
	using entitiesMap = entt::locator<ecs::MapInterface>;
	using playerSystem = entt::locator<ecs::systems::PlayerSystemInterface>;
	using alignmentSystem = entt::locator<ecs::systems::AlignmentSystemInterface>;
	using influenceSystem = entt::locator<ecs::systems::InfluenceSystemInterface>;
	using handSystem = entt::locator<ecs::systems::HandSystemInterface>;
	using handGrabSystem = entt::locator<ecs::systems::HandGrabSystemInterface>;
	using temple = entt::locator<TempleInteriorInterface>;
	using vm = entt::locator<lhvm::LHVM>;
	using chlapi = entt::locator<chlapi::CHLApi>;
	using villagerFields = entt::locator<ecs::systems::VillagerFieldsInterface>;
	using villagerFishFarms = entt::locator<ecs::systems::VillagerFishFarmsInterface>;
	using villagerBuildingSites = entt::locator<ecs::systems::VillagerBuildingSitesInterface>;
	using villagerStores = entt::locator<ecs::systems::VillagerStoresInterface>;
	using villagerTentQueries = entt::locator<ecs::systems::VillagerTentQueriesInterface>;
	using villagerRules = entt::locator<ecs::systems::VillagerRulesInterface>;
	using villagerWorldQueries = entt::locator<ecs::systems::VillagerWorldQueriesInterface>;
	using villagerWorshipCheck = entt::locator<ecs::systems::VillagerWorshipCheckInterface>;
	using villagerChildFactory = entt::locator<ecs::systems::VillagerChildFactoryInterface>;
	using villagerDiscipleJobs = entt::locator<ecs::systems::VillagerDiscipleJobsInterface>;
	using townCellObjects = entt::locator<ecs::systems::TownCellObjectsInterface>;
	using mapShapeProvider = entt::locator<ecs::systems::MapShapeProviderInterface>;
	using meshBoxProvider = entt::locator<ecs::systems::MeshBoxProviderInterface>;
	using glintTargets = entt::locator<ecs::systems::GlintTargetsInterface>;
	using creatureSpellBodies = entt::locator<ecs::systems::CreatureSpellBodiesInterface>;
	using toBeDeletedSystem = entt::locator<ecs::systems::ToBeDeletedSystemInterface>;
	using objectCreationIndexSystem = entt::locator<ecs::systems::ObjectCreationIndexSystemInterface>;
	using mapCellsSystem = entt::locator<ecs::systems::MapCellsSystemInterface>;
	using objectDrawListSystem = entt::locator<ecs::systems::ObjectDrawListSystemInterface>;
	using animatedStaticSystem = entt::locator<ecs::systems::AnimatedStaticSystemInterface>;
	using appleBarrelSystem = entt::locator<ecs::systems::AppleBarrelSystemInterface>;
	using reactionSystem = entt::locator<ecs::systems::ReactionSystemInterface>;
	using fireSystem = entt::locator<ecs::systems::FireSystemInterface>;
	using forestSystem = entt::locator<ecs::systems::ForestSystemInterface>;
	using treeSystem = entt::locator<ecs::systems::TreeSystemInterface>;
	using landBalanceSystem = entt::locator<ecs::systems::LandBalanceSystemInterface>;
	using animalSystem = entt::locator<ecs::systems::AnimalSystemInterface>;
	/// The shield miracles' objects as the miracles' turn and frame and the reactions reach them; no state of its own
	using magicShieldSystem = entt::locator<ecs::systems::MagicShieldSystemInterface>;
	/// The miracles as the game loop and the tools reach them. It owns their state, which has no slot of its own: the
	/// spells, the magic objects, the hand magic state and the falling spell (SpellStore, MagicObjects, HandMagic and
	/// FallingSpellStore)
	using magicSystem = entt::locator<ecs::systems::MagicSystemInterface>;
	using townStateSystem = entt::locator<ecs::systems::TownStateSystemInterface>;
	using townDesireSystem = entt::locator<ecs::systems::TownDesireSystemInterface>;
	using villagerStateSystem = entt::locator<ecs::systems::VillagerStateSystemInterface>;
	/// The teleport stones and what the tornadoes carry, as the miracles, the villagers and the hand reach them
	using teleportSystem = entt::locator<ecs::systems::TeleportSystemInterface>;
	using tornadoSystem = entt::locator<ecs::systems::TornadoSystemInterface>;
	/// The vortices between the lands (raffclar's slot, over our ECS/Vortex)
	using vortexSystem = entt::locator<ecs::systems::VortexSystemInterface>;
	/// The gestures the hand draws (the gesture system), and where the miracles hear of them (the same system)
	using gestureSystem = entt::locator<ecs::systems::GestureSystemInterface>;
	using gestureEvents = entt::locator<ecs::systems::GestureEventsInterface>;
	using miracleFxSystem = entt::locator<ecs::systems::MiracleFxSystemInterface>;
	using routePlanStateSystem = entt::locator<ecs::systems::RoutePlanStateSystemInterface>;
	/// The things whose pickable geometry changed, for the hand's pick (logic only tells it)
	using placementLog = entt::locator<ecs::systems::PlacementLogInterface>;
	/// (draw only) The order the projected shadows' casters got their shadows in, for the shadow list
	using shadowMaking = entt::locator<ecs::systems::ShadowMakingInterface>;
	using templeExteriorSystem = entt::locator<ecs::systems::TempleExteriorSystemInterface>;
	/// The creatures' systems (emplaced, none called yet; the locomotion one is made again with each land)
	using creatureAnimationSystem = entt::locator<ecs::systems::CreatureAnimationSystemInterface>;
	using creatureMindSystem = entt::locator<ecs::systems::CreatureMindSystemInterface>;
	using creatureLocomotionSystem = entt::locator<ecs::systems::CreatureLocomotionSystemInterface>;
	using creatureHairSystem = entt::locator<ecs::systems::CreatureHairSystemInterface>;
	using creatureAudioSystem = entt::locator<ecs::systems::CreatureAudioSystemInterface>;
	using creatureObjectActionSystem = entt::locator<ecs::systems::CreatureObjectActionSystemInterface>;
	using creatureHandSystem = entt::locator<ecs::systems::CreatureHandSystemInterface>;
	using footprintSystem = entt::locator<ecs::systems::FootprintSystemInterface>;
	using creatureSkinSystem = entt::locator<ecs::systems::CreatureSkinSystemInterface>;
	using creaturePhysiologySystem = entt::locator<ecs::systems::CreaturePhysiologySystemInterface>;
	using leashSystem = entt::locator<ecs::systems::LeashSystemInterface>;
	using creatureFightSystem = entt::locator<ecs::systems::CreatureFightSystemInterface>;
	/// The creatures fizzing out of sight and back in (raffclar's slot and system)
	using creatureFizzSystem = entt::locator<ecs::systems::CreatureFizzSystemInterface>;
	using worshipState = entt::locator<ecs::systems::WorshipStateInterface>;
	using inputState = entt::locator<ecs::systems::InputStateInterface>;
	using gameStatsSystem = entt::locator<ecs::systems::GameStatsSystemInterface>;
	using mapScriptSystem = entt::locator<ecs::systems::MapScriptSystemInterface>;
	/// The answer to the start-of-game question, which the story's scripts ask about, and the player profiles it is
	/// asked from (raffclar's slots, over our flags and our profile's creature file)
	using tutorialSkipSystem = entt::locator<ecs::systems::TutorialSkipSystemInterface>;
	using playerProfileSystem = entt::locator<ecs::systems::PlayerProfileSystemInterface>;
	/// The current profile's saved games: the slots' folders and files, and the safe write of a save's files
	using saveGame = entt::locator<ecs::systems::SaveGameSystemInterface>;
	/// The saved games' pictures of the screen: taken as the player goes into the temple and as the game saves by itself
	using savePictures = entt::locator<ecs::systems::SavePictureSystemInterface>;
	/// The pictures of the player's creature for its web page and their captions, which last as long as the program
	/// (raffclar's slot)
	using creatureWebPageSystem = entt::locator<ecs::systems::CreatureWebPageSystemInterface>;
	/// The help texts' spoken lines the scripts have said (raffclar's slot, over our voices)
	using helpSpeechSystem = entt::locator<ecs::systems::HelpSpeechSystemInterface>;
	/// The help texts the scripts show (raffclar's slot, over our help system's texts)
	using helpTextSystem = entt::locator<ecs::systems::HelpTextSystemInterface>;
	/// The opening's specials the scripts play: the falling light, the chasing camera and the god's hand (raffclar's
	/// slot, over our opening specials)
	using introSystem = entt::locator<ecs::systems::IntroSystemInterface>;
	/// The villagers scripts draw in high detail, such as the opening's family (raffclar's slot, over our SuperVillagers)
	using highDetailSystem = entt::locator<ecs::systems::HighDetailSystemInterface>;
	/// The things the scripts walk along the camera editor's tracks (raffclar's slot, over our walking list)
	using walkPathSystem = entt::locator<ecs::systems::WalkPathSystemInterface>;
	/// The opening's sharks (raffclar's slot, over our sharks)
	using sharkSystem = entt::locator<ecs::systems::SharkSystemInterface>;
	/// The dances: the scripts', the towns' and the worship sites' (raffclar's slot and system)
	using danceSystem = entt::locator<ecs::systems::DanceSystemInterface>;
	/// The help profile: what the player has done, counted for the help (raffclar's slot, over our help profile)
	using helpProfileSystem = entt::locator<ecs::systems::HelpProfileSystemInterface>;
	/// The good advisor's messages about the player's creature (raffclar's slot and system)
	using creatureHelpSystem = entt::locator<ecs::systems::CreatureHelpSystemInterface>;
	/// The did-you-know bubble over the sign last tapped (raffclar's slot, over our bubble)
	using tipBubbleSystem = entt::locator<ecs::systems::TipBubbleSystemInterface>;
	/// The player's two advisors (raffclar's slot, over our advisor spirits)
	using advisorSystem = entt::locator<ecs::systems::AdvisorSystemInterface>;
	// the script fade and the cinema bars (raffclar's slot, over our fade and bars)
	using cinematicDirectorSystem = entt::locator<ecs::systems::CinematicDirectorSystemInterface>;
	// which script task has the dialogue (raffclar's slot, over the owner our help system held)
	using dialogueControlSystem = entt::locator<ecs::systems::DialogueControlSystemInterface>;
	// which script task has the camera and which the game speed (raffclar's slot, over our script camera)
	using scriptControlSystem = entt::locator<ecs::systems::ScriptControlSystemInterface>;
	using dayNightClock = entt::locator<ecs::systems::DayNightClockSystemInterface>;
	using screenshotRequest = entt::locator<ecs::systems::ScreenshotRequestSystemInterface>;
	using resourceStoreSystem = entt::locator<ecs::systems::ResourceStoreSystemInterface>;
	// raffclar's slots whose systems are not ported yet, declared ahead so that porting one does not touch this header
	using abodeKnockSystem = entt::locator<ecs::systems::AbodeKnockSystemInterface>;
	using abodeSoundSystem = entt::locator<ecs::systems::AbodeSoundSystemInterface>;
	using cameraZoneSystem = entt::locator<ecs::systems::CameraZoneSystemInterface>;
	using landSystem = entt::locator<ecs::systems::LandSystemInterface>;
	using creatureCarryOverSystem = entt::locator<ecs::systems::CreatureCarryOverSystemInterface>;
	using creaturePenSystem = entt::locator<ecs::systems::CreaturePenSystemInterface>;
	using fireflySystem = entt::locator<ecs::systems::FireflySystemInterface>;
	using fishFarmSystem = entt::locator<ecs::systems::FishFarmSystemInterface>;
	using handDemoSystem = entt::locator<ecs::systems::HandDemoSystemInterface>;
	using inspector = entt::locator<ecs::systems::InspectorSystemInterface>;
	using scriptHighlightSystem = entt::locator<ecs::systems::ScriptHighlightSystemInterface>;
	using tattooEditorSystem = entt::locator<ecs::systems::TattooEditorSystemInterface>;
	using templeDestructionSystem = entt::locator<ecs::systems::TempleDestructionSystemInterface>;
	using gameEndSystem = entt::locator<ecs::systems::GameEndSystemInterface>;
	/// The network game of this computer, which a join gives its link to the host
	using networkGame = entt::locator<ecs::systems::NetworkGameSystemInterface>;
	/// The local network's lobby that the multiplayer screens list the games of; none without a transport
	using lanLobby = entt::locator<online::LanLobbyInterface>;
	using computerPlayerSystem = entt::locator<ecs::systems::ComputerPlayerSystemInterface>;
	using worshipSiteSystem = entt::locator<ecs::systems::WorshipSiteSystemInterface>;
	/// only when the mod loader library was loaded at start-up
	using modLoader = entt::locator<ModLoaderStatus>;
	/// only when the mod loader library was loaded and a switched-on mod has scripts
	using modScripts = entt::locator<ecs::systems::ModScriptsInterface>;
	/// The previews of the mods' list settings, by name; there only with the mods' scripts
	using modPreviews = entt::locator<ecs::systems::ModPreviewsInterface>;
	/// the retexture mod's lands source (sdk.define.retexture): there only with such a mod on and its lands switch on
	using modLandTextures = entt::locator<ecs::systems::ModLandTexturesInterface>;
	/// The mods' work behind the loading screen (ModLoadStepsInterface.h): there only with the mods' scripts
	using modLoadSteps = entt::locator<ecs::systems::ModLoadStepsInterface>;
	/// The land's maps the mods read (LandMapsInterface.h), made at each land's and saved game's load: there only with
	/// the mods' scripts
	using landMaps = entt::locator<ecs::systems::LandMapsInterface>;
};
} // namespace openblack
