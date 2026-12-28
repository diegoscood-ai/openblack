/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "ModLoader.h"
#include "ModLoader/LuaScripts.h"
#include "ModLoader/NativeCosts.h"
#include "ModOwnedIndex.h"
#include "ModSdkScripts.h"
#include "TestTempFolder.h"

// The mods' scripts through the mod loader library's C functions, with real Lua and a fake game behind the host table:
// a mods folder of its own per test, with mods written into it
namespace
{
/// What the fake game was asked through the host functions
struct FakeGame
{
	std::vector<std::string> lines;
	std::vector<uint32_t> gameDraws;
	std::vector<std::string> replacements;
	std::vector<uint32_t> towns;
	/// The mod components the scripts set, by thing and component; the thing 99 is gone
	std::map<std::pair<uint32_t, uint32_t>, std::vector<int64_t>> components;

	static void Log(void* context, const char* modId, const char* line)
	{
		static_cast<FakeGame*>(context)->lines.push_back(std::string(modId) + ": " + line);
	}
	static uint32_t GameRandom(void* context, uint32_t n)
	{
		static_cast<FakeGame*>(context)->gameDraws.push_back(n);
		return n > 0 ? n - 1 : 0;
	}
	static uint32_t LocalRandom(void* /*context*/, uint32_t /*n*/) { return 0; }
	static int ReplaceMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int ownCollision)
	{
		if (std::string_view(baseMesh) == "NoSuchMesh")
		{
			return 1;
		}
		static_cast<FakeGame*>(context)->replacements.push_back(std::string(modId) + "|" + baseMesh + "|" + modMesh +
		                                                        (ownCollision != 0 ? "|own" : ""));
		return 0;
	}

	static void Towns(void* context, void (*each)(uint32_t thing, void* eachContext), void* eachContext)
	{
		for (const auto town : static_cast<FakeGame*>(context)->towns)
		{
			each(town, eachContext);
		}
	}
	static int GetField(void* context, uint32_t thing, uint32_t component, uint32_t field, int64_t* value)
	{
		const auto& components = static_cast<FakeGame*>(context)->components;
		const auto found = components.find({thing, component});
		if (found == components.end() || field >= found->second.size())
		{
			return 0;
		}
		*value = found->second[field];
		return 1;
	}
	static int SetField(void* context, uint32_t thing, uint32_t component, uint32_t fields, uint32_t field, int64_t value)
	{
		if (thing == 99)
		{
			return 1;
		}
		auto& values = static_cast<FakeGame*>(context)->components[{thing, component}];
		values.resize(fields, 0);
		values.at(field) = value;
		return 0;
	}
	static int RemoveComponent(void* context, uint32_t thing, uint32_t component)
	{
		static_cast<FakeGame*>(context)->components.erase({thing, component});
		return thing == 99 ? 1 : 0;
	}

	[[nodiscard]] ModSdkHost Host()
	{
		return ModSdkHost {.context = this,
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
		                   .habitatAt = &HabitatAt};
	}

	/// Makes a thing of the variant `test:boar` only, its handle 40 plus how many were made
	static int MakeVariant(void* context, const char* variant, int64_t x, int64_t z, uint32_t* thing)
	{
		auto& game = *static_cast<FakeGame*>(context);
		if (std::string_view(variant) != "test:boar")
		{
			return std::string_view(variant) == "test:oak" ? k_ModSdkNotMadeYet : k_ModSdkNoVariant;
		}
		game.made.push_back(std::to_string(x) + "," + std::to_string(z));
		*thing = 40 + static_cast<uint32_t>(game.made.size());
		return k_ModSdkMade;
	}
	std::vector<std::string> made;

	/// A thing 7 of a cart only, its slot Place_1 and its object Roof_Fabric
	static int SetSlot(void* context, uint32_t thing, const char* slot, const char* choice)
	{
		auto& game = *static_cast<FakeGame*>(context);
		if (thing != 7)
		{
			return k_ModSdkNoModModel;
		}
		if (std::string_view(slot) != "Place_1")
		{
			return k_ModSdkNoSuchPart;
		}
		game.chosen.push_back(std::string("slot ") + slot + "=" + choice);
		return k_ModSdkChosen;
	}
	static int SetMaterial(void* context, uint32_t thing, const char* object, const char* material)
	{
		auto& game = *static_cast<FakeGame*>(context);
		if (thing != 7 || std::string_view(object) != "Roof_Fabric")
		{
			return k_ModSdkNoSuchPart;
		}
		if (std::string_view(material) != "Roof_Celtic")
		{
			return k_ModSdkNoSuchChoice;
		}
		game.chosen.push_back(std::string("material ") + object + "=" + material);
		return k_ModSdkChosen;
	}
	std::vector<std::string> chosen;
	/// A land of flocks made in the test: things from 50 on, a flock for each made flock, cows 100 and 101 in flock 900
	static int MakeFlock(void* context, const char* variant, int64_t x, int64_t z, uint32_t count, uint32_t* things,
	                     uint32_t* made)
	{
		auto& game = *static_cast<FakeGame*>(context);
		// the fake game has no goat, as v1.42's info.dat has none, and no room for a stuck one
		if (std::string_view(variant) == "base:Goat")
		{
			return k_ModSdkNoVariant;
		}
		if (std::string_view(variant) == "herds:stuck")
		{
			return k_ModSdkNotMade;
		}
		game.flocks.push_back(std::string(variant) + "|" + std::to_string(x) + "|" + std::to_string(z) + "|" +
		                      std::to_string(count));
		for (*made = 0; *made < count; ++*made)
		{
			things[*made] = game.next++;
		}
		return k_ModSdkMade;
	}
	static int JoinFlock(void* context, uint32_t thing, uint32_t other)
	{
		auto& game = *static_cast<FakeGame*>(context);
		if (other != 100 && other != 101)
		{
			return 2;
		}
		game.joined.push_back(std::to_string(thing) + ">" + std::to_string(other));
		return 0;
	}
	static int32_t LandNumber(void* /*context*/) { return 1; }
	static uint32_t KindOf(void* /*context*/, uint32_t thing, char* name, uint32_t size)
	{
		const std::string kind = thing == 100 || thing == 101 ? "base:Cow" : thing == 102 ? "base:Pig" : "";
		if (kind.empty() || kind.size() + 1 > size)
		{
			return 0;
		}
		std::copy(kind.begin(), kind.end(), name);
		name[kind.size()] = '\0';
		return static_cast<uint32_t>(kind.size());
	}
	static int FlockOf(void* /*context*/, uint32_t thing, uint32_t* flock)
	{
		if (thing != 100 && thing != 101)
		{
			return 0;
		}
		*flock = thing == 100 ? 900 : 901;
		return 1;
	}
	static int PlaceOf(void* /*context*/, uint32_t thing, int64_t* x, int64_t* z)
	{
		*x = static_cast<int64_t>(thing) * 1000;
		*z = 5000;
		return 1;
	}
	/// Grass with a coast line and the coastal ambient type west of x 0, off the land east of x 100 000
	static int GroundAt(void* /*context*/, int64_t x, int64_t /*z*/, uint32_t* material, uint32_t* flags)
	{
		if (x > 100000)
		{
			return 0;
		}
		*material = 18;
		*flags = x < 0 ? (k_ModSdkGroundCoast | (3u << k_ModSdkAmbientShift)) : 0;
		return 1;
	}
	/// Two towns with storage pits: 7, and 8 whose pit takes at most 30 of each resource
	std::map<uint32_t, std::array<int64_t, 2>> stores {{7, {100, 50}}, {8, {0, 0}}};
	static int StoresOf(void* context, uint32_t town, uint32_t* food, uint32_t* wood)
	{
		const auto& stores = static_cast<FakeGame*>(context)->stores;
		const auto found = stores.find(town);
		if (found == stores.end())
		{
			return 0;
		}
		*food = static_cast<uint32_t>(found->second[k_ModSdkFood]);
		*wood = static_cast<uint32_t>(found->second[k_ModSdkWood]);
		return 1;
	}
	/// The things sent: 60 a villager, 61 in the hand, 62 a tree, 99 gone; by mod and thing, where to
	std::vector<std::string> sent;
	static int SendThing(void* context, const char* modId, uint32_t thing, int64_t x, int64_t z)
	{
		if (thing == 99)
		{
			return k_ModSdkThingGone;
		}
		if (thing == 62)
		{
			return k_ModSdkNotLiving;
		}
		if (thing == 61)
		{
			return k_ModSdkCannotWalk;
		}
		static_cast<FakeGame*>(context)->sent.push_back(std::string(modId) + "|" + std::to_string(thing) + "|" +
		                                                std::to_string(x) + "|" + std::to_string(z));
		return k_ModSdkSent;
	}
	/// The mods' variants drawn lower (`<mod>|<thing>|<depth>`) and removed (`<mod>|<thing>`): 75 is the mod's
	/// variant, 99 gone, any other not the mod's
	std::vector<std::string> depths;
	std::vector<std::string> removed;
	static int SetDrawnDepth(void* context, const char* modId, uint32_t thing, int64_t depth)
	{
		if (thing == 99)
		{
			return k_ModSdkThingGone;
		}
		if (thing != 75)
		{
			return k_ModSdkNotSent;
		}
		static_cast<FakeGame*>(context)->depths.push_back(std::string(modId) + "|" + std::to_string(thing) + "|" +
		                                                  std::to_string(depth));
		return k_ModSdkSent;
	}
	static int RemoveThing(void* context, const char* modId, uint32_t thing)
	{
		if (thing == 99)
		{
			return k_ModSdkThingGone;
		}
		if (thing != 75)
		{
			return k_ModSdkNotSent;
		}
		static_cast<FakeGame*>(context)->removed.push_back(std::string(modId) + "|" + std::to_string(thing));
		return k_ModSdkSent;
	}
	static int ReleaseThing(void* context, const char* modId, uint32_t thing)
	{
		const auto& sent = static_cast<FakeGame*>(context)->sent;
		const auto prefix = std::string(modId) + "|" + std::to_string(thing) + "|";
		return std::ranges::any_of(sent, [&prefix](const std::string& line) { return line.starts_with(prefix); })
		           ? k_ModSdkSent
		           : k_ModSdkNotSent;
	}
	/// The villagers' jobs: 80 a farmer, 81 a villager of no job; 62 a tree, 99 gone
	std::map<uint32_t, uint32_t> jobs {{80, 1}, {81, 0}};
	static int JobOf(void* context, uint32_t thing, uint32_t* job)
	{
		const auto& jobs = static_cast<FakeGame*>(context)->jobs;
		const auto found = jobs.find(thing);
		if (found == jobs.end())
		{
			return 0;
		}
		*job = found->second;
		return 1;
	}
	static int SetJob(void* context, uint32_t thing, uint32_t job)
	{
		auto& jobs = static_cast<FakeGame*>(context)->jobs;
		if (thing == 99)
		{
			return k_ModSdkThingGone;
		}
		if (!jobs.contains(thing))
		{
			return k_ModSdkNotLiving;
		}
		jobs[thing] = job;
		return k_ModSdkSent;
	}
	/// The buildings' looks asked for, as mod|base|mesh|share
	std::vector<std::string> looks;
	std::vector<std::string> info;
	static int LookMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int share)
	{
		if (std::string_view(baseMesh) == "NoSuchMesh")
		{
			return 1;
		}
		static_cast<FakeGame*>(context)->looks.push_back(std::string(modId) + "|" + baseMesh + "|" + modMesh + "|" +
		                                                 std::to_string(share));
		return 0;
	}
	/// The owners the mods set, by thing; 99 gone. Flock 900 has the members 100 and 101
	std::map<uint32_t, uint32_t> owners;
	static int SetOwner(void* context, const char* /*modId*/, uint32_t thing, uint32_t owner)
	{
		auto& owners = static_cast<FakeGame*>(context)->owners;
		if (thing == 99 || owner == 99)
		{
			return k_ModSdkThingGone;
		}
		if (owner == k_ModSdkNoThing)
		{
			owners.erase(thing);
		}
		else
		{
			owners[thing] = owner;
		}
		return k_ModSdkSent;
	}
	static int OwnerOf(void* context, uint32_t thing, uint32_t* owner)
	{
		const auto& owners = static_cast<FakeGame*>(context)->owners;
		const auto found = owners.find(thing);
		if (found == owners.end())
		{
			return 0;
		}
		*owner = found->second;
		return 1;
	}
	static void EachOwned(void* context, uint32_t owner, void (*each)(uint32_t thing, void* eachContext), void* eachContext)
	{
		for (const auto& [thing, of] : static_cast<FakeGame*>(context)->owners)
		{
			if (of == owner)
			{
				each(thing, eachContext);
			}
		}
	}
	static int FlockMembers(void* /*context*/, uint32_t flock, void (*each)(uint32_t thing, void* eachContext),
	                        void* eachContext)
	{
		if (flock != 900)
		{
			return 0;
		}
		each(100, eachContext);
		each(101, eachContext);
		return 1;
	}
	/// House 60 with villagers 100 and 101 at home, 100 also building it; 102 homeless
	static int ResidentsOf(void* /*context*/, uint32_t building, void (*each)(uint32_t thing, void* eachContext),
	                       void* eachContext)
	{
		if (building != 60)
		{
			return 0;
		}
		each(100, eachContext);
		each(101, eachContext);
		return 1;
	}
	static int WorkersOf(void* /*context*/, uint32_t building, void (*each)(uint32_t thing, void* eachContext),
	                     void* eachContext)
	{
		if (building != 60)
		{
			return 0;
		}
		each(100, eachContext);
		return 1;
	}
	static int HomeOf(void* /*context*/, uint32_t villager, uint32_t* home)
	{
		if (villager != 100 && villager != 101)
		{
			return 0;
		}
		*home = 60;
		return 1;
	}
	/// A cart (base:Egyptian_Cart) made as 70; things 70 attachable to villagers 100 and 101, others not
	static int MakeObject(void* /*context*/, const char* name, int64_t /*x*/, int64_t /*z*/, int64_t /*angle*/, uint32_t* thing)
	{
		if (std::string_view(name) != "base:Egyptian_Cart")
		{
			return k_ModSdkNoVariant;
		}
		*thing = 70;
		return k_ModSdkMade;
	}
	static int Attach(void* context, const char* modId, uint32_t thing, uint32_t living, int64_t across, int64_t ahead)
	{
		if (thing != 70 || (living != 100 && living != 101))
		{
			return thing == 99 ? k_ModSdkThingGone : k_ModSdkNotAttachable;
		}
		static_cast<FakeGame*>(context)->info.push_back(std::string("attach|") + modId + "|" + std::to_string(living) + "|" +
		                                                std::to_string(across) + "|" + std::to_string(ahead));
		return k_ModSdkSent;
	}
	static int Detach(void* /*context*/, uint32_t thing) { return thing == 70 ? k_ModSdkSent : k_ModSdkNotSent; }
	/// The game's language the mods' sdk.text reads
	static const char* Language(void* context) { return static_cast<FakeGame*>(context)->language.c_str(); }
	std::string language {"en"};
	/// The land a mod reads (sdk.world.read): a meadow at x below 0, nothing else; fresh water 4 m off, given only to a
	/// read asking within 4 m or more
	static int ReadAt(void* /*context*/, int64_t x, int64_t /*z*/, int64_t freshWaterReach, ModSdkReading* reading)
	{
		if (x >= 0)
		{
			return 0;
		}
		*reading = ModSdkReading {.biome = 6,
		                          .material = 18,
		                          .flags = (7U << k_ModSdkAmbientShift) | k_ModSdkGroundCoast,
		                          .slope = 12500,
		                          .altitude = 30000,
		                          .freshWater = freshWaterReach >= 4000 ? 4000 : k_ModSdkFarFromWater,
		                          .green = 800,
		                          .brown = 100,
		                          .light = 450,
		                          .sand = 0,
		                          .dark = 50,
		                          .nearWhite = 0,
		                          .figure = 250,
		                          // the search a read asking for its fresh water made
		                          .waterSquares = freshWaterReach > 0 ? 441U : 0U,
		                          .waterPieces = freshWaterReach > 0 ? 52U : 0U};
		return 1;
	}
	/// The habitat a mod reads (sdk.habitat.at): one texel's values at x below 0, nothing else
	static int HabitatAt(void* /*context*/, int64_t x, int64_t /*z*/, ModSdkHabitat* habitat)
	{
		if (x >= 0)
		{
			return 0;
		}
		*habitat = ModSdkHabitat {.built = 8000,
		                          .sand = 0,
		                          .fertility = 702,
		                          .slope = 12500,
		                          .freshWater = 3750,
		                          .sea = 63750,
		                          .path = 1250,
		                          .pathStrength = 1000,
		                          .vegetation = 1000,
		                          .sparse = 63750};
		return 1;
	}
	static void SetInfo(void* context, const char* modId, uint32_t thing, const char* lines)
	{
		static_cast<FakeGame*>(context)->info.push_back(std::string(modId) + "|" + std::to_string(thing) + "|" + lines);
	}
	static int64_t Room(uint32_t town, int64_t held) { return town == 8 ? 30 - held : 1000000; }
	static int ChangeStores(void* context, uint32_t town, int resource, int64_t amount, int64_t* changed)
	{
		auto& stores = static_cast<FakeGame*>(context)->stores;
		const auto found = stores.find(town);
		if (found == stores.end())
		{
			return 0;
		}
		auto& held = found->second.at(static_cast<size_t>(resource));
		*changed = amount > 0 ? std::min(amount, Room(town, held)) : -std::min(-amount, held);
		held += *changed;
		return 1;
	}
	static int MoveStores(void* context, uint32_t from, uint32_t to, int resource, uint32_t amount, uint32_t* moved)
	{
		auto& stores = static_cast<FakeGame*>(context)->stores;
		if (from == to || !stores.contains(from) || !stores.contains(to))
		{
			return 0;
		}
		auto& source = stores.at(from).at(static_cast<size_t>(resource));
		auto& target = stores.at(to).at(static_cast<size_t>(resource));
		const auto given = std::min({static_cast<int64_t>(amount), source, Room(to, target)});
		source -= given;
		target += given;
		*moved = static_cast<uint32_t>(given);
		return 1;
	}
	std::vector<std::string> flocks;
	std::vector<std::string> joined;
	uint32_t next {50};

	/// Whether a line was logged that holds the text
	[[nodiscard]] bool Logged(std::string_view text) const
	{
		return std::ranges::any_of(lines, [text](const std::string& line) { return line.find(text) != std::string::npos; });
	}
	/// How many lines were logged that hold the text
	[[nodiscard]] size_t CountLogged(std::string_view text) const
	{
		return static_cast<size_t>(
		    std::ranges::count_if(lines, [text](const std::string& line) { return line.find(text) != std::string::npos; }));
	}
};

