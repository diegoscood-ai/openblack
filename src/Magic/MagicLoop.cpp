/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "MagicLoop.h"

#include <cstdio>
#include <cstdlib>

#include <array>
#include <optional>

#include "Audio/Services/SpellSounds.h"
#include "Core/Players.h"
#include "Core/Spell.h"
#include "Core/SpellSeed.h"
#include "ECS/Components/SpellSeed.h"
#include "ECS/Effects/Alignment.h"
#include "ECS/Effects/Reactions.h"
#include "ECS/Fire/FireDebugHooks.h"
#include "ECS/Fire/FireObjectTraits.h"
#include "ECS/Influence/Influence.h"
#include "ECS/MapCells.h"
#include "ECS/ObjectGhosts.h"
#include "ECS/Registry.h"
#include "ECS/Statistics.h"
#include "ECS/Systems/ComputerPlayerSystemInterface.h"
#include "ECS/Systems/DanceSystemInterface.h"
#include "ECS/Systems/FireSystemInterface.h"
#include "ECS/Systems/GameEndSystemInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/Implementations/HandGrain.h"
#include "ECS/Systems/Implementations/VillagerCover.h"
#include "ECS/Systems/Implementations/VillagerFire.h"
#include "ECS/Systems/Implementations/VillagerMourning.h"
#include "ECS/Systems/Implementations/VillagerShield.h"
#include "ECS/Systems/InfluenceSystemInterface.h"
#include "ECS/Systems/MagicShieldSystemInterface.h"
#include "ECS/Systems/MiracleFxSystemInterface.h"
#include "ECS/Systems/TeleportSystemInterface.h"
#include "ECS/Systems/TornadoSystemInterface.h"
#include "ECS/Systems/VortexSystemInterface.h"
#include "ECS/Systems/WeatherSystemInterface.h"
#include "ECS/Town/TownProcess.h"
#include "ECS/Trees.h"
#include "ECS/Weather/WeatherLoop.h"
#include "Fire/FireGraphic.h"
#include "GameClock.h"
#include "Hand/HandCasting.h"
#include "Locator.h"
#include "Magic/Gestures/PowerUpSystem.h"
#include "Magic/Objects/MagicTree.h"
#include "Objects/FallingSpell.h"
#include "Objects/MagicFireBall.h"
#include "Objects/ShieldDebugHooks.h"
#include "Particles/Creators/Chain.h"
#include "Particles/Creators/LightMap.h"
#include "Particles/Creators/Mesh.h"
#include "Particles/Creators/Mist.h"
#include "Particles/ParticleArcRules.h"
#include "Particles/ParticleManager.h"
#include "Particles/Rules/ExplodeObject.h"
#include "Particles/Rules/Fireball.h"
#include "Particles/Rules/LightningStrike.h"
#include "Particles/Utility.h"
#include "PlayerTurnOrder.h"
#include "Profiler.h"
#include "Spells/SpellFlock.h"
#include "Spells/SpellStormAndTornado.h"
#include "Worship/PlayerSpellIcons.h"
#include "Worship/Worship.h"

using namespace openblack;
using namespace openblack::magic;

