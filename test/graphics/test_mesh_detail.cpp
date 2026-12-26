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
#include <optional>

#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include "Graphics/FarThinning.h"
#include "Graphics/InstanceRuns.h"
#include "Graphics/MeshDetail.h"
#include "Graphics/SubMeshDraw.h"
#include "Visual/DetailLevel.h"

using namespace openblack::graphics;
using mesh_detail::Mesh;

TEST(MeshDetail, ReachGrowsWithSizeImportanceAndDetail)
{
	EXPECT_FLOAT_EQ(mesh_detail::Reach(0.0f, 1.0f, 0.5f), 0.5f);
	EXPECT_FLOAT_EQ(mesh_detail::Reach(0.025f, 2.0f, 0.5f), 1.025f);
	EXPECT_FLOAT_EQ(mesh_detail::Reach(0.0f, 1.0f, 0.2f), 0.2f);
	// However big, no more than 5
	EXPECT_FLOAT_EQ(mesh_detail::Reach(1.0f, 100.0f, 0.5f), 5.0f);
}

TEST(MeshDetail, ModelDetailByLevel)
{
	EXPECT_FLOAT_EQ(detail_level::ModelDetail(0), 0.2f);
	EXPECT_FLOAT_EQ(detail_level::ModelDetail(2), 0.4f);
	EXPECT_FLOAT_EQ(detail_level::ModelDetail(detail_level::k_Default), 0.5f);
	EXPECT_FLOAT_EQ(detail_level::ModelDetail(200), 0.5f);
}

TEST(MeshDetail, BandsSwitchAtOnce)
{
	// A reach of 1: high below 23.33, standard below 66.67, low below 86.67
	EXPECT_EQ(mesh_detail::Choose(0.0f, 1.0f, true).mesh, Mesh::High);
	EXPECT_EQ(mesh_detail::Choose(23.3f, 1.0f, true).mesh, Mesh::High);
	EXPECT_EQ(mesh_detail::Choose(23.34f, 1.0f, true).mesh, Mesh::Standard);
	EXPECT_EQ(mesh_detail::Choose(66.6f, 1.0f, true).mesh, Mesh::Standard);
	EXPECT_EQ(mesh_detail::Choose(66.7f, 1.0f, true).mesh, Mesh::Low);
	const auto low = mesh_detail::Choose(86.6f, 1.0f, true);
	EXPECT_EQ(low.mesh, Mesh::Low);
	EXPECT_FALSE(low.alpha.has_value());
	// Behind the eye counts as close
	EXPECT_EQ(mesh_detail::Choose(-10.0f, 1.0f, true).mesh, Mesh::High);
}

TEST(MeshDetail, AThreeMeshModelKeepsItsHighMeshFar)
{
	// the most reach (the user's choice of 2026-10-15): high to about 117 m, standard to about 333 m, then low
	EXPECT_FLOAT_EQ(mesh_detail::k_ThreeMeshReach, 5.0f);
	EXPECT_EQ(mesh_detail::Choose(100.0f, mesh_detail::k_ThreeMeshReach, false).mesh, Mesh::High);
	EXPECT_EQ(mesh_detail::Choose(116.0f, mesh_detail::k_ThreeMeshReach, false).mesh, Mesh::High);
	EXPECT_EQ(mesh_detail::Choose(118.0f, mesh_detail::k_ThreeMeshReach, false).mesh, Mesh::Standard);
	EXPECT_EQ(mesh_detail::Choose(330.0f, mesh_detail::k_ThreeMeshReach, false).mesh, Mesh::Standard);
	EXPECT_EQ(mesh_detail::Choose(340.0f, mesh_detail::k_ThreeMeshReach, false).mesh, Mesh::Low);
	// a villager's own reach (about a half) would take its standard mesh past about 12 m
	const float own = mesh_detail::Reach(0.0f, 1.0f, 0.5f);
	EXPECT_EQ(mesh_detail::Choose(13.0f, own, false).mesh, Mesh::Standard);
}

