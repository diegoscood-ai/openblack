/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "CameraZoneSystem.h"

#include <cstring>

#include <algorithm>
#include <exception>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <entt/core/hashed_string.hpp>
#include <spdlog/spdlog.h>

#include "Camera/CameraZones.h"
#include "Camera/PlayerCameraScript.h"
#include "FileSystem/FileSystemInterface.h"
#include "Locator.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack;
using namespace openblack::ecs::systems;

namespace
{
/// The camera zone file read once into the resources; none when it can't be read
const player_camera::ZoneFileRead* ReadOnce(std::string_view name)
{
	if (!Locator::resources::has_value() || !Locator::filesystem::has_value())
	{
		return nullptr;
	}
	auto& zones = Locator::resources::value().GetCameraZones();
	const auto id = entt::hashed_string((std::string("camera/zones/") + std::string(name)).c_str()).value();
	if (!zones.Contains(id))
	{
		std::vector<uint8_t> bytes;
		try
		{
			auto& fileSystem = Locator::filesystem::value();
			bytes = resources::LoadBlob(Locator::resources::value().GetBlobs(),
			                            fileSystem.FindPath(fileSystem.GetPath<filesystem::Path::Data>() /
			                                                player_camera::k_ZoneFolder / std::string(name)));
		}
		catch (const std::exception&)
		{
			return nullptr;
		}
		zones.Load(id, resources::CameraZoneLoader::FromBufferTag {}, bytes);
	}
	return &*zones.Handle(id);
}
} // namespace

bool CameraZoneSystem::SetZones(std::string_view fileName)
{
	// The zones set before go first, so a file that can't be read leaves none
	_zones = {};
	_fileName.clear();
	const auto* file = ReadOnce(fileName);
	if (file == nullptr)
	{
		if (const auto logger = spdlog::get("scripting"); logger != nullptr)
		{
			SPDLOG_LOGGER_ERROR(logger, "Couldn't load zone file-{}", fileName);
		}
		return false;
	}
	_zones = FromFile(file->zone);
	_fileName = std::string(fileName);
	// A readout for the log (the game channel at debug): the zones a script set
	if (const auto logger = spdlog::get("game"); logger != nullptr && logger->should_log(spdlog::level::debug))
	{
		logger->debug("Camera zones set from {}: {}", fileName, camera_zones::Describe(_zones));
	}
	return true;
}

void CameraZoneSystem::ClearMap()
{
	_zones = camera_zones::AfterMapClear(std::move(_zones));
	_fileName.clear();
	// A readout for the log (the game channel at debug): the zones the map's clear leaves
	if (const auto logger = spdlog::get("game"); logger != nullptr && logger->should_log(spdlog::level::debug))
	{
		logger->debug("Camera zones after the map's clear: {}", camera_zones::Describe(_zones));
	}
}

void CameraZoneSystem::Restore(camera_zones::Zones zones)
{
	_zones = std::move(zones);
	_fileName.clear();
	// A readout for the log (the game channel at debug): the zones a saved game put back
	if (const auto logger = spdlog::get("game"); logger != nullptr && logger->should_log(spdlog::level::debug))
	{
		logger->debug("Camera zones loaded: {}", camera_zones::Describe(_zones));
	}
}

void CameraZoneSystem::ClearForScriptsRestart()
{
	_zones = {};
	_fileName.clear();
}

camera_zones::Zones CameraZoneSystem::FromFile(const player_camera::Zone& file)
{
	camera_zones::Zones zones {
	    // A script's zones are always kept to, whatever the file says
	    .exclusionsOn = true,
	    .fenceOn = true,
	    .useMaxAltitude = file.useMaxAltitude != 0,
	    .useHeightAboveLand = file.useHeightAboveLand != 0,
	    .maxAltitude = file.maxAltitude,
	    .heightAboveLand = file.heightAboveLand,
	    .fence = file.forceFieldPoints,
	};
	// An exclusion record as the game keeps one: two links and an id, then its middle, radius, height, kind and whether it
	// goes with the map
	for (const auto& exclusion : file.exclusions)
	{
		zones.exclusions.push_back(camera_zones::ExclusionOf(exclusion.bytes));
	}
	return zones;
}

CameraZoneSystem::CameraZoneSystem()
{
	_forceField.StartForceField(particles::LightSheet::k_ForceFieldRgb, particles::LightSheet::k_ForceFieldHeight,
	                            particles::LightSheet::k_ForceFieldPoints);
}

void CameraZoneSystem::PulseForceField(const glm::vec3& at)
{
	_forceField.PulseForceField(at, particles::LightSheet::k_ForceFieldPulseRadius);
	// what the Camera debug panel shows of it, for the runs' logs
	const auto lit = std::span(_forceField.Strengths()).first(_forceField.Points().size());
	SPDLOG_LOGGER_DEBUG(spdlog::get("game"), "Force field: pulsed at ({:.1f}, {:.1f}), {} points, brightest {:.3f}", at.x, at.z,
	                    lit.size(), lit.empty() ? 0.0f : std::ranges::max(lit));
}

void CameraZoneSystem::UpdateForceField(float seconds)
{
	if (!_zones.fenceOn)
	{
		return;
	}
	_forceField.SetForceFieldPoints(_zones.fence);
	_forceField.Update(seconds);
}

particles::LightSheet* CameraZoneSystem::GetForceField()
{
	return _zones.fenceOn ? &_forceField : nullptr;
}