namespace
{
/// The shields' objects (Locator::magicShieldSystem)
ecs::systems::MagicShieldSystemInterface& TheMagicShieldSystem()
{
	if (!Locator::magicShieldSystem::has_value())
	{
		std::fputs("magic: no shield service in the locator (Locator::magicShieldSystem)\n", stderr);
		std::abort();
	}
	return Locator::magicShieldSystem::value();
}

/// The dances (Locator::danceSystem)
ecs::systems::DanceSystemInterface& TheDanceSystem()
{
	if (!Locator::danceSystem::has_value())
	{
		std::fputs("magic: no dance service in the locator (Locator::danceSystem)\n", stderr);
		std::abort();
	}
	return Locator::danceSystem::value();
}

/// The players in the order of their turns: the seven player slots, then the neutral one
constexpr auto k_TurnPlayers = [] {
	std::array<PlayerNames, static_cast<size_t>(PlayerNames::_COUNT)> players {};
	for (size_t p = 0; p < players.size(); ++p)
	{
		players.at(p) = static_cast<PlayerNames>(p);
	}
	return players;
}();

ecs::systems::TeleportSystemInterface& TheTeleportSystem();

/// One part of a player's own turn
void PlayPlayerPart(PlayerNames player, player_turn::Part part)
{
	// (debug, OPENBLACK_PROFILE) each part's time counted in the profile window
	const auto timedAs = [part]() {
		switch (part)
		{
		case player_turn::Part::Temple:
			return Profiler::Timed::TurnStartPlayerTemple;
		case player_turn::Part::Towns:
			return Profiler::Timed::TurnStartPlayerTowns;
		case player_turn::Part::Stones:
			return Profiler::Timed::TurnStartPlayerStones;
		case player_turn::Part::Mind:
			return Profiler::Timed::TurnStartPlayerMind;
		default:
			return Profiler::Timed::TurnStartPlayerRest;
		}
	};
	const Profiler::TimedSection timed(timedAs());
	switch (part)
	{
	case player_turn::Part::Conditions:
		// the winning conditions of a network game: openblack plays no network game
		break;
	case player_turn::Part::Temple:
		// the player's citadel (ECS/Town/TownProcess.cpp)
		ecs::town_process::ProcessPlayerCitadel(player);
		break;
	case player_turn::Part::Towns:
		// each of the player's towns (ECS/Town/TownProcess.cpp)
		ecs::town_process::ProcessPlayerTowns(player);
		break;
	case player_turn::Part::Stones:
		// the travellers of the player's stones (Objects/MagicTeleport.cpp)
		TheTeleportSystem().PlayerTurn(player);
		break;
	case player_turn::Part::Alignment:
		// the waiting change moves the player's alignment (ECS/Effects/Alignment.cpp)
		ecs::effects::alignment::ProcessForPlayer(player);
		// the neutral player's alignment then goes back to 0, whatever its towns' desires moved it to
		if (player == PlayerNames::NEUTRAL)
		{
			ecs::effects::alignment::SetClamped(
			    player, ecs::effects::alignment::AfterAlignmentStep(player, ecs::effects::alignment::Get(player)));
		}
		break;
	case player_turn::Part::Mind:
		// the player's computer mind, when a land script switched it on; the neutral player has none
		// (ECS/Systems/Implementations/ComputerPlayerSystem.cpp)
		if (Locator::computerPlayerSystem::has_value())
		{
			Locator::computerPlayerSystem::value().PlayerTurn(player);
		}
		break;
	case player_turn::Part::Powers:
		// the player's tribal powers become the most its tribes gave it, at least 1. A wonder whose town a later player's
		// turn takes over for this one raises its tribal power only at this player's next turn (Core/Players.cpp)
		magic::players::ProcessTribalPowers(player);
		break;
	case player_turn::Part::Influence:
		// the player's influence power, which the heart beat reads (ECS/Influence/InfluenceSources.cpp)
		influence::CalculateInfluencePower(player);
		break;
	case player_turn::Part::Watching:
		// every ten thousand turns, the advisors' remark that another god watches (ECS/Town/TownProcess.cpp)
		ecs::town_process::ProcessPlayerWatching(player);
		break;
	}
}

/// The teleport stones (Locator::teleportSystem)
ecs::systems::TeleportSystemInterface& TheTeleportSystem()
{
	if (!Locator::teleportSystem::has_value())
	{
		std::fputs("magic: no teleport service in the locator (Locator::teleportSystem)\n", stderr);
		std::abort();
	}
	return Locator::teleportSystem::value();
}

/// What the tornadoes carry (Locator::tornadoSystem)
ecs::systems::TornadoSystemInterface& TheTornadoSystem()
{
	if (!Locator::tornadoSystem::has_value())
	{
		std::fputs("magic: no tornado service in the locator (Locator::tornadoSystem)\n", stderr);
		std::abort();
	}
	return Locator::tornadoSystem::value();
}

/// The vortices between the lands (Locator::vortexSystem)
ecs::systems::VortexSystemInterface& TheVortexSystem()
{
	if (!Locator::vortexSystem::has_value())
	{
		std::fputs("magic: no vortex service in the locator (Locator::vortexSystem)\n", stderr);
		std::abort();
	}
	return Locator::vortexSystem::value();
}

/// The game's fires; stops with a message when there are none (before the game or after it has gone)
ecs::systems::FireSystemInterface& Fires()
{
	if (!Locator::fireSystem::has_value())
	{
		std::fputs("magic: no fires in the locator (Locator::fireSystem)\n", stderr);
		std::abort();
	}
	return Locator::fireSystem::value();
}
} // namespace

