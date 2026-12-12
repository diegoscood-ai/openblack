/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/vec2.hpp>

#include "ModData.h"
#include "ModPlants.h"
#include "ModSdk/ModSdkScripts.h"

namespace openblack::ecs::systems
{

/// A mod's request that one of the original's meshes be drawn as one of the mod's own (the SDK's stage (a))
struct MeshReplacement
{
	/// the mod's id
	std::string mod;
	/// the original's mesh, a MeshId
	uint32_t baseMesh {0};
	/// the mod's mesh, `<modid>:meshes/<name>`
	std::string modMesh;
	/// whether the mod's mesh also gives the game logic its size; else only its look changes
	bool inPlay {false};
	/// whether its model was imported into the mesh cache (LoadModMeshes)
	bool loaded {false};
	/// the share of the base's buildings drawn with it, in percent: 100 for every one (a replacement), less for a
	/// building's look (sdk.define.building_look), chosen by a hash of each building's place (mod_looks::Chosen)
	uint8_t share {100};
};

/// A setting a mod declared (docs/wiki/sdk/mods.md#settings-d22)
struct ModSetting
{
	std::string mod;
	std::string name;
	std::string label;
	/// k_ModSdkToggle, k_ModSdkSlider or k_ModSdkChoice (src/ModSdk/ModSdkScripts.h)
	int kind {0};
	int64_t least {0};
	int64_t most {1};
	int64_t step {1};
	std::vector<std::string> choices;
	int64_t defaultValue {0};
	/// its value now; a `play` setting changed in game shows here and in the file, and counts from the next start
	int64_t value {0};
	bool play {false};
	bool hidden {false};
};

/// What the display_options mod's local settings choose (its `frame_counter` and `vsync` choices); none of either keeps
/// the game's own, as without the mod
struct ModDisplayOptions
{
	std::optional<bool> frameCounter;
	std::optional<bool> vsync;

	bool operator==(const ModDisplayOptions&) const = default;
};

/// The switched-on mods' scripts, which run in the mod loader library (docs/wiki/sdk/runtime.md). The service exists
/// only when the library was loaded and a switched-on mod has scripts; without it the game's turn step for the mods
/// does nothing
class ModScriptsInterface
{
public:
	virtual ~ModScriptsInterface() = default;

