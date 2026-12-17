/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "ModScripts.h"

#include <charconv>
#include <cmath>
#include <cstdint>

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include <LNDFile.h>
#include <glm/vec3.hpp>
#include <spdlog/spdlog.h>

#include "3D/AllMeshes.h"
#include "3D/DayNightClock.h"
#include "3D/L3DMesh.h"
#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "3D/ModModel.h"
#include "3D/SkyType.h"
#include "Audio/Audio.h"
#include "Audio/Codec/MpegAudio.h"
#include "Audio/SoundMap.h"
#include "Common/GameRandom.h"
#include "Common/HelpText.h"
#include "Debug/FrameCounter.h"
#include "ECS/AnimalAI.h"
#include "ECS/AnimalTraits.h"
#include "ECS/Archetypes/AbodeArchetype.h"
#include "ECS/Archetypes/AnimalArchetype.h"
#include "ECS/Archetypes/MobileObjectArchetype.h"
#include "ECS/Archetypes/MobileStaticArchetype.h"
#include "ECS/BuildingSites.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/AnimalBrain.h"
#include "ECS/Components/BuildingSite.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/DrawMesh.h"
#include "ECS/Components/Flock.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Mobile.h"
#include "ECS/Components/ModAttached.h"
#include "ECS/Components/ModDrawnDepth.h"
#include "ECS/Components/ModOwner.h"
#include "ECS/Components/ModSent.h"
#include "ECS/Components/ModState.h"
#include "ECS/Components/ModVariant.h"
#include "ECS/Components/ModelSlots.h"
#include "ECS/Components/Town.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Villager.h"
#include "ECS/Flocks.h"
#include "ECS/LandPrints.h"
#include "ECS/MapCells.h"
#include "ECS/PlayerColours.h"
#include "ECS/Registry.h"
#include "ECS/ScriptHeld.h"
#include "ECS/StoragePitStore.h"
#include "ECS/Systems/DayNightClockSystemInterface.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/Systems/Implementations/VillagerScript.h"
#include "ECS/Systems/LivingActionSystemInterface.h"
#include "ECS/Systems/ModLandTexturesInterface.h"
#include "ECS/Systems/ModLoadStepsInterface.h"
#include "ECS/TerrainMaterial.h"
#include "ECS/ToBeDeleted.h"
#include "ECS/Town/TownQueries.h"
#include "ECS/Villager/VillagerCore.h"
#include "ECS/Villager/VillagerDisciple.h"
#include "EngineConfig.h"
#include "FileSystem/FileSystemInterface.h"
#include "GameClock.h"
#include "Graphics/RendererInterface.h"
#include "Gui/TextDatabase.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "ModAttach.h"
#include "ModData.h"
#include "ModGround.h"
#include "ModLoaderStatus.h"
#include "ModLooks.h"
#include "ModPlantsLand.h"
#include "ModSettingsFile.h"
#include "ModStateFile.h"
#include "ModWorldReads.h"
#include "Resources/Loaders.h"
#include "Resources/ResourceManager.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack;
using namespace openblack::ecs::systems;

ModScripts::ModScripts(ModScriptsLibrary library)
    : _library(std::move(library))
{
	_host = ModSdkHost {
	    .context = this,
	    .log = &Log,
	    .gameRandom = &GameRandom,
	    .localRandom = &LocalRandom,
	    .replaceMesh = &ReplaceMesh,
	    .towns = &Towns,
	    .getField = &GetField,
	    .setField = &SetField,
	    .removeComponent = &RemoveComponent,
	    .makeVariant = &MakeVariant,
	    .setSlot = &SetSlot,
	    .setMaterial = &SetMaterial,
	    .makeFlock = &MakeFlock,
	    .joinFlock = &JoinFlock,
	    .landNumber = &LandNumber,
	    .landSide = &LandSide,
	    .kindOf = &KindOf,
	    .flockOf = &FlockOf,
	    .placeOf = &PlaceOf,
	    .groundAt = &GroundAt,
	    .storesOf = &StoresOf,
	    .changeStores = &ChangeStores,
	    .moveStores = &MoveStores,
	    .sendThing = &SendThing,
	    .releaseThing = &ReleaseThing,
	    .jobOf = &JobOf,
	    .setJob = &SetJob,
	    .lookMesh = &LookMesh,
	    .setOwner = &SetOwner,
	    .ownerOf = &OwnerOf,
	    .eachOwned = &EachOwned,
	    .flockMembers = &FlockMembers,
	    .buildVariant = &BuildVariant,
	    .buildingOf = &BuildingOf,
	    .residentsOf = &ResidentsOf,
	    .workersOf = &WorkersOf,
	    .homeOf = &HomeOf,
	    .setInfo = &SetInfo,
	    .makeObject = &MakeObject,
	    .attach = &Attach,
	    .detach = &Detach,
	    .language = &Language,
	    .readAt = &ReadAt,
	    .setDrawnDepth = &SetDrawnDepth,
	    .removeThing = &RemoveThing,
	};
	if (_library.start != nullptr)
	{
		_scripts = _library.start(_library.modsFolder.c_str(), &_host);
	}
	AddScriptLoadSteps();
}

void ModScripts::AddScriptLoadSteps()
{
	// the load steps the mods' control stages declared (sdk.ui.load_step), each run through the library behind the
	// loading screen; there are none without mods
	if (_scripts == nullptr || _library.eachLoadStep == nullptr || _library.runLoadStep == nullptr ||
	    !Locator::modLoadSteps::has_value())
	{
		return;
	}
	struct Declared
	{
		std::string mod;
		int step;
		std::string label;
		int phase;
	};
	std::vector<Declared> declared;
	_library.eachLoadStep(
	    _scripts,
	    [](const char* modId, int step, const char* label, int phase, void* context) {
		    static_cast<std::vector<Declared>*>(context)->push_back(
		        {.mod = modId, .step = step, .label = label != nullptr ? label : "", .phase = phase});
	    },
	    &declared);
	for (auto& one : declared)
	{
		const auto phase = one.phase == 0 ? ModLoadPhase::Start : one.phase == 2 ? ModLoadPhase::Camera : ModLoadPhase::Land;
		std::u16string name = gui::ToUtf16(one.mod);
		if (Locator::modLoader::has_value())
		{
			for (const auto& mod : Locator::modLoader::value().mods)
			{
				if (mod.id == one.mod && !mod.name.empty())
				{
					name = gui::ToUtf16(mod.name);
				}
			}
		}
		Locator::modLoadSteps::value().Add(
		    {.mod = one.mod,
		     .name = std::move(name),
		     .label = gui::ToUtf16(one.label),
		     .phase = phase,
		     .run =
		         [this, mod = one.mod, step = one.step](ModLoadProgress& progress) {
			         const int result = _scripts != nullptr
			                                ? _library.runLoadStep(_scripts, mod.c_str(), step, &progress.done, &progress.total)
			                                : -1;
			         if (result < 0)
			         {
				         throw std::runtime_error("its script failed");
			         }
			         return result == 1;
		         },
		     .once = phase == ModLoadPhase::Start});
	}
}

ModScripts::~ModScripts()
{
	// the registry may outlive the service: its listeners go with it
	DisconnectThingEvents();
	if (_scripts != nullptr && _library.stop != nullptr)
	{
		_library.stop(_scripts);
	}
}

size_t ModScripts::ScriptModCount() const
{
	if (_scripts == nullptr || _library.count == nullptr)
	{
		return 0;
	}
	return static_cast<size_t>(std::max(_library.count(_scripts), 0));
}

namespace
{
// one line of the mods' log (defined below)
void LogLine(const std::string& line);
} // namespace

void ModScripts::Turn(uint32_t turn)
{
	if (_scripts == nullptr)
	{
		return;
	}
	ConnectThingEvents();
	// the river beds as this turn's reads of the land see them (one walk of the streams a turn, not one a read)
	_riverBedsNow = ecs::land_prints::RiverBedsToken();
	// the ambiences let go as the audio device closed, made again on the device open now
	if (_ambiencesLost)
	{
		_ambiencesLost = false;
		LoadAmbiences();
	}
	// the mods' ambiences follow the game's atmos zones, a step each turn (listening only)
	if (_ambiences != nullptr && _ambiences->Count() > 0)
	{
		constexpr double k_TurnSeconds = 0.1;
		constexpr float k_MostVolume = 127.0f;
		_ambienceSeconds += k_TurnSeconds;
		for (const auto& line :
		     _ambiences->Turn(audio::sound_map::GetVolumes(), sky_type::Frame(),
		                      static_cast<float>(audio::SampleMainVolume()) / k_MostVolume, _ambienceSeconds))
		{
			LogLine(line);
		}
	}
	// a sent thing whose walk the game broke (a reaction, the hand) is lost to its mod, which may send it again
	CheckSentWalks();
	_decides = _library.decide != nullptr && _library.wantsEvent != nullptr &&
	           _library.wantsEvent(_scripts, k_ModSdkEventDecide, "villager") != 0;
	_ates = _library.runEvent != nullptr && _library.wantsEvent != nullptr &&
	        _library.wantsEvent(_scripts, k_ModSdkEventAte, "villager") != 0;
	for (size_t p = 0; p < _modifies.size(); ++p)
	{
		_modifies.at(p) = _library.modify != nullptr && _library.wantsEvent != nullptr &&
		                  _library.wantsEvent(_scripts, k_ModSdkEventModify, k_ModSdkModifyPoints.at(p)) != 0;
	}
	// the variants' traits first, as the game's own logic of their things
	ecs::animal_traits::ProcessTraits(_variants);
	CheckDay();
	CheckBuilt();
	FollowAttached();
	// the events as they happened; those the handlers' own changes make wait for the next step
	if (_library.runEvent != nullptr)
	{
		for (const auto& event : std::exchange(_events, {}))
		{
			const bool sent = event.event == k_ModSdkEventArrived || event.event == k_ModSdkEventLost;
			const char* kind = sent                              ? event.mod.c_str()
			                   : event.event == k_ModSdkEventDay ? ""
			                                                     : k_ModSdkEventKinds.at(event.kind);
			_library.runEvent(_scripts, event.event, kind, event.thing, event.value,
			                  event.whyText.empty() ? k_ModSdkEventWhy.at(event.why) : event.whyText.c_str());
		}
	}
	// from the land's first step on, what is made or goes is in play
	constexpr size_t k_Play = 2;
	_why = k_Play;
	if (_library.runTurn != nullptr)
	{
		_library.runTurn(_scripts, turn);
	}
}

void ModScripts::AudioClosing()
{
	// their sources and buffers are the closing device's: deleted on it while it is open, none kept for the next
	if (_ambiences != nullptr)
	{
		_ambiences->Clear();
		_ambiencesLost = true;
	}
}

void ModScripts::LandCleared()
{
	_why = 0;
	_events.clear();
	_unbuilt.clear();
	_thingInfo.clear();
	_lastHour.reset();
	_day = 0;
}

namespace
{
/// The component that makes a thing of each kind of k_ModSdkEventKinds
template <size_t Kind>
using KindComponent =
    std::tuple_element_t<Kind, std::tuple<ecs::components::Animal, ecs::components::Villager, ecs::components::Abode,
                                          ecs::components::Tree, ecs::components::Creature>>;
static_assert(k_ModSdkEventKinds.size() == 5);
} // namespace

template <int Event, size_t Kind>
void ModScripts::OnThing(entt::registry& /*registry*/, entt::entity entity)
{
	_events.push_back({.event = Event, .kind = Kind, .thing = static_cast<uint32_t>(entity), .value = 0, .why = _why});
}

void ModScripts::ConnectThingEvents()
{
	if (!Locator::entitiesRegistry::has_value() || _library.wantsEvent == nullptr)
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	// the things the mods sent, whose going is a loss (idempotent too)
	registry.OnDestroy<ecs::components::ModSent>().connect<&ModScripts::OnSentGone>(*this);
	[&]<size_t... Kinds>(std::index_sequence<Kinds...>) {
		(
		    [&] {
			    using Component = KindComponent<Kinds>;
			    // entt's sink connect leaves one connection of the same listener: connecting again is idempotent
			    if (_library.wantsEvent(_scripts, k_ModSdkEventMade, k_ModSdkEventKinds.at(Kinds)) != 0)
			    {
				    registry.OnConstruct<Component>().template connect<&ModScripts::OnThing<k_ModSdkEventMade, Kinds>>(*this);
			    }
			    if (_library.wantsEvent(_scripts, k_ModSdkEventGone, k_ModSdkEventKinds.at(Kinds)) != 0)
			    {
				    registry.OnDestroy<Component>().template connect<&ModScripts::OnThing<k_ModSdkEventGone, Kinds>>(*this);
			    }
		    }(),
		    ...);
	}(std::make_index_sequence<k_ModSdkEventKinds.size()> {});
}

void ModScripts::DisconnectThingEvents()
{
	if (!Locator::entitiesRegistry::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	registry.OnDestroy<ecs::components::ModSent>().disconnect<&ModScripts::OnSentGone>(*this);
	[&]<size_t... Kinds>(std::index_sequence<Kinds...>) {
		(
		    [&] {
			    using Component = KindComponent<Kinds>;
			    registry.OnConstruct<Component>().template disconnect<&ModScripts::OnThing<k_ModSdkEventMade, Kinds>>(*this);
			    registry.OnDestroy<Component>().template disconnect<&ModScripts::OnThing<k_ModSdkEventGone, Kinds>>(*this);
		    }(),
		    ...);
	}(std::make_index_sequence<k_ModSdkEventKinds.size()> {});
}

void ModScripts::CheckDay()
{
	if (!Locator::dayNightClock::has_value() || _library.wantsEvent == nullptr ||
	    _library.wantsEvent(_scripts, k_ModSdkEventDay, "") == 0)
	{
		return;
	}
	// a day begins as the clock runs on past midnight, from the evening into the morning; a script's jump back in the
	// same day is not one
	constexpr float k_Evening = 18.0f;
	constexpr float k_Morning = 6.0f;
	const float hour = Locator::dayNightClock::value().Clock().GetVisualTime();
	if (_lastHour.has_value() && *_lastHour >= k_Evening && hour < k_Morning)
	{
		++_day;
		_events.push_back({.event = k_ModSdkEventDay, .kind = 0, .thing = 0, .value = _day, .why = _why});
	}
	_lastHour = hour;
}

void ModScripts::Log(void* /*context*/, const char* modId, const char* line)
{
	if (const auto logger = spdlog::get("game"); logger != nullptr)
	{
		SPDLOG_LOGGER_INFO(logger, "Mods: {}: {}", modId != nullptr ? modId : "", line != nullptr ? line : "");
	}
	// the mod's own lines, its prints and its scripts' errors, for the debug Mods window
	if (Locator::modLoader::has_value())
	{
		const std::string text = line != nullptr ? line : "";
		Locator::modLoader::value().log.Add(modId != nullptr ? modId : "", mod_log::SeverityOf(text), text);
	}
}

const char* ModScripts::Language(void* /*context*/)
{
	// the game's language as it chooses it (its Country.txt), named as the mods' text files are; English without it
	if (!Locator::filesystem::has_value() || !Locator::scriptState::has_value())
	{
		return "en";
	}
	// the codes are literals, so their text ends with a zero
	return helptext::LanguageCode(helptext::Language()).data();
}

uint32_t ModScripts::GameRandom(void* /*context*/, uint32_t n)
{
	return Locator::gameRandom::has_value() ? game_random::GameRand(n) : 0;
}

uint32_t ModScripts::LocalRandom(void* /*context*/, uint32_t n)
{
	return Locator::gameRandom::has_value() ? game_random::LocalRand(static_cast<int32_t>(n)) : 0;
}

int ModScripts::ReplaceMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int ownCollision)
{
	auto& self = *static_cast<ModScripts*>(context);
	if (modId == nullptr || baseMesh == nullptr || modMesh == nullptr)
	{
		return 1;
	}
	const std::string_view name(baseMesh);
	// by its name, or by its number among the pack's meshes
	auto found = std::ranges::find_if(k_MeshNames, [name](const std::string& mesh) { return mesh == name; });
	uint32_t number = 0;
	if (const auto [end, failed] = std::from_chars(name.data(), name.data() + name.size(), number);
	    found == k_MeshNames.end() && failed == std::errc {} && end == name.data() + name.size() && number < k_MeshNames.size())
	{
		found = k_MeshNames.begin() + number;
	}
	if (found == k_MeshNames.end())
	{
		return 1;
	}
	self._meshReplacements.push_back(MeshReplacement {
	    .mod = modId,
	    .baseMesh = static_cast<uint32_t>(std::distance(k_MeshNames.begin(), found)),
	    .modMesh = modMesh,
	    .ownCollision = ownCollision != 0,
	});
	// the drawing of a replaced mesh comes with the SDK's stage (a); until then the request is kept and said
	Log(context, modId, (std::string("asks for ") + baseMesh + " to be drawn as " + modMesh).c_str());
	return 0;
}

