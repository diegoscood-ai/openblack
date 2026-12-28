/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>
#include <cstring>

#include <vector>

#include <SavedRecords.h>
#include <SpellIconRecords.h>
#include <WorldReader.h>
#include <gtest/gtest.h>

// The records of the classes the game object's global lists meet, on default values: each record's length is the
// game's, and each reads back as it was written (docs/wiki/engine/saved-games.md#the-game-objects-global-lists).

using namespace openblack::gamesave;

namespace
{
constexpr StreamStart k_After100 {.objects = 100, .checksum = 0x27000};

template <typename T>
T At(const std::vector<uint8_t>& bytes, size_t offset)
{
	T value {};
	std::memcpy(&value, bytes.data() + offset, sizeof(T));
	return value;
}

std::vector<uint8_t> RoundTrip(const SavedRecord& record)
{
	StreamWriter writer(k_After100);
	Write(writer, record, nullptr);
	const auto bytes = writer.Take();
	StreamReader reader(bytes, k_After100);
	uint32_t type = 0;
	uint32_t extra = 0;
	reader.Get(type);
	reader.Get(extra);
	SavedRecord read;
	EXPECT_TRUE(ReadRecord(reader, type, extra, read, nullptr));
	EXPECT_EQ(reader.Position(), bytes.size());
	EXPECT_EQ(TypeOf(read), TypeOf(record));
	StreamWriter again(k_After100);
	Write(again, read, nullptr);
	EXPECT_EQ(again.Bytes(), bytes);
	return bytes;
}
} // namespace

