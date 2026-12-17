/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <array>
#include <chrono>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <bgfx/bgfx.h>
#include <entt/fwd.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "ECS/LandPrints.h"
#include "Graphics/GraphicsHandle.h"
#include "Graphics/ModCrittersPass.h"
#include "Graphics/ModPlantsPass.h"
#include "Graphics/RendererInterface.h"
#include "ModPlants.h"
#include "ModPlantsLand.h"
#include "ModWater.h"

namespace openblack
{
class LandIslandInterface;
}

namespace openblack::graphics
{

/// The mods' plants' and critters' passes' state (docs/wiki/sdk/plants.md, critters.md), owned by the Renderer
/// (Renderer::_mods): what they keep between frames, and the work that reads only it (a cell's making, the footprints'
/// blocks). Its GPU buffers are let go as it goes, which the Renderer makes happen before bgfx does
struct ModPassesState
{
	ModPassesState() = default;
	ModPassesState(const ModPassesState&) = delete;
	ModPassesState& operator=(const ModPassesState&) = delete;
	~ModPassesState();

	/// The mods' plants of the cells about the camera, kept between frames, and the quad they are drawn on; made the
	/// first frame a mod's plant is drawn. The land's number, raised as a land is loaded, makes them all again
	std::unique_ptr<graphics::mod_plants_pass::PlantCache> plantCache;
	/// The cell whose making goes on across frames: its ground and its plants from the hash, read as it begins
	struct PlantMaking
	{
		glm::u16vec2 cell {0};
		mod_plants::Around around {};
		std::vector<mod_plants::Plant> plants;
		/// the footprints' and banks' triangles within the margin of it
		std::vector<mod_plants::PrintTriangle> prints;
		std::vector<mod_plants::PrintTriangle> banks;
		/// the land and kinds and the density it is made for, and the next kind whose plants are to be made from the hash
		uint64_t token {0};
		float density {0.0f};
		size_t nextKind {0};
		/// and its next candidate (mod_plants::PlantsOf's `candidates`)
		uint32_t nextCandidate {0};
	};
	std::optional<PlantMaking> plantMaking;
	/// the seconds of game time the mods' critters have counted, their loops' and animations' clock (0 paused)
	double critterSeconds {0.0};
	/// the share of the plants kept to hold the frame rate (mod_plants_pass::StepAutoShare), and when the last frame's
	/// plants were drawn (the real clock: drawing only, never in a check's run without mods)
	graphics::mod_plants_pass::AutoShare plantsAuto;
	/// the share the plants were drawn at, eased towards the frame's (mod_plants_pass::EaseShare); below 0 before the
	/// first
	float plantsDrawnShare {-1.0f};
	std::optional<std::chrono::steady_clock::time_point> plantsLastFrame;
	/// the cells within reach a camera's preparation left (PrepareModPlants)
	size_t plantsCellsMissing {0};
	/// the critters' spots on the ground kept by their cell (mod_critters_pass::SpotCache)
	graphics::mod_critters_pass::SpotCache critterSpots;
	/// each firefly's insect's place and heading last frame, by its firefly's number, for its heading from its motion
	struct FireflyHeading
	{
		glm::vec3 place {0.0f};
		float turn {0.0f};
	};
	graphics::mod_critters_pass::KeptStates<FireflyHeading> fireflyHeadings;
	/// the critters' frame's lists, kept between frames so their room is reused (made empty each frame)
	struct CritterFrame
	{
		std::vector<glm::vec3> fireflies;
		std::vector<glm::vec3> flowers;
		std::vector<glm::vec3> near;
		std::vector<graphics::mod_critters_pass::Spot> spots;
		/// `near` filed in squares (mod_critters_pass::NearGrid)
		graphics::mod_critters_pass::NearGrid nearGrid;
		/// the things the map files in the cells within reach, gathered once each
		std::vector<entt::entity> nearThings;
	};
	/// each butterfly's flight (mod_critters_pass::StepButterfly), by its spot, kept while it is drawn
	graphics::mod_critters_pass::KeptStates<graphics::mod_critters_pass::Butterfly> butterflies;
	/// each critter moved by a movement routine (mod_critters_pass::Mover), by its spot, kept while it is drawn
	graphics::mod_critters_pass::KeptStates<graphics::mod_critters_pass::Mover> movers;
	/// the frames the critters were drawn in, which the kept states are stamped with
	uint64_t critterFrameNumber {0};
	/// the street lanterns' flames, where the moths gather at night, gathered again only when the land or the number of
	/// lanterns changes (they never move)
	std::vector<glm::vec3> lanternFlames;
	uint64_t lanternsLand {0};
	size_t lanternsCount {0};
	CritterFrame critterFrame;
	/// the land the crabs' line was last logged for
	uint64_t crabsToldLand {0};
	bgfx::VertexBufferHandle plantQuad {bgfx::kInvalidHandle};
	/// a winged critter's body and two hinged wings (8 corners, 6 triangles), made with the plants' quad
	bgfx::VertexBufferHandle critterWings {bgfx::kInvalidHandle};
	bgfx::IndexBufferHandle critterWingIndices {bgfx::kInvalidHandle};
	bgfx::IndexBufferHandle plantQuadIndices {bgfx::kInvalidHandle};
	uint64_t plantLand {1};
	/// the hand's trail the plants bend by (mod_plants_pass::HandTrail)
	graphics::mod_plants_pass::HandTrail plantTrail;
	/// the hand's place at the plants' last frame, for its speed
	std::optional<glm::vec3> plantHandLast;
	/// A kept cell's sprites' rows in a static instance buffer of their own (made once as the cell is made, destroyed
	/// with it), its plants' ranges by kind and their weight for the budget
	struct PlantCellRows
	{
		uint64_t madeAt {0};
		/// its sprites' rows' range in the plants' shared buffers (plantArena, plantChunks) while it is within reach;
		/// none beyond it
		std::optional<graphics::mod_plants_pass::RowSlot> slot;
		/// its sprites' rows on the CPU: written into its range as it takes one, and sent each frame while it has none
		/// (its shared buffer could not be made)
		std::vector<glm::vec4> spriteRows;
		/// its mesh plants' rows (mod_plants_pass::MeshCellRowOf), one a plant: each frame the drawn ones of each kind are
		/// copied into the kind's one instanced draw, which thins and bends them in its shader
		std::vector<std::array<glm::vec4, 5>> meshRows;
		std::vector<graphics::mod_plants_pass::KindRange> ranges;
		graphics::mod_plants_pass::CellWeight weight;
		/// whether the frame's view sees it (its weight's sphere)
		bool seen {false};
	};
	std::map<uint32_t, PlantCellRows> plantCellRows;
	/// the plants' shared buffers: the ranges handed out to the cells (graphics::mod_plants_pass::RowArena) and each
	/// chunk's dynamic vertex buffer, a few in place of a static buffer a cell
	graphics::mod_plants_pass::RowArena plantArena {graphics::mod_plants_pass::k_ArenaChunkRows};
	std::vector<graphics::UniqueHandle<bgfx::DynamicVertexBufferHandle>> plantChunks;
	/// each of the land's materials' figure boxes (mod_ground::FigureBoxesOf; empty for one with no figure), and the land
	/// they were found for
	std::vector<std::vector<bool>> plantFigures;
	uint64_t plantFiguresLand {~0ULL};
	/// the land's fresh water (mod_plants::FreshWaterMapOf), and the land and river rules it was made for
	std::vector<bool> plantFresh;
	/// the cells a side the land's maps (its fresh water, beds, sea's nearness) were made at, which they are indexed by
	int plantMapSide {512};
	uint64_t plantFreshLand {~0ULL};
	/// whether the plants' land is volcanic (mod_plants::VolcanicLandOf), and the land it was read for
	bool plantVolcanicLand {false};
	/// where the sea is near each cell (mod_plants::SeaNearMapOf) and whether the land is a desert land
	/// (mod_plants::DesertLandOf), made with the land's fresh water
	std::vector<bool> plantSeaNear;
	bool plantDesertLand {false};
	/// the land's materials' words as the plants read them (ModScriptsInterface::MaterialWordsOfLand), taken again when
	/// their revision changes
	std::vector<mod_plants::MaterialWord> plantWords;
	std::optional<uint32_t> plantWordsRevision;
	/// The land's materials' words (ModScriptsInterface::MaterialWordsOfLand) taken again into plantWords when their
	/// revision changes, for the plants and the critters alike; true when they were
	template <typename Resolved>
	bool TakeLandWords(const Resolved& resolved, uint32_t revision)
	{
		if (plantWordsRevision == revision)
		{
			return false;
		}
		plantWords.resize(resolved.size());
		for (size_t i = 0; i < resolved.size(); ++i)
		{
			plantWords[i] = {.biome = static_cast<int8_t>(resolved[i].biomeWordIndex),
			                 .ground = static_cast<int8_t>(resolved[i].groundWordIndex)};
		}
		plantWordsRevision = revision;
		return true;
	}
	/// the model the Mods tab's plant preview last said it drew (DrawModPlantMeshPreview's one line)
	std::string plantPreviewTold;
	uint64_t plantVolcanicLandOf {~0ULL};
	mod_water::Rules plantFreshRules;
	uint64_t plantFreshRivers {0};
	/// the land's maps made again a step a frame as its rivers or the river rules change (its fresh water, its beds and
	/// their channels' index, where the sea is near, whether it is a desert land): those in use kept until all are
	/// made, then swapped in at once
	struct LandMapsJob
	{
		size_t step {0};
		mod_water::Rules rules;
		uint64_t rivers {0};
		std::vector<glm::vec2> riverBeds;
		std::vector<bool> fresh;
		std::vector<bool> beds;
		mod_plants::RiverBedIndex bedIndex;
		std::vector<bool> seaNear;
	};
	std::optional<LandMapsJob> landMapsJob;
	/// the cells the river beds lie over (mod_plants::RiverBedMapOf) and their triangles by cell, made with the fresh water
	std::vector<bool> plantBeds;
	mod_plants::RiverBedIndex plantBedIndex;
	/// the plants' pass's last four calls and its calls so far (ModPlantsStats::eyes, debug readouts only)
	std::array<ModPlantsEye, 4> plantEyes {};
	uint64_t plantCalls {0};
	/// each block's footprints' and banks' triangles (land_prints::PrintsAndBanksOver) with the
	/// land's revision they were read at, read as a cell near them is made; the land and kinds they were read for, and
	/// the margin the kept plants' shares were reckoned with
	struct PlantPrintBlock
	{
		uint32_t revision {0};
		std::vector<glm::vec2> prints;
		std::vector<glm::vec2> banks;
	};
	std::map<uint32_t, PlantPrintBlock> plantPrintBlocks;
	float plantPrintsMargin {-1.0f};
	/// the land and margin the blocks were read for, the boxes (grown by the margin) of the blocks changed since the
	/// plants' pass last read them, and the critters' cells' triangles within the margin (by the cell's number)
	uint64_t printBlocksLand {0};
	float printBlocksMargin {-1.0f};
	/// the land's count of blocks marked changed when the blocks were last polled: none walked while it is the same
	uint64_t printBlocksMarked {0};
	/// the land's prints and its streams' beds and channels the blocks are read with, the streams cut again only as
	/// they change (land_prints::RefreshPrintSources)
	ecs::land_prints::PrintSources printSources;
	/// (a queue: the plants' pass gives their shares again a few boxes a frame, in its time for them)
	std::deque<std::pair<glm::vec2, glm::vec2>> printChanged;
	struct PrintsNearCell
	{
		std::vector<mod_plants::PrintTriangle> prints;
		std::vector<mod_plants::PrintTriangle> banks;
	};
	std::unordered_map<uint32_t, PrintsNearCell> printCellsNear;
	/// the plants' clock the footprints' shares fade by: the game's frame steps (seconds), drawing only
	float plantClock {0.0f};
	/// each mesh kind's instance rows this frame (five a plant), copied from the kept cells' rows, kept between frames for
	/// their room
	std::vector<std::vector<std::array<glm::vec4, 5>>> plantMeshRows;
	/// each view's mesh kinds' rows kept in a buffer of their own, written again only when what they take changed: the
	/// signature of that (the cells, their making and each range's count), the buffer and its room
	struct PlantMeshKindRows
	{
		uint64_t signature {0};
		bool changed {true};
		uint32_t capacity {0};
		graphics::UniqueHandle<bgfx::DynamicVertexBufferHandle> rows;
	};
	std::map<uint8_t, std::vector<PlantMeshKindRows>> plantMeshKinds;
	/// each view's sprite kinds' rows drawn as one, kept the same way
	std::map<uint8_t, std::vector<PlantMeshKindRows>> plantSpriteKinds;
	/// a kind's sprites' draw this frame: from a cell's range of the shared buffers (rows, first, count), or its own rows
	/// sent (its first row among them), when its kind's draws go as one or it has no range
	struct PlantSpriteDraw
	{
		bgfx::DynamicVertexBufferHandle rows {bgfx::kInvalidHandle};
		uint32_t first {0};
		uint32_t count {0};
		uint32_t rowsFirst {0};
		const std::vector<glm::vec4>* sent {nullptr};
	};
	/// the plants' frame's lists, kept between frames so their room is reused (made again each frame)
	struct PlantFrame
	{
		/// a reshared cell's plants' new footprint shares
		std::vector<float> reshares;
		std::vector<const Texture2D*> sprites;
		std::vector<float> aspects;
		std::vector<const Texture2D*> tints;
		std::vector<const L3DMesh*> models;
		std::vector<float> modelHeights;
		std::vector<graphics::mod_plants_pass::CellWeight> seenWeights;
		std::vector<std::vector<std::pair<const std::array<glm::vec4, 5>*, uint32_t>>> meshTakes;
		std::vector<uint64_t> meshSignatures;
		std::vector<uint64_t> spriteSignatures;
		std::vector<std::vector<PlantSpriteDraw>> drawsOf;
	};
	PlantFrame plantFrame;
	/// the plants as the last frame drew them (GetModPlantsStats)
	ModPlantsStats plantStats;
	/// the game's wind as the plants sway in it, eased
	graphics::mod_plants_pass::Wind plantWind;

