/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// Direct3D binds an instanced draw's instance data by semantic alone: bgfx gives the instance's columns i_data0 to
// i_data4 the texture coordinates 7 down to 3, whatever the shader declares, while Vulkan binds them by their place
// after the vertex attributes. An instance column declared at any other semantic reads the vertex buffer on Direct3D
// (meshes blended by their instance's alpha were drawn opaque), and a vertex attribute at those texture coordinates is
// replaced by the instance data.

#include <cstdint>
#include <cstdlib>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "Graphics/GrassField.h"
#include "Graphics/NatureSway.h"
#include "Graphics/PlantLayout.h"
#include "Graphics/ShaderSamplers.h"
#include "ModGrass.h"
#include "ModSdk/ModSdkShaders.h"

#if defined(_WIN32)
// The instanced shaders as the game embeds them, compiled for Direct3D
#include "generated/shaders/dx11/vs_object_hm_instanced.sc.bin.h"
#include "generated/shaders/dx11/vs_object_instanced.sc.bin.h"
#include "generated/shaders/dx11/vs_object_lightmap_instanced.sc.bin.h"
#include "generated/shaders/dx11/vs_object_morph_instanced.sc.bin.h"
#include "generated/shaders/dx11/vs_object_static_instanced.sc.bin.h"
#endif // defined(_WIN32)

