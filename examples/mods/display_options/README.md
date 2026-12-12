# display_options

A framework mod of the display options, data only. With it switched on, its row in the Escape menu's Mods tab has a
Settings page of two choices, each player's own (`local` settings, kept in the profile's `mods_config/display_options.txt`):

| Setting | Values | What it does |
|---|---|---|
| `frame_counter` | as the game, shown, hidden | the frames per second in the screen's corner; "shown" shows it in the normal mode too, "hidden" hides it in debug mode too; never in a run of the checks |
| `vsync` | as the command line, on, off | waiting for the screen's refresh before each frame, at once; "as the command line" keeps the game's own (`--no-vsync`) |

The engine reads these two settings by their names, of this mod only (docs/wiki/sdk/mods.md#settings-d22). Without the
mod, or with both on their first value, the game is as it is without mods.
