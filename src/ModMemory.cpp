/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModMemory.h"

#include <algorithm>
#include <format>

using namespace openblack;

namespace
{
constexpr double k_Mb = 1024.0 * 1024.0;

std::string Mb(uint64_t bytes)
{
	return std::format("{:.1f} MB", static_cast<double>(bytes) / k_Mb);
}

std::string Mb(int64_t bytes)
{
	return bytes > 0 ? Mb(static_cast<uint64_t>(bytes)) : std::string("n/a");
}
} // namespace

memory_stats::Sample mod_memory::PeakOf(const memory_stats::Sample& a, const memory_stats::Sample& b)
{
	auto peak = b;
	peak.workingSet = std::max(a.workingSet, b.workingSet);
	peak.peakWorkingSet = std::max(a.peakWorkingSet, b.peakWorkingSet);
	peak.privateBytes = std::max(a.privateBytes, b.privateBytes);
	peak.gpuUsed = std::max(a.gpuUsed, b.gpuUsed);
	peak.textures = std::max(a.textures, b.textures);
	peak.renderTargets = std::max(a.renderTargets, b.renderTargets);
	peak.vertexBuffers = std::max(a.vertexBuffers, b.vertexBuffers);
	peak.indexBuffers = std::max(a.indexBuffers, b.indexBuffers);
	peak.dynamicVertexBuffers = std::max(a.dynamicVertexBuffers, b.dynamicVertexBuffers);
	peak.dynamicIndexBuffers = std::max(a.dynamicIndexBuffers, b.dynamicIndexBuffers);
	peak.landLodKept = std::max(a.landLodKept, b.landLodKept);
	peak.landLodPeak = std::max(a.landLodPeak, b.landLodPeak);
	peak.hasProcess = a.hasProcess || b.hasProcess;
	return peak;
}

std::vector<std::string> mod_memory::Rows(const memory_stats::Sample& now, const memory_stats::Sample& peak,
                                          std::span<const ModUse> mods)
{
	std::vector<std::string> rows;
	rows.push_back(now.hasProcess ? std::format("RAM: working set {} (peak {}), private {} (peak {})", Mb(now.workingSet),
	                                            Mb(peak.workingSet), Mb(now.privateBytes), Mb(peak.privateBytes))
	                              : std::string("RAM: n/a"));
	rows.push_back(std::format("VRAM: textures {} (peak {}), targets {} (peak {})", Mb(now.textures), Mb(peak.textures),
	                           Mb(now.renderTargets), Mb(peak.renderTargets)));
	rows.push_back(std::format("GPU: {} of {}", Mb(now.gpuUsed), Mb(now.gpuMax)));
	rows.push_back(std::format("Static buffers: {} / {} vertex, {} / {} index", now.vertexBuffers, now.maxVertexBuffers,
	                           now.indexBuffers, now.maxIndexBuffers));
	rows.push_back(std::format("Dynamic buffers: {} / {} vertex, {} / {} index, land LOD kept {}, peak {}",
	                           now.dynamicVertexBuffers, now.maxDynamicVertexBuffers, now.dynamicIndexBuffers,
	                           now.maxDynamicIndexBuffers, now.landLodKept, now.landLodPeak));
	for (const auto& mod : mods)
	{
		rows.push_back(mod.id + ": " + (mod.bytes.has_value() ? Mb(*mod.bytes) : std::string("-")) +
		               (mod.what.empty() ? std::string {} : " (" + mod.what + ")"));
	}
	return rows;
}

std::string mod_memory::LogLine(std::string_view when, std::span<const std::string> rows)
{
	std::string line = "Mods: memory " + std::string(when) + ": ";
	for (size_t i = 0; i < rows.size(); ++i)
	{
		line += (i > 0 ? "; " : "") + rows[i];
	}
	return line;
}
