/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include <cstdint>

#include <algorithm>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <OnlineMapFile.h>
#include <gtest/gtest.h>

#include "ECS/Systems/Implementations/NetworkGameSystem.h"
#include "Gui/RoomBoxRules.h"
#include "Input/GamePackets.h"
#include "Online/LocalHost.h"
#include "Online/NetworkMap.h"
#include "Online/StartData.h"
#include "support/FileSystemFakes.h"
#include "support/InMemoryHostLink.h"

using namespace openblack;
using game_packets::Packet;
using game_packets::Type;
namespace network_map = online::network_map;

namespace
{
constexpr server::HostSettings k_TwoPlayers {
    .expectedPlayers = 2, .turnMilliseconds = 100, .waitForPlayersMilliseconds = 20000};

online::StartData Choices()
{
	online::StartData start {.map = "mpm_2p_1", .timeLimitMinutes = 15};
	start.targets.at(static_cast<size_t>(ecs::win_conditions::Type::TakeOverTowns)) = 2;
	return start;
}

std::vector<uint8_t> MapFileBytes(std::string_view script, std::span<const uint8_t> landscape)
{
	const auto bytes = onlinemap::Write(script, landscape);
	EXPECT_TRUE(bytes.has_value());
	return bytes.value_or(std::vector<uint8_t> {});
}
} // namespace

// The map's script names the unpacked landscape in place of its own: the text before LOAD_LANDSCAPE's path is kept,
// then the new path and a quote, then the rest from the script's own closing quote on; a script with no such line, or
// no closing quote, gives none
TEST(NetworkMap, TheScriptNamesTheUnpackedLandscape)
{
	EXPECT_EQ(network_map::ScriptNamingLandscape("A\nLOAD_LANDSCAPE(\"Data\\Landscape\\x.lnd\")\nB", ".\\m.lnd"),
	          std::optional<std::string>("A\nLOAD_LANDSCAPE(\".\\m.lnd\"\")\nB"));
	EXPECT_FALSE(network_map::ScriptNamingLandscape("CREATE_TOWN(1)", ".\\m.lnd").has_value());
	EXPECT_FALSE(network_map::ScriptNamingLandscape("LOAD_LANDSCAPE(\"x", ".\\m.lnd").has_value());
}

// A map unpacks into the game's folder as its landscape and its script, both named after the map, and both go once
// the land is loaded; a missing map, or one whose lengths pass its end, unpacks into nothing
TEST(NetworkMap, AMapUnpacksIntoItsLandscapeAndScriptAndTheyGoAfter)
{
	test::MemoryFileSystem files;
	files.SetGamePath("game");
	const std::vector<uint8_t> landscape {1, 2, 3, 4};
	files.files[std::filesystem::path("game") / "Online Maps" / "mpm_2p_1.map"] =
	    MapFileBytes("LOAD_LANDSCAPE(\"Data\\Landscape\\Multiplayer\\a.lnd\")\n", landscape);
	const auto unpacked = network_map::Unpack(files, online::MapFile(Choices()));
	ASSERT_TRUE(unpacked.has_value());
	EXPECT_EQ(unpacked->landscape, std::filesystem::path("game") / "mpm_2p_1.lnd");
	EXPECT_EQ(unpacked->script, std::filesystem::path("game") / "mpm_2p_1.txt");
	EXPECT_EQ(files.files.at(unpacked->landscape), landscape);
	const auto& script = files.files.at(unpacked->script);
	EXPECT_EQ(std::string(script.begin(), script.end()), "LOAD_LANDSCAPE(\".\\mpm_2p_1.lnd\"\")\n");
	network_map::Remove(files, *unpacked);
	EXPECT_FALSE(files.Exists(unpacked->script));
	EXPECT_FALSE(files.Exists(unpacked->landscape));

	EXPECT_FALSE(network_map::Unpack(files, std::filesystem::path("Online Maps") / "none.map").has_value());
	files.files[std::filesystem::path("game") / "Online Maps" / "short.map"] = {9, 0, 0, 0, 0, 0, 0, 0};
	EXPECT_FALSE(network_map::Unpack(files, std::filesystem::path("Online Maps") / "short.map").has_value());
}