TEST(MeshDetail, FadesOutThenGoes)
{
	const auto start = mesh_detail::Choose(86.666664f, 1.0f, true);
	EXPECT_EQ(start.mesh, Mesh::Low);
	EXPECT_EQ(start.alpha, 255);
	// Part way through, rounded to the nearest: 68.65 of 255
	const auto part = mesh_detail::Choose(150.0f, 1.0f, true);
	EXPECT_EQ(part.mesh, Mesh::Low);
	EXPECT_EQ(part.alpha, 69);
	const auto late = mesh_detail::Choose(170.0f, 1.0f, true);
	EXPECT_EQ(late.alpha, 10);
	// Gone from 173.33 on
	const auto gone = mesh_detail::Choose(173.4f, 1.0f, true);
	EXPECT_FALSE(gone.mesh.has_value());
	EXPECT_FALSE(gone.alpha.has_value());
}

TEST(MeshDetail, WhatNeverDisappearsStaysLow)
{
	const auto fading = mesh_detail::Choose(130.0f, 1.0f, false);
	EXPECT_EQ(fading.mesh, Mesh::Low);
	EXPECT_FALSE(fading.alpha.has_value());
	const auto far = mesh_detail::Choose(10000.0f, 1.0f, false);
	EXPECT_EQ(far.mesh, Mesh::Low);
	EXPECT_FALSE(far.alpha.has_value());
}

TEST(MeshDetail, BandsScaleWithReach)
{
	EXPECT_EQ(mesh_detail::Choose(11.0f, 0.5f, true).mesh, Mesh::High);
	EXPECT_EQ(mesh_detail::Choose(12.0f, 0.5f, true).mesh, Mesh::Standard);
	EXPECT_FALSE(mesh_detail::Choose(87.0f, 0.5f, true).mesh.has_value());
}

namespace
{
/// A made-up person: a box whose diagonal is 2 long, so its sphere's radius is 1 at scale 1
constexpr glm::vec3 k_PersonBox {1.2f, 1.6f, 0.0f};
/// An adult of 20 at full size, and a young child at about half size
constexpr float k_AdultImportance = 0.02f;
constexpr float k_ChildImportance = 0.005f;
constexpr float k_ChildScale = 0.6f;
} // namespace

TEST(MeshDetail, RadiusIsHalfTheBoxDiagonalAtScale)
{
	EXPECT_FLOAT_EQ(mesh_detail::ScaledRadius(k_PersonBox, 1.0f), 1.0f);
	EXPECT_FLOAT_EQ(mesh_detail::ScaledRadius(k_PersonBox, 0.5f), 0.5f);
}

TEST(MeshDetail, DepthIsAlongTheViewNotTheStraightDistance)
{
	const glm::vec3 eye {10.0f, 5.0f, 0.0f};
	const glm::vec3 forward {0.0f, 0.0f, 1.0f};
	EXPECT_FLOAT_EQ(mesh_detail::ViewDepth({10.0f, 5.0f, 40.0f}, eye, forward), 40.0f);
	// Off to the side and up, at the same depth: 50 away in a straight line, still 40 deep
	EXPECT_FLOAT_EQ(mesh_detail::ViewDepth({40.0f, 5.0f, 40.0f}, eye, forward), 40.0f);
	EXPECT_FLOAT_EQ(mesh_detail::ViewDepth({10.0f, 5.0f, -3.0f}, eye, forward), -3.0f);
	// So the person to the side is drawn as the one straight ahead
	const float reach = mesh_detail::Reach(k_AdultImportance, mesh_detail::ScaledRadius(k_PersonBox, 1.0f),
	                                       detail_level::ModelDetail(detail_level::k_Default));
	EXPECT_EQ(mesh_detail::Choose(mesh_detail::ViewDepth({40.0f, 5.0f, 40.0f}, eye, forward), reach, true).alpha,
	          mesh_detail::Choose(mesh_detail::ViewDepth({10.0f, 5.0f, 40.0f}, eye, forward), reach, true).alpha);
}

