/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModLoader.h"

#include <charconv>
#include <cstdint>

#include <algorithm>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "LoadOrder.h"
#include "LuaScripts.h"
#include "ModManifest.h"
#include "ModSdkModel.h"
#include "ModSdkScripts.h"
#include "ModelImport.h"
#include "Preview.h"
#include "ScriptRules.h"
#include "generated/ModSdk/ModSdkVersion.h"

namespace
{
constexpr std::string_view k_Whitespace = " \t\r\n";

/// The integer a version.txt holds, with whitespace around it at most; nothing when it holds anything else
std::optional<int> ParseVersion(std::string_view text)
{
	const auto first = text.find_first_not_of(k_Whitespace);
	if (first == std::string_view::npos)
	{
		return std::nullopt;
	}
	text = text.substr(first, text.find_last_not_of(k_Whitespace) - first + 1);
	int version = 0;
	const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), version);
	if (error != std::errc {} || end != text.data() + text.size())
	{
		return std::nullopt;
	}
	return version;
}

ModLoaderResult Check(const char* modsFolder, std::string& line)
{
	if (modsFolder == nullptr)
	{
		line = "no mods folder given: no mods read";
		return ModLoaderResult::NoVersionFile;
	}
	const auto path = std::filesystem::path(modsFolder) / "version.txt";
	std::error_code error;
	if (!std::filesystem::is_regular_file(path, error))
	{
		line = "version.txt missing: no mods read";
		return ModLoaderResult::NoVersionFile;
	}
	std::ifstream file(path, std::ios::binary);
	if (!file)
	{
		line = "version.txt cannot be read: no mods read";
		return ModLoaderResult::UnreadableVersion;
	}
	const std::string text {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
	const auto version = ParseVersion(text);
	if (!version)
	{
		line = "version.txt does not hold a version number: no mods read";
		return ModLoaderResult::UnreadableVersion;
	}
	if (*version != k_ModLoaderVersion)
	{
		line = "version.txt is version " + std::to_string(*version) + ", the loader is version " +
		       std::to_string(k_ModLoaderVersion) + ": no mods read";
		return ModLoaderResult::VersionMismatch;
	}
	// a switched-on mod's files are found by the game's file system (ModLoader_EnabledModFolders)
	line = "version.txt matches version " + std::to_string(k_ModLoaderVersion);
	return ModLoaderResult::Matched;
}

/// Whether the mods folder is read: its version.txt matches
bool IsRead(const char* modsFolder)
{
	std::string line;
	return Check(modsFolder, line) == ModLoaderResult::Matched;
}

/// A file's whole text, empty when it is missing or cannot be read
std::string ReadText(const std::filesystem::path& path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file)
	{
		return {};
	}
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/// A mod's manifest, when the folder holds one of a format read that belongs to the folder (a format 2 mod's id is
/// its folder's name)
std::optional<mod_loader::Manifest> ManifestOf(const std::filesystem::path& modFolder)
{
	std::error_code error;
	// the SDK's mod.lua first, else a flat data mod's mod.txt
	if (const auto lua = modFolder / mod_loader::k_LuaManifestFile; std::filesystem::is_regular_file(lua, error))
	{
		std::string problem;
		auto manifest = mod_loader::ReadLuaManifest(ReadText(lua), problem);
		if (!manifest.has_value() || !mod_loader::BelongsToFolder(*manifest, modFolder.filename().string()))
		{
			return std::nullopt;
		}
		return manifest;
	}
	const auto path = modFolder / mod_loader::k_ManifestFile;
	if (!std::filesystem::is_regular_file(path, error))
	{
		return std::nullopt;
	}
	auto manifest = mod_loader::ParseManifest(ReadText(path));
	if (!manifest.has_value() || !mod_loader::BelongsToFolder(*manifest, modFolder.filename().string()))
	{
		return std::nullopt;
	}
	return manifest;
}

/// What is wrong with a mod's folder, one message a line: its layout's problems (mod_loader::LayoutProblems)
std::string ProblemsOf(const std::filesystem::path& modFolder, const mod_loader::Manifest& manifest)
{
	std::vector<std::string> entries;
	std::error_code error;
	for (const auto& entry : std::filesystem::directory_iterator(modFolder, error))
	{
		entries.push_back(entry.path().filename().string());
	}
	std::optional<std::pair<uint32_t, uint32_t>> previewSize;
	if (std::filesystem::is_regular_file(modFolder / "preview.png", error))
	{
		const auto text = ReadText(modFolder / "preview.png");
		const auto* bytes = reinterpret_cast<const uint8_t*>(text.data());
		// a preview that is not a PNG is reported as of no size
		previewSize = mod_loader::PngSize({bytes, text.size()}).value_or(std::pair<uint32_t, uint32_t> {0, 0});
	}
	std::string problems;
	for (const auto& warning : manifest.warnings)
	{
		problems += warning;
		problems += '\n';
	}
	for (const auto& problem : mod_loader::LayoutProblems(manifest, entries, previewSize))
	{
		problems += problem;
		problems += '\n';
	}
	return problems;
}

/// The mods of the folder, by their folder names' order
std::vector<std::pair<std::string, mod_loader::Manifest>> ModsOf(const std::filesystem::path& folder)
{
	std::vector<std::pair<std::string, mod_loader::Manifest>> mods;
	std::error_code error;
	for (const auto& entry : std::filesystem::directory_iterator(folder, error))
	{
		std::error_code isFolder;
		if (!entry.is_directory(isFolder))
		{
			continue;
		}
		auto name = entry.path().filename().string();
		if (!mod_loader::IsModFolderName(name))
		{
			continue;
		}
		if (auto manifest = ManifestOf(entry.path()); manifest.has_value())
		{
			mods.emplace_back(std::move(name), std::move(*manifest));
		}
	}
	std::ranges::sort(mods, {}, &std::pair<std::string, mod_loader::Manifest>::first);
	return mods;
}

/// Whether a mod's folder holds scripts: a data.lua or a control.lua
bool HasScripts(const std::filesystem::path& modFolder)
{
	std::error_code error;
	return std::filesystem::is_regular_file(modFolder / "data.lua", error) ||
	       std::filesystem::is_regular_file(modFolder / "control.lua", error);
}

/// The files a mod overrides, below its override root, with forward slashes: its override/ folder's for format 2, its
/// whole folder's but its manifest and its notes for format 1
std::vector<std::string> OverriddenFiles(const std::filesystem::path& modFolder, const mod_loader::Manifest& manifest)
{
	const auto root = manifest.format == mod_loader::k_ManifestFormat ? modFolder / mod_loader::k_OverrideFolder : modFolder;
	std::vector<std::string> files;
	std::error_code error;
	for (std::filesystem::recursive_directory_iterator entry(root, error), end; !error && entry != end; entry.increment(error))
	{
		std::error_code isFile;
		if (!entry->is_regular_file(isFile))
		{
			continue;
		}
		auto relative = entry->path().lexically_relative(root).generic_string();
		if (manifest.format != mod_loader::k_ManifestFormat &&
		    (relative == mod_loader::k_ManifestFile || relative == "README.md" || relative == "INSTALL.md"))
		{
			continue;
		}
		files.push_back(std::move(relative));
	}
	std::ranges::sort(files);
	return files;
}

/// The switched-on mods of the folder that load, in their load order, each with its folder's name (its id) and its
/// manifest; and those refused, each with why (docs/wiki/sdk/mods.md#load-order)
struct Planned
{
	std::vector<std::pair<std::string, mod_loader::Manifest>> order;
	std::map<std::string, std::string> refused;
};

Planned PlanOf(const std::filesystem::path& folder)
{
	const auto enabled = mod_loader::ParseEnabled(ReadText(folder / mod_loader::k_EnabledFile));
	std::map<std::string, mod_loader::Manifest> manifests;
	std::vector<mod_loader::LoadCandidate> candidates;
	for (auto& [name, manifest] : ModsOf(folder))
	{
		if (!enabled.contains(name))
		{
			continue;
		}
		mod_loader::LoadCandidate candidate {.id = name,
		                                     .version = manifest.version,
		                                     .required = manifest.requiredMods,
		                                     .loadAfter = manifest.loadAfter,
		                                     .loadBefore = manifest.loadBefore};
		const bool scripts = manifest.format == mod_loader::k_ManifestFormat && HasScripts(folder / name);
		if (scripts && manifest.api != k_ModSdkApiLevel)
		{
			candidate.refused = "its scripts are written for the SDK's API level " + std::to_string(manifest.api) +
			                    ", the game's is " + std::to_string(k_ModSdkApiLevel);
		}
		else if (manifest.online == mod_loader::OnlineRole::Client)
		{
			// a client mod's role is checked: it must not change play (D28)
			if (auto why =
			        mod_loader::RoleRefusal(true, scripts, manifest.changesPlay, OverriddenFiles(folder / name, manifest));
			    why.has_value())
			{
				candidate.refused = std::move(*why);
			}
		}
		candidates.push_back(std::move(candidate));
		manifests.emplace(name, std::move(manifest));
	}
	auto plan = mod_loader::PlanLoadOrder(candidates);
	Planned planned {.refused = std::move(plan.refused)};
	for (const auto& id : plan.order)
	{
		planned.order.emplace_back(id, std::move(manifests.at(id)));
	}
	return planned;
}

/// The first mod of a manifest's `requires` that is among `gone`, none when none is
std::optional<std::string> FirstGone(const std::vector<std::string>& required, const std::set<std::string>& gone)
{
	for (const auto& entry : required)
	{
		if (const auto requirement = mod_loader::ParseRequirement(entry);
		    requirement.has_value() && gone.contains(requirement->id))
		{
			return requirement->id;
		}
	}
	return std::nullopt;
}
} // namespace

