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

#include "ModConflicts.h"
#include "ModData.h"
#include "ModGrass.h"
#include "ModSdk/ModSdkScripts.h"
#include "ModWater.h"

namespace openblack::mod_habitat
{
class LandHabitat;
}

namespace openblack::ecs::systems
{

/// A mod's request that one of the original's meshes be drawn as one of the mod's own (the SDK's stage (a))
struct MeshReplacement
{
	/// the mod's id
	std::string mod;
	/// the original's mesh, a MeshId
	uint32_t baseMesh {0};
	/// the mod's mesh, `<modid>:assets/<name>`
	std::string modMesh;

	/// whether its model was imported into the mesh cache (LoadModMeshes)
	bool loaded {false};
	/// the share of the base's buildings drawn with it, in percent: 100 for every one (a replacement), less for a
	/// building's look (sdk.define.building_look), chosen by a hash of each building's place (mod_looks::Chosen)
	uint8_t share {100};
	/// its collision is its model's physics part (BW_phys), not the original's (docs/wiki/sdk/models.md)
	bool ownCollision {false};
	/// its import was tried (LoadModMeshes), loaded or not: one that failed is not tried again at the next land
	bool tried {false};
};

/// A setting a mod declared (docs/wiki/sdk/mods.md#settings-d22)
struct ModSetting
{
	std::string mod;
	std::string name;
	std::string label;
	/// k_ModSdkToggle, k_ModSdkSlider, k_ModSdkChoice or k_ModSdkSet (src/ModSdk/ModSdkScripts.h); a list's settings are
	/// one for each item and field, named `<list>.<item>.<field>`
	int kind {0};
	int64_t least {0};
	int64_t most {1};
	int64_t step {1};
	std::vector<std::string> choices;
	int64_t defaultValue {0};
	/// its value now; a `play` setting changed in game shows here and in the file, and counts from the next land
	int64_t value {0};
	/// the value the game plays with now: a `play` setting's change waits for the next land, until then it differs
	int64_t running {0};
	bool play {false};
	bool hidden {false};
};

/// A list setting that names a preview (docs/wiki/sdk/mods.md#settings-d22): its page shows the preview of the item
/// picked, drawn by the preview of that name (ModPreviewsInterface)
struct ModListPreview
{
	std::string mod;
	std::string list;
	std::string preview;

	bool operator==(const ModListPreview&) const = default;
};

/// A value a preset gives (docs/wiki/sdk/mods.md#settings-d22): picking the preset's value `choice` sets the mod's setting
/// `setting` to `value`
struct ModPresetValue
{
	std::string mod;
	std::string preset;
	int64_t choice {0};
	std::string setting;
	int64_t value {0};

	bool operator==(const ModPresetValue&) const = default;
};

/// An item of a list a mod shows as an object panel (docs/wiki/sdk/mods.md#settings-d22): its group (empty for none),
/// its picture (a path of the mod's assets/, empty for none) and its list's switch field (empty for none)
struct ModListObject
{
	std::string mod;
	std::string list;
	std::string item;
	std::string group;
	std::string picture;
	std::string switchField;
	/// its label as the mod gave it (empty for its text's or its name's), and the list's strip ("land_textures": each
	/// item a land, its strip that land's exported textures; empty for none)
	std::string label;
	std::string strip;