TEST(MeshDetail, AnAdultsBandsAtTheDefaultDetail)
{
	// 1.02 x 1 x 0.5: high to about 11.9 deep, standard to 34, low to 44.2, then fading out to 88.4
	const float reach = mesh_detail::Reach(k_AdultImportance, mesh_detail::ScaledRadius(k_PersonBox, 1.0f),
	                                       detail_level::ModelDetail(detail_level::k_Default));
	EXPECT_FLOAT_EQ(reach, 0.51f);
	EXPECT_EQ(mesh_detail::Choose(11.8f, reach, true).mesh, Mesh::High);
	EXPECT_EQ(mesh_detail::Choose(12.0f, reach, true).mesh, Mesh::Standard);
	EXPECT_EQ(mesh_detail::Choose(33.9f, reach, true).mesh, Mesh::Standard);
	EXPECT_EQ(mesh_detail::Choose(34.1f, reach, true).mesh, Mesh::Low);
	EXPECT_FALSE(mesh_detail::Choose(44.1f, reach, true).alpha.has_value());
	const auto fading = mesh_detail::Choose(66.2f, reach, true);
	EXPECT_EQ(fading.mesh, Mesh::Low);
	EXPECT_EQ(fading.alpha, 128);
	EXPECT_EQ(mesh_detail::Choose(88.3f, reach, true).mesh, Mesh::Low);
	EXPECT_FALSE(mesh_detail::Choose(88.5f, reach, true).mesh.has_value());
}

TEST(MeshDetail, AChildGoesSoonerThanAnAdult)
{
	const float modelDetail = detail_level::ModelDetail(detail_level::k_Default);
	const float adult = mesh_detail::Reach(k_AdultImportance, mesh_detail::ScaledRadius(k_PersonBox, 1.0f), modelDetail);
	const float child =
	    mesh_detail::Reach(k_ChildImportance, mesh_detail::ScaledRadius(k_PersonBox, k_ChildScale), modelDetail);
	// The child's reach is 1.005 x 0.6 x 0.5 = 0.3015: gone from about 52.3 deep, where the adult is still fading
	EXPECT_FLOAT_EQ(child, 0.3015f);
	EXPECT_FALSE(mesh_detail::Choose(60.0f, child, true).mesh.has_value());
	EXPECT_TRUE(mesh_detail::Choose(60.0f, adult, true).alpha.has_value());
	EXPECT_EQ(mesh_detail::Choose(8.0f, child, true).mesh, Mesh::Standard);
	EXPECT_EQ(mesh_detail::Choose(8.0f, adult, true).mesh, Mesh::High);
}

TEST(MeshDetail, LowerDetailSettingsSwapSooner)
{
	const float radius = mesh_detail::ScaledRadius(k_PersonBox, 1.0f);
	const float lowest = mesh_detail::Reach(k_AdultImportance, radius, detail_level::ModelDetail(0));
	// 1.02 x 0.2: the standard mesh from about 4.8 deep, gone from 35.4
	EXPECT_EQ(mesh_detail::Choose(5.0f, lowest, true).mesh, Mesh::Standard);
	EXPECT_FALSE(mesh_detail::Choose(36.0f, lowest, true).mesh.has_value());
	// Every setting from the middle one up gives the same bands as the default
	for (uint8_t level = 3; level <= 6; ++level)
	{
		EXPECT_FLOAT_EQ(detail_level::ModelDetail(level), detail_level::ModelDetail(detail_level::k_Default));
	}
}

TEST(MeshDetail, EachChoiceIsAPartBit)
{
	EXPECT_EQ(mesh_detail::LevelBit(Mesh::High), 1);
	EXPECT_EQ(mesh_detail::LevelBit(Mesh::Standard), 2);
	EXPECT_EQ(mesh_detail::LevelBit(Mesh::Low), 4);
	// A tree's near part, middle part and far card, and a part drawn at every choice
	EXPECT_TRUE(mesh_detail::PartDrawn(1, Mesh::High));
	EXPECT_FALSE(mesh_detail::PartDrawn(1, Mesh::Low));
	EXPECT_TRUE(mesh_detail::PartDrawn(2, Mesh::Standard));
	EXPECT_TRUE(mesh_detail::PartDrawn(4, Mesh::Low));
	EXPECT_FALSE(mesh_detail::PartDrawn(4, Mesh::Standard));
	for (const auto mesh : {Mesh::High, Mesh::Standard, Mesh::Low})
	{
		EXPECT_TRUE(mesh_detail::PartDrawn(7, mesh));
		EXPECT_FALSE(mesh_detail::PartDrawn(0, mesh));
	}
}