TEST(SaveWorldListRecords, EachRecordHasTheGamesLength)
{
	EXPECT_EQ(RoundTrip(PotRecord {}).size(), 98u);
	EXPECT_EQ(RoundTrip(StreetLanternRecord {}).size(), 72u);
	EXPECT_EQ(RoundTrip(StreetLightRecord {}).size(), 31u);
	EXPECT_EQ(RoundTrip(PooRecord {}).size(), 85u);
	EXPECT_EQ(RoundTrip(CreedRecord {}).size(), 85u);
	EXPECT_EQ(RoundTrip(AtomCoreRecord {}).size(), 276u);
	EXPECT_EQ(RoundTrip(ParticleSpriteRecord {}).size(), 37u);
	EXPECT_EQ(RoundTrip(BonfireRecord {}).size(), 112u);
	EXPECT_EQ(RoundTrip(FireFlyRecord {}).size(), 177u);
	EXPECT_EQ(RoundTrip(ParticlePointRecord {}).size(), 18u);
	EXPECT_EQ(RoundTrip(ScriptMarkerRecord {}).size(), 31u);
	EXPECT_EQ(RoundTrip(ArenaRecord {}).size(), 51u);
	EXPECT_EQ(RoundTrip(BeamSubCollectionRecord {}).size(), 41u);
	// the plasma's sub-collection is written as the beam's, under its own class
	const auto plasma = RoundTrip(PlasmaSubCollectionRecord {.lastWords = {2, 3}});
	ASSERT_EQ(plasma.size(), 41u);
	EXPECT_EQ(plasma[0], 0xBCu);
	// an explosion's collection: 8 bytes of its rule, 2 bytes, a point, a word, its targets' count and each target's turn
	// and object, two words, two bytes, its beam's container and a byte
	const auto blast = RoundTrip(
	    ExplosionCollectionRecord {.targets = {.elements = {{.word = 7, .object = {0}}, {.word = 8, .object = {0}}}}});
	ASSERT_EQ(blast.size(), 17u + 8 + 2 + 12 + 4 + 4 + 2 * 8 + 8 + 2 + 4 + 1);
	EXPECT_EQ(blast[0], 0xCFu);
	// a lightning's collection with a target (27 bytes), a fork of two words and a held collection (5 bytes)
	LightningCollectionRecord lightning;
	lightning.targets.elements.push_back({.turn = 3, .bytes = {1, 0, 1}, .word = 4});
	lightning.forks.elements.push_back({.words = {.values = {5, 6}}});
	lightning.held.elements.push_back({.owned = 1});
	const auto bolt = RoundTrip(lightning);
	ASSERT_EQ(bolt.size(), 17u + 8 + 8 + 36 + 4 + 3 + 16 + (4 + 27) + (4 + 4 + 8) + 4 + (4 + 5) + 4 + 8 + 8 + 12);
	EXPECT_EQ(bolt[0], 0xD8u);
	EXPECT_EQ(RoundTrip(EmitterCollectionRecord {}).size(), 34u);
	EXPECT_EQ(RoundTrip(MobileObjectRecord {}).size(), 85u);
	EXPECT_EQ(RoundTrip(HanoiBlockRecord {}).size(), 109u);
	EXPECT_EQ(RoundTrip(RewardRecord {}).size(), 137u);
	EXPECT_EQ(RoundTrip(BallRecord {}).size(), 141u);
	EXPECT_EQ(RoundTrip(ParticleChainJointRecord {}).size(), 34u);
	EXPECT_EQ(RoundTrip(MistRecord {}).size(), 43u);
	EXPECT_EQ(RoundTrip(StreamRecord {}).size(), 29u);
	EXPECT_EQ(RoundTrip(InfluenceRingRecord {}).size(), 47u);
	EXPECT_EQ(RoundTrip(WaypointRecord {}).size(), 31u);
	EXPECT_EQ(RoundTrip(FeatureRecord {}).size(), 84u);
	// a thing whose storm is over writes the word 0 and no storm; one with a storm its 112 bytes more
	EXPECT_EQ(RoundTrip(WeatherThingRecord {}).size(), 119u);
	EXPECT_EQ(RoundTrip(WeatherThingRecord {.storm = {.present = 1, .storm = WeatherStorm {}}}).size(), 231u);
	EXPECT_EQ(RoundTrip(AnimatedStaticRecord {}).size(), 92u);
	EXPECT_EQ(RoundTrip(ClimateRecord {}).size(), 135u);
	EXPECT_EQ(RoundTrip(SpellWaterRecord {}).size(), 229u);
	EXPECT_EQ(RoundTrip(SpellShieldRecord {}).size(), 241u);
	// every spell's 208 bytes after the part every object writes, then each class's own
	EXPECT_EQ(RoundTrip(SpellRecord {}).size(), 225u);
	EXPECT_EQ(RoundTrip(SpellStormAndTornadoRecord {}).size(), 225u);
	EXPECT_EQ(RoundTrip(SpellHealRecord {}).size(), 225u);
	EXPECT_EQ(RoundTrip(SpellResourceRecord {}).size(), 226u);
	EXPECT_EQ(RoundTrip(SpellWithObjectsRecord {}).size(), 229u);
	EXPECT_EQ(RoundTrip(SpellTeleportRecord {.objects = {.numbers = {7, 8}}}).size(), 237u);
	EXPECT_EQ(RoundTrip(SpellFlockGroundRecord {}).size(), 257u);
	EXPECT_EQ(RoundTrip(SpellFlockFlyingRecord {}).size(), 266u);
	EXPECT_EQ(RoundTrip(SpellForestRecord {}).size(), 234u);
	EXPECT_EQ(RoundTrip(SpellCreatureRecord {}).size(), 230u);
	EXPECT_EQ(RoundTrip(HandSprinkleCollectionRecord {}).size(), 30u);
	EXPECT_EQ(RoundTrip(PhysicalShieldRecord {}).size(), 225u);
	// a fixed object's parts, then its spell and its magic's info
	EXPECT_EQ(RoundTrip(SpiritualShieldRecord {}).size(), 79u);
	EXPECT_EQ(RoundTrip(LandscapeVortexInRecord {}).size(), 140u);
	EXPECT_EQ(RoundTrip(SoundAtomDataRecord {}).size(), 26u);
	EXPECT_EQ(RoundTrip(ParticleObjectRecord {}).size(), 27u);
	EXPECT_EQ(RoundTrip(ParticleTexturedObjectRecord {}).size(), 42u);
	EXPECT_EQ(RoundTrip(ChainRecord {}).size(), 71u);
	EXPECT_EQ(RoundTrip(ParticleMistRecord {}).size(), 49u);
	EXPECT_EQ(RoundTrip(BeamAtomDataRecord {}).size(), 57u);
	EXPECT_EQ(RoundTrip(ParticleSoundRecord {}).size(), 54u);
	EXPECT_EQ(RoundTrip(TargetAtomsCollectionRecord {}).size(), 33u);
	EXPECT_EQ(RoundTrip(TrailCollectionRecord {}).size(), 34u);
	EXPECT_EQ(RoundTrip(PuzzleGameRecord {}).size(), 1118u);
	EXPECT_EQ(RoundTrip(VortexSaveRecord {}).size(), 30u);
	EXPECT_EQ(RoundTrip(VortexAttractAtomDataRecord {}).size(), 52u);
	EXPECT_EQ(RoundTrip(ParticleGameObjectRecord {}).size(), 79u);
	EXPECT_EQ(RoundTrip(ParticleCreatureRefRecord {}).size(), 26u);
	EXPECT_EQ(RoundTrip(ParticleGameObjectRefRecord {}).size(), 26u);
	EXPECT_EQ(RoundTrip(ParticleGoldenShowerRecord {}).size(), 26u);
}