namespace
{

/// The source folder, from ctest's environment, else as it was built: a compiler cache shared between worktrees can
/// hand this test an object built in another worktree
std::filesystem::path SourceDir()
{
	if (const auto* dir = std::getenv("OPENBLACK_SOURCE_DIR"); dir != nullptr && *dir != '\0')
	{
		return dir;
	}
	return OPENBLACK_SOURCE_DIR;
}

std::filesystem::path ShaderDir()
{
	return SourceDir() / "assets" / "shaders";
}

std::vector<std::string> Lines(const std::filesystem::path& path)
{
	std::ifstream file(path);
	std::vector<std::string> lines;
	for (std::string line; std::getline(file, line);)
	{
		lines.push_back(line);
	}
	return lines;
}

std::vector<std::string> Words(std::string text)
{
	std::ranges::replace(text, ',', ' ');
	std::istringstream stream(text);
	std::vector<std::string> words;
	for (std::string word; stream >> word;)
	{
		words.push_back(word);
	}
	return words;
}

/// Every input's semantic in the varying definitions, by name: "vec4 i_data0 : TEXCOORD7;" gives i_data0 TEXCOORD7
std::map<std::string, std::string> Semantics()
{
	std::map<std::string, std::string> semantics;
	for (const auto& line : Lines(ShaderDir() / "varying.def.sc"))
	{
		const auto code = line.substr(0, line.find("//"));
		const auto colon = code.find(':');
		if (colon == std::string::npos)
		{
			continue;
		}
		const auto before = Words(code.substr(0, colon));
		const auto after = Words(code.substr(colon + 1));
		if (before.size() < 2 || after.empty())
		{
			continue;
		}
		auto semantic = after.front();
		semantic.erase(std::ranges::remove(semantic, ';').begin(), semantic.end());
		semantics[before.back()] = semantic;
	}
	return semantics;
}

/// Each "$input" line of every vertex shader, with the file it is in
std::vector<std::pair<std::string, std::vector<std::string>>> VertexInputs()
{
	std::vector<std::pair<std::string, std::vector<std::string>>> inputs;
	for (const auto& entry : std::filesystem::directory_iterator(ShaderDir()))
	{
		const auto name = entry.path().filename().string();
		if (!name.starts_with("vs_") || entry.path().extension() != ".sc")
		{
			continue;
		}
		for (const auto& line : Lines(entry.path()))
		{
			if (line.starts_with("$input"))
			{
				inputs.emplace_back(name, Words(line.substr(std::string("$input").size())));
			}
		}
	}
	return inputs;
}

/// The texture coordinates bgfx binds instance column 0 to 4 to on Direct3D
std::string InstanceSemantic(int column)
{
	return "TEXCOORD" + std::to_string(7 - column);
}

TEST(InstanceDataInputs, InstanceColumnsAreAtTheTextureCoordinatesDirect3DBindsThemTo)
{
	const auto semantics = Semantics();
	for (int column = 0; column < 5; ++column)
	{
		const auto name = "i_data" + std::to_string(column);
		ASSERT_TRUE(semantics.contains(name)) << name;
		EXPECT_EQ(semantics.at(name), InstanceSemantic(column)) << name;
	}
}

TEST(InstanceDataInputs, InstancedShadersTakeNoVertexAttributeWhereTheInstanceDataGoes)
{
	const auto semantics = Semantics();
	std::set<std::string> instanceSemantics;
	for (int column = 0; column < 5; ++column)
	{
		instanceSemantics.insert(InstanceSemantic(column));
	}

	const auto inputs = VertexInputs();
	ASSERT_FALSE(inputs.empty());
	for (const auto& [file, names] : inputs)
	{
		const bool instanced = std::ranges::any_of(names, [](const auto& name) { return name.starts_with("i_data"); });
		std::set<std::string> taken;
		for (const auto& name : names)
		{
			ASSERT_TRUE(semantics.contains(name)) << file << ": " << name;
			const auto& semantic = semantics.at(name);
			// Two inputs at one semantic are one input on Direct3D
			EXPECT_TRUE(taken.insert(semantic).second) << file << ": " << name << " shares " << semantic;
			if (instanced && !name.starts_with("i_data"))
			{
				EXPECT_FALSE(instanceSemantics.contains(semantic))
				    << file << ": " << name << " is at " << semantic << ", which the instance data replaces";
			}
		}
	}
}

#if defined(_WIN32)
// bgfx's ids of the vertex attributes
constexpr uint16_t k_Colour0 = 0x0005;
constexpr uint16_t k_TexCoord1 = 0x0011;
constexpr uint16_t k_TexCoord7 = 0x0017;

bool Takes(const std::vector<uint16_t>& attributes, uint16_t attribute)
{
	return std::ranges::find(attributes, attribute) != attributes.end();
}

/// A compiled instanced shader and the instance columns its source takes
struct InstancedBinary
{
	std::span<const uint8_t> binary;
	int columns;
};

TEST(InstanceDataInputs, CompiledForDirect3DEveryInstanceColumnIsInstanceData)
{
	// The temple's lightmap shader takes only the first four columns: it has no fifth to bind, so its binary has no
	// fourth texture coordinate either
	const std::map<std::string, InstancedBinary> binaries {
	    {"vs_object_hm_instanced", {.binary = vs_object_hm_instanced_dx11, .columns = 5}},
	    {"vs_object_instanced", {.binary = vs_object_instanced_dx11, .columns = 5}},
	    {"vs_object_static_instanced", {.binary = vs_object_static_instanced_dx11, .columns = 5}},
	    {"vs_object_lightmap_instanced", {.binary = vs_object_lightmap_instanced_dx11, .columns = 4}},
	    {"vs_object_morph_instanced", {.binary = vs_object_morph_instanced_dx11, .columns = 5}},
	};
	for (const auto& [name, instanced] : binaries)
	{
		const auto attributes = openblack::graphics::shader_samplers::ReadVertexAttributes(instanced.binary);
		ASSERT_TRUE(attributes.has_value()) << name;
		// None of them takes a vertex colour: the fifth column read from one is the vertex buffer's first bytes
		EXPECT_FALSE(Takes(*attributes, k_Colour0)) << name;
		for (int column = 0; column < instanced.columns; ++column)
		{
			EXPECT_TRUE(Takes(*attributes, static_cast<uint16_t>(k_TexCoord7 - column)))
			    << name << " lacks instance column " << column;
		}
	}
}

TEST(InstanceDataInputs, CompiledForDirect3DTheLightmapCoordinatesAreAVertexAttributeOfTheirOwn)
{
	const auto attributes = openblack::graphics::shader_samplers::ReadVertexAttributes(vs_object_lightmap_instanced_dx11);
	ASSERT_TRUE(attributes.has_value());
	EXPECT_TRUE(Takes(*attributes, k_TexCoord1));
}
#endif // defined(_WIN32)

} // namespace

// The mods' grass shader (the Serapeum Library's) holds as many pictures as the engine imports and draws the cards the
// engine makes a tuft of: its numbers are the engine's
TEST(InstanceDataInputs, TheGrassShaderHoldsThePicturesAndCardsTheEngineMakes)
{
	const auto path = SourceDir() / "examples" / "mods" / "serapeum_library" / "shaders" / "vs_grass.sc";
	std::string text;
	for (const auto& line : Lines(path))
	{
		text += line + "\n";
	}
	ASSERT_FALSE(text.empty()) << path.string();
	std::smatch pictures;
	ASSERT_TRUE(std::regex_search(text, pictures, std::regex(R"(uniform vec4 u_grassPictures\[(\d+)\])")));
	// three pictures a row, the catch-all's and the liked rows'
	EXPECT_EQ(std::stoul(pictures[1].str()),
	          openblack::mod_grass::k_MostPictures * (openblack::mod_habitat::k_MostShaderRows + 1));
	std::smatch cards;
	ASSERT_TRUE(std::regex_search(text, cards, std::regex(R"(#define k_Cards (\d+)\.0f)")));
	EXPECT_EQ(std::stoul(cards[1].str()), openblack::graphics::grass_field::k_Cards);
}