class ModScriptsTest: public ::testing::Test
{
protected:
	void SetUp() override
	{
		const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
		_folder = openblack::test::UniqueTempPath(std::string("openblack_mod_scripts_") + test->name());
		std::filesystem::remove_all(_folder);
		std::filesystem::create_directories(_folder);
		Write("version.txt", std::to_string(k_ModLoaderVersion));
		_host = _game.Host();
	}
	void TearDown() override
	{
		ModLoader_StopScripts(_scripts);
		std::filesystem::remove_all(_folder);
	}

	/// A file of the mods folder
	void Write(const std::filesystem::path& file, std::string_view text) const
	{
		std::filesystem::create_directories((_folder / file).parent_path());
		std::ofstream out(_folder / file, std::ios::binary);
		out << text;
	}

	/// The mod.txt of a mod of that id, with the lines given after its id, name and api
	void WriteManifest(const std::string& id, std::string_view lines, int api = k_ModSdkApiLevel) const
	{
		Write(id + "/mod.txt", "id: " + id + "\nname: " + id + "\napi: " + std::to_string(api) + "\n" + std::string(lines));
	}

	/// A switched-on mod of that id with its mod.txt, its control.lua and, when given, its data.lua
	void WriteMod(const std::string& id, std::string_view control, int api = k_ModSdkApiLevel, std::string_view data = {})
	{
		WriteManifest(id, {}, api);
		Write(id + "/control.lua", control);
		if (!data.empty())
		{
			Write(id + "/data.lua", data);
		}
		_enabled += id + "\n";
		Write("enabled.txt", _enabled);
	}

	int Start()
	{
		_scripts = ModLoader_StartScripts(_folder.string().c_str(), &_host);
		return ModLoader_ScriptModCount(_scripts);
	}

	std::filesystem::path _folder;
	std::string _enabled;
	FakeGame _game;
	ModSdkHost _host {};
	ModLoaderScripts* _scripts {nullptr};

	/// A mod's cost-limit stop (EachModStop) and its record's whole number `n` after its first turn, the mods' scripts
	/// started afresh and stopped again (each run from the same state)
	struct StopRun
	{
		int reason {0};
		uint32_t turn {0};
		int64_t n {0};
	};
	StopRun RunUntilStopped()
	{
		ModLoader_StopScripts(_scripts);
		_scripts = nullptr;
		EXPECT_EQ(Start(), 1);
		ModLoader_RunTurn(_scripts, 1);
		StopRun run;
		ModLoader_EachModStop(
		    _scripts,
		    [](const char* /*mod*/, int reason, uint32_t turn, int /*lookOnly*/, void* context) {
			    auto& seen = *static_cast<StopRun*>(context);
			    seen.reason = reason;
			    seen.turn = turn;
		    },
		    &run);
		ModLoader_SaveRecords(
		    _scripts,
		    [](const char* /*mod*/, const char* key, int /*kind*/, int64_t number, const char* /*text*/, void* context) {
			    if (std::string_view(key) == "n")
			    {
				    static_cast<StopRun*>(context)->n = number;
			    }
		    },
		    &run);
		return run;
	}
};
} // namespace

TEST_F(ModScriptsTest, AModsMainRunsOnceAndItsTurnHookEachTurn)
{
	WriteMod("counter", "local turns = 0\n"
	                    "print('loaded', sdk.id, sdk.api)\n"
	                    "sdk.on.turn(function(turn) turns = turns + 1; print('turn', turn, turns, sdk.turn()) end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("counter: loaded\tcounter\t1"));
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 7), 1);
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 8), 1);
	EXPECT_TRUE(_game.Logged("counter: turn\t7\t1\t7"));
	EXPECT_TRUE(_game.Logged("counter: turn\t8\t2\t8"));
}

TEST_F(ModScriptsTest, NoScriptsRunWithoutAReadFolderOrASwitchedOnModWithScripts)
{
	WriteManifest("off", {});
	Write("off/control.lua", "print('should not run')\n");
	WriteManifest("data_only", {});
	Write("data_only/replace/Data/Text.txt", "text");
	Write("enabled.txt", "data_only\n");
	EXPECT_EQ(Start(), 0);
	EXPECT_FALSE(_game.Logged("should not run"));
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 1), 0);
	std::filesystem::remove(_folder / "version.txt");
	EXPECT_EQ(ModLoader_StartScripts(_folder.string().c_str(), &_host), nullptr);
	EXPECT_EQ(ModLoader_StartScripts(_folder.string().c_str(), nullptr), nullptr);
}

TEST_F(ModScriptsTest, AModOfAnotherApiLevelIsRefused)
{
	WriteMod("later", "print('should not run')\n", k_ModSdkApiLevel + 1);
	EXPECT_EQ(Start(), 0);
	EXPECT_TRUE(_game.Logged("later: refused: its scripts are written for the SDK's API level 2"));
	// one line for it: PlanOf's refusal is logged once, with the mod's id first (ModLoader.cpp's refused loop)
	EXPECT_EQ(_game.CountLogged("later: refused"), 1u);
	EXPECT_FALSE(_game.Logged("should not run"));
}

// two mods each loading after the other are a cycle: each is refused, said once on a line of its own with its id
// first, and a mod outside the cycle still runs
TEST_F(ModScriptsTest, EachModOfALoadOrderCycleIsRefusedWithOneLine)
{
	WriteManifest("soft_a", "load_after: soft_b\n");
	Write("soft_a/control.lua", "print('a should not run')\n");
	WriteManifest("soft_b", "load_after: soft_a\n");
	Write("soft_b/control.lua", "print('b should not run')\n");
	_enabled += "soft_a\nsoft_b\n";
	Write("enabled.txt", _enabled);
	WriteMod("free", "print('free runs')\n");
	// (the free mod alone starts: the two of the cycle are refused before their scripts)
	EXPECT_EQ(Start(), 1);
	// (the cycle's members named in the plan's order, as ModLoadOrder.EveryModOfACycleIsRefusedAndTheModsRequiringThem
	// gives them: "it is in a cycle of requires and load order: soft_a, soft_b")
	EXPECT_EQ(_game.CountLogged("soft_a: refused: it is in a cycle of requires and load order: soft_a, soft_b"), 1u);
	EXPECT_EQ(_game.CountLogged("soft_b: refused: it is in a cycle of requires and load order: soft_a, soft_b"), 1u);
	// (and no other line refuses either)
	EXPECT_EQ(_game.CountLogged("soft_a: refused"), 1u);
	EXPECT_EQ(_game.CountLogged("soft_b: refused"), 1u);
	EXPECT_FALSE(_game.Logged("should not run"));
	EXPECT_TRUE(_game.Logged("free: free runs"));
}

TEST_F(ModScriptsTest, TheSandboxLeavesOutFilesTheClockTheSystemAndTheMachinesMathematics)
{
	WriteMod("sandbox",
	         "for _, name in ipairs({'io', 'os', 'debug', 'package', 'load', 'loadfile', 'dofile', 'collectgarbage'}) do\n"
	         "  print(name, _G[name] == nil)\n"
	         "end\n"
	         "print('dump', string.dump == nil)\n"
	         "for _, name in ipairs({'random', 'randomseed', 'sin', 'cos', 'tan', 'asin', 'acos', 'atan', 'exp', 'log'}) do\n"
	         "  print('math.' .. name, math[name] == nil)\n"
	         "end\n"
	         "print('kept', math.sqrt(16), math.floor(2.5), math.fmod(7, 3), 7 % 3, 7 // 2)\n");
	EXPECT_EQ(Start(), 1);
	for (const auto* name :
	     {"io", "os", "debug", "package", "load", "loadfile", "dofile", "collectgarbage", "dump", "math.random",
	      "math.randomseed", "math.sin", "math.cos", "math.tan", "math.asin", "math.acos", "math.atan", "math.exp", "math.log"})
	{
		EXPECT_TRUE(_game.Logged(std::string("sandbox: ") + name + "\ttrue")) << name;
	}
	EXPECT_TRUE(_game.Logged("sandbox: kept\t4.0\t2\t1\t1\t3"));
}

