# openblack wiki

How the original Black & White (v1.42) behaves, with addresses and formulas, and what openblack does.

- **Read it:** open `docs/index.html` through `docs/open_wiki.bat` (Windows), or browse [the pages](SUMMARY.md) here.
- **Start:** the [progress dashboard](wiki/project/dashboard.md) and [Reading this wiki](wiki/project/reading-the-wiki.md).
- **Three parts:** the game's reconstruction ([its progress](wiki/project/dashboard.md#base-game)), the Lua mod SDK (the [SDK section](wiki/sdk/README.md), [its progress](wiki/project/dashboard.md#sdk)) and online play (the [online survey](wiki/online/README.md), [its progress](wiki/project/dashboard.md#online)), each counted on its own.

*This page is written by `docs/tools/progress_stats.py`.*


<a id="where-we-are"></a>

## 📊 Where we are

**🎮 Base game 99% of 12624 rows** · **🧩 SDK 17% of 161 rows** · **🌐 Online 45% of 235 rows**: three parts, each counted on its own.

**🎮 Base game: the features of the original**

![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/features-all.svg?v=08516364)

12382 of the original game's 12624 behaviours are done (7729 with a test, 1288 proven in play, 435 of them both, 3800 with neither) and 16 done as the user chose; 214 partial (1% of the rows' worth, 4 not measured yet); 0 inferred, not yet checked against the original. The SDK's and online's rows are counted in their own parts, below, in no score of the base game. Force-feedback (haptic) devices are left out for good (user, 2026-10-27): their 78 rows are counted apart, in no score.

**🧩 SDK: the Lua mod SDK**

![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 17%](wiki/project/bars/sdk-all.svg?v=df5f3139)

28 of the SDK's 161 rows are done and 0 done as the user chose; 0 partial (0% of the rows' worth); 0 inferred, 133 pending.

**🌐 Online: network play and the online services**

![🟩🟩🟩🟢🟨⬜⬜⬜⬜⬜ 45%](wiki/project/bars/online-all.svg?v=759cbe37)

75 of online's 235 rows are done; 13 partial (2% of the rows' worth, 6 not measured yet); 1 inferred, 119 pending. Online is parked (user, 2026-10-24: online waits until the game works offline).

**🔀 raffclar's work in our tree**

![🟩🟩🟨🟨🟨⬜⬜⬜⬜⬜ 37%](wiki/project/bars/raffclar-all.svg?v=70fb984e)

200 of the 953 pull requests we take from him are in our tree, 314 more in part (303 we have our own version of and 314 not taken are not counted).

**🧹 Code clean-up**

![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟧 9 of 10](wiki/project/bars/refactor-all.svg?v=b1871e62)

9 of the 10 code goals are reached; in 1 more, what is left stays on purpose.

<a id="base-game"></a>
<a id="features-of-the-original"></a>

## 🎮 Base game: features of the original

Each behaviour of the original game is one row of a [progress file](wiki/project/progress/INDEX.md): done, chosen (done the way the user chose), partial with the share done, inferred (written from an inference, not checked against the original) or pending. The score counts done and chosen as one, a partial row as its share, inferred and pending as nothing. A done row is *with a test* when its notes name one of the tests, and *in play* when they cite a played or real-input run; a row with both counts in each column, and *neither* counts the rest ([the rule](wiki/project/progress/README.md#how-the-dashboard-groups-the-rows)).

🟩 done · 🟢 chosen (done the way the user chose) · 🟨 partial (the share done) · 🟪 inferred (not checked against the original; counts 0) · ⬜ pending

| Family | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 🌍 World | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/family-world.svg?v=c6d4b4ad) | 1055 | 9 | 95 | 2 | 5 (2.6 done) | 0 | 1 |
| 🐉 Creature | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/family-creature.svg?v=4497d874) | 1322 | 45 | 60 | 0 | 34 (20.9 done) | 0 | 0 |
| 🏘️ Villagers, towns and animals | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/family-villagers-towns-and-animals.svg?v=ca13b816) | 905 | 22 | 52 | 4 | 14 (9.0 done) | 0 | 0 |
| ✋ Player and interface | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/family-player-and-interface.svg?v=eeee0dd8) | 1939 | 243 | 228 | 3 | 60 (40.5 done) | 0 | 0 |
| 📜 Story | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/family-story.svg?v=646f3711) | 1893 | 901 | 3304 | 0 | 77 (56.1 done) | 0 | 10 |
| 💾 Save and load | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 97%](wiki/project/bars/family-save-and-load.svg?v=b69a3dfc) | 101 | 50 | 13 | 0 | 11 (6.7 done) | 0 | 0 |
| ⚙️ Engine | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/family-engine.svg?v=03b63b4f) | 514 | 18 | 48 | 7 | 13 (8.5 done) | 0 | 1 |

