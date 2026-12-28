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
#include <array>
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

#include <bimg/encode.h>
#include <bx/allocator.h>
#include <bx/error.h>

#include "Animation.h"
#include "LoadOrder.h"
#include "LuaScripts.h"
#include "ModManifest.h"
#include "ModSdkModel.h"
#include "ModSdkScripts.h"
#include "ModText.h"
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
/// A file's text: empty when it is not there; none when it is there but cannot be read (held by another program)
std::optional<std::string> ReadIfThere(const std::filesystem::path& path)
{
	std::error_code error;
	if (!std::filesystem::exists(path, error))
	{
		return error ? std::nullopt : std::optional<std::string>(std::string {});
	}
	std::ifstream file(path, std::ios::binary);
	if (!file)
	{
		return std::nullopt;
	}
	std::string text {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
	if (file.bad())
	{
		return std::nullopt;
	}
	return text;
}

/// Writes a file whole: into `<file>.tmp`, then renamed over it, so a stop half way never leaves it cut short
bool WriteReplacing(const std::filesystem::path& path, std::string_view text)
{
	auto temporary = path;
	temporary += ".tmp";
	{
		std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
		file << text;
		file.close();
		if (!file)
		{
			std::error_code ignored;
			std::filesystem::remove(temporary, ignored);
			return false;
		}
	}
	std::error_code error;
	std::filesystem::rename(temporary, path, error);
	if (error)
	{
		std::filesystem::remove(temporary, error);
		return false;
	}
	return true;
}

std::string ReadText(const std::filesystem::path& path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file)
	{
		return {};
	}
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/// A mod's manifest, its mod.txt, when it reads and belongs to the folder (its id is its folder's name). Nothing, with
/// why in `why` when it is given, when the folder's manifest does not read or names another id (and `why` empty when
/// it has none)
std::optional<mod_loader::Manifest> ManifestOf(const std::filesystem::path& modFolder, std::string* why = nullptr)
{
	std::error_code error;
	std::string problem;
	std::optional<mod_loader::Manifest> manifest;
	if (const auto txt = modFolder / mod_loader::k_ManifestFile; std::filesystem::is_regular_file(txt, error))
	{
		manifest = mod_loader::ReadModTxt(ReadText(txt), problem);
	}
	if (manifest.has_value() && !mod_loader::BelongsToFolder(*manifest, modFolder.filename().string()))
	{
		problem = "its id " + manifest->id + " is not its folder's name, " + modFolder.filename().string();
		manifest.reset();
	}
	if (!manifest.has_value() && why != nullptr)
	{
		*why = problem;
	}
	return manifest;
}

/// Why a mod whose manifest does not read is refused; none for one that reads
ModRefusal UnreadableReason(const mod_loader::Manifest& manifest)
{
	return manifest.unreadable.empty() ? ModRefusal {}
	                                   : ModRefusal {.kind = ModRefusalKind::Unreadable, .detail = manifest.unreadable};
}

/// What is wrong with a mod's folder, one message a line: its layout's problems (mod_loader::LayoutProblems)
std::string ProblemsOf(const std::filesystem::path& modFolder, const mod_loader::Manifest& manifest)
{
	// a manifest that does not read is said as the mod's refusal, and its folder is not looked at
	if (!manifest.unreadable.empty())
	{
		return {};
	}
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
	for (const auto& problem : mod_loader::LayoutProblems(entries, previewSize))
	{
		problems += problem;
		problems += '\n';
	}
	// what is wrong with the files of the mod's code, tests and assets folders, in their paths' order
	std::vector<std::string> files;
	for (const std::string_view folder : {"scripts", "tests", "assets"})
	{
		for (const auto& entry : std::filesystem::recursive_directory_iterator(modFolder / folder, error))
		{
			std::error_code isFile;
			if (entry.is_regular_file(isFile))
			{
				files.push_back(entry.path().lexically_relative(modFolder).generic_string());
			}
		}
	}
	for (const auto& problem : mod_loader::FolderFileProblems(files))
	{
		problems += problem;
		problems += '\n';
	}
	// what is wrong in the mod's translations, file by file in their names' order
	std::vector<std::filesystem::path> textFiles;
	for (const auto& entry : std::filesystem::directory_iterator(modFolder / mod_loader::k_TextFolder, error))
	{
		textFiles.push_back(entry.path());
	}
	std::ranges::sort(textFiles);
	for (const auto& file : textFiles)
	{
		const auto name = file.filename().string();
		const auto code = file.stem().string();
		if (file.extension() != mod_loader::k_TextExtension || !mod_loader::IsLanguageCode(code))
		{
			problems += "text/" + name + " is not a language's text file (text/<language>.txt), ignored\n";
			continue;
		}
		std::vector<std::string> warnings;
		static_cast<void>(mod_loader::ParseModText(ReadText(file), warnings));
		for (const auto& warning : warnings)
		{
			problems += "text/" + name + ": " + warning + '\n';
		}
	}
	return problems;
}

/// The mods of the folder, by their folder names' order; with `unread`, why the folder could not be listed whole (a
/// folder another program holds for a moment), empty when it was
std::vector<std::pair<std::string, mod_loader::Manifest>> ModsOf(const std::filesystem::path& folder,
                                                                 std::string* unread = nullptr)
{
	std::vector<std::pair<std::string, mod_loader::Manifest>> mods;
	std::error_code error;
	std::filesystem::directory_iterator it(folder, error);
	if (error && unread != nullptr)
	{
		*unread = error.message();
	}
	for (const std::filesystem::directory_iterator end; !error && it != end; it.increment(error))
	{
		const auto& entry = *it;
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
		std::string why;
		if (auto manifest = ManifestOf(entry.path(), &why); manifest.has_value())
		{
			mods.emplace_back(std::move(name), std::move(*manifest));
		}
		else if (!why.empty())
		{
			// a manifest that does not read is listed, refused with why, so its author sees it on the Mods page
			mods.emplace_back(name, mod_loader::Manifest {.id = name, .name = name, .unreadable = std::move(why)});
		}
	}
	if (error && unread != nullptr && unread->empty())
	{
		*unread = error.message();
	}
	std::ranges::sort(mods, {}, &std::pair<std::string, mod_loader::Manifest>::first);
	return mods;
}

/// The switched-on folders of enabled.txt
std::set<std::string> EnabledOf(const std::filesystem::path& folder,
                                const std::vector<std::pair<std::string, mod_loader::Manifest>>& mods)
{
	auto enabled = mod_loader::ParseEnabled(ReadText(folder / mod_loader::k_EnabledFile));
	// the libraries a switched-on mod requires are on with it, whether the Mods tab switched them on or not
	std::map<std::string, mod_loader::InstalledMod> installed;
	for (const auto& [name, manifest] : mods)
	{
		installed.emplace(name, mod_loader::InstalledMod {.library = manifest.library, .required = manifest.requiredMods});
	}
	return mod_loader::WithRequiredLibraries(std::move(enabled), installed);
}

/// Whether a mod's folder holds scripts: a settings.lua, a data.lua or a control.lua
bool HasScripts(const std::filesystem::path& modFolder)
{
	std::error_code error;
	return std::filesystem::is_regular_file(modFolder / "settings.lua", error) ||
	       std::filesystem::is_regular_file(modFolder / "data.lua", error) ||
	       std::filesystem::is_regular_file(modFolder / "control.lua", error);
}

/// The files a mod replaces, below its replace/ folder, with forward slashes
std::vector<std::string> ReplacedFiles(const std::filesystem::path& modFolder)
{
	const auto root = modFolder / mod_loader::k_ReplaceFolder;
	std::vector<std::string> files;
	std::error_code error;
	for (std::filesystem::recursive_directory_iterator entry(root, error), end; !error && entry != end; entry.increment(error))
	{
		std::error_code isFile;
		if (!entry->is_regular_file(isFile))
		{
			continue;
		}
		files.push_back(entry->path().lexically_relative(root).generic_string());
	}
	std::ranges::sort(files);
	return files;
}

/// The switched-on mods of the folder that load, in their load order, each with its folder's name (its id) and its
/// manifest; and those refused, each with why (docs/wiki/sdk/mods.md#load-order)
struct Planned
{
	std::vector<std::pair<std::string, mod_loader::Manifest>> order;
	std::map<std::string, ModRefusal> refused;
	/// why the mods folder could not be listed whole, empty when it was (ModsOf)
	std::string unread;
};

Planned PlanOf(const std::filesystem::path& folder)
{
	std::string unread;
	auto mods = ModsOf(folder, &unread);
	const auto enabled = EnabledOf(folder, mods);
	std::map<std::string, mod_loader::Manifest> manifests;
	std::vector<mod_loader::LoadCandidate> candidates;
	for (auto& [name, manifest] : mods)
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
		const bool scripts = HasScripts(folder / name);
		if (!manifest.unreadable.empty())
		{
			candidate.refused = UnreadableReason(manifest);
		}
		else if (scripts && manifest.api != k_ModSdkApiLevel)
		{
			candidate.refused = {.kind = ModRefusalKind::ApiLevel,
			                     .range = std::to_string(k_ModSdkApiLevel),
			                     .version = std::to_string(manifest.api)};
		}
		else if (manifest.online == mod_loader::OnlineRole::Client)
		{
			// a client mod's role is checked: it must not change play (D28)
			if (auto why = mod_loader::RoleRefusal(true, scripts, manifest.affectsPlay, ReplacedFiles(folder / name));
			    why.has_value())
			{
				candidate.refused = std::move(*why);
			}
		}
		candidates.push_back(std::move(candidate));
		manifests.emplace(name, std::move(manifest));
	}
	auto plan = mod_loader::PlanLoadOrder(candidates);
	Planned planned {.refused = std::move(plan.refused), .unread = std::move(unread)};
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
		const auto mods = ModsOf(folder);
		const auto enabled = EnabledOf(folder, mods);
		const auto planned = PlanOf(folder);
		if (each != nullptr)
		{
			for (const auto& [name, manifest] : mods)
			{
				const auto problems = ProblemsOf(folder / name, manifest);
				std::string required;
				for (const auto& entry : manifest.requiredMods)
				{
					required += entry;
					required += '\n';
				}
				const auto planRefused = planned.refused.find(name);
				// a manifest that does not read says why whether the mod is switched on or not
				const auto unreadable = UnreadableReason(manifest);
				const ModRefusal refusal = unreadable.Refused()                   ? unreadable
				                           : planRefused != planned.refused.end() ? planRefused->second
				                                                                  : ModRefusal {};
				const auto refused = ModRefusalText(refusal);
				const ModLoaderModInfo info {.folder = name.c_str(),
				                             .name = manifest.name.c_str(),
				                             .version = manifest.version.c_str(),
				                             .author = manifest.author.c_str(),
				                             .enabled = enabled.contains(name) ? 1 : 0,
				                             .id = manifest.id.c_str(),
				                             .problems = problems.c_str(),
				                             .refused = refused.c_str(),
				                             .online = static_cast<int>(manifest.online),
				                             .description = manifest.description.c_str(),
				                             .website = manifest.website.c_str(),
				                             .license = manifest.license.c_str(),
				                             .required = required.c_str(),
				                             .library = manifest.library ? 1 : 0,
				                             .onlineGiven = manifest.onlineGiven ? 1 : 0,
				                             .refusedKind = static_cast<uint32_t>(refusal.kind),
				                             .refusedId = refusal.id.c_str(),
				                             .refusedRange = refusal.range.c_str(),
				                             .refusedVersion = refusal.version.c_str(),
				                             .refusedDetail = refusal.detail.c_str()};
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
		// a file there that cannot be read is never written over: the switch is refused, the list kept as it is
		const auto text = ReadIfThere(path);
		if (!text.has_value())
		{
			return static_cast<int>(ModLoaderSetResult::CannotWrite);
		}
		const auto switched = mod_loader::SwitchedEnabled(text, modFolder, enabled != 0);
		if (!switched.has_value())
		{
			return static_cast<int>(ModLoaderSetResult::Kept);
		}
		return static_cast<int>(WriteReplacing(path, *switched) ? ModLoaderSetResult::Kept : ModLoaderSetResult::CannotWrite);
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
				each(mod_loader::ReplaceRoot(name).c_str(), context);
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
		// a mods folder that could not be listed whole loads what it gave, and says so (no mod gone without a word)
		if (!planned.unread.empty())
		{
			log("", "the mods folder could not be read whole (" + planned.unread + "): its mods may be missing");
		}
		std::set<std::string> gone;
		for (const auto& [id, why] : planned.refused)
		{
			log(id, "refused: " + ModRefusalText(why));
			gone.insert(id);
		}
		std::vector<std::vector<std::string>> requiredOf;
		for (const auto& [name, manifest] : planned.order)
		{
			if (!HasScripts(folder / name))
			{
				continue;
			}
			if (const auto required = FirstGone(manifest.requiredMods, gone); required.has_value())
			{
				log(name, "refused: " + ModRefusalText({.kind = ModRefusalKind::RequirementRefused, .id = *required}));
				gone.insert(name);
				continue;
			}
			if (auto mod = mod_loader::LoadScriptMod(manifest.id, manifest.version, folder / name, scripts->host,
			                                         scripts->components, manifest.requiredMods, !manifest.affectsPlay);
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
				log(id, "refused: " + ModRefusalText({.kind = ModRefusalKind::RequirementRefused, .id = *required}));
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
			// the time each mod's scripts took since the last turn began is that turn's
			mod_loader::EndTurnStats(*mod);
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

int ModLoader_Modify(ModLoaderScripts* scripts, const char* point, uint32_t thing, int64_t* value) noexcept
{
	if (scripts == nullptr || value == nullptr || point == nullptr)
	{
		return 0;
	}
	int given = 0;
	try
	{
		for (const auto& mod : scripts->mods)
		{
			given |= mod_loader::Modify(*mod, point, thing, *value) ? 1 : 0;
		}
	}
	catch (const std::exception&)
	{
		// a mod's error is caught by its own protected call; only the library running out of memory comes here
	}
	return given;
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

int ModLoader_RunTests(ModLoaderScripts* scripts, ModLoaderTestFn each, void* context) noexcept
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
			ran += mod_loader::RunTests(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return ran;
	}
	return ran;
}

int ModLoader_EachLoadStep(const ModLoaderScripts* scripts, ModLoaderLoadStepFn each, void* context) noexcept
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
			given += mod_loader::EachLoadStep(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return given;
	}
	return given;
}

int ModLoader_RunLoadStep(ModLoaderScripts* scripts, const char* modId, int step, uint32_t* done, uint32_t* total) noexcept
{
	if (scripts == nullptr || modId == nullptr || done == nullptr || total == nullptr)
	{
		return -1;
	}
	try
	{
		for (const auto& mod : scripts->mods)
		{
			if (mod_loader::IdOf(*mod) == modId)
			{
				return mod_loader::RunLoadStep(*mod, step, *done, *total);
			}
		}
	}
	catch (const std::exception&)
	{
		// a mod's error is caught by its own protected call; only the library running out of memory comes here
	}
	return -1;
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

int ModLoader_DecodePng(const uint8_t* bytes, size_t size, ModLoaderPictureFn each, void* context) noexcept
{
	try
	{
		const auto picture = bytes != nullptr ? mod_loader::DecodePng({bytes, size}) : std::nullopt;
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

int ModLoader_EncodeBc(const uint8_t* rgba, uint32_t width, uint32_t height, int alpha, ModLoaderBytesFn each,
                       void* context) noexcept
{
	try
	{
		if (rgba == nullptr || width == 0 || height == 0 || width > 16384 || height > 16384)
		{
			return 1;
		}
		const auto format = alpha != 0 ? bimg::TextureFormat::BC3 : bimg::TextureFormat::BC1;
		const size_t blockBytes = alpha != 0 ? 16 : 8;
		std::vector<uint8_t> blocks(static_cast<size_t>((width + 3) / 4) * ((height + 3) / 4) * blockBytes);
		bx::DefaultAllocator allocator;
		bx::Error error;
		bimg::imageEncodeFromRgba8(&allocator, blocks.data(), rgba, width, height, 1, format, bimg::Quality::Default, &error);
		if (!error.isOk())
		{
			return 1;
		}
		if (each != nullptr)
		{
			each(blocks.data(), blocks.size(), context);
		}
		return 0;
	}
	catch (const std::exception&)
	{
		return 1;
	}
}

int ModLoader_ModTexts(const char* modsFolder, const char* modFolder, const char* language, ModLoaderTextFn each,
                       void* context) noexcept
{
	try
	{
		if (modFolder == nullptr || language == nullptr || !mod_loader::IsModFolderName(modFolder) ||
		    !mod_loader::IsLanguageCode(language) || !IsRead(modsFolder))
		{
			return -1;
		}
		const auto folder = std::filesystem::path(modsFolder) / modFolder / mod_loader::k_TextFolder;
		const auto textsOf = [&folder](std::string_view code) {
			std::vector<std::string> warnings;
			return mod_loader::ParseModText(ReadText(folder / (std::string(code) + std::string(mod_loader::k_TextExtension))),
			                                warnings);
		};
		const auto texts = mod_loader::MergeTexts(textsOf(language), textsOf(mod_loader::k_FallbackLanguage));
		if (each != nullptr)
		{
			for (const auto& [key, value] : texts)
			{
				each(key.c_str(), value.c_str(), context);
			}
		}
		return static_cast<int>(texts.size());
	}
	catch (const std::exception&)
	{
		return -1;
	}
}

int ModLoader_EachRole(const ModLoaderScripts* scripts, ModLoaderRoleFn each, void* context) noexcept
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
			given += mod_loader::EachRole(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return given;
	}
	return given;
}

int ModLoader_EachGroundWords(const ModLoaderScripts* scripts, ModLoaderGroundWordsFn each, void* context) noexcept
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
			given += mod_loader::EachGroundWords(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return given;
	}
	return given;
}

int ModLoader_EachAmbience(const ModLoaderScripts* scripts, ModLoaderAmbienceFn each, void* context) noexcept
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
			given += mod_loader::EachAmbience(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return given;
	}
	return given;
}

int ModLoader_ReadSound(const char* modsFolder, const char* modFolder, const char* path, ModLoaderBytesFn each,
                        void* context) noexcept
{
	try
	{
		if (modsFolder == nullptr || modFolder == nullptr || path == nullptr || !mod_loader::IsModFolderName(modFolder) ||
		    !mod_loader::IsAssetFile(path))
		{
			return 1;
		}
		const auto file = std::filesystem::path(modsFolder) / modFolder / (std::string(path) + ".mp3");
		std::error_code error;
		if (!std::filesystem::is_regular_file(file, error))
		{
			return 1;
		}
		const auto text = ReadText(file);
		if (each != nullptr)
		{
			each(reinterpret_cast<const uint8_t*>(text.data()), text.size(), context);
		}
		return 0;
	}
	catch (const std::exception&)
	{
		return 1;
	}
}

int ModLoader_ImportImage(const char* modsFolder, const char* modFolder, const char* path, ModLoaderPictureFn each,
                          void* context) noexcept
{
	try
	{
		if (modsFolder == nullptr || modFolder == nullptr || path == nullptr || !mod_loader::IsModFolderName(modFolder) ||
		    !mod_loader::IsAssetFile(path))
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

int ModLoader_ImageSize(const char* modsFolder, const char* modFolder, const char* path, uint32_t* width,
                        uint32_t* height) noexcept
{
	try
	{
		if (modsFolder == nullptr || modFolder == nullptr || path == nullptr || width == nullptr || height == nullptr ||
		    !mod_loader::IsModFolderName(modFolder) || !mod_loader::IsAssetFile(path))
		{
			return 1;
		}
		const auto file = std::filesystem::path(modsFolder) / modFolder / (std::string(path) + ".png");
		std::ifstream in(file, std::ios::binary);
		if (!in)
		{
			return 1;
		}
		// the signature, then the first chunk, IHDR: its length and name, then its width and height, big-endian
		std::array<uint8_t, 24> header {};
		in.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()));
		constexpr std::array<uint8_t, 8> k_Signature = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
		if (in.gcount() != static_cast<std::streamsize>(header.size()) ||
		    !std::equal(k_Signature.begin(), k_Signature.end(), header.begin()) || header[12] != 'I' || header[13] != 'H' ||
		    header[14] != 'D' || header[15] != 'R')
		{
			return 2;
		}
		const auto bigEndian = [&header](size_t at) {
			return (static_cast<uint32_t>(header[at]) << 24U) | (static_cast<uint32_t>(header[at + 1]) << 16U) |
			       (static_cast<uint32_t>(header[at + 2]) << 8U) | header[at + 3];
		};
		*width = bigEndian(16);
		*height = bigEndian(20);
		return 0;
	}
	catch (const std::exception&)
	{
		return 2;
	}
}

int ModLoader_ImportAnimation(const char* modsFolder, const char* modFolder, const char* path, ModLoaderAnimationFn each,
                              void* context) noexcept
{
	try
	{
		if (modsFolder == nullptr || modFolder == nullptr || path == nullptr || !mod_loader::IsModFolderName(modFolder) ||
		    !mod_loader::IsAssetFile(path))
		{
			return 1;
		}
		const auto file = std::filesystem::path(modsFolder) / modFolder / (std::string(path) + ".gif");
		std::error_code error;
		if (!std::filesystem::is_regular_file(file, error))
		{
			return 1;
		}
		const auto text = ReadText(file);
		const auto animation = mod_loader::DecodeGif({reinterpret_cast<const uint8_t*>(text.data()), text.size()});
		if (!animation.has_value())
		{
			return 2;
		}
		if (each != nullptr)
		{
			each(animation->atlas.width, animation->atlas.height, animation->atlas.rgba.data(), animation->frameWidth,
			     animation->frameHeight, animation->columns, animation->frames, animation->delays.data(), context);
		}
		return 0;
	}
	catch (const std::exception&)
	{
		return 2;
	}
}

int ModLoader_EachModStop(const ModLoaderScripts* scripts, ModLoaderModStopFn each, void* context) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	int given = 0;
	for (const auto& mod : scripts->mods)
	{
		if (const auto stop = mod_loader::StopOf(*mod); stop.has_value())
		{
			if (each != nullptr)
			{
				each(mod_loader::IdOf(*mod).c_str(), stop->reason, stop->turn, mod_loader::LookOnlyOf(*mod) ? 1 : 0, context);
			}
			++given;
		}
	}
	return given;
}

void ModLoader_ClearStops(ModLoaderScripts* scripts) noexcept
{
	if (scripts == nullptr)
	{
		return;
	}
	for (auto& mod : scripts->mods)
	{
		mod_loader::ClearStop(*mod);
		mod_loader::SetTurnLeft(*mod, mod_loader::k_TurnBudget);
	}
}

int ModLoader_EachTurnLeft(const ModLoaderScripts* scripts, ModLoaderTurnLeftFn each, void* context) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	int given = 0;
	for (const auto& mod : scripts->mods)
	{
		if (const auto left = mod_loader::TurnLeftOf(*mod); left != mod_loader::k_TurnBudget)
		{
			if (each != nullptr)
			{
				each(mod_loader::IdOf(*mod).c_str(), left, context);
			}
			++given;
		}
	}
	return given;
}

int ModLoader_SetTurnLeft(ModLoaderScripts* scripts, const char* modId, int64_t left) noexcept
{
	if (scripts == nullptr || modId == nullptr)
	{
		return 0;
	}
	for (auto& mod : scripts->mods)
	{
		if (mod_loader::IdOf(*mod) == modId)
		{
			mod_loader::SetTurnLeft(*mod, left);
			return 1;
		}
	}
	return 0;
}

int ModLoader_StopMod(ModLoaderScripts* scripts, const char* modId, int reason, uint32_t turn) noexcept
{
	if (scripts == nullptr || modId == nullptr)
	{
		return 0;
	}
	for (auto& mod : scripts->mods)
	{
		if (mod_loader::IdOf(*mod) == modId)
		{
			mod_loader::StopFromSave(*mod, reason, turn);
			return 1;
		}
	}
	return 0;
}

int ModLoader_EachModProbe(const ModLoaderScripts* scripts, ModLoaderModProbeFn each, void* context) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	int given = 0;
	for (const auto& mod : scripts->mods)
	{
		const auto probe = mod_loader::ProbeOf(*mod);
		if (each != nullptr)
		{
			each(mod_loader::IdOf(*mod).c_str(), &probe, context);
		}
		++given;
	}
	return given;
}

int ModLoader_EachModStats(const ModLoaderScripts* scripts, ModLoaderModStatsFn each, void* context) noexcept
{
	if (scripts == nullptr)
	{
		return 0;
	}
	int given = 0;
	for (const auto& mod : scripts->mods)
	{
		const auto stats = mod_loader::StatsOf(*mod);
		if (each != nullptr)
		{
			each(mod_loader::IdOf(*mod).c_str(), stats.averageMicros, stats.mostMicros, stats.memoryKiB, context);
		}
		++given;
	}
	return given;
}

int ModLoader_EachListObject(const ModLoaderScripts* scripts, ModLoaderListObjectFn each, void* context) noexcept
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
			given += mod_loader::EachListObject(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return given;
	}
	return given;
}

int ModLoader_EachPresetValue(const ModLoaderScripts* scripts, ModLoaderPresetValueFn each, void* context) noexcept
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
			given += mod_loader::EachPresetValue(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return given;
	}
	return given;
}

int ModLoader_EachListPreview(const ModLoaderScripts* scripts, ModLoaderListPreviewFn each, void* context) noexcept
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
			given += mod_loader::EachListPreview(*mod, each, context);
		}
	}
	catch (const std::exception&)
	{
		return given;
	}
	return given;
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
		    !mod_loader::IsAssetFile(path))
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
				                     .secondShares = primitive.secondShares.empty() ? nullptr : primitive.secondShares.data(),
				                     .alphaCutoff = primitive.alphaCutoff});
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
			                                    .alphaMode = material.alphaMode,
			                                    .alphaCutoff = material.alphaCutoff});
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