TEST_F(ModScriptsTest, PairsAndNextWalkATableInItsKeysOrder)
{
	WriteMod("order", "local t = {zeta = 1, alpha = 2, [10] = 3, [2] = 4, [1.5] = 5, beta = 6}\n"
	                  "local keys = {}\n"
	                  "for key in pairs(t) do keys[#keys + 1] = tostring(key) end\n"
	                  "print(table.concat(keys, ','))\n"
	                  "local walked, key = {}, next(t)\n"
	                  "while key ~= nil do walked[#walked + 1] = tostring(key); key = next(t, key) end\n"
	                  "print(table.concat(walked, ','))\n"
	                  "print(pcall(pairs, {[{}] = 1}))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("order: 1.5,2,10,alpha,beta,zeta"));
	EXPECT_EQ(
	    std::ranges::count_if(_game.lines, [](const std::string& line) { return line == "order: 1.5,2,10,alpha,beta,zeta"; }),
	    2);
	EXPECT_TRUE(_game.Logged("order: false\t"));
	EXPECT_TRUE(_game.Logged("key of type table"));
}

TEST_F(ModScriptsTest, NoAddressShowsAndNoFinalizerOrWeakTableIsMade)
{
	WriteMod("addresses", "print(tostring({}), tostring(print), {})\n"
	                      "print(tostring(setmetatable({}, {__name = 'Named'})))\n"
	                      "print(pcall(string.format, '%p', {}))\n"
	                      "print(string.format('%d %s', 3, 'x'))\n"
	                      "print(pcall(setmetatable, {}, {__gc = function() end}))\n"
	                      "print(pcall(setmetatable, {}, {__mode = 'k'}))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("addresses: table\tfunction\ttable"));
	EXPECT_TRUE(_game.Logged("addresses: Named"));
	EXPECT_TRUE(_game.Logged("would show an address"));
	EXPECT_TRUE(_game.Logged("addresses: 3 x"));
	EXPECT_TRUE(_game.Logged("__gc is left out of the sandbox"));
	EXPECT_TRUE(_game.Logged("__mode is left out of the sandbox"));
}

TEST_F(ModScriptsTest, AScriptUsingThePowerOperatorIsRefusedWithItsLine)
{
	WriteMod("power", "local a = 2\nlocal b = a ^ 2\nprint('should not run')\n");
	EXPECT_EQ(Start(), 0);
	EXPECT_TRUE(_game.Logged("power: refused: control.lua:2 uses the ^ operator"));
	EXPECT_FALSE(_game.Logged("should not run"));
}

TEST_F(ModScriptsTest, AModRequiresOnlyItsOwnModulesWhileItLoads)
{
	WriteMod("modules", "local util = require('econ.util')\n"
	                    "print('util', util.twice(21), require('econ.util') == util)\n"
	                    "print(pcall(require, '../outside'))\n"
	                    "print(pcall(require, 'missing'))\n"
	                    "sdk.on.turn(function() print(pcall(require, 'late')) end)\n");
	Write("modules/scripts/econ/util.lua", "return { twice = function(n) return n * 2 end }\n");
	Write("modules/scripts/late.lua", "return 1\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("modules: util\t42\ttrue"));
	EXPECT_TRUE(_game.Logged("is not a module's name"));
	EXPECT_TRUE(_game.Logged("modules:scripts/missing.lua cannot be read"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("a module is first required while the mod loads (late)"));
}

TEST_F(ModScriptsTest, TheGamesRandomNumbersAreDrawnOnlyInTheTurn)
{
	WriteMod("dice", "print(pcall(sdk.random.game, 6))\n"
	                 "print('local', sdk.random.local_stream(6))\n"
	                 "sdk.on.turn(function() print('drawn', sdk.random.game(6), sdk.random.game(0)) end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("drawn only in the turn"));
	EXPECT_TRUE(_game.Logged("dice: local\t0"));
	EXPECT_TRUE(_game.gameDraws.empty());
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("dice: drawn\t5\t0"));
	EXPECT_EQ(_game.gameDraws, (std::vector<uint32_t> {6, 0}));
}

// a hook that runs out of its call's instructions stops its whole mod (its other hooks with it), and the other mods go
// on; a hook that fails on its own stops alone, a warning
TEST_F(ModScriptsTest, AHookThatRunsOutOfInstructionsStopsItsModAndTheOthersGoOn)
{
	WriteMod("busy", "sdk.on.turn(function() while true do end end)\n"
	                 "sdk.on.turn(function(turn) print('still', turn) end)\n");
	WriteMod("other", "sdk.on.turn(function() error('on purpose') end)\n"
	                  "sdk.on.turn(function(turn) print('other', turn) end)\n");
	EXPECT_EQ(Start(), 2);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("busy: error: the instruction budget of one call is spent"));
	EXPECT_TRUE(_game.Logged("busy: error: stopped for the rest of the game (turn 1)"));
	EXPECT_FALSE(_game.Logged("busy: still"));
	EXPECT_TRUE(_game.Logged("other: warning: other:control.lua:1: on purpose"));
	EXPECT_TRUE(_game.Logged("other: warning: its turn hook 1 is stopped for the rest of the game"));
	EXPECT_TRUE(_game.Logged("other: other\t1"));
	ModLoader_RunTurn(_scripts, 2);
	EXPECT_FALSE(_game.Logged("busy: still"));
	EXPECT_TRUE(_game.Logged("other: other\t2"));
}

// a hook that fails on its own (no budget, no memory) stops alone, a warning (the Mods tab's ⚠️), the mod's other
// hooks running on
TEST_F(ModScriptsTest, AHookThatFailsOnItsOwnStopsAloneWithAWarning)
{
	WriteMod("other", "sdk.on.turn(function() error('on purpose') end)\n"
	                  "sdk.on.turn(function(turn) print('other', turn) end)\n");
	EXPECT_EQ(Start(), 1);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("other: warning: other:control.lua:1: on purpose"));
	EXPECT_TRUE(_game.Logged("other: warning: its turn hook 1 is stopped for the rest of the game"));
	EXPECT_TRUE(_game.Logged("other: other\t1"));
	EXPECT_EQ(ModLoader_EachModStop(_scripts, nullptr, nullptr), 0);
	ModLoader_RunTurn(_scripts, 2);
	EXPECT_TRUE(_game.Logged("other: other\t2"));
}

TEST_F(ModScriptsTest, AModPastItsMemoryCapIsRefusedAndAHookPastItFails)
{
	// string.rep's own cap is below the memory cap: the memory runs out over a hundred strings of a million bytes
	WriteMod("greedy", "local s = string.rep('x', 1000000) local t = {} for i = 1, 100 do t[i] = s .. i end\n");
	WriteMod("later_greedy", "sdk.on.turn(function()\n"
	                         "  local s = string.rep('x', 1000000) local t = {} for i = 1, 100 do t[i] = s .. i end\n"
	                         "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("greedy: error: not enough memory"));
	EXPECT_TRUE(_game.Logged("greedy: refused"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("later_greedy: error: not enough memory"));
	EXPECT_TRUE(_game.Logged("later_greedy: error: stopped for the rest of the game (turn 1): its Lua ran past its memory"));
}

TEST_F(ModScriptsTest, AModsErrorInMainRefusesItAndTheOtherModsLoad)
{
	WriteMod("broken", "error('on purpose')\n");
	WriteMod("fine", "print('fine')\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("broken: error: broken:control.lua:1: on purpose"));
	EXPECT_TRUE(_game.Logged("fine: fine"));
}

TEST_F(ModScriptsTest, AMeshIsReplacedByItsBaseIdInTheDataStage)
{
	WriteMod("looks",
	         "print(pcall(sdk.define.replace_mesh, 'TreeOak', 'assets/late'))\n"
	         "sdk.on.turn(function() print(pcall(sdk.define.replace_mesh, 'TreeOak', 'assets/oak')) end)\n",
	         k_ModSdkApiLevel,
	         "sdk.define.replace_mesh('BuildingCeltic1', 'assets/BuildingCeltic1')\n"
	         "sdk.define.replace_mesh('base:TreeOak', 'assets/oak')\n"
	         "print(pcall(sdk.define.replace_mesh, 'NoSuchMesh', 'assets/x'))\n"
	         "print(pcall(sdk.define.replace_mesh, 'TreeOak', 'scripts/oak'))\n"
	         "print(pcall(sdk.on.turn, function() end))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(_game.replacements, (std::vector<std::string> {"looks|BuildingCeltic1|looks:assets/BuildingCeltic1",
	                                                         "looks|TreeOak|looks:assets/oak"}));
	EXPECT_TRUE(_game.Logged("the original has no mesh named NoSuchMesh"));
	EXPECT_TRUE(_game.Logged("is not one of the mod's models"));
	EXPECT_TRUE(_game.Logged("hooks are registered only in the control stage (control.lua)"));
	EXPECT_TRUE(_game.Logged("definitions are made only in the data stage (data.lua)"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.replacements.size(), 2u);
}

TEST_F(ModScriptsTest, AModKeepsComponentsOfWholeNumbersOnThingsInTheTurn)
{
	_game.towns = {11, 12};
	WriteMod("houses",
	         "print(pcall(sdk.state.get, 11, 'house', 'level'))\n"
	         "sdk.on.turn(function(turn)\n"
	         "  for _, town in ipairs(sdk.world.towns()) do sdk.state.set(town, 'house', 'meals', turn) end\n"
	         "  sdk.state.set(12, 'house', 'level', true)\n"
	         "  print('read', sdk.state.get(11, 'house', 'meals'), sdk.state.get(11, 'house', 'level'),\n"
	         "        sdk.state.get(12, 'house', 'level'), sdk.state.get(13, 'house', 'level'))\n"
	         "  print('gone', sdk.state.set(99, 'house', 'level', 1), sdk.state.remove(12, 'house'),\n"
	         "        sdk.state.get(12, 'house', 'meals'))\n"
	         "  print(pcall(sdk.state.get, 11, 'barn', 'level'))\n"
	         "  print(pcall(sdk.state.get, 11, 'house', 'roof'))\n"
	         "end)\n",
	         k_ModSdkApiLevel,
	         "sdk.define.component('house', {'level', 'meals'})\n"
	         "print(pcall(sdk.define.component, 'house', {'again'}))\n"
	         "print(pcall(sdk.define.component, 'Bad', {'x'}))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("house is declared twice"));
	EXPECT_TRUE(_game.Logged("\"Bad\" is not a name"));
	EXPECT_TRUE(_game.Logged("things are read and changed only in the turn"));
	std::vector<std::string> declared;
	EXPECT_EQ(ModLoader_EachComponent(
	              _scripts,
	              [](uint32_t index, const char* id, const char* fields, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(std::to_string(index) + "|" + id + "|" +
		                                                                         fields);
	              },
	              &declared),
	          1);
	EXPECT_EQ(declared, (std::vector<std::string> {"0|houses:house|level meals"}));
	ModLoader_RunTurn(_scripts, 5);
	EXPECT_TRUE(_game.Logged("houses: read\t5\t0\t1\tnil"));
	EXPECT_TRUE(_game.Logged("houses: gone\tfalse\ttrue\tnil"));
	EXPECT_TRUE(_game.Logged("the mod declared no component barn"));
	EXPECT_TRUE(_game.Logged("house has no field roof"));
	EXPECT_EQ(_game.components.at({11, 0}), (std::vector<int64_t> {0, 5}));
	EXPECT_FALSE(_game.components.contains({12, 0}));
}

TEST_F(ModScriptsTest, AModsRecordIsSavedInKeyOrderAndPutBackOnALoad)
{
	WriteMod("clock", "sdk.state.record.day = 3\n"
	                  "sdk.state.record.name = 'Eden'\n"
	                  "sdk.state.record.on = true\n"
	                  "sdk.state.record.half = 0.5\n"
	                  "sdk.state.record[7] = 'not a name'\n"
	                  "local record = sdk.state.record\n"
	                  "sdk.on.turn(function() print('record', record.day, record.name, record.on, record.half) end)\n");
	EXPECT_EQ(Start(), 1);
	std::vector<std::string> saved;
	const auto keep = [](const char* modId, const char* key, int kind, int64_t number, const char* text, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + key + "|" + std::to_string(kind) +
		                                                           "|" + std::to_string(number) + "|" + text);
	};
	EXPECT_EQ(ModLoader_SaveRecords(_scripts, keep, &saved), 3);
	EXPECT_EQ(saved, (std::vector<std::string> {"clock|day|0|3|", "clock|name|2|0|Eden", "clock|on|1|1|"}));
	EXPECT_TRUE(_game.Logged("its record's half is a number, not a whole number"));
	EXPECT_TRUE(_game.Logged("its record has a key that is not a name"));
	ModLoader_ClearRecords(_scripts);
	EXPECT_EQ(ModLoader_LoadRecord(_scripts, "clock", "day", k_ModSdkInteger, 40, ""), 0);
	EXPECT_EQ(ModLoader_LoadRecord(_scripts, "clock", "name", k_ModSdkText, 0, "Land 2"), 0);
	EXPECT_EQ(ModLoader_LoadRecord(_scripts, "nobody", "day", k_ModSdkInteger, 1, ""), 1);
	ModLoader_RunTurn(_scripts, 1);
	// the record the mod kept a reference to is the one put back
	EXPECT_TRUE(_game.Logged("clock: record\t40\tLand 2\tnil\tnil"));
	std::vector<std::string> mods;
	EXPECT_EQ(ModLoader_EachScriptMod(
	              _scripts,
	              [](const char* modId, const char* version, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + version);
	              },
	              &mods),
	          1);
	EXPECT_EQ(mods, (std::vector<std::string> {"clock|"}));
}

TEST_F(ModScriptsTest, EveryModsDataStageRunsBeforeAnyControlStage)
{
	WriteMod("alpha", "print('alpha control')\n", k_ModSdkApiLevel, "print('alpha data')\n");
	WriteMod("beta", "print('beta control')\n", k_ModSdkApiLevel, "print('beta data')\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_EQ(_game.lines, (std::vector<std::string> {"alpha: alpha data", "beta: beta data", "alpha: alpha control",
	                                                  "beta: beta control"}));
}

TEST_F(ModScriptsTest, AnNthTurnHookRunsOnTheTurnsItsNumberDivides)
{
	WriteMod("clock", "sdk.on.nth_turn(3, function(turn) print('every third', turn) end)\n"
	                  "print(pcall(sdk.on.nth_turn, 0, function() end))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("a whole number of turns from 1 is needed"));
	for (uint32_t turn = 1; turn <= 7; ++turn)
	{
		ModLoader_RunTurn(_scripts, turn);
	}
	EXPECT_TRUE(_game.Logged("clock: every third\t3"));
	EXPECT_TRUE(_game.Logged("clock: every third\t6"));
	EXPECT_FALSE(_game.Logged("clock: every third\t4"));
}

TEST_F(ModScriptsTest, APcallCannotCatchTheBudgetsErrorToRunOn)
{
	WriteMod("stubborn", "sdk.on.turn(function() while true do pcall(function() end) end end)\n"
	                     "sdk.on.turn(function(turn) print('still', turn) end)\n");
	WriteMod("resumer", "sdk.on.turn(function() local co = coroutine.create(function() while true do end end)\n"
	                    "  while true do coroutine.resume(co) end end)\n"
	                    "sdk.on.turn(function(turn) print('still', turn) end)\n");
	EXPECT_EQ(Start(), 2);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("stubborn: error: stopped for the rest of the game (turn 1)"));
	EXPECT_TRUE(_game.Logged("resumer: error: stopped for the rest of the game (turn 1)"));
	EXPECT_FALSE(_game.Logged("stubborn: still"));
	EXPECT_FALSE(_game.Logged("resumer: still"));
	EXPECT_EQ(ModLoader_EachModStop(_scripts, nullptr, nullptr), 2);
}

TEST_F(ModScriptsTest, StringFormatShowsNoAddressForATable)
{
	WriteMod("format", "print(string.format('%s|%s|%s', {}, print, coroutine.create(print)))\n"
	                   "print(string.format('%s', setmetatable({}, {__tostring = function() return 'mine' end})))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("format: table|function|thread"));
	EXPECT_TRUE(_game.Logged("format: mine"));
}

TEST_F(ModScriptsTest, TheLibrarysUncountedFunctionsHaveTheirLimits)
{
	WriteMod("big", "print(pcall(string.rep, 'x', 5 * 1024 * 1024))\n"
	                "print(#string.rep('ab', 10, ','))\n"
	                "local long = string.rep('a', 70000)\n"
	                "print(pcall(string.find, long, 'a'))\n"
	                "print(pcall(string.match, 'abc', string.rep('.', 200)))\n"
	                "print(string.gsub('hello', 'l', 'L'))\n"
	                "local many = {} for i = 1, 100001 do many[i] = i end\n"
	                "print(pcall(table.sort, many))\n"
	                "local few = {3, 1, 2} table.sort(few) print(table.concat(few, ','))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("string.rep: the result would be longer than"));
	EXPECT_TRUE(_game.Logged("big: 29"));
	EXPECT_TRUE(_game.Logged("string patterns take a text of at most 65536 bytes"));
	EXPECT_TRUE(_game.Logged("string patterns are at most 128 bytes long"));
	EXPECT_TRUE(_game.Logged("big: heLLo\t2"));
	EXPECT_TRUE(_game.Logged("table.sort sorts at most 100000 items"));
	EXPECT_TRUE(_game.Logged("big: 1,2,3"));
}

TEST_F(ModScriptsTest, AModsSettingsAreTheListItsSettingsFileReturns)
{
	WriteMod("grass", "print('read', sdk.settings.get('distance'), sdk.settings.get('herds'), sdk.settings.get('density'))\n"
	                  "sdk.on.turn(function() print('now', sdk.settings.get('distance'), sdk.settings.get('density')) end)\n");
	Write("grass/settings.lua",
	      "return {\n"
	      "  { id = 'distance', type = 'slider', min = 50, max = 400, step = 10, default = 200, label = 'Distance' },\n"
	      "  { id = 'herds', type = 'toggle', default = true, affects = 'play' },\n"
	      "  { id = 'density', type = 'choice', values = { 'low', 'normal', 'high' }, default = 'normal', hidden = true },\n"
	      "}\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("grass: read\t200\ttrue\tnormal"));
	std::vector<std::string> settings;
	EXPECT_EQ(
	    ModLoader_EachSetting(
	        _scripts,
	        [](const char* modId, const char* name, const char* label, int kind, int64_t least, int64_t most, int64_t step,
	           const char* choices, int64_t defaultValue, int64_t value, int play, int hidden, void* context) {
		        static_cast<std::vector<std::string>*>(context)->push_back(
		            std::string(modId) + "|" + name + "|" + label + "|" + std::to_string(kind) + "|" + std::to_string(least) +
		            "|" + std::to_string(most) + "|" + std::to_string(step) + "|" + choices + "|" +
		            std::to_string(defaultValue) + "|" + std::to_string(value) + "|" + std::to_string(play) + "|" +
		            std::to_string(hidden));
	        },
	        &settings),
	    3);
	EXPECT_EQ(settings, (std::vector<std::string> {"grass|distance|Distance|1|50|400|10||200|200|0|0",
	                                               "grass|herds|herds|0|0|1|1||1|1|1|0",
	                                               "grass|density|density|2|0|2|1|low\nnormal\nhigh|1|1|0|1"}));
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "grass", "distance", 310), 0);
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "grass", "distance", 315), 2);
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "grass", "density", 2), 0);
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "grass", "missing", 1), 1);
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "nobody", "distance", 100), 1);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("grass: now\t310\thigh"));
}

// one wrong entry refuses its mod, with why
TEST_F(ModScriptsTest, AModWithAWrongSettingIsRefused)
{
	const std::vector<std::pair<std::string, std::string>> wrong {
	    {"odd", "{ id = 'odd', type = 'slider', min = 0, max = 10, step = 3, default = 5 }"},
	    {"typo", "{ id = 'typo', type = 'toggle', defualt = true }"},
	    {"kind", "{ id = 'herds', type = 'toggle', default = true, kind = 'play' }"},
	    {"twice", "{ id = 'distance', type = 'toggle', default = true }, { id = 'distance', type = 'toggle', default = true }"},
	    {"no_id", "{ type = 'toggle', default = true }"},
	    {"no_table", "3"},
	    {"heading", "{ id = 'bad', type = 'heading', label = 'Bad', default = 1 }"},
	    {"bad_set", "{ id = 'bad_set', type = 'set', values = { 'a' }, default = { 'b' } }"},
	    {"bad_list", "{ id = 'bad_list', type = 'list', items = { 'a' }, fields = { x = { type = 'list' } } }"},
	    {"no_fields", "{ id = 'no_fields', type = 'list', items = { 'a' } }"},
	    {"odd_items",
	     "{ id = 'odd_items', type = 'list', items = 'trees', fields = { x = { type = 'toggle', default = true } } }"},
	    {"list_typo", "{ id = 'list_typo', type = 'list', items = { 'a' }, feilds = {} }"},
	    {"preview", "{ id = 'bad', type = 'list', items = { 'a' }, preview = 'Not a name', fields = { on = { type = 'toggle', "
	                "default = true } } }"}};
	for (const auto& [id, entries] : wrong)
	{
		WriteMod(id, "print('should not run')\n");
		Write(id + "/settings.lua", "return { " + entries + " }\n");
	}
	Write("returns_number/settings.lua", "return 3\n");
	WriteMod("returns_number", "print('should not run')\n");
	EXPECT_EQ(Start(), 0);
	EXPECT_FALSE(_game.Logged("should not run"));
	EXPECT_TRUE(_game.Logged("setting odd: its default is not one of its values"));
	EXPECT_TRUE(_game.Logged("setting typo: unknown key defualt"));
	EXPECT_TRUE(_game.Logged("setting herds: unknown key kind"));
	EXPECT_TRUE(_game.Logged("setting: distance is declared twice"));
	EXPECT_TRUE(_game.Logged("settings.lua: entry 1 has no id"));
	EXPECT_TRUE(_game.Logged("settings.lua: entry 1 is not a table"));
	EXPECT_TRUE(_game.Logged("returns_number: refused: settings.lua returns the list of the mod's settings, not a number"));
	EXPECT_TRUE(_game.Logged("setting bad: unknown key default"));
	EXPECT_TRUE(_game.Logged("setting bad_set: a set's default must be a list of its values"));
	EXPECT_TRUE(
	    _game.Logged("setting bad_list.x: type must be \"toggle\", \"slider\", \"choice\", \"set\", \"list\" or \"heading\""));
	EXPECT_TRUE(_game.Logged("setting no_fields: a list needs its fields, a table of settings by name"));
	EXPECT_TRUE(_game.Logged("setting odd_items: a list's items must be a list of names"));
	EXPECT_TRUE(_game.Logged("setting list_typo: unknown key feilds"));
	EXPECT_TRUE(_game.Logged("setting bad: a list's preview is a name"));
}

// a list setting is a setting for each of its items and fields, <list>.<item>.<field>; a set's value is its bits
TEST_F(ModScriptsTest, AListSettingHasItsFieldsForEachItemAndASetChoosesManyValues)
{
	WriteMod("plants",
	         "local biomes = sdk.settings.get('kinds.fern.biomes')\n"
	         "print('read', sdk.settings.get('kinds.fern.on'), sdk.settings.get('kinds.grass_1.density'), #biomes, biomes[1],"
	         " biomes[2], sdk.settings.get('colours.red.shade'))\n");
	Write("plants/settings.lua",
	      "return {\n"
	      "  { id = 'kinds', type = 'list', items = { 'grass_1', 'fern' }, label = 'Kinds', fields = {\n"
	      "    on = { type = 'toggle', default = true, label = 'On' },\n"
	      "    density = { type = 'slider', min = 0, max = 200, step = 10, default = 100 },\n"
	      "    biomes = { type = 'set', values = { 'meadow', 'forest', 'jungle' }, default = { 'meadow', 'jungle' } } } },\n"
	      "  { id = 'colours', type = 'list', items = { 'red', 'blue' }, fields = {\n"
	      "    shade = { type = 'choice', values = { 'light', 'dark' }, default = 'dark' } } },\n"
	      "}\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("plants: read\ttrue\t100\t2\tmeadow\tjungle\tdark"));
	std::vector<std::string> settings;
	ModLoader_EachSetting(
	    _scripts,
	    [](const char* /*modId*/, const char* name, const char* label, int kind, int64_t least, int64_t most, int64_t step,
	       const char* choices, int64_t defaultValue, int64_t /*value*/, int /*play*/, int /*hidden*/, void* context) {
		    static_cast<std::vector<std::string>*>(context)->push_back(
		        std::string(name) + "|" + label + "|" + std::to_string(kind) + "|" + std::to_string(least) + "|" +
		        std::to_string(most) + "|" + std::to_string(step) + "|" + choices + "|" + std::to_string(defaultValue));
	    },
	    &settings);
	// the lists in their order, each item in its order, its fields by name
	EXPECT_EQ(settings,
	          (std::vector<std::string> {"kinds.grass_1.biomes|biomes|3|0|7|1|meadow\nforest\njungle|5",
	                                     "kinds.grass_1.density|density|1|0|200|10||100", "kinds.grass_1.on|On|0|0|1|1||1",
	                                     "kinds.fern.biomes|biomes|3|0|7|1|meadow\nforest\njungle|5",
	                                     "kinds.fern.density|density|1|0|200|10||100", "kinds.fern.on|On|0|0|1|1||1",
	                                     "colours.red.shade|shade|2|0|1|1|light\ndark|1",
	                                     "colours.blue.shade|shade|2|0|1|1|light\ndark|1"}));
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "plants", "kinds.fern.biomes", 2), 0);
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "plants", "kinds.fern.biomes", 8), 2);
}