// The field's CPU twin (grass_field::FieldHash, TuftOf, PatchAt, KeptShare) is vs_grass.sc's step for step: the
// shader's hash, its use of it, its patches and its tussocks are these lines, their numbers grass_field's (k_FieldPeak
// 1.5, the tussocks' 2.5 m cells and 0.8 pull)
TEST(InstanceDataInputs, TheGrassFieldsCpuTwinIsTheShadersHashAndUse)
{
	// the tufts' shader and its field's include
	const auto shaders = SourceDir() / "examples" / "mods" / "serapeum_library" / "shaders";
	std::vector<std::string> lines = Lines(shaders / "vs_grass.sc");
	for (const char* name : {"grass_field.sh"})
	{
		const auto more = Lines(shaders / name);
		lines.insert(lines.end(), more.begin(), more.end());
	}
	std::vector<std::string> trimmed;
	for (auto line : lines)
	{
		if (!line.empty() && line.back() == '\r')
		{
			line.pop_back();
		}
		const auto first = line.find_first_not_of(" \t");
		trimmed.push_back(first == std::string::npos ? std::string() : line.substr(first));
	}
	for (const std::string_view expected : {
	         "p = fract(p * vec3(0.1031f, 0.1030f, 0.0973f));",
	         "p += dot(p, p.yxz + 33.33f);",
	         "return fract((p.xxy + p.yxx) * p.zyx);",
	         "vec3 first = FieldHash(vec3(square, 1.0f));",
	         "vec3 second = FieldHash(vec3(square, 2.0f));",
	         "vec3 third = FieldHash(vec3(square, 3.0f));",
	         "vec2 place = (square + first.xy) * u_grassField.z;",
	         "float turn = first.z * 6.28318530718f;",
	         "float heightDraw = 0.5f * (second.x + third.y);",
	         "float patchSize = PatchSize(patchHere, u_grassPatches.x, u_grassKind.w);",
	         "vec4 clump = vec4(mix(rowOf.x, rowOf.y, heightDraw) * patchSize, mix(u_grassRanges.z, u_grassRanges.w, "
	         "second.y),",
	         "min(floor(PictureDraw(second.z, patchHere) * rowOf.z), max(rowOf.z - 1.0f, 0.0f)), third.x);",
	         "return clamp(draw + 0.3f * (contrast - 0.5f), 0.0f, 0.9999f);",
	         "float patchHere = PatchAt(place);",
	         "#define k_FieldPeak 1.5f",
	         "return 0.15f * PatchNoise(xz, 1.7f, 7.0f, vec2(0.9205048535f, 0.3907311285f)) +",
	         "0.45f * PatchNoise(xz, 6.1f, 8.0f, vec2(0.7986355100f, 0.6018150232f)) +",
	         "0.4f * PatchNoise(xz, 23.3f, 9.0f, vec2(0.4848096202f, 0.8746197071f));",
	         "vec2 turn = vec2(0.8746197071f, 0.4848096202f);",
	         "vec2 at = vec2(turn.x * xz.x + turn.y * xz.y, -turn.y * xz.x + turn.x * xz.y) / 2.5f;",
	         "vec2 centre = other + FieldHash(vec3(other, 11.0f)).xy;",
	         "vec2 moved = mix(at, nearest, pull) * 2.5f;",
	         "float pullDraw = FieldHash(vec3(square, 4.0f)).x;",
	         "place = ClusterPull(place, u_grassPatches.y * pullDraw);",
	         "float contrast = smoothstep(0.0f, 1.0f, patchValue);",
	         "return (1.0f + clumping * (2.0f * contrast - 1.0f)) / k_FieldPeak;",
	         "bool dropped = third.z >= KeptShare(patchHere, u_grassField.w);",
	         "return mix(mix(a, b, w.x), mix(c, d, w.x), w.y);",
	         "vec2 at = vec2(turn.x * xz.x + turn.y * xz.y, -turn.y * xz.x + turn.x * xz.y) / size;",
	         "vec2 w = f * f * (3.0f - 2.0f * f);",
	         "float a = FieldHash(vec3(cell, stream)).x;",
	         "float b = FieldHash(vec3(cell + vec2(1.0f, 0.0f), stream)).x;",
	         "float c = FieldHash(vec3(cell + vec2(0.0f, 1.0f), stream)).x;",
	         "float d = FieldHash(vec3(cell + vec2(1.0f, 1.0f), stream)).x;",
	         "float distance = dot(offset, offset);",
	         "return vec2(turn.x * moved.x - turn.y * moved.y, turn.y * moved.x + turn.x * moved.y);",
	         "return mix(leastSize, 2.0f - leastSize, contrast) * scale;",
	     })
	{
		EXPECT_NE(std::ranges::find(trimmed, std::string(expected)), trimmed.end()) << expected;
	}
	static_assert(openblack::graphics::grass_field::k_FieldPeak == 1.5f);
	static_assert(openblack::graphics::grass_field::k_ClusterCell == 2.5f);
	static_assert(openblack::graphics::grass_field::k_ClusterPull == 0.8f);
	static_assert(openblack::graphics::grass_field::k_PictureBias == 0.3f);
	static_assert(openblack::graphics::grass_field::k_MostClumping == 0.5f);
}

