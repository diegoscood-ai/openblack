/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The landscape writer writes what the reader reads: a land made in memory is written, read back and found the same,
// field by field and byte by byte, and its header is filled as the shipped lands have it. With OPENBLACK_GAME_PATH the
// game's folder, each shipped land read and written again comes out byte for byte as the file; without it that test
// skips.

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <LNDFile.h>
#include <gtest/gtest.h>

#include "3D/LandData.h"

using namespace openblack;

namespace
{
lnd::LNDBlock MakeBlock(uint32_t x, uint32_t z, uint8_t seed)
{
	lnd::LNDBlock block {};
	block.blockX = x;
	block.blockZ = z;
	block.mapX = static_cast<float>(x) * 160.0f;
	block.mapZ = static_cast<float>(z) * 160.0f;
	for (size_t i = 0; i < block.cells.size(); ++i)
	{
		auto& cell = block.cells[i];
		cell.red = static_cast<uint8_t>(i + seed);
		cell.green = static_cast<uint8_t>(i * 3 + seed);
		cell.blue = static_cast<uint8_t>(i * 7);
		cell.luminosity = static_cast<uint8_t>(200 + seed);
		cell.altitude = static_cast<uint8_t>((i + seed) % 256);
		cell.properties.country = static_cast<uint8_t>(i % 2);
		cell.properties.hasWater = static_cast<uint8_t>(i % 3 == 0);
		cell.properties.coastLine = static_cast<uint8_t>(i % 5 == 0);
		cell.properties.split = static_cast<uint8_t>(i % 2);
		cell.flags = static_cast<uint8_t>((i % 10) << 2);
	}
	block.lowResTexture = 0;
	block.iuLrs = static_cast<int32_t>(x * 64);
	block.ivLrs = static_cast<int32_t>(z * 64);
	block.fuLrs = static_cast<float>(block.iuLrs) / 256.0f;
	block.fvLrs = static_cast<float>(block.ivLrs) / 256.0f;
	return block;
}

// A small land: three blocks, two countries, two materials (one of no ground type, as editor-made lands have), the
// noise and bump maps, and one low-resolution page
class TestLand: public lnd::LNDFile
{
public:
	TestLand()
	{
		AddBlock(MakeBlock(0, 0, 1));
		AddBlock(MakeBlock(1, 0, 2));
		AddBlock(MakeBlock(0, 1, 3));
		for (uint32_t c = 0; c < 2; ++c)
		{
			lnd::LNDCountry country {};
			country.unused = 0xCCCCCCCC;
			for (uint32_t a = 0; a < country.materials.size(); ++a)
			{
				country.materials[a] = {.indices = {c, (c + a / 128) % 2}, .coefficient = a};
			}
			AddCountry(country);
		}
		for (uint16_t m = 0; m < 2; ++m)
		{
			auto material = std::make_unique<lnd::LNDMaterial>();
			material->type = m == 0 ? uint16_t {18} : uint16_t {7967};
			for (size_t t = 0; t < material->texels.size(); ++t)
			{
				auto& texel = material->texels[t];
				texel.b = static_cast<uint16_t>(t % 32);
				texel.g = static_cast<uint16_t>((t / 32) % 32);
				texel.r = static_cast<uint16_t>((t / 1024 + m) % 32);
				texel.a = 1;
			}
			AddMaterial(*material);
		}
		auto noise = std::make_unique<lnd::LNDBumpMap>();
		auto bump = std::make_unique<lnd::LNDBumpMap>();
		for (size_t t = 0; t < noise->texels.size(); ++t)
		{
			noise->texels[t] = static_cast<uint8_t>(t * 13);
			bump->texels[t] = static_cast<uint8_t>(t / 256);
		}
		AddNoiseMap(*noise);
		AddBumpMap(*bump);
		lnd::LNDLowResolutionTexture page {};
		page.header.tileCount = 3;
		page.texels.assign(lnd::LNDLowResolutionTexture::k_SurfaceDescriptionSize + 64, 0);
		for (size_t t = 0; t < page.texels.size(); ++t)
		{
			page.texels[t] = static_cast<uint8_t>(t);
		}
		AddLowResolutionTexture(page);
	}
};

std::string WriteToString(lnd::LNDFile& file)
{
	std::ostringstream stream(std::ios::binary);
	EXPECT_EQ(file.Write(stream), lnd::LNDResult::Success);
	return std::move(stream).str();
}

std::unique_ptr<lnd::LNDFile> ReadFromString(const std::string& bytes)
{
	auto file = std::make_unique<lnd::LNDFile>();
	const std::vector<uint8_t> buffer(bytes.begin(), bytes.end());
	EXPECT_EQ(file->Open(buffer), lnd::LNDResult::Success);
	return file;
}

template <typename T>
bool SameBytes(const T& a, const T& b)
{
	return std::memcmp(&a, &b, sizeof(T)) == 0;
}
} // namespace