Save and load gathers the rows about saved games from every domain, so each domain's line below counts the rest of its rows. The SDK's rows and the online rows are counted in their own parts ([SDK](#sdk), [online](#online)), in no score of the base game.

<a id="the-story-land-by-land"></a>

### 📜 The story, land by land

The story domain's rows by the land they belong to: the land's page, the quests the gold and silver scroll indexes list under it, and the sections about that land alone; a row about several lands, or none, is across the lands. The scripts, the rival gods and the easter eggs are not split by land. The story's open issues: [3 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:story).

| Land | Progress | Rows | Gold scrolls | Silver scrolls | The rest |
|---|---|---:|---:|---:|---:|
| [Land 1](wiki/project/progress/story/land_1.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/story-land-1.svg?v=89af0a1e) | 1154 | 100% of 527 | 100% of 555 | 98% of 72 |
| [Land 2](wiki/project/progress/story/land_2.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/story-land-2.svg?v=be234473) | 1258 | 100% of 518 | 100% of 676 | 98% of 64 |
| [Land 3](wiki/project/progress/story/land_3.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/story-land-3.svg?v=66f47e4c) | 325 | 100% of 178 | 100% of 114 | 100% of 33 |
| [Land 4](wiki/project/progress/story/land_4.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/story-land-4.svg?v=42c56076) | 446 | 100% of 301 | 100% of 99 | 99% of 46 |
| [Land 5](wiki/project/progress/story/land_5.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/story-land-5.svg?v=a2efa99a) | 541 | 100% of 212 | 99% of 298 | 92% of 31 |
| [Tutorial island](wiki/project/progress/story/tutorial_island.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/story-tutorial-island.svg?v=f7d6f5fe) | 53 | 99% of 52 | — | 98% of 1 |
| [Across the lands](wiki/project/progress/INDEX.md#story) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 98%](wiki/project/bars/story-across-the-lands.svg?v=08bce707) | 527 | — | 98% of 110 | 98% of 417 |

*Playable, land by land*: not counted. A land is playable when every system it uses works, and the rows do not say which lands use which system, so that share cannot be read from them; each land's line counts its story rows only.

<details><summary>Every domain</summary>

| Domain | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending | Issues |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| [Nature](wiki/project/progress/INDEX.md#nature) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-nature.svg?v=be3737b7) | 197 | 6 | 24 | 0 | 2 (0.9 done) | 0 | 0 |  |
| [Ocean](wiki/project/progress/INDEX.md#ocean) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-ocean.svg?v=f11f245a) | 38 | 0 | 21 | 0 | 0 | 0 | 0 |  |
| [Physics](wiki/project/progress/INDEX.md#physics) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-physics.svg?v=2619d59c) | 312 | 1 | 28 | 0 | 3 (1.7 done) | 0 | 0 |  |
| [Food, wood and resources](wiki/project/progress/INDEX.md#resources) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-resources.svg?v=8f27d033) | 112 | 2 | 0 | 0 | 0 | 0 | 0 |  |
| [Sky](wiki/project/progress/INDEX.md#sky) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-sky.svg?v=e656af33) | 183 | 0 | 0 | 2 | 0 | 0 | 0 |  |
| [Weather](wiki/project/progress/INDEX.md#weather) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-weather.svg?v=5f1c2639) | 117 | 0 | 3 | 0 | 0 | 0 | 0 |  |
| [Terrain](wiki/project/progress/INDEX.md#terrain) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/features-terrain.svg?v=763a1ea2) | 96 | 0 | 19 | 0 | 0 | 0 | 1 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:terrain) |
| [Creature](wiki/project/progress/INDEX.md#creature) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/features-creature.svg?v=4497d874) | 1322 | 45 | 60 | 0 | 34 (20.9 done) | 0 | 0 | [2 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:creature) |
| [Buildings](wiki/project/progress/INDEX.md#building) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-building.svg?v=fa7c69ec) | 213 | 5 | 8 | 0 | 1 (0.9 done) | 0 | 0 |  |
| [Towns](wiki/project/progress/INDEX.md#town) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-town.svg?v=ef1cb922) | 178 | 3 | 6 | 1 | 1 (0.7 done) | 0 | 0 |  |
| [Animals](wiki/project/progress/INDEX.md#animal) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/features-animal.svg?v=204ac0d1) | 85 | 2 | 0 | 0 | 1 (0.4 done) | 0 | 0 |  |
| [Villagers](wiki/project/progress/INDEX.md#villager) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/features-villager.svg?v=74adb495) | 310 | 10 | 36 | 3 | 9 (6.0 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:villager) |
| [Worship and belief](wiki/project/progress/INDEX.md#worship) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/features-worship.svg?v=f772bbac) | 119 | 2 | 2 | 0 | 2 (1.0 done) | 0 | 0 |  |
| [Gestures](wiki/project/progress/INDEX.md#gesture) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-gesture.svg?v=02a2c6c0) | 115 | 6 | 0 | 0 | 2 (1.5 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:gesture) |
| [Miracles](wiki/project/progress/INDEX.md#miracles) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-miracles.svg?v=19703ad5) | 621 | 9 | 139 | 0 | 13 (9.5 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:miracles) |
| [The hand](wiki/project/progress/INDEX.md#hand) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/features-hand.svg?v=f278c1eb) | 607 | 122 | 7 | 0 | 11 (7.5 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:hand) |
| [Interface](wiki/project/progress/INDEX.md#interface) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/features-interface.svg?v=573acd7e) | 283 | 43 | 1 | 3 | 4 (2.4 done) | 0 | 0 |  |
| [Camera](wiki/project/progress/INDEX.md#camera) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 98%](wiki/project/bars/features-camera.svg?v=cc154ecc) | 189 | 28 | 0 | 0 | 9 (5.9 done) | 0 | 0 |  |
| [Temple](wiki/project/progress/INDEX.md#temple) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 98%](wiki/project/bars/features-temple.svg?v=182926a5) | 88 | 5 | 2 | 0 | 6 (4.4 done) | 0 | 0 |  |
| [Skirmish and multiplayer lands](wiki/project/progress/INDEX.md#multiplayer) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 96%](wiki/project/bars/features-multiplayer.svg?v=51e05ef3) | 36 | 30 | 79 | 0 | 15 (9.3 done) | 0 | 0 |  |
| [Land 1](wiki/project/progress/story/land_1.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/story-land-1.svg?v=89af0a1e) | 50 | 374 | 741 | 0 | 7 (5.3 done) | 0 | 1 |  |
| [Land 2](wiki/project/progress/story/land_2.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/story-land-2.svg?v=be234473) | 37 | 189 | 1030 | 0 | 7 (4.4 done) | 0 | 1 |  |
| [Land 3](wiki/project/progress/story/land_3.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/story-land-3.svg?v=66f47e4c) | 5 | 45 | 275 | 0 | 0 | 0 | 0 |  |
| [Land 4](wiki/project/progress/story/land_4.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/story-land-4.svg?v=42c56076) | 13 | 29 | 407 | 0 | 1 (0.6 done) | 0 | 0 |  |
| [Land 5](wiki/project/progress/story/land_5.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/story-land-5.svg?v=a2efa99a) | 14 | 24 | 496 | 0 | 8 (4.5 done) | 0 | 3 |  |
| [Tutorial island](wiki/project/progress/story/tutorial_island.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/story-tutorial-island.svg?v=f7d6f5fe) | 8 | 28 | 20 | 0 | 2 (1.6 done) | 0 | 0 |  |
| [Across the lands](wiki/project/progress/INDEX.md#story) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 98%](wiki/project/bars/story-across-the-lands.svg?v=08bce707) | 258 | 73 | 198 | 0 | 11 (7.7 done) | 0 | 5 |  |
| [Scripts](wiki/project/progress/INDEX.md#scripts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-scripts.svg?v=5f4b4d62) | 1277 | 60 | 35 | 0 | 13 (10.5 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:scripts) |
| [Rival gods](wiki/project/progress/INDEX.md#rival_gods) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 99%](wiki/project/bars/features-rival-gods.svg?v=f8266b36) | 200 | 63 | 92 | 0 | 22 (18.1 done) | 0 | 0 |  |
| [Easter eggs](wiki/project/progress/INDEX.md#easter_eggs) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 96%](wiki/project/bars/features-easter-eggs.svg?v=6c9ecb70) | 31 | 16 | 10 | 0 | 6 (3.5 done) | 0 | 0 |  |
| [💾 Loading a save](wiki/project/progress/engine/saving_and_loading.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 97%](wiki/project/bars/save-loading.svg?v=68bf094d) | 6 | 6 | 2 | 0 | 1 (0.8 done) | 0 | 0 |  |
| [💾 Writing a save](wiki/project/progress/engine/saving_and_loading.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 96%](wiki/project/bars/save-saving.svg?v=998277e9) | 13 | 8 | 1 | 0 | 2 (1.4 done) | 0 | 0 |  |
| [💾 Kept in the save (one row for both halves)](wiki/project/progress/engine/saving_and_loading.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟨 97%](wiki/project/bars/save-both.svg?v=6fe30543) | 82 | 36 | 10 | 0 | 8 (4.6 done) | 0 | 0 |  |
| [Sound and music](wiki/project/progress/INDEX.md#audio) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-audio.svg?v=23966646) | 107 | 1 | 1 | 0 | 0 | 0 | 0 |  |
| [Video](wiki/project/progress/INDEX.md#video) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/features-video.svg?v=7784cf15) | 58 | 1 | 2 | 0 | 0 | 0 | 0 |  |
| [PC integration](wiki/project/progress/INDEX.md#pc_integration) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/features-pc-integration.svg?v=b7b0916c) | 55 | 1 | 3 | 1 | 2 (1.2 done) | 0 | 0 |  |
| [Rendering](wiki/project/progress/INDEX.md#rendering) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 99%](wiki/project/bars/features-rendering.svg?v=f166d2aa) | 153 | 1 | 18 | 4 | 4 (2.4 done) | 0 | 0 | [1 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:rendering) |
| [Engine and files](wiki/project/progress/INDEX.md#engine) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟢 98%](wiki/project/bars/features-engine.svg?v=7f545d88) | 141 | 14 | 24 | 2 | 7 (5.0 done) | 0 | 1 | [7 open](https://github.com/diegoscood-ai/openblack/issues?q=is:issue+is:open+label:area:engine) |

🐞 [Vanilla bugs](wiki/project/progress/vanilla_bugs/README.md): 243 bugs of the original logged (not features, so no score).

</details>

<a id="sdk"></a>

## 🧩 SDK

The Lua SDK for code mods (user, 2026-12-10, [decisions](wiki/project/decisions.md)): what a mod can reach and change, row by row, in the pages of `progress/sdk/`; how to write a mod is in the [SDK section](wiki/sdk/README.md). The SDK is our own addition, not a behaviour of the original, so its rows count in this part only, by the same statuses and score as the base game's.

![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 17%](wiki/project/bars/sdk-all.svg?v=df5f3139)

🟩 done · 🟢 chosen (done the way the user chose) · 🟨 partial (the share done) · 🟪 inferred (not checked against the original; counts 0) · ⬜ pending

| Family | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 🧩 SDK: animals | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 5%](wiki/project/bars/sdk-family-animals.svg?v=280e1afe) | 1 | 0 | 0 | 0 | 0 | 0 | 20 |
| 🧩 SDK: buildings | ![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 17%](wiki/project/bars/sdk-family-buildings.svg?v=9b9d4622) | 1 | 0 | 0 | 0 | 0 | 0 | 5 |
| 🧩 SDK: creatures | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/sdk-family-creatures.svg?v=045536a1) | 0 | 0 | 0 | 0 | 0 | 0 | 7 |
| 🧩 SDK foundation | ![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 25%](wiki/project/bars/sdk-family-foundation.svg?v=d877bc35) | 16 | 0 | 0 | 0 | 0 | 0 | 49 |
| 🧩 SDK: meshes and textures | ![🟩🟩🟩⬜⬜⬜⬜⬜⬜⬜ 31%](wiki/project/bars/sdk-family-meshes-and-textures.svg?v=6a098705) | 5 | 0 | 0 | 0 | 0 | 0 | 11 |
| 🧩 SDK: rendering assets | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 10%](wiki/project/bars/sdk-family-rendering.svg?v=1a51993e) | 1 | 0 | 0 | 0 | 0 | 0 | 9 |
| 🧩 SDK: towns and villagers | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 14%](wiki/project/bars/sdk-family-towns-and-villagers.svg?v=cc893073) | 2 | 0 | 0 | 0 | 0 | 0 | 12 |
| 🧩 SDK: vegetation and grass | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 8%](wiki/project/bars/sdk-family-vegetation.svg?v=73e77f5d) | 1 | 0 | 0 | 0 | 0 | 0 | 11 |
| 🧩 SDK: the world | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 10%](wiki/project/bars/sdk-family-world.svg?v=1a51993e) | 1 | 0 | 0 | 0 | 0 | 0 | 9 |

<details><summary>Every SDK page</summary>

| Page | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending | Issues |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| [SDK: animals](wiki/project/progress/sdk/animals.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 5%](wiki/project/bars/sdk-animals.svg?v=280e1afe) | 1 | 0 | 0 | 0 | 0 | 0 | 20 |  |
| [SDK: buildings](wiki/project/progress/sdk/buildings.md) | ![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 17%](wiki/project/bars/sdk-buildings.svg?v=9b9d4622) | 1 | 0 | 0 | 0 | 0 | 0 | 5 |  |
| [SDK: creatures](wiki/project/progress/sdk/creatures.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/sdk-creatures.svg?v=045536a1) | 0 | 0 | 0 | 0 | 0 | 0 | 7 |  |
| [SDK foundation](wiki/project/progress/sdk/foundation.md) | ![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 25%](wiki/project/bars/sdk-foundation.svg?v=d877bc35) | 16 | 0 | 0 | 0 | 0 | 0 | 49 |  |
| [SDK: meshes and textures](wiki/project/progress/sdk/meshes_and_textures.md) | ![🟩🟩🟩⬜⬜⬜⬜⬜⬜⬜ 31%](wiki/project/bars/sdk-meshes-and-textures.svg?v=6a098705) | 5 | 0 | 0 | 0 | 0 | 0 | 11 |  |
| [SDK: rendering assets](wiki/project/progress/sdk/rendering.md) | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 10%](wiki/project/bars/sdk-rendering.svg?v=1a51993e) | 1 | 0 | 0 | 0 | 0 | 0 | 9 |  |
| [SDK: towns and villagers](wiki/project/progress/sdk/towns_and_villagers.md) | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 14%](wiki/project/bars/sdk-towns-and-villagers.svg?v=cc893073) | 2 | 0 | 0 | 0 | 0 | 0 | 12 |  |
| [SDK: vegetation and grass](wiki/project/progress/sdk/vegetation.md) | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 8%](wiki/project/bars/sdk-vegetation.svg?v=73e77f5d) | 1 | 0 | 0 | 0 | 0 | 0 | 11 |  |
| [SDK: the world](wiki/project/progress/sdk/world.md) | ![🟩⬜⬜⬜⬜⬜⬜⬜⬜⬜ 10%](wiki/project/bars/sdk-world.svg?v=1a51993e) | 1 | 0 | 0 | 0 | 0 | 0 | 9 |  |

</details>

<a id="online"></a>

## 🌐 Online

Network play, its rules, the online services and every row only a network game or the internet reaches, by the [online rules](wiki/project/progress/README.md#how-the-dashboard-groups-the-rows): whole pages, and the sections of offline pages whose heading starts "Online". Online is parked (user, 2026-10-24: it waits until the game works offline), so these rows count in this part only. What the decompilation and raffclar's tree hold for it: [the online survey](wiki/online/README.md).

![🟩🟩🟩🟢🟨⬜⬜⬜⬜⬜ 45%](wiki/project/bars/online-all.svg?v=759cbe37)

🟩 done · 🟢 chosen (done the way the user chose) · 🟨 partial (the share done) · 🟪 inferred (not checked against the original; counts 0) · ⬜ pending

Each family holds the online pages and sections of the base family's domains.

| Family | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 🐉 Creature | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-family-creature.svg?v=c613fd0c) | 0 | 0 | 0 | 0 | 0 | 0 | 12 |
| 🏘️ Villagers, towns and animals | ![🟨🟨⬜⬜⬜⬜⬜⬜⬜⬜ 20%](wiki/project/bars/online-family-villagers-towns-and-animals.svg?v=2bdaf874) | 0 | 0 | 0 | 0 | 1 (0.6 done) | 0 | 2 |
| ✋ Player and interface | ![🟩🟩⬜⬜⬜⬜⬜⬜⬜⬜ 22%](wiki/project/bars/online-family-player-and-interface.svg?v=aaeebafe) | 0 | 0 | 21 | 0 | 11 (2.7 done) | 0 | 76 |
| 📜 Story | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩⬜ 90%](wiki/project/bars/online-family-story.svg?v=47111d0e) | 30 | 0 | 24 | 0 | 0 | 0 | 6 |
| ⚙️ Engine | ![🟢🟢🟢🟢🟢⬜⬜⬜⬜⬜ 53%](wiki/project/bars/online-family-engine.svg?v=7f2478e1) | 0 | 0 | 0 | 27 | 1 (0.5 done) | 1 | 23 |

<details><summary>Every online page</summary>

| Page | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | Pending | Issues |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| [⏸️ Creature tattoos](wiki/project/progress/creature/creature_tattoos.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-creature-creature-tattoos.svg?v=133feffc) | 0 | 0 | 0 | 0 | 0 | 0 | 3 |  |
| [⏸️ Feeding and thrown things](wiki/project/progress/creature/feeding_and_thrown_things.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-creature-feeding-and-thrown-things.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Learning from feedback](wiki/project/progress/creature/learning_from_feedback.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-creature-learning-from-feedback.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Lessons and creature help](wiki/project/progress/creature/lessons_and_help.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-creature-lessons-and-help.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Creature locomotion](wiki/project/progress/creature/locomotion.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-creature-locomotion.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Creature saves and files](wiki/project/progress/creature/saves_and_files.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-creature-saves-and-files.svg?v=6a2a7f1f) | 0 | 0 | 0 | 0 | 0 | 0 | 4 |  |
| [⏸️ Football](wiki/project/progress/town/football.md) | ![🟨🟨🟨🟨🟨🟨⬜⬜⬜⬜ 60%](wiki/project/bars/online-town-football.svg?v=ea35544a) | 0 | 0 | 0 | 0 | 1 (0.6 done) | 0 | 0 |  |
| [⏸️ Special villagers](wiki/project/progress/villager/special_villagers.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-villager-special-villagers.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Hand physics](wiki/project/progress/hand/hand_physics.md) | ![🟨🟨🟨🟨🟨🟨🟨⬜⬜⬜ 70%](wiki/project/bars/online-hand-hand-physics.svg?v=9e666052) | 0 | 0 | 0 | 0 | 1 (0.7 done) | 0 | 0 |  |
| [⏸️ Navigation](wiki/project/progress/hand/navigation.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-hand-navigation.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Other players' hands](wiki/project/progress/hand/other_players_hands.md) | ![🟨🟨🟨⬜⬜⬜⬜⬜⬜⬜ 29%](wiki/project/bars/online-hand-other-players-hands.svg?v=f92e52cd) | 0 | 0 | 0 | 0 | 4 (2.0 done) | 0 | 3 |  |
| [⏸️ Holding a miracle and pouring](wiki/project/progress/hand/pouring.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-hand-pouring.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Key bindings](wiki/project/progress/interface/key_bindings.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-interface-key-bindings.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Main menu](wiki/project/progress/interface/main_menu.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-interface-main-menu.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Statistics: what is counted](wiki/project/progress/interface/statistics_counted.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-interface-statistics-counted.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Firestorm](wiki/project/progress/multiplayer/maps/firestorm.md) | ![🟩🟩🟩🟩🟩🟩🟩⬜⬜⬜ 72%](wiki/project/bars/online-multiplayer-maps-firestorm.svg?v=869f038a) | 0 | 0 | 21 | 0 | 5 | 0 | 3 |  |
| [⏸️ Four Gods](wiki/project/progress/multiplayer/maps/four_gods.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-multiplayer-maps-four-gods.svg?v=e41d6658) | 0 | 0 | 0 | 0 | 0 | 0 | 6 |  |
| [⏸️ Three Gods](wiki/project/progress/multiplayer/maps/three_gods.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-multiplayer-maps-three-gods.svg?v=045536a1) | 0 | 0 | 0 | 0 | 0 | 0 | 7 |  |
| [⏸️ Two Gods](wiki/project/progress/multiplayer/maps/two_gods.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-multiplayer-maps-two-gods.svg?v=045536a1) | 0 | 0 | 0 | 0 | 0 | 0 | 7 |  |
| [⏸️ Multiplayer rules](wiki/project/progress/multiplayer/multiplayer_rules.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-multiplayer-multiplayer-rules.svg?v=8bb63ed6) | 0 | 0 | 0 | 0 | 0 | 0 | 21 |  |
| [⏸️ Network play](wiki/project/progress/multiplayer/network_play.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-multiplayer-network-play.svg?v=99990afc) | 0 | 0 | 0 | 0 | 1 | 0 | 18 |  |
| [⏸️ Online services](wiki/project/progress/multiplayer/online_services.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-multiplayer-online-services.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Skirmish](wiki/project/progress/multiplayer/skirmish.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-multiplayer-skirmish.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Launch switches and stray files](wiki/project/progress/easter_eggs/launch_switches_and_files.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-easter-eggs-launch-switches-and-files.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Skirmish opponents](wiki/project/progress/rival_gods/skirmish_opponents.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-rival-gods-skirmish-opponents.svg?v=b09095fd) | 0 | 0 | 0 | 0 | 0 | 0 | 5 |  |
| [⏸️ Playground scripts](wiki/project/progress/scripts/playground_scripts.md) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/online-scripts-playground-scripts.svg?v=e7ae2baf) | 30 | 0 | 24 | 0 | 0 | 0 | 0 |  |
| [⏸️ File system and packs](wiki/project/progress/engine/file_system_and_packs.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-engine-file-system-and-packs.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Platforms and performance](wiki/project/progress/engine/platforms_and_performance.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-engine-platforms-and-performance.svg?v=f371a1be) | 0 | 0 | 0 | 0 | 0 | 0 | 1 |  |
| [⏸️ Online services and PC extras](wiki/project/progress/pc_integration/online_services.md) | ![🟨⬜⬜⬜⬜⬜⬜⬜⬜⬜ 6%](wiki/project/bars/online-pc-integration-online-services.svg?v=4e2c1059) | 0 | 0 | 0 | 0 | 1 (0.5 done) | 0 | 8 |  |
| [⏸️ The real clock and calendar](wiki/project/progress/pc_integration/real_clock.md) | ![⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ 0%](wiki/project/bars/online-pc-integration-real-clock.svg?v=7a302ce4) | 0 | 0 | 0 | 0 | 0 | 0 | 2 |  |
| [⏸️ Villagers named after the player's contacts](wiki/project/progress/pc_integration/villager_names_from_contacts.md) | ![🟢🟢🟢🟢🟢🟢🟢⬜⬜⬜ 69%](wiki/project/bars/online-pc-integration-villager-names-from.svg?v=573c2731) | 0 | 0 | 0 | 27 | 0 | 1 | 11 |  |

</details>

<a id="unification-with-raffclars-tree"></a>
<a id="raffclars-work-in-our-tree"></a>

## 🔀 raffclar's work in our tree

Every pull request merged into his master (`e85e5360`, 2026-12-25), checked against our tree.

![🟩🟩🟨🟨🟨⬜⬜⬜⬜⬜ 37%](wiki/project/bars/raffclar-all.svg?v=70fb984e)

**503** in (200 ported, 303 our own version) · **314** partial · **439** pending · **314** n/a, not taken: CI and build tooling (165); online play and services, parked until the end (user, 2026-10-24) (70); his inspector and MCP adapter, parked by decision C-1 (40); his deviations from the original, not chosen by us (14); developer tools and behaviour the original does not have (8); his own docs pages (8); force-feedback device behaviour, not ported (user, 2026-10-27) (5); reverts (3); formatting (1).

The list, pull request by pull request: [raffclar-status.md](wiki/project/raffclar-status.md).

<a id="refactor"></a>

## 🧹 Code clean-up

How far the code follows the [code conventions](wiki/project/refactor-conventions.md#progress-counts); the notes on each goal are there.

🟩 done · 🟧 left on purpose · ⬜ pending

| Goal | Progress |
|---|---|
| [Mutable globals and file- or function-scope statics in game code](wiki/project/refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/refactor-mutable-globals-and-file-or-function.svg?v=07084c46) |
| [`Game::Instance()` call sites](wiki/project/refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/refactor-game-instance-call-sites.svg?v=07084c46) |
| [Plain `enum` declarations](wiki/project/refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/refactor-plain-enum-declarations.svg?v=07084c46) |
| [`new` / `delete` in game code](wiki/project/refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/refactor-new-delete-in-game-code.svg?v=07084c46) |
| [C arrays](wiki/project/refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/refactor-c-arrays.svg?v=07084c46) |
| [Direct file reads (`std::ifstream`, `fopen`)](wiki/project/refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟧🟧🟧🟧 ~60%](wiki/project/bars/refactor-direct-file-reads-std-ifstream-fopen.svg?v=ffebe33c) |
| [Comments naming the original binary (`fn_…`)](wiki/project/refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/refactor-comments-naming-the-original-binary-fn.svg?v=07084c46) |
| [Comments quoting the original's addresses](wiki/project/refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/refactor-comments-quoting-the-originals-addresses.svg?v=07084c46) |
| [Identifiers named after the original binary or unclear](wiki/project/refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/refactor-identifiers-named-after-the-original.svg?v=07084c46) |
| [Files that fail the CI's clang-format 17 check](wiki/project/refactor-conventions.md#progress-counts) | ![🟩🟩🟩🟩🟩🟩🟩🟩🟩🟩 100%](wiki/project/bars/refactor-files-that-fail-the-cis-clang-format-17.svg?v=07084c46) |

Also counted, with no goal: Locator services 29 → 161; Test files 151 → 1189.

<a id="milestones"></a>

## 🏁 Milestones

- **2026-10-22** · [The checks read the original's meshes](wiki/project/milestones.md#the-checks-read-the-originals-meshes)
- **2026-10-22** · [Mods: the SDK's version, the Mods page and data mods](wiki/project/milestones.md#mods-the-sdks-version-the-mods-page-and-data-mods)
- **2026-10-21** · [Faster builds](wiki/project/milestones.md#faster-builds)
- **2026-10-21** · [The leashes a creature knows in the state hash](wiki/project/milestones.md#the-leashes-a-creature-knows-in-the-state-hash)
- **2026-10-21** · [The top detail level draws the high meshes, chosen from Maximum Detail](wiki/project/milestones.md#the-top-detail-level-and-maximum-detail)
- **2026-10-20** · [Recreate the original, on raffclar's architecture](wiki/project/milestones.md#recreate-the-original-on-raffclars-architecture)

[All milestones](wiki/project/milestones.md).
