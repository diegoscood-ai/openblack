/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <memory>
#include <string>

#include "ModSdk/ModSdkModel.h"
#include "ModSdk/ModSdkScripts.h"

namespace openblack
{

/// The mod loader library's functions for the mods' scripts, found at start-up, with the library held loaded for as
/// long as they are used
struct ModScriptsLibrary
{
	ModLoaderStartScriptsFn start {nullptr};
	ModLoaderScriptModCountFn count {nullptr};
	ModLoaderRunTurnFn runTurn {nullptr};
	ModLoaderStopScriptsFn stop {nullptr};
	ModLoaderEachScriptModFn eachMod {nullptr};
	ModLoaderEachComponentFn eachComponent {nullptr};
	ModLoaderSaveRecordsFn saveRecords {nullptr};
	ModLoaderClearRecordsFn clearRecords {nullptr};
	ModLoaderLoadRecordFn loadRecord {nullptr};
	ModLoaderEachSettingFn eachSetting {nullptr};
	ModLoaderEachListPreviewFn eachListPreview {nullptr};
	ModLoaderEachPresetValueFn eachPresetValue {nullptr};
	ModLoaderEachListObjectFn eachListObject {nullptr};
	ModLoaderEachModStatsFn eachModStats {nullptr};
	ModLoaderEachModProbeFn eachModProbe {nullptr};
	ModLoaderEachModStopFn eachModStop {nullptr};
	ModLoaderStopModFn stopMod {nullptr};
	ModLoaderClearStopsFn clearStops {nullptr};
	ModLoaderEachTurnLeftFn eachTurnLeft {nullptr};
	ModLoaderSetTurnLeftFn setTurnLeft {nullptr};
	ModLoaderSetSettingFn setSetting {nullptr};
	ModLoaderImportModelFn importModel {nullptr};
	ModLoaderEachDataFn eachData {nullptr};
	ModLoaderWantsEventFn wantsEvent {nullptr};
	ModLoaderRunEventFn runEvent {nullptr};
	ModLoaderImportImageFn importImage {nullptr};
	ModLoaderImageSizeFn imageSize {nullptr};
	ModLoaderImportAnimationFn importAnimation {nullptr};
	ModLoaderEachAmbienceFn eachAmbience {nullptr};
	ModLoaderEachRoleFn eachRole {nullptr};
	ModLoaderEachGroundWordsFn eachGroundWords {nullptr};
	ModLoaderReadSoundFn readSound {nullptr};
	ModLoaderDecideFn decide {nullptr};
	ModLoaderModifyFn modify {nullptr};
	ModLoaderEachLoadStepFn eachLoadStep {nullptr};
	ModLoaderRunLoadStepFn runLoadStep {nullptr};
	/// Keeps the library loaded
	std::shared_ptr<void> keep;
	/// The mods folder the scripts are read from
	std::string modsFolder;
};

} // namespace openblack
