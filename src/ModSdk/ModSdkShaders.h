/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <array>
#include <string_view>

// The mods' shader programs as the game draws them (the Serapeum Library's shaders, docs/wiki/sdk/shaders.md): each program's
// shaders, the uniforms the game sets, the samplers it binds and the instance rows it gives. This header is part of the SDK's
// version (its hash, CMakeModules/GenerateModSdkVersion.cmake): a change to what the game gives a mod shader changes
// the version, and the Serapeum Library's shaders built for another version do not activate. The shaders' sources must read
// exactly these.

/// A program the game makes on demand from the Serapeum Library's shader builds
struct ModSdkShaderProgram
{
	std::string_view name;
	std::string_view vertex;
	std::string_view fragment;
	/// the uniforms the game sets for it, as the shaders declare them ("vec4 u_name", "vec4 u_name[8]")
	std::string_view uniforms;
	/// the samplers it binds, by stage ("s_name:stage")
	std::string_view samplers;
	/// the vertex inputs, the instance rows i_data0.. among them
	std::string_view inputs;
};

inline constexpr std::array<ModSdkShaderProgram, 4> k_ModSdkShaderPrograms = {{
    {.name = "Plant",
     .vertex = "vs_plant",
     .fragment = "fs_plant",
     .uniforms = "vec4 u_plantGround; vec4 u_plantRight; vec4 u_plantView; vec4 u_plantPrints; vec4 u_plantThin; "
                 "vec4 u_plantShape; vec4 u_plantCutout; vec4 u_plantNight; vec4 u_plantHand[8]; vec4 u_plantHandMove[8]; "
                 "vec4 u_plantHandBend; vec4 u_plantWind",
     .samplers = "s_diffuse:0 s_tint:1 s_landLightTable:2 s_landCells:3 s_plantGround:4",
     .inputs = "a_position i_data0 i_data1 i_data2 i_data3"},
    {.name = "PlantPreview",
     .vertex = "vs_plant_preview",
     .fragment = "fs_plant_preview",
     .uniforms = "vec4 u_previewWind",
     .samplers = "s_diffuse:0",
     .inputs = "a_position i_data0 i_data1 i_data2"},
    {.name = "PlantMesh",
     .vertex = "vs_plant_mesh",
     .fragment = "fs_object",
     .uniforms = "the base model shader's (vs_object, fs_object) and vec4 u_plantPrints; vec4 u_plantView; "
                 "vec4 u_plantThin; vec4 u_plantMesh; vec4 u_plantHand[8]; vec4 u_plantHandMove[8]; "
                 "vec4 u_plantHandBend; vec4 u_plantWind",
     .samplers = "the base model shader's (s_landLightTable:3 s_landCells:4 and its others)",
     .inputs = "a_position a_texcoord0 a_normal a_indices i_data0 i_data1 i_data2 i_data3 i_data4"},
    {.name = "Critter",
     .vertex = "vs_critter",
     .fragment = "fs_plant",
     .uniforms = "vec4 u_critterRight; vec4 u_critterUp; vec4 u_critterView; vec4 u_plantCutout; vec4 u_plantShape; "
                 "vec4 u_plantNight",
     .samplers = "s_diffuse:0 s_tint:1 s_landLightTable:2 s_landCells:3",
     .inputs = "a_position i_data0 i_data1 i_data2 i_data3"},
}};