const char* ModLoader_SdkVersion() noexcept
{
	return k_ModSdkVersion;
}

int ModLoader_Version() noexcept
{
	return k_ModLoaderVersion;
}

int ModLoader_LoadMods(const char* modsFolder, ModLoaderLogFn log, void* context) noexcept
{
	std::string line;
	auto result = ModLoaderResult::UnreadableVersion;
	try
	{
		result = Check(modsFolder, line);
	}
	catch (const std::exception& e)
	{
		line = std::string("version.txt cannot be read (") + e.what() + "): no mods read";
	}
	if (log != nullptr)
	{
		log(line.c_str(), context);
	}
	return static_cast<int>(result);
}

int ModLoader_ListMods(const char* modsFolder, ModLoaderModFn each, void* context) noexcept
{
	try
	{
		if (!IsRead(modsFolder))
		{
			return -1;
		}
		const std::filesystem::path folder(modsFolder);
		const auto enabled = mod_loader::ParseEnabled(ReadText(folder / mod_loader::k_EnabledFile));
		const auto mods = ModsOf(folder);
		const auto planned = PlanOf(folder);
		if (each != nullptr)
		{
			for (const auto& [name, manifest] : mods)
			{
				const auto problems = ProblemsOf(folder / name, manifest);
				const auto refused = planned.refused.find(name);
				const ModLoaderModInfo info {.folder = name.c_str(),
				                             .name = manifest.name.c_str(),
				                             .version = manifest.version.c_str(),
				                             .author = manifest.author.c_str(),
				                             .enabled = enabled.contains(name) ? 1 : 0,
				                             .id = manifest.format == mod_loader::k_FlatFormat ? name.c_str()
				                                                                               : manifest.id.c_str(),
				                             .format = manifest.format,
				                             .problems = problems.c_str(),
				                             .refused = refused != planned.refused.end() ? refused->second.c_str() : "",
				                             .online = static_cast<int>(manifest.online)};
				each(&info, context);
			}
		}
		return static_cast<int>(mods.size());
	}
	catch (const std::exception&)
	{
		return -1;
	}
}

