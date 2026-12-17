/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModsReport.h"

#include <ctime>

#include <array>
#include <fstream>
#include <string>
#include <system_error>

#include "Common/MachineClock.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "Locator.h"
#include "ModLoaderStatus.h"
#include "ModSetHash.h"
#include "ModSettingsFile.h"
#include "generated/ModSdk/ModSdkVersion.h"

using namespace openblack;

std::vector<mod_conflicts::Conflict> mods_report::Conflicts()
{
	if (!Locator::modLoader::has_value())
	{
		return {};
	}
	auto claims = Locator::modLoader::value().fileClaims;
	if (Locator::modScripts::has_value())
	{
		const auto data = Locator::modScripts::value().DataClaims();
		claims.insert(claims.end(), data.begin(), data.end());
	}
	return mod_conflicts::Find(claims);
}

std::string mods_report::LineOf(const mod_conflicts::Conflict& conflict, std::string_view mod)
{
	std::string others;
	for (const auto& other : conflict.mods)
	{
		if (other != mod)
		{
			others += (others.empty() ? "" : ", ") + other;
		}
	}
	return "overrides " + conflict.thing + ", also changed by " + others + "; " + conflict.Winner() + " wins by load order";
}

std::vector<mod_log::ModReport> mods_report::Current()
{
	std::vector<mod_log::ModReport> reports;
	if (!Locator::modLoader::has_value())
	{
		return reports;
	}
	const auto* scripts = Locator::modScripts::has_value() ? &Locator::modScripts::value() : nullptr;
	const auto settings = scripts != nullptr ? scripts->Settings() : std::vector<ecs::systems::ModSetting> {};
	const auto stats = scripts != nullptr ? scripts->ScriptStats() : std::vector<ecs::systems::ModScriptStats> {};
	const auto conflicts = Conflicts();
	for (const auto& mod : Locator::modLoader::value().mods)
	{
		auto& report = reports.emplace_back(mod_log::ModReport {.id = mod.id, .name = mod.name, .version = mod.version});
		if (!mod.refused.empty())
		{
			report.state = "refused, " + mod.refused;
		}
		else
		{
			report.state = mod.active ? "on" : (mod.enabled ? "on from the next start" : "off");
		}
		for (const auto& setting : settings)
		{
			if (setting.mod == mod.id && setting.kind != k_ModSdkHeading)
			{
				report.settings.push_back(setting.name + " = " +
				                          mod_settings::TextOf(setting.value, setting.kind, setting.choices));
			}
		}
		if (scripts != nullptr)
		{
			for (const auto& kind : scripts->Plants())
			{
				if (kind.mod == mod.id)
				{
					report.things.push_back("plant kind " + kind.id);
					++report.plantKinds;
				}
			}
			for (const auto& variant : scripts->Variants())
			{
				if (variant.mod == mod.id)
				{
					report.things.push_back("variant " + variant.id + " (" + variant.table + ")");
				}
			}
		}
		for (const auto& conflict : mod_conflicts::Of(conflicts, mod.id))
		{
			report.conflicts.push_back(LineOf(conflict, mod.id));
		}
		for (const auto& stat : stats)
		{
			if (stat.mod == mod.id)
			{
				report.hasStats = true;
				report.averageMicros = stat.averageMicros;
				report.mostMicros = stat.mostMicros;
				report.memoryKiB = stat.memoryKiB;
			}
		}
	}
	return reports;
}

bool mods_report::Write(const std::filesystem::path& path)
{
	if (!Locator::modLoader::has_value())
	{
		return false;
	}
	const auto reports = Current();
	std::ofstream file(path, std::ios::binary | std::ios::trunc);
	file << "mod set " << mod_set::HexOf(Locator::modLoader::value().setHash) << "\n";
	file << mod_log::ReportText(reports, Locator::modLoader::value().log, false);
	file << mod_log::CostText(mod_log::CostRows(reports));
	return static_cast<bool>(file);
}

mod_log::StatusOfMod mods_report::StatusOf(const ModLoaderMod& mod)
{
	if (!Locator::modLoader::has_value())
	{
		return {};
	}
	return mod_log::StatusOf(mod.enabled, mod.active, mod.refused, Locator::modLoader::value().log.Of(mod.id));
}

bool mods_report::WriteProfileReport(const std::filesystem::path& profileFolder)
{
	if (!Locator::modLoader::has_value() || !Locator::modLoader::value().folderRead)
	{
		return false;
	}
	const auto& status = Locator::modLoader::value();
	std::vector<mod_log::ProfileMod> mods;
	for (const auto& mod : status.mods)
	{
		mods.push_back({.id = mod.id, .version = mod.version, .enabled = mod.enabled, .status = StatusOf(mod)});
	}
	// the date as the game reads the machine's clock (a check run's fixed one)
	const auto now = static_cast<std::time_t>(machine_clock::UnixTime());
	std::tm local {};
#ifdef _WIN32
	localtime_s(&local, &now);
#else
	localtime_r(&now, &local);
#endif
	std::array<char, 32> date {};
	std::array<char, 32> stamp {};
	std::strftime(date.data(), date.size(), "%Y-%m-%d %H:%M", &local);
	std::strftime(stamp.data(), stamp.size(), "%Y%m%d_%H%M%S", &local);
	const auto versions = std::string("game: openblack   sdk: ") + std::string(k_ModSdkVersion) + "   loader: ModLoader.dll " +
	                      std::to_string(status.version);
	const auto text = mod_log::ProfileReportText(date.data(), versions, mods, status.log);
	std::error_code error;
	std::filesystem::create_directories(profileFolder, error);
	{
		std::ofstream file(profileFolder / mod_log::k_ReportFile, std::ios::binary | std::ios::trunc);
		file << text;
		if (!file)
		{
			return false;
		}
	}
	const auto copies = profileFolder / "mods_reports";
	std::filesystem::create_directories(copies, error);
	const std::string made = std::string("mods_report_") + stamp.data() + ".txt";
	std::ofstream(copies / made, std::ios::binary | std::ios::trunc) << text;
	std::vector<std::string> existing;
	for (std::filesystem::directory_iterator it(copies, error), end; !error && it != end; it.increment(error))
	{
		const auto name = it->path().filename().string();
		if (name.starts_with("mods_report_") && name.ends_with(".txt"))
		{
			existing.push_back(name);
		}
	}
	for (const auto& old : mod_log::CopiesToDelete(existing, made))
	{
		std::filesystem::remove(copies / old, error);
	}
	return true;
}