TEST(MeshDetail, OnlyPartsOfSomeChoicesMakeAModelDifferByThem)
{
	EXPECT_FALSE(mesh_detail::PartsDifferByLevel(7));
	// Never drawn at all, as a physics part
	EXPECT_FALSE(mesh_detail::PartsDifferByLevel(0));
	EXPECT_TRUE(mesh_detail::PartsDifferByLevel(1));
	EXPECT_TRUE(mesh_detail::PartsDifferByLevel(4));
	EXPECT_TRUE(mesh_detail::PartsDifferByLevel(6));
}

TEST(MeshDetail, PaperTurnsWithTheCameraHeading)
{
	const glm::vec3 position {100.0f, 5.0f, 200.0f};
	// Looking along +z: the face (the model's z) points back along -z, the model's x along -x
	const auto along =
	    mesh_detail::PaperMatrix(position, 2.0f, mesh_detail::PaperTurn({0.0f, 50.0f, 0.0f}, {0.0f, 0.0f, 100.0f}));
	EXPECT_NEAR(along[2].x, 0.0f, 1e-5f);
	EXPECT_NEAR(along[2].z, -2.0f, 1e-5f);
	EXPECT_NEAR(along[0].x, -2.0f, 1e-5f);
	EXPECT_NEAR(along[0].z, 0.0f, 1e-5f);
	// Upright, at its own place and scale, whatever the camera's height
	EXPECT_FLOAT_EQ(along[1].y, 2.0f);
	EXPECT_EQ(glm::vec3(along[3]), position);
	// Looking along +x: the face points back along -x
	const auto across =
	    mesh_detail::PaperMatrix(position, 1.0f, mesh_detail::PaperTurn({0.0f, 0.0f, 0.0f}, {10.0f, -20.0f, 0.0f}));
	EXPECT_NEAR(across[2].x, -1.0f, 1e-5f);
	EXPECT_NEAR(across[2].z, 0.0f, 1e-5f);
	// The same heading wherever the eye stands
	const auto moved =
	    mesh_detail::PaperMatrix(position, 1.0f, mesh_detail::PaperTurn({500.0f, 0.0f, 3.0f}, {510.0f, 0.0f, 3.0f}));
	EXPECT_NEAR(moved[2].x, across[2].x, 1e-5f);
}

TEST(MeshDetail, TheHalfDiagonalIsHalfTheDiagonalOfTheBox)
{
	// Halves of 3, 4 and 12 give a half diagonal of 6.5
	EXPECT_EQ(mesh_detail::HalfDiagonal({3.0f, 4.0f, 12.0f}), 6.5f);
	EXPECT_EQ(mesh_detail::ScaledRadius({3.0f, 4.0f, 12.0f}, 2.0f), 13.0f);
}

// openblack's own: the level a model with some levels missing is drawn at, the rows of one band in runs, and when the
// bands draw at all

TEST(MeshDetail, AMissingLevelIsDrawnAsTheNextFinerOne)
{
	// a tree: parts of each level
	EXPECT_EQ(mesh_detail::HeldChoice(Mesh::Low, 0b111), Mesh::Low);
	EXPECT_EQ(mesh_detail::HeldChoice(Mesh::Standard, 0b111), Mesh::Standard);
	// no far part: its standard one; neither: its high one
	EXPECT_EQ(mesh_detail::HeldChoice(Mesh::Low, 0b011), Mesh::Standard);
	EXPECT_EQ(mesh_detail::HeldChoice(Mesh::Low, 0b001), Mesh::High);
	EXPECT_EQ(mesh_detail::HeldChoice(Mesh::Standard, 0b101), Mesh::High);
	EXPECT_EQ(mesh_detail::HeldChoice(Mesh::High, 0b100), Mesh::High);
}