int ModScripts::LookMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int share)
{
	auto& self = *static_cast<ModScripts*>(context);
	if (modId == nullptr || baseMesh == nullptr || modMesh == nullptr || share < 1 || share > 99)
	{
		return 1;
	}
	const std::string_view name(baseMesh);
	const auto found = std::ranges::find_if(k_MeshNames, [name](const std::string& mesh) { return mesh == name; });
	if (found == k_MeshNames.end())
	{
		return 1;
	}
	self._meshReplacements.push_back(MeshReplacement {
	    .mod = modId,
	    .baseMesh = static_cast<uint32_t>(std::distance(k_MeshNames.begin(), found)),
	    .modMesh = modMesh,
	    .share = static_cast<uint8_t>(share),
	});
	Log(context, modId,
	    (std::string("asks for ") + std::to_string(share) + "% of " + baseMesh + " to be drawn as " + modMesh).c_str());
	return 0;
}

namespace
{
/// The thing a handle names, when it is still there
std::optional<entt::entity> LiveThing(uint32_t thing)
{
	if (!Locator::entitiesRegistry::has_value())
	{
		return std::nullopt;
	}
	const auto entity = static_cast<entt::entity>(thing);
	if (!Locator::entitiesRegistry::value().Valid(entity))
	{
		return std::nullopt;
	}
	return entity;
}

void LogLine(const std::string& line)
{
	if (const auto logger = spdlog::get("game"); logger != nullptr)
	{
		SPDLOG_LOGGER_INFO(logger, "Mods: {}", line);
	}
	// for the debug Mods window, under the mod it names first, else the loader's own
	if (Locator::modLoader::has_value())
	{
		auto& status = Locator::modLoader::value();
		std::vector<std::string> ids;
		ids.reserve(status.mods.size());
		std::ranges::transform(status.mods, std::back_inserter(ids), &ModLoaderMod::id);
		status.log.Add(mod_log::ModOf(line, ids), mod_log::SeverityOf(line), line);
	}
}
} // namespace

void ModScripts::Towns(void* /*context*/, void (*each)(uint32_t thing, void* eachContext), void* eachContext)
{
	if (each == nullptr || !Locator::entitiesRegistry::has_value())
	{
		return;
	}
	Locator::entitiesRegistry::value().Each<const ecs::components::Town>(
	    [each, eachContext](entt::entity town, const ecs::components::Town& /*component*/) {
		    each(static_cast<uint32_t>(town), eachContext);
	    });
}

int ModScripts::GetField(void* /*context*/, uint32_t thing, uint32_t component, uint32_t field, int64_t* value)
{
	const auto entity = LiveThing(thing);
	if (!entity.has_value() || value == nullptr)
	{
		return 0;
	}
	const auto* state = Locator::entitiesRegistry::value().TryGet<ecs::components::ModState>(*entity);
	if (state == nullptr)
	{
		return 0;
	}
	const auto found = state->components.find(component);
	if (found == state->components.end() || field >= found->second.size())
	{
		return 0;
	}
	*value = found->second[field];
	return 1;
}

int ModScripts::SetField(void* /*context*/, uint32_t thing, uint32_t component, uint32_t fields, uint32_t field, int64_t value)
{
	const auto entity = LiveThing(thing);
	if (!entity.has_value() || field >= fields)
	{
		return 1;
	}
	auto& registry = Locator::entitiesRegistry::value();
	auto* state = registry.TryGet<ecs::components::ModState>(*entity);
	if (state == nullptr)
	{
		state = &registry.AssignOrReplaceState<ecs::components::ModState>(*entity);
	}
	auto& values = state->components[component];
	values.resize(fields, 0);
	values[field] = value;
	return 0;
}

int ModScripts::RemoveComponent(void* /*context*/, uint32_t thing, uint32_t component)
{
	const auto entity = LiveThing(thing);
	if (!entity.has_value())
	{
		return 1;
	}
	auto& registry = Locator::entitiesRegistry::value();
	if (auto* state = registry.TryGet<ecs::components::ModState>(*entity); state != nullptr)
	{
		state->components.erase(component);
		if (state->components.empty())
		{
			registry.RemoveState<ecs::components::ModState>(*entity);
		}
	}
	return 0;
}

std::string ModScripts::SaveState(const std::unordered_map<entt::entity, uint32_t>& numbers, uint64_t worldHash) const
{
	mod_state::File file {.world = worldHash};
	if (_scripts == nullptr)
	{
		return mod_state::Write(std::move(file));
	}
	if (_library.eachMod != nullptr)
	{
		_library.eachMod(
		    _scripts,
		    [](const char* modId, const char* version, void* context) {
			    static_cast<mod_state::File*>(context)->mods.emplace_back(modId, version);
		    },
		    &file);
	}
	if (_library.saveRecords != nullptr)
	{
		_library.saveRecords(
		    _scripts,
		    [](const char* modId, const char* key, int kind, int64_t number, const char* text, void* context) {
			    static_cast<mod_state::File*>(context)->records.push_back(
			        {.mod = modId, .key = key, .kind = kind, .number = number, .text = text});
		    },
		    &file);
	}
	if (_library.eachComponent != nullptr)
	{
		_library.eachComponent(
		    _scripts,
		    [](uint32_t /*index*/, const char* id, const char* fields, void* context) {
			    mod_state::Component component {.id = id};
			    std::string_view names(fields);
			    while (!names.empty())
			    {
				    const auto space = names.find(' ');
				    component.fields.emplace_back(names.substr(0, space));
				    names = space == std::string_view::npos ? std::string_view {} : names.substr(space + 1);
			    }
			    static_cast<mod_state::File*>(context)->components.push_back(std::move(component));
		    },
		    &file);
	}
	// the play settings the game started with, fixed for it
	for (const auto& setting : Settings())
	{
		if (setting.play)
		{
			file.settings.push_back({.mod = setting.mod, .name = setting.name, .value = setting.value});
		}
	}
	size_t unsaved = 0;
	if (Locator::entitiesRegistry::has_value())
	{
		Locator::entitiesRegistry::value().Each<const ecs::components::ModState>(
		    [&](entt::entity entity, const ecs::components::ModState& state) {
			    const auto number = numbers.find(entity);
			    if (number == numbers.end())
			    {
				    ++unsaved;
				    return;
			    }
			    for (const auto& [index, values] : state.components)
			    {
				    if (index < file.components.size())
				    {
					    file.components[index].values.push_back({.object = number->second, .fields = values});
				    }
			    }
		    });
	}
	if (unsaved > 0)
	{
		LogLine(std::to_string(unsaved) + " things with mod components are not in the world file: left out of the save");
	}
	if (Locator::entitiesRegistry::has_value())
	{
		Locator::entitiesRegistry::value().Each<const ecs::components::ModelSlots>(
		    [&](entt::entity entity, const ecs::components::ModelSlots& slots) {
			    const auto number = numbers.find(entity);
			    if (number == numbers.end())
			    {
				    return;
			    }
			    for (const auto& [part, choice] : slots.choices.slots)
			    {
				    file.choices.push_back({.object = number->second, .slot = true, .part = part, .choice = choice});
			    }
			    for (const auto& [part, choice] : slots.choices.materials)
			    {
				    file.choices.push_back({.object = number->second, .slot = false, .part = part, .choice = choice});
			    }
		    });
		Locator::entitiesRegistry::value().Each<const ecs::components::ModVariant>(
		    [&](entt::entity entity, const ecs::components::ModVariant& variant) {
			    const auto number = numbers.find(entity);
			    if (number != numbers.end() && variant.index < _variants.size() && _variants[variant.index].current)
			    {
				    file.variants.push_back(
				        {.object = number->second, .id = _variants[variant.index].id, .size = variant.size});
			    }
		    });
		// the things the mods attached, by both their numbers; one whose living the save does not hold is left out
		Locator::entitiesRegistry::value().Each<const ecs::components::ModAttached>(
		    [&](entt::entity entity, const ecs::components::ModAttached& attached) {
			    const auto number = numbers.find(entity);
			    const auto living = numbers.find(attached.living);
			    if (number != numbers.end() && living != numbers.end())
			    {
				    file.attached.push_back({.object = number->second,
				                             .mod = attached.mod,
				                             .living = living->second,
				                             .across = std::lround(attached.offset.x * 1000.0f),
				                             .ahead = std::lround(attached.offset.y * 1000.0f)});
			    }
		    });
		// the things the mods gave owners, by both their numbers; one whose owner the save does not hold is left out
		Locator::entitiesRegistry::value().Each<const ecs::components::ModOwner>(
		    [&](entt::entity entity, const ecs::components::ModOwner& owned) {
			    const auto number = numbers.find(entity);
			    const auto owner = numbers.find(owned.owner);
			    if (number != numbers.end() && owner != numbers.end())
			    {
				    file.owners.push_back({.object = number->second, .mod = owned.mod, .owner = owner->second});
			    }
		    });
		// the things the mods sent, and whether they had arrived
		Locator::entitiesRegistry::value().Each<const ecs::components::ModSent>(
		    [&](entt::entity entity, const ecs::components::ModSent& sent) {
			    const auto number = numbers.find(entity);
			    if (number != numbers.end() && !sent.released)
			    {
				    file.sent.push_back({.object = number->second, .mod = sent.mod, .arrived = sent.arrived});
			    }
		    });
	}
	return mod_state::Write(std::move(file));
}

void ModScripts::LoadState(std::string_view text, const std::function<entt::entity(uint32_t)>& entityOf, uint64_t worldHash)
{
	// the things the load made, and those it makes until the land's first step, are the load's
	constexpr size_t k_Load = 1;
	for (auto& event : _events)
	{
		event.why = event.why == 0 ? k_Load : event.why;
	}
	_why = _why == 0 ? k_Load : _why;
	// the mods' records are the game's: those of the game played before go with every load, also one whose save has no
	// mod state (saved without mods) or one that is left out, so a mod tells a loaded game by its record
	if (_scripts != nullptr && _library.clearRecords != nullptr)
	{
		_library.clearRecords(_scripts);
	}
	if (text.empty())
	{
		return;
	}
	auto file = mod_state::Read(text);
	if (!file.has_value())
	{
		LogLine("the saved game's mod state does not read: left out");
		return;
	}
	if (file->world != worldHash)
	{
		LogLine("the saved game's mod state belongs to another world file: left out");
		return;
	}
	if (_scripts == nullptr)
	{
		return;
	}
	// how the save's mods differ from those running now was asked about before the load began (the game's check of
	// the saved mods); the load goes on with what reads
	// the play settings the save was made with
	for (const auto& setting : file->settings)
	{
		if (_library.setSetting == nullptr ||
		    _library.setSetting(_scripts, setting.mod.c_str(), setting.name.c_str(), setting.value) != 0)
		{
			LogLine("the saved game's setting " + setting.mod + ":" + setting.name + " is not one of a mod's now: left out");
		}
	}
	for (const auto& record : file->records)
	{
		if (_library.loadRecord == nullptr || _library.loadRecord(_scripts, record.mod.c_str(), record.key.c_str(), record.kind,
		                                                          record.number, record.text.c_str()) != 0)
		{
			LogLine("the saved game was made with mod " + record.mod + ", which does not run now: its record is left out");
		}
	}
	if (!LoadComponents(*file, entityOf))
	{
		return;
	}
	LoadThings(*file, entityOf);
}

bool ModScripts::LoadComponents(const mod_state::File& file, const std::function<entt::entity(uint32_t)>& entityOf)
{
	// the components declared now, by id, with their fields' names
	std::vector<mod_state::Component> declared;
	if (_library.eachComponent != nullptr)
	{
		_library.eachComponent(
		    _scripts,
		    [](uint32_t /*index*/, const char* id, const char* fields, void* context) {
			    mod_state::Component component {.id = id};
			    std::string_view names(fields);
			    while (!names.empty())
			    {
				    const auto space = names.find(' ');
				    component.fields.emplace_back(names.substr(0, space));
				    names = space == std::string_view::npos ? std::string_view {} : names.substr(space + 1);
			    }
			    static_cast<std::vector<mod_state::Component>*>(context)->push_back(std::move(component));
		    },
		    &declared);
	}
	if (!Locator::entitiesRegistry::has_value())
	{
		return false;
	}
	auto& registry = Locator::entitiesRegistry::value();
	size_t lost = 0;
	for (const auto& saved : file.components)
	{
		const auto now = std::ranges::find_if(declared, [&saved](const mod_state::Component& c) { return c.id == saved.id; });
		if (now == declared.end())
		{
			LogLine("the saved game's mod component " + saved.id + " is declared by no mod that runs now: left out");
			continue;
		}
		const auto index = static_cast<uint32_t>(std::distance(declared.begin(), now));
		for (const auto& value : saved.values)
		{
			const auto entity = entityOf(value.object);
			if (entity == entt::null || !registry.Valid(entity))
			{
				++lost;
				continue;
			}
			auto* state = registry.TryGet<ecs::components::ModState>(entity);
			if (state == nullptr)
			{
				state = &registry.AssignOrReplaceState<ecs::components::ModState>(entity);
			}
			// the fields by their names, so that a field the mod added since starts at 0 and one it took out goes
			auto& fields = state->components[index];
			fields.assign(now->fields.size(), 0);
			for (size_t i = 0; i < saved.fields.size(); ++i)
			{
				if (const auto at = std::ranges::find(now->fields, saved.fields[i]); at != now->fields.end())
				{
					fields[static_cast<size_t>(std::distance(now->fields.begin(), at))] = value.fields[i];
				}
			}
		}
	}
	if (lost > 0)
	{
		LogLine(std::to_string(lost) + " mod components were on things the load did not make: left out");
	}
	return true;
}

void ModScripts::LoadThings(const mod_state::File& file, const std::function<entt::entity(uint32_t)>& entityOf)
{
	auto& registry = Locator::entitiesRegistry::value();
	// the things that are variants, by the variants' ids now; one no mod makes now stays its base kind
	size_t unknown = 0;
	for (const auto& saved : file.variants)
	{
		const auto now = std::ranges::find_if(
		    _variants, [&saved](const mod_data::Variant& made) { return made.current && made.id == saved.id; });
		const auto entity = entityOf(saved.object);
		if (now == _variants.end() || entity == entt::null || !registry.Valid(entity))
		{
			++unknown;
			continue;
		}
		const auto index = static_cast<uint32_t>(std::distance(_variants.begin(), now));
		// its own size as saved (its scale, saved in the world file, has it already)
		registry.AssignOrReplaceState<ecs::components::ModVariant>(entity, index, saved.size);
		LookAsVariant(entity, index);
	}
	if (unknown > 0)
	{
		LogLine(std::to_string(unknown) + " things of the saved game's variants are of none made now, or were not made by "
		                                  "the load: left their base kinds");
	}
	// the things the mods had attached, to their livings again
	for (const auto& saved : file.attached)
	{
		const auto entity = entityOf(saved.object);
		const auto living = entityOf(saved.living);
		if (entity != entt::null && registry.Valid(entity) && living != entt::null && registry.Valid(living))
		{
			registry.AssignOrReplaceState<ecs::components::ModAttached>(
			    entity, ecs::components::ModAttached {.mod = saved.mod,
			                                          .living = living,
			                                          .offset = glm::vec2(static_cast<float>(saved.across) / 1000.0f,
			                                                              static_cast<float>(saved.ahead) / 1000.0f)});
		}
	}
	// the things the mods had given owners, with their owners again
	for (const auto& saved : file.owners)
	{
		const auto entity = entityOf(saved.object);
		const auto owner = entityOf(saved.owner);
		if (entity != entt::null && registry.Valid(entity) && owner != entt::null && registry.Valid(owner))
		{
			registry.AssignOrReplaceState<ecs::components::ModOwner>(
			    entity, ecs::components::ModOwner {.mod = saved.mod, .owner = owner});
		}
	}
	// the things the mods had sent, sent again as they were: their walks are the saved game's own
	for (const auto& saved : file.sent)
	{
		const auto entity = entityOf(saved.object);
		if (entity != entt::null && registry.Valid(entity))
		{
			registry.AssignOrReplaceState<ecs::components::ModSent>(
			    entity, ecs::components::ModSent {.mod = saved.mod, .arrived = saved.arrived});
		}
	}
	// the things' choices of their modular models, after their variants: a choice its model no longer takes is left out
	size_t refused = 0;
	for (const auto& saved : file.choices)
	{
		const auto entity = entityOf(saved.object);
		if (entity == entt::null ||
		    Choose(static_cast<uint32_t>(entity), saved.slot, saved.part, saved.choice) != k_ModSdkChosen)
		{
			++refused;
		}
	}
	if (refused > 0)
	{
		LogLine(std::to_string(refused) + " of the saved game's choices of mods' models do not fit them now: left out");
	}
}