// A creature spell's first particle: its enabled byte, then its creature's turn and reference, as the game writes them,
// read back and written again to the same bytes
// A particle standing for a game object, and the one drawing the golden shower over it, keep the object and the turn
// it was last made sure of, as the original's render particle (its enabled byte) and object pointer
template <typename Record>
void ExpectObjectParticleRoundTrip()
{
	Record record;
	record.renderByte = 1;
	record.turn = 1234;
	// an object written before the stream's start (k_After100), so it reads as an earlier one
	record.object.number = 67;
	const auto bytes = RoundTrip(record);
	ASSERT_EQ(bytes.size(), 26u);
	EXPECT_EQ(At<uint32_t>(bytes, 0), Record::k_Type);
	EXPECT_EQ(bytes.at(17), 1u);
	EXPECT_EQ(At<uint32_t>(bytes, 18), 1234u);
	StreamReader reader(bytes, k_After100);
	uint32_t type = 0;
	uint32_t extra = 0;
	reader.Get(type);
	reader.Get(extra);
	SavedRecord read;
	ASSERT_TRUE(ReadRecord(reader, type, extra, read, nullptr));
	const auto* back = std::get_if<Record>(&read);
	ASSERT_NE(back, nullptr);
	auto expected = record;
	expected.thing.checksum = back->thing.checksum;
	EXPECT_TRUE(*back == expected);
}

TEST(SaveWorldListRecords, AGameObjectParticleAndAGoldenShowerKeepTheirObjectAndTheTurnItWasMadeSureOf)
{
	ExpectObjectParticleRoundTrip<ParticleGameObjectRefRecord>();
	ExpectObjectParticleRoundTrip<ParticleGoldenShowerRecord>();
}

TEST(SaveWorldListRecords, ACreatureSpellsFirstParticleKeepsItsCreatureAndTheTurnItWasMadeSureOf)
{
	ParticleCreatureRefRecord record;
	record.renderByte = 1;
	record.turn = 4321;
	record.creature.number = 77;
	const auto bytes = RoundTrip(record);
	ASSERT_EQ(bytes.size(), 26u);
	EXPECT_EQ(At<uint32_t>(bytes, 0), ParticleCreatureRefRecord::k_Type);
	EXPECT_EQ(bytes.at(17), 1u);
	EXPECT_EQ(At<uint32_t>(bytes, 18), 4321u);
	StreamReader reader(bytes, k_After100);
	uint32_t type = 0;
	uint32_t extra = 0;
	reader.Get(type);
	reader.Get(extra);
	SavedRecord read;
	ASSERT_TRUE(ReadRecord(reader, type, extra, read, nullptr));
	const auto* back = std::get_if<ParticleCreatureRefRecord>(&read);
	ASSERT_NE(back, nullptr);
	// the thing part's running sum is the stream's at the record, which the writer puts whatever the record holds and
	// the read keeps; every other value comes back as it was
	auto expected = record;
	expected.thing.checksum = back->thing.checksum;
	EXPECT_TRUE(*back == expected);
}