	/// How many mods' scripts run
	[[nodiscard]] virtual size_t ScriptModCount() const = 0;
	/// The mods' step of the game's turn, after the game's own code: first the game's events since the last step that a
	/// mod answers, in the order they happened (a thing of a kind made or gone, a day begun), then the turn hooks
	virtual void Turn(uint32_t turn) = 0;
	/// Every thing of the land went with it (a land change): the events of their going are not the mods', and the days
	/// count again from the next land's first
	virtual void LandCleared() = 0;
	/// The game's walk of a villager or an animal ended in the script's state, the turn it marks it: one a mod sent
	/// (components::ModSent) has arrived, the sending mod's event; nothing for any other
	virtual void ThingArrived(entt::entity thing) = 0;
	/// The mods' choice for a villager deciding what to do next (sdk.on.decide, D18), at the game's own decision point:
	/// none when no mod hooks it or none chooses, so that the game decides as it does
	[[nodiscard]] virtual std::optional<ModSdkChoice> DecideForVillager(entt::entity villager) = 0;
	/// The meshes the mods asked to replace while they loaded, in the order they asked
	[[nodiscard]] virtual std::span<const MeshReplacement> MeshReplacements() const = 0;
	/// Each mesh a mod asked for, its .glb imported through the library and made into the game's own mesh in the mesh
	/// cache, under its id (`<modid>:meshes/<name>`), with its images in the texture cache; one that does not import is
	/// said in the log. Once the mesh pack is read
	virtual void LoadModMeshes() = 0;
	/// The mod mesh a base mesh is drawn as (both by their ids in the mesh cache), when a mod replaced it and its model
	/// was imported; nothing otherwise. Only the drawing asks: the game logic keeps the base mesh, its box, footprint
	/// and points (D9)
	[[nodiscard]] virtual std::optional<entt::id_type> DrawnMesh(entt::id_type baseMesh) const = 0;
	/// The mesh a building at `position` (x and z) whose drawn mesh is `drawnMesh` is drawn with instead, by the mods'
	/// building looks of that mesh and its place; none for the base's own look. Drawing only
	[[nodiscard]] virtual std::optional<entt::id_type> BuildingLook(entt::id_type drawnMesh, glm::vec2 position) const = 0;
	/// The mods' state for a saved game's side file (src/ModStateFile.h): their records, and their components and
	/// variants on the things the world file holds, each thing by its number there (`numbers`), for the world file of
	/// that hash. A component or variant on a thing the world file does not hold is left out, with one log line
	[[nodiscard]] virtual std::string SaveState(const std::unordered_map<entt::entity, uint32_t>& numbers,
	                                            uint64_t worldHash) const = 0;
	/// A saved game's side file put back as its load ends: the records first emptied, then each mod's put back, and
	/// the components and variants on the things the load made (`entityOf` a thing's number in the world file). A side
	/// file of another world file, one that does not read, or a mod or variant that is not there now, is left out with
	/// one log line; a thing of a variant left out stays its base kind
	virtual void LoadState(std::string_view text, const std::function<entt::entity(uint32_t)>& entityOf,
	                       uint64_t worldHash) = 0;
	/// Every mod's settings, mod by mod in load order
	[[nodiscard]] virtual std::vector<ModSetting> Settings() const = 0;
	/// The player's settings files read from the profile folder given (`<folder>/mods_config/<modid>.txt`); a bad value
	/// keeps the default, with one log line. The folder is kept for the changes
	virtual void ReadSettings(const std::filesystem::path& profileFolder) = 0;
	/// A setting changed in game: a `local` one at once, a `play` one from the next start; written into its mod's file
	/// in the profile folder. False when it is not one of the setting's values
	virtual bool ChangeSetting(std::string_view mod, std::string_view name, int64_t value) = 0;
	/// The mods' data stage applied to the game's tables as info.dat is read (src/ModData.h): their edits of the
	/// original's rows written in, their variants kept; what does not apply is said in the log
	virtual void ApplyData(InfoConstants& info) = 0;
	/// The variants the mods made in their data stage, as the last ApplyData kept them
	[[nodiscard]] virtual std::span<const mod_data::Variant> Variants() const = 0;
	/// An animal variant's row (its base row with its fields), by its index among Variants(); null for another
	/// table's variant or none
	[[nodiscard]] virtual const GAnimalInfo* VariantAnimal(uint32_t index) const = 0;
	/// Whether a mesh of the mesh cache is a variant's own, which every thing of the variant draws: it is not one
	/// thing's to erase as it goes
	[[nodiscard]] virtual bool OwnsMesh(entt::id_type mesh) const = 0;
	/// The plant kinds the mods defined (docs/wiki/sdk/plants.md), as the last data stage's application read them, each
	/// with its sprite in the texture cache or its mesh in the mesh cache under `<modid>:<path>`; one that does not read
	/// or import is said in the log and left out
	[[nodiscard]] virtual std::span<const mod_plants::Kind> Plants() const = 0;
	/// How far (the game's units) and how thick (0 to 1) the plants are drawn: the `local` settings `plants_distance`
	/// (metres) and `plants_density` (percent) of the mod that declares them (the grass framework mod), 60 and 100 when
	/// none does
	[[nodiscard]] virtual std::pair<float, float> PlantsView() const = 0;
	/// How the hand bends the plants: the radius (the game's units) and the strength (1 the full) of the grass mod's
	/// `local` settings `plants_bend_radius` (metres) and `plants_bend_strength` (percent), 3 and 1 when none declares
	/// them
	[[nodiscard]] virtual std::pair<float, float> PlantsBend() const = 0;
	/// The display options the display_options mod's settings choose (docs/wiki/sdk/mods.md#settings-d22); the vertical
	/// sync is applied to the renderer as they are read and changed
	[[nodiscard]] virtual ModDisplayOptions DisplayOptions() const = 0;
};

} // namespace openblack::ecs::systems
