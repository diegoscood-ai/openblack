# Multiplayer rules

The rules of a multiplayer game: teams and clans, the winning conditions and time limit of patch 1.2, and the points of
the online ranking.

**Progress: 0/21 done, 0 chosen, 0 partial, 0 inferred — 0%**

## Teams and clans

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| Players form teams in the front end | pending | no network code or multiplayer front end in our tree |

## Winning conditions (patch 1.2)

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| Villagers killed | pending | no network play in our tree, so no network game sets up winning conditions |
| Villagers eaten by the creature | pending | no network play in our tree, so no network game sets up winning conditions |
| Villagers born in the player's towns | pending | no network play in our tree, so no network game sets up winning conditions |
| Houses built | pending | no network play in our tree, so no network game sets up winning conditions |
| Wonders built | pending | no network play in our tree, so no network game sets up winning conditions |
| Food in the town stores | pending | no network play in our tree, so no network game sets up winning conditions |
| Wood in the town stores | pending | no network play in our tree, so no network game sets up winning conditions |
| Towns taken over | pending | no network play in our tree, so no network game sets up winning conditions |
| Prayer power generated | pending | no network play in our tree, so no network game sets up winning conditions |
| Buildings smashed by the player | pending | no network play in our tree, so no network game sets up winning conditions |
| Buildings smashed by the creature | pending | no network play in our tree, so no network game sets up winning conditions |
| Belief in the player across the world | pending | no network play in our tree, so no network game sets up winning conditions |
| New towns built (a town centre, a store and at least one lived-in house) | pending | no network play in our tree, so no network game sets up winning conditions |
| Villagers converted | pending | no network play in our tree, so no network game sets up winning conditions |
| Trees grown | pending | no network play in our tree, so no network game sets up winning conditions |
| Each condition has a value, and once reached it stays done | pending | the rules are ported (`ecs::win_conditions`, `src/ECS/WinConditions.h`; tests `test/test_win_conditions.cpp`, the game's ConditionTemplate.txt read in a data test), but no network game sets them up yet: a condition stays done once its count reaches its target (`Condition::Add`, `Condition::Set`), and the per-map defaults, limits and button steps come from the condition template's FORMAP blocks (`ParseTemplate`, `LimitsForMap`) |
| Conditions are mixed and matched; the first to complete all wins | pending | the rules are ported (`ecs::win_conditions`, `src/ECS/WinConditions.h`; tests `test/test_win_conditions.cpp`, the game's ConditionTemplate.txt read in a data test), but no network game sets them up yet (`CheckTurn`) |
| Others are ranked by the share of conditions done; ties go to the most influence | pending | the rules are ported (`ecs::win_conditions`, `src/ECS/WinConditions.h`; tests `test/test_win_conditions.cpp`, the game's ConditionTemplate.txt read in a data test), but no network game sets them up yet (`CheckTurn`'s ranking) |
| A time limit from 10 minutes to 24 hours; at its end the highest share wins | pending | the rules are ported (`ecs::win_conditions`, `src/ECS/WinConditions.h`; tests `test/test_win_conditions.cpp`, the game's ConditionTemplate.txt read in a data test), but no network game sets them up yet (`AdjustTimeLimit`, `TimeLimitTurn`, `CheckTurn`) |

## Points

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| Creatures from the original's games online keep what they learn | pending | no online games in our tree; see [online_services.md](online_services.md) |