	/// What a plant cell's making reads of the frame: the kinds, the land, the land and kinds' token, the density, how
	/// far fresh water is read, the footprints' margin, and the frame's time in footprints (frame stats)
	struct PlantMakingInputs
	{
		std::span<const mod_plants::Kind> kinds;
		const mod_plants::LandReads& landReads;
		const LandIslandInterface& island;
		uint64_t token {0};
		float density {0.0f};
		int freshWaterReach {0};
		float printMargin {0.0f};
		float& printsInCellsMs;
		/// the cells made's parts' times this frame (ModPlantsStats::makingMs): its cells begun, their plants from the
		/// hash, and placed
		std::array<float, 5>& makingMs;
	};
	/// A part of a plant cell's making (mod_plants_pass::PlantCache::GrowPart): as it begins, its ground and its
	/// footprints near; its plants from the hash a kind at a time; then placed a few at a time, each on the land, its
	/// footprints' share reckoned; the next to place, or none once whole
	[[nodiscard]] std::optional<size_t> MakePlantCellPart(const PlantMakingInputs& in, glm::u16vec2 cell, size_t from,
	                                                      std::vector<graphics::mod_plants_pass::PlacedPlant>& placed,
	                                                      std::optional<std::chrono::steady_clock::time_point> until);
	/// A plant's footprints' share: of the banks for a sprite kind by fresh water, of the footprints for the others
	[[nodiscard]] static float PlantPrintShare(const graphics::mod_plants_pass::PlacedPlant& plant,
	                                           std::span<const mod_plants::Kind> kinds, float margin,
	                                           std::span<const mod_plants::PrintTriangle> prints,
	                                           std::span<const mod_plants::PrintTriangle> banks);
	/// A block's footprints' and banks' triangles, read once (again when the land marks it changed: PollPrintBlocks)
	[[nodiscard]] const PlantPrintBlock& PrintBlockAt(glm::ivec2 block);
	/// The blocks from first to last (x and z) not read yet, read together
	void ReadPrintBlocks(glm::ivec2 first, glm::ivec2 last);
	/// The footprints' and banks' triangles within `margin` of a cell (10 m), added to the lists
	void PrintsNear(glm::u16vec2 cell, float margin, std::vector<mod_plants::PrintTriangle>& prints,
	                std::vector<mod_plants::PrintTriangle>& banks);
	/// The blocks the land marks changed read again, their boxes kept for the plants' pass (printChanged) and the
	/// critters' cells there read again; all of them for another land or margin
	void PollPrintBlocks(float margin);
	/// The blocks read farther than `reach` from the eye let go once more than k_MostPrintBlocks are kept (read again
	/// when they are needed)
	void TrimPrintBlocks(glm::vec2 eye, float reach);
	/// The kept cells' rows: a dropped cell's let go, a changed one's made again, and a few new cells' written into
	/// the shared buffers a call; each mesh plant's rows by its kind's mesh height
	void KeepPlantCellRows(std::span<const float> modelHeights);
	/// Whether a place is on a footprint, or with `banks` on a bank too (the ground critters keep off them)
	[[nodiscard]] bool OnFootprint(glm::vec2 place, bool banks);
};

} // namespace openblack::graphics