TEST_F(ModScriptsTest, AHeadingStartsASectionOfTheSettingsPageAndHasNoValue)
{
	WriteMod("plants", "print(pcall(sdk.settings.get, 'general'))\n");
	Write("plants/settings.lua", "return {\n"
	                             "  { id = 'general', type = 'heading', label = 'General' },\n"
	                             "  { id = 'distance', type = 'slider', min = 0, max = 200, default = 100 },\n"
	                             "}\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.settings.get: general is a heading, with no value"));
	std::vector<std::string> settings;
	EXPECT_EQ(ModLoader_EachSetting(
	              _scripts,
	              [](const char* /*modId*/, const char* name, const char* label, int kind, int64_t /*least*/, int64_t most,
	                 int64_t /*step*/, const char* /*choices*/, int64_t /*defaultValue*/, int64_t value, int /*play*/,
	                 int /*hidden*/, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(
		                  std::string(name) + "|" + label + "|" + std::to_string(kind) + "|" + std::to_string(most) + "|" +
		                  std::to_string(value));
	              },
	              &settings),
	          2);
	EXPECT_EQ(settings, (std::vector<std::string> {"general|General|" + std::to_string(k_ModSdkHeading) + "|0|0",
	                                               "distance|distance|1|200|100"}));
	// a heading takes no value
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "plants", "general", 0), 2);
}

// a list names the preview its page shows of the item picked
TEST_F(ModScriptsTest, AListSettingNamesItsPreview)
{
	WriteMod("plants", "");
	Write("plants/settings.lua",
	      "return {\n"
	      "  { id = 'kinds', type = 'list', items = { 'fern' }, preview = 'plant', fields = {\n"
	      "    on = { type = 'toggle', default = true } } },\n"
	      "  { id = 'colours', type = 'list', items = { 'red' }, fields = { on = { type = 'toggle', default = true } } },\n"
	      "}\n");
	EXPECT_EQ(Start(), 1);
	std::vector<std::string> previews;
	EXPECT_EQ(ModLoader_EachListPreview(
	              _scripts,
	              [](const char* mod, const char* list, const char* preview, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(std::string(mod) + "|" + list + "|" + preview);
	              },
	              &previews),
	          1);
	EXPECT_EQ(previews, (std::vector<std::string> {"plants|kinds|plant"}));
}

// a list shown as an object panel gives each item its group, its picture and the list's switch field
TEST_F(ModScriptsTest, AnObjectPanelsItemsHaveTheirGroupsAndPictures)
{
	WriteMod("plants", "");
	Write("plants/assets/plants/daisy.gif", "GIF89a");
	Write("plants/settings.lua",
	      "return {\n"
	      "  { id = 'kinds', type = 'list', panel = 'objects', items = { 'rye', 'daisy', 'rock' }, preview = 'plant',\n"
	      "    groups = { rye = 'grass', daisy = 'flowers' }, pictures = { daisy = 'assets/plants/daisy.gif' },\n"
	      "    switch = 'on', fields = { on = { type = 'toggle', default = true } } },\n"
	      "  { id = 'colours', type = 'list', items = { 'red' }, fields = { on = { type = 'toggle', default = true } } },\n"
	      "}\n");
	EXPECT_EQ(Start(), 1);
	std::vector<std::string> objects;
	EXPECT_EQ(ModLoader_EachListObject(
	              _scripts,
	              [](const char* mod, const char* list, const char* item, const char* group, const char* picture,
	                 const char* switchField, const char* /*label*/, const char* /*strip*/, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(
		                  std::string(mod) + "|" + list + "|" + item + "|" + group + "|" + picture + "|" + switchField);
	              },
	              &objects),
	          3);
	// in the items' order; the list with no panel gives none
	EXPECT_EQ(objects,
	          (std::vector<std::string> {"plants|kinds|rye|grass||on", "plants|kinds|daisy|flowers|assets/plants/daisy.gif|on",
	                                     "plants|kinds|rock|||on"}));
}

// an object panel's keys on a plain list, a picture not of its assets, a group not a name or a switch not a toggle
// field refuse the mod
TEST_F(ModScriptsTest, AnObjectPanelOfWrongKeysRefusesItsMod)
{
	const std::vector<std::pair<std::string, std::string>> wrong = {
	    {"plain", "{ id = 'k', type = 'list', items = { 'a' }, groups = { a = 'g' }, fields = { on = { type = 'toggle', "
	              "default = true } } }"},
	    {"far", "{ id = 'k', type = 'list', panel = 'objects', items = { 'a' }, pictures = { a = '../x.png' }, fields = { "
	            "on = { type = 'toggle', default = true } } }"},
	    {"odd_group", "{ id = 'k', type = 'list', panel = 'objects', items = { 'a' }, groups = { a = 'Big Group' }, "
	                  "fields = { on = { type = 'toggle', default = true } } }"},
	    {"slid", "{ id = 'k', type = 'list', panel = 'objects', items = { 'a' }, switch = 'size', fields = { size = { "
	             "type = 'slider', min = 0, max = 2, default = 1 } } }"},
	    {"shape", "{ id = 'k', type = 'list', panel = 'grid', items = { 'a' }, fields = { on = { type = 'toggle', "
	              "default = true } } }"},
	};
	for (const auto& [id, entries] : wrong)
	{
		WriteMod(id, "print('should not run')\n");
		Write(id + "/settings.lua", "return { " + entries + " }\n");
	}
	EXPECT_EQ(Start(), 0);
	EXPECT_FALSE(_game.Logged("should not run"));
	EXPECT_TRUE(_game.Logged("setting k: groups is a table by item, on an object panel's list"));
	EXPECT_TRUE(_game.Logged("setting k: item a's picture is a .png or .gif of the mod's assets/ (../x.png)"));
	EXPECT_TRUE(_game.Logged("setting k: item a's group is a name (lower case letters, digits and _)"));
	EXPECT_TRUE(_game.Logged("setting k: a list's switch is one of its toggle fields, on an object panel"));
	EXPECT_TRUE(_game.Logged("setting k: a list's panel is \"objects\""));
}

// a preset's values each set other settings, as their own forms, by the settings' names in each value's order
TEST_F(ModScriptsTest, APresetsValuesSetTheModsOtherSettings)
{
	WriteMod("plants", "");
	Write("plants/settings.lua",
	      "return {\n"
	      "  { id = 'preset', type = 'choice', values = { 'low', 'mid', 'lush' }, default = 'mid', presets = {\n"
	      "    lush = { wind = true, density = 150, shape = 'cross', biomes = { 'forest', 'meadow' } },\n"
	      "    low = { density = 50, wind = false } } },\n"
	      "  { id = 'density', type = 'slider', min = 0, max = 200, step = 10, default = 100 },\n"
	      "  { id = 'wind', type = 'toggle', default = true },\n"
	      "  { id = 'shape', type = 'choice', values = { 'plane', 'cross' }, default = 'plane' },\n"
	      "  { id = 'biomes', type = 'set', values = { 'meadow', 'forest', 'jungle' }, default = { 'meadow' } },\n"
	      "}\n");
	EXPECT_EQ(Start(), 1);
	std::vector<std::string> given;
	EXPECT_EQ(ModLoader_EachPresetValue(
	              _scripts,
	              [](const char* mod, const char* preset, int64_t choice, const char* setting, int64_t value, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(std::string(mod) + "|" + preset + "|" +
		                                                                         std::to_string(choice) + "|" + setting + "|" +
		                                                                         std::to_string(value));
	              },
	              &given),
	          6);
	EXPECT_EQ(given,
	          (std::vector<std::string> {"plants|preset|0|density|50", "plants|preset|0|wind|0", "plants|preset|2|biomes|3",
	                                     "plants|preset|2|density|150", "plants|preset|2|shape|1", "plants|preset|2|wind|1"}));
}

// a preset that names no setting of the mod, gives a value not of its form, or sets a preset or itself refuses the mod
TEST_F(ModScriptsTest, APresetOfNoSettingOrValueRefusesItsMod)
{
	const std::vector<std::pair<std::string, std::string>> wrong = {
	    {"no_such", "{ id = 'p', type = 'choice', values = { 'a' }, default = 'a', presets = { a = { nope = 1 } } }"},
	    {"off_step", "{ id = 'p', type = 'choice', values = { 'a' }, default = 'a', presets = { a = { d = 15 } } },"
	                 "{ id = 'd', type = 'slider', min = 0, max = 100, step = 10, default = 0 }"},
	    {"not_value", "{ id = 'p', type = 'choice', values = { 'a' }, default = 'a', presets = { b = { d = 10 } } },"
	                  "{ id = 'd', type = 'slider', min = 0, max = 100, step = 10, default = 0 }"},
	    {"on_slider", "{ id = 'p', type = 'slider', min = 0, max = 1, default = 0, presets = { } }"},
	    {"itself", "{ id = 'p', type = 'choice', values = { 'a', 'b' }, default = 'a', presets = { a = { p = 'b' } } }"},
	};
	for (const auto& [id, entries] : wrong)
	{
		WriteMod(id, "print('should not run')\n");
		Write(id + "/settings.lua", "return { " + entries + " }\n");
	}
	EXPECT_EQ(Start(), 0);
	EXPECT_FALSE(_game.Logged("should not run"));
	EXPECT_TRUE(_game.Logged("setting p: preset a sets nope, which is no setting it may set (a toggle, slider, choice or "
	                         "set of the mod's, not a preset)"));
	EXPECT_TRUE(_game.Logged("setting p: preset a sets d, a slider: a whole number of its range and step"));
	EXPECT_TRUE(_game.Logged("setting p: a preset must be one of its values"));
	EXPECT_TRUE(_game.Logged("setting p: presets are a table, on a choice"));
	EXPECT_TRUE(_game.Logged("setting p: preset a sets p, which is no setting it may set (a toggle, slider, choice or set "
	                         "of the mod's, not a preset)"));
}

// the host times each mod's scripts and reads its Lua memory; the mods' Lua is given no clock
TEST_F(ModScriptsTest, EachModsScriptsCostIsMeasuredByTheHost)
{
	WriteMod("busy", "sdk.on.turn(function() local x = 0 for i = 1, 1000 do x = x + i end end)\n"
	                 "print('clock', os == nil, type(sdk.clock), type(sdk.time))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("busy: clock\ttrue\tnil\tnil"));
	for (uint32_t turn = 1; turn <= 3; ++turn)
	{
		ModLoader_RunTurn(_scripts, turn);
	}
	struct Seen
	{
		std::string mod;
		double average {0.0};
		double most {0.0};
		double memory {0.0};
	};
	std::vector<Seen> seen;
	EXPECT_EQ(ModLoader_EachModStats(
	              _scripts,
	              [](const char* mod, double average, double most, double memory, void* context) {
		              static_cast<std::vector<Seen>*>(context)->push_back({mod, average, most, memory});
	              },
	              &seen),
	          1);
	ASSERT_EQ(seen.size(), 1u);
	EXPECT_EQ(seen[0].mod, "busy");
	EXPECT_GE(seen[0].average, 0.0);
	EXPECT_GE(seen[0].most, seen[0].average);
	EXPECT_GT(seen[0].memory, 0.0);
}

// the host reads what a mod holds for the SDK probe without running its Lua: its hooks, handlers and record keys, and
// its registry's entries, which its turns and events leave as they were
TEST_F(ModScriptsTest, TheProbeReadsWhatAModHoldsAndItsTurnsAddNothingToIt)
{
	WriteMod("holder", "sdk.state.record.day = 3\n"
	                   "sdk.state.record.name = 'Eden'\n"
	                   "local seen = {}\n"
	                   "sdk.on.turn(function(turn) local t = { turn } for i = 1, 5000 do end end)\n"
	                   "sdk.on.nth_turn(5, function() end)\n"
	                   "sdk.on.made('villager', function(thing) seen[#seen + 1] = nil end)\n");
	EXPECT_EQ(Start(), 1);
	const auto probe = [this] {
		std::vector<std::pair<std::string, ModLoaderModProbe>> seen;
		EXPECT_EQ(ModLoader_EachModProbe(
		              _scripts,
		              [](const char* mod, const ModLoaderModProbe* held, void* context) {
			              static_cast<std::vector<std::pair<std::string, ModLoaderModProbe>>*>(context)->emplace_back(mod,
			                                                                                                          *held);
		              },
		              &seen),
		          1);
		EXPECT_EQ(seen.size(), 1u);
		return seen.empty() ? ModLoaderModProbe {} : seen.front().second;
	};
	const auto first = probe();
	EXPECT_GT(first.luaKiB, 0.0);
	EXPECT_EQ(first.turnHooks, 2u);
	EXPECT_EQ(first.nthTurnHooks, 1u);
	EXPECT_EQ(first.eventHooks, 1u);
	EXPECT_EQ(first.loadSteps, 0u);
	EXPECT_EQ(first.recordKeys, 2u);
	// the three functions kept for it among its registry's entries
	EXPECT_GE(first.registryEntries, 3u);
	for (uint32_t turn = 1; turn <= 50; ++turn)
	{
		ModLoader_RunTurn(_scripts, turn);
		ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "villager", turn, 0, "play");
	}
	const auto later = probe();
	// its turns' instructions counted (its turn hook's and its handler's), the most of them its peak
	EXPECT_EQ(first.peakTurnInstructions, 0u);
	EXPECT_GT(later.peakTurnInstructions, 0u);
	EXPECT_LE(later.lastTurnInstructions, later.peakTurnInstructions);
	EXPECT_EQ(later.registryEntries, first.registryEntries);
	EXPECT_EQ(later.turnHooks, first.turnHooks);
	EXPECT_EQ(later.eventHooks, first.eventHooks);
	EXPECT_EQ(later.recordKeys, first.recordKeys);
	EXPECT_EQ(ModLoader_EachModProbe(nullptr, nullptr, nullptr), 0);
}

// (a measurement, run by hand: --gtest_also_run_disabled_tests --gtest_filter=*InstructionsAMillisecond*) the Lua
// instructions a millisecond of typical SDK work runs on this machine (tables, strings, numbers, calls): one call's whole
// budget timed by the host's clock, for the cost limits' turn budget (the instructions of 8 ms)
TEST_F(ModScriptsTest, DISABLED_TheInstructionsAMillisecondOfTypicalWorkRuns)
{
	WriteMod("worker", "local seen = {}\n"
	                   "local function weigh(a, b) return (a * 3 + b) // 7 end\n"
	                   "sdk.on.turn(function()\n"
	                   "  local n = 0\n"
	                   "  while true do\n"
	                   "    n = n + 1\n"
	                   "    local key = 'k' .. (n % 512)\n"
	                   "    seen[key] = weigh(n, #key) + (seen[key] or 0)\n"
	                   "    if n % 64 == 0 then seen = {} end\n"
	                   "  end\n"
	                   "end)\n");
	EXPECT_EQ(Start(), 1);
	const auto from = std::chrono::steady_clock::now();
	ModLoader_RunTurn(_scripts, 1);
	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
	// the instructions it ran, not a budget: the call stops at the lesser of its own budget and the turn's, and the SDK
	// probe's last turn says how many it ran (in the count's whole strides)
	uint64_t taken = 0;
	ModLoader_EachModProbe(
	    _scripts,
	    [](const char* /*mod*/, const ModLoaderModProbe* held, void* context) {
		    *static_cast<uint64_t*>(context) = held->lastTurnInstructions;
	    },
	    &taken);
	const auto ran = static_cast<int64_t>(taken);
	const double perMs = static_cast<double>(ran) / ms;
	std::cout << "instructions a millisecond: " << std::fixed << std::setprecision(0) << perMs << " (" << ran << " in "
	          << std::setprecision(3) << ms << " ms, stopped at the "
	          << (mod_loader::k_TurnBudget < mod_loader::k_InstructionBudget ? "turn's" : "call's")
	          << " budget); in 8 ms: " << std::setprecision(0) << (perMs * 8.0) << "\n";
	EXPECT_GT(ran, 0);
	RecordProperty("instructions_per_ms", std::to_string(perMs));
	EXPECT_GT(perMs, 0.0);
}

// a turn hook that never ends is stopped at its call's budget, and with it the whole mod for the rest of the game, at the
// same instruction on every run (the count, not a clock); none of its hooks runs again
TEST_F(ModScriptsTest, AModThatLoopsForeverIsStoppedAtTheSameInstructionEveryTime)
{
	WriteMod("looper", "local n = 0\n"
	                   "sdk.on.turn(function() while true do n = n + 1 sdk.state.record.n = n end end)\n"
	                   "sdk.on.turn(function() print('second hook') end)\n");
	const auto first = RunUntilStopped();
	const auto second = RunUntilStopped();
	// (the call's budget, or the turn's when that is the smaller)
	EXPECT_EQ(first.reason,
	          mod_loader::k_TurnBudget < mod_loader::k_InstructionBudget ? k_ModStopTurnBudget : k_ModStopCallBudget);
	EXPECT_EQ(first.turn, 1u);
	EXPECT_GT(first.n, 0);
	EXPECT_EQ(first.n, second.n);
	EXPECT_FALSE(_game.Logged("second hook"));
	EXPECT_TRUE(_game.Logged("looper: error: stopped for the rest of the game (turn 1)"));
	// and it runs no more
	ModLoader_RunTurn(_scripts, 2);
	EXPECT_FALSE(_game.Logged("second hook"));
}

// a mod that allocates without end is stopped as its Lua passes its memory, at the same allocation every run (a
// megabyte an allocation, so its memory is reached in a few instructions, well within any turn's budget)
TEST_F(ModScriptsTest, AModThatAllocatesWithoutEndIsStoppedAtItsMemory)
{
	WriteMod("hoarder", "local kept = {}\n"
	                    "sdk.on.turn(function()\n"
	                    "  local n = 0\n"
	                    "  while true do n = n + 1 kept[n] = string.rep('x', 1048576) .. n sdk.state.record.n = n end\n"
	                    "end)\n");
	const auto first = RunUntilStopped();
	const auto second = RunUntilStopped();
	EXPECT_EQ(first.reason, k_ModStopMemory);
	EXPECT_GT(first.n, 0);
	EXPECT_EQ(first.n, second.n);
}