void magic::OnLoadMap()
{
	ClearSpells();
	players::Reset();
	// every map cell is cleaned, both object lists emptied (ECS/MapCells). openblack's Registry::Reset follows (Game.cpp)
	ecs::map_cells::Clear();
	// the players' stone lists (Objects/MagicTeleport); also registers the REACT_TO_TELEPORT spread
	TheTeleportSystem().Reset();
	ecs::effects::reactions::Clear();
	Fires().Reset(); // the fires, then their graphics
	ecs::fire::ResetDebugHooks();
	fireball::Clear();
	TheMagicShieldSystem().Reset();  // Magic/Objects/MapShield, then Magic/Spells/SpellShield
	spell_storm::Clear();            // Magic/Spells/SpellStormAndTornado
	ecs::villager_fire::Clear();     // also registers the REACT_TO_FIRE spread
	ecs::villager_shield::Clear();   // ECS/Systems/Implementations/VillagerShield: the shield reaction states
	ecs::villager_cover::Clear();    // ECS/Systems/Implementations/VillagerCover: the hiding and panicking villagers
	ecs::villager_mourning::Clear(); // ECS/Systems/Implementations/VillagerMourning: the REACT_TO_DEATH followers and takers
	magic_tree::Clear(); // Magic/Objects/MagicTree (the forests that lost a magic tree)
	ecs::systems::hand_grain::Reset();
	// the climates, storms, rain and weather things (ECS/Weather)
	Locator::weatherSystem::value().Reset();
	hand_casting::OnLoadMap();            // Hand/HandCasting.cpp: the gestures, the hand FX, the utility effects
	particles::explode_object::Clear();   // the exploded meshes' queues
	particles::lightning_strike::Clear(); // the storms' queued fork strikes
	particles::object_arcer::Clear();     // the struck objects waiting for their arcs
	worship::OnLoadMap();            // Worship/Worship.cpp (after hand_casting: it registers the icon provider)
	ResetDebugHooks();
}

void magic::OnNewGame()
{
	// the interface is made again with the players: its gestures' state and its last seed type
	gestures::Reset();
	worship::player::Reset();
	// and nobody has had a miracle yet
	players::OnNewGame();
	// and the hand with it: its bracelets, bands, glow, charge and tribes' names
	if (Locator::miracleFxSystem::has_value())
	{
		Locator::miracleFxSystem::value().Reset();
	}
}

void magic::ProcessGameInputs()
{
	// the game inputs (the power-up system with the last frame's time) run before the game code
	hand_casting::ProcessTurn(); // Hand/HandCasting.cpp
}