std::vector<ModSetting> ModScripts::Settings() const
{
	std::vector<ModSetting> settings;
	if (_scripts == nullptr || _library.eachSetting == nullptr)
	{
		return settings;
	}
	_library.eachSetting(
	    _scripts,
	    [](const char* modId, const char* name, const char* label, int kind, int64_t least, int64_t most, int64_t step,
	       const char* choices, int64_t defaultValue, int64_t value, int play, int hidden, void* context) {
		    ModSetting setting {.mod = modId,
		                        .name = name,
		                        .label = label,
		                        .kind = kind,
		                        .least = least,
		                        .most = most,
		                        .step = step,
		                        .defaultValue = defaultValue,
		                        .value = value,
		                        .play = play != 0,
		                        .hidden = hidden != 0};
		    std::string_view names(choices);
		    while (!names.empty())
		    {
			    const auto end = names.find('\n');
			    setting.choices.emplace_back(names.substr(0, end));
			    names = end == std::string_view::npos ? std::string_view {} : names.substr(end + 1);
		    }
		    static_cast<std::vector<ModSetting>*>(context)->push_back(std::move(setting));
	    },
	    &settings);
	for (auto& setting : settings)
	{
		setting.running = setting.value;
		if (const auto next = _nextPlaySettings.find(setting.mod + ":" + setting.name); next != _nextPlaySettings.end())
		{
			setting.value = next->second;
		}
	}
	return settings;
}

std::vector<ModScriptStats> ModScripts::ScriptStats() const
{
	std::vector<ModScriptStats> stats;
	if (_scripts == nullptr || _library.eachModStats == nullptr)
	{
		return stats;
	}
	_library.eachModStats(
	    _scripts,
	    [](const char* mod, double average, double most, double memory, void* context) {
		    static_cast<std::vector<ModScriptStats>*>(context)->push_back(
		        {.mod = mod, .averageMicros = average, .mostMicros = most, .memoryKiB = memory});
	    },
	    &stats);
	return stats;
}

std::vector<ModListPreview> ModScripts::ListPreviews() const
{
	std::vector<ModListPreview> previews;
	if (_scripts == nullptr || _library.eachListPreview == nullptr)
	{
		return previews;
	}
	_library.eachListPreview(
	    _scripts,
	    [](const char* mod, const char* list, const char* preview, void* context) {
		    static_cast<std::vector<ModListPreview>*>(context)->push_back({.mod = mod, .list = list, .preview = preview});
	    },
	    &previews);
	return previews;
}

std::vector<ModListObject> ModScripts::ListObjects() const
{
	std::vector<ModListObject> objects;
	if (_scripts == nullptr || _library.eachListObject == nullptr)
	{
		return objects;
	}
	_library.eachListObject(
	    _scripts,
	    [](const char* mod, const char* list, const char* item, const char* group, const char* picture, const char* switchField,
	       const char* label, const char* strip, void* context) {
		    static_cast<std::vector<ModListObject>*>(context)->push_back({.mod = mod,
		                                                                  .list = list,
		                                                                  .item = item,
		                                                                  .group = group,
		                                                                  .picture = picture,
		                                                                  .switchField = switchField,
		                                                                  .label = label,
		                                                                  .strip = strip});
	    },
	    &objects);
	return objects;
}

std::optional<ModPicture> ModScripts::ReadPicture(const std::string& mod, const std::string& path) const
{
	ModPicture picture;
	bool read = false;
	struct Reading
	{
		ModPicture* picture;
		bool* read;
	} reading {&picture, &read};
	// the library's readers take the path without its extension
	const auto dot = path.rfind('.');
	const auto extension = dot == std::string::npos ? std::string {} : path.substr(dot);
	const auto stem = path.substr(0, dot);
	if ((extension == ".gif" || extension == ".GIF") && _library.importAnimation != nullptr)
	{
		_library.importAnimation(
		    _library.modsFolder.c_str(), mod.c_str(), stem.c_str(),
		    [](uint32_t width, uint32_t height, const uint8_t* rgba, uint32_t frameWidth, uint32_t frameHeight,
		       uint32_t columns, uint32_t frames, const uint32_t* delays, void* context) {
			    auto& into = *static_cast<Reading*>(context);
			    *into.picture = {.width = width,
			                     .height = height,
			                     .rgba = std::vector<uint8_t>(rgba, rgba + (static_cast<size_t>(width) * height * 4)),
			                     .frameWidth = frameWidth,
			                     .frameHeight = frameHeight,
			                     .columns = columns,
			                     .delays = std::vector<uint32_t>(delays, delays + frames)};
			    *into.read = frames > 0;
		    },
		    &reading);
	}
	else if (_library.importImage != nullptr)
	{
		_library.importImage(
		    _library.modsFolder.c_str(), mod.c_str(), stem.c_str(),
		    [](uint32_t width, uint32_t height, const uint8_t* rgba, void* context) {
			    auto& into = *static_cast<Reading*>(context);
			    *into.picture = {.width = width,
			                     .height = height,
			                     .rgba = std::vector<uint8_t>(rgba, rgba + (static_cast<size_t>(width) * height * 4)),
			                     .frameWidth = width,
			                     .frameHeight = height,
			                     .columns = 1,
			                     .delays = {0}};
			    *into.read = width > 0 && height > 0;
		    },
		    &reading);
	}
	return read ? std::optional(std::move(picture)) : std::nullopt;
}

std::vector<ModPresetValue> ModScripts::PresetValues() const
{
	std::vector<ModPresetValue> values;
	if (_scripts == nullptr || _library.eachPresetValue == nullptr)
	{
		return values;
	}
	_library.eachPresetValue(
	    _scripts,
	    [](const char* mod, const char* preset, int64_t choice, const char* setting, int64_t value, void* context) {
		    static_cast<std::vector<ModPresetValue>*>(context)->push_back(
		        {.mod = mod, .preset = preset, .choice = choice, .setting = setting, .value = value});
	    },
	    &values);
	return values;
}

const GAnimalInfo* ModScripts::VariantAnimal(uint32_t index) const
{
	return index < _variantAnimals.size() && _variantAnimals[index].has_value() ? &*_variantAnimals[index] : nullptr;
}

std::optional<AnimalInfo> ModScripts::BaseAnimalOf(std::string_view name, std::span<const GAnimalInfo> rows)
{
	if (!name.starts_with("base:"))
	{
		return std::nullopt;
	}
	for (size_t r = 0; r < rows.size(); ++r)
	{
		const auto& own = static_cast<const GObjectInfo&>(rows[r]).debugString;
		std::string kind = "base:" + std::string(own.begin(), std::find(own.begin(), own.end(), '\0'));
		std::ranges::replace(kind, ' ', '_');
		if (kind == name)
		{
			return static_cast<AnimalInfo>(r);
		}
	}
	return std::nullopt;
}

int ModScripts::MakeVariant(void* context, const char* variant, int64_t x, int64_t z, uint32_t* thing)
{
	const auto& self = *static_cast<const ModScripts*>(context);
	// one of the game's own animals, `base:<name>`, made alone as a land script makes one (no variant's look or size)
	if (std::string_view(variant).starts_with("base:"))
	{
		const auto type =
		    Locator::infoConstants::has_value() ? BaseAnimalOf(variant, Locator::infoConstants::value().animal) : std::nullopt;
		if (!type.has_value())
		{
			return k_ModSdkNoVariant;
		}
		if (!Locator::entitiesRegistry::has_value())
		{
			return k_ModSdkNotMade;
		}
		const glm::vec3 position(static_cast<float>(x) / 1000.0f, 0.0f, static_cast<float>(z) / 1000.0f);
		const auto entity = ecs::archetypes::AnimalArchetype::Create(position, *type, 0, 0);
		if (entity == entt::null)
		{
			return k_ModSdkNotMade;
		}
		if (thing != nullptr)
		{
			*thing = static_cast<uint32_t>(entity);
		}
		return k_ModSdkMade;
	}
	const auto found = std::ranges::find_if(
	    self._variants, [variant](const mod_data::Variant& made) { return made.current && made.id == variant; });
	if (found == self._variants.end())
	{
		return k_ModSdkNoVariant;
	}
	if (found->table == "abode")
	{
		return MakeBuilding(self, static_cast<size_t>(std::distance(self._variants.begin(), found)), x, z, thing);
	}
	if (found->table != "animal")
	{
		return k_ModSdkNotMadeYet;
	}
	if (!Locator::entitiesRegistry::has_value() || !Locator::infoConstants::has_value())
	{
		return k_ModSdkNotMade;
	}
	// made as its base kind, alone, as a land script makes an animal, then marked as the variant
	const glm::vec3 position(static_cast<float>(x) / 1000.0f, 0.0f, static_cast<float>(z) / 1000.0f);
	const auto entity = self.MakeOne(static_cast<size_t>(std::distance(self._variants.begin(), found)), position, entt::null);
	if (entity == entt::null)
	{
		return k_ModSdkNotMade;
	}
	if (thing != nullptr)
	{
		*thing = static_cast<uint32_t>(entity);
	}
	return k_ModSdkMade;
}

int ModScripts::MakeBuilding(const ModScripts& self, size_t variant, int64_t x, int64_t z, uint32_t* thing)
{
	if (!Locator::entitiesRegistry::has_value() || !Locator::infoConstants::has_value() || !Locator::terrainSystem::has_value())
	{
		return k_ModSdkNotMade;
	}
	// a whole building of its base kind, of the town nearest its place, as a land script makes one, then marked as the
	// variant: it is drawn with the variant's model (drawn_mesh::VariantLook)
	const glm::vec3 position(static_cast<float>(x) / 1000.0f, 0.0f, static_cast<float>(z) / 1000.0f);
	const auto town = ecs::map_cells::FindNearestTownInList(map_coords::FromMetres(glm::vec2(position.x, position.z)));
	if (town == entt::null)
	{
		return k_ModSdkNotMade;
	}
	auto& registry = Locator::entitiesRegistry::value();
	const auto entity =
	    ecs::archetypes::AbodeArchetype::Create(registry.Get<const ecs::components::Town>(town).id, position,
	                                            static_cast<AbodeInfo>(self._variants[variant].baseRow), 0.0f, 1.0f, 0, 0);
	if (entity == entt::null)
	{
		return k_ModSdkNotMade;
	}
	registry.AssignState<ecs::components::ModVariant>(entity, static_cast<uint32_t>(variant));
	if (thing != nullptr)
	{
		*thing = static_cast<uint32_t>(entity);
	}
	return k_ModSdkMade;
}

void ModScripts::CheckBuilt()
{
	if (!Locator::entitiesRegistry::has_value() || _library.wantsEvent == nullptr ||
	    _library.wantsEvent(_scripts, k_ModSdkEventBuilt, "abode") == 0)
	{
		return;
	}
	// in the order of their handles, the same for every player
	std::vector<std::pair<uint32_t, uint32_t>> built;
	Locator::entitiesRegistry::value().Each<const ecs::components::ModVariant, const ecs::components::Abode>(
	    [&](entt::entity entity, const ecs::components::ModVariant& variant, const ecs::components::Abode& abode) {
		    const auto thing = static_cast<uint32_t>(entity);
		    if ((abode.buildFlags & ecs::components::Abode::k_Built) == 0)
		    {
			    _unbuilt.insert(thing);
		    }
		    else if (_unbuilt.erase(thing) != 0)
		    {
			    built.emplace_back(thing, variant.index);
		    }
	    });
	std::ranges::sort(built);
	constexpr size_t k_Abode = 2;
	for (const auto& [thing, variant] : built)
	{
		_events.push_back({.event = k_ModSdkEventBuilt,
		                   .kind = k_Abode,
		                   .thing = thing,
		                   .value = 0,
		                   .why = _why,
		                   .whyText = variant < _variants.size() ? _variants[variant].id : std::string {}});
	}
	// the ones gone before they were built
	std::erase_if(_unbuilt, [](uint32_t thing) { return !LiveThing(thing).has_value(); });
}

int ModScripts::ResidentsOf(void* /*context*/, uint32_t building, void (*each)(uint32_t thing, void* eachContext),
                            void* eachContext)
{
	const auto entity = LiveThing(building);
	if (!entity.has_value() || !Locator::entitiesRegistry::value().AllOf<ecs::components::Abode>(*entity))
	{
		return 0;
	}
	std::vector<uint32_t> residents;
	Locator::entitiesRegistry::value().Each<const ecs::components::Villager>(
	    [&](entt::entity villager, const ecs::components::Villager& v) {
		    if (v.abode == *entity)
		    {
			    residents.push_back(static_cast<uint32_t>(villager));
		    }
	    });
	std::ranges::sort(residents);
	for (const auto thing : residents)
	{
		if (each != nullptr)
		{
			each(thing, eachContext);
		}
	}
	return 1;
}

int ModScripts::WorkersOf(void* /*context*/, uint32_t building, void (*each)(uint32_t thing, void* eachContext),
                          void* eachContext)
{
	const auto entity = LiveThing(building);
	auto& registry = Locator::entitiesRegistry::value();
	if (!entity.has_value() || !registry.AllOf<ecs::components::Abode>(*entity))
	{
		return 0;
	}
	std::vector<uint32_t> workers;
	registry.Each<const ecs::components::Villager>([&](entt::entity villager, const ecs::components::Villager& v) {
		// its job's work on the building, or building it
		const auto* site = v.buildingSite != entt::null && registry.Valid(v.buildingSite)
		                       ? registry.TryGet<const ecs::components::BuildingSite>(v.buildingSite)
		                       : nullptr;
		if (v.targetThing == *entity || (site != nullptr && site->root == *entity))
		{
			workers.push_back(static_cast<uint32_t>(villager));
		}
	});
	std::ranges::sort(workers);
	for (const auto thing : workers)
	{
		if (each != nullptr)
		{
			each(thing, eachContext);
		}
	}
	return 1;
}

int ModScripts::MakeObject(void* /*context*/, const char* name, int64_t x, int64_t z, int64_t angle, uint32_t* thing)
{
	if (!Locator::entitiesRegistry::has_value() || !Locator::infoConstants::has_value() ||
	    !Locator::terrainSystem::has_value() || name == nullptr)
	{
		return k_ModSdkNotMade;
	}
	// the row by its name: `base:` and its info.dat name, spaces as _; the mobile objects' table first
	const auto rowOf = [name](const auto& rows) -> std::optional<size_t> {
		for (size_t r = 0; r < rows.size(); ++r)
		{
			const auto& own = static_cast<const GObjectInfo&>(rows.at(r)).debugString;
			std::string kind = "base:" + std::string(own.begin(), std::find(own.begin(), own.end(), '\0'));
			std::ranges::replace(kind, ' ', '_');
			if (kind == name)
			{
				return r;
			}
		}
		return std::nullopt;
	};
	const auto& info = Locator::infoConstants::value();
	const glm::vec3 position(static_cast<float>(x) / 1000.0f, 0.0f, static_cast<float>(z) / 1000.0f);
	const float yAngle = static_cast<float>(angle) / 1000.0f;
	entt::entity entity = entt::null;
	if (const auto object = rowOf(info.mobileObject); object.has_value())
	{
		// on the land
		const glm::vec3 ground(position.x, Locator::terrainSystem::value().GetHeightAt(glm::vec2(position.x, position.z)),
		                       position.z);
		entity = ecs::archetypes::MobileObjectArchetype::Create(ground, static_cast<MobileObjectInfo>(*object), yAngle, 1.0f);
	}
	else if (const auto still = rowOf(info.mobileStatic); still.has_value())
	{
		entity = ecs::archetypes::MobileStaticArchetype::CreateFromInfo(position, static_cast<MobileStaticInfo>(*still), 0.0f,
		                                                                yAngle, 1.0f);
	}
	else
	{
		return k_ModSdkNoVariant;
	}
	if (entity == entt::null)
	{
		return k_ModSdkNotMade;
	}
	if (thing != nullptr)
	{
		*thing = static_cast<uint32_t>(entity);
	}
	return k_ModSdkMade;
}

int ModScripts::Attach(void* /*context*/, const char* modId, uint32_t thing, uint32_t living, int64_t across, int64_t ahead)
{
	const auto entity = LiveThing(thing);
	const auto followed = LiveThing(living);
	if (!entity.has_value() || !followed.has_value())
	{
		return k_ModSdkThingGone;
	}
	auto& registry = Locator::entitiesRegistry::value();
	// a mobile static or object, on a villager, an animal or a creature
	const bool attachable =
	    registry.AnyOf<ecs::components::MobileStatic, ecs::components::MobileObject>(*entity) &&
	    !registry.AnyOf<ecs::components::Villager, ecs::components::Animal, ecs::components::Creature>(*entity);
	const bool alive = registry.AnyOf<ecs::components::Villager, ecs::components::Animal, ecs::components::Creature>(*followed);
	if (!attachable || !alive || *entity == *followed)
	{
		return k_ModSdkNotAttachable;
	}
	registry.AssignOrReplaceState<ecs::components::ModAttached>(
	    *entity, ecs::components::ModAttached {
	                 .mod = modId != nullptr ? modId : "",
	                 .living = *followed,
	                 .offset = glm::vec2(static_cast<float>(across) / 1000.0f, static_cast<float>(ahead) / 1000.0f)});
	return k_ModSdkSent;
}

namespace
{
/// The live thing `thing` when it is one of `mod`'s own variants (its id `<mod>:...`)
std::optional<entt::entity> OwnVariant(const ModScripts& self, const char* modId, uint32_t thing, bool& gone)
{
	gone = false;
	const auto entity = LiveThing(thing);
	if (!entity.has_value() || modId == nullptr)
	{
		gone = !entity.has_value();
		return std::nullopt;
	}
	const auto* variant = Locator::entitiesRegistry::value().TryGet<ecs::components::ModVariant>(*entity);
	const auto variants = self.Variants();
	if (variant == nullptr || variant->index >= variants.size() ||
	    !variants[variant->index].id.starts_with(std::string(modId) + ":"))
	{
		return std::nullopt;
	}
	return entity;
}
} // namespace