// many hooks, each within a call's budget, are stopped together at the turn's: the hook that passes it stops the mod,
// at the same instruction every run
TEST_F(ModScriptsTest, ManyHooksTogetherPastTheTurnsBudgetStopTheMod)
{
	// each hook runs half a call's budget, or half the turn's when that is the smaller (a numeric for: one instruction a
	// step), so the turn's is passed before all ran
	constexpr int64_t k_Half = std::min(mod_loader::k_InstructionBudget, mod_loader::k_TurnBudget) / 2;
	const auto hooks = static_cast<int>((mod_loader::k_TurnBudget / k_Half) + 2);
	std::string control = "local n = 0\n";
	for (int i = 0; i < hooks; ++i)
	{
		control += "sdk.on.turn(function() for i = 1, " + std::to_string(k_Half - 2000) +
		           " do end n = n + 1 sdk.state.record.n = n end)\n";
	}
	WriteMod("crowd", control);
	const auto first = RunUntilStopped();
	const auto second = RunUntilStopped();
	EXPECT_EQ(first.reason, k_ModStopTurnBudget);
	EXPECT_GT(first.n, 0);
	EXPECT_LT(first.n, hooks);
	EXPECT_EQ(first.n, second.n);
}

// a load's own events (its land's beginning, why "load") are not charged to the turn: the game played on never has
// them, so with them charged a mod part way through its budget would stop in the loaded game and not in the played one
TEST_F(ModScriptsTest, ALoadsOwnEventsAreNotChargedToTheTurnsBudget)
{
	// a modifier of a fifth of the turn's budget, a land handler of two fifths, a turn hook of three fifths
	const auto fifth = mod_loader::k_TurnBudget / 5;
	WriteMod("heavy", "sdk.on.modify('hunger', function(villager, share) for i = 1, " + std::to_string(fifth) +
	                      " do end return share end)\n"
	                      "sdk.on.land(function(why) for i = 1, " +
	                      std::to_string(2 * fifth) +
	                      " do end end)\n"
	                      "sdk.on.turn(function() for i = 1, " +
	                      std::to_string(3 * fifth) + " do end end)\n");
	const auto stopped = [this]() { return ModLoader_EachModStop(_scripts, nullptr, nullptr) > 0; };
	EXPECT_EQ(Start(), 1);
	int64_t hunger = 1;
	EXPECT_EQ(ModLoader_Modify(_scripts, "hunger", 1, &hunger), 1);
	int64_t left = 0;
	ModLoader_EachTurnLeft(
	    _scripts, [](const char* /*mod*/, int64_t turnLeft, void* context) { *static_cast<int64_t*>(context) = turnLeft; },
	    &left);
	ASSERT_GT(left, 3 * fifth);
	// played on: four fifths left, the hook's three fifths fit
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_FALSE(stopped());
	// loaded from a save made after the modifier: the budget put back, the load's land event (two fifths) not charged,
	// and the hook fits again
	ModLoader_StopScripts(_scripts);
	_scripts = nullptr;
	EXPECT_EQ(Start(), 1);
	ModLoader_ClearStops(_scripts);
	EXPECT_EQ(ModLoader_SetTurnLeft(_scripts, "heavy", left), 1);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventLand, "", 0, 0, "load"), 1);
	int64_t afterLoad = 0;
	ModLoader_EachTurnLeft(
	    _scripts, [](const char* /*mod*/, int64_t turnLeft, void* context) { *static_cast<int64_t*>(context) = turnLeft; },
	    &afterLoad);
	EXPECT_EQ(afterLoad, left);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_FALSE(stopped());
}

// every function of the sdk table a mod reaches is charged by a class or is one of the stages' own, listed: a native
// added with neither fails here, so none runs uncharged in a turn; the table walked as the control stage sees it and as
// a turn hook does, so a native given only in the turn is checked too
TEST_F(ModScriptsTest, EveryNativeOfTheSdkTableIsChargedOrAStagesOwn)
{
	WriteMod("walker", "local function walk(t, path, stage)\n"
	                   "  for k, v in pairs(t) do\n"
	                   "    if type(v) == 'function' then print(stage, path .. k)\n"
	                   "    elseif type(v) == 'table' and k ~= 'record' then walk(v, path .. k .. '.', stage) end\n"
	                   "  end\n"
	                   "end\n"
	                   "walk(sdk, 'sdk.', 'control')\n"
	                   "sdk.on.turn(function() walk(sdk, 'sdk.', 'turn') end)\n");
	EXPECT_EQ(Start(), 1);
	ModLoader_RunTurn(_scripts, 1);
	const auto& charged = mod_loader::k_NativeClasses;
	const auto& uncharged = mod_loader::k_UnchargedNatives;
	std::array<size_t, 2> seen {};
	for (const auto& line : _game.lines)
	{
		constexpr std::array<std::string_view, 2> k_Prefixes = {"walker: control\t", "walker: turn\t"};
		const auto stage =
		    std::ranges::find_if(k_Prefixes, [&line](std::string_view prefix) { return line.starts_with(prefix); });
		if (stage == k_Prefixes.end())
		{
			continue;
		}
		++seen.at(static_cast<size_t>(stage - k_Prefixes.begin()));
		const auto name = std::string_view(line).substr(stage->size());
		EXPECT_TRUE(std::ranges::find(charged, name, &std::pair<std::string_view, mod_loader::NativeCost>::first) !=
		                charged.end() ||
		            std::ranges::find(uncharged, name) != uncharged.end())
		    << name << " is neither charged (k_NativeClasses) nor a stage's own (UnchargedNatives)";
	}
	// (both walks saw the table: its natives are many)
	EXPECT_GT(seen[0], 60U);
	EXPECT_GT(seen[1], 60U);
}

// a game saved part way through a turn (a modifier of the game's logic has run, the turn hooks not yet) keeps what the
// turn left the mod, so a load gives it the same budget: a mod at its budget is stopped on the same turn in the game
// played on and in one loaded from that save, and a load that put no budget back would not stop it
TEST_F(ModScriptsTest, AGameSavedPartWayThroughATurnStopsTheModOnTheSameTurnOnceLoaded)
{
	// a modifier and a turn hook each three fifths of the turn's budget (a numeric for: one instruction a step)
	const auto part = std::to_string(mod_loader::k_TurnBudget * 3 / 5);
	WriteMod("heavy", "sdk.on.modify('hunger', function(villager, share) for i = 1, " + part +
	                      " do end return share end)\n"
	                      "sdk.on.turn(function() for i = 1, " +
	                      part + " do end end)\n");
	const auto stopTurn = [this]() {
		std::optional<uint32_t> turn;
		ModLoader_EachModStop(
		    _scripts,
		    [](const char* /*mod*/, int /*reason*/, uint32_t stopped, int /*lookOnly*/, void* context) {
			    *static_cast<std::optional<uint32_t>*>(context) = stopped;
		    },
		    &turn);
		return turn;
	};
	const auto restart = [this]() {
		ModLoader_StopScripts(_scripts);
		_scripts = nullptr;
		EXPECT_EQ(Start(), 1);
		// as every load starts
		ModLoader_ClearStops(_scripts);
	};
	EXPECT_EQ(Start(), 1);
	int64_t hunger = 1;
	EXPECT_EQ(ModLoader_Modify(_scripts, "hunger", 1, &hunger), 1);
	// what a save made now keeps: the mod part way through its turn's budget
	std::vector<std::pair<std::string, int64_t>> kept;
	EXPECT_EQ(ModLoader_EachTurnLeft(
	              _scripts,
	              [](const char* mod, int64_t left, void* context) {
		              static_cast<std::vector<std::pair<std::string, int64_t>>*>(context)->emplace_back(mod, left);
	              },
	              &kept),
	          1);
	ASSERT_EQ(kept.size(), 1u);
	EXPECT_EQ(kept[0].first, "heavy");
	EXPECT_LT(kept[0].second, mod_loader::k_TurnBudget);
	// played on: the turn hook passes the turn's budget
	ModLoader_RunTurn(_scripts, 1);
	const auto playedOn = stopTurn();
	ASSERT_TRUE(playedOn.has_value());
	EXPECT_EQ(*playedOn, 1u);
	// loaded from the save: the budget put back, and the stop on the same turn
	restart();
	EXPECT_EQ(ModLoader_EachTurnLeft(_scripts, nullptr, nullptr), 0);
	EXPECT_EQ(ModLoader_SetTurnLeft(_scripts, "heavy", kept[0].second), 1);
	EXPECT_EQ(ModLoader_SetTurnLeft(_scripts, "nobody", kept[0].second), 0);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(stopTurn(), playedOn);
	// with the whole budget the hook alone would run, and the mod would not stop
	restart();
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_FALSE(stopTurn().has_value());
}

// the host's work on a mod's state (its record written at a load) passes the mod's memory cap and never stops it: a
// mod at its memory keeps running, and the key the load gave is in its record
TEST_F(ModScriptsTest, AModAtItsMemoryHasItsRecordWrittenAndIsNotStoppedByTheHost)
{
	WriteMod("hoarder", "local kept = {}\n"
	                    "sdk.on.turn(function()\n"
	                    "  pcall(function() while true do kept[#kept + 1] = string.rep('x', 4096) .. #kept end end)\n"
	                    "end)\n");
	EXPECT_EQ(Start(), 1);
	// at its memory, the refusal caught by its own pcall: still running
	ModLoader_RunTurn(_scripts, 1);
	const std::string big(size_t {1} << 20, 'y');
	ModLoader_LoadRecord(_scripts, "hoarder", "big", k_ModSdkText, 0, big.c_str());
	EXPECT_EQ(ModLoader_EachModStop(_scripts, nullptr, nullptr), 0);
	size_t size = 0;
	ModLoader_SaveRecords(
	    _scripts,
	    [](const char* /*mod*/, const char* key, int /*kind*/, int64_t /*number*/, const char* text, void* context) {
		    if (std::string_view(key) == "big")
		    {
			    *static_cast<size_t*>(context) = std::string_view(text).size();
		    }
	    },
	    &size);
	EXPECT_EQ(size, big.size());
}

// a load lets every stop go before it takes the saved game's: the mod runs again, each hook as it was before the stop
// (one stopped alone stays stopped)
TEST_F(ModScriptsTest, AStopLetGoByALoadLeavesTheModRunningAsBeforeIt)
{
	WriteMod("saved", "sdk.on.turn(function() error('alone') end)\n"
	                  "sdk.on.turn(function(turn) print('ran', turn) end)\n");
	EXPECT_EQ(Start(), 1);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("saved: warning: its turn hook 1 is stopped for the rest of the game"));
	EXPECT_EQ(ModLoader_StopMod(_scripts, "saved", k_ModStopTurnBudget, 2), 1);
	ModLoader_RunTurn(_scripts, 3);
	EXPECT_FALSE(_game.Logged("saved: ran\t3"));
	ModLoader_ClearStops(_scripts);
	EXPECT_EQ(ModLoader_EachModStop(_scripts, nullptr, nullptr), 0);
	EXPECT_TRUE(_game.Logged("saved: runs again"));
	ModLoader_RunTurn(_scripts, 4);
	EXPECT_TRUE(_game.Logged("saved: ran\t4"));
	// the hook stopped alone before the stop stays stopped: its error was said once
	EXPECT_EQ(
	    std::ranges::count_if(_game.lines, [](const std::string& line) { return line.find("alone") != std::string::npos; }), 1);
}

// a stopped mod is stopped again by a saved game that says so, with its reason and turn
TEST_F(ModScriptsTest, AModTheSavedGameStoppedStaysStopped)
{
	WriteMod("saved", "sdk.on.turn(function() print('ran') end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(ModLoader_StopMod(_scripts, "saved", k_ModStopTurnBudget, 40), 1);
	EXPECT_EQ(ModLoader_StopMod(_scripts, "nobody", k_ModStopTurnBudget, 40), 0);
	ModLoader_RunTurn(_scripts, 41);
	EXPECT_FALSE(_game.Logged("saved: ran"));
	int reason = 0;
	uint32_t turn = 0;
	struct Seen
	{
		int* reason;
		uint32_t* turn;
	} seen {&reason, &turn};
	EXPECT_EQ(ModLoader_EachModStop(
	              _scripts,
	              [](const char* /*mod*/, int why, uint32_t when, int /*lookOnly*/, void* context) {
		              *static_cast<Seen*>(context)->reason = why;
		              *static_cast<Seen*>(context)->turn = when;
	              },
	              &seen),
	          1);
	EXPECT_EQ(reason, k_ModStopTurnBudget);
	EXPECT_EQ(turn, 40u);
	EXPECT_TRUE(_game.Logged("the saved game says it was stopped"));
}

// a mod's own texts in the game's language, else in English, else the key (sdk.text.get)
TEST_F(ModScriptsTest, AModReadsItsOwnTextsInTheGamesLanguage)
{
	WriteMod("talker", "print(sdk.text.get('greeting'), sdk.text.get('only_english'), sdk.text.get('nowhere'))\n");
	WriteManifest("talker", "affects: look\n");
	Write("talker/text/en.txt", "greeting = Hello\nonly_english = Just English\n");
	Write("talker/text/es.txt", "greeting = Hola\n");
	_game.language = "es";
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("talker: Hola\tJust English\tnowhere"));
}

TEST_F(ModScriptsTest, AModsTextsAreEnglishInALanguageItHasNoFileFor)
{
	WriteMod("talker", "print(sdk.text.get('greeting'))\n");
	WriteManifest("talker", "affects: look\n");
	Write("talker/text/en.txt", "greeting = Hello\n");
	_game.language = "fr";
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("talker: Hello"));
}

// the texts differ between players' languages: a mod that affects play reads them in its settings stage only, and gets
// nil (told once) in its data and control stages and its turns
TEST_F(ModScriptsTest, AModThatAffectsPlayReadsItsTextsOnlyInItsSettingsStage)
{
	WriteMod("player",
	         "print('control', sdk.text.get('greeting'))\n"
	         "sdk.on.turn(function() print('turn', sdk.text.get('greeting')) end)\n",
	         k_ModSdkApiLevel, "print('data', sdk.text.get('greeting'))\n");
	WriteManifest("player", "affects: play\n");
	Write("player/settings.lua", "print('settings', sdk.text.get('greeting'))\nreturn {}\n");
	Write("player/text/en.txt", "greeting = Hello\n");
	EXPECT_EQ(Start(), 1);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("player: settings\tHello"));
	EXPECT_TRUE(_game.Logged("player: data\tnil"));
	EXPECT_TRUE(_game.Logged("player: control\tnil"));
	EXPECT_TRUE(_game.Logged("player: turn\tnil"));
	EXPECT_EQ(_game.CountLogged("sdk.text.get: a mod that affects play reads its texts only in its settings stage"), 1u);
}

// what the land is at a point, as serapeum_library.land reads it, in whole numbers; nil off the land
TEST_F(ModScriptsTest, AModReadsTheLandAtAPointInTheTurn)
{
	WriteMod("reader", "sdk.on.turn(function()\n"
	                   "  local r = sdk.world.read(-1000, 0)\n"
	                   "  print(r.biome, r.ground, r.ambient, r.water, r.coast, r.slope, r.altitude, r.fresh_water,\n"
	                   "        r.colour.green, r.colour.near_white, r.figure, sdk.world.read(1000, 0))\n"
	                   "end)\n"
	                   "print(pcall(sdk.world.read, 0, 0))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.world.read: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("reader: meadow\tgrass\tcountryside\tfalse\ttrue\t12500\t30000\tnil\t800\tfalse\t250\tnil"));
}

// the fresh water only for a read that asks for it, within the metres it gives (1 to 100), the search and its cost
// left out of every other read
TEST_F(ModScriptsTest, AReadGivesItsFreshWaterOnlyWithinTheMetresItAsks)
{
	WriteMod("reader", "sdk.on.turn(function()\n"
	                   "  print('fresh', sdk.world.read(-1000, 0).fresh_water, sdk.world.read(-1000, 0, 10).fresh_water,\n"
	                   "        sdk.world.read(-1000, 0, 3).fresh_water)\n"
	                   "  print(pcall(sdk.world.read, -1000, 0, 0))\n"
	                   "  print(pcall(sdk.world.read, -1000, 0, 101))\n"
	                   "end)\n");
	EXPECT_EQ(Start(), 1);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("reader: fresh\tnil\t4000\tnil"));
	EXPECT_EQ(_game.CountLogged("sdk.world.read: a fresh water reach is a whole number of metres, from 1 to 100"), 2u);
}

