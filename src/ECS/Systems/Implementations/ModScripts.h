/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <L3DFile.h>
#include <entt/entity/fwd.hpp>
#include <glm/vec3.hpp>

#include "3D/ModModelCheck.h"
#include "3D/ModModelOptimise.h"
#include "3D/ModModelSlots.h"
#include "Audio/ModAmbiencePlayer.h"
#include "ECS/AnimalTraits.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "InfoConstants.h"
#include "ModOwnedIndex.h"
#include "ModScriptsLibrary.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::mod_state
{
struct File;
} // namespace openblack::mod_state

namespace openblack::ecs::systems
{

/// The mods' scripts through the mod loader library: it starts them as it is made, giving the library the game's host
/// functions, and stops them as it goes
class ModScripts final: public ModScriptsInterface
{
public:
	explicit ModScripts(ModScriptsLibrary library);
	~ModScripts() override;
	ModScripts(const ModScripts&) = delete;
	ModScripts& operator=(const ModScripts&) = delete;
	ModScripts(ModScripts&&) = delete;
	ModScripts& operator=(ModScripts&&) = delete;

	[[nodiscard]] size_t ScriptModCount() const override;
	void Turn(uint32_t turn) override;
	void LandCleared() override;
	void AudioClosing() override;
	void ThingArrived(entt::entity thing) override;
	void VillagerAte(entt::entity villager, uint32_t food, std::string_view where) override;
	[[nodiscard]] std::optional<int64_t> Modify(std::string_view point, entt::entity thing, int64_t value) override;
	[[nodiscard]] std::vector<std::pair<std::string, std::string>> InfoOf(entt::entity thing) const override;
	[[nodiscard]] std::string PanelOf(std::string_view mod) const override;
	[[nodiscard]] std::optional<ModSdkChoice> DecideForVillager(entt::entity villager) override;
	[[nodiscard]] std::span<const MeshReplacement> MeshReplacements() const { return _meshReplacements; }
	void LoadModMeshes() override;
	[[nodiscard]] std::optional<entt::id_type> DrawnMesh(entt::id_type baseMesh) const override;
	[[nodiscard]] std::optional<entt::id_type> LogicMesh(entt::id_type baseMesh) const override;
	/// The loaded replacements of a base mesh: the mesh drawn in its place, the one the logic reads (own collision),
	/// and its buildings' looks in the mods' order
	struct ReplacementsOf
	{
		std::optional<entt::id_type> drawn;
		std::optional<entt::id_type> logic;
		std::vector<uint8_t> lookShares;
		std::vector<entt::id_type> lookMeshes;
	};
	/// The game's own animal of a `base:<name>` (its info.dat name, spaces as _) among the animals' rows, none for
	/// another name
	[[nodiscard]] static std::optional<AnimalInfo> BaseAnimalOf(std::string_view name, std::span<const GAnimalInfo> rows);
	/// The loaded replacements by their base mesh's id, in the load order: the last full one of a mesh wins (D5)
	[[nodiscard]] static std::unordered_map<entt::id_type, ReplacementsOf>
	IndexOfReplacements(std::span<const MeshReplacement> replacements);
	[[nodiscard]] std::optional<entt::id_type> BuildingLook(entt::id_type drawnMesh, glm::vec2 position) const override;
	[[nodiscard]] std::string SaveState(const std::unordered_map<entt::entity, uint32_t>& numbers,
	                                    uint64_t worldHash) const override;
	void LoadState(std::string_view text, const std::function<entt::entity(uint32_t)>& entityOf, uint64_t worldHash) override;
	[[nodiscard]] std::vector<ModSetting> Settings() const override;
	[[nodiscard]] std::optional<std::string> ModOfRole(std::string_view role) const override;
	[[nodiscard]] std::optional<GroundWords> GroundWordsOf(std::string_view texture) const override;
	[[nodiscard]] std::span<const MaterialWords> MaterialWordsOfLand() const override;
	[[nodiscard]] MaterialWords WordsOfTexture(std::string_view name, std::string_view key) const override;
	[[nodiscard]] std::vector<ModListPreview> ListPreviews() const override;
	[[nodiscard]] std::vector<ModPresetValue> PresetValues() const override;
	[[nodiscard]] std::vector<ModListObject> ListObjects() const override;
	[[nodiscard]] std::optional<ModPicture> ReadPicture(const std::string& mod, const std::string& path) const override;
	[[nodiscard]] std::vector<ModScriptStats> ScriptStats() const override;
	[[nodiscard]] ModTurnTimes TurnTimes() const override { return _turnTimes; }
	[[nodiscard]] SdkProbe Probe() const override;
	[[nodiscard]] std::vector<NativeBench> BenchNatives(uint32_t calls) override;
	[[nodiscard]] std::vector<ModStopped> Stopped() const override;
	/// The thing a mod's handle names, while it is there; a handle of one gone (or of a land before) asked about is
	/// counted for the probe, on the ModScripts `context` is (none counted without one)
	[[nodiscard]] static std::optional<entt::entity> LiveThing(const void* context, uint32_t thing);
	[[nodiscard]] std::span<const mod_conflicts::Claim> DataClaims() const override { return _dataClaims; }
	void ReadSettings(const std::filesystem::path& profileFolder) override;
	bool ChangeSetting(std::string_view mod, std::string_view name, int64_t value) override;
	void ApplyData(InfoConstants& info) override;
	[[nodiscard]] std::span<const mod_data::Variant> Variants() const override { return _variants; }
	[[nodiscard]] const GAnimalInfo* VariantAnimal(uint32_t index) const override;
	[[nodiscard]] std::optional<VariantModelOf> VariantModel(std::string_view variant) const override;
	[[nodiscard]] std::optional<entt::id_type> VariantBuildingMesh(uint32_t index) const override;
	[[nodiscard]] uint64_t LooksChanges() const noexcept override { return _looksChanges; }
	[[nodiscard]] bool OwnsMesh(entt::id_type mesh) const override;
	[[nodiscard]] const mod_grass::Grass* GrassOfMods() const override { return _grass.has_value() ? &*_grass : nullptr; }
	[[nodiscard]] mod_habitat::LandHabitat* Habitat() override;
	[[nodiscard]] std::span<const std::optional<float>> GroundWordFertility() const override { return _wordFertility; }
	[[nodiscard]] std::pair<float, float> NatureBend() const override { return _natureBend; }
	[[nodiscard]] float NatureWind() const override { return _natureWind; }
	[[nodiscard]] mod_water::Rules FreshWaterRules() const override { return _freshWaterRules; }
	[[nodiscard]] ModDisplayOptions DisplayOptions() const override { return _displayOptions; }

private:
	/// The load steps the mods' control stages declared, added to Locator::modLoadSteps (none without it)
	void AddScriptLoadSteps();
	/// The habitat's land step, made whole behind the loading screen at every land load (only with the habitat mod)
	void AddHabitatLoadStep();
	static void Log(void* context, const char* modId, const char* line);
	static uint32_t GameRandom(void* context, uint32_t n);
	static uint32_t LocalRandom(void* context, uint32_t n);
	static int ReplaceMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int ownCollision);
	static void Towns(void* context, void (*each)(uint32_t thing, void* eachContext), void* eachContext);
	static int GetField(void* context, uint32_t thing, uint32_t component, uint32_t field, int64_t* value);
	static int SetField(void* context, uint32_t thing, uint32_t component, uint32_t fields, uint32_t field, int64_t value);
	static int RemoveComponent(void* context, uint32_t thing, uint32_t component);
	static int MakeVariant(void* context, const char* variant, int64_t x, int64_t z, uint32_t* thing);
	/// A building variant's thing made whole at x, z (thousandths), of the nearest town
	static int MakeBuilding(const ModScripts& self, size_t variant, int64_t x, int64_t z, uint32_t* thing);
	static int BuildVariant(void* context, const char* variant, int64_t x, int64_t z, int64_t angle, uint32_t* thing);
	static int BuildingOf(void* context, uint32_t thing, ModSdkBuilding* building);
	static int ResidentsOf(void* context, uint32_t building, void (*each)(uint32_t thing, void* eachContext),
	                       void* eachContext);
	static int WorkersOf(void* context, uint32_t building, void (*each)(uint32_t thing, void* eachContext), void* eachContext);
	static int HomeOf(void* context, uint32_t villager, uint32_t* home);
	static void SetInfo(void* context, const char* modId, uint32_t thing, const char* lines);
	static int MakeObject(void* context, const char* name, int64_t x, int64_t z, int64_t angle, uint32_t* thing);
	static int Attach(void* context, const char* modId, uint32_t thing, uint32_t living, int64_t across, int64_t ahead);
	static int Detach(void* context, uint32_t thing);
	static const char* Language(void* context);
	static int ReadAt(void* context, int64_t x, int64_t z, int64_t freshWaterReach, ModSdkReading* reading);
	static int HabitatAt(void* context, int64_t x, int64_t z, ModSdkHabitat* habitat);
	static int SetDrawnDepth(void* context, const char* modId, uint32_t thing, int64_t depth);
	static int RemoveThing(void* context, const char* modId, uint32_t thing);
	static int MakeFlock(void* context, const char* variant, int64_t x, int64_t z, uint32_t count, uint32_t* things,
	                     uint32_t* made);
	static int JoinFlock(void* context, uint32_t thing, uint32_t other);
	static int32_t LandNumber(void* context);
	static int64_t LandSide(void* context);
	static uint32_t KindOf(void* context, uint32_t thing, char* name, uint32_t size);
	static int FlockOf(void* context, uint32_t thing, uint32_t* flock);
	static int PlaceOf(void* context, uint32_t thing, int64_t* x, int64_t* z);
	static int GroundAt(void* context, int64_t x, int64_t z, uint32_t* material, uint32_t* flags);
	static int StoresOf(void* context, uint32_t town, uint32_t* food, uint32_t* wood);
	static int ChangeStores(void* context, uint32_t town, int resource, int64_t amount, int64_t* changed);
	static int MoveStores(void* context, uint32_t from, uint32_t to, int resource, uint32_t amount, uint32_t* moved);
	/// One thing of a current animal variant made at the place (map units) and marked as it, in the flock given (none:
	/// alone, with a flock of its own); none when it could not be made
	[[nodiscard]] entt::entity MakeOne(size_t variant, glm::vec3 position, entt::entity flock) const;
	/// A flock made about x, z (thousandths): the first alone with a flock of its own, the others in it on a grid of
	/// 3 m about the place, each by `makeOne` (a place, the flock or none)
	static int MakeFlockOf(const std::function<entt::entity(glm::vec3, entt::entity)>& makeOne, int64_t x, int64_t z,
	                       uint32_t count, uint32_t* things, uint32_t* made);
	/// The listeners of the things' making and going that some mod answers, connected to the registry again (idempotent)
	void ConnectThingEvents();
	void DisconnectThingEvents();
	/// A thing of the kind (its index among k_ModSdkEventKinds) made or gone, kept for the mods' next step
	template <int Event, size_t Kind>
	void OnThing(entt::registry& registry, entt::entity entity);
	/// The sent things' going listened to (idempotent), before a thing is first marked sent, so that their storage is
	/// made only by a send
	void WatchSent();
	/// A thing a mod sent goes: its loss, unless the mod released it
	void OnSentGone(entt::registry& registry, entt::entity entity);
	/// Listens to the going of the owners the mods gave (idempotent), once one is given
	void WatchOwned();
	/// entt's on_destroy<ModOwner>: the thing out of the owners' index
	void OnOwnerGone(entt::registry& registry, entt::entity entity);
	/// The sent things whose walk the game broke, each lost to its mod ("interrupted")
	void CheckSentWalks();
	static int SendThing(void* context, const char* modId, uint32_t thing, int64_t x, int64_t z);
	static int ReleaseThing(void* context, const char* modId, uint32_t thing);
	static int JobOf(void* context, uint32_t thing, uint32_t* job);
	static int LookMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int share);
	static int SetOwner(void* context, const char* modId, uint32_t thing, uint32_t owner);
	static int OwnerOf(void* context, uint32_t thing, uint32_t* owner);
	static void EachOwned(void* context, uint32_t owner, void (*each)(uint32_t thing, void* eachContext), void* eachContext);
	static int FlockMembers(void* context, uint32_t flock, void (*each)(uint32_t thing, void* eachContext), void* eachContext);
	static int SetJob(void* context, uint32_t thing, uint32_t job);
	/// A day begun since the last step: the day/night clock's time went past midnight
	void CheckDay();
	/// The buildings of the mods' variants built whole since the last step, each one sdk.on.built event
	void CheckBuilt();
	/// A land's beginning (sdk.on.land) queued before its things' first event, once a land (_landDue)
	void TellLandIfDue();
	/// The looks of the stopped mods that affect only the look let go, and those of one no longer stopped made again
	/// (_looksOff)
	void RefreshStoppedLooks();
	/// The variants' abodes not built yet put among those CheckBuilt watches (after a load, which keeps none of them)
	void WatchUnbuilt();
	/// The things the mods attached put at their places from their livings, and those whose living went released
	void FollowAttached();

	ModScriptsLibrary _library;
	ModSdkHost _host {};
	/// Writes a mod's settings file, its values as they are now and the `play` ones changed for the next start
	void WriteSettingsFile(const std::string& mod) const;
	/// Imports one of a mod's models (`<modid>:assets/<name>`) into the mesh cache under that id, its images into the
	/// texture cache, skinned onto `bones` when they are given; false, with the reason, when it does not import
	/// A replacement's check against the original it replaces (mod_model::Check, docs/wiki/sdk/models.md)
	struct ModelCheck
	{
		mod_model::OriginalShape original;
		mod_model::Collision collision {mod_model::Collision::Original};
	};
	/// With `check`, the model's findings are logged first, and one with an error is not imported
	bool ImportMesh(const std::string& mod, const std::string& modMesh, std::span<const l3d::L3DBone> bones,
	                std::string& reason, const std::optional<ModelCheck>& check = std::nullopt);
	/// What the check needs of an original mesh (a MeshId), as the mesh cache has it; empty without it
	[[nodiscard]] static mod_model::OriginalShape OriginalShapeOf(uint32_t baseMesh);
	static int SetSlot(void* context, uint32_t thing, const char* slot, const char* choice);
	static int SetMaterial(void* context, uint32_t thing, const char* object, const char* material);
	/// A thing's choice of its modular model kept and drawn: the model its choices make, made once for those choices
	int Choose(uint32_t thing, bool slot, std::string_view part, std::string_view choice);
	/// The mod's model a thing is drawn with: its chosen model's, its variant's, or its mesh's replacement; nothing for none
	[[nodiscard]] std::optional<entt::id_type> ModModelOf(entt::entity entity) const;
	/// The current variants' own meshes imported, each skinned onto its base's skeleton; one that does not import is
	/// said in the log, and the variant keeps its base's look
	void LoadVariantMeshes(const InfoConstants& info);
	/// The mods' nature read again: the ambiences, the nature's settings (ReadNatureView) and the grass
	void LoadNature();
	/// The grass (mod_grass): its row from the data stage's grass entries, its pictures imported into one array
	void LoadGrass();
	/// The ambiences the mods defined, each its MP3 decoded and set playing at no gain (audio::ModAmbiencePlayer); one
	/// whose sound does not read is said in the log and left out
	void LoadAmbiences();
	/// A loaded game's mod components, read onto its things by the components declared now; false when there is no
	/// registry to put them in
	bool LoadComponents(const mod_state::File& file, const std::function<entt::entity(uint32_t)>& entityOf);
	/// A loaded game's variants, attachments, owners, sent things and model choices, put back on its things
	void LoadThings(const mod_state::File& file, const std::function<entt::entity(uint32_t)>& entityOf);
	/// The thing of a variant looks as it: its variant's mesh drawn in place of its own, when it was imported
	void LookAsVariant(entt::entity entity, uint32_t variant) const;

	std::vector<MeshReplacement> _meshReplacements;
	/// The loaded replacements by their base mesh's id, made once their models are imported (IndexReplacements): the
	/// mesh drawn in its place, the one the logic reads (own collision), and its buildings' looks in the mods' order,
	/// so that each frame's question is one lookup; empty without replacements
	std::unordered_map<entt::id_type, ReplacementsOf> _replacementsOf;
	/// the times the variants' meshes or the replacements' looks were made again (LooksChanges)
	uint64_t _looksChanges {0};
	void IndexReplacements();
	std::vector<mod_data::Variant> _variants;
	/// Each variant's row, by its index: an animal variant's, none for another table's
	std::vector<std::optional<GAnimalInfo>> _variantAnimals;
	/// Whether each variant's own mesh was imported, by its index
	std::vector<bool> _variantMeshes;
	/// Each imported mod model, by its id in the mesh cache: its copy, its images' textures and the skeleton it was
	/// skinned onto, for the models its things' choices make
	struct KeptModel
	{
		std::string name;
		mod_model::ModelCopy copy;
		std::vector<uint32_t> textures;
		std::vector<l3d::L3DBone> bones;
	};
	std::map<entt::id_type, KeptModel> _models;
	/// The models choices made, in the mesh cache, by their ids
	std::map<entt::id_type, std::string> _composed;
	/// the data stage's grass entries, kept apart from the game's tables' (mod_grass::IsGrassEntry), and the grass read
	/// from them
	std::vector<mod_data::Entry> _grassEntries;
	/// each ground word's fertility the habitat's data gave (data.habitat), read with the data stage
	std::vector<std::optional<float>> _wordFertility;
	std::optional<mod_grass::Grass> _grass;
	/// the land's habitat map while the habitat mod is on, updated at each turn's start
	std::unique_ptr<mod_habitat::LandHabitat> _habitat;
	/// the mods' ambiences as they play, listening only, and the game time they have counted (a tenth a turn)
	std::unique_ptr<audio::ModAmbiencePlayer> _ambiences;
	double _ambienceSeconds {0.0};
	/// whether the ambiences were let go as the audio device closed, to be made again at the next turn
	bool _ambiencesLost {false};
	/// each ambience's sound as decoded, by its mod and sound ("<mod>/<sound>"): read and decoded once, so a device made
	/// again or the looks made again only make its buffers again (none decoded as the game plays on); a sound that did
	/// not read or decode kept as none
	std::map<std::string, std::optional<audio::codec::DecodedAudio>, std::less<>> _ambienceSounds;
	/// how the hand bends the grass (the radius and the strength) and how strongly the wind sways it, from the
	/// Serapeum Library's nature settings
	std::pair<float, float> _natureBend {k_NatureBendRadius, 1.0f};
	float _natureWind {1.0f};
	/// the density scale the grass mod's setting asks (mod_grass::DensityScaleOf); the grass takes it at the next turn,
	/// so a slider's steps in the pause menu make it once, after the menu
	float _grassWantedScale {1.0f};
	float _grassWantedDraw {static_cast<float>(mod_grass::k_DefaultDrawMetres)};
	float _grassWantedSize {1.0f};
	float _grassWantedPatches {0.3f};
	float _grassWantedSlope {mod_habitat::k_DefaultSlopeStrength};
	float _grassPatchesMade {-1.0f};
	mod_water::Rules _freshWaterRules;
	/// The nature's settings read again (the wind and the hand's bend), the display options, and the fresh water's rules
	/// set back to the engine's own
	void ReadNatureView();
	ModDisplayOptions _displayOptions;
	/// whether a mod hooks the villagers' decisions, asked at each step of the mods
	bool _decides {false};
	/// whether a mod answers sdk.on.ate, read at each mods' step
	bool _ates {false};
	/// which modifier points a mod answers (k_ModSdkModifyPoints), read at each mods' step
	std::array<bool, k_ModSdkModifyPoints.size()> _modifies {};
	/// the vertical sync the game had before a mod's choice changed it, put back when the choice goes back to the game's
	std::optional<bool> _gameVsync;
	/// The game's events since the mods' last step, in the order they happened
	struct QueuedEvent
	{
		int event;
		size_t kind;
		uint32_t thing;
		int64_t value;
		/// why, its index among k_ModSdkEventWhy
		size_t why;
		/// an arrival's or a loss's sending mod
		std::string mod;
		/// a loss's why ("gone", "interrupted"), given in place of the why of k_ModSdkEventWhy
		std::string whyText;
	};
	/// Why the things made now are made: with the land until the mods' first step on it, by a saved game's load from
	/// its state's coming back until then, in play after
	size_t _why {0};
	std::vector<QueuedEvent> _events;
	/// whether a land's things begin and the mods were not told yet (from the start, and each land cleared)
	bool _landDue {true};
	/// The day/night clock's time at the last step, and the days begun on this land
	std::optional<float> _lastHour;
	int64_t _day {0};
	std::optional<std::filesystem::path> _settingsFolder;
	/// Each of the land's materials' figure boxes for serapeum_library.land's reads (mod_ground::FigureBoxesOf), found again
	/// when the land's materials change
	std::vector<std::vector<bool>> _figures;
	/// The original's rows' fields the mods' data stages edit, in the load order
	std::vector<mod_conflicts::Claim> _dataClaims;
	const void* _figuresOf {nullptr};
	/// a retexture mod's words for each of the land's materials (sdk.define.ground_words, by their catalog names): the
	/// biome and the ground they name, -1 for none; found again when the land's materials change
	std::vector<int> _wordBiomes;
	std::vector<int> _wordGrounds;
	std::vector<int> _biomeWords;
	std::vector<int> _groundWords;
	/// the mods that affect only the look whose looks were let go as they were stopped
	std::set<std::string, std::less<>> _looksOff;
	/// the handles of things gone the mods asked about since the land loaded (the probe's)
	mutable uint64_t _deadThingAsks {0};
	/// the same with their words and sources (MaterialWordsOfLand), for the land of `_materialWordsOf`
	mutable std::vector<MaterialWords> _materialWords;
	mutable const void* _materialWordsOf {nullptr};
	/// the land's river beds' token, read once a turn for every read of the land in it (ReadAt)
	uint64_t _riverBedsNow {0};
	/// The `play` settings changed in game, by `<mod>:<name>`, for the next start
	std::map<std::string, int64_t> _nextPlaySettings;
	/// The buildings of the mods' variants seen being built, by their handles, until they are built whole
	std::set<uint32_t> _unbuilt;
	/// (the frame stats) the turns' times so far (TurnTimes), and what this turn's traits looked at
	ModTurnTimes _turnTimes;
	ecs::animal_traits::TraitsLooked _traitsLooked;
	/// (the frame stats) a step of the turn timed by the host's own clock, microseconds
	template <typename Step>
	[[nodiscard]] static double Micros(Step&& step)
	{
		const auto from = std::chrono::steady_clock::now();
		std::forward<Step>(step)();
		return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - from).count();
	}
	/// (the frame stats) the turn's parts added to the sums; the whole turn's milliseconds given back
	double AddTurnTimes(double allMs, double mapsMs, double eventsMs, size_t events, double hooksMs);
	/// The mods' lines of information: by thing, then by mod in the order they gave them; and each mod's panel. Drawing
	/// only, cleared with the land
	std::map<uint32_t, std::vector<std::pair<std::string, std::string>>> _thingInfo;
	/// The things the mods gave an owner, by owner in creation order (sdk.world.owned_by reads its answer alone)
	mod_owned::Index _owned;
	std::map<std::string, std::string, std::less<>> _panelInfo;
	ModLoaderScripts* _scripts {nullptr};
};

} // namespace openblack::ecs::systems