int ModScripts::SetDrawnDepth(void* context, const char* modId, uint32_t thing, int64_t depth)
{
	bool gone = false;
	const auto entity = OwnVariant(*static_cast<const ModScripts*>(context), modId, thing, gone);
	if (!entity.has_value())
	{
		return gone ? k_ModSdkThingGone : k_ModSdkNotSent;
	}
	auto& registry = Locator::entitiesRegistry::value();
	if (depth <= 0)
	{
		registry.Remove<ecs::components::ModDrawnDepth>(*entity);
	}
	else
	{
		constexpr float k_Thousandths = 1000.0f;
		registry.AssignOrReplace<ecs::components::ModDrawnDepth>(*entity, static_cast<float>(depth) / k_Thousandths);
	}
	return k_ModSdkSent;
}

int ModScripts::RemoveThing(void* context, const char* modId, uint32_t thing)
{
	bool gone = false;
	const auto entity = OwnVariant(*static_cast<const ModScripts*>(context), modId, thing, gone);
	if (!entity.has_value())
	{
		return gone ? k_ModSdkThingGone : k_ModSdkNotSent;
	}
	ecs::ToBeDeleted(*entity);
	return k_ModSdkSent;
}

int ModScripts::Detach(void* /*context*/, uint32_t thing)
{
	const auto entity = LiveThing(thing);
	if (!entity.has_value() || !Locator::entitiesRegistry::value().AllOf<ecs::components::ModAttached>(*entity))
	{
		return k_ModSdkNotSent;
	}
	Locator::entitiesRegistry::value().RemoveState<ecs::components::ModAttached>(*entity);
	return k_ModSdkSent;
}

void ModScripts::FollowAttached()
{
	if (!Locator::entitiesRegistry::has_value() || !Locator::terrainSystem::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	// in the order of their handles, the same for every player
	std::vector<entt::entity> attached;
	registry.Each<const ecs::components::ModAttached>(
	    [&attached](entt::entity entity, const ecs::components::ModAttached& /*mark*/) { attached.push_back(entity); });
	std::ranges::sort(attached, {}, [](entt::entity entity) { return static_cast<uint32_t>(entity); });
	const auto& island = Locator::terrainSystem::value();
	for (const auto entity : attached)
	{
		const auto& mark = registry.Get<const ecs::components::ModAttached>(entity);
		// released when its living went
		if (!registry.Valid(mark.living) || !registry.AllOf<ecs::components::Transform>(mark.living))
		{
			registry.RemoveState<ecs::components::ModAttached>(entity);
			continue;
		}
		const auto& to = registry.Get<const ecs::components::Transform>(mark.living);
		const auto place = mod_attach::PlaceOf(to.position, to.rotation, mark.offset);
		const glm::vec3 position(place.x, island.GetHeightAt(place), place.y);
		ecs::map_cells::MoveMapObject(entity, position);
		registry.Get<ecs::components::Transform>(entity).rotation = to.rotation;
	}
}

void ModScripts::SetInfo(void* context, const char* modId, uint32_t thing, const char* lines)
{
	auto& self = *static_cast<ModScripts*>(context);
	const std::string mod = modId != nullptr ? modId : "";
	const std::string text = lines != nullptr ? lines : "";
	if (thing == k_ModSdkNoThing)
	{
		if (text.empty())
		{
			self._panelInfo.erase(mod);
		}
		else
		{
			self._panelInfo[mod] = text;
		}
		return;
	}
	auto& kept = self._thingInfo[thing];
	std::erase_if(kept, [&mod](const auto& given) { return given.first == mod; });
	if (!text.empty())
	{
		kept.emplace_back(mod, text);
	}
	if (kept.empty())
	{
		self._thingInfo.erase(thing);
	}
}

std::vector<std::pair<std::string, std::string>> ModScripts::InfoOf(entt::entity thing) const
{
	const auto found = _thingInfo.find(static_cast<uint32_t>(thing));
	if (found == _thingInfo.end() || !LiveThing(found->first).has_value())
	{
		return {};
	}
	return found->second;
}

std::string ModScripts::PanelOf(std::string_view mod) const
{
	const auto found = _panelInfo.find(mod);
	return found != _panelInfo.end() ? found->second : std::string {};
}

int ModScripts::HomeOf(void* /*context*/, uint32_t villager, uint32_t* home)
{
	const auto entity = LiveThing(villager);
	if (!entity.has_value() || home == nullptr)
	{
		return 0;
	}
	const auto& registry = Locator::entitiesRegistry::value();
	const auto* v = registry.TryGet<const ecs::components::Villager>(*entity);
	if (v == nullptr || v->abode == entt::null || !registry.Valid(v->abode))
	{
		return 0;
	}
	*home = static_cast<uint32_t>(v->abode);
	return 1;
}

int ModScripts::BuildingOf(void* /*context*/, uint32_t thing, ModSdkBuilding* building)
{
	const auto entity = LiveThing(thing);
	if (!entity.has_value() || building == nullptr)
	{
		return 0;
	}
	const auto& registry = Locator::entitiesRegistry::value();
	const auto* abode = registry.TryGet<const ecs::components::Abode>(*entity);
	if (abode == nullptr)
	{
		return 0;
	}
	*building = ModSdkBuilding {
	    .built = (abode->buildFlags & ecs::components::Abode::k_Built) != 0 ? 1 : 0,
	    .percent = static_cast<int64_t>(std::lround(std::clamp(abode->percentBuilt, 0.0f, 1.0f) * 1000.0f)),
	    .town = abode->townId != ecs::components::Abode::k_NoTown ? abode->townId : k_ModSdkNoThing,
	    .food = static_cast<int64_t>(abode->foodAmount),
	    .wood = static_cast<int64_t>(abode->woodAmount),
	};
	return 1;
}

int ModScripts::BuildVariant(void* context, const char* variant, int64_t x, int64_t z, int64_t angle, uint32_t* thing)
{
	const auto& self = *static_cast<const ModScripts*>(context);
	const auto found = std::ranges::find_if(
	    self._variants, [variant](const mod_data::Variant& made) { return made.current && made.id == variant; });
	if (found == self._variants.end())
	{
		return k_ModSdkNoVariant;
	}
	if (found->table != "abode")
	{
		return k_ModSdkNotMadeYet;
	}
	if (!Locator::entitiesRegistry::has_value() || !Locator::infoConstants::has_value() || !Locator::terrainSystem::has_value())
	{
		return k_ModSdkNotMade;
	}
	// the plan of its base kind, of the town nearest it, as the town's own plans are; the game's placement checks it as
	// the plan's building is made, being built, with its site for the town's builders; a plan refused goes again
	const glm::vec3 position(static_cast<float>(x) / 1000.0f, 0.0f, static_cast<float>(z) / 1000.0f);
	const auto town = ecs::map_cells::FindNearestTownInList(map_coords::FromMetres(glm::vec2(position.x, position.z)));
	if (town == entt::null)
	{
		return k_ModSdkNotMade;
	}
	const auto index = static_cast<size_t>(std::distance(self._variants.begin(), found));
	const auto plan = ecs::plans::AddPlanned(town, ecs::components::PlannedAbode {
	                                                   .info = static_cast<AbodeInfo>(found->baseRow),
	                                                   .position = position,
	                                                   .yAngleRadians = static_cast<float>(angle) / 1000.0f,
	                                                   .scale = 1.0f,
	                                                   .townCentre = false,
	                                               });
	const auto building = ecs::plans::CreatePlanned(town, plan, 0.0f);
	if (building == entt::null)
	{
		ecs::plans::RemovePlanned(town, plan);
		return k_ModSdkNotMade;
	}
	ecs::building_sites::AddBuildingSite(town, building);
	Locator::entitiesRegistry::value().AssignState<ecs::components::ModVariant>(building, static_cast<uint32_t>(index));
	if (thing != nullptr)
	{
		*thing = static_cast<uint32_t>(building);
	}
	return k_ModSdkMade;
}

std::optional<ModScriptsInterface::VariantModelOf> ModScripts::VariantModel(std::string_view variant) const
{
	const auto found = std::ranges::find_if(
	    _variants, [variant](const mod_data::Variant& kept) { return kept.current && kept.id == variant; });
	const auto index = static_cast<size_t>(std::distance(_variants.begin(), found));
	if (found == _variants.end() || found->table != "animal" || index >= _variantMeshes.size() || !_variantMeshes[index])
	{
		return std::nullopt;
	}
	return VariantModelOf {.mesh = entt::hashed_string(found->mesh.c_str()).value(),
	                       .baseRow = static_cast<uint32_t>(found->baseRow)};
}

std::optional<entt::id_type> ModScripts::VariantBuildingMesh(uint32_t index) const
{
	if (index >= _variants.size() || index >= _variantMeshes.size() || !_variantMeshes[index] ||
	    _variants[index].table != "abode")
	{
		return std::nullopt;
	}
	return entt::hashed_string(_variants[index].mesh.c_str()).value();
}

entt::entity ModScripts::MakeOne(size_t variant, glm::vec3 position, entt::entity flock) const
{
	const auto type = static_cast<AnimalInfo>(_variants[variant].baseRow);
	const auto entity = flock == entt::null ? ecs::archetypes::AnimalArchetype::Create(position, type, 0, 0)
	                                        : ecs::archetypes::AnimalArchetype::Create(position, type, entt::null, flock, 0);
	if (entity == entt::null)
	{
		return entt::null;
	}
	// its own size, from its variant's range: its scale as made multiplied by it (the logic's sizes follow its scale)
	auto& registry = Locator::entitiesRegistry::value();
	const auto size = mod_data::SizeOf(_variants[variant], static_cast<uint32_t>(entity), ecs::player_colours::LandNumber());
	registry.AssignState<ecs::components::ModVariant>(entity, static_cast<uint32_t>(variant), size);
	if (size != 1000)
	{
		auto& transform = registry.Get<ecs::components::Transform>(entity);
		transform.scale *= static_cast<float>(size) / 1000.0f;
	}
	LookAsVariant(entity, static_cast<uint32_t>(variant));
	return entity;
}

int ModScripts::MakeFlock(void* context, const char* variant, int64_t x, int64_t z, uint32_t count, uint32_t* things,
                          uint32_t* made)
{
	const auto& self = *static_cast<const ModScripts*>(context);
	*made = 0;
	// a flock of one of the game's own animals, `base:<name>`, as the variants' flocks are made
	if (std::string_view(variant).starts_with("base:"))
	{
		const auto type =
		    Locator::infoConstants::has_value() ? BaseAnimalOf(variant, Locator::infoConstants::value().animal) : std::nullopt;
		if (!type.has_value())
		{
			return k_ModSdkNoVariant;
		}
		if (!Locator::entitiesRegistry::has_value() || count == 0 || count > k_ModSdkMostInAFlock)
		{
			return k_ModSdkNotMade;
		}
		return MakeFlockOf(
		    [type](glm::vec3 position, entt::entity flock) {
			    return flock == entt::null ? ecs::archetypes::AnimalArchetype::Create(position, *type, 0, 0)
			                               : ecs::archetypes::AnimalArchetype::Create(position, *type, entt::null, flock, 0);
		    },
		    x, z, count, things, made);
	}
	const auto found = std::ranges::find_if(
	    self._variants, [variant](const mod_data::Variant& kept) { return kept.current && kept.id == variant; });
	if (found == self._variants.end())
	{
		return k_ModSdkNoVariant;
	}
	if (found->table != "animal")
	{
		return k_ModSdkNotMadeYet;
	}
	if (!Locator::entitiesRegistry::has_value() || !Locator::infoConstants::has_value() || count == 0 ||
	    count > k_ModSdkMostInAFlock)
	{
		return k_ModSdkNotMade;
	}
	const auto index = static_cast<size_t>(std::distance(self._variants.begin(), found));
	return MakeFlockOf([&self, index](glm::vec3 position, entt::entity flock) { return self.MakeOne(index, position, flock); },
	                   x, z, count, things, made);
}

int ModScripts::MakeFlockOf(const std::function<entt::entity(glm::vec3, entt::entity)>& makeOne, int64_t x, int64_t z,
                            uint32_t count, uint32_t* things, uint32_t* made)
{
	// the first at the place, alone with a flock of its own, the others in it on a grid of 3 m about the place
	constexpr float k_Spacing = 3.0f;
	const glm::vec3 centre(static_cast<float>(x) / 1000.0f, 0.0f, static_cast<float>(z) / 1000.0f);
	const auto first = makeOne(centre, entt::null);
	if (first == entt::null)
	{
		return k_ModSdkNotMade;
	}
	things[(*made)++] = static_cast<uint32_t>(first);
	const auto flock = ecs::flocks::FlockOf(first);
	for (uint32_t i = 1; i < count && flock != entt::null; ++i)
	{
		const auto column = static_cast<float>(static_cast<int>(i % 3) - 1);
		const auto row = static_cast<float>(static_cast<int>(i / 3) - 1);
		const auto other = makeOne(centre + glm::vec3(column * k_Spacing, 0.0f, row * k_Spacing), flock);
		if (other != entt::null)
		{
			things[(*made)++] = static_cast<uint32_t>(other);
		}
	}
	return k_ModSdkMade;
}

int ModScripts::JoinFlock(void* /*context*/, uint32_t thing, uint32_t other)
{
	const auto animal = LiveThing(thing);
	const auto with = LiveThing(other);
	if (!animal.has_value() || !with.has_value())
	{
		return 1;
	}
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.AllOf<ecs::components::Animal>(*animal) || !registry.AllOf<ecs::components::Animal>(*with))
	{
		return 1;
	}
	const auto flock = ecs::flocks::FlockOf(*with);
	if (flock == entt::null || !registry.Valid(flock) || !registry.AllOf<ecs::components::Flock>(flock))
	{
		return 2;
	}
	// out of its own flock (which goes when emptied) and into the other's, with that flock's town, as an animal made
	// in the flock takes it
	ecs::flocks::AddMember(flock, *animal);
	ecs::animal_ai::SetTown(*animal, registry.Get<ecs::components::Flock>(flock).town);
	return 0;
}

int32_t ModScripts::LandNumber(void* /*context*/)
{
	return ecs::player_colours::LandNumber();
}

int64_t ModScripts::LandSide(void* /*context*/)
{
	constexpr int64_t k_CellThousandths = 10000; // a cell is 10 m
	return Locator::terrainSystem::has_value()
	           ? static_cast<int64_t>(Locator::terrainSystem::value().GetCellsPerSide()) * k_CellThousandths
	           : 0;
}

uint32_t ModScripts::KindOf(void* context, uint32_t thing, char* name, uint32_t size)
{
	const auto& self = *static_cast<const ModScripts*>(context);
	const auto entity = LiveThing(thing);
	if (!entity.has_value() || name == nullptr || size == 0 || !Locator::infoConstants::has_value())
	{
		return 0;
	}
	const auto& registry = Locator::entitiesRegistry::value();
	std::string kind;
	if (const auto* variant = registry.TryGet<const ecs::components::ModVariant>(*entity);
	    variant != nullptr && variant->index < self._variants.size())
	{
		kind = self._variants[variant->index].id;
	}
	else if (const auto* animal = registry.TryGet<const ecs::components::Animal>(*entity); animal != nullptr)
	{
		const auto& rows = Locator::infoConstants::value().animal;
		const auto row = static_cast<size_t>(animal->type);
		if (row >= rows.size())
		{
			return 0;
		}
		const auto& own = static_cast<const GObjectInfo&>(rows[row]).debugString;
		kind = "base:" + std::string(own.begin(), std::find(own.begin(), own.end(), '\0'));
		std::ranges::replace(kind, ' ', '_');
	}
	if (kind.empty() || kind.size() + 1 > size)
	{
		return 0;
	}
	std::ranges::copy(kind, name);
	name[kind.size()] = '\0';
	return static_cast<uint32_t>(kind.size());
}

int ModScripts::FlockOf(void* /*context*/, uint32_t thing, uint32_t* flock)
{
	const auto entity = LiveThing(thing);
	if (!entity.has_value() || flock == nullptr)
	{
		return 0;
	}
	const auto of = ecs::flocks::FlockOf(*entity);
	if (of == entt::null)
	{
		return 0;
	}
	*flock = static_cast<uint32_t>(of);
	return 1;
}

int ModScripts::PlaceOf(void* /*context*/, uint32_t thing, int64_t* x, int64_t* z)
{
	const auto entity = LiveThing(thing);
	const auto* transform =
	    entity.has_value() ? Locator::entitiesRegistry::value().TryGet<const ecs::components::Transform>(*entity) : nullptr;
	if (transform == nullptr || x == nullptr || z == nullptr)
	{
		return 0;
	}
	*x = static_cast<int64_t>(std::lround(transform->position.x * 1000.0f));
	*z = static_cast<int64_t>(std::lround(transform->position.z * 1000.0f));
	return 1;
}