int ModLoader_SetModEnabled(const char* modsFolder, const char* modFolder, int enabled) noexcept
{
	try
	{
		if (modFolder == nullptr || !mod_loader::IsModFolderName(modFolder) || !IsRead(modsFolder))
		{
			return static_cast<int>(ModLoaderSetResult::NoSuchMod);
		}
		const std::filesystem::path folder(modsFolder);
		if (!ManifestOf(folder / modFolder).has_value())
		{
			return static_cast<int>(ModLoaderSetResult::NoSuchMod);
		}
		const auto path = folder / mod_loader::k_EnabledFile;
		auto list = mod_loader::ParseEnabled(ReadText(path));
		const bool changed = enabled != 0 ? list.emplace(modFolder).second : list.erase(modFolder) > 0;
		if (!changed)
		{
			return static_cast<int>(ModLoaderSetResult::Kept);
		}
		std::ofstream file(path, std::ios::binary | std::ios::trunc);
		file << mod_loader::WriteEnabled(list);
		file.close();
		return static_cast<int>(file ? ModLoaderSetResult::Kept : ModLoaderSetResult::CannotWrite);
	}
	catch (const std::exception&)
	{
		return static_cast<int>(ModLoaderSetResult::CannotWrite);
	}
}

int ModLoader_EnabledModFolders(const char* modsFolder, ModLoaderFolderFn each, void* context) noexcept
{
	try
	{
		if (!IsRead(modsFolder))
		{
			return -1;
		}
		const std::filesystem::path folder(modsFolder);
		int given = 0;
		for (const auto& [name, manifest] : PlanOf(folder).order)
		{
			if (each != nullptr)
			{
				each(mod_loader::OverrideRoot(manifest, name).c_str(), context);
			}
			++given;
		}
		return given;
	}
	catch (const std::exception&)
	{
		return -1;
	}
}

