# Progress dashboard

How far openblack has come, in one page and three parts, each counted on its own: the base game (reproducing Black &
White v1.42), the Lua mod SDK and online play.

<!-- dashboard:static -->

<a id="where-we-are"></a>

## 📊 Where we are

**🎮 Base game 99% of 12624 rows** · **🧩 SDK 17% of 161 rows** · **🌐 Online 45% of 235 rows**: three parts, each counted on its own.

**🎮 Base game: the features of the original**

![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/features-all.svg?v=08516364)

12382 of the original game's 12624 behaviours are done (7729 with a test, 1288 proven in play, 435 of them both, 3800 with neither) and 16 done as the user chose; 214 partial (1% of the rows' worth, 4 not measured yet); 0 inferred, not yet checked against the original. The SDK's and online's rows are counted in their own parts, below, in no score of the base game. Force-feedback (haptic) devices are left out for good (user, 2026-10-27): their 78 rows are counted apart, in no score.

**🧩 SDK: the Lua mod SDK**

![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 17%](bars/sdk-all.svg?v=df5f3139)

28 of the SDK's 161 rows are done and 0 done as the user chose; 0 partial (0% of the rows' worth); 0 inferred, 133 pending.

**🌐 Online: network play and the online services**

![🟩🟩🟩🟢🟨⬜⬜⬜⬜⬜ 45%](bars/online-all.svg?v=759cbe37)

75 of online's 235 rows are done; 13 partial (2% of the rows' worth, 6 not measured yet); 1 inferred, 119 pending. Online is parked (user, 2026-10-24: online waits until the game works offline).

**🔀 raffclar's work in our tree**

![🟩🟩🟨🟨🟨⬜⬜⬜⬜⬜ 37%](bars/raffclar-all.svg?v=70fb984e)

200 of the 953 pull requests we take from him are in our tree, 314 more in part (303 we have our own version of and 314 not taken are not counted).

**🧹 Code clean-up**

![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟧 9 of 10](bars/refactor-all.svg?v=b1871e62)

9 of the 10 code goals are reached; in 1 more, what is left stays on purpose.

<a id="base-game"></a>
<a id="features-of-the-original"></a>

## 🎮 Base game: features of the original

Each behaviour of the original game is one row of a [progress file](progress/INDEX.md): done, chosen (done the way the user chose), partial with the share done, inferred (written from an inference, not checked against the original) or pending. The score counts done and chosen as one, a partial row as its share, inferred and pending as nothing. A done row is *with a test* when its notes name one of the tests, and *in play* when they cite a played or real-input run; a row with both counts in each column, and *neither* counts the rest ([the rule](progress/README.md#how-the-dashboard-groups-the-rows)).

🟩 done · 🟢 chosen (done the way the user chose) · 🟨 partial (the share done) · 🟪 inferred (not checked against the original; counts 0) · ⬜ pending

| Family | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 🌍 World | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/family-world.svg?v=c6d4b4ad) | 1055 | 9 | 95 | 2 | 5 (2.6 done) | 0 | 1 |
| 🐉 Creature | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/family-creature.svg?v=4497d874) | 1322 | 45 | 60 | 0 | 34 (20.9 done) | 0 | 0 |
| 🏘️ Villagers, towns and animals | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/family-villagers-towns-and-animals.svg?v=ca13b816) | 905 | 22 | 52 | 4 | 14 (9.0 done) | 0 | 0 |
| ✋ Player and interface | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/family-player-and-interface.svg?v=eeee0dd8) | 1939 | 243 | 228 | 3 | 60 (40.5 done) | 0 | 0 |
| 📜 Story | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/family-story.svg?v=646f3711) | 1893 | 901 | 3304 | 0 | 77 (56.1 done) | 0 | 10 |
| 💾 Save and load | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 97%](bars/family-save-and-load.svg?v=b69a3dfc) | 101 | 50 | 13 | 0 | 11 (6.7 done) | 0 | 0 |
| ⚙️ Engine | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/family-engine.svg?v=03b63b4f) | 514 | 18 | 48 | 7 | 13 (8.5 done) | 0 | 1 |