void ModScripts::OnSentGone(entt::registry& registry, entt::entity entity)
{
	const auto& sent = registry.get<ecs::components::ModSent>(entity);
	if (!sent.released)
	{
		_events.push_back({.event = k_ModSdkEventLost,
		                   .kind = 0,
		                   .thing = static_cast<uint32_t>(entity),
		                   .value = game_clock::Turn(),
		                   .why = _why,
		                   .mod = sent.mod,
		                   .whyText = "gone"});
	}
}

void ModScripts::CheckSentWalks()
{
	if (!Locator::entitiesRegistry::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	std::vector<entt::entity> broken;
	registry.Each<const ecs::components::ModSent>([&](entt::entity entity, const ecs::components::ModSent& sent) {
		if (sent.arrived || sent.released)
		{
			return;
		}
		if (const auto* brain = registry.TryGet<const ecs::components::AnimalBrain>(entity); brain != nullptr)
		{
			constexpr auto k_InScript = static_cast<uint8_t>(ecs::animal_ai::AnimalState::InScript);
			if (brain->topState != k_InScript && brain->finalState != k_InScript)
			{
				broken.push_back(entity);
			}
			return;
		}
		if (registry.AllOf<ecs::components::LivingAction>(entity) &&
		    ecs::villager::GetState(entity, ecs::villager::Index::Top) != VillagerStates::InScript &&
		    ecs::villager::GetFinalState(entity) != VillagerStates::InScript)
		{
			broken.push_back(entity);
		}
	});
	for (const auto entity : broken)
	{
		auto& sent = registry.Get<ecs::components::ModSent>(entity);
		_events.push_back({.event = k_ModSdkEventLost,
		                   .kind = 0,
		                   .thing = static_cast<uint32_t>(entity),
		                   .value = game_clock::Turn(),
		                   .why = _why,
		                   .mod = sent.mod,
		                   .whyText = "interrupted"});
		sent.released = true;
		registry.RemoveState<ecs::components::ModSent>(entity);
	}
}

std::optional<ModSdkChoice> ModScripts::DecideForVillager(entt::entity villager)
{
	if (!_decides || _scripts == nullptr)
	{
		return std::nullopt;
	}
	ModSdkChoice choice {.kind = k_ModSdkChoiceNone, .job = 0, .x = 0, .z = 0};
	if (_library.decide(_scripts, "villager", static_cast<uint32_t>(villager), &choice) == 0 ||
	    choice.kind == k_ModSdkChoiceNone)
	{
		return std::nullopt;
	}
	return choice;
}

std::optional<int64_t> ModScripts::Modify(std::string_view point, entt::entity thing, int64_t value)
{
	const auto found = std::ranges::find(k_ModSdkModifyPoints, point);
	if (found == k_ModSdkModifyPoints.end() ||
	    !_modifies.at(static_cast<size_t>(std::distance(k_ModSdkModifyPoints.begin(), found))) || _scripts == nullptr)
	{
		return std::nullopt;
	}
	int64_t given = value;
	if (_library.modify(_scripts, *found, static_cast<uint32_t>(thing), &given) == 0)
	{
		return std::nullopt;
	}
	return given;
}

void ModScripts::VillagerAte(entt::entity villager, uint32_t food, std::string_view where)
{
	if (!_ates)
	{
		return;
	}
	constexpr size_t k_Villager = 1;
	_events.push_back({.event = k_ModSdkEventAte,
	                   .kind = k_Villager,
	                   .thing = static_cast<uint32_t>(villager),
	                   .value = static_cast<int64_t>(food),
	                   .why = _why,
	                   .whyText = std::string(where)});
}

void ModScripts::ThingArrived(entt::entity thing)
{
	if (!Locator::entitiesRegistry::has_value())
	{
		return;
	}
	auto* sent = Locator::entitiesRegistry::value().TryGet<ecs::components::ModSent>(thing);
	if (sent == nullptr || sent->arrived)
	{
		return;
	}
	sent->arrived = true;
	_events.push_back({.event = k_ModSdkEventArrived,
	                   .kind = 0,
	                   .thing = static_cast<uint32_t>(thing),
	                   .value = game_clock::Turn(),
	                   .why = _why,
	                   .mod = sent->mod});
}

int ModScripts::SendThing(void* context, const char* modId, uint32_t thing, int64_t x, int64_t z)
{
	auto& self = *static_cast<ModScripts*>(context);
	const auto entity = LiveThing(thing);
	if (!entity.has_value() || modId == nullptr)
	{
		return k_ModSdkThingGone;
	}
	auto& registry = Locator::entitiesRegistry::value();
	const bool villager = registry.AllOf<ecs::components::Villager, ecs::components::LivingAction>(*entity);
	const bool animal = registry.AllOf<ecs::components::Animal, ecs::components::AnimalBrain>(*entity);
	if (!villager && !animal)
	{
		return k_ModSdkNotLiving;
	}
	const bool flying = Locator::dynamicsSystem::has_value() && Locator::dynamicsSystem::value().IsFlying(*entity);
	if (flying || !ecs::map_cells::IsObjectInMap(*entity))
	{
		return k_ModSdkCannotWalk;
	}
	// the script's move, MOVE_GAME_THING's own: a walk that ends in the script's state, or that state at once when it
	// is there already; it does nothing for one drowning
	const glm::vec2 goal(static_cast<float>(x) / 1000.0f, static_cast<float>(z) / 1000.0f);
	if (villager)
	{
		Locator::livingActionSystem::value().VillagerScriptMoveTo(*entity, goal, 0.0f);
	}
	else
	{
		ecs::animal_ai::ScriptMoveTo(*entity, goal, 0.0f);
	}
	const auto inScript = [&](bool top) {
		if (villager)
		{
			return (top ? ecs::villager::GetState(*entity, ecs::villager::Index::Top)
			            : ecs::villager::GetFinalState(*entity)) == VillagerStates::InScript;
		}
		const auto& brain = registry.Get<const ecs::components::AnimalBrain>(*entity);
		return (top ? brain.topState : brain.finalState) == static_cast<uint8_t>(ecs::animal_ai::AnimalState::InScript);
	};
	if (!inScript(true) && !inScript(false))
	{
		return k_ModSdkCannotWalk;
	}
	registry.AssignOrReplaceState<ecs::components::ModSent>(*entity, ecs::components::ModSent {.mod = modId});
	if (inScript(true))
	{
		self.ThingArrived(*entity);
	}
	return k_ModSdkSent;
}

int ModScripts::SetOwner(void* /*context*/, const char* modId, uint32_t thing, uint32_t owner)
{
	const auto entity = LiveThing(thing);
	const auto ownerEntity = owner != k_ModSdkNoThing ? LiveThing(owner) : std::optional<entt::entity> {entt::null};
	if (!entity.has_value() || !ownerEntity.has_value() || modId == nullptr)
	{
		return k_ModSdkThingGone;
	}
	auto& registry = Locator::entitiesRegistry::value();
	if (*ownerEntity == entt::null)
	{
		registry.RemoveState<ecs::components::ModOwner>(*entity);
	}
	else
	{
		registry.AssignOrReplaceState<ecs::components::ModOwner>(
		    *entity, ecs::components::ModOwner {.mod = modId, .owner = *ownerEntity});
	}
	return k_ModSdkSent;
}

int ModScripts::OwnerOf(void* /*context*/, uint32_t thing, uint32_t* owner)
{
	const auto entity = LiveThing(thing);
	if (!entity.has_value() || owner == nullptr)
	{
		return 0;
	}
	auto& registry = Locator::entitiesRegistry::value();
	const auto* owned = registry.TryGet<const ecs::components::ModOwner>(*entity);
	if (owned == nullptr || !registry.Valid(owned->owner))
	{
		return 0;
	}
	*owner = static_cast<uint32_t>(owned->owner);
	return 1;
}

void ModScripts::EachOwned(void* /*context*/, uint32_t owner, void (*each)(uint32_t thing, void* eachContext),
                           void* eachContext)
{
	if (each == nullptr || !Locator::entitiesRegistry::has_value())
	{
		return;
	}
	std::vector<uint32_t> owned;
	Locator::entitiesRegistry::value().Each<const ecs::components::ModOwner>(
	    [owner, &owned](entt::entity entity, const ecs::components::ModOwner& mark) {
		    if (static_cast<uint32_t>(mark.owner) == owner)
		    {
			    owned.push_back(static_cast<uint32_t>(entity));
		    }
	    });
	// in increasing order, whatever the registry's own
	std::ranges::sort(owned);
	for (const auto thing : owned)
	{
		each(thing, eachContext);
	}
}

int ModScripts::FlockMembers(void* /*context*/, uint32_t flock, void (*each)(uint32_t thing, void* eachContext),
                             void* eachContext)
{
	const auto entity = LiveThing(flock);
	if (!entity.has_value() || !Locator::entitiesRegistry::value().AllOf<ecs::components::Flock>(*entity))
	{
		return 0;
	}
	for (const auto member : ecs::flocks::MembersFromHead(*entity))
	{
		if (each != nullptr)
		{
			each(static_cast<uint32_t>(member), eachContext);
		}
	}
	return 1;
}

int ModScripts::JobOf(void* /*context*/, uint32_t thing, uint32_t* job)
{
	const auto entity = LiveThing(thing);
	if (!entity.has_value() || job == nullptr)
	{
		return 0;
	}
	const auto* villager = Locator::entitiesRegistry::value().TryGet<const ecs::components::Villager>(*entity);
	if (villager == nullptr)
	{
		return 0;
	}
	*job = villager->discipleType < k_ModSdkJobs.size() ? villager->discipleType : 0U;
	return 1;
}

int ModScripts::SetJob(void* /*context*/, uint32_t thing, uint32_t job)
{
	const auto entity = LiveThing(thing);
	if (!entity.has_value())
	{
		return k_ModSdkThingGone;
	}
	if (!Locator::entitiesRegistry::value().AllOf<ecs::components::Villager>(*entity) || job >= k_ModSdkJobsGiven)
	{
		return k_ModSdkNotLiving;
	}
	// SET_DISCIPLE's own: the villager becomes that disciple at once, as the hand's drop makes one; 0 an ordinary one
	ecs::villager::SetVillagerDisciple(*entity, entt::null, static_cast<VillagerDisciple>(job), 0);
	return k_ModSdkSent;
}

int ModScripts::ReleaseThing(void* /*context*/, const char* modId, uint32_t thing)
{
	const auto entity = LiveThing(thing);
	if (!entity.has_value() || modId == nullptr)
	{
		return k_ModSdkThingGone;
	}
	auto& registry = Locator::entitiesRegistry::value();
	auto* sent = registry.TryGet<ecs::components::ModSent>(*entity);
	if (sent == nullptr || sent->mod != modId ||
	    (Locator::dynamicsSystem::has_value() && Locator::dynamicsSystem::value().IsFlying(*entity)))
	{
		return k_ModSdkNotSent;
	}
	sent->released = true;
	registry.RemoveState<ecs::components::ModSent>(*entity);
	// RELEASE_FROM_SCRIPT's own for a living on the ground: a villager decides what to do, an animal wanders
	if (registry.AllOf<ecs::components::Villager>(*entity))
	{
		ecs::script_held::SetLivingScriptState(*entity, static_cast<uint32_t>(VillagerStates::DecideWhatToDo));
		ecs::villager_script::ReleaseFromScript(*entity);
	}
	else
	{
		ecs::script_held::SetLivingScriptState(*entity, static_cast<uint32_t>(ecs::animal_ai::AnimalState::Wander));
		ecs::animal_ai::ReleaseFromScript(*entity);
	}
	return k_ModSdkSent;
}

namespace
{
/// A town's storage pit, by the town's handle: none for a thing gone, one that is no town, or a town without a pit
std::optional<entt::entity> PitOf(uint32_t town)
{
	const auto entity = LiveThing(town);
	if (!entity.has_value())
	{
		return std::nullopt;
	}
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.AllOf<ecs::components::Town>(*entity))
	{
		return std::nullopt;
	}
	const auto pit = ecs::town_queries::GetStoragePit(*entity);
	if (!registry.Valid(pit) || !registry.AllOf<ecs::components::Abode>(pit))
	{
		return std::nullopt;
	}
	return pit;
}

std::optional<ResourceType> ResourceOf(int resource)
{
	if (resource == k_ModSdkFood)
	{
		return ResourceType::Food;
	}
	if (resource == k_ModSdkWood)
	{
		return ResourceType::Wood;
	}
	return std::nullopt;
}
} // namespace

int ModScripts::StoresOf(void* /*context*/, uint32_t town, uint32_t* food, uint32_t* wood)
{
	const auto pit = PitOf(town);
	if (!pit.has_value() || food == nullptr || wood == nullptr)
	{
		return 0;
	}
	const auto& abode = Locator::entitiesRegistry::value().Get<const ecs::components::Abode>(*pit);
	*food = abode.foodAmount;
	*wood = abode.woodAmount;
	return 1;
}

int ModScripts::ChangeStores(void* /*context*/, uint32_t town, int resource, int64_t amount, int64_t* changed)
{
	const auto pit = PitOf(town);
	const auto type = ResourceOf(resource);
	if (!pit.has_value() || !type.has_value() || changed == nullptr)
	{
		return 0;
	}
	constexpr int64_t k_Most = UINT32_MAX;
	if (amount > 0)
	{
		*changed = ecs::StoragePitStore::AddResource(*pit, *type, static_cast<uint32_t>(std::min(amount, k_Most)));
	}
	else if (amount < 0)
	{
		*changed = -static_cast<int64_t>(
		    ecs::StoragePitStore::RemoveResource(*pit, *type, static_cast<uint32_t>(std::min(-amount, k_Most))));
	}
	else
	{
		*changed = 0;
	}
	return 1;
}

int ModScripts::MoveStores(void* /*context*/, uint32_t from, uint32_t to, int resource, uint32_t amount, uint32_t* moved)
{
	const auto source = PitOf(from);
	const auto target = PitOf(to);
	const auto type = ResourceOf(resource);
	if (!source.has_value() || !target.has_value() || *source == *target || !type.has_value() || moved == nullptr)
	{
		return 0;
	}
	// taken from the first, given to the second, and what the second does not take put back in the first
	const auto taken = ecs::StoragePitStore::RemoveResource(*source, *type, amount);
	const auto given = taken > 0 ? ecs::StoragePitStore::AddResource(*target, *type, taken) : 0U;
	if (given < taken)
	{
		ecs::StoragePitStore::AddResource(*source, *type, taken - given);
	}
	*moved = given;
	return 1;
}

int ModScripts::GroundAt(void* /*context*/, int64_t x, int64_t z, uint32_t* material, uint32_t* flags)
{
	glm::u16vec2 cell {};
	if (material == nullptr || flags == nullptr || !Locator::terrainSystem::has_value() ||
	    !mod_ground::CellOf(static_cast<float>(x) / 1000.0f, static_cast<float>(z) / 1000.0f, cell))
	{
		return 0;
	}
	// the terrain material as the game itself reads it (the forest miracle's, the Help key's), snow deep enough over it
	*material = ecs::terrain_material::AtCell(cell);
	const auto& island = Locator::terrainSystem::value();
	*flags = ecs::terrain_material::HasLandBlock(cell) ? mod_ground::FlagsOf(island.GetCell(cell)) : 0;
	return 1;
}