ModLoaderScripts* ModLoader_StartScripts(const char* modsFolder, const ModSdkHost* host) noexcept
{
	try
	{
		if (host == nullptr || !IsRead(modsFolder))
		{
			return nullptr;
		}
		auto scripts = std::make_unique<ModLoaderScripts>();
		scripts->host = *host;
		const std::filesystem::path folder(modsFolder);
		const auto log = [host](const std::string& id, const std::string& line) {
			if (host->log != nullptr)
			{
				host->log(host->context, id.c_str(), line.c_str());
			}
		};
		// the switched-on mods the load order refuses, one line each; then a mod whose scripts are refused takes the
		// mods requiring it with it
		const auto planned = PlanOf(folder);
		std::set<std::string> gone;
		for (const auto& [id, why] : planned.refused)
		{
			log(id, "refused: " + why);
			gone.insert(id);
		}
		std::vector<std::vector<std::string>> requiredOf;
		for (const auto& [name, manifest] : planned.order)
		{
			if (manifest.format != mod_loader::k_ManifestFormat || !HasScripts(folder / name))
			{
				continue;
			}
			if (const auto required = FirstGone(manifest.requiredMods, gone); required.has_value())
			{
				log(name, "refused: it requires " + *required + ", which is refused");
				gone.insert(name);
				continue;
			}
			if (auto mod = mod_loader::LoadScriptMod(manifest.id, manifest.version, folder / name, scripts->host,
			                                         scripts->components, manifest.requiredMods, scripts->mods);
			    mod != nullptr)
			{
				scripts->mods.push_back(std::move(mod));
				requiredOf.push_back(manifest.requiredMods);
			}
			else
			{
				gone.insert(name);
			}
		}
		// every mod's data stage first, then every mod's control stage, both in load order; the mods refused in it are
		// taken out once every control stage has run, so that none is moved while another mod may call it
		std::vector<bool> kept;
		kept.reserve(scripts->mods.size());
		for (size_t i = 0; i < scripts->mods.size(); ++i)
		{
			const auto& id = mod_loader::IdOf(*scripts->mods[i]);
			if (const auto required = FirstGone(requiredOf[i], gone); required.has_value())
			{
				log(id, "refused: it requires " + *required + ", which is refused");
				kept.push_back(false);
			}
			else
			{
				kept.push_back(mod_loader::RunControl(*scripts->mods[i]));
			}
			if (!kept.back())
			{
				gone.insert(id);
			}
		}
		std::vector<mod_loader::ScriptModPtr> running;
		for (size_t i = 0; i < kept.size(); ++i)
		{
			if (kept[i])
			{
				running.push_back(std::move(scripts->mods[i]));
			}
		}
		scripts->mods = std::move(running);
		return scripts.release();
	}
	catch (const std::exception&)
	{
		return nullptr;
	}
}

int ModLoader_ScriptModCount(const ModLoaderScripts* scripts) noexcept
{
	return scripts != nullptr ? static_cast<int>(scripts->mods.size()) : 0;
}

int ModLoader_RunTurn(ModLoaderScripts* scripts, uint32_t turn) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	int ran = 0;
	try
	{
		for (const auto& mod : scripts->mods)
		{
			ran += mod_loader::RunTurn(*mod, turn);
		}
	}
	catch (const std::exception&)
	{
		// a mod's error is caught by its own protected call; only the library running out of memory comes here
	}
	return ran;
}