TEST_F(ModScriptsTest, AModsDataStageEditsTheOriginalsRowsAndMakesVariantsWithDataCopy)
{
	WriteMod("herds",
	         "print(pcall(function() data.animal['base:Pig'].hunger = 3 end))\n"
	         "print('seen', data.animal['base:Pig'].max_flock_size)\n",
	         k_ModSdkApiLevel,
	         "data.animal['base:Pig'].max_flock_size = 6\n"
	         "data.tree['base:Oak_Tree'].max_size = 1400\n"
	         "data.abode['base:Celtic_Hut'].start_food = true\n"
	         "data.animal['herds:boar'] = data.copy('base:Pig', { max_flock_size = 4, hunger = 2 })\n"
	         "data.tree['herds:sapling'] = data.copy('base:Oak_Tree')\n"
	         "print(pcall(function() data.animal['boar'] = data.copy('base:Pig') end))\n"
	         "print(pcall(function() data.animal['herds:calf'] = { base = 'base:Cow' } end))\n"
	         "print(pcall(data.copy, 'Pig'))\n"
	         "print(pcall(data.copy, 'base:Pig', { flock = 1.5 }))\n"
	         "print(pcall(function() data.animal['base:Pig'].hunger = 'lots' end))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("a new entry is named herds:<name>"));
	EXPECT_TRUE(_game.Logged("data.animal[\"herds:calf\"]: a new entry is made with data.copy"));
	EXPECT_TRUE(_game.Logged("data.copy: \"Pig\" is not a base id (base:<name>)"));
	EXPECT_TRUE(_game.Logged("data.copy: a value is a whole number or a boolean"));
	EXPECT_TRUE(_game.Logged("a value is a whole number or a boolean"));
	EXPECT_TRUE(_game.Logged("the data table is changed only in the data stage (data.lua)"));
	EXPECT_TRUE(_game.Logged("herds: seen\t6"));
	std::vector<std::string> data;
	EXPECT_EQ(ModLoader_EachData(
	              _scripts,
	              [](const char* modId, const char* table, const char* row, const char* base, const char* field, int64_t value,
	                 const char* text, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(
		                  std::string(modId) + "|" + table + "|" + row + "|" + base + "|" + field + "|" +
		                  (text != nullptr ? "'" + std::string(text) + "'" : std::to_string(value)));
	              },
	              &data),
	          7);
	EXPECT_EQ(data, (std::vector<std::string> {
	                    "herds|animal|base:Pig||max_flock_size|6", "herds|tree|base:Oak_Tree||max_size|1400",
	                    "herds|abode|base:Celtic_Hut||start_food|1", "herds|animal|herds:boar|base:Pig||0",
	                    "herds|animal|herds:boar|base:Pig|hunger|2", "herds|animal|herds:boar|base:Pig|max_flock_size|4",
	                    "herds|tree|herds:sapling|base:Oak_Tree||0"}));
}

TEST_F(ModScriptsTest, AThingOfAVariantIsMadeInTheTurnThroughTheGame)
{
	WriteMod("test", "print(pcall(sdk.world.make, 'test:boar', 1000, 2000))\n"
	                 "sdk.on.turn(function()\n"
	                 "  print('made', sdk.world.make('test:boar', 1500, -250))\n"
	                 "  print(sdk.world.make('test:oak', 0, 0))\n"
	                 "  print(sdk.world.make('test:calf', 0, 0))\n"
	                 "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.world.make: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.made, (std::vector<std::string> {"1500,-250"}));
	EXPECT_TRUE(_game.Logged("test: made\t41"));
	EXPECT_TRUE(_game.Logged("test:oak's things are not made for a mod yet (only animals and buildings)"));
	EXPECT_TRUE(_game.Logged("no mod made a variant test:calf"));
}

TEST_F(ModScriptsTest, ADataFieldTakesAShortText)
{
	WriteMod("look", "", k_ModSdkApiLevel,
	         "data.animal['look:boar'] = data.copy('base:Pig', { mesh = 'assets/boar', name = 'Boar' })\n"
	         "print(pcall(data.copy, 'base:Pig', { name = string.rep('x', 129) }))\n"
	         "print(pcall(data.copy, 'base:Pig', { hunger = 'lots' }))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("or a text of up to 128 bytes"));
	// a field of a number takes no text
	EXPECT_TRUE(std::ranges::any_of(_game.lines, [](const std::string& line) {
		return line.ends_with("data.copy: a value is a whole number or a boolean (a fraction is in thousandths)");
	}));
	std::vector<std::string> data;
	ModLoader_EachData(
	    _scripts,
	    [](const char* /*modId*/, const char* /*table*/, const char* /*row*/, const char* /*base*/, const char* field,
	       int64_t /*value*/, const char* text, void* context) {
		    static_cast<std::vector<std::string>*>(context)->push_back(std::string(field) + "=" +
		                                                               (text != nullptr ? text : "-"));
	    },
	    &data);
	EXPECT_EQ(data, (std::vector<std::string> {"=-", "mesh=assets/boar", "name=Boar"}));
}

TEST_F(ModScriptsTest, AModAnswersTheGamesEventsOfThingsMadeAndGoneAndOfADayBegun)
{
	WriteMod("watch",
	         "sdk.on.made('animal', function(thing, kind, why) print('made', thing, kind, why) end)\n"
	         "sdk.on.gone('tree', function(thing, kind) print('gone', thing, kind) end)\n"
	         "sdk.on.day(function(day) print('day', day, sdk.random.game(10)) end)\n"
	         "sdk.on.made('villager', function() error('no') end)\n"
	         "print(pcall(sdk.on.made, 'rock', function() end))\n",
	         k_ModSdkApiLevel, "print(pcall(sdk.on.day, function() end))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.on.day: hooks are registered only in the control stage (control.lua)"));
	EXPECT_TRUE(_game.Logged("sdk.on.made: rock is not a kind of thing"));
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventMade, "animal"), 1);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventMade, "tree"), 0);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventGone, "tree"), 1);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventDay, ""), 1);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "animal", 17, 0, "land"), 1);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventGone, "animal", 17, 0, "play"), 0);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventGone, "tree", 9, 0, "play"), 1);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventDay, "", 0, 3, "play"), 1);
	EXPECT_TRUE(_game.Logged("watch: made\t17\tanimal\tland"));
	EXPECT_TRUE(_game.Logged("watch: gone\t9\ttree"));
	// a day's handler runs in the turn: it draws from the game's stream
	EXPECT_TRUE(_game.Logged("watch: day\t3\t"));
	// a handler that fails is stopped, and no longer answers
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "villager", 4, 0, "play"), 1);
	EXPECT_TRUE(_game.Logged("watch: warning: its made handler 4 is stopped for the rest of the game"));
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "villager", 5, 0, "play"), 0);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventMade, "villager"), 0);
}

TEST_F(ModScriptsTest, AModIsToldALandsBeginningWithWhetherTheLandOrALoadBeganIt)
{
	WriteMod("watch", "sdk.on.land(function(why) print('land', why) end)\n", k_ModSdkApiLevel,
	         "print(pcall(sdk.on.land, function() end))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.on.land: hooks are registered only in the control stage (control.lua)"));
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventLand, ""), 1);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventLand, "", 0, 0, "land"), 1);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventLand, "", 0, 0, "load"), 1);
	EXPECT_TRUE(_game.Logged("watch: land\tland"));
	EXPECT_TRUE(_game.Logged("watch: land\tload"));
}

TEST_F(ModScriptsTest, AThingsChoicesOfItsModularModelAreMadeInTheTurnThroughTheGame)
{
	WriteMod("cart", "print(pcall(sdk.model.set_slot, 7, 'Place_1', 'Chest_A_P1'))\n"
	                 "sdk.on.turn(function()\n"
	                 "  print('slot', sdk.model.set_slot(7, 'Place_1', 'Chest_A_P1'))\n"
	                 "  print('none', sdk.model.set_slot(7, 'Place_1'))\n"
	                 "  print(sdk.model.set_slot(8, 'Place_1', 'x'))\n"
	                 "  print(sdk.model.set_slot(7, 'Place_9', 'x'))\n"
	                 "  print('material', sdk.model.set_material(7, 'Roof_Fabric', 'Roof_Celtic'))\n"
	                 "  print(sdk.model.set_material(7, 'Roof_Fabric', 'Gold'))\n"
	                 "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.model.set_slot: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.chosen,
	          (std::vector<std::string> {"slot Place_1=Chest_A_P1", "slot Place_1=", "material Roof_Fabric=Roof_Celtic"}));
	EXPECT_TRUE(_game.Logged("cart: slot\ttrue"));
	EXPECT_TRUE(_game.Logged("sdk.model.set_slot: the thing is not drawn with a mod's model"));
	EXPECT_TRUE(_game.Logged("sdk.model.set_slot: its model has no slot Place_9"));
	EXPECT_TRUE(_game.Logged("sdk.model.set_material: Roof_Fabric does not take Gold"));
}

TEST_F(ModScriptsTest, AModMakesFlocksAndAnimalsJoinFlocksInTheTurnThroughTheGame)
{
	WriteMod("herds", "print(pcall(sdk.world.make_flock, 'herds:boar', 1, 2, 3))\n"
	                  "print('land', sdk.world.land())\n"
	                  "sdk.on.turn(function()\n"
	                  "  local made = sdk.world.make_flock('herds:boar', 1000, 2000, 3)\n"
	                  "  print('made', #made, made[1], made[3])\n"
	                  "  print(pcall(sdk.world.make_flock, 'herds:boar', 0, 0, 17))\n"
	                  "  print('kind', sdk.world.kind_of(100), sdk.world.kind_of(7))\n"
	                  "  print('flock', sdk.world.flock_of(101), sdk.world.flock_of(7))\n"
	                  "  print('place', sdk.world.place_of(100))\n"
	                  "  print('join', sdk.world.join_flock(made[1], 100))\n"
	                  "  print(sdk.world.join_flock(made[2], 7))\n"
	                  "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.world.make_flock: things are read and changed only in the turn"));
	EXPECT_TRUE(_game.Logged("herds: land\t1"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.flocks, (std::vector<std::string> {"herds:boar|1000|2000|3"}));
	EXPECT_TRUE(_game.Logged("herds: made\t3\t50\t52"));
	EXPECT_TRUE(_game.Logged("from 1 to 16 things"));
	EXPECT_TRUE(_game.Logged("herds: kind\tbase:Cow\tnil"));
	EXPECT_TRUE(_game.Logged("herds: flock\t901\tnil"));
	EXPECT_TRUE(_game.Logged("herds: place\t100000\t5000"));
	EXPECT_TRUE(_game.Logged("herds: join\ttrue"));
	EXPECT_TRUE(_game.Logged("sdk.world.join_flock: the other animal is in no flock"));
	EXPECT_EQ(_game.joined, (std::vector<std::string> {"50>100"}));
}

// A flock the game cannot make says why, as a single thing's make does: an animal the game has not (a base name) or no
// mod made (a variant) apart from one that has no room there
TEST_F(ModScriptsTest, AFlockOfAnAnimalTheGameHasNotSaysSo)
{
	WriteMod("herds", "sdk.on.turn(function()\n"
	                  "  print(sdk.world.make_flock('base:Goat', 1000, 2000, 3))\n"
	                  "  print(sdk.world.make_flock('herds:stuck', 1000, 2000, 3))\n"
	                  "end)\n");
	EXPECT_EQ(Start(), 1);
	ModLoader_RunTurn(_scripts, 1);
	// the fake game's MakeFlock gives k_ModSdkNoVariant for base:Goat and k_ModSdkNotMade for herds:stuck, making
	// neither (no flock recorded); print joins nil and the reason with a tab
	EXPECT_TRUE(_game.Logged("herds: nil\tsdk.world.make_flock: the game has no animal base:Goat"));
	EXPECT_TRUE(_game.Logged("herds: nil\tsdk.world.make_flock: herds:stuck could not be made there"));
	EXPECT_TRUE(_game.flocks.empty());
}

TEST_F(ModScriptsTest, AModReadsTheGroundAtAPointInTheTurn)
{
	WriteMod("ground", "print(pcall(sdk.world.ground, 0, 0))\n"
	                   "sdk.on.turn(function()\n"
	                   "  local name, cell = sdk.world.ground(-5000, 0)\n"
	                   "  print('ground', name, cell.water, cell.coast, cell.ambient)\n"
	                   "  print('off', sdk.world.ground(200000, 0))\n"
	                   "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.world.ground: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("ground: ground\tgrass\tfalse\ttrue\tcoastal"));
	EXPECT_TRUE(_game.Logged("ground: off\tnil"));
}

TEST_F(ModScriptsTest, AModRunsAModuleOfAModItRequiresInItsOwnState)
{
	WriteMod("lib", "print('lib control')\n");
	Write("lib/scripts/count.lua", "local count = 0\n"
	                               "return { add = function() count = count + 1 return count, sdk.id end }\n");
	Write("lib/scripts/shapes/init.lua", "return { size = 3.5 }\n");
	WriteMod("user", "local count = require('lib.count')\n"
	                 "print('add', count.add())\n"
	                 "print('again', require('lib.count').add())\n"
	                 "print('size', require('lib.shapes').size)\n");
	WriteManifest("user", "requires: lib\n");
	WriteMod("second", "print('add', require('lib.count').add())\n");
	WriteManifest("second", "requires: lib\n");
	EXPECT_EQ(Start(), 3);
	// the module runs once in each mod's own state, as that mod: its count is that mod's own
	EXPECT_TRUE(_game.Logged("user: add\t1\tuser"));
	EXPECT_TRUE(_game.Logged("user: again\t2\tuser"));
	EXPECT_TRUE(_game.Logged("user: size\t3.5"));
	EXPECT_TRUE(_game.Logged("second: add\t1\tsecond"));
}

TEST_F(ModScriptsTest, AModuleOfAModNotRequiredIsLookedForAmongTheModsOwn)
{
	WriteMod("lib", "");
	Write("lib/scripts/count.lua", "return {}\n");
	Write("lib/scripts/bad.lua", "error('on purpose')\n");
	WriteMod("user", "print(pcall(require, 'lib.count'))\n"
	                 "print(pcall(require, 'Lib'))\n");
	WriteMod("needs", "print(pcall(require, 'lib.bad'))\n");
	WriteManifest("needs", "requires: lib\n");
	EXPECT_EQ(Start(), 3);
	EXPECT_TRUE(_game.Logged("user: false\trequire: user:scripts/lib/count.lua cannot be read (nor "
	                         "scripts/lib/count/init.lua)"));
	EXPECT_TRUE(_game.Logged("user: false\trequire: \"Lib\" is not a module's name"));
	// an error in another mod's module is told at its own place in that mod
	EXPECT_TRUE(_game.Logged("needs: false\tlib:scripts/bad.lua:1: on purpose"));
}

TEST_F(ModScriptsTest, ModsLoadAfterTheModsTheyRequireAndTheRefusedOnesAreLoggedAndListed)
{
	// by folder name the user would come first: it loads after the mod it requires
	WriteMod("a_user", "print('a_user control')\n", k_ModSdkApiLevel, "print('a_user data', require('z_lib.name'))\n");
	WriteManifest("a_user", "requires: z_lib\n");
	WriteMod("z_lib", "print('z_lib control')\n");
	Write("z_lib/scripts/name.lua", "return 'lib'\n");
	WriteMod("grass", "print('grass runs')\n");
	WriteManifest("grass", "version: 0.9\n");
	WriteMod("plants", "print('should not run')\n");
	WriteManifest("plants", "requires: grass >= 1.0\n");
	WriteMod("flowers", "print('should not run')\n");
	WriteManifest("flowers", "requires: plants\n");
	WriteMod("lonely", "print('should not run')\n");
	WriteManifest("lonely", "requires: missing\n");
	WriteMod("ring_a", "print('should not run')\n");
	WriteManifest("ring_a", "requires: ring_b\n");
	WriteMod("ring_b", "print('should not run')\n");
	WriteManifest("ring_b", "load_after: ring_a\n");
	WriteMod("broken", "", k_ModSdkApiLevel, "error('on purpose')\n");
	WriteMod("needs_broken", "print('should not run')\n");
	WriteManifest("needs_broken", "requires: broken\n");
	EXPECT_EQ(Start(), 3);
	EXPECT_FALSE(_game.Logged("should not run"));
	EXPECT_TRUE(_game.Logged("grass: grass runs"));
	EXPECT_TRUE(_game.Logged("a_user: a_user data\tlib"));
	const auto at = [this](std::string_view line) { return std::ranges::find(_game.lines, line) - _game.lines.begin(); };
	EXPECT_LT(at("z_lib: z_lib control"), at("a_user: a_user control"));
	EXPECT_TRUE(_game.Logged("plants: refused: it requires grass >= 1.0, and grass is 0.9"));
	EXPECT_TRUE(_game.Logged("flowers: refused: it requires plants, which is refused"));
	EXPECT_TRUE(_game.Logged("lonely: refused: it requires missing, which is not switched on"));
	EXPECT_TRUE(_game.Logged("ring_a: refused: it is in a cycle of requires and load order: ring_a, ring_b"));
	EXPECT_TRUE(_game.Logged("ring_b: refused: it is in a cycle of requires and load order: ring_a, ring_b"));
	EXPECT_TRUE(_game.Logged("broken: refused"));
	EXPECT_TRUE(_game.Logged("needs_broken: refused: it requires broken, which is refused"));
	// the Mods tab shows why, and the refused mods' folders are not looked in
	const auto keep = [](const ModLoaderModInfo* mod, void* context) {
		if (mod->refused[0] != '\0')
		{
			static_cast<std::vector<std::string>*>(context)->push_back(std::string(mod->id) + "|" + mod->refused);
		}
	};
	std::vector<std::string> refused;
	ModLoader_ListMods(_folder.string().c_str(), keep, &refused);
	EXPECT_EQ(refused, (std::vector<std::string> {"flowers|it requires plants, which is refused",
	                                              "lonely|it requires missing, which is not switched on",
	                                              "plants|it requires grass >= 1.0, and grass is 0.9",
	                                              "ring_a|it is in a cycle of requires and load order: ring_a, ring_b",
	                                              "ring_b|it is in a cycle of requires and load order: ring_a, ring_b"}));
	std::vector<std::string> folders;
	ModLoader_EnabledModFolders(
	    _folder.string().c_str(),
	    [](const char* folder, void* context) { static_cast<std::vector<std::string>*>(context)->emplace_back(folder); },
	    &folders);
	EXPECT_EQ(folders, (std::vector<std::string> {"broken/replace", "grass/replace", "needs_broken/replace", "z_lib/replace",
	                                              "a_user/replace"}));
}

TEST_F(ModScriptsTest, AModReadsChangesAndMovesTheTownsStoresInTheTurn)
{
	WriteMod("trade",
	         "print('control', pcall(sdk.world.stores, 7))\n"
	         "sdk.on.turn(function()\n"
	         "  local s = sdk.world.stores(7)\n"
	         "  print('stores', s.food, s.wood, sdk.world.stores(9))\n"
	         "  print('take', sdk.world.change_stores(7, 'food', -150), sdk.world.stores(7).food)\n"
	         "  print('give', sdk.world.change_stores(7, 'food', 40), sdk.world.change_stores(9, 'food', 1))\n"
	         "  print('move', sdk.world.move_stores(7, 8, 'wood', 45), sdk.world.stores(7).wood, sdk.world.stores(8).wood)\n"
	         "  print('same', sdk.world.move_stores(7, 7, 'food', 1))\n"
	         "  print('kind', pcall(sdk.world.change_stores, 7, 'stone', 1))\n"
	         "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("trade: control\tfalse\tsdk.world.stores: things are read and changed only in the turn"));
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 1), 1);
	EXPECT_TRUE(_game.Logged("trade: stores\t100\t50\tnil"));
	EXPECT_TRUE(_game.Logged("trade: take\t-100\t0"));
	EXPECT_TRUE(_game.Logged("trade: give\t40\tnil"));
	// the second town's pit takes at most 30: what it does not take stays in the first
	EXPECT_TRUE(_game.Logged("trade: move\t30\t20\t30"));
	EXPECT_TRUE(_game.Logged("trade: same\tnil"));
	EXPECT_TRUE(_game.Logged("trade: kind\tfalse\tsdk.world.change_stores: a resource is \"food\" or \"wood\", not \"stone\""));
}