int ModScripts::ReadAt(void* context, int64_t x, int64_t z, ModSdkReading* reading)
{
	auto& self = *static_cast<ModScripts*>(context);
	const glm::vec2 point(static_cast<float>(x) / 1000.0f, static_cast<float>(z) / 1000.0f);
	glm::u16vec2 cell {};
	if (reading == nullptr || !Locator::terrainSystem::has_value() || !mod_ground::CellOf(point.x, point.y, cell) ||
	    !ecs::terrain_material::HasLandBlock(cell))
	{
		return 0;
	}
	const auto& island = Locator::terrainSystem::value();
	const auto& materials = island.GetMaterialInfo();
	// the materials' figure boxes, once a land
	if (self._figuresOf != materials.data() || self._figures.size() != materials.size())
	{
		self._figures.clear();
		for (const auto& material : materials)
		{
			self._figures.push_back(mod_ground::FigureBoxesOf(material.small));
		}
		self._figuresOf = materials.data();
		// and the words the mods gave the land's textures (MaterialWordsOfLand)
		const auto words = self.MaterialWordsOfLand();
		self._wordBiomes.assign(materials.size(), -1);
		self._wordGrounds.assign(materials.size(), -1);
		self._biomeWords.assign(materials.size(), -1);
		self._groundWords.assign(materials.size(), -1);
		for (size_t i = 0; i < words.size() && i < materials.size(); ++i)
		{
			self._wordBiomes[i] = words[i].words.biome;
			self._wordGrounds[i] = words[i].words.ground;
			self._biomeWords[i] = words[i].biomeWordIndex;
			self._groundWords[i] = words[i].groundWordIndex;
		}
	}
	// what the plants read of a place, here for any point (Renderer's plants pass the same)
	const auto& landCell = island.GetCell(cell);
	const auto altitude = std::min<uint16_t>(island.GetCellAltitude(landCell), 255);
	// the land's fresh water (its bodies cut off from the sea, its rivers, its fresh-water ambient types), once a land
	// and for the rules of the Serapeum Library's nature settings, as the plants' pass keeps it
	if (self._freshWaterOf != materials.data() || !(self._freshWaterMadeWith == self._freshWaterRules) ||
	    self._freshWater.empty() || self._freshWaterRivers != self._riverBedsNow)
	{
		const mod_plants::LandReads reads {
		    .material = [](glm::u16vec2 at) { return ecs::terrain_material::AtCell(at); },
		    .cell = [&island](glm::u16vec2 at) -> const lnd::LNDCell* {
			    return ecs::terrain_material::HasLandBlock(at) ? &island.GetCell(at) : nullptr;
		    },
		    .altitude = [&island](const lnd::LNDCell& landCell) { return island.GetCellAltitude(landCell); },
		    .noise = [](glm::u16vec2 at) { return Locator::terrainSystem::value().GetNoise(glm::u8vec2(at)); },
		    .heightAt = [&island](glm::vec2 place) { return island.GetHeightAt(place); },
		    .countries = island.GetCountries(),
		    .materials = materials,
		};
		self._freshWater = mod_plants::FreshWaterMapOf(reads, self._freshWaterRules, ecs::land_prints::RiverBedTriangles());
		// and whether the land is volcanic, its generic ground volcanic too (the plants' pass reads the same)
		self._volcanicLand = mod_plants::VolcanicLandOf(reads);
		self._freshWaterOf = materials.data();
		self._freshWaterMadeWith = self._freshWaterRules;
		self._freshWaterRivers = self._riverBedsNow;
	}
	constexpr int k_FreshWaterReach = 10;
	const auto distances = mod_ground::FreshWaterNear(
	    [&self, cell](int dx, int dz) {
		    const int cx = cell.x + dx;
		    const int cz = cell.y + dz;
		    if (cx < 0 || cz < 0 || cx >= 512 || cz >= 512)
		    {
			    return false;
		    }
		    return static_cast<bool>(self._freshWater.at((static_cast<size_t>(cx) * 512) + static_cast<size_t>(cz)));
	    },
	    k_FreshWaterReach, mod_plants::k_FarFromFreshWater);
	mod_world::Inputs inputs {
	    .point = point,
	    .heightsAlongX = {island.GetHeightAt({point.x - 0.5f, point.y}), island.GetHeightAt({point.x + 0.5f, point.y})},
	    .heightsAlongZ = {island.GetHeightAt({point.x, point.y - 0.5f}), island.GetHeightAt({point.x, point.y + 0.5f})},
	    .altitude = static_cast<float>(altitude),
	    .flags = mod_ground::FlagsOf(landCell),
	    .freshWater = distances.at(4),
	    .drawn = mod_ground::DrawnOf(landCell,
	                                 mod_ground::DrawnEntry(island.GetCellAltitude(landCell),
	                                                        Locator::terrainSystem::value().GetNoise(glm::u8vec2(cell))),
	                                 island.GetCountries(), materials),
	    .materials = materials};
	if (inputs.drawn->firstIndex.has_value() && inputs.drawn->secondIndex.has_value())
	{
		inputs.firstFigure = &self._figures.at(*inputs.drawn->firstIndex);
		inputs.secondFigure = &self._figures.at(*inputs.drawn->secondIndex);
	}
	inputs.volcanicLand = self._volcanicLand;
	inputs.wordBiomes = self._wordBiomes;
	inputs.wordGrounds = self._wordGrounds;
	inputs.biomeWords = self._biomeWords;
	inputs.groundWords = self._groundWords;
	const auto read = mod_world::ReadingOf(inputs);
	const auto thousandths = [](float value) { return static_cast<int64_t>(std::lround(static_cast<double>(value) * 1000.0)); };
	*reading = ModSdkReading {.biome = static_cast<uint32_t>(read.biome),
	                          .material = read.ground.value_or(ecs::terrain_material::AtCell(cell)),
	                          .flags = read.flags,
	                          .slope = thousandths(read.slope),
	                          .altitude = thousandths(read.altitude),
	                          .freshWater = read.freshWater >= mod_plants::k_FarFromFreshWater ? k_ModSdkFarFromWater
	                                                                                           : thousandths(read.freshWater),
	                          .green = thousandths(read.measures.green),
	                          .brown = thousandths(read.measures.brown),
	                          .light = thousandths(read.measures.light),
	                          .sand = thousandths(read.measures.sand),
	                          .dark = thousandths(read.measures.dark),
	                          .nearWhite = read.measures.nearWhite ? 1 : 0,
	                          .figure = thousandths(read.figureShare),
	                          .biomeWord = read.biomeWord.has_value() ? *read.biomeWord + 1 : 0,
	                          .groundWord = read.groundWord.has_value() ? *read.groundWord + 1 : 0};
	return 1;
}

void ModScripts::ApplyData(InfoConstants& info)
{
	// the things' events from the first land on: the registry is there once the game's data is read
	ConnectThingEvents();
	// the variants keep their places through a data stage applied again (the things of variants hold them)
	_variants = mod_data::KeepPlaces(std::move(_variants), {});
	_variantAnimals.assign(_variants.size(), std::nullopt);
	// the plant kinds whatever the data stage gave the tables: a plant mod has no table entries
	if (_scripts == nullptr || _library.eachData == nullptr)
	{
		LoadPlants();
		return;
	}
	std::vector<mod_data::Entry> entries;
	_library.eachData(
	    _scripts,
	    [](const char* modId, const char* table, const char* row, const char* base, const char* field, int64_t value,
	       const char* text, void* context) {
		    static_cast<std::vector<mod_data::Entry>*>(context)->push_back(
		        {.mod = modId,
		         .table = table,
		         .row = row,
		         .base = base,
		         .field = field,
		         .value = value,
		         .text = text != nullptr ? std::optional<std::string>(text) : std::nullopt});
	    },
	    &entries);
	// the original's rows' fields each mod edits, for the conflict marks (a variant's are its own)
	_dataClaims.clear();
	for (const auto& entry : entries)
	{
		if (entry.base.empty())
		{
			_dataClaims.push_back({.mod = entry.mod, .thing = entry.table + " " + entry.row + " " + entry.field});
		}
	}
	if (entries.empty())
	{
		LoadPlants();
		return;
	}
	auto applied = mod_data::Apply(info, entries);
	for (const auto& error : applied.errors)
	{
		LogLine(error);
	}
	_variants = mod_data::KeepPlaces(std::move(_variants), std::move(applied.variants));
	_variantAnimals.clear();
	for (const auto& variant : _variants)
	{
		_variantAnimals.push_back(
		    variant.current && variant.table == "animal" ? std::optional(mod_data::AnimalRow(info, variant)) : std::nullopt);
	}
	LoadVariantMeshes(info);
	LoadPlants();
	LogLine(std::to_string(entries.size()) + " data entries applied to the game's tables, " + std::to_string(_variants.size()) +
	        " variants");
}

void ModScripts::ReadSettings(const std::filesystem::path& profileFolder)
{
	_settingsFolder = profileFolder / mod_settings::k_Folder;
	if (_scripts == nullptr || _library.setSetting == nullptr || !Locator::filesystem::has_value())
	{
		return;
	}
	const auto settings = Settings();
	std::vector<std::string> mods;
	for (const auto& setting : settings)
	{
		if (std::ranges::find(mods, setting.mod) == mods.end())
		{
			mods.push_back(setting.mod);
		}
	}
	for (const auto& mod : mods)
	{
		const auto path = *_settingsFolder / (mod + ".txt");
		const auto bytes = Locator::filesystem::value().ReadUserFile(path);
		if (!bytes.has_value())
		{
			continue;
		}
		const auto read = mod_settings::Parse(std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()));
		for (const auto& error : read.errors)
		{
			LogLine(path.generic_string() + ": " + error + ", left out");
		}
		// the values of settings the mod no longer has (a renamed or dropped setting), left out with one line for the file
		size_t unknown = 0;
		for (const auto& entry : read.entries)
		{
			const auto found = std::ranges::find_if(
			    settings, [&](const ModSetting& setting) { return setting.mod == mod && setting.name == entry.name; });
			if (found == settings.end())
			{
				++unknown;
				continue;
			}
			const auto value =
			    mod_settings::ValueOf(entry.value, found->kind, found->least, found->most, found->step, found->choices);
			if (!value.has_value() || _library.setSetting(_scripts, mod.c_str(), entry.name.c_str(), *value) != 0)
			{
				LogLine(path.generic_string() + ":" + std::to_string(entry.line) + ": " + entry.value +
				        " is not one of the values of " + entry.name + ", its default kept");
			}
		}
		if (unknown > 0)
		{
			LogLine(path.generic_string() + ": " + std::to_string(unknown) + " saved values of settings " + mod +
			        " no longer has, left out");
		}
	}
	// the plants' view follows the profile's settings
	ReadPlantsView();
}

bool ModScripts::ChangeSetting(std::string_view mod, std::string_view name, int64_t value)
{
	const auto settings = Settings();
	const auto found =
	    std::ranges::find_if(settings, [&](const ModSetting& setting) { return setting.mod == mod && setting.name == name; });
	if (found == settings.end() || value < found->least || value > found->most || (value - found->least) % found->step != 0)
	{
		return false;
	}
	if (found->play)
	{
		// fixed for the game played now: it counts from the next start
		_nextPlaySettings[found->mod + ":" + found->name] = value;
	}
	else if (_library.setSetting == nullptr ||
	         _library.setSetting(_scripts, found->mod.c_str(), found->name.c_str(), value) != 0)
	{
		return false;
	}
	// a preset's value sets the settings it gives, each as the player's own change (a preset sets no preset)
	for (const auto& given : PresetValues())
	{
		if (given.mod == mod && given.preset == name && given.choice == value)
		{
			ChangeSetting(given.mod, given.setting, given.value);
		}
	}
	WriteSettingsFile(found->mod);
	ReadPlantsView();
	return true;
}

void ModScripts::WriteSettingsFile(const std::string& mod) const
{
	if (!_settingsFolder.has_value() || !Locator::filesystem::has_value())
	{
		return;
	}
	// only the values the player changed, so a later change of a default reaches a player who never touched it
	std::vector<mod_settings::Kept> kept;
	for (const auto& setting : Settings())
	{
		if (setting.mod == mod)
		{
			kept.push_back({.name = setting.name,
			                .value = setting.value,
			                .defaultValue = setting.defaultValue,
			                .kind = setting.kind,
			                .choices = setting.choices});
		}
	}
	const auto text = mod_settings::Write(mod_settings::ChangedValues(kept));
	auto& fileSystem = Locator::filesystem::value();
	fileSystem.MakeFolder(*_settingsFolder);
	const auto* bytes = reinterpret_cast<const uint8_t*>(text.data());
	fileSystem.WriteFile(*_settingsFolder / (mod + ".txt"), {bytes, text.size()});
}

void ModScripts::LoadModMeshes()
{
	if (_library.importModel == nullptr || !Locator::resources::has_value())
	{
		return;
	}
	for (auto& replacement : _meshReplacements)
	{
		if (replacement.loaded || replacement.tried)
		{
			continue;
		}
		std::string reason;
		const std::optional<ModelCheck> check =
		    replacement.share >= 100
		        ? std::optional(ModelCheck {.original = OriginalShapeOf(replacement.baseMesh),
		                                    .collision = replacement.ownCollision ? mod_model::Collision::Own
		                                                                          : mod_model::Collision::Original})
		        : std::nullopt;
		replacement.loaded = ImportMesh(replacement.mod, replacement.modMesh, {}, reason, check);
		// one that fails is not tried again at the next land: its line is said once
		replacement.tried = true;
		Log(this, replacement.mod.c_str(),
		    (replacement.loaded ? replacement.modMesh + " imported" : replacement.modMesh + " not imported: " + reason)
		        .c_str());
	}
	IndexReplacements();
}

mod_model::OriginalShape ModScripts::OriginalShapeOf(uint32_t baseMesh)
{
	mod_model::OriginalShape shape;
	if (!Locator::resources::has_value())
	{
		return shape;
	}
	const auto& meshes = Locator::resources::value().GetMeshes();
	const auto id = resources::HashIdentifier(static_cast<MeshId>(baseMesh));
	if (!meshes.Contains(id))
	{
		return shape;
	}
	const auto& mesh = *meshes.Handle(id);
	shape.submeshes = mesh.GetNumSubMeshes();
	shape.bones = static_cast<uint32_t>(mesh.GetBoneParents().size());
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		if (!subMesh->IsPhysics())
		{
			shape.triangles += static_cast<uint32_t>(subMesh->GetCollisionIndices().size() / 3);
		}
	}
	const auto box = mesh.GetBoundingBox();
	shape.extent = box.maxima - box.minima;
	return shape;
}

bool ModScripts::ImportMesh(const std::string& mod, const std::string& modMesh, std::span<const l3d::L3DBone> bones,
                            std::string& reason, const std::optional<ModelCheck>& check)
{
	if (_library.importModel == nullptr || !Locator::resources::has_value())
	{
		reason = "no model import";
		return false;
	}
	// `<modid>:assets/<name>`: the mod's folder is its id
	const auto path = modMesh.substr(modMesh.find(':') + 1);
	struct Import
	{
		const std::string* modMesh;
		std::span<const l3d::L3DBone> bones;
		std::string reason;
		bool loaded {false};
		KeptModel kept;
		std::vector<std::string> warnings;
		const std::optional<ModelCheck>* check;
		std::vector<mod_model::Finding> findings;
	} import {.modMesh = &modMesh, .bones = bones, .check = &check};
	const auto made = [](const ModSdkModel* model, void* context) {
		auto& state = *static_cast<Import*>(context);
		// a replacement is checked against the original first; one with an error is not made
		if (state.check->has_value())
		{
			state.findings = mod_model::Check(*model, (*state.check)->original, (*state.check)->collision);
			if (std::ranges::any_of(state.findings, &mod_model::Finding::error))
			{
				state.reason = "its model has errors";
				return;
			}
		}
		// a mod's mesh welded and in the vertex cache's order as it loads (the original's meshes never are)
		mod_model::OptimisedModel optimised;
		mod_model::Optimise(*model, optimised);
		model = &optimised.model;
		auto& resources = Locator::resources::value();
		auto& textures = resources.GetTextures();
		std::vector<uint32_t> textureIds;
		for (uint32_t i = 0; i < model->imageCount; ++i)
		{
			const auto& image = model->images[i];
			const auto name = *state.modMesh + "/image" + std::to_string(i);
			const auto id = entt::hashed_string(name.c_str()).value();
			const std::vector<uint8_t> rgba(image.rgba, image.rgba + (static_cast<size_t>(image.width) * image.height * 4));
			textures.Load(id, resources::Texture2DLoader::FromModRgbaTag {}, name, static_cast<uint16_t>(image.width),
			              static_cast<uint16_t>(image.height), rgba);
			textureIds.push_back(id);
		}
		const auto file = mod_model::ToL3D(*model, textureIds, state.bones);
		resources.GetMeshes().Load(entt::hashed_string(state.modMesh->c_str()).value(),
		                           resources::L3DLoader::FromDynamicFileTag {}, *state.modMesh, file);
		state.loaded = true;
		// kept for the models a thing's choices make
		state.kept = KeptModel {.name = *state.modMesh,
		                        .copy = mod_model::Copy(*model),
		                        .textures = std::move(textureIds),
		                        .bones = {state.bones.begin(), state.bones.end()}};
		for (uint32_t w = 0; w < model->warningCount; ++w)
		{
			state.warnings.emplace_back(model->warnings[w] != nullptr ? model->warnings[w] : "");
		}
	};
	const auto tell = [](const char* line, void* context) { static_cast<Import*>(context)->reason = line; };
	try
	{
		_library.importModel(_library.modsFolder.c_str(), mod.c_str(), path.c_str(), made, tell, &import);
	}
	catch (const std::exception& e)
	{
		import.reason = e.what();
	}
	reason = import.reason;
	for (const auto& warning : import.warnings)
	{
		Log(this, mod.c_str(), (modMesh + ": " + warning).c_str());
	}
	for (const auto& finding : import.findings)
	{
		Log(this, mod.c_str(), (modMesh + (finding.error ? ": error: " : ": warning: ") + finding.text).c_str());
	}
	if (import.loaded)
	{
		_models[entt::hashed_string(modMesh.c_str()).value()] = std::move(import.kept);
	}
	return import.loaded;
}

std::optional<entt::id_type> ModScripts::ModModelOf(entt::entity entity) const
{
	const auto& registry = Locator::entitiesRegistry::value();
	if (const auto* slots = registry.TryGet<const ecs::components::ModelSlots>(entity); slots != nullptr)
	{
		return slots->model;
	}
	if (const auto* draw = registry.TryGet<const ecs::components::DrawMesh>(entity); draw != nullptr)
	{
		return _models.contains(draw->id) ? std::optional(draw->id) : std::nullopt;
	}
	if (const auto* mesh = registry.TryGet<const ecs::components::Mesh>(entity); mesh != nullptr)
	{
		if (const auto drawn = DrawnMesh(mesh->id); drawn.has_value() && _models.contains(*drawn))
		{
			return drawn;
		}
	}
	return std::nullopt;
}