void ModLoader_StopScripts(ModLoaderScripts* scripts) noexcept
{
	const std::unique_ptr<ModLoaderScripts> owned(scripts);
}

int ModLoader_WantsEvent(const ModLoaderScripts* scripts, int event, const char* kind) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	return std::ranges::any_of(scripts->mods,
	                           [event, kind](const auto& mod) { return mod_loader::WantsEvent(*mod, event, kind); })
	           ? 1
	           : 0;
}

int ModLoader_Decide(ModLoaderScripts* scripts, const char* kind, uint32_t thing, ModSdkChoice* choice) noexcept
{
	if (scripts == nullptr || choice == nullptr)
	{
		return 0;
	}
	try
	{
		for (const auto& mod : scripts->mods)
		{
			if (mod_loader::Decide(*mod, kind, thing, *choice))
			{
				return 1;
			}
		}
	}
	catch (const std::exception&)
	{
		// a mod's error is caught by its own protected call; only the library running out of memory comes here
	}
	return 0;
}

int ModLoader_RunEvent(ModLoaderScripts* scripts, int event, const char* kind, uint32_t thing, int64_t value,
                       const char* why) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	int ran = 0;
	try
	{
		for (const auto& mod : scripts->mods)
		{
			ran += mod_loader::RunEvent(*mod, event, kind, thing, value, why);
		}
	}
	catch (const std::exception&)
	{
		// a mod's error is caught by its own protected call; only the library running out of memory comes here
	}
	return ran;
}

int ModLoader_EachScriptMod(const ModLoaderScripts* scripts, ModLoaderScriptModFn each, void* context) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	for (const auto& mod : scripts->mods)
	{
		if (each != nullptr)
		{
			each(mod_loader::IdOf(*mod).c_str(), mod_loader::VersionOf(*mod).c_str(), context);
		}
	}
	return static_cast<int>(scripts->mods.size());
}

int ModLoader_EachComponent(const ModLoaderScripts* scripts, ModLoaderComponentFn each, void* context) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	try
	{
		for (size_t i = 0; i < scripts->components.size(); ++i)
		{
			const auto& component = scripts->components[i];
			std::string fields;
			for (const auto& field : component.fields)
			{
				fields += fields.empty() ? field : " " + field;
			}
			if (each != nullptr)
			{
				each(static_cast<uint32_t>(i), component.id.c_str(), fields.c_str(), context);
			}
		}
	}
	catch (const std::exception&)
	{
		return 0;
	}
	return static_cast<int>(scripts->components.size());
}

