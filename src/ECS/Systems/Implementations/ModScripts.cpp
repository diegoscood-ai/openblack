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

#include <cmath>
#include <cstdint>

#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include <glm/vec3.hpp>
#include <spdlog/spdlog.h>

#include "3D/AllMeshes.h"
#include "3D/DayNightClock.h"
#include "3D/L3DMesh.h"
#include "3D/LandIslandInterface.h"
#include "3D/ModModel.h"
#include "Common/GameRandom.h"
#include "Debug/FrameCounter.h"
#include "ECS/AnimalAI.h"
#include "ECS/AnimalTraits.h"
#include "ECS/Archetypes/AnimalArchetype.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/AnimalBrain.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/DrawMesh.h"
#include "ECS/Components/Flock.h"
#include "ECS/Components/Mesh.h"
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
#include "ECS/MapCells.h"
#include "ECS/PlayerColours.h"
#include "ECS/Registry.h"
#include "ECS/ScriptHeld.h"
#include "ECS/StoragePitStore.h"
#include "ECS/Systems/DayNightClockSystemInterface.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/Systems/Implementations/VillagerScript.h"
#include "ECS/Systems/LivingActionSystemInterface.h"
#include "ECS/TerrainMaterial.h"
#include "ECS/Town/TownQueries.h"
#include "ECS/Villager/VillagerCore.h"
#include "ECS/Villager/VillagerDisciple.h"
#include "EngineConfig.h"
#include "FileSystem/FileSystemInterface.h"
#include "GameClock.h"
#include "Graphics/RendererInterface.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "ModData.h"
#include "ModGround.h"
#include "ModLooks.h"
#include "ModSettingsFile.h"
#include "ModStateFile.h"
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
	};
	if (_library.start != nullptr)
	{
		_scripts = _library.start(_library.modsFolder.c_str(), &_host);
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

void ModScripts::Turn(uint32_t turn)
{
	if (_scripts == nullptr)
	{
		return;
	}
	ConnectThingEvents();
	// a sent thing whose walk the game broke (a reaction, the hand) is lost to its mod, which may send it again
	CheckSentWalks();
	_decides = _library.decide != nullptr && _library.wantsEvent != nullptr &&
	           _library.wantsEvent(_scripts, k_ModSdkEventDecide, "villager") != 0;
	// the variants' traits first, as the game's own logic of their things
	ecs::animal_traits::ProcessTraits(_variants);
	CheckDay();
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

void ModScripts::LandCleared()
{
	_why = 0;
	_events.clear();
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
		SPDLOG_LOGGER_INFO(logger, "Mod {}: {}", modId != nullptr ? modId : "", line != nullptr ? line : "");
	}
}

uint32_t ModScripts::GameRandom(void* /*context*/, uint32_t n)
{
	return Locator::gameRandom::has_value() ? game_random::GameRand(n) : 0;
}

uint32_t ModScripts::LocalRandom(void* /*context*/, uint32_t n)
{
	return Locator::gameRandom::has_value() ? game_random::LocalRand(static_cast<int32_t>(n)) : 0;
}

int ModScripts::ReplaceMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int inPlay)
{
	auto& self = *static_cast<ModScripts*>(context);
	if (modId == nullptr || baseMesh == nullptr || modMesh == nullptr)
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
	    .inPlay = inPlay != 0,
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
	    .inPlay = false,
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
				    file.variants.push_back({.object = number->second, .id = _variants[variant.index].id});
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
	const auto file = mod_state::Read(text);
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
	if (_library.clearRecords != nullptr)
	{
		_library.clearRecords(_scripts);
	}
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
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	size_t lost = 0;
	for (const auto& saved : file->components)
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
	// the things that are variants, by the variants' ids now; one no mod makes now stays its base kind
	size_t unknown = 0;
	for (const auto& saved : file->variants)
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
		registry.AssignOrReplaceState<ecs::components::ModVariant>(entity, index);
		LookAsVariant(entity, index);
	}
	if (unknown > 0)
	{
		LogLine(std::to_string(unknown) + " things of the saved game's variants are of none made now, or were not made by "
		                                  "the load: left their base kinds");
	}
	// the things the mods had given owners, with their owners again
	for (const auto& saved : file->owners)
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
	for (const auto& saved : file->sent)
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
	for (const auto& saved : file->choices)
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
		if (const auto next = _nextPlaySettings.find(setting.mod + ":" + setting.name); next != _nextPlaySettings.end())
		{
			setting.value = next->second;
		}
	}
	return settings;
}