int ModScripts::Choose(uint32_t thing, bool slot, std::string_view part, std::string_view choice)
{
	const auto entity = LiveThing(thing);
	if (!entity.has_value())
	{
		return k_ModSdkThingGone;
	}
	const auto model = ModModelOf(*entity);
	if (!model.has_value())
	{
		return k_ModSdkNoModModel;
	}
	const auto& kept = _models.at(*model);
	// a name with a space could not be saved
	if (part.find(' ') != std::string_view::npos || choice.find(' ') != std::string_view::npos)
	{
		return k_ModSdkNoSuchPart;
	}
	if (slot ? !mod_model::IsSlot(kept.copy, part)
	         : std::ranges::none_of(kept.copy.submeshes, [part](const auto& submesh) { return submesh.name == part; }))
	{
		return k_ModSdkNoSuchPart;
	}
	if (slot ? !mod_model::IsChoice(kept.copy, part, choice) : !mod_model::TakesMaterial(kept.copy, part, choice))
	{
		return k_ModSdkNoSuchChoice;
	}
	auto& registry = Locator::entitiesRegistry::value();
	auto* slots = registry.TryGet<ecs::components::ModelSlots>(*entity);
	if (slots == nullptr)
	{
		slots =
		    &registry.AssignOrReplaceState<ecs::components::ModelSlots>(*entity, ecs::components::ModelSlots {.model = *model});
	}
	(slot ? slots->choices.slots : slots->choices.materials)[std::string(part)] = std::string(choice);
	// the model those choices make, made once
	const auto name = mod_model::ComposedName(kept.name, slots->choices);
	const auto id = entt::hashed_string(name.c_str()).value();
	if (!_composed.contains(id) && Locator::resources::has_value())
	{
		const auto composed = mod_model::Compose(kept.copy, slots->choices);
		const auto view = mod_model::ViewOf(composed);
		const auto file = mod_model::ToL3D(view.model, kept.textures, kept.bones);
		Locator::resources::value().GetMeshes().Load(id, resources::L3DLoader::FromDynamicFileTag {}, name, file);
		_composed[id] = name;
	}
	registry.AssignOrReplace<ecs::components::DrawMesh>(*entity,
	                                                    ecs::components::DrawMesh {.id = id, .submeshId = 0, .bbSubmeshId = 0});
	return k_ModSdkChosen;
}

int ModScripts::SetSlot(void* context, uint32_t thing, const char* slot, const char* choice)
{
	return static_cast<ModScripts*>(context)->Choose(thing, true, slot != nullptr ? slot : "", choice != nullptr ? choice : "");
}

int ModScripts::SetMaterial(void* context, uint32_t thing, const char* object, const char* material)
{
	return static_cast<ModScripts*>(context)->Choose(thing, false, object != nullptr ? object : "",
	                                                 material != nullptr ? material : "");
}

std::optional<std::string> ModScripts::ModOfRole(std::string_view role) const
{
	if (_scripts == nullptr || _library.eachRole == nullptr)
	{
		return std::nullopt;
	}
	struct Found
	{
		std::string_view role;
		std::optional<std::string> mod;
	} found {.role = role};
	_library.eachRole(
	    _scripts,
	    [](const char* modId, const char* taken, void* context) {
		    auto& into = *static_cast<Found*>(context);
		    if (!into.mod.has_value() && into.role == taken)
		    {
			    into.mod = modId;
		    }
	    },
	    &found);
	return found.mod;
}

std::optional<ModScriptsInterface::GroundWords> ModScripts::GroundWordsOf(std::string_view texture) const
{
	if (_scripts == nullptr || _library.eachGroundWords == nullptr)
	{
		return std::nullopt;
	}
	struct Found
	{
		std::string_view texture;
		std::optional<GroundWords> words;
	} found {.texture = texture};
	_library.eachGroundWords(
	    _scripts,
	    [](const char* modId, const char* named, const char* biome, const char* ground, void* context) {
		    // the last mod's in the load order for the same texture: a later mod's words over the library's own
		    auto& into = *static_cast<Found*>(context);
		    if (into.texture != named)
		    {
			    return;
		    }
		    // each word what the mods' reads take it for (k_ModSdkBiomeWords, k_ModSdkGroundWords)
		    const auto indexOf = [](std::string_view word, std::span<const ModSdkWord> words,
		                            std::span<const char* const> names) {
			    const auto found = std::ranges::find_if(words, [word](const ModSdkWord& one) { return word == one.word; });
			    if (found == words.end())
			    {
				    return -1;
			    }
			    const auto named = std::ranges::find(names, std::string_view(found->means));
			    return named != names.end() ? static_cast<int>(named - names.begin()) : -1;
		    };
		    into.words = GroundWords {.biome = indexOf(biome, k_ModSdkBiomeWords, k_ModSdkBiomes),
		                              .ground = indexOf(ground, k_ModSdkGroundWords, k_ModSdkGrounds),
		                              .biomeWord = biome,
		                              .groundWord = ground,
		                              .mod = modId};
	    },
	    &found);
	return found.words;
}

ModScriptsInterface::MaterialWords ModScripts::WordsOfTexture(std::string_view name, std::string_view key) const
{
	MaterialWords material;
	if (auto named = GroundWordsOf(name); named.has_value())
	{
		material = {.words = std::move(*named), .source = WordsSource::Name};
	}
	else if (auto keyed = key.empty() ? std::nullopt : GroundWordsOf(key); keyed.has_value())
	{
		const bool library = keyed->mod == k_LibraryMod;
		material = {.words = std::move(*keyed), .source = library ? WordsSource::LibraryDefault : WordsSource::ModKey};
	}
	// each word's own index in the SDK's lists
	const auto indexIn = [](std::string_view word, std::span<const ModSdkWord> words) {
		const auto found = std::ranges::find_if(words, [word](const ModSdkWord& one) { return word == one.word; });
		return found != words.end() ? static_cast<int>(found - words.begin()) : -1;
	};
	material.biomeWordIndex = indexIn(material.words.biomeWord, k_ModSdkBiomeWords);
	material.groundWordIndex = indexIn(material.words.groundWord, k_ModSdkGroundWords);
	return material;
}

std::span<const ModScriptsInterface::MaterialWords> ModScripts::MaterialWordsOfLand() const
{
	if (!Locator::terrainSystem::has_value())
	{
		return {};
	}
	const auto& island = Locator::terrainSystem::value();
	const auto names = island.GetMaterialNames();
	if (_materialWordsOf != names.data() || _materialWords.size() != names.size())
	{
		// by the texture's name on this land, else by its key (the same texture's words on every land), each the last
		// mod's in the load order: a later mod's over the library's own
		const auto keys = island.GetMaterialKeys();
		_materialWords.assign(names.size(), {});
		for (size_t i = 0; i < names.size(); ++i)
		{
			_materialWords[i] = WordsOfTexture(names[i], i < keys.size() ? std::string_view(keys[i]) : std::string_view {});
		}
		_materialWordsOf = names.data();
		++_materialWordsRevision;
	}
	return _materialWords;
}

void ModScripts::ReadPlantsView()
{
	_plantsView = {60.0f, 1.0f};
	_plantsBend = {k_PlantsBendRadius, 1.0f};
	_plantsBudget = k_PlantsBudget;
	_plantsFrameTarget = k_PlantsFrameTarget;
	_plantsWind = 1.0f;
	_plantsFootprintMargin = k_PlantsFootprintMargin;
	_freshWaterRules = {};
	_displayOptions = {};
	// the display options, of the mod that took the display role (sdk.define.display)
	if (const auto frameCounter = RoleSetting("display", "frame_counter"); frameCounter.has_value())
	{
		_displayOptions.frameCounter = debug::frame_counter::DisplayChoice(*frameCounter);
	}
	if (const auto vsync = RoleSetting("display", "vsync"); vsync.has_value())
	{
		_displayOptions.vsync = debug::frame_counter::DisplayChoice(*vsync);
	}
	for (const auto& setting : Settings())
	{
		// nature's settings, of the Serapeum Library only (another mod's of the same name are its own)
		if (setting.mod != k_LibraryMod)
		{
			continue;
		}
		else if (setting.name == "distance")
		{
			_plantsView.first = static_cast<float>(setting.value);
		}
		else if (setting.name == "amount")
		{
			_plantsView.second = static_cast<float>(setting.value) / 100.0f;
		}
		else if (setting.name == "wind")
		{
			_plantsWind = static_cast<float>(std::clamp<int64_t>(setting.value, 0, 1000)) / 100.0f;
		}
		else if (setting.name == "hand_bend")
		{
			_plantsBend.second = static_cast<float>(setting.value) / 100.0f;
		}
		else if (setting.name == "keep_fps")
		{
			// the frame rate kept, under the engine's budget a frame; 0: neither
			_plantsFrameTarget = static_cast<uint32_t>(std::clamp<int64_t>(setting.value, 0, 240));
			_plantsBudget = _plantsFrameTarget == 0 ? 0 : k_PlantsBudget;
		}
	}
	ApplyPlantSettings();
	ApplyCritterSettings();
	// the vertical sync a mod chooses, at once; the game's own back when the choice goes back to it
	if (!Locator::config::has_value() || !Locator::rendererInterface::has_value())
	{
		return;
	}
	auto& config = Locator::config::value();
	if (_displayOptions.vsync.has_value())
	{
		_gameVsync = _gameVsync.value_or(config.vsync);
	}
	const auto vsync = _displayOptions.vsync.has_value() ? _displayOptions.vsync : std::exchange(_gameVsync, std::nullopt);
	if (vsync.has_value() && *vsync != config.vsync)
	{
		config.vsync = *vsync;
		Locator::rendererInterface::value().SetVsync(*vsync);
	}
}

void ModScripts::ApplyPlantSettings()
{
	if (_plantDefinitions.size() != _plants.size())
	{
		return;
	}
	const auto settings = Settings();
	for (size_t k = 0; k < _plants.size(); ++k)
	{
		const auto& defined = _plantDefinitions[k];
		mod_plants::GroupSettings group;
		// a group switched off (`<group>_enabled`, a settings page's section): none of its kinds grows
		bool groupEnabled = true;
		// and the group's share of the draw distance (`<group>_distance`, percent)
		float distanceShare = 1.0f;
		for (const auto& setting : settings)
		{
			if (defined.group.empty() || setting.mod != defined.mod || !setting.name.starts_with(defined.group))
			{
				continue;
			}
			const auto what = std::string_view(setting.name).substr(defined.group.size());
			if (what == "_density")
			{
				group.density = setting.value;
			}
			else if (what == "_size")
			{
				group.size = setting.value;
			}
			else if (what == "_max_slope")
			{
				group.maxSlope = setting.value;
			}
			else if (what == "_tint")
			{
				group.tint = setting.value != 0;
			}
			else if (what == "_saturation")
			{
				group.saturation = setting.value;
			}
			else if (what == "_distance")
			{
				constexpr float k_Percent = 0.01f;
				distanceShare = static_cast<float>(std::clamp<int64_t>(setting.value, 10, 100)) * k_Percent;
			}
			else if (what == "_shallows")
			{
				group.shallows = setting.value;
			}
			else if (what == "_enabled")
			{
				groupEnabled = setting.value != 0;
			}
			// a preset of the group's amount (`<group>_amount`, a choice of off, sparse, normal and lush)
			else if (what == "_amount")
			{
				if (const auto percent = mod_plants::ChosenAmountPercent(setting.value, setting.choices); percent.has_value())
				{
					group.density = *percent;
				}
			}
			else if (what == "_shape" && static_cast<size_t>(setting.value) < setting.choices.size())
			{
				const auto shape = mod_plants::ShapeOf(setting.choices[static_cast<size_t>(setting.value)]);
				group.billboard = shape == mod_plants::k_BillboardShape;
				group.planes = shape == mod_plants::k_CrossShape ? 2 : (shape == mod_plants::k_Cross3Shape ? 3 : 1);
			}
		}
		// a kind tints only with its tint picture, imported for a tinted kind or one of a group
		const bool tintable = !defined.texture.empty() && (defined.tinted || !defined.group.empty());
		_plants[k] = mod_plants::Adjusted(defined, group, tintable);
		// then its mod's settings for all its kinds, `all_density` and `all_size` (percent), over its group's
		mod_plants::KindSettings all;
		for (const auto& setting : settings)
		{
			if (setting.mod == defined.mod && setting.name == mod_plants::k_AllDensitySetting)
			{
				all.density = setting.value;
			}
			else if (setting.mod == defined.mod && setting.name == mod_plants::k_AllSizeSetting)
			{
				all.size = setting.value;
			}
			// or its mod's preset over all its kinds (`all_amount`, off, sparse, normal and lush)
			else if (setting.mod == defined.mod && setting.name == mod_plants::k_AllAmountSetting &&
			         static_cast<size_t>(setting.value) < setting.choices.size() && !all.density.has_value())
			{
				all.density = mod_plants::AmountPercent(setting.choices[static_cast<size_t>(setting.value)]);
			}
		}
		_plants[k] = mod_plants::WithKindSettings(_plants[k], all);
		// and the kind's own settings over its group's, from its mod's list `kinds`, or any list of its mod with the
		// kind among its items (one item a kind, by its name: a page of sections lists each section's kinds apart)
		const auto name = std::string_view(defined.id).substr(std::min(defined.mod.size() + 1, defined.id.size()));
		const auto ownSetting = [&settings, &defined, name](std::string_view field) -> const ModSetting* {
			const std::string tail = "." + std::string(name) + "." + std::string(field);
			for (const auto& setting : settings)
			{
				if (setting.mod == defined.mod && setting.name.size() > tail.size() && setting.name.ends_with(tail) &&
				    setting.name.find('.') == setting.name.size() - tail.size())
				{
					return &setting;
				}
			}
			return nullptr;
		};
		const auto own = [&ownSetting](std::string_view field) -> std::optional<int64_t> {
			const auto* setting = ownSetting(field);
			return setting != nullptr ? std::optional<int64_t>(setting->value) : std::nullopt;
		};
		mod_plants::KindSettings settingsOfKind;
		if (const auto enabled = own("enabled"); enabled.has_value())
		{
			settingsOfKind.enabled = *enabled != 0;
		}
		settingsOfKind.density = own("density");
		// or its amount, a choice of few, normal and many (a list's `amount` field), read by its chosen word, whatever
		// the order the list gives them in
		if (const auto* amount = ownSetting("amount"); amount != nullptr && !settingsOfKind.density.has_value())
		{
			settingsOfKind.density = mod_plants::ChosenAmountPercent(amount->value, amount->choices);
		}
		settingsOfKind.size = own("size");
		settingsOfKind.maxSlope = own("max_slope");
		if (const auto biomes = own("biomes"); biomes.has_value())
		{
			settingsOfKind.biomes = static_cast<uint64_t>(*biomes);
		}
		if (!groupEnabled)
		{
			settingsOfKind.enabled = false;
		}
		_plants[k] = mod_plants::WithKindSettings(_plants[k], settingsOfKind);
		_plants[k].distanceShare = distanceShare;
	}
}