// Two players join the host in memory. Each computer's network game keeps the lobby's choices the host sent and gives
// them as the start once the host starts the game, once only, and from the start the game is a network game; then play
// begins on one computer: the host is asked for the turns, its packets go through the host, and each turn applies the
// host's superpacket, the other player's packets with this computer's. Leaving puts the single player session back
TEST(NetworkGameSystem, TwoPlayersStartTheHostsGameAndPlayThroughTheHost)
{
	game_packets::Reset();
	test::InMemoryHost network(k_TwoPlayers);
	network.host.SetStartData(Choices());
	ecs::systems::NetworkGameSystem one;
	ecs::systems::NetworkGameSystem two;
	EXPECT_FALSE(one.InGame());
	auto ownedLink = std::make_unique<test::InMemoryHostLink>(network, 1);
	auto* link = ownedLink.get();
	one.Join(std::move(ownedLink));
	two.Join(std::make_unique<test::InMemoryHostLink>(network, 2));
	EXPECT_TRUE(one.InGame());
	ASSERT_TRUE(network.host.Join(1, PlayerNames::PLAYER_ONE, 0));
	one.Update();
	EXPECT_FALSE(one.TakeStart().has_value()); // the host waits for the second player
	ASSERT_TRUE(network.host.Join(2, PlayerNames::PLAYER_TWO, 0));
	one.Update();
	two.Update();
	// One process stands for both computers: the second's start is taken first, then the first's session takes the
	// game's packets in its place
	const auto startTwo = two.TakeStart();
	ASSERT_TRUE(startTwo.has_value());
	EXPECT_EQ(*startTwo, Choices());
	EXPECT_TRUE(game_packets::IsNetworkGame());
	game_packets::SetSession(nullptr);
	EXPECT_FALSE(game_packets::IsNetworkGame());
	const auto startOne = one.TakeStart();
	ASSERT_TRUE(startOne.has_value());
	EXPECT_EQ(*startOne, Choices());
	EXPECT_TRUE(game_packets::IsNetworkGame()); // the game is a network game as its land loads
	EXPECT_FALSE(one.TakeStart().has_value());
	EXPECT_EQ(online::ConditionPicks(*startOne),
	          (std::vector<std::pair<ecs::win_conditions::Type, int32_t>> {{ecs::win_conditions::Type::TakeOverTowns, 2}}));

	static std::vector<std::pair<int32_t, PlayerNames>> applied;
	applied.clear();
	game_packets::SetHandler(Type::Tap, [](const Packet& packet) { applied.emplace_back(packet.value, packet.player); });
	one.BeginPlay();
	game_packets::Push({.type = Type::Tap, .value = 1, .player = PlayerNames::PLAYER_ONE});
	game_packets::Flush();
	const std::vector<Packet> fromTwo {{.type = Type::Tap, .value = 2, .player = PlayerNames::PLAYER_TWO}};
	network.host.Receive(2, fromTwo);
	game_packets::DispatchQueuedPackets(); // the host sent no turn yet
	EXPECT_TRUE(applied.empty());
	network.AdvanceTo(100);
	one.Update();
	game_packets::DispatchQueuedPackets();
	EXPECT_EQ(applied,
	          (std::vector<std::pair<int32_t, PlayerNames>> {{1, PlayerNames::PLAYER_ONE}, {2, PlayerNames::PLAYER_TWO}}));

	EXPECT_EQ(link->leaves, 0);
	one.Leave();
	EXPECT_FALSE(one.InGame());
	network.Deliver();
	const auto& toTwo = network.inboxes[2];
	EXPECT_TRUE(std::ranges::any_of(toTwo, [](const server::HostMessage& message) {
		const auto* change = std::get_if<server::PlayerListChange>(&message);
		return change != nullptr && change->left && change->client == server::ClientId {1};
	}));
	EXPECT_FALSE(game_packets::IsNetworkGame());
	game_packets::ClearHandlers();
	game_packets::Reset();
}

// The host's Start: the room's choices go to a host in the host's process, the host joins it through a link of that
// process and the other player through its own; both computers' network games take the room's choices as the start
TEST(LocalHost, TheRoomsChoicesStartBothComputersGames)
{
	game_packets::Reset();
	gui::room_box::HostChoices choices;
	const auto templates = ecs::win_conditions::ParseTemplate("FORMAP mpm_2p_1.txt\nWC_GROW_TREES: 40 10 100 5 20\n");
	gui::room_box::PickMap(choices, templates, "mpm_2p_1");
	gui::room_box::Tick(choices, ecs::win_conditions::Type::GrowTrees, true);
	gui::room_box::StepTimeLimit(choices, true, true);

	online::LocalHost host(k_TwoPlayers, 0);
	host.Host().SetStartData(choices.start);
	ecs::systems::NetworkGameSystem own;
	ecs::systems::NetworkGameSystem other;
	own.Join(host.LinkFor(1));
	other.Join(host.LinkFor(2));
	ASSERT_TRUE(host.Host().Join(1, PlayerNames::PLAYER_ONE, 0));
	ASSERT_TRUE(host.Host().Join(2, PlayerNames::PLAYER_TWO, 0));
	host.Advance(10);
	other.Update();
	const auto otherStart = other.TakeStart();
	game_packets::SetSession(nullptr);
	own.Update();
	const auto ownStart = own.TakeStart();
	ASSERT_TRUE(ownStart.has_value());
	ASSERT_TRUE(otherStart.has_value());
	EXPECT_EQ(*ownStart, choices.start);
	EXPECT_EQ(*otherStart, choices.start);
	EXPECT_EQ(ownStart->timeLimitMinutes, 90U);
	EXPECT_EQ(ownStart->targets.at(static_cast<size_t>(ecs::win_conditions::Type::GrowTrees)), std::optional<int32_t>(40));
	own.Leave();
	other.Leave();
	game_packets::Reset();
}