Save and load gathers the rows about saved games from every domain, so each domain's line below counts the rest of its rows. The SDK's rows and the online rows are counted in their own parts ([SDK](#sdk), [online](#online)), in no score of the base game.

<a id="the-story-land-by-land"></a>

### 📜 The story, land by land

The story domain's rows by the land they belong to: the land's page, the quests the gold and silver scroll indexes list under it, and the sections about that land alone; a row about several lands, or none, is across the lands. The scripts, the rival gods and the easter eggs are not split by land. The story's open issues: [3 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:story).

| Land | Progress | Rows | Gold scrolls | Silver scrolls | The rest |
|---|---|---:|---:|---:|---:|
| [Land 1](progress/story/land_1.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/story-land-1.svg?v=89af0a1e) | 1154 | 100% of 527 | 100% of 555 | 98% of 72 |
| [Land 2](progress/story/land_2.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/story-land-2.svg?v=be234473) | 1258 | 100% of 518 | 100% of 676 | 98% of 64 |
| [Land 3](progress/story/land_3.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/story-land-3.svg?v=66f47e4c) | 325 | 100% of 178 | 100% of 114 | 100% of 33 |
| [Land 4](progress/story/land_4.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/story-land-4.svg?v=42c56076) | 446 | 100% of 301 | 100% of 99 | 99% of 46 |
| [Land 5](progress/story/land_5.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/story-land-5.svg?v=a2efa99a) | 541 | 100% of 212 | 99% of 298 | 92% of 31 |
| [Tutorial island](progress/story/tutorial_island.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/story-tutorial-island.svg?v=f7d6f5fe) | 53 | 99% of 52 | — | 98% of 1 |
| [Across the lands](progress/INDEX.md#story) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 98%](bars/story-across-the-lands.svg?v=08bce707) | 527 | — | 98% of 110 | 98% of 417 |

*Playable, land by land*: not counted. A land is playable when every system it uses works, and the rows do not say which lands use which system, so that share cannot be read from them; each land's line counts its story rows only.

<details><summary>Every domain</summary>

| Domain | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending | Issues |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| [Nature](progress/INDEX.md#nature) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-nature.svg?v=be3737b7) | 197 | 6 | 24 | 0 | 2 (0.9 done) | 0 | 0 |  |
| [Ocean](progress/INDEX.md#ocean) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-ocean.svg?v=f11f245a) | 38 | 0 | 21 | 0 | 0 | 0 | 0 |  |
| [Physics](progress/INDEX.md#physics) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-physics.svg?v=2619d59c) | 312 | 1 | 28 | 0 | 3 (1.7 done) | 0 | 0 |  |
| [Food, wood and resources](progress/INDEX.md#resources) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-resources.svg?v=8f27d033) | 112 | 2 | 0 | 0 | 0 | 0 | 0 |  |
| [Sky](progress/INDEX.md#sky) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-sky.svg?v=e656af33) | 183 | 0 | 0 | 2 | 0 | 0 | 0 |  |
| [Weather](progress/INDEX.md#weather) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-weather.svg?v=5f1c2639) | 117 | 0 | 3 | 0 | 0 | 0 | 0 |  |
| [Terrain](progress/INDEX.md#terrain) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/features-terrain.svg?v=763a1ea2) | 96 | 0 | 19 | 0 | 0 | 0 | 1 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:terrain) |
| [Creature](progress/INDEX.md#creature) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/features-creature.svg?v=4497d874) | 1322 | 45 | 60 | 0 | 34 (20.9 done) | 0 | 0 | [2 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:creature) |
| [Buildings](progress/INDEX.md#building) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-building.svg?v=fa7c69ec) | 213 | 5 | 8 | 0 | 1 (0.9 done) | 0 | 0 |  |
| [Towns](progress/INDEX.md#town) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-town.svg?v=ef1cb922) | 178 | 3 | 6 | 1 | 1 (0.7 done) | 0 | 0 |  |
| [Animals](progress/INDEX.md#animal) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/features-animal.svg?v=204ac0d1) | 85 | 2 | 0 | 0 | 1 (0.4 done) | 0 | 0 |  |
| [Villagers](progress/INDEX.md#villager) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/features-villager.svg?v=74adb495) | 310 | 10 | 36 | 3 | 9 (6.0 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:villager) |
| [Worship and belief](progress/INDEX.md#worship) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/features-worship.svg?v=f772bbac) | 119 | 2 | 2 | 0 | 2 (1.0 done) | 0 | 0 |  |
| [Gestures](progress/INDEX.md#gesture) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-gesture.svg?v=02a2c6c0) | 115 | 6 | 0 | 0 | 2 (1.5 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:gesture) |
| [Miracles](progress/INDEX.md#miracles) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-miracles.svg?v=19703ad5) | 621 | 9 | 139 | 0 | 13 (9.5 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:miracles) |
| [The hand](progress/INDEX.md#hand) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/features-hand.svg?v=f278c1eb) | 607 | 122 | 7 | 0 | 11 (7.5 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:hand) |
| [Interface](progress/INDEX.md#interface) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/features-interface.svg?v=573acd7e) | 283 | 43 | 1 | 3 | 4 (2.4 done) | 0 | 0 |  |
| [Camera](progress/INDEX.md#camera) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 98%](bars/features-camera.svg?v=cc154ecc) | 189 | 28 | 0 | 0 | 9 (5.9 done) | 0 | 0 |  |
| [Temple](progress/INDEX.md#temple) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 98%](bars/features-temple.svg?v=182926a5) | 88 | 5 | 2 | 0 | 6 (4.4 done) | 0 | 0 |  |
| [Skirmish and multiplayer lands](progress/INDEX.md#multiplayer) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 96%](bars/features-multiplayer.svg?v=51e05ef3) | 36 | 30 | 79 | 0 | 15 (9.3 done) | 0 | 0 |  |
| [Land 1](progress/story/land_1.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/story-land-1.svg?v=89af0a1e) | 50 | 374 | 741 | 0 | 7 (5.3 done) | 0 | 1 |  |
| [Land 2](progress/story/land_2.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/story-land-2.svg?v=be234473) | 37 | 189 | 1030 | 0 | 7 (4.4 done) | 0 | 1 |  |
| [Land 3](progress/story/land_3.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/story-land-3.svg?v=66f47e4c) | 5 | 45 | 275 | 0 | 0 | 0 | 0 |  |
| [Land 4](progress/story/land_4.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/story-land-4.svg?v=42c56076) | 13 | 29 | 407 | 0 | 1 (0.6 done) | 0 | 0 |  |
| [Land 5](progress/story/land_5.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/story-land-5.svg?v=a2efa99a) | 14 | 24 | 496 | 0 | 8 (4.5 done) | 0 | 3 |  |
| [Tutorial island](progress/story/tutorial_island.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/story-tutorial-island.svg?v=f7d6f5fe) | 8 | 28 | 20 | 0 | 2 (1.6 done) | 0 | 0 |  |
| [Across the lands](progress/INDEX.md#story) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 98%](bars/story-across-the-lands.svg?v=08bce707) | 258 | 73 | 198 | 0 | 11 (7.7 done) | 0 | 5 |  |
| [Scripts](progress/INDEX.md#scripts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-scripts.svg?v=5f4b4d62) | 1277 | 60 | 35 | 0 | 13 (10.5 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:scripts) |
| [Rival gods](progress/INDEX.md#rival_gods) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 99%](bars/features-rival-gods.svg?v=f8266b36) | 200 | 63 | 92 | 0 | 22 (18.1 done) | 0 | 0 |  |
| [Easter eggs](progress/INDEX.md#easter_eggs) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 96%](bars/features-easter-eggs.svg?v=6c9ecb70) | 31 | 16 | 10 | 0 | 6 (3.5 done) | 0 | 0 |  |
| [💾 Loading a save](progress/engine/saving_and_loading.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 97%](bars/save-loading.svg?v=68bf094d) | 6 | 6 | 2 | 0 | 1 (0.8 done) | 0 | 0 |  |
| [💾 Writing a save](progress/engine/saving_and_loading.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 96%](bars/save-saving.svg?v=998277e9) | 13 | 8 | 1 | 0 | 2 (1.4 done) | 0 | 0 |  |
| [💾 Kept in the save (one row for both halves)](progress/engine/saving_and_loading.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 97%](bars/save-both.svg?v=6fe30543) | 82 | 36 | 10 | 0 | 8 (4.6 done) | 0 | 0 |  |
| [Sound and music](progress/INDEX.md#audio) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-audio.svg?v=23966646) | 107 | 1 | 1 | 0 | 0 | 0 | 0 |  |
| [Video](progress/INDEX.md#video) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/features-video.svg?v=7784cf15) | 58 | 1 | 2 | 0 | 0 | 0 | 0 |  |
| [PC integration](progress/INDEX.md#pc_integration) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/features-pc-integration.svg?v=b7b0916c) | 55 | 1 | 3 | 1 | 2 (1.2 done) | 0 | 0 |  |
| [Rendering](progress/INDEX.md#rendering) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](bars/features-rendering.svg?v=f166d2aa) | 153 | 1 | 18 | 4 | 4 (2.4 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:rendering) |
| [Engine and files](progress/INDEX.md#engine) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟢 98%](bars/features-engine.svg?v=7f545d88) | 141 | 14 | 24 | 2 | 7 (5.0 done) | 0 | 1 | [7 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:engine) |

🐞 [Vanilla bugs](progress/vanilla_bugs/README.md): 243 bugs of the original logged (not features, so no score).

</details>

<a id="sdk"></a>

## 🧩 SDK

The Lua SDK for code mods (user, 2026-12-10, [decisions](decisions.md)): what a mod can reach and change, row by row, in the pages of `progress/sdk/`; how to write a mod is in the [SDK section](../sdk/README.md). The SDK is our own addition, not a behaviour of the original, so its rows count in this part only, by the same statuses and score as the base game's.

![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 17%](bars/sdk-all.svg?v=df5f3139)

🟩 done · 🟢 chosen (done the way the user chose) · 🟨 partial (the share done) · 🟪 inferred (not checked against the original; counts 0) · ⬜ pending

| Family | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 🧩 SDK: animals | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 5%](bars/sdk-family-animals.svg?v=280e1afe) | 1 | 0 | 0 | 0 | 0 | 0 | 20 |
| 🧩 SDK: buildings | ![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 17%](bars/sdk-family-buildings.svg?v=9b9d4622) | 1 | 0 | 0 | 0 | 0 | 0 | 5 |
| 🧩 SDK: creatures | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/sdk-family-creatures.svg?v=045536a1) | 0 | 0 | 0 | 0 | 0 | 0 | 7 |
| 🧩 SDK foundation | ![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 25%](bars/sdk-family-foundation.svg?v=d877bc35) | 16 | 0 | 0 | 0 | 0 | 0 | 49 |
| 🧩 SDK: meshes and textures | ![🟩🟩🟩⬜⬜⬜⬜⬜⬜⬜ 31%](bars/sdk-family-meshes-and-textures.svg?v=6a098705) | 5 | 0 | 0 | 0 | 0 | 0 | 11 |
| 🧩 SDK: rendering assets | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 10%](bars/sdk-family-rendering.svg?v=1a51993e) | 1 | 0 | 0 | 0 | 0 | 0 | 9 |
| 🧩 SDK: towns and villagers | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 14%](bars/sdk-family-towns-and-villagers.svg?v=cc893073) | 2 | 0 | 0 | 0 | 0 | 0 | 12 |
| 🧩 SDK: vegetation and grass | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 8%](bars/sdk-family-vegetation.svg?v=73e77f5d) | 1 | 0 | 0 | 0 | 0 | 0 | 11 |
| 🧩 SDK: the world | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 10%](bars/sdk-family-world.svg?v=1a51993e) | 1 | 0 | 0 | 0 | 0 | 0 | 9 |

<details><summary>Every SDK page</summary>

| Page | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending | Issues |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| [SDK: animals](progress/sdk/animals.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 5%](bars/sdk-animals.svg?v=280e1afe) | 1 | 0 | 0 | 0 | 0 | 0 | 20 |  |
| [SDK: buildings](progress/sdk/buildings.md) | ![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 17%](bars/sdk-buildings.svg?v=9b9d4622) | 1 | 0 | 0 | 0 | 0 | 0 | 5 |  |
| [SDK: creatures](progress/sdk/creatures.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/sdk-creatures.svg?v=045536a1) | 0 | 0 | 0 | 0 | 0 | 0 | 7 |  |
| [SDK foundation](progress/sdk/foundation.md) | ![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 25%](bars/sdk-foundation.svg?v=d877bc35) | 16 | 0 | 0 | 0 | 0 | 0 | 49 |  |
| [SDK: meshes and textures](progress/sdk/meshes_and_textures.md) | ![🟩🟩🟩⬜⬜⬜⬜⬜⬜⬜ 31%](bars/sdk-meshes-and-textures.svg?v=6a098705) | 5 | 0 | 0 | 0 | 0 | 0 | 11 |  |
| [SDK: rendering assets](progress/sdk/rendering.md) | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 10%](bars/sdk-rendering.svg?v=1a51993e) | 1 | 0 | 0 | 0 | 0 | 0 | 9 |  |
| [SDK: towns and villagers](progress/sdk/towns_and_villagers.md) | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 14%](bars/sdk-towns-and-villagers.svg?v=cc893073) | 2 | 0 | 0 | 0 | 0 | 0 | 12 |  |
| [SDK: vegetation and grass](progress/sdk/vegetation.md) | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 8%](bars/sdk-vegetation.svg?v=73e77f5d) | 1 | 0 | 0 | 0 | 0 | 0 | 11 |  |
| [SDK: the world](progress/sdk/world.md) | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 10%](bars/sdk-world.svg?v=1a51993e) | 1 | 0 | 0 | 0 | 0 | 0 | 9 |  |

</details>

<a id="online"></a>

## 🌐 Online

Network play, its rules, the online services and every row only a network game or the internet reaches, by the [online rules](progress/README.md#how-the-dashboard-groups-the-rows): whole pages, and the sections of offline pages whose heading starts "Online". Online is parked (user, 2026-10-24: it waits until the game works offline), so these rows count in this part only. What the decompilation and raffclar's tree hold for it: [the online survey](../online/README.md).

![🟩🟩🟩🟢🟨⬜⬜⬜⬜⬜ 45%](bars/online-all.svg?v=759cbe37)

🟩 done · 🟢 chosen (done the way the user chose) · 🟨 partial (the share done) · 🟪 inferred (not checked against the original; counts 0) · ⬜ pending

Each family holds the online pages and sections of the base family's domains.

| Family | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 🐉 Creature | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-family-creature.svg?v=c613fd0c) | 0 | 0 | 0 | 0 | 0 | 0 | 12 |
| 🏘️ Villagers, towns and animals | ![🟨🟨⬜⬜⬜⬜⬜⬜⬜⬜ 20%](bars/online-family-villagers-towns-and-animals.svg?v=2bdaf874) | 0 | 0 | 0 | 0 | 1 (0.6 done) | 0 | 2 |
| ✋ Player and interface | ![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 22%](bars/online-family-player-and-interface.svg?v=aaeebafe) | 0 | 0 | 21 | 0 | 11 (2.7 done) | 0 | 76 |
| 📜 Story | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩⬜ 90%](bars/online-family-story.svg?v=47111d0e) | 30 | 0 | 24 | 0 | 0 | 0 | 6 |
| ⚙️ Engine | ![🟢🟢🟢🟢🟢⬜⬜⬜⬜⬜ 53%](bars/online-family-engine.svg?v=7f2478e1) | 0 | 0 | 0 | 27 | 1 (0.5 done) | 1 | 23 |

<details><summary>Every online page</summary>

| Page | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending | Issues |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| [⏸️ Creature tattoos](progress/creature/creature_tattoos.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-creature-creature-tattoos.svg?v=133feffc) | 0 | 0 | 0 | 0 | 0 | 0 | 3 |  |
| [⏸️ Feeding and thrown things](progress/creature/feeding_and_thrown_things.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-creature-feeding-and-thrown-things.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Learning from feedback](progress/creature/learning_from_feedback.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-creature-learning-from-feedback.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Lessons and creature help](progress/creature/lessons_and_help.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-creature-lessons-and-help.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Creature locomotion](progress/creature/locomotion.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-creature-locomotion.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Creature saves and files](progress/creature/saves_and_files.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-creature-saves-and-files.svg?v=6a2a7f1f) | 0 | 0 | 0 | 0 | 0 | 0 | 4 |  |
| [⏸️ Football](progress/town/football.md) | ![🟨🟨🟨🟨🟨🟨⬜⬜⬜⬜ 60%](bars/online-town-football.svg?v=ea35544a) | 0 | 0 | 0 | 0 | 1 (0.6 done) | 0 | 0 |  |
| [⏸️ Special villagers](progress/villager/special_villagers.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-villager-special-villagers.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Hand physics](progress/hand/hand_physics.md) | ![🟨🟨🟨🟨🟨🟨🟨⬜⬜⬜ 70%](bars/online-hand-hand-physics.svg?v=9e666052) | 0 | 0 | 0 | 0 | 1 (0.7 done) | 0 | 0 |  |
| [⏸️ Navigation](progress/hand/navigation.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-hand-navigation.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Other players' hands](progress/hand/other_players_hands.md) | ![🟨🟨🟨⬜⬜⬜⬜⬜⬜⬜ 29%](bars/online-hand-other-players-hands.svg?v=f92e52cd) | 0 | 0 | 0 | 0 | 4 (2.0 done) | 0 | 3 |  |
| [⏸️ Holding a miracle and pouring](progress/hand/pouring.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-hand-pouring.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Key bindings](progress/interface/key_bindings.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-interface-key-bindings.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Main menu](progress/interface/main_menu.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-interface-main-menu.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Statistics: what is counted](progress/interface/statistics_counted.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-interface-statistics-counted.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Firestorm](progress/multiplayer/maps/firestorm.md) | ![🟩🟩🟩🟩🟩🟩🟩⬜⬜⬜ 72%](bars/online-multiplayer-maps-firestorm.svg?v=869f038a) | 0 | 0 | 21 | 0 | 5 | 0 | 3 |  |
| [⏸️ Four Gods](progress/multiplayer/maps/four_gods.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-multiplayer-maps-four-gods.svg?v=e41d6658) | 0 | 0 | 0 | 0 | 0 | 0 | 6 |  |
| [⏸️ Three Gods](progress/multiplayer/maps/three_gods.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-multiplayer-maps-three-gods.svg?v=045536a1) | 0 | 0 | 0 | 0 | 0 | 0 | 7 |  |
| [⏸️ Two Gods](progress/multiplayer/maps/two_gods.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-multiplayer-maps-two-gods.svg?v=045536a1) | 0 | 0 | 0 | 0 | 0 | 0 | 7 |  |
| [⏸️ Multiplayer rules](progress/multiplayer/multiplayer_rules.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-multiplayer-multiplayer-rules.svg?v=8bb63ed6) | 0 | 0 | 0 | 0 | 0 | 0 | 21 |  |
| [⏸️ Network play](progress/multiplayer/network_play.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-multiplayer-network-play.svg?v=99990afc) | 0 | 0 | 0 | 0 | 1 | 0 | 18 |  |
| [⏸️ Online services](progress/multiplayer/online_services.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-multiplayer-online-services.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Skirmish](progress/multiplayer/skirmish.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-multiplayer-skirmish.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Launch switches and stray files](progress/easter_eggs/launch_switches_and_files.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-easter-eggs-launch-switches-and-files.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Skirmish opponents](progress/rival_gods/skirmish_opponents.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-rival-gods-skirmish-opponents.svg?v=b09095fd) | 0 | 0 | 0 | 0 | 0 | 0 | 5 |  |
| [⏸️ Playground scripts](progress/scripts/playground_scripts.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/online-scripts-playground-scripts.svg?v=e7ae2baf) | 30 | 0 | 24 | 0 | 0 | 0 | 0 |  |
| [⏸️ File system and packs](progress/engine/file_system_and_packs.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-engine-file-system-and-packs.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Platforms and performance](progress/engine/platforms_and_performance.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-engine-platforms-and-performance.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Online services and PC extras](progress/pc_integration/online_services.md) | ![🟨⬜⬜⬜⬜⬜⬜⬜⬜⬜ 6%](bars/online-pc-integration-online-services.svg?v=4e2c1059) | 0 | 0 | 0 | 0 | 1 (0.5 done) | 0 | 8 |  |
| [⏸️ The real clock and calendar](progress/pc_integration/real_clock.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](bars/online-pc-integration-real-clock.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Villagers named after the player's contacts](progress/pc_integration/villager_names_from_contacts.md) | ![🟢🟢🟢🟢🟢🟢🟢⬜⬜⬜ 69%](bars/online-pc-integration-villager-names-from.svg?v=573c2731) | 0 | 0 | 0 | 27 | 0 | 1 | 11 |  |

</details>

<a id="unification-with-raffclars-tree"></a>
<a id="raffclars-work-in-our-tree"></a>

## 🔀 raffclar's work in our tree

Every pull request merged into his master (`e85e5360`, 2026-12-25), checked against our tree.

![🟩🟩🟨🟨🟨⬜⬜⬜⬜⬜ 37%](bars/raffclar-all.svg?v=70fb984e)

**503** in (200 ported, 303 our own version) · **314** partial · **439** pending · **314** n/a, not taken: CI and build tooling (165); online play and services, parked until the end (user, 2026-10-24) (70); his inspector and MCP adapter, parked by decision C-1 (40); his deviations from the original, not chosen by us (14); developer tools and behaviour the original does not have (8); his own docs pages (8); force-feedback device behaviour, not ported (user, 2026-10-27) (5); reverts (3); formatting (1).

The list, pull request by pull request: [raffclar-status.md](raffclar-status.md).

<a id="refactor"></a>

## 🧹 Code clean-up

How far the code follows the [code conventions](refactor-conventions.md#progress-counts); the notes on each goal are there.

🟩 done · 🟧 left on purpose · ⬜ pending

| Goal | Progress |
|---|---|
| [Mutable globals and file- or function-scope statics in game code](refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/refactor-mutable-globals-and-file-or-function.svg?v=07084c46) |
| [`Game::Instance()` call sites](refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/refactor-game-instance-call-sites.svg?v=07084c46) |
| [Plain `enum` declarations](refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/refactor-plain-enum-declarations.svg?v=07084c46) |
| [`new` / `delete` in game code](refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/refactor-new-delete-in-game-code.svg?v=07084c46) |
| [C arrays](refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/refactor-c-arrays.svg?v=07084c46) |
| [Direct file reads (`std::ifstream`, `fopen`)](refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟧🟧🟧🟧 ~60%](bars/refactor-direct-file-reads-std-ifstream-fopen.svg?v=ffebe33c) |
| [Comments naming the original binary (`fn_…`)](refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/refactor-comments-naming-the-original-binary-fn.svg?v=07084c46) |
| [Comments quoting the original's addresses](refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/refactor-comments-quoting-the-originals-addresses.svg?v=07084c46) |
| [Identifiers named after the original binary or unclear](refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/refactor-identifiers-named-after-the-original.svg?v=07084c46) |
| [Files that fail the CI's clang-format 17 check](refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](bars/refactor-files-that-fail-the-cis-clang-format-17.svg?v=07084c46) |

Also counted, with no goal: Locator services 29 → 161; Test files 151 → 1189.

<a id="milestones"></a>

## 🏁 Milestones

- **2026-10-22** · [The checks read the original's meshes](milestones.md#the-checks-read-the-originals-meshes)
- **2026-10-22** · [Mods: the SDK's version, the Mods page and data mods](milestones.md#mods-the-sdks-version-the-mods-page-and-data-mods)
- **2026-10-21** · [Faster builds](milestones.md#faster-builds)
- **2026-10-21** · [The leashes a creature knows in the state hash](milestones.md#the-leashes-a-creature-knows-in-the-state-hash)
- **2026-10-21** · [The top detail level draws the high meshes, chosen from Maximum Detail](milestones.md#the-top-detail-level-and-maximum-detail)
- **2026-10-20** · [Recreate the original, on raffclar's architecture](milestones.md#recreate-the-original-on-raffclars-architecture)

[All milestones](milestones.md).

<!-- /dashboard:static -->

## How the numbers are counted

- **Features of the original**: every behaviour of the original game is one row of the
  [progress files](progress/README.md), marked done, chosen, partial NN%, inferred or pending; behaviour the original
  does not have has no row ([Not in the original](not-in-the-original.md)). A score counts done and chosen as 1, a
  partial row as its share (a partial row not measured yet as 0), inferred and pending as 0 (user, 2026-10-21). A
  row only a force-feedback device reaches (the hand's and the creature's touch effects, the mushroom puzzle) has the
  `device` status and is out of the score, like `n/a` (user, 2026-10-27: haptics are not ported). A domain with no
  rows is not shown.
- **raffclar's work**: one count of the pieces of his work, each counted once, in or not in our tree:

  *raffclar's work = (closed port rows + newer pull requests in) / (all port rows + all newer pull requests that add
  features)*

  - *Part 1, his target build*: the rows of the [port audit](port-audit.md), which compared raffclar's `master` at
    `0222f9f5` with our tree. A row closes when our tree has the piece, in his layout, verified.
  - *Part 2, his newer pull requests*: those merged after that build whose gain to our feature rows, estimated in
    [raffclar_uplift.tsv](raffclar_uplift.tsv) (done 1, partial half), is above zero. One is in when a commit of ours
    says "Ported from raffclar/openblack PR #N". The rows of gain the ported ones carry are shown beside the count.
  - *Why no weights*: a port row has no estimated gain and a pull request is not split into port rows, so the two
    parts share no measure of size. Weighting either one would mean inventing numbers, so each piece counts as one.
    Pull requests with no feature gain (fixes, tools) and the ones already inside the target build are left out, so
    nothing is counted twice.
- **Refactor**: the counts of the [code conventions](refactor-conventions.md#progress-counts). A measure below 100%
  says what is left, and whether that part stays on purpose (an accepted exception).
- **Bars**: each bar is a small SVG file in [bars/](bars/), written by `docs/tools/progress_stats.py` and rewritten
  only when its numbers change: green done, striped yellow partial, grey pending, striped orange left on purpose,
  with the percentage inside. Its text form (the alt text, shown where images are not) is 10 squares, each a tenth of
  its total, rounded: 🟩 done, 🟨 partial, ⬜ pending, 🟧 left on purpose.
- **Families**: the domains are grouped into World, Creature, Villagers, towns and animals, Player and interface,
  Story and Engine; a family's line sums its members' rows (user, 2026-10-24). Two families are made from rows, not
  whole domains, by the rules in [progress/README.md](progress/README.md#how-the-dashboard-groups-the-rows) (no row's
  status changes, only where it is counted, and each row is counted once):
  - *Save and load*: the [saving and loading](progress/engine/saving_and_loading.md) page and every row of another
    domain about the saved game, in three parts: loading a save, writing one, and what is kept in the save, one row
    for both halves. The domains they come from count the rest of their rows.
  - *Story, land by land*: the story domain's rows by land (Land 1 to 5, the tutorial island, across the lands), each
    land with its gold scrolls, silver scrolls and the rest apart.
- **Three parts**: the *base game* is every row of the original's behaviour but the two parts below, and its score
  is the headline's. The *SDK* (user, 2026-12-10) is the rows of the pages under `progress/sdk/`, what the Lua mod SDK
  lets a mod reach and change: our own addition, not the original's, so it has a score of its own, by the same
  statuses; a sub-folder or a page of its own is a family, and until its pages have rows the part reads "0 of 0".
  *Online* (user, 2026-10-24: online waits until the game works offline) is network play, its rules, the online
  services and the online sections of offline pages, by the
  [online rules](progress/README.md#how-the-dashboard-groups-the-rows), grouped into families by the base family of
  the domain each page comes from. Neither part counts in the base game's score.
- **Done with a test**: a done row whose notes name a test of `test/`; the others are done without a test. Both are
  counted in every line; chosen rows are counted apart.
- **Playable by land**: not counted. The rows do not say which lands use which system, so a land's share of working
  systems cannot be read from them; the land lines count the story's rows only.

Each name links to its page; "N open" opens the fork's open issues for that area. The copy above is written by
`docs/tools/progress_stats.py` whenever the pages change (`tools/sync_docs.sh` runs it at every joint); the viewer
(`docs/index.html`) shows the same copy.