namespace
{
/// What a shader and the shaders it includes (by their quoted names, from its own folder, the Serapeum Library's or the
/// base's) declare: its uniforms ("vec4 u_name", "vec4 u_name[8]") and samplers ("s_name:stage"), through the
/// #ifdef / #ifndef / #else / #endif of the names it #defines
struct Declared
{
	std::set<std::string> uniforms;
	std::set<std::string> samplers;
};
void DeclaredBy(const std::filesystem::path& path, std::set<std::string>& defined, std::set<std::filesystem::path>& seen,
                Declared& out)
{
	if (!seen.insert(path).second)
	{
		return;
	}
	const auto library = SourceDir() / "examples" / "mods" / "serapeum_library" / "shaders";
	const std::regex uniform(R"(^\s*uniform\s+vec4\s+(\w+)(\[(\d+)\])?\s*;)");
	const std::regex sampler(R"(^\s*SAMPLER2D(ARRAY)?\((\w+),\s*(\d+)\))");
	const std::regex define(R"(^\s*#define\s+(\w+)\s*$)");
	const std::regex condition(R"(^\s*#(ifdef|ifndef)\s+(\w+))");
	std::vector<bool> taking;
	const auto on = [&taking] { return std::ranges::all_of(taking, [](bool t) { return t; }); };
	for (auto line : Lines(path))
	{
		if (!line.empty() && line.back() == '\r')
		{
			line.pop_back();
		}
		std::smatch m;
		if (std::regex_search(line, m, condition))
		{
			const bool is = defined.contains(m[2].str());
			taking.push_back(m[1].str() == "ifdef" ? is : !is);
			continue;
		}
		if (line.find("#else") != std::string::npos && !taking.empty())
		{
			taking.back() = !taking.back();
			continue;
		}
		if (line.find("#endif") != std::string::npos && !taking.empty())
		{
			taking.pop_back();
			continue;
		}
		if (!on())
		{
			continue;
		}
		if (std::regex_search(line, m, define))
		{
			defined.insert(m[1].str());
		}
		else if (std::regex_search(line, m, uniform))
		{
			out.uniforms.insert("vec4 " + m[1].str() + (m[2].matched ? "[" + m[3].str() + "]" : ""));
		}
		else if (std::regex_search(line, m, sampler))
		{
			out.samplers.insert(m[2].str() + ":" + m[3].str());
		}
		else if (const auto at = line.find("#include \""); at != std::string::npos)
		{
			const auto from = at + std::string_view("#include \"").size();
			const auto name = line.substr(from, line.find('"', from) - from);
			// as the build's include path: the file's own folder, the library's, then the base's and the habitat mod's
			// (OPENBLACK_MOD_SHADER_INCLUDE_DIRS)
			for (const auto& folder :
			     {path.parent_path(), library, ShaderDir(), SourceDir() / "examples" / "mods" / "habitat" / "shaders"})
			{
				if (std::filesystem::exists(folder / name))
				{
					DeclaredBy(folder / name, defined, seen, out);
					break;
				}
			}
		}
	}
}
Declared DeclaredBy(const std::filesystem::path& path)
{
	std::set<std::string> defined;
	std::set<std::filesystem::path> seen;
	Declared out;
	DeclaredBy(path, defined, seen, out);
	return out;
}
std::set<std::string> SplitList(std::string_view list, std::string_view separators)
{
	std::set<std::string> out;
	std::string item;
	for (const char c : list)
	{
		if (separators.find(c) != std::string_view::npos)
		{
			if (const auto first = item.find_first_not_of(' '); first != std::string::npos)
			{
				out.insert(item.substr(first));
			}
			item.clear();
		}
		else
		{
			item += c;
		}
	}
	if (const auto first = item.find_first_not_of(' '); first != std::string::npos)
	{
		out.insert(item.substr(first));
	}
	return out;
}
} // namespace

