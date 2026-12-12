# Online: the network code to port

## Summary

A survey for the future online work, written from reading only (2026-12-10): what the community decompilation
(bw1-decomp, Lionhead's 1.20) holds of the original's network play, what raffclar's tree has, what our tree already
has, and what each would need to fit our architecture. Online is parked until the game works offline
(user, 2026-10-24); its rows are counted in the dashboard's [online part](../project/dashboard.md#online), by the
[online rules](../project/progress/README.md#how-the-dashboard-groups-the-rows). Nothing here has been checked against
the frozen v1.42 exe: 1.20's code is the source, and where the patch changed code the exe's bytes win.

The short version: the original is pure input lockstep. Every input becomes a packet, the host orders every player's
packets into one superpacket per turn, every computer runs the whole world, and a small checksum is compared each
turn. bw1-decomp has decompiled almost all of it (the packets, the turn loop, the checksum, the lobby, the transport
library), with four gaps: the interface's per-turn step that turns input into packets, the game's network-base
wrapper, the start-game data and the multiplayer database. raffclar has a large working network game, but a deliberate
redesign (a dedicated server, WebSockets, up to 32 gods), so it cannot talk to the original and most of it is a
deviation. Our tree already has the single-player half of the packet path.

## The original

File references are to `bw1-decomp/src/` (1.20). Names of packet kinds in `Packet.h` are the decompilation's guesses:
the header says the original enumerator names are unrecovered (`Black/Packet.h:13-14`).

### Packets

- **The packet kinds:** `enum PACKET_TYPE` (`Black/Packet.h:15-102`), about 85 kinds: claiming a town, the creature,
  the hand's status and position, the camera, spells, the fight and leash packets, speech, taunts, quitting, instant
  save and load, a forced out-of-sync, and debug and editor toggles. The payload shapes are
  `SETPACKET_FUNCTION_NUMBER` (`Packet.h:103-138`); `GPacket` is one union of payloads.
- **Applying a packet:** `GPacket::ProcessPacket` (`Black/Packet.cpp:87-787`) is decompiled, one switch of 86 cases,
  each applied to the sending player's interface or player (for example the hand's position, `Packet.cpp:242`, is how
  other players' hands move). Objects travel as an index plus a unique id (`SendObjectIndex`, `Packet.cpp:74`;
  `GetObjectFromIndex`, `Packet.cpp:788`).
- **Sending:** 34 `GGame::SetPacket` overloads (`Black/Game.cpp:3191-3463`), the packing of coordinates and hand
  vectors (`SendPacketCompressed`, `Game.cpp:3472`; `DecompressPacket`, `Game.cpp:3701`) and the flush to the network
  (`FlushPacketBuffer`, `Game.cpp:3945`). Other callers of `SetPacket` are the PC input, the creature's selection and
  lesson chooser, and the hand's states.
- **Gap:** the interface's per-turn step, `GInterface::Process`, is not decompiled (`Black/Interface.cpp` holds only
  57 lines of load, save and debug text). It is the step that turns local input into packets each turn, so what is
  sent each turn, and in what order, can only be read from the Ghidra export (`xref.py brief`). What is known of it
  is on [the engine loop](../engine/loop.md#the-interface-frames-send-packets-turns-apply-them).

### The turn loop and lockstep

- `GGame::Loop` (`Black/Game.cpp:1423`) runs, each pass, the buffered keys, then `ProcessNetworkPackets`
  (`Game.cpp:1332-1412`), then the packet flush. Turns run while the local timer says so, at most one a frame (ten in
  a network game); in a network game a turn runs only when the next event is a superpacket, so one superpacket is one
  turn. The clock is adjusted from the packets' arrival history (`Game.cpp:1376-1393`).
- A turn (`ProcessOneGameTurn`, `Game.cpp:1664`) first applies the superpacket (`ProcessGameInputs`, `Game.cpp:1098`
  → `GNetwork::ProcessOneSuperpacket`, `Black/Network.cpp:438-480`): the lobby's packets, then each player's block of
  packets, then the turn's checksum.
- **Single player takes the same path:** a single-player session is synchronous, and its writes are only queued
  locally and read back as the next turn's superpacket (`Lionhead/LHMultiplayer/ver4.0/LHSession.cpp:210`, `:245`,
  `:575`). Whether the v1.42 exe does the same is not checked.