void magic::ProcessTurnStart(uint32_t turn)
{
	// The game turn, the order of the calls.
	// (debug, OPENBLACK_PROFILE) each step's time is counted in the profile window (Profiler::TimedSection)
	//  1 the atmosphere's game update
	{
		const Profiler::TimedSection timed(Profiler::Timed::TurnStartWeather);
		weather::ProcessTurnStart(turn); // ECS/Weather/WeatherLoop.cpp
	}
	//  2 the influence rings (the towns' influence is their own turn's, in 3)
	{
		const Profiler::TimedSection timed(Profiler::Timed::TurnStartInfluence);
		Locator::influenceSystem::value().ProcessTurn(turn);
	}
	influence::RunDebugHooks(); // OPENBLACK_TEST_INFLUENCE (ECS/Influence/InfluenceDebugHooks.cpp)
	//  3 the players, in the order of the players and the neutral one last, each doing its whole turn before the next
	//    starts (PlayerTurnOrder.h), so the random numbers come in the order the original draws them
	{
		const Profiler::TimedSection timed(Profiler::Timed::TurnStartPlayersStart);
		ecs::town_process::StartPlayersTurn(); // ECS/Town/TownProcess.cpp
	}
	player_turn::Play(k_TurnPlayers, [](PlayerNames player, player_turn::Part part) { PlayPlayerPart(player, part); });
	//    then the players' statistics of the turn: the population's extremes and histories, the influence history
	{
		const Profiler::TimedSection timed(Profiler::Timed::TurnStartStatistics);
		ecs::player_statistics::ProcessTurn(turn); // ECS/Statistics.cpp
	}
	//    then, once every player has taken its turn, the end of a skirmish: a god with no temple is out
	//    (ECS/GameEndRules.cpp)
	if (Locator::gameEndSystem::has_value())
	{
		const Profiler::TimedSection timed(Profiler::Timed::TurnStartGameEnd);
		Locator::gameEndSystem::value().ProcessTurn(turn);
	}
	TheTeleportSystem().RunDebugHooks();   // OPENBLACK_TEST_TELEPORT (Objects/TeleportDebugHooks.cpp)
	// the local player's interface alignment, after the loop over the active players
	ecs::effects::alignment::UpdateInterfaceAlignment();
	//  4 the dances (ECS/Systems/Implementations/DanceSystem.cpp)
	{
		const Profiler::TimedSection timed(Profiler::Timed::TurnStartDances);
		TheDanceSystem().ProcessTurn();
	}
	//    (and the worship test hooks, the spell dispensers)
	{
		const Profiler::TimedSection timed(Profiler::Timed::TurnStartWorship);
		worship::ProcessTurn(turn); // Worship/Worship.cpp
	}
	                            // --- the global game lists: Game.cpp's ProcessPuzzleGamesTurn, between 4 and 5
}

void magic::ProcessForests(uint32_t turn)
{
	//  5 the forests and their trees: ECS/Trees.cpp (the spell forests are made by Magic/Spells/SpellForest)
	ecs::ProcessTreesTurn(turn);
	// --- the living things: Game.cpp's livingActionSystem, between 5 and 6
}

void magic::ProcessTurn(uint32_t turn)
{
	// (debug, OPENBLACK_PROFILE) each step's time is counted in the profile window (Profiler::TimedSection)
	//  6 the fire effects
	{
		const Profiler::TimedSection timed(Profiler::Timed::MagicFire);
		{
			const Profiler::TimedSection hooks(Profiler::Timed::MagicFireHooks);
			ecs::fire::RunDebugHooks(turn); // OPENBLACK_TEST_FIRE (ECS/Fire/FireDebugHooks.cpp)
		}
		{
			const Profiler::TimedSection graphics(Profiler::Timed::MagicFireGraphicTurn);
			ecs::fire::graphic::SetTurn(turn);
		}
		Fires().ProcessTurn();
	}
	//    the footballs: each one's own turn does nothing (ECS/Archetypes/BallArchetype.h)
	//  7 the reactions: the ones whose initiator went are deleted, then the next one of the list is offered again
	//    (ECS/Effects/Reactions.cpp)
	{
		const Profiler::TimedSection timed(Profiler::Timed::MagicReactions);
		ecs::effects::reactions::ProcessTurn();
	}
	//  8 the spells
	{
		const Profiler::TimedSection timed(Profiler::Timed::MagicSpells);
		ProcessSpells(turn);
	}
	{
		const Profiler::TimedSection timed(Profiler::Timed::MagicFireballs);
		fireball::ProcessTurn(turn); // Magic/Objects/MagicFireBall: the balls whose atoms are gone
		// the balls that are left: where the hand sees each, from its atom as the step left it (Particles/Rules/Fireball)
		particles::fireball_rules::UpdateHandTargets();
	}
	//  9 the particle containers (the particle system's turn, at the end of Game.cpp's scripts block; the spells' own
	//    PSys were stepped in 8)
	// 10 the physics' GameTurnUpdate (already in openblack)
	// 11 ProcessSpellParticlesEndOfLoop, 13 ProcessHandTurn: called by Game::GameLogicLoop at their steps
}