const GAnimalInfo* ModScripts::VariantAnimal(uint32_t index) const
{
	return index < _variantAnimals.size() && _variantAnimals[index].has_value() ? &*_variantAnimals[index] : nullptr;
}

int ModScripts::MakeVariant(void* context, const char* variant, int64_t x, int64_t z, uint32_t* thing)
{
	const auto& self = *static_cast<const ModScripts*>(context);
	const auto found = std::ranges::find_if(
	    self._variants, [variant](const mod_data::Variant& made) { return made.current && made.id == variant; });
	if (found == self._variants.end())
	{
		return k_ModSdkNoVariant;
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

entt::entity ModScripts::MakeOne(size_t variant, glm::vec3 position, entt::entity flock) const
{
	const auto type = static_cast<AnimalInfo>(_variants[variant].baseRow);
	const auto entity = flock == entt::null ? ecs::archetypes::AnimalArchetype::Create(position, type, 0, 0)
	                                        : ecs::archetypes::AnimalArchetype::Create(position, type, entt::null, flock, 0);
	if (entity == entt::null)
	{
		return entt::null;
	}
	Locator::entitiesRegistry::value().AssignState<ecs::components::ModVariant>(entity, static_cast<uint32_t>(variant));
	LookAsVariant(entity, static_cast<uint32_t>(variant));
	return entity;
}

int ModScripts::MakeFlock(void* context, const char* variant, int64_t x, int64_t z, uint32_t count, uint32_t* things,
                          uint32_t* made)
{
	const auto& self = *static_cast<const ModScripts*>(context);
	*made = 0;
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
	// the first at the place, alone with a flock of its own, the others in it on a grid of 3 m about the place
	constexpr float k_Spacing = 3.0f;
	const glm::vec3 centre(static_cast<float>(x) / 1000.0f, 0.0f, static_cast<float>(z) / 1000.0f);
	const auto first = self.MakeOne(index, centre, entt::null);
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
		const auto other = self.MakeOne(index, centre + glm::vec3(column * k_Spacing, 0.0f, row * k_Spacing), flock);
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

void ModScripts::ApplyData(InfoConstants& info)
{
	// the things' events from the first land on: the registry is there once the game's data is read
	ConnectThingEvents();
	// the variants keep their places through a data stage applied again (the things of variants hold them)
	_variants = mod_data::KeepPlaces(std::move(_variants), {});
	_variantAnimals.assign(_variants.size(), std::nullopt);
	if (_scripts == nullptr || _library.eachData == nullptr)
	{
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
	if (entries.empty())
	{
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
		for (const auto& entry : read.entries)
		{
			const auto found = std::ranges::find_if(
			    settings, [&](const ModSetting& setting) { return setting.mod == mod && setting.name == entry.name; });
			if (found == settings.end())
			{
				LogLine(path.generic_string() + ":" + std::to_string(entry.line) + ": " + mod + " has no setting " +
				        entry.name + ", left out");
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
	std::vector<std::pair<std::string, std::string>> values;
	for (const auto& setting : Settings())
	{
		if (setting.mod == mod)
		{
			values.emplace_back(setting.name, mod_settings::TextOf(setting.value, setting.kind, setting.choices));
		}
	}
	const auto text = mod_settings::Write(values);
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
		if (replacement.loaded)
		{
			continue;
		}
		std::string reason;
		replacement.loaded = ImportMesh(replacement.mod, replacement.modMesh, {}, reason);
		Log(this, replacement.mod.c_str(),
		    (replacement.loaded ? replacement.modMesh + " imported" : replacement.modMesh + " not imported: " + reason)
		        .c_str());
	}
}

bool ModScripts::ImportMesh(const std::string& mod, const std::string& modMesh, std::span<const l3d::L3DBone> bones,
                            std::string& reason)
{
	if (_library.importModel == nullptr || !Locator::resources::has_value())
	{
		reason = "no model import";
		return false;
	}
	// `<modid>:meshes/<name>`: the mod's folder is its id
	const auto path = modMesh.substr(modMesh.find(':') + 1);
	struct Import
	{
		const std::string* modMesh;
		std::span<const l3d::L3DBone> bones;
		std::string reason;
		bool loaded {false};
		KeptModel kept;
		std::vector<std::string> warnings;
	} import {.modMesh = &modMesh, .bones = bones};
	const auto made = [](const ModSdkModel* model, void* context) {
		auto& state = *static_cast<Import*>(context);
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

void ModScripts::ReadPlantsView()
{
	_plantsView = {60.0f, 1.0f};
	_plantsBend = {3.0f, 1.0f};
	_displayOptions = {};
	for (const auto& setting : Settings())
	{
		// the display options, of the display_options framework mod only
		if (setting.mod == "display_options" && setting.name == "frame_counter")
		{
			_displayOptions.frameCounter = debug::frame_counter::DisplayChoice(setting.value);
		}
		else if (setting.mod == "display_options" && setting.name == "vsync")
		{
			_displayOptions.vsync = debug::frame_counter::DisplayChoice(setting.value);
		}
		else if (setting.name == "plants_distance")
		{
			_plantsView.first = static_cast<float>(setting.value);
		}
		else if (setting.name == "plants_density")
		{
			_plantsView.second = static_cast<float>(setting.value) / 100.0f;
		}
		else if (setting.name == "plants_bend_radius")
		{
			_plantsBend.first = static_cast<float>(setting.value);
		}
		else if (setting.name == "plants_bend_strength")
		{
			_plantsBend.second = static_cast<float>(setting.value) / 100.0f;
		}
	}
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

void ModScripts::LoadPlants()
{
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
	       int64_t density, int64_t sizeLeast, int64_t sizeMost, int flat, void* context) {
		    auto& state = *static_cast<Read*>(context);
		    std::string error;
		    if (auto kind = mod_plants::MakeKind(modId, name, texture, mesh, grounds, near, density, sizeLeast, sizeMost, error,
		                                         flat != 0);
		        kind.has_value())
		    {
			    state.kinds.push_back(std::move(*kind));
		    }
		    else
		    {
			    state.errors.push_back(std::move(error));
		    }
	    },
	    &read);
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
				const std::string name;
				bool loaded {false};
			} picture {.name = kind.mod + ":" + kind.texture};
			const auto given = _library.importImage(
			    _library.modsFolder.c_str(), kind.mod.c_str(), kind.texture.c_str(),
			    [](uint32_t width, uint32_t height, const uint8_t* rgba, void* context) {
				    auto& state = *static_cast<Picture*>(context);
				    const std::vector<uint8_t> texels(rgba, rgba + (static_cast<size_t>(width) * height * 4));
				    Locator::resources::value().GetTextures().Load(
				        entt::hashed_string(state.name.c_str()).value(), resources::Texture2DLoader::FromModRgbaTag {},
				        state.name, static_cast<uint16_t>(width), static_cast<uint16_t>(height), texels);
				    state.loaded = true;
			    },
			    &picture);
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
		if (!variant.current || variant.mesh.empty() || variant.table != "animal")
		{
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
	if (variant >= _variantMeshes.size() || !_variantMeshes[variant] || !Locator::entitiesRegistry::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	registry.AssignOrReplace<ecs::components::DrawMesh>(
	    entity, ecs::components::DrawMesh {
	                .id = entt::hashed_string(_variants[variant].mesh.c_str()).value(), .submeshId = 0, .bbSubmeshId = 0});
}

std::optional<entt::id_type> ModScripts::DrawnMesh(entt::id_type baseMesh) const
{
	// the last mod in the load order that replaced it wins (D5)
	for (auto replacement = _meshReplacements.rbegin(); replacement != _meshReplacements.rend(); ++replacement)
	{
		if (replacement->loaded && replacement->share >= 100 &&
		    resources::HashIdentifier(static_cast<MeshId>(replacement->baseMesh)) == baseMesh)
		{
			return entt::hashed_string(replacement->modMesh.c_str()).value();
		}
	}
	return std::nullopt;
}

std::optional<entt::id_type> ModScripts::BuildingLook(entt::id_type drawnMesh, glm::vec2 position) const
{
	// the looks of that mesh, in the mods' order; with none (every game without them) nothing more is done
	std::vector<uint8_t> shares;
	std::vector<const MeshReplacement*> looks;
	for (const auto& replacement : _meshReplacements)
	{
		if (replacement.loaded && replacement.share < 100 &&
		    resources::HashIdentifier(static_cast<MeshId>(replacement.baseMesh)) == drawnMesh)
		{
			shares.push_back(replacement.share);
			looks.push_back(&replacement);
		}
	}
	if (looks.empty())
	{
		return std::nullopt;
	}
	const auto chosen = mod_looks::Chosen(shares, position);
	if (!chosen.has_value())
	{
		return std::nullopt;
	}
	return entt::hashed_string(looks[*chosen]->modMesh.c_str()).value();
}
