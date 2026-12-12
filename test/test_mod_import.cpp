/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ModLoader.h"
#include "ModSdkModel.h"
#include "ModSdkScripts.h"
#include "TestGlb.h"
#include "TestTempFolder.h"

// A mod's .glb model imported by the mod loader library (D15), from a file made in the test
namespace
{
/// What an import gave: a copy of the model's first primitive, and the reason of a failure
struct Imported
{
	uint32_t submeshes {0};
	std::string name;
	std::vector<ModSdkVertex> vertices;
	std::vector<uint16_t> indices;
	uint32_t image {0};
	std::vector<uint16_t> joints;
	std::vector<uint16_t> secondJoints;
	std::vector<float> secondShares;
	std::vector<std::string> jointNames;
	std::vector<float> jointFrames;
	std::string path;
	std::string material;
	std::vector<std::string> materials;
	std::vector<std::string> objects;
	std::vector<std::string> warnings;
	uint32_t images {0};
	std::string reason;
};

void Keep(const ModSdkModel* model, void* context)
{
	auto& kept = *static_cast<Imported*>(context);
	kept.submeshes = model->submeshCount;
	const auto& submesh = model->submeshes[0];
	kept.name = submesh.name;
	const auto& primitive = submesh.primitives[0];
	kept.vertices.assign(primitive.vertices, primitive.vertices + primitive.vertexCount);
	kept.indices.assign(primitive.indices, primitive.indices + primitive.indexCount);
	kept.image = primitive.image;
	if (primitive.joints != nullptr)
	{
		kept.joints.assign(primitive.joints, primitive.joints + primitive.vertexCount);
	}
	if (primitive.secondJoints != nullptr && primitive.secondShares != nullptr)
	{
		kept.secondJoints.assign(primitive.secondJoints, primitive.secondJoints + primitive.vertexCount);
		kept.secondShares.assign(primitive.secondShares, primitive.secondShares + primitive.vertexCount);
	}
	kept.jointNames.assign(model->jointNames, model->jointNames + model->jointCount);
	if (model->jointFrames != nullptr)
	{
		kept.jointFrames.assign(model->jointFrames, model->jointFrames + (static_cast<size_t>(model->jointCount) * 12));
	}
	kept.path = submesh.path;
	kept.material = primitive.material;
	for (uint32_t m = 0; m < model->materialCount; ++m)
	{
		kept.materials.push_back(
		    std::string(model->materials[m].name) + "|" +
		    (model->materials[m].image == k_ModSdkNoImage ? "-" : std::to_string(model->materials[m].image)));
	}
	for (uint32_t o = 0; o < model->objectCount; ++o)
	{
		kept.objects.push_back(std::string(model->objects[o].name) + "|" + model->objects[o].materials);
	}
	kept.warnings.assign(model->warnings, model->warnings + model->warningCount);
	kept.images = model->imageCount;
}

void Tell(const char* line, void* context)
{
	static_cast<Imported*>(context)->reason = line;
}

class ModImportTest: public ::testing::Test
{
protected:
	void SetUp() override
	{
		const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
		_folder = openblack::test::UniqueTempPath(std::string("openblack_mod_import_") + test->name());
		std::filesystem::remove_all(_folder);
		std::filesystem::create_directories(_folder / "looks" / "meshes");
	}
	void TearDown() override { std::filesystem::remove_all(_folder); }

	void WriteModel(const std::string& name, const std::vector<uint8_t>& bytes) const
	{
		std::ofstream file(_folder / "looks" / "meshes" / (name + ".glb"), std::ios::binary);
		file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	}

	int Import(const std::string& path, Imported& imported) const
	{
		return ModLoader_ImportModel(_folder.string().c_str(), "looks", path.c_str(), &Keep, &Tell, &imported);
	}

	std::filesystem::path _folder;
};
} // namespace