TEST(MeshDetail, TheRowsOfOneBandAreDrawnInRuns)
{
	const std::array<uint8_t, 8> bits {1, 2, 2, 4, 2, 2, 2, 1};
	const auto standard = instance_runs::RunsOf(10, 8, [&bits](uint32_t row) { return bits.at(row - 10) == 2; });
	ASSERT_EQ(standard.size(), 2u);
	EXPECT_EQ(standard[0], (instance_runs::Run {11, 2}));
	EXPECT_EQ(standard[1], (instance_runs::Run {14, 3}));
	EXPECT_TRUE(instance_runs::RunsOf(0, 0, [](uint32_t) { return true; }).empty());
	const auto all = instance_runs::RunsOf(3, 4, [](uint32_t) { return true; });
	ASSERT_EQ(all.size(), 1u);
	EXPECT_EQ(all[0], (instance_runs::Run {3, 4}));
}

TEST(MeshDetail, TheBandsDrawOnlyAtTheTopLevelWithTheSwitchOn)
{
	EXPECT_TRUE(detail_level::DrawsByDistance(detail_level::k_Top, true));
	EXPECT_FALSE(detail_level::DrawsByDistance(detail_level::k_Top, false));
	EXPECT_FALSE(detail_level::DrawsByDistance(detail_level::k_Default, true));
	EXPECT_FALSE(detail_level::DrawsByDistance(5, true));
}

TEST(MeshDetail, APartIsDrawnAtTheLevelItNames)
{
	// the first level as before: a part of every level, or of the first only, is drawn; one of the others only is not
	EXPECT_TRUE(submesh_draw::Drawn(false, true, 0b111, false));
	EXPECT_TRUE(submesh_draw::Drawn(false, true, 0b001, false));
	EXPECT_FALSE(submesh_draw::Drawn(false, true, 0b110, false));
	// a further level's parts
	EXPECT_TRUE(submesh_draw::Drawn(false, true, 0b100, false, mesh_detail::LevelBit(Mesh::Low)));
	EXPECT_FALSE(submesh_draw::Drawn(false, true, 0b001, false, mesh_detail::LevelBit(Mesh::Low)));
	// never a collision part; a window part at any level
	EXPECT_FALSE(submesh_draw::Drawn(true, true, 0b111, false, mesh_detail::LevelBit(Mesh::Standard)));
	EXPECT_TRUE(submesh_draw::Drawn(false, true, 0, true, mesh_detail::LevelBit(Mesh::Low)));
}

TEST(MeshDetail, ThinnedThingsFadeFromAbout433AndGoPastAbout867)
{
	using far_thinning::Thinning;
	const auto at = [](float depth) { return far_thinning::Of(mesh_detail::Choose(depth, far_thinning::k_Reach, true)); };
	EXPECT_EQ(at(100.0f), Thinning::Whole);
	EXPECT_EQ(at(433.0f), Thinning::Whole);
	EXPECT_EQ(at(434.0f), Thinning::Fading);
	EXPECT_EQ(at(866.0f), Thinning::Fading);
	EXPECT_EQ(at(867.0f), Thinning::Gone);
	EXPECT_EQ(at(5000.0f), Thinning::Gone);
	// half way through the fade, half seen
	const auto half = mesh_detail::Choose(650.0f, far_thinning::k_Reach, true);
	ASSERT_TRUE(half.alpha.has_value());
	EXPECT_NEAR(static_cast<int>(*half.alpha), 127, 1);
}

TEST(MeshDetail, OnlyBushesAreThinnedOfTheTrees)
{
	EXPECT_TRUE(far_thinning::ThinnedTree(openblack::TreeInfo::Bush));
	EXPECT_TRUE(far_thinning::ThinnedTree(openblack::TreeInfo::BushA));
	EXPECT_TRUE(far_thinning::ThinnedTree(openblack::TreeInfo::BushB));
	EXPECT_FALSE(far_thinning::ThinnedTree(openblack::TreeInfo::Oak));
	EXPECT_FALSE(far_thinning::ThinnedTree(openblack::TreeInfo::Hedge));
	EXPECT_FALSE(far_thinning::ThinnedTree(openblack::TreeInfo::Pine));
}

// a mod's replaced model is drawn as the original past the high band, as its own near; nothing without a replacement
TEST(MeshDetail, AReplacedModelFarOffIsDrawnAsTheOriginal)
{
	using openblack::graphics::mesh_detail::FarDrawnMesh;
	using openblack::graphics::mesh_detail::Mesh;
	EXPECT_EQ(FarDrawnMesh(true, Mesh::High, 7), 0u);
	EXPECT_EQ(FarDrawnMesh(true, Mesh::Standard, 7), 7u);
	EXPECT_EQ(FarDrawnMesh(true, Mesh::Low, 7), 7u);
	EXPECT_EQ(FarDrawnMesh(false, Mesh::Low, 7), 0u);
}

