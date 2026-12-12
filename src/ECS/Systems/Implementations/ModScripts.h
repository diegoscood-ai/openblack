/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <vector>

#include <L3DFile.h>
#include <entt/entity/fwd.hpp>
#include <glm/vec3.hpp>

#include "3D/ModModelSlots.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "InfoConstants.h"
#include "ModScriptsLibrary.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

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
	void ThingArrived(entt::entity thing) override;
	[[nodiscard]] std::optional<ModSdkChoice> DecideForVillager(entt::entity villager) override;
	[[nodiscard]] std::span<const MeshReplacement> MeshReplacements() const override { return _meshReplacements; }
	void LoadModMeshes() override;
	[[nodiscard]] std::optional<entt::id_type> DrawnMesh(entt::id_type baseMesh) const override;
	[[nodiscard]] std::optional<entt::id_type> BuildingLook(entt::id_type drawnMesh, glm::vec2 position) const override;
	[[nodiscard]] std::string SaveState(const std::unordered_map<entt::entity, uint32_t>& numbers,
	                                    uint64_t worldHash) const override;
	void LoadState(std::string_view text, const std::function<entt::entity(uint32_t)>& entityOf, uint64_t worldHash) override;
	[[nodiscard]] std::vector<ModSetting> Settings() const override;
	void ReadSettings(const std::filesystem::path& profileFolder) override;
	bool ChangeSetting(std::string_view mod, std::string_view name, int64_t value) override;
	void ApplyData(InfoConstants& info) override;
	[[nodiscard]] std::span<const mod_data::Variant> Variants() const override { return _variants; }
	[[nodiscard]] const GAnimalInfo* VariantAnimal(uint32_t index) const override;
	[[nodiscard]] bool OwnsMesh(entt::id_type mesh) const override;
	[[nodiscard]] std::span<const mod_plants::Kind> Plants() const override { return _plants; }
	[[nodiscard]] std::pair<float, float> PlantsView() const override { return _plantsView; }
	[[nodiscard]] std::pair<float, float> PlantsBend() const override { return _plantsBend; }
	[[nodiscard]] ModDisplayOptions DisplayOptions() const override { return _displayOptions; }

private:
	static void Log(void* context, const char* modId, const char* line);
	static uint32_t GameRandom(void* context, uint32_t n);
	static uint32_t LocalRandom(void* context, uint32_t n);
	static int ReplaceMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int inPlay);
	static void Towns(void* context, void (*each)(uint32_t thing, void* eachContext), void* eachContext);
	static int GetField(void* context, uint32_t thing, uint32_t component, uint32_t field, int64_t* value);
	static int SetField(void* context, uint32_t thing, uint32_t component, uint32_t fields, uint32_t field, int64_t value);
	static int RemoveComponent(void* context, uint32_t thing, uint32_t component);
	static int MakeVariant(void* context, const char* variant, int64_t x, int64_t z, uint32_t* thing);
	static int MakeFlock(void* context, const char* variant, int64_t x, int64_t z, uint32_t count, uint32_t* things,
	                     uint32_t* made);
	static int JoinFlock(void* context, uint32_t thing, uint32_t other);
	static int32_t LandNumber(void* context);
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
	/// The listeners of the things' making and going that some mod answers, connected to the registry again (idempotent)
	void ConnectThingEvents();
	void DisconnectThingEvents();
	/// A thing of the kind (its index among k_ModSdkEventKinds) made or gone, kept for the mods' next step
	template <int Event, size_t Kind>
	void OnThing(entt::registry& registry, entt::entity entity);
	/// A thing a mod sent goes: its loss, unless the mod released it
	void OnSentGone(entt::registry& registry, entt::entity entity);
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

	ModScriptsLibrary _library;
	ModSdkHost _host {};
	/// Writes a mod's settings file, its values as they are now and the `play` ones changed for the next start
	void WriteSettingsFile(const std::string& mod) const;
	/// Imports one of a mod's models (`<modid>:meshes/<name>`) into the mesh cache under that id, its images into the
	/// texture cache, skinned onto `bones` when they are given; false, with the reason, when it does not import
	bool ImportMesh(const std::string& mod, const std::string& modMesh, std::span<const l3d::L3DBone> bones,
	                std::string& reason);
	static int SetSlot(void* context, uint32_t thing, const char* slot, const char* choice);
	static int SetMaterial(void* context, uint32_t thing, const char* object, const char* material);
	/// A thing's choice of its modular model kept and drawn: the model its choices make, made once for those choices
	int Choose(uint32_t thing, bool slot, std::string_view part, std::string_view choice);
	/// The mod's model a thing is drawn with: its chosen model's, its variant's, or its mesh's replacement; nothing for none
	[[nodiscard]] std::optional<entt::id_type> ModModelOf(entt::entity entity) const;
	/// The current variants' own meshes imported, each skinned onto its base's skeleton; one that does not import is
	/// said in the log, and the variant keeps its base's look
	void LoadVariantMeshes(const InfoConstants& info);
	/// The plant kinds the mods defined read, their sprites and meshes imported
	void LoadPlants();
	/// The thing of a variant looks as it: its variant's mesh drawn in place of its own, when it was imported
	void LookAsVariant(entt::entity entity, uint32_t variant) const;

	std::vector<MeshReplacement> _meshReplacements;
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
	std::vector<mod_plants::Kind> _plants;
	std::pair<float, float> _plantsView {60.0f, 1.0f};
	std::pair<float, float> _plantsBend {3.0f, 1.0f};
	/// The plants' view read again from the settings, and the display options with it
	void ReadPlantsView();
	ModDisplayOptions _displayOptions;
	/// whether a mod hooks the villagers' decisions, asked at each step of the mods
	bool _decides {false};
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
	/// The day/night clock's time at the last step, and the days begun on this land
	std::optional<float> _lastHour;
	int64_t _day {0};
	std::optional<std::filesystem::path> _settingsFolder;
	/// The `play` settings changed in game, by `<mod>:<name>`, for the next start
	std::map<std::string, int64_t> _nextPlaySettings;
	ModLoaderScripts* _scripts {nullptr};
};

} // namespace openblack::ecs::systems
