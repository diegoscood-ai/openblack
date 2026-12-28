/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <compare>
#include <cstdint>

#include <array>
#include <chrono>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace openblack
{

class Profiler
{
public:
	enum class Stage : uint8_t
	{
		PhysicsUpdate,
		LivingActionUpdate,
		SdlInput,
		UpdateUniforms,
		UpdateEntities,
		UpdateAudio,
		GuiLoop,
		EditorUpdate,
		GameLogic,
		ScriptsUpdate,
		CameraUpdate,
		HandRayCast,
		HandUpdate,
		HandPlace,
		SceneDraw,
		FootprintPass,
		ReflectionPass,
		ReflectionDrawSky,
		ReflectionDrawWater,
		ReflectionDrawIsland,
		ReflectionDrawModels,
		ReflectionDrawSprites,
		MainPass,
		MainPassDrawSky,
		MainPassDrawWater,
		MainPassDrawIsland,
		MainPassDrawModels,
		MainPassDrawSprites,
		GuiDraw,
		RendererFrame,
		FrameUpdaters,
		TurnMapRebuild,
		TurnMagic,
		TurnPhysicsObjects,
		TurnParticles,
		/// the mods' step of the turn (ModScriptsInterface::Turn: their events and turn hooks), within Game Logic
		TurnModScripts,
		MagicFrame,
		/// within Magic (frame), its parts (each summed over the frame): the spell seeds' globes, the weather, the ghosts
		/// and the effects' atoms, the tornados' carried things, the vortexes' ground effects, the hand's casting (and the
		/// fires' debug step), worship, the shields and the seeds, and the teleports, the vortexes over the land and the
		/// falling spell
		MagicFrameGlobes,
		MagicFrameWeather,
		MagicFrameAtoms,
		MagicFrameStorm,
		MagicFrameVortex,
		MagicFrameHand,
		MagicFrameWorship,
		MagicFrameShields,
		MagicFrameTeleport,
		PreDraw,
		DrawDescs,
		DrawUniforms,
		/// within the entity rows' write (RenderingSystem::WriteEntityRows): the first pass (each row's classes, range and
		/// place), the second (the rows' bodies, on the walk's pool) and what follows (the sinks merged, the entries)
		DrawRowsPlan,
		DrawRowsWrite,
		DrawRowsTail,
		/// (OPENBLACK_PROFILE_ROWS) the draw rows' own profile counts: the rows each write changed, the estimate of a
		/// write of the changed rows alone, the frame's inputs and the rows' reads counted
		DrawRowsCounting,
		DrawUpload,
		CreaturePhysiologyUpdate,
		CreatureLeashUpdate,
		CreatureMindUpdate,
		CreaturePlannerUpdate,
		CreatureLearningUpdate,
		CreatureLocomotionUpdate,
		CreatureObjectActionUpdate,
		CreatureCombatUpdate,
		CreatureFrame,
		CreatureLeashFrame,
		PathfindingUpdate,
		CreatureAnimationUpdate,
		CreatureHairUpdate,
		CreatureSkinUpdate,
		CreatureAudioUpdate,
		CreatureHandUpdate,
		CreatureFootprintsUpdate,
		CreatureModeUpdate,
		CreatureCaveUpdate,
		VegetationUpdate,
		MagicShieldsUpdate,
		ForestsUpdate,
		MiracleFxUpdate,
		FireUpdate,
		ExplosionUpdate,
		ReactionsUpdate,
		AnimalsUpdate,
		TeleportUpdate,
		TornadoUpdate,
		GestureUpdate,
		/// the mods' grass (docs/wiki/sdk/grass.md), within the main pass's island
		ModGrassDraw,
		/// the frame updaters' parts (within Frame Updaters) and the trees' bends (within Update Uniforms)
		FrameDynamics,
		FrameTrees,
		FrameHighDetail,
		FrameMobileDrawing,
		FrameLivingAnimations,
		FrameAnimations,
		FrameCarriedProps,
		FrameSharksAndFish,
		FrameEyes,
		UniformsTreeBends,
		/// the draw's preparation's parts (within Pre Draw) and the models' draw's (within Draw Models; the main pass's,
		/// the last pass that runs them)
		PreObjectRows,
		PreSkyAndLight,
		PreShadows,
		PreCloudsAndMists,
		/// the sky's own frame (its dome and sun), the clouds' land light (their shadows and the village lights stamped
		/// on the land's cells, the cells' texture), and the mists collected: parts of Pre: Sky and Light and Pre:
		/// Clouds and Mists, timed within them
		PreSky,
		PreCloudsLandLight,
		PreMists,
		/// within Pre: Clouds Land Light, the land cells' texels written and compared with the last ones sent, and their
		/// copy sent to the texture
		PreLandCellsWrite,
		PreLandCellsUpload,
		/// within Pre: Clouds Land Light too, the cells put back from the loaded ones, the stamps (the clouds' shadows and
		/// the rest) and the village lights
		PreLandRestore,
		PreLandStamps,
		/// within Pre: Land Stamps, the stamped cells' marks of the drawn blocks (land_light::StampedCellsKept), and the
		/// stamps applied to the cells
		PreLandStampsKept,
		PreLandStampsApply,
		PreVillageLights,
		PreSmoke,
		PreRainAndSnow,
		PreInfluenceCurtain,
		PreLights,
		PreParticles,
		/// within Pre: Particles, its parts (each summed over the frame's runs): the effects' golden showers and the
		/// scrolls' sparkles, the mesh pieces, the sorted and the queued effects, the hand's, the surfaces of revolution,
		/// the drawn joints kept, the shells and the camera's force field
		PreParticlesShowers,
		PreParticlesPieces,
		PreParticlesSorted,
		PreParticlesQueued,
		PreParticlesHand,
		PreParticlesSurfaces,
		PreParticlesJoints,
		PreParticlesShells,
		PreParticlesForceField,
		ModelsShadowReceivers,
		ModelsPoses,
		ModelsOpaque,
		ModelsPalette,
		ModelsQueue,
		/// the rest of the models' draw between those: the sprites' and dust's setup before the models, the models'
		/// setup before their poses, the rows' keys and plans before the opaque draw, and the blended things gathered
		/// before the queue
		ModelsSpriteSetup,
		ModelsSetup,
		ModelsRows,
		ModelsBlended,
		/// within Models: Rows: the setup (the sharks' rows, the read-outs, the hearts' rows), the blended models' keys
		/// in the list's order, the physics objects' split, the hearts' pass with the water rings, the villagers' ground
		/// blobs, and the far villagers with the nets
		ModelsRowsSetup,
		ModelsRowsBlendedKeys,
		ModelsRowsPhysics,
		ModelsRowsHeartsAndRings,
		ModelsRowsGroundBlobs,
		ModelsRowsFarAndNets,
		/// the land's blocks of lower detail made for the frame (Renderer::PrepareLandLod), within the island's draw of the
		/// first pass that draws it (the reflection's when there is one)
		LandLod,
		/// the poses the draw reads, made at the end of the draw's preparation (ecs::MakeDrawnPoses)
		PrePoses,
		/// the land's block textures painted this frame from their queue, the objects' shadows and prints baked into
		/// them included (LandIsland::UpdateBlockTextures)
		LandTextures,
		/// (frame stats) within Land Textures, each summed over the frame's steps: the strips painted, the prints baked,
		/// the finished blocks' texels sent to the land's texture, their tiles written again, and the low-res pages sent
		LandTexturesStrips,
		LandTexturesPrints,
		LandTexturesUpload,
		LandTexturesTile,
		LandTexturesLowRes,
		/// (frame stats) within Land LOD, each summed over the frame's blocks: the blocks made again (their triangles and
		/// vertices, on the worker pool, timed whole from the frame's thread), and their buffers written or copied
		LandLodVertices,
		LandLodUpload,
		/// (frame stats) within Textures: Prints, each summed over the frame's blocks: the block's sources gathered (the
		/// objects over it, their shadows' parts, the land's prints and the snow), its texels packed to the game's form,
		/// the objects' shadows drawn, their footprints printed, the land's own prints, the snow, the shadows applied, and
		/// the texels unpacked again
		PrintsSources,
		PrintsPack,
		PrintsShadows,
		PrintsFootprints,
		PrintsLand,
		PrintsSnow,
		PrintsApply,
		PrintsUnpack,
		/// (frame stats) within Prints: Shadows, each summed over the frame's blocks: the meshes' shadows projected onto
		/// the ground, their triangles rasterised into the mask, and the trees' shadows drawn from their textures
		ShadowsProject,
		ShadowsRaster,
		ShadowsTexture,
		/// (frame stats) the land's blocks walked whole each frame: the object draw list's inputs collected
		/// (draw_list::CollectBlocks), its blocks' states (draw_list::NextBlockState), the drawn blocks and the seams
		/// (DrawnBlocks, MarkSeams), the visible ones sorted (SortVisible), and the projected shadows' block states
		/// (shadow_list::FillBlocks)
		DrawListBlocks,
		DrawListBlockStates,
		DrawListSeams,
		DrawListSort,
		ShadowsBlocks,

		_count,
	};

	constexpr static std::array<std::string_view, static_cast<uint8_t>(Stage::_count)> k_StageNames = {
	    "Physics Update",              //
	    "Living Action Update",        //
	    "SDL Input",                   //
	    "Update Uniforms",             //
	    "Entities",                    //
	    "Audio",                       //
	    "GUI Loop",                    //
	    "Editor",                      //
	    "Game Logic",                  //
	    "Scripts (LHVM)",              //
	    "Camera",                      //
	    "Hand Ray Cast",               //
	    "Hand Update",                 //
	    "Hand Placement",              //
	    "Encode Draw Scene",           //
	    "Footprint Pass",              //
	    "Reflection Pass",             //
	    "Draw Sky",                    //
	    "Draw Water",                  //
	    "Draw Island",                 //
	    "Draw Models",                 //
	    "Draw Sprites",                //
	    "Main Pass",                   //
	    "Draw Sky",                    //
	    "Draw Water",                  //
	    "Draw Island",                 //
	    "Draw Models",                 //
	    "Draw Sprites",                //
	    "Encode GUI Draw",             //
	    "Renderer Frame",              //
	    "Frame Updaters",              //
	    "Turn: Map Rebuild",           //
	    "Turn: Magic",                 //
	    "Turn: Physics",               //
	    "Turn: Particles",             //
	    "Turn: Mod Scripts",           //
	    "Magic (frame)",               //
	    "Magic: Globes",               //
	    "Magic: Weather",              //
	    "Magic: Ghosts and Atoms",     //
	    "Magic: Storm Carried",        //
	    "Magic: Vortex",               //
	    "Magic: Hand Casting",         //
	    "Magic: Worship",              //
	    "Magic: Shields and Seeds",    //
	    "Magic: Teleport and Falling", //
	    "Pre Draw",                    //
	    "Draw Descs",                  //
	    "Draw Uniforms",               //
	    "Draw Rows: Plan",             //
	    "Draw Rows: Write",            //
	    "Draw Rows: Tail",             //
	    "Draw Rows: Counting",         //
	    "Draw Upload",                 //

	    "Creature Physiology",    //
	    "Creature Leash",         //
	    "Creature Mind",          //
	    "Creature Planner",       //
	    "Creature Learning",      //
	    "Creature Locomotion",    //
	    "Creature Objects",       //
	    "Creature Combat",        //
	    "Creature (frame)",       //
	    "Creature Leash (frame)", //
	    "Pathfinding Update",     //
	    "Creature Animation",     //
	    "Creature Hair",          //
	    "Creature Skin",          //
	    "Creature Audio",         //
	    "Creature Hand",          //
	    "Creature Footprints",    //
	    "Creature Mode",          //
	    "Creature Cave",          //
	    "Vegetation Update",      //
	    "Magic Shields",          //
	    "Forests",                //
	    "Miracle FX",             //
	    "Fire",                   //
	    "Explosions",             //
	    "Reactions",              //
	    "Animals",                //
	    "Teleport",               //
	    "Tornado",                //
	    "Gestures",               //
	    "Mods' Grass",            //
	    "Frame: Dynamics",        //
	    "Frame: Trees",           //
	    "Frame: High Detail",     //
	    "Frame: Mobile Drawing",  //
	    "Frame: Living Anims",    //
	    "Frame: Animations",      //
	    "Frame: Carried Props",   //
	    "Frame: Sharks and Fish", //
	    "Frame: Eyes",            //
	    "Uniforms: Tree Bends",   //
	    "Pre: Object Rows",       //
	    "Pre: Sky and Light",     //
	    "Pre: Shadows",           //
	    "Pre: Clouds and Mists",  //
	    "Pre: Sky",               //
	    "Pre: Clouds Land Light", //
	    "Pre: Mists",             //
	    "Pre: Land Cells Write",  //
	    "Pre: Land Cells Upload", //
	    "Pre: Land Restore",      //
	    "Pre: Land Stamps",       //
	    "Land Stamps: Marks",     //
	    "Land Stamps: Apply",     //
	    "Pre: Village Lights",    //
	    "Pre: Smoke",             //
	    "Pre: Rain and Snow",     //
	    "Pre: Influence Curtain", //
	    "Pre: Lights",            //
	    "Pre: Particles",         //
	    "Particles: Showers",     //
	    "Particles: Pieces",      //
	    "Particles: Sorted",      //
	    "Particles: Queued",      //
	    "Particles: Hand",        //
	    "Particles: Surfaces",    //
	    "Particles: Joints",      //
	    "Particles: Shells",      //
	    "Particles: Force Field", //
	    "Models: Shadow Recv",    //
	    "Models: Poses",          //
	    "Models: Opaque",         //
	    "Models: Palette",        //
	    "Models: Queue",          //
	    "Models: Sprite Setup",   //
	    "Models: Setup",          //
	    "Models: Rows",           //
	    "Models: Blended",        //
	    "Rows: Setup",            //
	    "Rows: Blended Keys",     //
	    "Rows: Physics",          //
	    "Rows: Hearts and Rings", //
	    "Rows: Ground Blobs",     //
	    "Rows: Far and Nets",     //
	    "Land LOD",               //
	    "Pre: Poses",             //
	    "Land Textures",          //
	    "Textures: Strips",       //
	    "Textures: Prints",       //
	    "Textures: Upload",       //
	    "Textures: Tile",         //
	    "Textures: Low Res",      //
	    "Land LOD: Vertices",     //
	    "Land LOD: Upload",       //
	    "Prints: Sources",        //
	    "Prints: Pack",           //
	    "Prints: Shadows",        //
	    "Prints: Footprints",     //
	    "Prints: Land",           //
	    "Prints: Snow",           //
	    "Prints: Apply",          //
	    "Prints: Unpack",         //
	    "Shadows: Project",       //
	    "Shadows: Raster",        //
	    "Shadows: Texture",       //
	    "Draw List: Blocks",      //
	    "Draw List: States",      //
	    "Draw List: Seams",       //
	    "Draw List: Sort",        //
	    "Shadows: Blocks",        //
	};

private:
	struct ScopedSection
	{
		inline explicit ScopedSection(Profiler* profiler, Stage stage)
		    : profiler(profiler)
		    , stage(stage)
		{
			profiler->Begin(stage);
		}
		inline ~ScopedSection() { profiler->End(stage); }

		Profiler* const profiler;
		const Stage stage;
	};
	/// A summed stage's run (BeginSummed), ended as it goes out of scope
	struct ScopedSummed
	{
		inline explicit ScopedSummed(Profiler* profiler, Stage stage)
		    : profiler(profiler)
		    , stage(stage)
		{
			profiler->BeginSummed(stage);
		}
		inline ~ScopedSummed() { profiler->EndSummed(stage); }
		ScopedSummed(const ScopedSummed&) = delete;
		ScopedSummed& operator=(const ScopedSummed&) = delete;

		Profiler* const profiler;
		const Stage stage;
	};

public:
	struct Scope
	{
		uint8_t level;
		std::chrono::system_clock::time_point start;
		std::chrono::system_clock::time_point end;
		bool finalized = false;
	};

	struct Entry
	{
		std::chrono::system_clock::time_point frameStart;
		std::chrono::system_clock::time_point frameEnd;
		std::array<Scope, static_cast<uint8_t>(Stage::_count)> stages;
	};

	void Frame();
	void Begin(Stage stage);
	void End(Stage stage);
	/// The same for a stage that may run more than once a frame: its time is the frame's runs summed
	void BeginSummed(Stage stage);
	void EndSummed(Stage stage);
	/// One write of the entities' rows' marks: whether a change named no entity (every row), and the entities named
	void CountDirtySet(bool all, uint64_t entities);
	/// One write's reads of other entities (ecs::RowReads): the edges, once each, and the entities read
	void CountRowReads(uint64_t edges, uint64_t sources);
	/// The most frame inputs the rows' writes count (graphics::row_inputs, a bit each)
	static constexpr size_t k_RowFrameInputs = 32;
	/// One write's frame inputs (graphics::row_inputs): the rows that read each one, by input, and the inputs whose
	/// version moved in it, a bit each
	void CountRowFrameInputs(std::span<const uint64_t> readers, uint32_t moved);
	/// One write's estimate of a write of the changed rows alone (the last write's rows, reads and frame inputs against
	/// this write's marks and moved inputs)
	struct RowEstimate
	{
		uint64_t rows {0};
		bool whole {false};   ///< a write that would write every row: the layout's, or a mark that named no entity
		bool unnamed {false}; ///< of those, one for a mark that named no entity (not the layout's)
		uint64_t changed {0};
		uint64_t own {0};                                  ///< rows whose own entity is marked
		uint64_t read {0};                                 ///< rows, not marked themselves, that read a marked entity
		uint64_t inputs {0};                               ///< rows in neither, one of whose frame inputs moved
		std::array<uint64_t, k_RowFrameInputs> byInput {}; ///< those rows, by each moved input they read
		uint64_t tileCrossings {0};                        ///< rows whose entity is in another draw tile than at the last write
	};
	void CountRowEstimate(const RowEstimate& estimate);
	/// How a refill went: the changed rows alone, or the whole refill and why
	enum class ChangedRows : uint8_t
	{
		Written,    ///< the changed rows alone
		NotKept,    ///< the last write left nothing to go on (a mark naming no entity, a layout, sizes)
		EveryRow,   ///< an input every row reads moved (settings, the land, the mods' looks, the blocks)
		OverShare,  ///< more rows changed than the share allows
		PlanMoved,  ///< a written row's slot, model or sort changed with no layout mark
		EntityGone, ///< a written row's entity is gone or lost its model
		_count,
	};
	void CountChangedRows(ChangedRows outcome, uint64_t rows);

	/// (frame stats) Draws counted by the stage open when each is submitted (ShaderProgram::Submit); the last slot holds
	/// those submitted with no stage open. Off, nothing is counted
	static constexpr size_t k_DrawSlots = static_cast<size_t>(Stage::_count) + 1;
	void SetDrawCounting(bool on) noexcept { _countDraws = on; }
	void CountDraw() noexcept
	{
		if (_countDraws)
		{
			++_draws.at(_openCount > 0 ? static_cast<size_t>(_open.at(_openCount - 1U)) : k_DrawSlots - 1);
			++_drawsCounted;
		}
	}
	/// Whether draws are counted, and how many were since the start (a caller's count of its own draws is the change)
	[[nodiscard]] bool CountsDraws() const noexcept { return _countDraws; }
	[[nodiscard]] uint64_t DrawsCounted() const noexcept { return _drawsCounted; }
	/// The last whole frame's counts
	[[nodiscard]] const std::array<uint32_t, k_DrawSlots>& DrawsLastFrame() const noexcept { return _drawsLast; }
	inline ScopedSection BeginScoped(Stage stage) { return ScopedSection(this, stage); }
	inline ScopedSummed BeginSummedScoped(Stage stage) { return ScopedSummed(this, stage); }

	/// Every `seconds`, log the average and worst time of each stage per frame (0 turns it off).
	/// Set from the OPENBLACK_PROFILE environment variable (seconds) at start-up.
	void SetSummaryInterval(float seconds) { _summaryInterval = seconds; }

	/// (openblack engine) Counters the summary logs after the stages, per interval (the incremental PrepareDraw).
	/// Counted only while the summary is on; off, a call
	/// is one test (Counting)
	enum class Counter : uint8_t
	{
		DrawRebuilds,      ///< full PrepareDraw rebuilds of the instances
		DrawRebuildsDirty, ///< of them, after a Registry::SetDirty (the others: a debug view turned on or off)
		DrawRows,          ///< the instance rows they wrote: the end of the last range (the debug boxes left out)
		DrawUploadBytes,   ///< the bytes they gave bgfx (UploadInstances: the rows up to the end of the last range, the whole
		                   ///< capacity with the debug boxes, 80 a row)
		SetDirtyCalls,     ///< Registry::SetDirty calls, those of Assign / AssignOrReplace / Remove / Reset too
		DrawRefills,       ///< PrepareDraws that wrote the instances again into the ranges they had
		DrawRefillRows,    ///< the rows they wrote (the end of the last range)
		DrawRefillBytes,   ///< the bytes they gave bgfx
		DrawRefillMisses,  ///< refills that found an entity with no room in the ranges it had, rebuilt instead
		DrawRefillAtomMisses, ///< refills that found no room for the frame's mesh atoms after the entities, rebuilt instead
		DrawPropsFrames,      ///< the refills of a frame whose carried props came or went (no new layout asked)
		DrawPropsRelaid,      ///< of them, those with no room left in a prop mesh's range, laid out again
		DrawPropsPath,        ///< of them, those whose rows from the props' first block alone were written again
		DrawPropsPathRelaid,  ///< those whose props found no room there, laid out again
		DrawPropsPathWhole,   ///< those whose changed rows before the props could not be written alone (a whole refill)
		DrawPropsPathMoved,   ///< those where a prop's destroy moved another thing's walk place (a whole refill)
		DrawPropsTailRows,    ///< the rows the props' frames wrote again from the props' first block
		BlockFactsDrawList,   ///< the land blocks the draw list walked for their facts (a land's first frame: all of them)
		BlockFactsShadows,    ///< the same, by the shadows' block list
		DropDraws,            ///< the C runtime's draws the physics' drops took for their frames as they were drawn
		BlockCullBlocks,      ///< the land blocks the draw list culled
		BlockCullOutside,     ///< of its 4 x 4 groups, those its box culled whole
		BlockCullInside,      ///< those its box found wholly in view
		BlockCullMixed,       ///< those whose blocks were culled each by its own corners
		BlockCullTested,      ///< the blocks culled by their own corners
		DrawUploads,          ///< the instance uploads (a whole copy is one; the rows that changed, one a run sent)
		DrawUploadUpdates,    ///< the buffer updates they made (bgfx::update calls)
		ListRebuilds,         ///< the object draw list's rebuilds
		ListRebuildsAsked,    ///< of them, with rebuilds asked for (a throw, a thing at rest, a reward, a script camera)
		ListRebuildsTurns,    ///< of them, with the turn past the last rebuild's by more than its interval
		ListRebuildsLand,     ///< of them, with the land pass's flag up
		ListOrderedDraws,     ///< the batches drawn from a range's rows put in the list's order (a range out of it)
		ListOrderedRows,      ///< the rows they drew
		ListOrderedNanos,     ///< the time the rows took to put in order and copy, in nanoseconds
		ListOrderedMostRows,  ///< the most rows one frame put in order
		ListOrderedMostNanos, ///< the longest one frame took over it, in nanoseconds
		ListOrderedShort,     ///< ranges drawn in their own order for want of room for the ordered copy
		PickGridPicks,        ///< the hand's picks along the ray through the grid
		PickGridCandidates,   ///< the things the grid gave them
		PickGridList,         ///< of them, the grid's list's, whose circles were worked out at the pick
		PickGridKept,         ///< the things the first test kept, tested in the walk's order
		MapCellsSyncs,        ///< the map cells' syncs (once a turn, and outside the turn when a reaction needs them)
		MapCellsWalked,       ///< the things their second pass walked
		MapCellsActions,      ///< the things they filed: new ones and moves
		MapCellsMoves,        ///< of them, the moves

		_count,
	};
	[[nodiscard]] bool Counting() const { return _summaryInterval > 0.0f; }
	/// (OPENBLACK_PROFILE_ROWS=1, with the summary on) the draw rows' own counts too: each write's rows compared with the
	/// last, the estimate of a write of the changed rows alone and the frame's inputs noted for it. Their cost is the
	/// stage DrawRowsCounting; off, the summary's stages are the game's own
	void SetRowCounting(bool on) noexcept { _rowCounting = on; }
	[[nodiscard]] bool CountingRows() const noexcept { return Counting() && _rowCounting; }
	/// One instance upload and the buffer updates it made
	void CountUploadUpdates(uint64_t updates)
	{
		if (Counting())
		{
			++_counters.at(static_cast<uint8_t>(Counter::DrawUploads));
			_counters.at(static_cast<uint8_t>(Counter::DrawUploadUpdates)) += updates;
		}
	}
	/// One rebuild of the object draw list, and which of its triggers were on (more than one can be)
	void CountListRebuild(bool asked, bool turns, bool land);
	/// A range's drawn rows put in the list's order and drawn from their copy: the rows, the batches and the time it
	/// took (`shortOfRoom`: no room for the copy, drawn in its own order instead)
	void CountListOrdered(uint64_t rows, uint64_t batches, uint64_t nanos, bool shortOfRoom);
	/// One pick through the hand pick's grid: the things it gave, those of its list, and those the first test kept
	void CountPickGrid(uint64_t candidates, uint64_t list, uint64_t kept);
	/// One sync of the map cells: the things its second pass walked, those it filed (new ones and moves) and the moves
	void CountMapCellsSync(uint64_t walked, uint64_t actions, uint64_t moves);
	/// The end of a frame's ordered draws: the frame's most rows and longest time kept
	void CountListOrderedFrame();
	/// A Registry::SetDirty, by its caller: a file and line, or (`line` 0) an operation and its component ("Assign",
	/// the component's type name); `layout`: one that has the draw lists made again. The first layout one since the
	/// last rebuild is taken as that rebuild's reason, else the first one of any kind
	void CountDirty(std::string_view where, std::string_view what, uint32_t line, bool layout = false, bool unnamed = false);
	/// (debug) the pieces of work timed in the profile window, each run summed, with the worst frame's sum
	enum class Timed : uint8_t
	{
		CollideRelease,          ///< a thing's collide data released as it leaves the map: the walkers and animals letting go
		MagicFire,               ///< the magic turn's fire effects
		MagicReactions,          ///< the magic turn's reactions
		MagicSpells,             ///< the magic turn's spells
		MagicFireballs,          ///< the magic turn's fireballs and the hand's targets among them
		TurnStart,               ///< the turn's start: weather, influence, the players' town turns, statistics, dances, worship
		ForestGrowth,            ///< the forests' and trees' turn
		LivingVillagerReactions, ///< the living list's villagers' reactions
		LivingVillagerStates,    ///< the living list's villagers' states (their walks and plans inside)
		LivingAnimals,           ///< the living list's animals (reaction and state)
		LivingCreatures,         ///< the living list's creatures (their whole turn)
		/// within TurnStart: the weather, the influence rings, the players' turn start, the parts of each player's
		/// turn (the temple, the towns, the stones, the computer mind, the rest), the statistics, the game's end, the
		/// dances and the worship
		TurnStartWeather,
		TurnStartInfluence,
		TurnStartPlayersStart,
		TurnStartPlayerTemple,
		TurnStartPlayerTowns,
		TurnStartPlayerStones,
		TurnStartPlayerMind,
		TurnStartPlayerRest,
		TurnStartStatistics,
		TurnStartGameEnd,
		TurnStartDances,
		TurnStartWorship,
		/// within MagicFire: the fire's debug hooks, the fire graphics' turn, the crackles' distances, the list's
		/// fires, and the sounds' slots with the freeing of the deleted fires
		MagicFireHooks,
		MagicFireGraphicTurn,
		MagicFireSoundReach,
		MagicFireList,
		MagicFireEnd,
		/// within TurnStartPlayerMind: each computer mind's sweeps of what is gone, its start, its look round its hand,
		/// its world's scores and the things' facts, and its turn's weighing
		PlayerMindSweeps,
		PlayerMindStart,
		PlayerMindScan,
		PlayerMindScores,
		PlayerMindTurn,
		/// within PlayerMindTurn: the scores its weighing asks the world for, each counted by its kind too
		PlayerMindScoring,
		/// the scaffolds' planned buildings (the minds' scores and the towns' planning): each place's test for a
		/// building, and a wonder's power there
		ScaffoldPlaceChecks,
		ScaffoldWonderPower,
		/// the hand's pick along the mouse ray, whole (with OPENBLACK_PICK_GRID=1, the grid's filing and things only)
		HandPick,
		/// within HandPick: the grid filed again, its things along the ray, put in the walk's order, the walk (over every
		/// thing, or the grid's), and the tests of the things the first test keeps
		HandPickGridFile,
		HandPickGridAlong,
		HandPickGridOrder,
		HandPickWalk,
		HandPickKept,
		/// the map cells' sync, in two parts: the second pass's walk over every thing with a place, and the filing of
		/// what it found (put in order, then each moved or new thing filed)
		MapCellsSyncWalk,
		MapCellsSyncApply,

		_count,
	};
	constexpr static std::array<std::string_view, static_cast<uint8_t>(Timed::_count)> k_TimedNames = {
	    "Collide data released",      //
	    "Magic turn: fire",           //
	    "Magic turn: reactions",      //
	    "Magic turn: spells",         //
	    "Magic turn: fireballs",      //
	    "Turn start",                 //
	    "Forest growth",              //
	    "Living: villager reactions", //
	    "Living: villager states",    //
	    "Living: animals",            //
	    "Living: creatures",          //
	    "Turn start: weather",        //
	    "Turn start: influence",      //
	    "Turn start: players' start", //
	    "Turn start: player temple",  //
	    "Turn start: player towns",   //
	    "Turn start: player stones",  //
	    "Turn start: player mind",    //
	    "Turn start: player rest",    //
	    "Turn start: statistics",     //
	    "Turn start: game end",       //
	    "Turn start: dances",         //
	    "Turn start: worship",        //
	    "Magic fire: debug hooks",    //
	    "Magic fire: graphic turn",   //
	    "Magic fire: sound reach",    //
	    "Magic fire: the list",       //
	    "Magic fire: slots, freeing", //
	    "Player mind: sweeps",        //
	    "Player mind: start",         //
	    "Player mind: scan",          //
	    "Player mind: scores",        //
	    "Player mind: weighing",      //
	    "Player mind: scoring",       //
	    "Scaffolds: place checks",    //
	    "Scaffolds: wonder power",    //
	    "Hand pick along the ray",    //
	    "Hand pick: grid filed",      //
	    "Hand pick: grid along",      //
	    "Hand pick: grid order",      //
	    "Hand pick: walk",            //
	    "Hand pick: kept tests",      //
	    "Map cells sync: walk",       //
	    "Map cells sync: apply",      //
	};
	/// One run of a timed piece of work took `nanos`
	void CountTimed(Timed timed, uint64_t nanos);
	/// One turn of the fires: the fires processed, those it made, the cells their spirals walked and the objects those
	/// gave (each heated or tested once per cell)
	void CountFireTurn(uint64_t fires, uint64_t created, uint64_t cells, uint64_t objects);
	/// One villager's state turn (Timed::LivingVillagerStates), in the state its turn started in, took `nanos`
	void CountVillagerState(uint8_t state, uint64_t nanos);
	/// One score a computer mind's weighing asked for (Timed::PlayerMindScoring), of its kind, took `nanos`
	void CountMindScore(uint8_t kind, uint64_t nanos);
	/// One animal's turn (Timed::LivingAnimals), in the top state its turn started in (255: its first turn), took `nanos`
	void CountAnimalState(uint8_t state, uint64_t nanos);
	/// One frame's land stamps: the blocks drawn, the stamps applied and skipped (over undrawn blocks only), and the
	/// blocks whose marks were written (cleared or marked)
	void CountLandStamps(uint64_t drawnBlocks, uint64_t applied, uint64_t skipped, uint64_t remarked, uint64_t slotsWalked);
	/// One particle collect's work: the drawn effects it walked and the sum of their atoms; `ordered` for the ordered
	/// walks (the Queued and hand effects), else the golden showers'
	void CountParticleWork(bool ordered, uint64_t effects, uint64_t atoms);
	/// Times its scope as one run of a timed piece of work, only while the profile window counts (else nothing)
	class TimedSection
	{
	public:
		explicit TimedSection(Timed timed);
		/// The same, also counted by a key: the villager's state for LivingVillagerStates (CountVillagerState), the score's
		/// kind for PlayerMindScoring (CountMindScore), the animal's top state for LivingAnimals (CountAnimalState)
		TimedSection(Timed timed, uint8_t key);
		~TimedSection();
		TimedSection(const TimedSection&) = delete;
		TimedSection& operator=(const TimedSection&) = delete;
		TimedSection(TimedSection&&) = delete;
		TimedSection& operator=(TimedSection&&) = delete;

	private:
		Profiler* _profiler {nullptr};
		Timed _timed;
		std::optional<uint8_t> _key;
		std::chrono::steady_clock::time_point _start;
	};
	/// A full PrepareDraw rebuild (`dirty`: after a SetDirty, else a debug view's) of `rows` rows that gave bgfx
	/// `uploadBytes`
	void CountDrawRebuild(bool dirty, uint64_t rows, uint64_t uploadBytes);
	/// Whether the next layout change would be the first since the last rebuild, so its object is worth naming
	[[nodiscard]] bool WantsLayoutObject() const { return Counting() && !_firstLayoutDirty.has_value(); }
	/// The object of the first layout change since the last rebuild: named now (`name`, an object about to go), or
	/// its entity's id (`entity`), named by the rebuild once the object is made (LayoutEntityToName)
	void NameLayoutObject(std::string name);
	/// `change`: the first change's caller (where, what and line), named instead when the object is gone by the rebuild
	void SetLayoutEntity(uint32_t entity, std::string change);
	[[nodiscard]] std::optional<uint32_t> LayoutEntityToName() const { return _firstLayoutEntity; }
	[[nodiscard]] const std::string& LayoutChangeToName() const { return _firstLayoutChange; }
	/// A PrepareDraw that wrote the instances again into the ranges they had (no rebuild of the draw lists), `rows` rows
	/// that gave bgfx `uploadBytes`
	void CountDrawRefill(uint64_t rows, uint64_t uploadBytes);
	/// One write of the entities' rows (a refill or a rebuild): the entity rows written, those whose bytes changed from
	/// the same entity's last written row, the movers' (a DrawPosition) among both, and each of the five 16-byte
	/// columns' changes (the matrix's four, then the colours')
	void CountRowChanges(uint64_t rows, uint64_t changed, uint64_t movers, uint64_t moversChanged,
	                     const std::array<uint64_t, 5>& columns);
	/// A refill that did not fit (`atoms`: the frame's mesh atoms had no room, else an entity's range), so the draw is
	/// rebuilt instead
	void CountDrawRefillMiss(bool atoms);
	/// A refill of a frame whose carried props came or went: `written` into the ranges it had, else laid out again
	void CountPropsFrame(bool written);
	/// A carried props' frame's write of the rows from the props' first block: `written` (with `tailRows` rows), else
	/// `relaid` (no room: laid out again) or neither (the changed rows before it could not be written alone)
	void CountPropsPath(bool written, bool relaid, uint64_t tailRows);
	/// A carried props' frame where a prop's destroy moved another thing's walk place: a whole refill instead
	void CountPropsPathMoved();
	/// The land blocks walked this frame for their facts, by the draw list and by the shadows (none on a frame that keeps them)
	void CountBlockFacts(uint64_t drawList, uint64_t shadows);
	/// The C runtime's draws the drops took for their frames as they were drawn (one a drop a frame, as the original's)
	void CountDropDraws(uint64_t draws);
	/// The draw list's cull of the land's blocks: the blocks, its groups culled whole, wholly in view or neither, and the
	/// blocks culled by their own corners
	void CountBlockCull(uint64_t blocks, uint64_t outside, uint64_t inside, uint64_t mixed, uint64_t tested);

	[[nodiscard]] uint8_t GetEntryIndex(int8_t offset) const { return (_currentEntry + k_BufferSize + offset) % k_BufferSize; }

	constexpr static uint8_t k_BufferSize = 100;
	std::array<Entry, k_BufferSize>& GetEntries() { return _entries; }
	[[nodiscard]] const std::array<Entry, k_BufferSize>& GetEntries() const { return _entries; }

private:
	bool _countDraws {false};
	uint64_t _drawsCounted {0};
	std::array<Stage, 64> _open {};
	uint8_t _openCount {0};
	std::array<uint32_t, k_DrawSlots> _draws {};
	std::array<uint32_t, k_DrawSlots> _drawsLast {};
	std::array<Entry, k_BufferSize> _entries;
	uint8_t _currentEntry = k_BufferSize - 1;
	/// The frames begun, and each summed stage's frame and time so far in it (BeginSummed)
	uint64_t _frameNumber {0};
	std::array<uint64_t, static_cast<uint8_t>(Stage::_count)> _summedFrame {};
	std::array<std::chrono::system_clock::duration, static_cast<uint8_t>(Stage::_count)> _summed {};
	/// The rows' writes' marks (CountDirtySet): the writes, those of every row, and the entities named
	struct DirtySetTotals
	{
		uint64_t writes {0};
		uint64_t all {0};
		uint64_t entities {0};
	};
	DirtySetTotals _dirtySets {};
	/// The rows' reads of other entities (CountRowReads)
	struct RowReadTotals
	{
		uint64_t writes {0};
		uint64_t edges {0};
		uint64_t sources {0};
	};
	RowReadTotals _rowReads {};
	/// The rows' frame inputs (CountRowFrameInputs): the writes, and by input the rows that read it and the writes in
	/// which its version moved
	struct RowFrameInputTotals
	{
		uint64_t writes {0};
		std::array<uint64_t, k_RowFrameInputs> readers {};
		std::array<uint64_t, k_RowFrameInputs> moved {};
	};
	RowFrameInputTotals _rowFrameInputs {};
	/// The estimates (CountRowEstimate), summed, and the writes they cover
	struct RowEstimateTotals
	{
		uint64_t writes {0};
		uint64_t whole {0};
		uint64_t unnamed {0};
		RowEstimate sum {};
	};
	RowEstimateTotals _rowEstimates {};
	/// The refills by ChangedRows, and the rows the written ones wrote
	std::array<uint64_t, static_cast<size_t>(ChangedRows::_count)> _changedRowsRefills {};
	uint64_t _changedRowsWritten {0};
	uint8_t _currentLevel = 0;

	void Accumulate(const Entry& entry);
	float _summaryInterval = 0.0f;
	bool _rowCounting = false;
	struct StageTotals
	{
		double total = 0.0; // ms
		double worst = 0.0; // ms
		uint32_t runs = 0;
	};
	std::array<StageTotals, static_cast<uint8_t>(Stage::_count)> _totals {};
	double _framesTotal = 0.0; // ms
	double _framesWorst = 0.0; // ms
	uint32_t _frames = 0;
	std::chrono::system_clock::time_point _summaryStart {};

	void AppendCounters(std::string& text) const;
	std::array<uint64_t, static_cast<uint8_t>(Counter::_count)> _counters {};
	/// this frame's ordered rows and time so far (CountListOrdered), kept as the most by CountListOrderedFrame
	uint64_t _listOrderedFrameRows {0};
	uint64_t _listOrderedFrameNanos {0};
	/// Each timed piece of work's runs, time, time in the frame being counted and worst frame's time, in nanoseconds
	struct TimedTotals
	{
		uint64_t runs {0};
		uint64_t nanos {0};
		uint64_t frameNanos {0};
		uint64_t worstFrameNanos {0};
	};
	std::array<TimedTotals, static_cast<uint8_t>(Timed::_count)> _timed {};
	/// The entity rows' writes and their changes (CountRowChanges)
	struct RowChangeTotals
	{
		uint64_t writes {0};
		uint64_t rows {0};
		uint64_t changed {0};
		uint64_t movers {0};
		uint64_t moversChanged {0};
		std::array<uint64_t, 5> columns {};
	};
	RowChangeTotals _rowChanges {};
	/// The fires' turns and their sums (CountFireTurn), with the turn whose spirals gave the most objects
	struct FireTurnCounts
	{
		uint64_t fires {0};
		uint64_t created {0};
		uint64_t cells {0};
		uint64_t objects {0};
	};
	uint64_t _fireTurns {0};
	FireTurnCounts _fireTotals {};
	FireTurnCounts _fireBusiest {};
	/// The villagers' state turns by the state each started in, and each state's longest single turn
	std::array<TimedTotals, 256> _villagerStates {};
	std::array<uint64_t, 256> _villagerStateWorstRun {};
	/// How many states the profile window's text names, those of the worst frames first
	static constexpr size_t k_VillagerStatesShown = 8;
	/// The animals' turns by the top state each started in, and each state's longest single turn
	std::array<TimedTotals, 256> _animalStates {};
	std::array<uint64_t, 256> _animalStateWorstRun {};
	/// The computer minds' scores by their kind, and each kind's longest single score
	std::array<TimedTotals, 256> _mindScores {};
	std::array<uint64_t, 256> _mindScoreWorstRun {};
	/// The land stamps' frames and their sums (CountLandStamps)
	struct LandStampTotals
	{
		uint64_t frames {0};
		uint64_t drawnBlocks {0};
		uint64_t applied {0};
		uint64_t skipped {0};
		uint64_t remarked {0};
		uint64_t slotsWalked {0};
	};
	LandStampTotals _landStamps {};
	/// The particle collects' work (CountParticleWork): the ordered walks' [0] and the showers' [1]
	struct ParticleWorkTotals
	{
		uint64_t calls {0};
		uint64_t effects {0};
		uint64_t atoms {0};
		uint64_t mostEffects {0};
		uint64_t mostAtoms {0};
	};
	std::array<ParticleWorkTotals, 2> _particleWork {};
	/// CountDirty's callers: the strings are static (source_location's file names, entt's type names)
	struct DirtyCaller
	{
		std::string_view where;
		std::string_view what;
		uint32_t line = 0;
		auto operator<=>(const DirtyCaller&) const = default;
	};
	struct DirtyCount
	{
		uint64_t calls = 0;
		uint64_t rebuilds = 0; ///< the rebuilds it was the first SetDirty of
		uint64_t unnamed = 0;  ///< the calls that named no entity's row (every row marked), not the layout's
	};
	std::map<DirtyCaller, DirtyCount> _dirtyCallers;
	std::optional<DirtyCaller> _firstDirty;       ///< since the last rebuild
	std::optional<DirtyCaller> _firstLayoutDirty; ///< since the last rebuild, of those that change the layout
	/// (the first layout change's object since the last rebuild: its components, or its entity until it is named)
	std::optional<std::string> _firstLayoutObject;
	std::optional<uint32_t> _firstLayoutEntity;
	std::string _firstLayoutChange;
	/// the rebuilds by the object of their first layout change
	std::map<std::string, uint64_t> _layoutObjects;
	void ResetFirstDirty();
};

} // namespace openblack