void magic::ProcessSpellParticlesEndOfLoop()
{
	// 11 the PSys game loop end, first each vortex's turn (its contents, its light map, the fades' end, the land under
	//    it; Locator::vortexSystem, ECS/Vortex). (pending) the object mover's step
	TheVortexSystem().ProcessTurn();
	// 11 then the PSys sounds
	//    (first the EXPLODE_OBJECT effect empties the exploded meshes' queue)
	particles::explode_object::GameLoopEnd(); // Particles/Rules/ExplodeObject.cpp
	//    then the other utility effects: the fire, the mana path, the belief sprite, the gesture, the lightning strike
	particles::utility::ProcessTurn(); // Particles/Utility.cpp
	//    (the turn's length in seconds)
	audio::spell_sounds::ProcessTurn(static_cast<float>(game_clock::MsPerTurn()) * 0.001f); // Audio/Services/SpellSounds.cpp
}

void magic::ProcessHandTurn()
{
	// (Game.cpp: the scripts, the weather things, the bookmarks, the climate and the belief come before)
	// 13 the hand's turn: the grain's raise (ECS/.../HandGrain.cpp), a held object no longer available is thrown, the
	//    hold type is updated, the clean-up; (pending) two more hand fields. The held object's ProcessInHand is NOT
	//    here: it runs at the turn's start (HandSystem::ProcessTurn, HandTurn.cpp)
	//    (the turn's length in seconds)
	ecs::systems::hand_grain::GameTurnUpdate(static_cast<float>(game_clock::MsPerTurn()) * 0.001f);
	//    then the hold (HandSystem::GameTurnUpdate, HandTurn.cpp)
	if (Locator::handSystem::has_value())
	{
		Locator::handSystem::value().GameTurnUpdate();
	}
	// (the rewards come after the dead list: not here)
}