// A mod draws one of its own variants lower than it stands and takes it off the land (the sea turtles' dive), in the
// turn; not another's, not a gone one, and a depth within 0 to 100 m
TEST_F(ModScriptsTest, AModDrawsItsVariantLowerAndRemovesIt)
{
	WriteMod("turtles", "print('control', pcall(sdk.world.set_drawn_depth, 75, 300))\n"
	                    "sdk.on.turn(function()\n"
	                    "  print('down', sdk.world.set_drawn_depth(75, 300))\n"
	                    "  print('up', sdk.world.set_drawn_depth(75, 0))\n"
	                    "  print('other', sdk.world.set_drawn_depth(70, 300))\n"
	                    "  print('gone', sdk.world.remove(99))\n"
	                    "  print('deep', pcall(sdk.world.set_drawn_depth, 75, -1))\n"
	                    "  print('remove', sdk.world.remove(75))\n"
	                    "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(
	    _game.Logged("turtles: control\tfalse\tsdk.world.set_drawn_depth: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.depths, (std::vector<std::string> {"turtles|75|300", "turtles|75|0"}));
	EXPECT_EQ(_game.removed, (std::vector<std::string> {"turtles|75"}));
	EXPECT_TRUE(_game.Logged("turtles: down\ttrue"));
	EXPECT_TRUE(_game.Logged("turtles: other\tnil\tsdk.world.set_drawn_depth: it is not one of this mod's variants"));
	EXPECT_TRUE(_game.Logged("turtles: gone\tnil\tsdk.world.remove: the thing is gone"));
	EXPECT_TRUE(_game.Logged("turtles: deep\tfalse\tsdk.world.set_drawn_depth: a depth is 0 to 100000 thousandths of a metre"));
	EXPECT_TRUE(_game.Logged("turtles: remove\ttrue"));
}

TEST_F(ModScriptsTest, AModSendsALivingByTheGamesWalkAndHearsOfItsArrivalOrItsLoss)
{
	WriteMod("trader", "print('control', pcall(sdk.world.send, 60, 1000, 2000))\n"
	                   "sdk.on.arrived(function(thing, turn) print('arrived', thing, turn, sdk.world.release(thing)) end)\n"
	                   "sdk.on.lost(function(thing, turn, why) print('lost', thing, turn, why) end)\n"
	                   "sdk.on.turn(function()\n"
	                   "  print('send', sdk.world.send(60, 1000, 2000))\n"
	                   "  print('gone', sdk.world.send(99, 0, 0))\n"
	                   "  print('tree', sdk.world.send(62, 0, 0))\n"
	                   "  print('held', sdk.world.send(61, 0, 0))\n"
	                   "  print('not mine', sdk.world.release(70))\n"
	                   "end)\n");
	WriteMod("other", "sdk.on.arrived(function(thing) print('other heard', thing) end)\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("trader: control\tfalse\tsdk.world.send: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.sent, (std::vector<std::string> {"trader|60|1000|2000"}));
	EXPECT_TRUE(_game.Logged("trader: send\ttrue"));
	EXPECT_TRUE(_game.Logged("trader: gone\tnil\tsdk.world.send: the thing is gone"));
	EXPECT_TRUE(_game.Logged("trader: tree\tnil\tsdk.world.send: only a villager or an animal walks"));
	EXPECT_TRUE(_game.Logged("trader: held\tnil\tsdk.world.send: it cannot walk now (held, flying, drowning or off the land)"));
	EXPECT_TRUE(_game.Logged("trader: not mine\tnil\tsdk.world.release: this mod did not send it, or it flies"));
	// the game's arrival and loss go to the sending mod only, with the thing and the turn
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventArrived, "trader"), 1);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventLost, "other"), 0);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventArrived, "trader", 60, 42, "play"), 1);
	EXPECT_TRUE(_game.Logged("trader: arrived\t60\t42\ttrue"));
	EXPECT_FALSE(_game.Logged("other heard"));
	// a loss says why: the thing went, or the game broke its walk
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventLost, "trader", 63, 50, "gone"), 1);
	EXPECT_TRUE(_game.Logged("trader: lost\t63\t50\tgone"));
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventLost, "trader", 64, 51, "interrupted"), 1);
	EXPECT_TRUE(_game.Logged("trader: lost\t64\t51\tinterrupted"));
}

TEST_F(ModScriptsTest, AClientModThatCouldChangePlayIsRefusedAndTheRolesAreListed)
{
	WriteMod("plants", "print('plants run')\n");
	WriteManifest("plants", "affects: look\nonline: client\n");
	WriteMod("cheat", "print('should not run')\n");
	WriteManifest("cheat", "online: client\n");
	// a client data mod that replaces the meshes: refused, as a mesh can stop things being made
	WriteManifest("pack", "online: client\n");
	Write("pack/replace/Data/AllMeshes.g3d", "meshes");
	_enabled += "pack\n";
	Write("enabled.txt", _enabled);
	WriteManifest("typo", "online: always\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("plants: plants run"));
	EXPECT_TRUE(_game.Logged("cheat: refused: it says online client, but it changes play (affects: play, or no affects "
	                         "line)"));
	EXPECT_TRUE(_game.Logged("pack: refused: it says online client, but it replaces Data/AllMeshes.g3d, which can change "
	                         "play (only pictures and sounds can be client)"));
	const auto keep = [](const ModLoaderModInfo* mod, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(mod->id) + "|" + std::to_string(mod->online));
	};
	std::vector<std::string> mods;
	ModLoader_ListMods(_folder.string().c_str(), keep, &mods);
	// the manifest that names no role of the three does not read: listed, refused, with the default role
	EXPECT_EQ(mods, (std::vector<std::string> {"cheat|1", "pack|1", "plants|1", "typo|0"}));
}

TEST_F(ModScriptsTest, AModReadsAndGivesAVillagersJobInTheTurn)
{
	WriteMod("jobs", "print('control', pcall(sdk.world.job_of, 80))\n"
	                 "sdk.on.turn(function()\n"
	                 "  print('jobs', sdk.world.job_of(80), sdk.world.job_of(81), sdk.world.job_of(62))\n"
	                 "  print('give', sdk.world.set_job(81, 'trader'), sdk.world.job_of(81))\n"
	                 "  print('none', sdk.world.set_job(80, 'none'), sdk.world.job_of(80))\n"
	                 "  print('tree', sdk.world.set_job(62, 'farmer'))\n"
	                 "  print('gone', sdk.world.set_job(99, 'farmer'))\n"
	                 "  print('passing', pcall(sdk.world.set_job, 81, 'worship'))\n"
	                 "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("jobs: control\tfalse\tsdk.world.job_of: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("jobs: jobs\tfarmer\tnone\tnil"));
	EXPECT_TRUE(_game.Logged("jobs: give\ttrue\ttrader"));
	EXPECT_TRUE(_game.Logged("jobs: none\ttrue\tnone"));
	EXPECT_TRUE(_game.Logged("jobs: tree\tnil\tsdk.world.set_job: only a villager has a job"));
	EXPECT_TRUE(_game.Logged("jobs: gone\tnil\tsdk.world.set_job: the thing is gone"));
	EXPECT_TRUE(_game.Logged("jobs: passing\tfalse\tsdk.world.set_job: worship is not a job a mod gives"));
}

TEST_F(ModScriptsTest, AShareOfAMeshsBuildingsIsGivenAModsLookInTheDataStage)
{
	WriteMod("looks", "print(pcall(sdk.define.building_look, 'BuildingCeltic1', 'assets/late', 50))\n", k_ModSdkApiLevel,
	         "sdk.define.building_look('BuildingCeltic1', 'assets/BuildingCeltic1', 50)\n"
	         "print(pcall(sdk.define.building_look, 'BuildingCeltic1', 'assets/all', 100))\n"
	         "print(pcall(sdk.define.building_look, 'NoSuchMesh', 'assets/x', 10))\n"
	         "print(pcall(sdk.define.building_look, 'BuildingCeltic1', 'scripts/x', 10))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(_game.looks, (std::vector<std::string> {"looks|BuildingCeltic1|looks:assets/BuildingCeltic1|50"}));
	EXPECT_TRUE(_game.Logged("a share is a whole number of percent from 1 to 99"));
	EXPECT_TRUE(_game.Logged("sdk.define.building_look: the original has no mesh named NoSuchMesh"));
	EXPECT_TRUE(_game.Logged("sdk.define.building_look: \"scripts/x\" is not one of the mod's models"));
	EXPECT_TRUE(_game.Logged("sdk.define.building_look: definitions are made only in the data stage (data.lua)"));
}

TEST_F(ModScriptsTest, AModIsToldEachMealAVillagerAteWithTheFoodAndWhere)
{
	WriteMod("meals", "local eaten = 0\n"
	                  "sdk.on.ate(function(villager, food, where)\n"
	                  "  eaten = eaten + food\n"
	                  "  print('ate', villager, food, where, eaten)\n"
	                  "end)\n"
	                  "sdk.on.turn(function() print('late', pcall(sdk.on.ate, function() end)) end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventAte, "villager"), 1);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventAte, "animal"), 0);
	ModLoader_RunEvent(_scripts, k_ModSdkEventAte, "villager", 100, 7, "home");
	ModLoader_RunEvent(_scripts, k_ModSdkEventAte, "villager", 101, 3, "worship");
	EXPECT_TRUE(_game.Logged("meals: ate\t100\t7\thome\t7"));
	EXPECT_TRUE(_game.Logged("meals: ate\t101\t3\tworship\t10"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("sdk.on.ate: hooks are registered only in the control stage (control.lua)"));
}

TEST_F(ModScriptsTest, AModGivesThingsOwnersAndReadsAFlocksMembersInTheTurn)
{
	WriteMod("herds", "print('control', pcall(sdk.world.set_owner, 100, 7))\n"
	                  "sdk.on.turn(function()\n"
	                  "  print('own', sdk.world.set_owner(101, 7), sdk.world.set_owner(100, 7), sdk.world.owner_of(100))\n"
	                  "  local owned = sdk.world.owned_by(7)\n"
	                  "  print('owned', #owned, owned[1], owned[2])\n"
	                  "  print('off', sdk.world.set_owner(100, nil), sdk.world.owner_of(100), #sdk.world.owned_by(7))\n"
	                  "  print('gone', sdk.world.set_owner(99, 7))\n"
	                  "  local members = sdk.world.flock_members(900)\n"
	                  "  print('flock', #members, members[1], members[2], sdk.world.flock_members(901))\n"
	                  "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("herds: control\tfalse\tsdk.world.set_owner: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("herds: own\ttrue\ttrue\t7"));
	EXPECT_TRUE(_game.Logged("herds: owned\t2\t100\t101"));
	EXPECT_TRUE(_game.Logged("herds: off\ttrue\tnil\t1"));
	EXPECT_TRUE(_game.Logged("herds: gone\tnil\tsdk.world.set_owner: the thing or its owner is gone"));
	EXPECT_TRUE(_game.Logged("herds: flock\t2\t100\t101\tnil"));
}

TEST_F(ModScriptsTest, AModReadsAHousesResidentsABuildingsWorkersAndAVillagersHomeInTheTurn)
{
	WriteMod("homes", "print('control', pcall(sdk.world.residents_of, 60))\n"
	                  "sdk.on.turn(function()\n"
	                  "  local residents = sdk.world.residents_of(60)\n"
	                  "  local workers = sdk.world.workers_of(60)\n"
	                  "  print('house', #residents, residents[1], residents[2], #workers, workers[1])\n"
	                  "  print('homes', sdk.world.home_of(100), sdk.world.home_of(102), sdk.world.residents_of(61))\n"
	                  "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("homes: control\tfalse\tsdk.world.residents_of: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("homes: house\t2\t100\t101\t1\t100"));
	EXPECT_TRUE(_game.Logged("homes: homes\t60\tnil\tnil"));
}

TEST_F(ModScriptsTest, AModGivesLinesOfInformationOnAThingAndItsOwnPanelInTheTurn)
{
	WriteMod("shows", "print('control', pcall(sdk.ui.info, { 'x' }))\n"
	                  "sdk.on.turn(function()\n"
	                  "  sdk.ui.info({ 'Houses: 3', 'Food: 120' })\n"
	                  "  sdk.ui.thing_info(60, { 'Level 2', 'Happiness 70%' })\n"
	                  "  sdk.ui.thing_info(60, nil)\n"
	                  "  print('long', pcall(sdk.ui.thing_info, 60, { string.rep('a', 97) }))\n"
	                  "  print('many', pcall(sdk.ui.info, { 1, 2 }))\n"
	                  "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("shows: control\tfalse\tsdk.ui.info: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.info, (std::vector<std::string> {"shows|4294967295|Houses: 3\nFood: 120", "shows|60|Level 2\nHappiness 70%",
	                                                 "shows|60|"}));
	EXPECT_TRUE(_game.Logged("shows: long\tfalse\tsdk.ui.thing_info: each line a text of up to 96 bytes"));
	EXPECT_TRUE(_game.Logged("shows: many\tfalse\tsdk.ui.info: each line a text"));
}

TEST_F(ModScriptsTest, ModsModifierHooksGiveTheValueEachGivenTheLastsInLoadOrder)
{
	WriteMod("a_seasons", "print('point', pcall(sdk.on.modify, 'thirst', function() end))\n"
	                      "sdk.on.modify('hunger', function(villager, share) return share * 2 end)\n"
	                      "sdk.on.modify('meal', function(villager, food) if villager == 7 then return food + 3 end end)\n");
	WriteMod("b_comfort", "sdk.on.modify('hunger', function(villager, share) return share - 500 end)\n"
	                      "sdk.on.modify('meal', function(villager, food) return 'lots' end)\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("sdk.on.modify: thirst is no modifier point (hunger, meal)"));
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventModify, "hunger"), 1);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventModify, "thirst"), 0);
	// the first doubles, the second takes 500 from what the first gave
	int64_t hunger = 1000;
	EXPECT_EQ(ModLoader_Modify(_scripts, "hunger", 7, &hunger), 1);
	EXPECT_EQ(hunger, 1500);
	// a meal for villager 7 only; the second's text is no value, said and left
	int64_t meal = 10;
	EXPECT_EQ(ModLoader_Modify(_scripts, "meal", 7, &meal), 1);
	EXPECT_EQ(meal, 13);
	EXPECT_TRUE(_game.Logged("sdk.on.modify(meal): a value is a whole number, or nil to leave it"));
	int64_t other = 10;
	EXPECT_EQ(ModLoader_Modify(_scripts, "meal", 8, &other), 0);
	EXPECT_EQ(other, 10);
}

TEST_F(ModScriptsTest, AModMakesACartAndAttachesItToAVillagerInTheTurn)
{
	WriteMod("carts", "sdk.on.turn(function()\n"
	                  "  local cart = sdk.world.make_object('base:Egyptian_Cart', 1000000, 2000000, 0)\n"
	                  "  print('made', cart, sdk.world.make_object('base:Spaceship', 0, 0))\n"
	                  "  print('attach', sdk.world.attach(cart, 100, 0, -2500))\n"
	                  "  print('not', sdk.world.attach(cart, 60, 0, 0))\n"
	                  "  print('gone', sdk.world.attach(99, 100))\n"
	                  "  print('detach', sdk.world.detach(cart), sdk.world.detach(71))\n"
	                  "end)\n");
	EXPECT_EQ(Start(), 1);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(
	    _game.Logged("carts: made\t70\tnil\tsdk.world.make_object: the game has no mobile object or static base:Spaceship"));
	EXPECT_TRUE(_game.Logged("carts: attach\ttrue"));
	EXPECT_EQ(_game.info, (std::vector<std::string> {"attach|carts|100|0|-2500"}));
	EXPECT_TRUE(_game.Logged("carts: not\tnil\tsdk.world.attach: a mobile static or object is attached to a villager"));
	EXPECT_TRUE(_game.Logged("carts: gone\tnil\tsdk.world.attach: the thing or the living is gone"));
	EXPECT_TRUE(_game.Logged("carts: detach\ttrue\tnil"));
}