// a row is in a run of its level and its mesh only, and never a paper one
TEST(MeshDetail, ARowIsInTheRunOfItsLevelAndItsMesh)
{
	using openblack::graphics::mesh_detail::RowInRun;
	EXPECT_TRUE(RowInRun(1, false, 0, 1, 0));
	EXPECT_FALSE(RowInRun(2, false, 0, 1, 0));
	EXPECT_FALSE(RowInRun(1, true, 0, 1, 0));
	// a row drawn as the original is in the original's runs, not the range's
	EXPECT_FALSE(RowInRun(1, false, 7, 1, 0));
	EXPECT_TRUE(RowInRun(1, false, 7, 1, 7));
	EXPECT_FALSE(RowInRun(1, false, 0, 1, 7));
}

// a range is drawn as a mod's replacement on every way it is drawn, when the replacement is in the cache
TEST(MeshDetail, ARangeIsDrawnAsItsReplacementWhenItIsLoaded)
{
	using openblack::graphics::mesh_detail::RangeMeshOf;
	EXPECT_EQ(RangeMeshOf(7, std::nullopt, false), 7u);
	EXPECT_EQ(RangeMeshOf(7, 42u, false), 7u);
	EXPECT_EQ(RangeMeshOf(7, 42u, true), 42u);
}

TEST(MeshDetail, AModelsLevelsAreKeptForTheGameAndANewGamesModelOfTheSameIdReadsItsOwn)
{
	// a model made for a thing, "feature-built/0": its levels worked out once and kept, whatever it is asked again; a
	// new game, whose own "feature-built/0" is another model, works them out again from that model
	constexpr entt::id_type k_Model = 0x1234u;
	mesh_detail::ModelLevels levels;
	int computed = 0;
	const auto firstModel = [&computed]() {
		++computed;
		return static_cast<uint8_t>(0b001);
	};
	const auto secondModel = [&computed]() {
		++computed;
		return static_cast<uint8_t>(0b110);
	};
	EXPECT_EQ(levels.Of(k_Model, true, firstModel), 0b001);
	EXPECT_EQ(levels.Of(k_Model, true, secondModel), 0b001);
	EXPECT_EQ(computed, 1);
	levels.Clear();
	EXPECT_EQ(levels.Of(k_Model, true, secondModel), 0b110);
	EXPECT_EQ(computed, 2);
	// a model the cache does not hold: every level, nothing worked out
	EXPECT_EQ(levels.Of(0x5678u, false, firstModel), mesh_detail::k_EveryLevel);
	EXPECT_EQ(computed, 2);
}

TEST(MeshDetail, AModelAskedForBeforeItLoadsHasItsLevelsWorkedOutOnceItIs)
{
	// asked for before its model is in the cache: every level, nothing kept; once loaded, its own levels, worked out
	// then; the readout counts it once a game
	constexpr entt::id_type k_Model = 0x9abcu;
	mesh_detail::ModelLevels levels;
	int computed = 0;
	const auto model = [&computed]() {
		++computed;
		return static_cast<uint8_t>(0b010);
	};
	EXPECT_EQ(levels.Of(k_Model, false, model), mesh_detail::k_EveryLevel);
	EXPECT_EQ(levels.Of(k_Model, false, model), mesh_detail::k_EveryLevel);
	EXPECT_EQ(computed, 0);
	EXPECT_EQ(levels.Of(k_Model, true, model), 0b010);
	EXPECT_EQ(levels.Of(k_Model, true, model), 0b010);
	EXPECT_EQ(computed, 1);
	EXPECT_TRUE(levels.NoteUnloaded(k_Model));
	EXPECT_FALSE(levels.NoteUnloaded(k_Model));
	EXPECT_EQ(levels.UnloadedCount(), 1u);
	levels.Clear();
	EXPECT_EQ(levels.UnloadedCount(), 0u);
	EXPECT_TRUE(levels.NoteUnloaded(k_Model));
}