- The host's message server builds one superpacket per game turn from the clients' packets and sends it to all
  (`LHMessageServer.cpp:147-165`), and tracks each player's last turn (`LHMessageServer.cpp:257-340`). The host can
  move to another player (`Network.cpp:227`); the server also sets the game's speed (`Network.cpp:354`).
- [The engine loop](../engine/loop.md#the-original-loop) and [the game clock](../engine/game-clock.md) describe the
  same loop from the exe.

### Staying in step

- **The checksum:** `GNetwork::PrepareCheckSum` (`Black/Network.cpp:77-112`) sums 20 words each turn: the synced
  random seed, the game turn, the object count, the living actions, the mobile objects, the creatures' minds and
  positions, the towns, the particles and the heap's allocations; they are cleared each turn (`Network.cpp:114`). The
  mobile objects' part is `MobileObject::AddMobileObjectCheckSum` (`Black/MobileObject.cpp:73`), the creature's in
  `Black/Creature.cpp:170-173` and `:2277-2288`. raffclar's notes say 8 of the 20 words are always 0; not checked.
- `SendNetworkChecksum` (`Network.cpp:427`) sends the turn's checksum, or with a full check a sum of a whole debug
  buffer (`Black/OOSDebug.cpp`) and waits for the others. Neither does anything in single player or with fewer than
  two players (`LHSession.cpp:67-140`).
- **Out of step:** the server compares a turn's checksums (`LHMessageServer.cpp:700-760`) and, on a mismatch, stops
  checking and tells everyone. Each player gets a yes/no box (`Network.cpp:164`, `:318-345`), writes its own land,
  data and text dumps, and the host sends its zipped map, which the others write out (`Network.cpp:401-414`). Nothing
  recovers the game.
- **Players leaving** (`Network.cpp:236-316`): the player's leash and spells are cancelled and its hand emptied; the
  team's lead passes to another member, or the god is lost and played by the computer. Speech packets:
  `Network.cpp:655`; the end-of-game scores: `Network.cpp:368`.

### The transport, the lobby and GameSpy

- **Lionhead's network library** (`Lionhead/LHMultiplayer/ver4.0/`, 28 files, about 690 functions): the transport,
  sessions, connections, TCP sockets, the lobby and its server, the message server, players, network events, HTTP,
  mail, and a recorder that saves and plays back network events (`LHMPPacketSave.cpp:18-188`). Empty or header-only:
  `LHNetErrors.cpp`, `Version.cpp`, most of `LHDatabase.cpp`, `LHPacket.h`, `LHDynamicQueue.h`, `LHUserID.h`.
- **Gap:** the game's wrapper over it, `Black/LHNetBase.cpp`, is empty (0 lines); `LHNetBase.h` declares its reads,
  shutdown, chat listening and presence calls, and the game reads every network event through it
  (`Network.cpp:220`).
- **The lobby:** `Black/Lobbybox.cpp` (18 methods: connect, disconnect, the network events, locking the game's state,
  choosing a lobby), `Black/GSLobbybox.cpp` (about 44) and `Black/BWGameSpy.cpp` (about 55); `GNetwork::Open`
  (`Network.cpp:135`) and the lobby's packets (`Network.cpp:564`). The default lobby server was Lionhead's own
  (`Network.cpp:69`), gone. `src/GameSpy/` is the GameSpy SDK's own C source; GameSpy's services are gone too.
- **The multiplayer front end:** `Black/FrontEndSetupMultiplayer.cpp` and about 20 `Black/MPFE*.cpp` files (channels,
  login, player details, downloads and file transfer, finding a game, map messages, clans, creature downloads), about
  380 functions; the message structs (`MPFE*Message.h`) are headers only. **Gap:** `MPFEStartGameData.cpp` is not
  decompiled (1 line).

### Maps and the database

- `MAX_MULTIPLAYER_PLAYERS` is 4 (`Black/MultiplayerConstants.h:4`). The multiplayer buildings' methods
  (`MultiMapFixed`) are spread over the building files; `PlannedMultiMapFixed.cpp` has its load and save.
- **The winning conditions** (`Black/WinCondition.cpp`, `Black/WinConditionTemplate.cpp`; the exe's
  `LoadConditionTemplate` at 0x7760A0, read at start from `Online Maps/ConditionTemplate.txt`): fifteen conditions, each
  a count and a target that stays done once reached; the template gives each map (a `FORMAP` line, matched by a
  substring of its name) a default target, its least and most, and the left and right button steps, in that column
  order; a line with `//` anywhere is skipped. The counts move only in a network game (`GPlayer::AddToCondition` and
  `SetCondition`, `Black/Player.cpp:2490-2512`, check `IsMultiplayerGame`; their callers are the building's end, a new
  town's completion, smashed buildings, a creature's kill, a town taken, a villager's death, trees grown, and each
  turn the stores' food and wood, the worship sites' prayer power and the towns' belief). Each turn after the
  players (`GPlayer::ProcessPlayers`, `:468-560`) the scores are each player's conditions done, a condition counting
  its count over its target (in the exe the two whole numbers divided as they are, `fild` / `fidiv` at 0x649C32, at
  the game's 24-bit precision, so the exact quotient rounded once to a float; then times the weight and added to the
  score, each rounded to a float), weighted by one over this computer's player's number of conditions; the first with all
  done wins, or the time limit (30 minutes by default, 10 to 1440 by the host, 600 turns a minute) ends the game, and
  the players are ranked by score, a tie going to the larger share of influence. Ported as pure rules in
  `ecs::win_conditions` (`src/ECS/WinConditions.h`); the counts' callers and the score history are not wired yet.
- **Gap:** `Black/MultiplayerDatabase.cpp` is a single stub; the database is not decompiled.
- **The network lands' files** (`Black/ServerLandscapeMap.cpp`, the same in the exe through `xref.py brief
  ServerLandscapeMap::LoadMap`, 0x7132B0): each land of the `Online Maps` folder is a `.map` file, a 32-bit length of
  the land's script, a 32-bit length of its landscape, the script's text, then the `.lnd` landscape (`LoadMap`,
  `ServerLandscapeMap.cpp:388`). The game reads the two parts the lengths give and checks nothing else: the file's size
  is not compared with them. Of the frozen copy's 32 maps, the 7 shipped ones (`mpm_*`, `fishtown_city`) end where
  their landscape ends; 25 maps made by players carry 2 to 14 zero bytes after it, which the game never reads.
- **The thumbnails** (`MapThumbImage::GetFromData`, `ServerLandscapeMap.cpp:161`; `LoadThumbnail`, `:353`): a `.thm`
  file beside each map starts with the 24 characters `LiOnHeAd server_map_file`, then four 32-bit numbers (the number
  of players, which the thumbnail does not keep, the citadels, the towns and the description's length,
  `Black/MapThumbImage.h:14-20`), the description, 9 bytes for each citadel and then each town (a 32-bit x and y and
  the owner's 8-bit number), and a 32-bit length of the picture with its RGB bytes. The six shipped `mpm_*` thumbnails
  follow it to their last byte (two to four citadels, 8 to 22 towns, pictures of 8112 to 39675 bytes); the maps made
  by players keep only a 36-byte description, two of them with a picture length past their end.

### The scripts

- There is no multiplayer challenge-script native: `Black/ScriptFunctionTable.cpp` has none (its `GAME_TYPE` is an
  object's type and `GAME_TEAM_SIZE` is football's). Ordinary natives check for a multiplayer game themselves, either
  refusing it or behaving differently (`Black/ScriptCamera.cpp:323-368`, `Black/ScriptFunctions.cpp:137-264`,
  `Black/ScriptInterface.cpp:26-95`, `Black/ScriptCreateOrCall.cpp:885`, `Black/Script.cpp:332`).
- A land script's `MULTIPLAYER_DEBUG` command is listed (`Black/Setup.cpp:297`, `Black/Script.h:161`); what it does is
  not traced.
- Not network play, despite their names: `Black/HandStateMultiPickUp.cpp` (the hand picking up several things) and
  `Black/LHInetWeather.cpp` (the weather from the internet, an online service).

## raffclar's tree

At `refs/remotes/raffclar/master` (`2d12b02b`, 2026-12-09) raffclar has a large network game that works, designed
anew rather than ported, and listed as deviations in his `docs/deviations.md` (about 98 multiplayer, network, online
and lobby rows):

- **Commands in place of packets:** `src/Commands/PlayerCommands.h` (about 80 command kinds; input makes a command
  that runs at the start of a later turn, single player included), `src/Commands/TurnCodec.*` (a binary codec), and
  `PlayerCommandSystemInterface.h` with `Implementations/PlayerCommandSystem.cpp` (submit, send, run a turn's
  commands, receive, turn ready, behind).
- **The network game and session:** `NetworkGameSystemInterface.h` with `Implementations/NetworkGameSystem.cpp` (join,
  ready, start, play: the world runs only the turns the server sends); `src/Online/` (about 110 files: the session,
  the turn stream and a jitter buffer, resync rules, UDP LAN discovery, a WebSocket client, the lobby room).
- **Staying in step:** `src/ECS/SyncedState.*` (a hash of every saved component, part by part),
  `SyncChecksumSystemInterface.h` with `Implementations/SyncChecksumSystem.cpp`, and desync reports
  (`src/Common/DesyncReports.*`, `src/Server/Desync*`).
- **A dedicated server:** `apps/openblack-server/` and `src/Server/` (about 50 files: the lockstep host, the turn
  pace, snapshots, the lobby game, signed tickets, a WebSocket server).
- **Lobby and front end:** `components/lobbyapi/`, `Implementations/LobbyClientSystem.cpp` and `LobbyRoomSystem.cpp`,
  `src/Gui/MultiplayerFrontEnd*`, the skirmish boxes, `src/GameSkirmish.cpp`, `src/GameSession.cpp`, multiplayer
  testbeds (`src/Debug/TestbedMultiplayer*.cpp`), and `src/CHLApi/PlayerNatives.cpp`. It needs vcpkg's curl with
  OpenSSL and WebSockets.

Where it departs from the original (his deviation rows): up to 32 players with a god each, where the original has at
most 4 gods with teams sharing one (row 92); a dedicated server that runs the world, where the original is input
lockstep with the host's message server (93); resync from the server's state and quick rejoin, where the original
cannot recover (94); one secure WebSocket, where the original uses Lionhead's TCP library and GameSpy, so an original
client cannot join (101); a hash of the whole synced state, where the original sums 20 words (108); binary frames in
place of superpackets (111); a buffer sized from the measured jitter, where the original's is fixed (127); a lobby
server list and modern LAN discovery in place of GameSpy's list (113, 194). His rows 151, 163 and 165 deal with the
scripts' player numbers and "the player that acts, not this computer's player". His notes cite multiplayer pages of
his own bw1-decomp fork, which our local copy does not have.

## openblack

Our tree has no transport, session, lobby or network code (every row of
[network play](../project/progress/multiplayer/network_play.md) but one is pending). What it has that online would
build on:

- **The single-player half of the packet path:** `src/Input/GamePackets.{h,cpp}` (38 packet kinds with the original's
  type numbers, the six-packet buffer, the flush once per loop pass, each packet with its sender, applied at the start
  of a later turn; its state in `Locator::inputState`), and the hand's and fights' packets
  (`src/ECS/CreatureHandPackets.*`, `src/ECS/CreatureFightPackets.*`). See
  [the engine loop](../engine/loop.md#the-interface-frames-send-packets-turns-apply-them).
- **The random streams:** the synced and the local stream through `Locator::gameRandom`
  (`src/Common/GameRandom*`; [random numbers](../engine/random.md)).
- **Determinism:** the fixed time step and the checks' per-turn state hash (`src/Debug/StateHash.*`), which is not the
  original's checksum: the checksum and the counters only it reads are not ported
  ([proving two runs are the same game](../engine/loop.md#proving-two-runs-are-the-same-game)).
- **The network lands' files:** `components/onlinemap` (from raffclar's tree) reads a `.map` file into its script and
  its landscape as the game does, the bytes after the landscape unread, and a `.thm` thumbnail into its description,
  citadels, towns and picture; a thumbnail whose lengths pass its end gives nothing. Nothing reads the `Online Maps`
  folder with them yet. Tests: `test/test_online_map_file.cpp`, `test/test_online_map_thumbnail.cpp` (synthetic
  files).
- **The lobby service's shapes:** `components/lobbyapi` (from raffclar's tree) holds the shapes of the calls of the
  openblack team's lobby service (its REST calls under `/api/v1` and the events of its push channel), the frames of a
  game socket (the room, joins and refusals, the start, the data print, the chat) and the join tickets (PASETO
  v4.public tokens and their claims), each read from and written to JSON (nlohmann's single header, in `externals/`).
  It opens no socket and calls no address; nothing in the game uses it yet. The service is the replacement for the
  original's gone ones (Lionhead's lobby and GameSpy), so it is presentation, not the original's design. Not taken: the
  index of the game files his site serves, and the tickets' signature check (it needs OpenSSL). Tests:
  `test/test_lobby_api_json.cpp`, `test/online/test_game_socket.cpp`, `test/online/test_join_ticket.cpp` (the
  token's encoding and claims, without his signature tests).
- **The network game's pure rules** (`src/Online`, from raffclar's tree, nothing calling them yet): the web
  addresses the game may call (`http_policy`: `https://` and `wss://` only, a browser only its page's origin, the
  loopback test), the interfaces of a web client and of a push channel with no transport behind them, the print of the
  game data a join compares (`game_data`: each file's size and FNV-1a hash, which kinds refuse a join), a client's input
  buffer sized from the jitter of the turns' arrivals (`TurnPlayout`), the red seconds shown while the server is silent
  (`server_silence`) and SHA-256 (`sha256`). All presentation and transport: none of them reads or writes the world.
  Left for later: his resync rule (it carries his choice of recovering a game out of step, which the original does not
  do) and the compare-log rule of his checksum. Tests: `test/test_http_policy.cpp`, `test/online/test_game_data_print.cpp`,
  `test/online/test_turn_playout.cpp`, `test/online/test_server_silence.cpp`, `test/online/test_sha256.cpp`.
- **The lobby service's client** (from raffclar's tree, nothing in the game uses it yet): `ecs::systems::LobbyClientSystem`
  (`LobbyClientSystemInterface.h`, `Implementations/LobbyClientSystem.cpp`) keeps the player's session with the openblack
  team's lobby service (a login gives an access token and a one-time refresh token, refreshed before it stops, a session
  resumed or signed in from the site) and makes its calls (the server list, the join tickets, the lobby rooms, the
  maps, clans, rankings and player details) through a web client and a push channel it is given; it opens no
  connection of its own. Not taken: the weather and the creature upload (they stand in for the original's gone
  services), the error reports' consent, and the operating system's store of the refresh token, which writes a
  secret to disk: only the store that keeps nothing is here. Tests: `test/test_lobby_client.cpp`, with a fake web
  client and push channel.
