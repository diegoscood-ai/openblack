/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <optional>

#include <entt/entity/entity.hpp>

namespace openblack::ecs::feature_build
{

/// The built percentage of a Feature, the CHL property 22 BUILT_PERCENTAGE: Land 1's
/// TheMissionaries sets the ArkDryDock to 0.2 and TheMissionariesBuildingBoat adds 0.03 a hammer blow.

/// The built percentage of a multi-map fixed object, 1 for anything else. Features and mobile statics (0 until a
/// script sets it) keep it here: nothing when the object is some other multi-map fixed object (Abode...).
[[nodiscard]] std::optional<float> GetBuiltPercentage(entt::entity entity);

/// Sets the percentage to the value, 0 when below 0 or not a number; at >= 1 the object is built (the percentage
/// becomes 1; a mobile static's blocks are painted again). Then the town's building list, which a Feature or a static
/// never has. False when the object is neither a Feature nor a mobile static.
///
/// The draw: only the ArkDryDock (feature info 69) draws as a building while not built; the rest would use a
/// building site, which Features never have. While it holds, the model is drawn partly built
/// (physics::PartialBuild) at min(percent built, percent repaired = 1 when not built), and nothing at 0.
bool SetBuiltPercentage(entt::entity entity, float value);

/// The partly built model a Feature draws (its own, made by physics::PartialBuild) out of the mesh cache as the
/// Feature goes, whatever takes it away (a destroy, or the registry's reset as a saved game loads, which publishes it
/// for every Feature): connected once per registry (entt's sink::connect disconnects the same listener first)
void ConnectBuiltMeshListener();

/// Test hook OPENBLACK_TEST_BUILT_PERCENTAGE="p": Land 1's ArkDryDock where TheMissionaries makes it, at p
void RunDebugHook();

} // namespace openblack::ecs::feature_build