TEST_F(ModScriptsTest, AModChoosesAVillagersNextTaskAtTheGamesDecisionTheFirstChoiceWinning)
{
	WriteMod("a_planner", "print('late', pcall(sdk.on.decide, 'animal', function() end))\n"
	                      "sdk.on.decide('villager', function(villager)\n"
	                      "  if villager == 1 then return { job = 'trader' } end\n"
	                      "  if villager == 2 then return { go = { 1500, -2500 } } end\n"
	                      "  if villager == 3 then return { job = 'dancer' } end\n"
	                      "  if villager == 4 then error('on purpose') end\n"
	                      "  return nil\n"
	                      "end)\n");
	WriteMod("b_second", "sdk.on.decide('villager', function(villager) return { job = 'farmer' } end)\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("a_planner: late\tfalse\tsdk.on.decide: animal is not a kind that decides (villager)"));
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventDecide, "villager"), 1);
	ModSdkChoice choice {};
	// the first mod's choice wins
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 1, &choice), 1);
	EXPECT_EQ(choice.kind, k_ModSdkChoiceJob);
	EXPECT_STREQ(k_ModSdkJobs.at(choice.job), "trader");
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 2, &choice), 1);
	EXPECT_EQ(choice.kind, k_ModSdkChoiceGo);
	EXPECT_EQ(choice.x, 1500);
	EXPECT_EQ(choice.z, -2500);
	// no choice from the first: the second's
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 9, &choice), 1);
	EXPECT_STREQ(k_ModSdkJobs.at(choice.job), "farmer");
	// what is no choice is said and passed over
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 3, &choice), 1);
	EXPECT_TRUE(_game.Logged("a_planner: sdk.on.decide: a choice is nil, { job = <a job> } or { go = { x, z } }"));
	// a failing hook is stopped for the rest of the game, the next mod still asked
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 4, &choice), 1);
	EXPECT_TRUE(_game.Logged("a_planner: warning: its decide handler 1 is stopped for the rest of the game"));
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 1, &choice), 1);
	EXPECT_STREQ(k_ModSdkJobs.at(choice.job), "farmer");
}

// A mod's load step (sdk.ui.load_step): declared in the control stage, listed with its phase, then called until it says
// it is done, its progress table read back each time; a step that errors is stopped
TEST_F(ModScriptsTest, ALoadStepIsListedAndCalledUntilItIsDone)
{
	WriteMod("loader", "sdk.ui.load_step('Counting', function(p)\n"
	                   "  p.total = 3\n"
	                   "  p.done = p.done + 1\n"
	                   "  return p.done >= 3\n"
	                   "end, { phase = 'start' })\n"
	                   "sdk.ui.load_step('Failing', function(p) error('no') end)\n");
	ASSERT_EQ(Start(), 1);
	struct Step
	{
		std::string mod;
		int step;
		std::string label;
		int phase;
	};
	std::vector<Step> steps;
	EXPECT_EQ(ModLoader_EachLoadStep(
	              _scripts,
	              [](const char* mod, int step, const char* label, int phase, void* context) {
		              static_cast<std::vector<Step>*>(context)->push_back({mod, step, label, phase});
	              },
	              &steps),
	          2);
	ASSERT_EQ(steps.size(), 2u);
	EXPECT_EQ(steps[0].label, "Counting");
	EXPECT_EQ(steps[0].phase, 0);
	EXPECT_EQ(steps[1].phase, 1);
	uint32_t done = 0;
	uint32_t total = 0;
	EXPECT_EQ(ModLoader_RunLoadStep(_scripts, "loader", 0, &done, &total), 0);
	EXPECT_EQ(ModLoader_RunLoadStep(_scripts, "loader", 0, &done, &total), 0);
	EXPECT_EQ(ModLoader_RunLoadStep(_scripts, "loader", 0, &done, &total), 1);
	EXPECT_EQ(done, 3u);
	EXPECT_EQ(total, 3u);
	uint32_t none = 0;
	EXPECT_EQ(ModLoader_RunLoadStep(_scripts, "loader", 1, &none, &none), -1);
	// stopped: never called again
	EXPECT_EQ(ModLoader_RunLoadStep(_scripts, "loader", 1, &none, &none), -1);
	EXPECT_EQ(ModLoader_RunLoadStep(_scripts, "loader", 2, &none, &none), -1);
	EXPECT_EQ(ModLoader_RunLoadStep(_scripts, "other", 0, &none, &none), -1);
}

// A load step is registered only in the control stage
TEST_F(ModScriptsTest, ALoadStepOutsideTheControlStageIsRefused)
{
	WriteMod("late", "sdk.on.turn(function() sdk.ui.load_step('Late', function() return true end) end)\n");
	ASSERT_EQ(Start(), 1);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(ModLoader_EachLoadStep(_scripts, nullptr, nullptr), 0);
}

// setmetatable gives the table a copy of the metatable as it is: a key written into it later (a __mode, an __index)
// never reaches the table, and getmetatable still gives the mod's own
TEST_F(ModScriptsTest, AMetatableChangedAfterItIsSetDoesNotReachTheTable)
{
	WriteMod("meta", "local mt = { __index = { a = 1 } }\n"
	                 "local t = setmetatable({}, mt)\n"
	                 "mt.__mode = 'k'\n"
	                 "mt.__index = { a = 2, b = 3 }\n"
	                 "print('copy', t.a, t.b, getmetatable(t) == mt)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("meta: copy\t1\tnil\ttrue"));
}

// a mod's own module named with its own id is its own module, kept once under one name
TEST_F(ModScriptsTest, AModRequiresItsOwnModuleByItsFullName)
{
	WriteMod("kit", "print('same', require('kit.b') == require('a'), require('kit.a') == require('a'))\n");
	Write("kit/scripts/a.lua", "return { v = 1 }\n");
	Write("kit/scripts/b.lua", "return require('kit.a')\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("kit: same\ttrue\ttrue"));
}

// a mod that says it changes only the look is refused the calls that change play, one log line each, its data tables
// too; a mod that changes play is not
TEST_F(ModScriptsTest, AModThatAffectsOnlyTheLookCannotChangePlay)
{
	WriteMod("looks",
	         "print(pcall(sdk.world.make, 'looks:x', 0, 0))\n"
	         "print(pcall(sdk.world.make, 'looks:x', 0, 0))\n"
	         "print(pcall(sdk.random.game, 3))\n"
	         "print(pcall(sdk.random.local_stream, 3))\n"
	         "print('hash', type(sdk.random.hash('x')))\n",
	         k_ModSdkApiLevel,
	         "print(pcall(function() data.animal['looks:boar'] = data.copy('base:Pig', {}) end))\n"
	         "sdk.define.replace_mesh('TreeOak', 'assets/oak')\n"
	         "print(pcall(sdk.define.replace_mesh, 'TreeOak', 'assets/oak', 'own'))\n");
	WriteManifest("looks", "affects: look\n");
	WriteMod("plays", "print(pcall(sdk.random.game, 3))\n");
	EXPECT_EQ(Start(), 2);
	const auto count = [this](std::string_view text) {
		return std::ranges::count_if(_game.lines,
		                             [text](const std::string& line) { return line.find(text) != std::string::npos; });
	};
	EXPECT_EQ(count("looks: error: sdk.world.make: the mod says it changes only the look (affects: look), so it may not "
	                "change play"),
	          1);
	EXPECT_EQ(count("looks: false\tsdk.world.make: the mod says it changes only the look (affects: look)"), 2);
	EXPECT_TRUE(_game.Logged("looks: false\tsdk.random.game: the mod says it changes only the look (affects: look)"));
	EXPECT_TRUE(_game.Logged("looks: false\tsdk.random.local_stream: the mod says it changes only the look (affects: look)"));
	EXPECT_TRUE(_game.Logged("looks: error: data.animal: the mod says it changes only the look (affects: look)"));
	EXPECT_TRUE(_game.Logged("looks: hash\tnumber"));
	// a replacement with the original's collision is the look only; one with its own is refused
	EXPECT_EQ(_game.replacements, (std::vector<std::string> {"looks|TreeOak|looks:assets/oak"}));
	EXPECT_TRUE(_game.Logged("sdk.define.replace_mesh: the mod says it changes only the look (affects: look), so its "
	                         "collision is the original's"));
	// a mod of play has the call as it is (outside the turn, its own refusal)
	EXPECT_TRUE(_game.Logged("plays: false\tsdk.random.game: the game's random numbers are drawn only in the turn"));
}

// sdk.random.hash: the same number for the same mod, land and keys, another for other keys, from 0 to 1
TEST_F(ModScriptsTest, AModsHashStreamDependsOnlyOnItsKeys)
{
	WriteMod("drift", "local a, b = sdk.random.hash('wing', 7), sdk.random.hash('wing', 7)\n"
	                  "local c = sdk.random.hash('wing', 8)\n"
	                  "print('hash', a == b, a ~= c, a >= 0 and a < 1, c >= 0 and c < 1, math.type(a))\n"
	                  "print(pcall(sdk.random.hash, 1.5))\n"
	                  "print(pcall(sdk.random.hash))\n");
	WriteMod("other", "print('other', sdk.random.hash('wing', 7))\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("drift: hash\ttrue\ttrue\ttrue\ttrue\tfloat"));
	EXPECT_TRUE(_game.Logged("drift: false\tsdk.random.hash: key 1 is a number; keys are whole numbers or texts"));
	EXPECT_TRUE(_game.Logged("drift: false\tsdk.random.hash: give it a key (whole numbers or texts)"));
	// another mod draws another number for the same keys
	const auto line = std::ranges::find_if(_game.lines, [](const std::string& l) { return l.starts_with("other: other"); });
	ASSERT_NE(line, _game.lines.end());
}

// the owned index answers what a walk over every owned thing answers, in creation order: through owners given, changed
// and taken away, things gone with their land, and a land cleared
TEST(ModOwnedIndex, ItsAnswerIsTheFullWalksInCreationOrder)
{
	struct Thing
	{
		openblack::mod_owned::Key key;
		std::optional<uint32_t> owner;
		bool there {true};
	};
	std::map<uint32_t, Thing> things;
	openblack::mod_owned::Index index;
	std::mt19937 random(20261219u);
	const auto walk = [&things](uint32_t owner) {
		std::vector<std::pair<openblack::mod_owned::Key, uint32_t>> found;
		for (const auto& [thing, held] : things)
		{
			if (held.there && held.owner == owner)
			{
				found.emplace_back(held.key, thing);
			}
		}
		std::ranges::sort(found);
		std::vector<uint32_t> out;
		for (const auto& entry : found)
		{
			out.push_back(entry.second);
		}
		return out;
	};
	const auto holds = [&things](uint32_t owner) {
		return [&things, owner](uint32_t thing) {
			const auto found = things.find(thing);
			return found != things.end() && found->second.there && found->second.owner == owner;
		};
	};
	for (int step = 0; step < 4000; ++step)
	{
		const auto thing = static_cast<uint32_t>(random() % 300);
		const auto owner = static_cast<uint32_t>(1000 + (random() % 6));
		switch (random() % 6)
		{
		case 0:
		case 1:
		case 2:
		{
			// a thing given an owner (a creation index by its number, some with none: last, by handle)
			auto& held = things[thing];
			held.key = {thing % 7 == 0 ? std::numeric_limits<int64_t>::max() : static_cast<int64_t>(thing * 3), thing};
			held.owner = owner;
			held.there = true;
			index.Set(thing, held.key, owner);
			break;
		}
		case 3:
			// its owner taken away
			if (const auto found = things.find(thing); found != things.end())
			{
				found->second.owner.reset();
				index.Set(thing, found->second.key, std::nullopt);
			}
			break;
		case 4:
			// destroyed, its mark gone with it: the host's on_destroy<ModOwner> takes it out of the index
			if (const auto found = things.find(thing); found != things.end())
			{
				found->second.there = false;
				index.Set(thing, found->second.key, std::nullopt);
			}
			break;
		default:
			if (step % 1000 == 999)
			{
				// a land cleared: nothing of it is there any more
				for (auto& [number, held] : things)
				{
					held.there = false;
				}
				index.Clear();
			}
			break;
		}
		ASSERT_EQ(index.Of(owner, holds(owner)), walk(owner)) << "step " << step;
	}
	for (uint32_t owner = 1000; owner < 1006; ++owner)
	{
		EXPECT_EQ(index.Of(owner, holds(owner)), walk(owner));
	}
	// it keeps no more than the things that hold an owner now: none left over from things gone or given none
	const auto live =
	    std::ranges::count_if(things, [](const auto& entry) { return entry.second.there && entry.second.owner.has_value(); });
	EXPECT_EQ(index.Size(), static_cast<size_t>(live));
}

namespace
{
/// The instructions each mod's calls took in the last game turn (the SDK probe's: whole count strides, and every
/// native's charge exactly), by mod
std::map<std::string, uint64_t> LastTurnInstructions(const ModLoaderScripts* scripts)
{
	std::map<std::string, uint64_t> taken;
	ModLoader_EachModProbe(
	    scripts,
	    [](const char* mod, const ModLoaderModProbe* held, void* context) {
		    (*static_cast<std::map<std::string, uint64_t>*>(context))[mod] = held->lastTurnInstructions;
	    },
	    &taken);
	return taken;
}
} // namespace

// a flock's every thing made is charged as a thing made, not the call alone: sixteen cost fifteen makes more than one
TEST_F(ModScriptsTest, AFlocksEveryThingMadeIsChargedAsAThingMade)
{
	WriteMod("flock1", "sdk.on.turn(function() sdk.world.make_flock('flock1:boar', 1000, 2000, 1) end)\n");
	WriteMod("flockx", "sdk.on.turn(function() sdk.world.make_flock('flockx:boar', 1000, 2000, 16) end)\n");
	EXPECT_EQ(Start(), 2);
	ModLoader_RunTurn(_scripts, 1);
	const auto taken = LastTurnInstructions(_scripts);
	ASSERT_EQ(taken.size(), 2u);
	constexpr auto k_Make = mod_loader::k_NativeCosts.at(static_cast<size_t>(mod_loader::NativeCost::Make));
	EXPECT_EQ(static_cast<int64_t>(taken.at("flockx")) - static_cast<int64_t>(taken.at("flock1")), 15 * k_Make);
}

// a reading that asks for its fresh water is charged by what its search looked at, one that does not by its class
TEST_F(ModScriptsTest, AReadAskingForItsFreshWaterIsChargedByItsSearch)
{
	WriteMod("plainr", "sdk.on.turn(function() sdk.world.read(-1000, 0) end)\n");
	WriteMod("freshr", "sdk.on.turn(function() sdk.world.read(-1000, 0, 10) end)\n");
	EXPECT_EQ(Start(), 2);
	ModLoader_RunTurn(_scripts, 1);
	const auto taken = LastTurnInstructions(_scripts);
	ASSERT_EQ(taken.size(), 2u);
	constexpr auto k_LandRead = mod_loader::k_NativeCosts.at(static_cast<size_t>(mod_loader::NativeCost::LandRead));
	// 441 squares and 52 pieces: 33 + ceil((441 x 12 + 52 x 107) / 100) = 33 + 109
	EXPECT_EQ(static_cast<int64_t>(taken.at("freshr")) - static_cast<int64_t>(taken.at("plainr")),
	          mod_loader::FreshWaterReadCharge(441, 52) - k_LandRead);
	EXPECT_EQ(mod_loader::FreshWaterReadCharge(441, 52), 142);
}

// the habitat map at a point, in whole numbers, for a mod that requires the habitat; nil off the land; only in the turn
TEST_F(ModScriptsTest, AModThatRequiresTheHabitatReadsItInTheTurn)
{
	WriteMod("habitat", "");
	WriteMod("reeds", "sdk.on.turn(function()\n"
	                  "  local h = sdk.habitat.at(-1000, 0)\n"
	                  "  print(h.built, h.sand, h.fertility, h.slope, h.fresh_water, h.sea, h.path, h.path_strength,\n"
	                  "        h.vegetation, h.sparse, sdk.habitat.at(1000, 0))\n"
	                  "end)\n"
	                  "print(pcall(sdk.habitat.at, -1000, 0))\n");
	WriteManifest("reeds", "requires: habitat\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("sdk.habitat.at: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("reeds: 8000\t0\t702\t12500\t3750\t63750\t1250\t1000\t1000\t63750\tnil"));
}

// a mod that does not require the habitat may not read it: refused at every call, one line in its log
TEST_F(ModScriptsTest, AModThatDoesNotRequireTheHabitatIsRefusedWithOneLine)
{
	WriteMod("other", "sdk.on.turn(function()\n"
	                  "  print('first', pcall(sdk.habitat.at, -1000, 0))\n"
	                  "  print('second', pcall(sdk.habitat.at, -1000, 0))\n"
	                  "end)\n");
	EXPECT_EQ(Start(), 1);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.CountLogged("(requires: habitat), so it may not read it"), 1u);
	EXPECT_TRUE(_game.Logged("other: first\tfalse"));
	EXPECT_TRUE(_game.Logged("other: second\tfalse"));
	EXPECT_FALSE(_game.Logged("other: first\ttrue"));
}