- **Players:** up to 8 player slots (`src/ECS/ActivePlayers.h`, the player components and archetype, other players'
  sparkles, colours and alliances); the code's multiplayer checks are mostly single-player guards.

## Pending

What adapting would take, for when online is unparked (CLAUDE.md: online waits until the end):

- **A session service** (done for single player): the game's packet session (`game_packets::SessionInterface`,
  `src/Input/GamePacketSession.h`) takes the loop's flush and gives each turn its packets. Single player has the
  local, synchronous one (`LocalSession`), the original's own split, so it is identical by construction; a network
  session will take its place through `game_packets::SetSession`, sending the flushes to the host and giving each
  turn the host's block (the superpacket). It is owned by the packets' own state (`Locator::inputState`), not a slot
  of its own, as the packets' list was.
- **The host** (done without a network): `server::LockstepHost` (`src/Server/LockstepHost.h`) is the message server
  of `LHMessageServer.cpp`, with no world and no connection. It takes the players as they join and starts the game
  when the last expected player joins or once the wait is over (`CheckReadyToGo`, `:380`; the wait is
  `LH_MSERVE_WAIT_FOR_PLAYERS_TIMEOUT`, 20000 ms, `LHMessageServer.h:26`), telling every player a leave for each one
  who never came (`GeneratePlayerLeftEvents`, `:415`). The turns then stand still until a player's game asks for
  them (`ProcessMServeClientRestartGameLoop`, `:445`); a stop holds them and the host's clock (`:503`). Each turn's
  time (the idle time, `LHConnectionServer.cpp:564-586`) it sends every player one superpacket: the blocks of packets
  that reached it since the last one, in their order, each applied as its sender's (`DoUnsolicitedProcessing`,
  `:145`; `GNetwork::ProcessOneSuperpacket`, `Black/Network.cpp:438`), empty turns too; a late host sends each turn it
  owes. A leave drops every player's blocks that wait for the next turn (`RemoveConnection`, `:169`). Not ported yet:
  the checksums, a join into a running game, the catch-up of a restarted host (`WeHaveNoBananas`, `:242`) and host
  migration. On a player's computer, `online::HostedSession` (`src/Online/HostedSession.h`) is the packet session of
  a network game: a flush goes to the host as one block, and a turn applies the next superpacket only once it is in,
  never a repeat or one past a gap; the map's clear keeps the superpackets in, since each computer has a different
  number in by then. Tests (`test/online/test_lockstep_host.cpp`) drive the host and two players' sessions through a
  fake network that holds each message on the way; nothing opens a connection yet.