// The SDK's list of the programs the game makes from the Serapeum Library's shaders is what those shaders declare: the
// grass's uniforms and samplers those of vs_grass.sc and fs_grass.sc with their includes, and a program in the base
// land's place those its fragment shader declares beyond the base land's (fs_terrain.sc), so the list cannot drift from
// the shaders it describes
TEST(InstanceDataInputs, TheSdksShaderListIsWhatTheShadersDeclare)
{
	const auto library = SourceDir() / "examples" / "mods" / "serapeum_library" / "shaders";
	for (const auto& program : k_ModSdkShaderPrograms)
	{
		Declared declared;
		if (program.vertex == "vs_terrain")
		{
			declared = DeclaredBy(library / (std::string(program.fragment) + ".sc"));
			const auto base = DeclaredBy(ShaderDir() / "fs_terrain.sc");
			std::erase_if(declared.uniforms, [&base](const std::string& u) { return base.uniforms.contains(u); });
			std::erase_if(declared.samplers, [&base](const std::string& u) { return base.samplers.contains(u); });
		}
		else
		{
			for (const auto& file : {std::string(program.vertex), std::string(program.fragment)})
			{
				const auto one = DeclaredBy(library / (file + ".sc"));
				declared.uniforms.insert(one.uniforms.begin(), one.uniforms.end());
				declared.samplers.insert(one.samplers.begin(), one.samplers.end());
			}
		}
		EXPECT_EQ(SplitList(program.uniforms, ";"), declared.uniforms) << program.name;
		EXPECT_EQ(SplitList(program.samplers, " "), declared.samplers) << program.name;
	}
}

// The grass's sway in vs_grass.sc's include is its CPU twin's (graphics::nature_sway): its lines hold the twin's numbers,
// and the tufts' cut-out is the pictures' layout's one constant
TEST(InstanceDataInputs, TheSwaysAndTheCutOutsNumbersAreTheTwins)
{
	const auto library = SourceDir() / "examples" / "mods" / "serapeum_library" / "shaders";
	std::vector<std::string> trimmed;
	for (const char* name : {"nature_sway.sh", "fs_grass.sc"})
	{
		for (auto line : Lines(library / name))
		{
			if (!line.empty() && line.back() == '\r')
			{
				line.pop_back();
			}
			const auto first = line.find_first_not_of(" \t");
			trimmed.push_back(first == std::string::npos ? std::string() : line.substr(first));
		}
	}
	for (const std::string_view expected : {
	         "float lean = min(0.35f, 0.03f * speed) * u_plantWind.w;",
	         "float gust = 0.5f * (1.0f + sin(6.28318530718f * (dot(foot, downwind) / 12.0f - u_plantWind.z)));",
	         "return downwind * (lean * (0.6f + 0.4f * gust) * height);",
	         "if (off >= radius || trail.z >= 4.0f)",
	         "float nearness = (1.0f - off / radius) * (1.0f - max(trail.z, 0.0f) / 4.0f);",
	         "vec2 along = speed > 0.0001f ? (velocity / speed) * min(speed / 10.0f, 1.0f) : vec2(0.0f, 0.0f);",
	         "vec2 bend = (from + along) * (nearness * strength * height * 0.6f);",
	         "float most = height * 0.6f;",
	         "#define k_AlphaCut 0.5f",
	     })
	{
		EXPECT_NE(std::ranges::find(trimmed, std::string(expected)), trimmed.end()) << expected;
	}
	namespace sway = openblack::graphics::nature_sway;
	static_assert(sway::k_MostWindLean == 0.35f);
	static_assert(sway::k_WindLeanPerSpeed == 0.03f);
	static_assert(sway::k_WindGustLength == 12.0f);
	static_assert(sway::k_WindGust == 0.4f);
	static_assert(sway::k_HandBendHeight == 4.0f);
	static_assert(sway::k_HandFullSpeed == 10.0f);
	static_assert(sway::k_MostBend == 0.6f);
	static_assert(openblack::graphics::plant_layers::k_Cutout == 0.5f);
}
