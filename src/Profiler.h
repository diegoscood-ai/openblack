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
		MagicFrame,
		PreDraw,
		DrawDescs,
		DrawUniforms,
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
		/// the mods' plants (docs/wiki/sdk/plants.md), within the main pass's island
		ModPlantsDraw,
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

		_count,
	};

	constexpr static std::array<std::string_view, static_cast<uint8_t>(Stage::_count)> k_StageNames = {
	    "Physics Update",       //
	    "Living Action Update", //
	    "SDL Input",            //
	    "Update Uniforms",      //
	    "Entities",             //
	    "Audio",                //
	    "GUI Loop",             //
	    "Editor",               //
	    "Game Logic",           //
	    "Scripts (LHVM)",       //
	    "Camera",               //
	    "Hand Ray Cast",        //
	    "Hand Update",          //
	    "Hand Placement",       //
	    "Encode Draw Scene",    //
	    "Footprint Pass",       //
	    "Reflection Pass",      //
	    "Draw Sky",             //
	    "Draw Water",           //
	    "Draw Island",          //
	    "Draw Models",          //
	    "Draw Sprites",         //
	    "Main Pass",            //
	    "Draw Sky",             //
	    "Draw Water",           //
	    "Draw Island",          //
	    "Draw Models",          //
	    "Draw Sprites",         //
	    "Encode GUI Draw",      //
	    "Renderer Frame",       //
	    "Frame Updaters",       //
	    "Turn: Map Rebuild",    //
	    "Turn: Magic",          //
	    "Turn: Physics",        //
	    "Turn: Particles",      //
	    "Magic (frame)",        //
	    "Pre Draw",             //
	    "Draw Descs",           //
	    "Draw Uniforms",        //
	    "Draw Upload",          //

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
	    "Mods' Plants",           //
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

		_count,
	};
	[[nodiscard]] bool Counting() const { return _summaryInterval > 0.0f; }
	/// A Registry::SetDirty, by its caller: a file and line, or (`line` 0) an operation and its component ("Assign",
	/// the component's type name); `layout`: one that has the draw lists made again. The first layout one since the
	/// last rebuild is taken as that rebuild's reason, else the first one of any kind
	void CountDirty(std::string_view where, std::string_view what, uint32_t line, bool layout = false);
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
	};
	/// One run of a timed piece of work took `nanos`
	void CountTimed(Timed timed, uint64_t nanos);
	/// One turn of the fires: the fires processed, those it made, the cells their spirals walked and the objects those
	/// gave (each heated or tested once per cell)
	void CountFireTurn(uint64_t fires, uint64_t created, uint64_t cells, uint64_t objects);
	/// One villager's state turn (Timed::LivingVillagerStates), in the state its turn started in, took `nanos`
	void CountVillagerState(uint8_t state, uint64_t nanos);
	/// One frame's land stamps: the blocks drawn, the stamps applied and skipped (over undrawn blocks only), and the
	/// blocks whose marks were written (cleared or marked)
	void CountLandStamps(uint64_t drawnBlocks, uint64_t applied, uint64_t skipped, uint64_t remarked);
	/// Times its scope as one run of a timed piece of work, only while the profile window counts (else nothing)
	class TimedSection
	{
	public:
		explicit TimedSection(Timed timed);
		/// The same, also counted by the villager's state (CountVillagerState)
		TimedSection(Timed timed, uint8_t villagerState);
		~TimedSection();
		TimedSection(const TimedSection&) = delete;
		TimedSection& operator=(const TimedSection&) = delete;
		TimedSection(TimedSection&&) = delete;
		TimedSection& operator=(TimedSection&&) = delete;

	private:
		Profiler* _profiler {nullptr};
		Timed _timed;
		std::optional<uint8_t> _villagerState;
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
	void SetLayoutEntity(uint32_t entity);
	[[nodiscard]] std::optional<uint32_t> LayoutEntityToName() const { return _firstLayoutEntity; }
	/// A PrepareDraw that wrote the instances again into the ranges they had (no rebuild of the draw lists), `rows` rows
	/// that gave bgfx `uploadBytes`
	void CountDrawRefill(uint64_t rows, uint64_t uploadBytes);
	/// A refill that did not fit (`atoms`: the frame's mesh atoms had no room, else an entity's range), so the draw is
	/// rebuilt instead
	void CountDrawRefillMiss(bool atoms);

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
	uint8_t _currentLevel = 0;

	void Accumulate(const Entry& entry);
	float _summaryInterval = 0.0f;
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
	/// Each timed piece of work's runs, time, time in the frame being counted and worst frame's time, in nanoseconds
	struct TimedTotals
	{
		uint64_t runs {0};
		uint64_t nanos {0};
		uint64_t frameNanos {0};
		uint64_t worstFrameNanos {0};
	};
	std::array<TimedTotals, static_cast<uint8_t>(Timed::_count)> _timed {};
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
	/// The land stamps' frames and their sums (CountLandStamps)
	struct LandStampTotals
	{
		uint64_t frames {0};
		uint64_t drawnBlocks {0};
		uint64_t applied {0};
		uint64_t skipped {0};
		uint64_t remarked {0};
	};
	LandStampTotals _landStamps {};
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
	};
	std::map<DirtyCaller, DirtyCount> _dirtyCallers;
	std::optional<DirtyCaller> _firstDirty;       ///< since the last rebuild
	std::optional<DirtyCaller> _firstLayoutDirty; ///< since the last rebuild, of those that change the layout
	/// (the first layout change's object since the last rebuild: its components, or its entity until it is named)
	std::optional<std::string> _firstLayoutObject;
	std::optional<uint32_t> _firstLayoutEntity;
	/// the rebuilds by the object of their first layout change
	std::map<std::string, uint64_t> _layoutObjects;
	void ResetFirstDirty();
};

} // namespace openblack