void ModScripts::LoadCritters()
{
	_critters.clear();
	if (_scripts == nullptr || _library.eachCritter == nullptr)
	{
		return;
	}
	struct Read
	{
		std::vector<mod_critters::CritterKind> kinds;
		std::vector<std::string> errors;
	} read;
	_library.eachCritter(
	    _scripts,
	    [](const char* modId, const char* name, const char* animation, const char* kind, const char* colour, int64_t density,
	       int64_t sizeLeast, int64_t sizeMost, int64_t loop, int when, const char* group, void* context) {
		    auto& state = *static_cast<Read*>(context);
		    std::string error;
		    if (auto made = mod_critters::MakeKind(modId, name, animation, kind, colour != nullptr ? colour : "", density,
		                                           sizeLeast, sizeMost, loop, when, group != nullptr ? group : "", error);
		        made.has_value())
		    {
			    state.kinds.push_back(std::move(*made));
		    }
		    else
		    {
			    state.errors.push_back(std::move(error));
		    }
	    },
	    &read);
	// the kinds' words and movement (sdk.define.critter's words and movement), each on its kind
	if (_library.eachCritterMovement != nullptr)
	{
		_library.eachCritterMovement(
		    _scripts,
		    [](const char* modId, const char* name, const ModSdkCritterMovement* movement, void* context) {
			    auto& kinds = static_cast<Read*>(context)->kinds;
			    const auto kind = std::ranges::find_if(kinds, [modId, name](const mod_critters::CritterKind& one) {
				    return one.mod == modId && one.name == name;
			    });
			    if (kind != kinds.end() && movement != nullptr)
			    {
				    mod_critters::ApplyMovement(*kind, *movement);
			    }
		    },
		    &read);
	}
	for (const auto& error : read.errors)
	{
		LogLine(error + ": the critter is left out");
	}
	if (_library.importAnimation == nullptr || !Locator::resources::has_value())
	{
		return;
	}
	auto& textures = Locator::resources::value().GetTextures();
	for (auto& kind : read.kinds)
	{
		// its GIF's frames in one atlas, in the texture cache under <mod>:<animation> (once for kinds sharing it)
		struct Atlas
		{
			uint32_t width {0};
			uint32_t height {0};
			std::vector<uint8_t> texels;
			mod_critters::Frames frames;
			bool loaded {false};
		} atlas;
		const auto given = _library.importAnimation(
		    _library.modsFolder.c_str(), kind.mod.c_str(), kind.animation.c_str(),
		    [](uint32_t width, uint32_t height, const uint8_t* rgba, uint32_t frameWidth, uint32_t frameHeight,
		       uint32_t columns, uint32_t frames, const uint32_t* delays, void* context) {
			    auto& state = *static_cast<Atlas*>(context);
			    state.width = width;
			    state.height = height;
			    state.texels.assign(rgba, rgba + (static_cast<size_t>(width) * height * 4));
			    state.frames = {.frameWidth = frameWidth,
			                    .frameHeight = frameHeight,
			                    .columns = columns,
			                    .rows = columns > 0 ? (frames + columns - 1) / columns : 1,
			                    .delays = std::vector<uint32_t>(delays, delays + frames)};
			    state.loaded = frames > 0;
		    },
		    &atlas);
		const auto id = kind.mod + ":" + kind.name;
		if (!atlas.loaded)
		{
			LogLine(id + ": " + kind.animation + (given == 1 ? ".gif is not there" : ".gif is no GIF it reads") +
			        "; the critter is left out");
			continue;
		}
		const auto name = kind.mod + ":" + kind.animation;
		if (const auto textureId = entt::hashed_string(name.c_str()).value(); !textures.Contains(textureId))
		{
			textures.Load(textureId, resources::Texture2DLoader::FromModRgbaTag {}, name, static_cast<uint16_t>(atlas.width),
			              static_cast<uint16_t>(atlas.height), atlas.texels);
		}
		kind.frames = std::move(atlas.frames);
		kind.frames.texture = name;
		// the widest frame and each frame's wings' angle, for a butterfly's hinged wings
		const auto widths = mod_critters::SeenWidthsOf(kind.frames, atlas.texels, atlas.width, atlas.height);
		// a firefly's glowing abdomen is a body between its wings, measured from its GIF; a butterfly's body is a thin
		// line, its wings meeting at it (measured, a butterfly's folded wings would read as a body)
		mod_critters::ReadWings(kind.frames, widths,
		                        kind.kind == mod_critters::Kind::Firefly
		                            ? mod_critters::BodyWidthOf(kind.frames, atlas.texels, atlas.width, atlas.height, widths)
		                            : 0U);
		_critters.push_back(std::move(kind));
	}
	if (!_critters.empty())
	{
		LogLine(std::to_string(_critters.size()) + " critter kinds");
	}
	// as defined, then with what their groups' settings set
	_critterDefinitions = _critters;
	ApplyCritterSettings();
}

void ModScripts::ApplyCritterSettings()
{
	if (_critterDefinitions.size() != _critters.size())
	{
		return;
	}
	const auto settings = Settings();
	for (size_t k = 0; k < _critters.size(); ++k)
	{
		auto kind = _critterDefinitions[k];
		// its group's section of its mod's page: `<group>_enabled`, `_density` and `_size` (percent)
		for (const auto& setting : settings)
		{
			if (kind.group.empty() || setting.mod != kind.mod || !setting.name.starts_with(kind.group))
			{
				continue;
			}
			constexpr float k_Percent = 0.01f;
			const auto what = std::string_view(setting.name).substr(kind.group.size());
			if (what == "_enabled" && setting.value == 0)
			{
				kind.density = 0.0f;
				// a firefly's insect has no density of its own: it is drawn at the game's fireflies, so it goes too
				kind.sizeLeast = 0.0f;
				kind.sizeMost = 0.0f;
			}
			else if (what == "_density")
			{
				kind.density *= static_cast<float>(setting.value) * k_Percent;
			}
			else if (what == "_size")
			{
				kind.sizeLeast *= static_cast<float>(setting.value) * k_Percent;
				kind.sizeMost *= static_cast<float>(setting.value) * k_Percent;
			}
			else if (what == "_distance")
			{
				kind.distanceShare = static_cast<float>(std::clamp<int64_t>(setting.value, 10, 100)) * k_Percent;
			}
		}
		_critters[k] = std::move(kind);
	}
}

void ModScripts::LoadAmbiences()
{
	if (_ambiences == nullptr)
	{
		_ambiences = std::make_unique<audio::ModAmbiencePlayer>();
	}
	if (_scripts == nullptr || _library.eachAmbience == nullptr || _library.readSound == nullptr)
	{
		_ambiences->Clear();
		return;
	}
	struct Defined
	{
		std::string mod;
		std::string name;
		std::string sound;
		std::string place;
		int64_t volume {50};
	};
	std::vector<Defined> defined;
	_library.eachAmbience(
	    _scripts,
	    [](const char* modId, const char* name, const char* sound, const char* place, int64_t volume, void* context) {
		    static_cast<std::vector<Defined>*>(context)->push_back(
		        {.mod = modId, .name = name, .sound = sound, .place = place, .volume = volume});
	    },
	    &defined);
	std::vector<audio::ModAmbiencePlayer::Ambience> ambiences;
	for (const auto& ambience : defined)
	{
		const auto id = ambience.mod + ":" + ambience.name;
		const auto place = mod_ambience::PlaceOf(ambience.place);
		std::vector<uint8_t> bytes;
		const auto given = _library.readSound(
		    _library.modsFolder.c_str(), ambience.mod.c_str(), ambience.sound.c_str(),
		    [](const uint8_t* data, size_t size, void* context) {
			    static_cast<std::vector<uint8_t>*>(context)->assign(data, data + size);
		    },
		    &bytes);
		auto sound = given == 0 ? audio::codec::DecodeMpegStream(bytes) : std::nullopt;
		if (!place.has_value() || !sound.has_value())
		{
			LogLine(id + ": " + ambience.sound + (given == 0 ? ".mp3 is no MP3 it decodes" : ".mp3 is not there") +
			        "; the ambience is left out");
			continue;
		}
		constexpr float k_Percent = 0.01f;
		ambiences.push_back(
		    {.id = id, .place = *place, .volume = static_cast<float>(ambience.volume) * k_Percent, .sound = std::move(*sound)});
	}
	_ambiences->Set(std::move(ambiences));
	if (_ambiences->Count() > 0)
	{
		LogLine(std::to_string(_ambiences->Count()) + " ambiences");
	}
}

void ModScripts::LoadPlants()
{
	LoadCritters();
	LoadAmbiences();
	ReadPlantsView();
	_plants.clear();
	if (_scripts == nullptr || _library.eachPlant == nullptr)
	{
		return;
	}
	struct Read
	{
		std::vector<mod_plants::Kind> kinds;
		std::vector<std::string> errors;
	} read;
	_library.eachPlant(
	    _scripts,
	    [](const char* modId, const char* name, const char* texture, const char* mesh, const char* grounds, const char* near,
	       int64_t density, int64_t sizeLeast, int64_t sizeMost, int flat, int tinted, int shape, int64_t maxSlope,
	       int groundColour, int64_t saturation, const char* group, int64_t nearFreshWater, const char* biomes,
	       int biomeReplace, int desertLand, void* context) {
		    auto& state = *static_cast<Read*>(context);
		    std::string error;
		    if (auto kind = mod_plants::MakeKind(modId, name, texture, mesh, grounds, near, density, sizeLeast, sizeMost, error,
		                                         flat != 0, tinted != 0, shape, maxSlope, groundColour, saturation,
		                                         group != nullptr ? group : "", nearFreshWater, biomes != nullptr ? biomes : "",
		                                         biomeReplace != 0, desertLand == 1);
		        kind.has_value())
		    {
			    kind->notDesertLand = desertLand == 2;
			    // its plants a cell, given in thousandths
			    constexpr float k_Thousandth = 0.001f;
			    kind->density = static_cast<float>(density) * k_Thousandth;
			    state.kinds.push_back(std::move(*kind));
		    }
		    else
		    {
			    state.errors.push_back(std::move(error));
		    }
	    },
	    &read);
	// the kinds' words, patches and slopes (sdk.define.plant's words, patch and slope), each on its kind
	if (_library.eachPlantWords != nullptr)
	{
		_library.eachPlantWords(
		    _scripts,
		    [](const char* modId, const char* name, const ModSdkPlantWords* words, void* context) {
			    auto& kinds = static_cast<Read*>(context)->kinds;
			    const std::string id = std::string(modId) + ":" + name;
			    const auto kind = std::ranges::find(kinds, id, &mod_plants::Kind::id);
			    if (kind == kinds.end() || words == nullptr)
			    {
				    return;
			    }
			    mod_plants::ApplyWords(*kind, *words);
		    },
		    &read);
	}
	for (const auto& error : read.errors)
	{
		LogLine(error + ": the plant is left out");
	}
	for (auto& kind : read.kinds)
	{
		std::string reason;
		bool imported = false;
		if (!kind.mesh.empty())
		{
			imported = ImportMesh(kind.mod, kind.mod + ":" + kind.mesh, {}, reason);
		}
		else if (_library.importImage != nullptr && Locator::resources::has_value())
		{
			struct Picture
			{
				uint32_t width {0};
				uint32_t height {0};
				std::vector<uint8_t> texels;
				bool loaded {false};
			};
			const auto readImage = [this, &kind](const std::string& path, Picture& picture) {
				return _library.importImage(
				    _library.modsFolder.c_str(), kind.mod.c_str(), path.c_str(),
				    [](uint32_t width, uint32_t height, const uint8_t* rgba, void* context) {
					    auto& state = *static_cast<Picture*>(context);
					    state.width = width;
					    state.height = height;
					    state.texels.assign(rgba, rgba + (static_cast<size_t>(width) * height * 4));
					    state.loaded = true;
				    },
				    &picture);
			};
			auto& textures = Locator::resources::value().GetTextures();
			const auto load = [&textures](const std::string& name, const Picture& picture, const std::vector<uint8_t>& texels) {
				textures.Load(entt::hashed_string(name.c_str()).value(), resources::Texture2DLoader::FromModRgbaTag {}, name,
				              static_cast<uint16_t>(picture.width), static_cast<uint16_t>(picture.height), texels);
			};
			Picture picture;
			const auto given = readImage(kind.texture, picture);
			if (picture.loaded)
			{
				const auto name = kind.mod + ":" + kind.texture;
				load(name, picture, picture.texels);
				// a sprite in the ground's colour: its luminance and the share of each texel that takes the colour, from
				// its mask (<name>_tint.png, white tinted) or from its own hues
				if (kind.tinted || !kind.group.empty())
				{
					Picture mask;
					readImage(kind.texture + "_tint", mask);
					if (mask.loaded && (mask.width != picture.width || mask.height != picture.height))
					{
						LogLine(kind.id + ": " + kind.texture +
						        "_tint.png is not the sprite's size; its leaves are found by their colour");
						mask.texels.clear();
					}
					const auto tint = mod_plants::TintOf(picture.texels, mask.texels);
					load(name + std::string(mod_plants::k_TintSuffix), picture, tint.texels);
					kind.tintGain = tint.gain;
				}
			}
			imported = picture.loaded;
			reason = given == 1 ? kind.texture + ".png is not there" : kind.texture + ".png is no PNG it reads";
		}
		if (imported)
		{
			_plants.push_back(std::move(kind));
		}
		else
		{
			LogLine(kind.id + ": " + reason + "; the plant is left out");
		}
	}
	if (!_plants.empty())
	{
		LogLine(std::to_string(_plants.size()) + " plant kinds");
	}
	// as defined, then with what their groups' settings set
	_plantDefinitions = _plants;
	ApplyPlantSettings();
}

void ModScripts::LoadVariantMeshes(const InfoConstants& info)
{
	_variantMeshes.assign(_variants.size(), false);
	if (!Locator::resources::has_value())
	{
		return;
	}
	for (size_t v = 0; v < _variants.size(); ++v)
	{
		const auto& variant = _variants[v];
		if (!variant.current || variant.mesh.empty() || (variant.table != "animal" && variant.table != "abode"))
		{
			continue;
		}
		// a building's model takes no skeleton: its submeshes are its states', by their index, as a replaced mesh's
		if (variant.table == "abode")
		{
			std::string reason;
			_variantMeshes[v] = ImportMesh(variant.mod, variant.mesh, {}, reason);
			LogLine(variant.id + ": " +
			        (_variantMeshes[v] ? variant.mesh + " imported" : "not imported: " + reason + "; it looks as its base"));
			continue;
		}
		// the base's skeleton: its standard mesh's bones, as the file has them under their parents
		std::vector<l3d::L3DBone> bones;
		const auto baseMesh = info.animal.at(variant.baseRow).std;
		if (const auto base = Locator::resources::value().GetMeshes().Handle(resources::HashIdentifier(baseMesh)); base)
		{
			const auto& locals = base->GetBoneLocals();
			const auto& parents = base->GetBoneParents();
			for (size_t b = 0; b < locals.size() && b < parents.size(); ++b)
			{
				l3d::L3DBone bone {};
				bone.parent = parents[b];
				bone.firstChild = std::numeric_limits<uint32_t>::max();
				bone.rightSibling = std::numeric_limits<uint32_t>::max();
				for (size_t axis = 0; axis < 3; ++axis)
				{
					for (size_t row = 0; row < 3; ++row)
					{
						bone.orientation.at((axis * 3) + row) = locals[b][static_cast<int>(axis)][static_cast<int>(row)];
					}
				}
				bone.position = {.x = locals[b][3][0], .y = locals[b][3][1], .z = locals[b][3][2]};
				bones.push_back(bone);
			}
			// each bone's first child and next sibling, in the bones' order
			for (size_t b = bones.size(); b-- > 0;)
			{
				const auto parent = bones[b].parent;
				if (parent < bones.size())
				{
					bones[b].rightSibling = bones[parent].firstChild;
					bones[parent].firstChild = static_cast<uint32_t>(b);
				}
			}
		}
		std::string reason;
		_variantMeshes[v] = ImportMesh(variant.mod, variant.mesh, bones, reason);
		LogLine(variant.id + ": " +
		        (_variantMeshes[v] ? variant.mesh + " imported" + (bones.empty() ? ", without a skeleton" : "")
		                           : variant.mesh + " not imported: " + reason + "; it looks as its base"));
	}
}

bool ModScripts::OwnsMesh(entt::id_type mesh) const
{
	if (_models.contains(mesh) || _composed.contains(mesh))
	{
		return true;
	}
	for (size_t v = 0; v < _variants.size() && v < _variantMeshes.size(); ++v)
	{
		if (_variantMeshes[v] && entt::hashed_string(_variants[v].mesh.c_str()).value() == mesh)
		{
			return true;
		}
	}
	return false;
}

void ModScripts::LookAsVariant(entt::entity entity, uint32_t variant) const
{
	// a building variant's look is chosen as it is drawn, by its state (drawn_mesh::VariantLook)
	if (variant >= _variantMeshes.size() || !_variantMeshes[variant] || !Locator::entitiesRegistry::has_value() ||
	    _variants[variant].table != "animal")
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	registry.AssignOrReplace<ecs::components::DrawMesh>(
	    entity, ecs::components::DrawMesh {
	                .id = entt::hashed_string(_variants[variant].mesh.c_str()).value(), .submeshId = 0, .bbSubmeshId = 0});
}

void ModScripts::IndexReplacements()
{
	_replacementsOf = IndexOfReplacements(_meshReplacements);
}

std::unordered_map<entt::id_type, ModScripts::ReplacementsOf>
ModScripts::IndexOfReplacements(std::span<const MeshReplacement> replacements)
{
	// in the load order, so that the last mod's full replacement of a mesh wins (D5) and its looks keep their order
	std::unordered_map<entt::id_type, ReplacementsOf> index;
	for (const auto& replacement : replacements)
	{
		if (!replacement.loaded)
		{
			continue;
		}
		auto& of = index[resources::HashIdentifier(static_cast<MeshId>(replacement.baseMesh))];
		const auto mesh = entt::hashed_string(replacement.modMesh.c_str()).value();
		if (replacement.share >= 100)
		{
			of.drawn = mesh;
			of.logic = replacement.ownCollision ? std::optional(mesh) : std::nullopt;
		}
		else
		{
			of.lookShares.push_back(replacement.share);
			of.lookMeshes.push_back(mesh);
		}
	}
	return index;
}

std::optional<entt::id_type> ModScripts::DrawnMesh(entt::id_type baseMesh) const
{
	const auto of = _replacementsOf.find(baseMesh);
	return of != _replacementsOf.end() ? of->second.drawn : std::nullopt;
}

std::optional<entt::id_type> ModScripts::LogicMesh(entt::id_type baseMesh) const
{
	const auto of = _replacementsOf.find(baseMesh);
	return of != _replacementsOf.end() ? of->second.logic : std::nullopt;
}

std::optional<entt::id_type> ModScripts::BuildingLook(entt::id_type drawnMesh, glm::vec2 position) const
{
	// the looks of that mesh, in the mods' order; with none (every game without them) nothing more is done
	const auto of = _replacementsOf.find(drawnMesh);
	if (of == _replacementsOf.end() || of->second.lookShares.empty())
	{
		return std::nullopt;
	}
	const auto chosen = mod_looks::Chosen(of->second.lookShares, position);
	if (!chosen.has_value())
	{
		return std::nullopt;
	}
	return of->second.lookMeshes.at(*chosen);
}