int ModLoader_SaveRecords(ModLoaderScripts* scripts, ModLoaderRecordFn each, void* context) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	int given = 0;
	try
	{
		for (const auto& mod : scripts->mods)
		{
			given += mod_loader::SaveRecord(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return given;
	}
	return given;
}

void ModLoader_ClearRecords(ModLoaderScripts* scripts) noexcept
{
	if (scripts == nullptr)
	{
		return;
	}
	for (const auto& mod : scripts->mods)
	{
		mod_loader::ClearRecord(*mod);
	}
}

int ModLoader_LoadRecord(ModLoaderScripts* scripts, const char* modId, const char* key, int kind, int64_t number,
                         const char* text) noexcept
{
	if (scripts == nullptr || modId == nullptr)
	{
		return 1;
	}
	for (const auto& mod : scripts->mods)
	{
		if (mod_loader::IdOf(*mod) == modId)
		{
			mod_loader::LoadRecord(*mod, key, kind, number, text);
			return 0;
		}
	}
	return 1;
}

int ModLoader_ModPreview(const char* modsFolder, const char* modFolder, ModLoaderPictureFn each, void* context) noexcept
{
	try
	{
		if (modFolder == nullptr || !mod_loader::IsModFolderName(modFolder) || !IsRead(modsFolder))
		{
			return 1;
		}
		const auto text = ReadText(std::filesystem::path(modsFolder) / modFolder / "preview.png");
		const auto* bytes = reinterpret_cast<const uint8_t*>(text.data());
		const auto picture = mod_loader::DecodePng({bytes, text.size()});
		if (!picture.has_value())
		{
			return 1;
		}
		if (each != nullptr)
		{
			each(picture->width, picture->height, picture->rgba.data(), context);
		}
		return 0;
	}
	catch (const std::exception&)
	{
		return 1;
	}
}

int ModLoader_EachPlant(const ModLoaderScripts* scripts, ModLoaderPlantFn each, void* context) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	int given = 0;
	try
	{
		for (const auto& mod : scripts->mods)
		{
			given += mod_loader::EachPlant(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return given;
	}
	return given;
}

int ModLoader_ImportImage(const char* modsFolder, const char* modFolder, const char* path, ModLoaderPictureFn each,
                          void* context) noexcept
{
	try
	{
		if (modsFolder == nullptr || modFolder == nullptr || path == nullptr || !mod_loader::IsModFolderName(modFolder) ||
		    !mod_loader::IsAssetPath(path, "textures"))
		{
			return 1;
		}
		const auto file = std::filesystem::path(modsFolder) / modFolder / (std::string(path) + ".png");
		std::error_code error;
		if (!std::filesystem::is_regular_file(file, error))
		{
			return 1;
		}
		const auto text = ReadText(file);
		const auto picture = mod_loader::DecodePng({reinterpret_cast<const uint8_t*>(text.data()), text.size()});
		if (!picture.has_value())
		{
			return 2;
		}
		if (each != nullptr)
		{
			each(picture->width, picture->height, picture->rgba.data(), context);
		}
		return 0;
	}
	catch (const std::exception&)
	{
		return 2;
	}
}

int ModLoader_EachSetting(const ModLoaderScripts* scripts, ModLoaderSettingFn each, void* context) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	int given = 0;
	try
	{
		for (const auto& mod : scripts->mods)
		{
			given += mod_loader::EachSetting(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return given;
	}
	return given;
}

int ModLoader_SetSetting(ModLoaderScripts* scripts, const char* modId, const char* name, int64_t value) noexcept
{
	if (scripts == nullptr || modId == nullptr)
	{
		return 1;
	}
	for (const auto& mod : scripts->mods)
	{
		if (mod_loader::IdOf(*mod) == modId)
		{
			return mod_loader::SetSetting(*mod, name, value);
		}
	}
	return 1;
}

int ModLoader_ImportModel(const char* modsFolder, const char* modFolder, const char* path, ModLoaderModelFn each,
                          ModLoaderLogFn log, void* context) noexcept
{
	const auto tell = [log, context](const std::string& line) {
		if (log != nullptr)
		{
			log(line.c_str(), context);
		}
	};
	try
	{
		if (modsFolder == nullptr || modFolder == nullptr || path == nullptr || !mod_loader::IsModFolderName(modFolder) ||
		    !mod_loader::IsAssetPath(path, "meshes"))
		{
			tell("no such model");
			return 1;
		}
		const auto file = std::filesystem::path(modsFolder) / modFolder / (std::string(path) + ".glb");
		std::error_code error;
		if (!std::filesystem::is_regular_file(file, error))
		{
			tell(std::string(path) + ".glb is not there");
			return 1;
		}
		const auto text = ReadText(file);
		std::string reason;
		auto model = mod_loader::ImportGlb({reinterpret_cast<const uint8_t*>(text.data()), text.size()}, reason);
		if (!model.has_value())
		{
			tell(std::string(path) + ".glb: " + reason);
			return 2;
		}
		// a modular pack's catalog beside the file, its images read from the same folder only
		const auto folder = file.parent_path();
		if (const auto catalogFile = folder / "modular_catalog.json"; std::filesystem::is_regular_file(catalogFile, error))
		{
			const auto readFile = [&folder](std::string_view name) -> std::optional<std::vector<uint8_t>> {
				// a file of the pack's textures folder, with no step out of it
				if (!name.starts_with("textures/") || name.find("..") != std::string_view::npos ||
				    name.find_first_of("\\:") != std::string_view::npos)
				{
					return std::nullopt;
				}
				const auto bytes = ReadText(folder / std::string(name));
				if (bytes.empty())
				{
					return std::nullopt;
				}
				return std::vector<uint8_t>(bytes.begin(), bytes.end());
			};
			if (!mod_loader::ApplyCatalog(*model, ReadText(catalogFile), readFile, reason))
			{
				model->warnings.push_back("modular_catalog.json: " + reason);
			}
		}
		// the plain data the game takes, pointing into the imported model
		std::vector<std::vector<ModSdkPrimitive>> primitives;
		std::vector<ModSdkSubmesh> submeshes;
		for (const auto& submesh : model->submeshes)
		{
			auto& shown = primitives.emplace_back();
			for (const auto& primitive : submesh.primitives)
			{
				shown.push_back(
				    ModSdkPrimitive {.vertices = primitive.vertices.data(),
				                     .vertexCount = static_cast<uint32_t>(primitive.vertices.size()),
				                     .indices = primitive.indices.data(),
				                     .indexCount = static_cast<uint32_t>(primitive.indices.size()),
				                     .image = primitive.image,
				                     .colour = primitive.colour,
				                     .alphaMode = primitive.alphaMode,
				                     .joints = primitive.joints.empty() ? nullptr : primitive.joints.data(),
				                     .material = primitive.material.c_str(),
				                     .secondJoints = primitive.secondJoints.empty() ? nullptr : primitive.secondJoints.data(),
				                     .secondShares = primitive.secondShares.empty() ? nullptr : primitive.secondShares.data()});
			}
		}
		for (size_t i = 0; i < model->submeshes.size(); ++i)
		{
			submeshes.push_back(ModSdkSubmesh {.name = model->submeshes[i].name.c_str(),
			                                   .path = model->submeshes[i].path.c_str(),
			                                   .primitives = primitives[i].data(),
			                                   .primitiveCount = static_cast<uint32_t>(primitives[i].size())});
		}
		std::vector<ModSdkImage> images;
		for (const auto& image : model->images)
		{
			images.push_back(ModSdkImage {.width = image.width, .height = image.height, .rgba = image.rgba.data()});
		}
		std::vector<const char*> joints;
		for (const auto& joint : model->joints)
		{
			joints.push_back(joint.c_str());
		}
		std::vector<ModSdkMaterial> materials;
		for (const auto& material : model->materials)
		{
			materials.push_back(ModSdkMaterial {.name = material.name.c_str(),
			                                    .image = material.image,
			                                    .colour = material.colour,
			                                    .alphaMode = material.alphaMode});
		}
		std::vector<std::string> objectMaterials;
		for (const auto& object : model->objects)
		{
			std::string lines;
			for (const auto& material : object.materials)
			{
				lines += (lines.empty() ? "" : "\n") + material;
			}
			objectMaterials.push_back(std::move(lines));
		}
		std::vector<ModSdkObject> objects;
		for (size_t i = 0; i < model->objects.size(); ++i)
		{
			objects.push_back(ModSdkObject {.name = model->objects[i].name.c_str(), .materials = objectMaterials[i].c_str()});
		}
		std::vector<const char*> warnings;
		for (const auto& warning : model->warnings)
		{
			warnings.push_back(warning.c_str());
		}
		const ModSdkModel given {.submeshes = submeshes.data(),
		                         .submeshCount = static_cast<uint32_t>(submeshes.size()),
		                         .images = images.data(),
		                         .imageCount = static_cast<uint32_t>(images.size()),
		                         .jointNames = joints.empty() ? nullptr : joints.data(),
		                         .jointCount = static_cast<uint32_t>(joints.size()),
		                         .materials = materials.data(),
		                         .materialCount = static_cast<uint32_t>(materials.size()),
		                         .objects = objects.data(),
		                         .objectCount = static_cast<uint32_t>(objects.size()),
		                         .warnings = warnings.data(),
		                         .warningCount = static_cast<uint32_t>(warnings.size()),
		                         .jointFrames = model->jointFrames.empty() ? nullptr : model->jointFrames.data()};
		if (each != nullptr)
		{
			each(&given, context);
		}
		return 0;
	}
	catch (const std::exception& e)
	{
		tell(std::string("the model cannot be imported: ") + e.what());
		return 2;
	}
}

int ModLoader_EachData(const ModLoaderScripts* scripts, ModLoaderDataFn each, void* context) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	int given = 0;
	try
	{
		for (const auto& mod : scripts->mods)
		{
			given += mod_loader::EachData(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return given;
	}
	return given;
}
