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
	/// the uniforms the game sets for it, as the shaders declare them ("vec4 u_name", "vec4 u_name[8]"); for a program
	/// in the base land's place (vertex vs_terrain), those its fragment shader declares beyond the base land's
	std::string_view uniforms;
	/// the samplers it binds, by stage ("s_name:stage")
	std::string_view samplers;
	/// the vertex inputs, the instance rows i_data0.. among them
	std::string_view inputs;
};

inline constexpr std::array<ModSdkShaderProgram, 3> k_ModSdkShaderPrograms = {{
    {.name = "Grass",
     .vertex = "vs_grass",
     .fragment = "fs_grass",
     .uniforms = "vec4 u_grassPictures[24]; vec4 u_grassRows[8]; vec4 u_grassLikes[21]; vec4 u_grassPatches; vec4 u_grassKind; "
                 "vec4 u_grassField; vec4 u_grassRanges; "
                 "vec4 u_plantWind; vec4 u_plantHand[8]; vec4 u_plantHandMove[8]; "
                 "vec4 u_plantHandBend; vec4 u_cellMap; vec4 u_landCellsSide; vec4 u_islandExtent; vec4 u_plantGround; "
                 "vec4 u_haze; vec4 u_hazeColour; vec4 u_grassHabitat; vec4 u_grassSlope; vec4 u_grassBend",
     .samplers = "s_diffuse:0 s_heightmap:1 s_landLightTable:2 s_landCells:3 s_plantGround:4 s_habitat:5 s_habitatWater:6 "
                 "s_habitatPaths:7 s_grassRow1:8 s_grassRow2:9 s_grassRow3:10 s_grassBend:11",
     .inputs = "a_position i_data0"},
    // the walkers' bend texture about the camera, one frame's step (src/Graphics/GrassBend.h), into its own target
    {.name = "GrassBend",
     .vertex = "vs_grass_bend",
     .fragment = "fs_grass_bend",
     .uniforms = "vec4 u_grassBendArea; vec4 u_grassBendFrame; vec4 u_grassBenders[240]",
     .samplers = "s_grassBendLast:0",
     .inputs = "a_position a_texcoord0 a_color0"},
    // a retexture mod's ground at its own size, in the base land's place: what it reads beyond the base land
    {.name = "TerrainDetail",
     .vertex = "vs_terrain",
     .fragment = "fs_terrain_detail",
     .uniforms = "vec4 u_cellMap; vec4 u_detail",
     .samplers = "s11_detailHigh:11 s12_detailLow:12 s13_detailTable:13 s14_detailCells:14 s15_detailNoise:15",
     .inputs = ""},
}};