	bool operator==(const ModListObject&) const = default;
};

/// A picture of a mod's assets/ as the library reads it: a PNG as one frame, a GIF as its frames in an atlas
/// (`columns` across, each `frameWidth` by `frameHeight`) with their delays in thousandths of a second
struct ModPicture
{
	uint32_t width {0};
	uint32_t height {0};
	std::vector<uint8_t> rgba;
	uint32_t frameWidth {0};
	uint32_t frameHeight {0};
	uint32_t columns {1};
	std::vector<uint32_t> delays;
};

/// A running mod's scripts' cost as the host measures it (never given to its Lua): their time a turn over the last 60
/// turns, average and most, in microseconds, and its Lua memory in KiB
struct ModScriptStats
{
	std::string mod;
	double averageMicros {0.0};
	double mostMicros {0.0};
	double memoryKiB {0.0};
};

/// The mods' turns summed since the game started, by the host's own clock (for the frame stats; never given to Lua),
/// microseconds: the turns and their whole time; the land's maps made ready, the sent walks checked, the variants'
/// traits (with the fearful things and the villagers they were looked at against), the built check (with the variant
/// buildings it looked at), the attached things followed (with their count), the events told (with their count) and
/// the mods' turn hooks
struct ModTurnTimes
{
	uint64_t turns {0};
	double allMicros {0.0};
	double mapsMicros {0.0};
	double sentMicros {0.0};
	double traitsMicros {0.0};
	uint64_t fearful {0};
	uint64_t villagers {0};
	double builtMicros {0.0};
	uint64_t abodes {0};
	double attachedMicros {0.0};
	uint64_t attached {0};
	double eventsMicros {0.0};
	uint64_t events {0};
	double hooksMicros {0.0};
};

/// What the mods and the SDK's host hold, for the debug SDK probe (debug mode only, never given to the mods): each
/// running mod's own (ModLoaderModProbe), and the host's: the events waiting for the mods' next step, the buildings
/// watched until built, the things' info kept for the mods, the variants and the animals made of them, the ambiences
/// playing, the things the mods marked (sent, attached, given an owner, given components, made as variants, given
/// modular models, drawn deeper), and how many times the mods asked about a handle of a thing gone (or of a land
/// before) since the land loaded
struct SdkProbe
{
	std::vector<std::pair<std::string, ModLoaderModProbe>> mods;
	size_t queuedEvents {0};
	size_t unbuilt {0};
	size_t thingInfo {0};
	size_t variants {0};
	size_t variantAnimals {0};
	size_t ambiences {0};
	size_t sent {0};
	size_t attached {0};
	size_t owned {0};
	/// the things the owners' index keeps (sdk.world.owned_by's): as many as `owned` while every mark's going reaches it
	size_t ownedIndexed {0};
	size_t states {0};
	size_t variantThings {0};
	size_t modelSlots {0};
	size_t drawnDeeper {0};
	uint64_t deadThingAsks {0};
};

/// A class of the game's natives timed on this machine (--mod-native-bench, debug only): its name, how many calls were
/// timed, and their mean time a call (microseconds, by the real clock: a measurement, never read by the game)
struct NativeBench
{
	std::string native;
	uint32_t calls {0};
	double microsPerCall {0.0};
};

/// A mod the game stopped for the rest of it (its cost limits, docs/wiki/sdk/sandbox-and-determinism.md):
/// its id, why (k_ModStop...) and the game's turn
struct ModStopped
{
	std::string mod;
	int reason {0};
	uint32_t turn {0};
	/// whether it affects only the look (its stop turns its looks off)
	bool lookOnly {false};
};

/// What the display mod's settings choose (sdk.define.display) (its `frame_counter` and `vsync` choices); none of either keeps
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
	/// The audio device is about to close (a game's reset): the mods' ambiences let go on it while it is still open, and
	/// made again at the next turn, on the device then open
	virtual void AudioClosing() = 0;
	/// The game's walk of a villager or an animal ended in the script's state, the turn it marks it: one a mod sent
	/// (components::ModSent) has arrived, the sending mod's event; nothing for any other
	virtual void ThingArrived(entt::entity thing) = 0;
	/// A villager ate at the game's own eating step: the food eaten as the town counts it, and where ("home", "held",
	/// "worship"); kept for sdk.on.ate at the mods' step, in order, when a mod answers it
	virtual void VillagerAte(entt::entity villager, uint32_t food, std::string_view where) = 0;
	/// The value a mod's modifier hook gives for the point (one of k_ModSdkModifyPoints) and thing, from the game's own;
	/// none when no mod gives one. One check when no mod answers the point
	[[nodiscard]] virtual std::optional<int64_t> Modify(std::string_view point, entt::entity thing, int64_t value) = 0;
	/// The mods' lines of information on a thing (sdk.ui.thing_info), each mod's in the order they gave them, its id first;
	/// none for a thing without, or gone. Drawing only
	[[nodiscard]] virtual std::vector<std::pair<std::string, std::string>> InfoOf(entt::entity thing) const = 0;
	/// A mod's own panel (sdk.ui.info), one a line; empty without one
	[[nodiscard]] virtual std::string PanelOf(std::string_view mod) const = 0;
	/// The mods' choice for a villager deciding what to do next (sdk.on.decide, D18), at the game's own decision point:
	/// none when no mod hooks it or none chooses, so that the game decides as it does
	[[nodiscard]] virtual std::optional<ModSdkChoice> DecideForVillager(entt::entity villager) = 0;
	/// Each mesh a mod asked for, its .glb imported through the library and made into the game's own mesh in the mesh
	/// cache, under its id (`<modid>:assets/<name>`), with its images in the texture cache; one that does not import is
	/// said in the log. Once the mesh pack is read
	virtual void LoadModMeshes() = 0;
	/// The mod mesh a base mesh is drawn as (both by their ids in the mesh cache), when a mod replaced it and its model
	/// was imported; nothing otherwise. Only the drawing asks: the game logic keeps the base mesh, its box, footprint
	/// and points (D9)
	[[nodiscard]] virtual std::optional<entt::id_type> DrawnMesh(entt::id_type baseMesh) const = 0;
	/// The mesh the game's logic reads in place of an original one (its physics and the hand's pick): a full
	/// replacement's model with its own collision (`"own"`, docs/wiki/sdk/models.md#own-collision); none for any other
	[[nodiscard]] virtual std::optional<entt::id_type> LogicMesh(entt::id_type /*baseMesh*/) const { return std::nullopt; }
	/// The mesh a building at `position` (x and z) whose drawn mesh is `drawnMesh` is drawn with instead, by the mods'
	/// building looks of that mesh and its place; none for the base's own look. Drawing only
	[[nodiscard]] virtual std::optional<entt::id_type> BuildingLook(entt::id_type drawnMesh, glm::vec2 position) const = 0;
	/// The mods' state for a saved game's side file (src/ModStateFile.h): their records, and their components and
	/// variants on the things the world file holds, each thing by its number there (`numbers`), for the world file of
	/// that hash. A component or variant on a thing the world file does not hold is left out, with one log line
	[[nodiscard]] virtual std::string SaveState(const std::unordered_map<entt::entity, uint32_t>& numbers,
	                                            uint64_t worldHash) const = 0;
	/// A saved game's side file put back as its load ends: the records first emptied (on every load, an empty `text` for
	/// a save without a side file, which then puts nothing back), then each mod's put back, and
	/// the components and variants on the things the load made (`entityOf` a thing's number in the world file). A side
	/// file of another world file, one that does not read, or a mod or variant that is not there now, is left out with
	/// one log line; a thing of a variant left out stays its base kind
	virtual void LoadState(std::string_view text, const std::function<entt::entity(uint32_t)>& entityOf,
	                       uint64_t worldHash) = 0;
	/// Every mod's settings, mod by mod in load order
	[[nodiscard]] virtual std::vector<ModSetting> Settings() const = 0;
	/// The running mod that took a role (sdk.define.retexture: "retexture"; sdk.define.display: "display"), the first in
	/// the load order; none when no mod took it. The game reads a role's settings from that mod, never by an id
	[[nodiscard]] virtual std::optional<std::string> ModOfRole(std::string_view /*role*/) const { return std::nullopt; }
	/// What the running mods' words say of a land texture's ground (sdk.define.ground_words), by its name in its land's
	/// catalog (<Land>_<Kind>_<n>): its biome and its ground (indices of k_ModSdkBiomes and k_ModSdkGrounds, -1 for
	/// none), the first mod's in the load order; none when no mod gave words for it. Only the mods' reads take them
	struct GroundWords
	{
		int biome {-1};
		int ground {-1};
		/// the words as the mod gave them (k_ModSdkBiomeWords, k_ModSdkGroundWords), empty for none
		std::string biomeWord;
		std::string groundWord;
		/// the mod that gave them
		std::string mod;
		/// the fertility the mod gave the texture, percent, -1 for none (its colour's then)
		int fertility {-1};
	};
	[[nodiscard]] virtual std::optional<GroundWords> GroundWordsOf(std::string_view /*texture*/) const { return std::nullopt; }
	/// Where a land material's words came from: a mod's words for its name on this land (a texture its player
	/// renamed), a mod's for its key, the Serapeum Library's own for its key, or none (its type alone)
	enum class WordsSource : uint8_t
	{
		Type,
		LibraryDefault,
		ModKey,
		Name,
	};
	/// A land material's words as the mods' reads take them (MaterialWordsOfLand)
	struct MaterialWords
	{
		GroundWords words;
		WordsSource source {WordsSource::Type};
		/// the words themselves, indices of k_ModSdkBiomeWords and k_ModSdkGroundWords, -1 for none (Savanna is not
		/// Desert, Jungle not Forest)
		int biomeWordIndex {-1};
		int groundWordIndex {-1};
	};
	/// The land's materials' words, by material index, resolved once a land (the land's names and keys, then
	/// GroundWordsOf): what sdk.world.read and every view of them take; empty without a land
	[[nodiscard]] virtual std::span<const MaterialWords> MaterialWordsOfLand() const { return {}; }
	/// Each ground word's fertility (0 to 1) the habitat's data gives (mod_habitat::WordFertilityOf), in
	/// k_ModSdkGroundWords' order; none for a word it gives none (or with no habitat data)
	[[nodiscard]] virtual std::span<const std::optional<float>> GroundWordFertility() const { return {}; }
	/// A land texture's words by its catalog name, else its key, as MaterialWordsOfLand resolves each material's
	[[nodiscard]] virtual MaterialWords WordsOfTexture(std::string_view /*name*/, std::string_view /*key*/) const { return {}; }
	/// A role's setting of that name, of the mod that took the role (ModOfRole); none when no mod took it or it has no
	/// such setting
	[[nodiscard]] std::optional<int64_t> RoleSetting(std::string_view role, std::string_view name) const
	{
		const auto mod = ModOfRole(role);
		if (!mod.has_value())
		{
			return std::nullopt;
		}
		for (const auto& setting : Settings())
		{
			if (setting.mod == *mod && setting.name == name)
			{
				return setting.value;
			}
		}
		return std::nullopt;
	}
	/// The list settings that name a preview, mod by mod in load order
	[[nodiscard]] virtual std::vector<ModListPreview> ListPreviews() const = 0;
	/// The values the mods' presets give, mod by mod in load order; a change of a preset (ChangeSetting) sets them
	[[nodiscard]] virtual std::vector<ModPresetValue> PresetValues() const = 0;
	/// The items of the lists shown as object panels, mod by mod in load order
	[[nodiscard]] virtual std::vector<ModListObject> ListObjects() const = 0;
	/// A picture of a mod's assets/ (a .png or a .gif, by its path in the mod's folder); none when the library cannot
	/// read it
	[[nodiscard]] virtual std::optional<ModPicture> ReadPicture(const std::string& mod, const std::string& path) const = 0;
	/// The fields of the original's rows each mod's data stage edits, `<table> <row> <field>`, in the load order (the
	/// Mods tab's conflict marks)
	[[nodiscard]] virtual std::span<const mod_conflicts::Claim> DataClaims() const = 0;
	/// Each running mod's scripts' cost, in load order (the debug Mods window)
	[[nodiscard]] virtual std::vector<ModScriptStats> ScriptStats() const = 0;
	/// The mods' turns' times summed so far (the frame stats; all 0 without mods)
	[[nodiscard]] virtual ModTurnTimes TurnTimes() const { return {}; }
	/// What the mods and the host hold now (the debug SDK probe; reads only)
	[[nodiscard]] virtual SdkProbe Probe() const = 0;
	/// Each class of the game's natives timed `calls` times against the land as it is (a read, a reading of the land, a
	/// write and its undoing, a thing made and let go, and a list's item), for the cost limits' charges; a measurement
	/// run's only (it makes and lets go things, and moves a town's stores and back), never in play
	[[nodiscard]] virtual std::vector<NativeBench> BenchNatives(uint32_t calls) = 0;
	/// The mods stopped for the rest of the game, in load order (none without mods)
	[[nodiscard]] virtual std::vector<ModStopped> Stopped() const = 0;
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
	/// An animal variant's own model (on its base's skeleton) and its base, for the animals' preview; none for a variant
	/// that is not an animal or whose model did not import
	struct VariantModelOf
	{
		entt::id_type mesh {0};
		/// its base's row of the animals' table (an AnimalInfo)
		uint32_t baseRow {0};
	};
	[[nodiscard]] virtual std::optional<VariantModelOf> VariantModel(std::string_view /*variant*/) const
	{
		return std::nullopt;
	}
	/// A building variant's model in the mesh cache (`<modid>:assets/<name>`), by its index among Variants(); none for
	/// another table's variant, one that gives none, or one whose model did not import
	[[nodiscard]] virtual std::optional<entt::id_type> VariantBuildingMesh(uint32_t index) const = 0;
	/// How many times the buildings' looks the draw takes (VariantBuildingMesh, BuildingLook) were made again: a
	/// write of the changed draw rows alone writes every row when it moved
	[[nodiscard]] virtual uint64_t LooksChanges() const noexcept { return 0; }
	/// Whether a mesh of the mesh cache is a variant's own, which every thing of the variant draws: it is not one
	/// thing's to erase as it goes
	[[nodiscard]] virtual bool OwnsMesh(entt::id_type mesh) const = 0;
	/// The mods' grass (docs/wiki/sdk/grass.md): the first row of the data stage's grass table with its pictures in the
	/// texture cache (mod_grass::k_ArrayName); none without one, or with its mod's looks off
	[[nodiscard]] virtual const mod_grass::Grass* GrassOfMods() const { return nullptr; }
	/// The land's habitat map while the habitat mod is on (docs/wiki/sdk/habitat.md), brought up to date at each turn's
	/// start before any script runs; none otherwise
	[[nodiscard]] virtual mod_habitat::LandHabitat* Habitat() { return nullptr; }
	/// The framework mod whose settings are nature's for every grass mod (wind, hand bend): the Serapeum Library
	/// (docs/wiki/sdk/grass.md#sway-and-the-hand)
	static constexpr std::string_view k_LibraryMod = "serapeum_library";
	/// How far from the hand the grass bends (metres)
	static constexpr float k_NatureBendRadius = 3.0f;
	/// How the hand bends the grass: the radius (the game's units, k_NatureBendRadius) and the strength (1 the full, the
	/// Serapeum Library's `hand_bend`, percent; 1 without it)
	[[nodiscard]] virtual std::pair<float, float> NatureBend() const = 0;
	/// How strongly the game's wind sways the grass (1 the full, 0 none): the Serapeum Library's `wind` (percent), 1
	/// without it
	[[nodiscard]] virtual float NatureWind() const = 0;
	/// What a river is to the land's fresh water (mod_water::Rules): the engine's own, 5 cells wide at most, 40 long
	/// at least and 10 times as long as wide
	[[nodiscard]] virtual mod_water::Rules FreshWaterRules() const = 0;
	/// The display options the display mod's settings choose (sdk.define.display) (docs/wiki/sdk/mods.md#settings-d22); the
	/// vertical sync is applied to the renderer as they are read and changed
	[[nodiscard]] virtual ModDisplayOptions DisplayOptions() const = 0;
};

} // namespace openblack::ecs::systems