TEST_F(ModImportTest, AGlbsTrianglesBecomeTheModelsVerticesAndIndicesPlacedByTheirNode)
{
	WriteModel("house", openblack::test::TriangleGlb("BW_s00_p00", true, 2.0f));
	Imported imported;
	ASSERT_EQ(Import("meshes/house", imported), 0) << imported.reason;
	EXPECT_EQ(imported.submeshes, 1u);
	EXPECT_EQ(imported.name, "BW_s00_p00");
	ASSERT_EQ(imported.vertices.size(), 3u);
	// in the game's axes, z the other way, the corners turned round so that the triangle faces out
	EXPECT_EQ(imported.indices, (std::vector<uint16_t> {0, 2, 1}));
	// the node moved it 2 along x
	EXPECT_FLOAT_EQ(imported.vertices[1].position[0], 3.0f);
	EXPECT_FLOAT_EQ(imported.vertices[2].position[1], 1.0f);
	EXPECT_FLOAT_EQ(imported.vertices[1].texCoord[0], 1.0f);
	EXPECT_FLOAT_EQ(imported.vertices[0].normal[2], -1.0f);
	EXPECT_EQ(imported.image, k_ModSdkNoImage);
	EXPECT_TRUE(imported.joints.empty());
	EXPECT_TRUE(imported.jointNames.empty());
}

TEST_F(ModImportTest, NormalsAreMadeFromTheFacesWhenTheFileHasNone)
{
	WriteModel("flat", openblack::test::TriangleGlb("flat", false, 0.0f));
	Imported imported;
	ASSERT_EQ(Import("meshes/flat", imported), 0) << imported.reason;
	ASSERT_EQ(imported.vertices.size(), 3u);
	for (const auto& vertex : imported.vertices)
	{
		EXPECT_FLOAT_EQ(vertex.normal[0], 0.0f);
		EXPECT_FLOAT_EQ(vertex.normal[1], 0.0f);
		EXPECT_FLOAT_EQ(vertex.normal[2], -1.0f);
	}
}

TEST_F(ModImportTest, AMissingFileOrOneThatIsNoModelIsSaid)
{
	Imported imported;
	EXPECT_EQ(Import("meshes/missing", imported), 1);
	EXPECT_EQ(imported.reason, "meshes/missing.glb is not there");
	EXPECT_EQ(Import("textures/house", imported), 1);
	WriteModel("junk", {1, 2, 3, 4});
	EXPECT_EQ(Import("meshes/junk", imported), 2);
	EXPECT_EQ(imported.reason, "meshes/junk.glb: not a glTF model");
}

TEST_F(ModImportTest, ASkinnedModelGivesItsJointsAndEachVertexsStrongestJoint)
{
	WriteModel("boar", openblack::test::SkinnedTriangleGlb());
	Imported imported;
	ASSERT_EQ(Import("meshes/boar", imported), 0) << imported.reason;
	EXPECT_EQ(imported.jointNames, (std::vector<std::string> {"BW_s00_b000", "BW_s00_b001"}));
	EXPECT_EQ(imported.joints, (std::vector<uint16_t> {0, 0, 1}));
	// the third corner weighs 0.75 on the child and 0.25 on the root: the root is its second joint, with a quarter
	EXPECT_EQ(imported.secondJoints, (std::vector<uint16_t> {k_ModSdkNoJoint, k_ModSdkNoJoint, 0}));
	ASSERT_EQ(imported.secondShares.size(), 3u);
	EXPECT_FLOAT_EQ(imported.secondShares[2], 0.25f);
	EXPECT_FLOAT_EQ(imported.secondShares[0], 0.0f);
	// where the skin binds it: its node's move is not taken
	ASSERT_EQ(imported.vertices.size(), 3u);
	EXPECT_FLOAT_EQ(imported.vertices[1].position[0], 1.0f);
}

TEST_F(ModImportTest, ASkinsInverseBindMatricesGiveEachJointsBindFrameInTheGamesAxes)
{
	WriteModel("boar", openblack::test::SkinnedTriangleGlb(true));
	Imported imported;
	ASSERT_EQ(Import("meshes/boar", imported), 0) << imported.reason;
	ASSERT_EQ(imported.jointFrames.size(), 24u);
	// the first joint at the origin, unturned
	EXPECT_EQ(std::vector<float>(imported.jointFrames.begin(), imported.jointFrames.begin() + 12),
	          (std::vector<float> {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}));
	// the second: its x axis (0, 0, -1) mirrored to (0, 0, 1), its z axis (1, 0, 0) the other way, its origin (0, 1, 2)
	// mirrored to (0, 1, -2)
	const std::vector<float> second {0, 0, 1, 0, 1, 0, -1, 0, 0, 0, 1, -2};
	for (size_t i = 0; i < 12; ++i)
	{
		EXPECT_NEAR(imported.jointFrames[12 + i], second[i], 1e-6f) << i;
	}
	// without the matrices, none
	WriteModel("deer", openblack::test::SkinnedTriangleGlb());
	Imported plain;
	ASSERT_EQ(Import("meshes/deer", plain), 0) << plain.reason;
	EXPECT_TRUE(plain.jointFrames.empty());
}