- **The wire format** can be ported from the packet kinds, their payloads and their packing (`Packet.h`,
  `SendPacketCompressed`, `DecompressPacket`). Our packets name objects by entity; the original's index plus unique id
  needs an object id stable across computers.
- **The four gaps** (the interface's per-turn step, the network-base wrapper, the start-game data, the multiplayer
  database) need the Ghidra export, as bw1-decomp has nothing.
- **The checksum:** porting the 20 words means porting counters only network play reads; our state hash is stronger
  but is not the original's and cannot stand in for it on the wire.
- **The local player:** any turn code that reads "this computer's player" or its interface differs between computers;
  raffclar found and fixed several such reads, and ours need the same audit. Synced draws that depend on the frame
  rate ([random numbers](../engine/random.md#the-synced-stream-depends-on-the-frame-rate)) break lockstep between
  machines running at different rates.
- **raffclar's pieces** are already in Locator form (the command system, the synced-state hash, the session and server
  split), but his model is a deviation; each departure would be a chosen difference for the user, or his pieces are
  taken only where they match the original 1:1 (such as a command queue applied a turn later).
- **Mods online:** the Lua SDK is designed for it (CLAUDE.md Part 5: deterministic, sandboxed, the same mods and
  versions for every player); the session would have to compare the players' mod lists before a game starts.

Open questions, not settled by reading:

1. Should openblack play with the original's clients? That needs Lionhead's TCP protocol and its network events
   (`LHNetEvent.cpp:67`), and GameSpy, whose services are gone.
2. Does the v1.42 exe's single player go through the synchronous session as 1.20's does?
3. What does the land script's `MULTIPLAYER_DEBUG` command do?
4. Which multiplayer help scripts and belief rates apply ([network play](../project/progress/multiplayer/network_play.md#in-the-game))?
5. What exactly does the interface send each turn (the hand and the camera every turn?), and at what rate? That sets
   the bandwidth and the order the lockstep must keep.
