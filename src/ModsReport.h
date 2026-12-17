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
#include <string>
#include <string_view>
#include <vector>

#include "ModConflicts.h"
#include "ModLog.h"

/// The mods as the debug Mods window and mods_report.txt show them, from the mod loader's status and the mods' scripts
/// (docs/wiki/sdk/mods.md#the-mods-debug-window); none without the mod loader
namespace openblack
{
struct ModLoaderMod;
}

namespace openblack::mods_report
{

[[nodiscard]] std::vector<mod_log::ModReport> Current();
/// What two switched-on mods both change: the files they replace and the original's rows' fields their data stages
/// edit, in the load order (mod_conflicts::Find)
[[nodiscard]] std::vector<mod_conflicts::Conflict> Conflicts();
/// A conflict's line for a mod in it, in English: "overrides X, also changed by Y; Z wins by load order"
[[nodiscard]] std::string LineOf(const mod_conflicts::Conflict& conflict, std::string_view mod);
/// The report's text (mod_log::ReportText) written to the path; false when there is no mod loader or it cannot be
/// written
bool Write(const std::filesystem::path& path);

/// A listed mod's status now (mod_log::StatusOf over its switch, whether it runs, its refusal and its log lines)
[[nodiscard]] mod_log::StatusOfMod StatusOf(const ModLoaderMod& mod);
/// The profile's report (mod_log::ProfileReportText) written at a start into `<profile>/mods_report.txt`, and a dated
/// copy into `<profile>/mods_reports/`, of which the last mod_log::k_ReportCopies are kept; false when there is no
/// mod loader or the mods folder is not read. Local only: it is never sent anywhere
bool WriteProfileReport(const std::filesystem::path& profileFolder);

} // namespace openblack::mods_report