TEST(LndWrite, NumbersTheBlocksFromOneAsTheyAreAdded)
{
	TestLand land;
	ASSERT_EQ(land.GetBlocks().size(), 3u);
	EXPECT_EQ(land.GetBlocks()[0].index, 1u);
	EXPECT_EQ(land.GetBlocks()[1].index, 2u);
	EXPECT_EQ(land.GetBlocks()[2].index, 3u);
}

TEST(LndWrite, FillsTheHeaderAsTheShippedLandsHaveIt)
{
	TestLand land;
	const auto bytes = WriteToString(land);
	const auto& header = land.GetHeader();
	EXPECT_EQ(header.blockCount, 4u); // the blocks and the one the file leaves out
	EXPECT_EQ(header.countryCount, 2u);
	EXPECT_EQ(header.materialCount, 2u);
	EXPECT_EQ(header.lowResolutionCount, 1u);
	EXPECT_EQ(header.blockSize, sizeof(lnd::LNDBlock));
	EXPECT_EQ(header.materialSize, sizeof(lnd::LNDMaterial));
	EXPECT_EQ(header.countrySize, sizeof(lnd::LNDCountry));
	for (uint32_t x = 0; x < 32; ++x)
	{
		for (uint32_t z = 0; z < 32; ++z)
		{
			uint8_t expected = 0;
			if (x == 0 && z == 0)
			{
				expected = 1;
			}
			else if (x == 1 && z == 0)
			{
				expected = 2;
			}
			else if (x == 0 && z == 1)
			{
				expected = 3;
			}
			EXPECT_EQ(header.lookUpTable[x << 5 | z], expected) << x << ", " << z;
		}
	}
	const auto& page = land.GetLowResolutionTextures().front();
	EXPECT_EQ(page.header.index, 0u);
	EXPECT_EQ(page.header.size, page.texels.size() + 4);

	const size_t expectedSize = sizeof(lnd::LNDHeader) + sizeof(lnd::LNDLowResolutionTextureHeader) + page.texels.size() +
	                            3 * sizeof(lnd::LNDBlock) + 2 * sizeof(lnd::LNDCountry) + 2 * sizeof(lnd::LNDMaterial) +
	                            sizeof(lnd::LNDExtraTextures);
	EXPECT_EQ(bytes.size(), expectedSize);
}

