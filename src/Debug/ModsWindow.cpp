/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModsWindow.h"

#include <string>

#include <imgui.h>

#include "Locator.h"
#include "ModLoaderStatus.h"
#include "ModSetHash.h"
#include "ModsReport.h"

using namespace openblack;
using namespace openblack::debug::gui;

namespace
{
ImVec4 ColourOf(mod_log::Severity severity)
{
	switch (severity)
	{
	case mod_log::Severity::Error:
		return {1.0f, 0.45f, 0.4f, 1.0f};
	case mod_log::Severity::Warning:
		return {1.0f, 0.85f, 0.4f, 1.0f};
	default:
		return {0.85f, 0.85f, 0.85f, 1.0f};
	}
}

void DrawLines(const mod_log::Buffer& log, const std::string& mod, bool errorsOnly)
{
	for (const auto& line : log.Of(mod, errorsOnly))
	{
		ImGui::PushStyleColor(ImGuiCol_Text, ColourOf(line.severity));
		ImGui::TextWrapped("%s", line.text.c_str());
		ImGui::PopStyleColor();
	}
	if (const auto dropped = log.DroppedOf(mod); dropped > 0)
	{
		ImGui::TextDisabled("(%zu older lines dropped)", dropped);
	}
}
} // namespace

ModsWindow::ModsWindow() noexcept
    : Window("Mods", ImVec2(620.0f, 640.0f))
{
}

void ModsWindow::Draw() noexcept
{
	if (!Locator::modLoader::has_value())
	{
		ImGui::TextUnformatted("No mod loader");
		return;
	}
	auto& status = Locator::modLoader::value();
	const auto reports = mods_report::Current();
	ImGui::Checkbox("Errors only", &_errorsOnly);
	ImGui::SameLine();
	if (ImGui::Button("Copy to clipboard"))
	{
		ImGui::SetClipboardText(("mod set " + mod_set::HexOf(status.setHash) + "\n" +
		                         mod_log::ReportText(reports, status.log, _errorsOnly) +
		                         mod_log::CostText(mod_log::CostRows(reports)))
		                            .c_str());
	}
	ImGui::SameLine();
	if (ImGui::Button("Write mods_report.txt"))
	{
		_written = mods_report::Write(status.reportPath) ? "written to " + status.reportPath.generic_string()
		                                                 : "cannot write " + status.reportPath.generic_string();
	}
	if (!_written.empty())
	{
		ImGui::TextDisabled("%s", _written.c_str());
	}
	ImGui::TextUnformatted(status.result.c_str());
	// the running mods' set as one number, what an online game's players must share
	ImGui::Text("Mod set %s", mod_set::HexOf(status.setHash).c_str());
	ImGui::Separator();
	// each mod's cost, the costliest first; a mod over 1 ms a turn on average in the errors' colour
	if (const auto costs = mod_log::CostRows(reports);
	    !costs.empty() &&
	    ImGui::CollapsingHeader("Cost (ms a turn: the scripts run on the game's turns)", ImGuiTreeNodeFlags_DefaultOpen))
	{
		if (ImGui::BeginTable("mod costs", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit))
		{
			for (const auto* title : {"mod", "average", "most", "Lua KiB", "plant kinds"})
			{
				ImGui::TableSetupColumn(title);
			}
			ImGui::TableHeadersRow();
			for (const auto& cost : costs)
			{
				ImGui::TableNextRow();
				if (cost.slow)
				{
					ImGui::PushStyleColor(ImGuiCol_Text, ColourOf(mod_log::Severity::Error));
				}
				ImGui::TableNextColumn();
				ImGui::Text("%s%s", cost.id.c_str(), cost.slow ? " (slow)" : "");
				ImGui::TableNextColumn();
				ImGui::Text("%.3f ms", cost.averageMicros / 1000.0);
				ImGui::TableNextColumn();
				ImGui::Text("%.3f ms", cost.mostMicros / 1000.0);
				ImGui::TableNextColumn();
				ImGui::Text("%.1f", cost.memoryKiB);
				ImGui::TableNextColumn();
				ImGui::Text("%zu (%.0f%%)", cost.plantKinds, cost.kindShare * 100.0);
				if (cost.slow)
				{
					ImGui::PopStyleColor();
				}
			}
			ImGui::EndTable();
		}
	}
	// the memory the game and its mods hold, sampled once a second (mod_memory::Rows)
	if (status.memory.lastSeconds >= 0.0 &&
	    ImGui::CollapsingHeader("Memory (refreshed each second, peaks since the land loaded)", ImGuiTreeNodeFlags_DefaultOpen))
	{
		for (const auto& row : mod_memory::Rows(status.memory.last, status.memory.peak, status.memory.mods))
		{
			ImGui::TextUnformatted(row.c_str());
		}
	}
	for (const auto& report : reports)
	{
		const auto errors = status.log.ErrorsOf(report.id);
		const auto heading = report.name + " " + report.version + " (" + report.id + "): " + report.state +
		                     (errors > 0 ? ", " + std::to_string(errors) + " errors" : std::string {}) + "###" + report.id;
		if (errors > 0)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, ColourOf(mod_log::Severity::Error));
		}
		const bool open = ImGui::CollapsingHeader(heading.c_str());
		if (errors > 0)
		{
			ImGui::PopStyleColor();
		}
		if (!open)
		{
			continue;
		}
		ImGui::Indent();
		for (const auto& setting : report.settings)
		{
			ImGui::Text("setting %s", setting.c_str());
		}
		for (const auto& thing : report.things)
		{
			ImGui::Text("has %s", thing.c_str());
		}
		if (report.hasStats)
		{
			ImGui::Text("scripts %.1f us a turn on average, %.1f at most; Lua memory %.1f KiB", report.averageMicros,
			            report.mostMicros, report.memoryKiB);
		}
		DrawLines(status.log, report.id, _errorsOnly);
		ImGui::Unindent();
	}
	if (ImGui::CollapsingHeader("The mod loader"))
	{
		DrawLines(status.log, "", _errorsOnly);
	}
}