// A seed's graphic on its own (the town's new miracle above an opened reward chest), as SpellSeedGraphic::Save writes
// it: the thing with its position, then the band's alpha, scale and place, the interpolation byte, the seed, the player,
// the size and the power-up, 65 bytes, read back and written again to the same bytes
TEST(SaveWorldListRecords, ASeedGraphicIsWrittenAsTheGameSavesItAndReadBack)
{
	SpellSeedGraphicRecord record;
	record.position.position = {.x = 100 << 16, .z = 200 << 16, .altitude = 2.6f};
	record.bandAlpha = 0x3C;
	record.bandScale = 1.0f;
	record.interpolateParticles = 1;
	record.seedType = 4;
	record.player.number = 9;
	record.size = 0.8f;
	record.powerUp = 0xFFFFFFFF;
	const auto bytes = RoundTrip(record);
	ASSERT_EQ(bytes.size(), 65u);
	EXPECT_EQ(At<uint32_t>(bytes, 0), SpellSeedGraphicRecord::k_Type);
	EXPECT_EQ(bytes.at(31), 0x3Cu);
	EXPECT_EQ(At<float>(bytes, 32), 1.0f);
	EXPECT_EQ(bytes.at(48), 1u);
	EXPECT_EQ(At<uint32_t>(bytes, 49), 4u);
	EXPECT_EQ(At<uint32_t>(bytes, 53), 9u);
	EXPECT_EQ(At<float>(bytes, 57), 0.8f);
	EXPECT_EQ(At<uint32_t>(bytes, 61), 0xFFFFFFFFu);
	StreamReader reader(bytes, k_After100);
	uint32_t type = 0;
	uint32_t extra = 0;
	reader.Get(type);
	reader.Get(extra);
	SavedRecord read;
	ASSERT_TRUE(ReadRecord(reader, type, extra, read, nullptr));
	const auto* back = std::get_if<SpellSeedGraphicRecord>(&read);
	ASSERT_NE(back, nullptr);
	auto expected = record;
	expected.thing.checksum = back->thing.checksum;
	EXPECT_TRUE(*back == expected);
}

TEST(SaveWorldListRecords, ASpellsValuesComeBeforeItsOwn)
{
	SpellShieldRecord shield;
	shield.spell.objects[3] = {40};
	shield.objects.numbers = {41};
	shield.others[1] = {42};
	const auto bytes = RoundTrip(shield);
	// The head, the spell's position and values, then the two lists and the two objects
	ASSERT_EQ(bytes.size(), 17u + 208 + 4 + 4 + 4 + 8);
	EXPECT_EQ(At<uint32_t>(bytes, 17 + 14 + 4 + 4 + 4 + 4 + 36 + 24 + 60 + 4 + 2 + 12), 40u);
	EXPECT_EQ(At<uint32_t>(bytes, 17 + 208), 1u);
	EXPECT_EQ(At<uint32_t>(bytes, bytes.size() - 4), 42u);
}

TEST(SaveWorldListRecords, AClimateWritesItsAreasWithTheirCount)
{
	ClimateRecord climate;
	climate.areas.elements.resize(2);
	climate.areas.elements[1].words[1] = 7;
	const auto bytes = RoundTrip(climate);
	ASSERT_EQ(bytes.size(), 17u + 12 + 32 + 16 + 8 + 12 + 4 + 1 + 4 + 2 * 112 + 28 + 1);
	EXPECT_EQ(At<uint32_t>(bytes, 17 + 85), 2u);
	EXPECT_EQ(At<uint32_t>(bytes, 17 + 89 + 112 + 12 + 80 + 4), 7u);
}

// A football writes its moving object, its two points, the four references (the town last) and then its place and its
// word; no frozen save holds one, so the order is the game's save code's
TEST(SaveWorldListRecords, ABallWritesItsPointsThenItsTownAmongItsReferences)
{
	BallRecord ball;
	ball.point = {1.0f, 2.0f, 3.0f};
	ball.previousPoint = {4.0f, 5.0f, 6.0f};
	ball.town = {40};
	ball.place = {.x = 7, .z = 8, .altitude = 9.0f};
	ball.word = 10;
	const auto bytes = RoundTrip(ball);
	ASSERT_EQ(bytes.size(), 85u + 12 + 12 + 16 + 12 + 4);
	EXPECT_EQ(bytes[0], 0x44u);
	EXPECT_EQ(At<float>(bytes, 85), 1.0f);
	EXPECT_EQ(At<float>(bytes, 85 + 12 + 8), 6.0f);
	EXPECT_EQ(At<uint32_t>(bytes, 85 + 24), 0u);
	EXPECT_EQ(At<uint32_t>(bytes, 85 + 24 + 12), 40u);
	EXPECT_EQ(At<int32_t>(bytes, 85 + 40), 7);
	EXPECT_EQ(At<float>(bytes, 85 + 48), 9.0f);
	EXPECT_EQ(At<uint32_t>(bytes, bytes.size() - 4), 10u);
	EXPECT_EQ(TypeName(BallRecord::k_Type), "ball");
}