TEST(LndWrite, ReadsBackWhatItWrote)
{
	TestLand land;
	const auto bytes = WriteToString(land);
	const auto read = ReadFromString(bytes);

	EXPECT_TRUE(SameBytes(read->GetHeader(), land.GetHeader()));
	ASSERT_EQ(read->GetBlocks().size(), land.GetBlocks().size());
	for (size_t i = 0; i < land.GetBlocks().size(); ++i)
	{
		EXPECT_TRUE(SameBytes(read->GetBlocks()[i], land.GetBlocks()[i])) << "block " << i;
	}
	ASSERT_EQ(read->GetCountries().size(), land.GetCountries().size());
	for (size_t i = 0; i < land.GetCountries().size(); ++i)
	{
		EXPECT_TRUE(SameBytes(read->GetCountries()[i], land.GetCountries()[i])) << "country " << i;
	}
	ASSERT_EQ(read->GetMaterials().size(), land.GetMaterials().size());
	for (size_t i = 0; i < land.GetMaterials().size(); ++i)
	{
		EXPECT_TRUE(SameBytes(read->GetMaterials()[i], land.GetMaterials()[i])) << "material " << i;
	}
	EXPECT_EQ(read->GetMaterials()[1].type, 7967);
	EXPECT_TRUE(SameBytes(read->GetExtra(), land.GetExtra()));
	ASSERT_EQ(read->GetLowResolutionTextures().size(), 1u);
	EXPECT_TRUE(SameBytes(read->GetLowResolutionTextures()[0].header, land.GetLowResolutionTextures()[0].header));
	EXPECT_EQ(read->GetLowResolutionTextures()[0].texels, land.GetLowResolutionTextures()[0].texels);
	EXPECT_EQ(read->GetAltitudeBits(), 8);
	EXPECT_TRUE(read->GetMetadata().empty());
	EXPECT_TRUE(read->GetUnaccounted().empty());

	// and written again it is the same file
	EXPECT_EQ(WriteToString(*read), bytes);
}

TEST(LndWrite, TheLandReadsTheWrittenFile)
{
	TestLand land;
	const auto read = ReadFromString(WriteToString(land));
	const auto data = LandData::FromLnd(*read);

	EXPECT_EQ(data.blocksPerSide, 32);
	EXPECT_EQ(data.altitudeBits, 8);
	ASSERT_EQ(data.blocks.size(), 3u);
	EXPECT_EQ(data.blockIndexLookup[0 * 32 + 0], 1);
	EXPECT_EQ(data.blockIndexLookup[1 * 32 + 0], 2);
	EXPECT_EQ(data.blockIndexLookup[0 * 32 + 1], 3);
	EXPECT_EQ(data.blockIndexLookup[5 * 32 + 5], 0);
	EXPECT_EQ(data.countries.size(), 2u);
	EXPECT_EQ(data.materials.size(), 2u);
	ASSERT_EQ(data.noise.size(), 256u * 256u);
	EXPECT_EQ(data.noise[1], 13);
	EXPECT_EQ(data.bump[256 * 3], 3);
}

TEST(LndWrite, KeepsTheEditorsWiderAltitudes)
{
	TestLand land;
	land.SetAltitudeBits(10);
	const auto bytes = WriteToString(land);
	const auto read = ReadFromString(bytes);
	EXPECT_EQ(read->GetAltitudeBits(), 10);
	EXPECT_EQ(WriteToString(*read), bytes);
}

// Integration test: needs the original game data (OPENBLACK_GAME_PATH); skipped without it
TEST(LndWrite, ShippedLandsComeOutByteForByte)
{
	const char* game = std::getenv("OPENBLACK_GAME_PATH");
	if (game == nullptr)
	{
		GTEST_SKIP() << "OPENBLACK_GAME_PATH is not set";
	}
	const auto folder = std::filesystem::path(game) / "Data" / "Landscape";
	if (!std::filesystem::is_directory(folder))
	{
		GTEST_SKIP() << "no " << folder.string();
	}
	int written = 0;
	for (const auto& entry : std::filesystem::directory_iterator(folder))
	{
		if (entry.path().extension() != ".lnd" && entry.path().extension() != ".LND")
		{
			continue;
		}
		std::ifstream stream(entry.path(), std::ios::binary);
		const std::string original((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
		const auto read = ReadFromString(original);
		// the god lands that keep the size of all their blocks together in the header are written with the size of one
		if (read->GetHeader().blockSize != sizeof(lnd::LNDBlock))
		{
			continue;
		}
		EXPECT_EQ(WriteToString(*read), original) << entry.path().filename().string();
		++written;
	}
	EXPECT_GT(written, 0);
}