TEST_F(ModImportTest, AModularPacksCatalogGivesItsObjectsMaterialsAndTheirImages)
{
	WriteModel("cart", openblack::test::TriangleGlb("Barrel_A_P1", true, 0.0f));
	{
		std::ofstream(_folder / "looks" / "meshes" / "modular_catalog.json", std::ios::binary)
		    << R"({"format": "bw-modular-catalog", "version": 1,
		  "objects": [{"name": "Barrel_A_P1", "available_materials": ["Wood", "Iron"]}],
		  "materials": {"Wood": {"name": "Wood", "textures": ["Wood"], "pbr": {"base_color": [1, 0.5, 0, 1]}},
		                "Iron": {"name": "Iron", "textures": ["Iron"]},
		                "Again": {"name": "Again", "textures": ["Wood"]}},
		  "images": {"Wood": {"file": "textures/wood.png"}, "Iron": {"file": "textures/iron.png"}},
		  "warnings": ["No se pudo extraer la imagen: Ristra_3.png"]})";
		std::filesystem::create_directories(_folder / "looks" / "meshes" / "textures");
		constexpr std::array<uint8_t, 70> k_Png = {
		    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00,
		    0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x15, 0xc4, 0x89, 0x00, 0x00, 0x00,
		    0x0d, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xfc, 0xcf, 0xc0, 0x50, 0x0f, 0x00, 0x04, 0x85, 0x01, 0x80,
		    0x84, 0xa9, 0x8c, 0x21, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};
		std::ofstream png(_folder / "looks" / "meshes" / "textures" / "wood.png", std::ios::binary);
		png.write(reinterpret_cast<const char*>(k_Png.data()), static_cast<std::streamsize>(k_Png.size()));
	}
	Imported imported;
	ASSERT_EQ(Import("meshes/cart", imported), 0) << imported.reason;
	EXPECT_EQ(imported.path, "Barrel_A_P1");
	EXPECT_EQ(imported.objects, (std::vector<std::string> {"Barrel_A_P1|Wood\nIron"}));
	// the image of a file read once, a missing one none
	EXPECT_EQ(imported.materials, (std::vector<std::string> {"Wood|0", "Iron|-", "Again|0"}));
	EXPECT_EQ(imported.images, 1u);
	EXPECT_EQ(imported.warnings, (std::vector<std::string> {"textures/iron.png is not there",
	                                                        "the catalog says: No se pudo extraer la imagen: Ristra_3.png"}));
}

TEST_F(ModImportTest, AModsSpriteIsItsPngDecoded)
{
	std::filesystem::create_directories(_folder / "looks" / "textures");
	constexpr std::array<uint8_t, 70> k_Png = {
	    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00,
	    0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x15, 0xc4, 0x89, 0x00, 0x00, 0x00,
	    0x0d, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xfc, 0xcf, 0xc0, 0x50, 0x0f, 0x00, 0x04, 0x85, 0x01, 0x80,
	    0x84, 0xa9, 0x8c, 0x21, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};
	{
		std::ofstream png(_folder / "looks" / "textures" / "grass_1.png", std::ios::binary);
		png.write(reinterpret_cast<const char*>(k_Png.data()), static_cast<std::streamsize>(k_Png.size()));
		std::ofstream(_folder / "looks" / "textures" / "junk.png", std::ios::binary) << "no";
	}
	struct Picture
	{
		uint32_t width {0};
		uint32_t height {0};
		uint8_t red {0};
	} picture;
	const auto keep = [](uint32_t width, uint32_t height, const uint8_t* rgba, void* context) {
		*static_cast<Picture*>(context) = {.width = width, .height = height, .red = rgba[0]};
	};
	EXPECT_EQ(ModLoader_ImportImage(_folder.string().c_str(), "looks", "textures/grass_1", keep, &picture), 0);
	EXPECT_EQ(picture.width, 1u);
	EXPECT_EQ(picture.height, 1u);
	EXPECT_EQ(picture.red, 255);
	EXPECT_EQ(ModLoader_ImportImage(_folder.string().c_str(), "looks", "textures/missing", keep, &picture), 1);
	EXPECT_EQ(ModLoader_ImportImage(_folder.string().c_str(), "looks", "textures/junk", keep, &picture), 2);
	EXPECT_EQ(ModLoader_ImportImage(_folder.string().c_str(), "looks", "meshes/grass_1", keep, &picture), 1);
}