void magic::Update(float seconds)
{
	// (debug, OPENBLACK_PROFILE) each part's time, summed over the frame, when a profiler is there
	auto* profiler = Locator::profiler::has_value() ? &Locator::profiler::value() : nullptr;
	std::optional<Profiler::Stage> part;
	const auto timePart = [profiler, &part](std::optional<Profiler::Stage> next) {
		if (profiler == nullptr)
		{
			return;
		}
		if (part.has_value())
		{
			profiler->EndSummed(*part);
		}
		part = next;
		if (part.has_value())
		{
			profiler->BeginSummed(*part);
		}
	};
	timePart(Profiler::Stage::MagicFrameGlobes);
	// the one-off spell seeds, with the frame's whole game ms
	if (Locator::miracleFxSystem::has_value())
	{
		Locator::miracleFxSystem::value().UpdateGlobes(game_clock::FrameGameMs());
	}
	timePart(Profiler::Stage::MagicFrameWeather);
	// the atmosphere's 3D update: the rain streaks (the rain system), by its own seconds (real ones inside the citadel
	// and in the falling spell's film)
	weather::UpdateFrame();
	timePart(Profiler::Stage::MagicFrameAtoms);
	// the decaying draw offsets (a ball thrown from this computer's hand drawn leaving it) shrink with the frame's game
	// ms; the game does it after each frame's draw, so each step takes the last frame's ms
	particles::manager::StepDrawOffsets(game_clock::FrameGameMs());
	// the effects' mesh atoms move between turns: the instances are rebuilt every frame while there are any
	if (particles::mesh_atoms::Any())
	{
		// (their rows are written at every refill, after the entities': no entity's row is named)
		Locator::entitiesRegistry::value().SetDrawDirty();
	}
	// the objects' ghosts melt with the game time step; drawn every frame while there are any
	ecs::object_ghosts::Update(seconds * 1000.0f);
	if (ecs::object_ghosts::Count() != 0)
	{
		// (drawn as the atoms are, written at every refill after the entities' rows: no entity's row is named)
		Locator::entitiesRegistry::value().SetDrawDirty();
	}
	// the PSys mists (the water cloud) go to mists::Submit (Particles/Creators/Mist.cpp)
	particles::mist_atoms::SubmitFrame(game_clock::FrameGameMs());
	// the light maps' land stamps (land_light)
	particles::light_map_atoms::SubmitFrame();
	// the chains' v-scroll with the frame's whole game ms (Particles/Creators/Chain.cpp)
	particles::chain_atoms::AdvanceScroll(static_cast<float>(game_clock::FrameGameMs()));
	timePart(Profiler::Stage::MagicFrameStorm);
	// what the tornados carry follows its atom (Locator::tornadoSystem, Particles/Rules/Storm.cpp)
	TheTornadoSystem().Update();
	timePart(Profiler::Stage::MagicFrameVortex);
	// the landscape vortexes' decal state and ground effects with the frame time, before every other effect's frame step
	// below, as they are drawn before the land (Locator::vortexSystem, ECS/Vortex.cpp)
	TheVortexSystem().UpdateGroundEffects(seconds);
	timePart(Profiler::Stage::MagicFrameHand);
	// the flames, steam and smoke with the game time step
	Fires().Update(seconds);
	// the gesture sampling and the power-up system (the frame's inputs), the in-hand PSys, the hand FX and the
	// utility effects (Hand/HandCasting.cpp)
	hand_casting::Update(seconds);
	timePart(Profiler::Stage::MagicFrameWorship);
	// the icons' charge rings, the sites' strain pulse, the totems' rise (Worship/Worship.cpp)
	worship::Update(seconds);
	// the flying flocks' cast effects, as each spell's draw steps its own (Spells/SpellFlock.cpp)
	spell_flock::StepCastEffects(game_clock::FrameGameMs());
	timePart(Profiler::Stage::MagicFrameShields);
	// the physical shields' drawing (the matrix lerped over the turn, the alpha)
	TheMagicShieldSystem().Update(seconds);
	// the seeds that follow their spell, drawn over it (Core/SpellSeed.cpp)
	seed::DrawSpells();
	shield_debug::OnFrame(); // OPENBLACK_TEST_SHIELD_FRAMES (test hook, ShieldDebugHooks.cpp)
	timePart(Profiler::Stage::MagicFrameTeleport);
	// the teleport stones' vortex, stepped with the frame time (Locator::teleportSystem, Objects/MagicTeleport.cpp)
	TheTeleportSystem().Update(seconds);
	// the landscape vortexes' effects over the land and their light maps' alpha, with the frame time, for the ones the
	// object draw list drew this frame (Locator::vortexSystem, ECS/Vortex.cpp)
	TheVortexSystem().UpdateOverLandEffects(seconds);
	// the falling spell and its finish frame callback (the sparks, the light bursts, the fall.cm2 camera) with the
	// frame time, after video::GetFallingSpell().ProcessFrame (Game.cpp)
	falling_spell::FrameUpdate();
	timePart(std::nullopt);
}
