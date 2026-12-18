# CustomCardMod (`LH_CustomCard.dll`)

`CustomCardMod` is a non-destructive C++ plugin template for **Loop Hero (`1.155`)**, built on top of **YYToolkit** and **LoopHeroCallbackCore**. Because Loop Hero compiles its GML scripts ahead of time into 32-bit x86 machine code through GameMaker Studio 2 YYC, patching game logic in memory rather than editing binaries offers a clean path forward. The plugin loads alongside existing mods inside the `autoexec\` folder and adds `10` monochrome placeholder cards, horizontal scrollbars across all five Deck Building Menu rows, native expedition draw-bag seeding, and a `3x3` combinable Landscape structure (`Cluster Tile` forming into `Mega Feature`) without touching `Loop Hero.exe`, `data.win`, `variables.ini`, localization files, or player save files.

***

### Screenshots

**Deck Building Menu** showing `Road Tile`, `Landscape Tile`, `Cluster Tile`, `L2..L5`, and `Special Tile 1` (hovered with its right-side tooltip), along with horizontal scrollbars and right-margin `<` / `>` paddle controls on Rows 2 and 3 plus the independent inline bottom scrollbar beneath Row 4A beside the four Golden cards:

![Deck Building Menu with monochrome placeholder cards and horizontal scrollbars](docs/screenshots/deck_building_menu.png)

**Expedition Map** showing `Landscape Tile` (`L`), `Road Tile` adapting automatically to horizontal and corner orientations, a standalone `Cluster Tile`, the combined `3x3` `Mega Feature` monolith (hovered with its tooltip and `+150` Max HP reflected in the health bar), and placeholder cards in hand:

![Expedition map showing Landscape Tile, oriented Road Tiles, Cluster Tile, and combined 3x3 Mega Feature](docs/screenshots/expedition_placeholders.png)

***

### Included Placeholder Templates (`card_index = 65..74`)

Each placeholder card uses high-contrast black-and-white pixel art and explicit label text so mod authors can inspect card placement, sprite origins, orientation frames, adjacency triggers, and menu scrolling at a glance before substituting real artwork and gameplay effects.

- **`Landscape Tile` (`card_index = 65`, `F6`, Row 3 Landscape, weight `6`)**: Places onto any empty non-road tile using Meadow's terrain rules and River's water sound. Grants `+10` max HP (`global.supl_38_bonusHP`), `+1` pure damage (`ATTmagbonus`), and `+2` daily healing (`meadow_heal`), multiplied by $2^N$ for $N$ orthogonally adjacent River tiles.
- **`Road Tile` (`card_index = 66`, `F7`, Row 1 Road, weight `5`)**: Places onto empty Wasteland road tiles (`o_road`) using Chrono Crystals sound and six-frame directional arrow strips (`road_tile_6frames.png`, `road_build_6frames.png`, `road_glow_6frames.png` in `0 = WE, 1 = NS, 2 = SE, 3 = SW, 4 = NE, 5 = NW` order) hooked via `__get_tile_normal`, `__get_tile_chebe`, and `__get_tile_glow`. Grants `+10` HP on pass-through (`o_hero_Step_0`), slows enemies by `2%` (`ATTSPDfoe_oasis`), grants `+1` XP per defeated enemy (`XPbonus`), and heals `2` HP daily when adjacent to River or `Landscape Tile`.
- **`Cluster Tile` (`card_index = 67`, `F8`, Row 3 Landscape, weight `10`) -> `Mega Feature` (`card_index = 68`)**: Each individual `Cluster Tile` grants `+5` max HP. Placing nine `Cluster Tile` tiles in a `3x3` block on the map automatically combines all nine tiles into a single `75x75` **Mega Feature** (`card_index = 68`), drawn from `225x35` nine-slice sprite strips (`mega_feature_9frames.png`, `mega_feature_build_9frames.png`, `mega_feature_glow_9frames.png`) with transparent base layers (`blank_25x35.png`), granting `+150` max HP, `+10` pure damage, and `+12` HP healed at the start of each day. `Mega Feature` is marked transformed-only and excluded from the Deck Building Menu via `global.cards_nonexistent`.
- **Scroll Stress-Test Placeholders (`card_index = 69..74`)**: **Landscape 2..5** (`69..72`, labeled `L2..L5`, weight `3` each, `+4` max HP) populate Row 3 alongside `Landscape Tile` and `Cluster Tile`, while **Special Tile 1..2** (`73..74`, labeled `S1..S2`, weight `2` each, `+6` max HP) populate the left half of Row 4 to verify multi-page horizontal scrolling.

***

### Deck Building Menu Scrollbars and Configuration

Vanilla Loop Hero assumes fixed row capacities across the Camp Deck Building Menu. To accommodate arbitrary numbers of custom cards without cards overlapping or spilling off-screen, `CustomCardMod` hooks `o_camp_deck_menu_Other_10`, `Step_0`, `Draw_0`, and `Destroy_0` to paginate five independent scrollable bands (`g_DeckRows[5]`):

- **Row 1 (Road)**, **Row 2 (Roadside)**, and **Row 3 (Landscape)** render a horizontal scrollbar trough beneath the card anchor baseline (`s_card_rubashka` origin `(-2, 55)`), paired with `<` / `>` paddle buttons and page pips in the open right margin (or end-cap arrows when `max_visible_per_row = 9`).
- **Row 4** splits cleanly into two independent scrollable sub-rows sharing the bottom band: **Row 4A (Special, left, `5` visible slots)** and **Row 4B (Golden, right, `4` visible slots)**, each carrying inline bottom `<` / track / `>` controls so neither sub-row intrudes on the other.

Runtime preferences and card deck toggles live in `<Loop Hero>\Assets\CustomCard\config.ini`, generated automatically on first launch:

- `[DeckMenu]` exposes `max_visible_per_row = 8` (clamped between `5` and `9`).
- Each selectable card section (`LandscapeTile`, `RoadTile`, `ClusterTile`, `Landscape2` through `Landscape5`, and `SpecialTile1` through `SpecialTile2`) stores `in_deck = 1` or `0` whenever toggled in the Deck Building Menu.

***

### Non-Destructive Architecture and Save Safety

Because vanilla saves record array and list lengths aligned to the `64` base cards (`0..63`), leaving custom indices inside save data would risk breaking vanilla saves if the mod is removed later. `CustomCardMod` prevents that by keeping persistence external and trimming every expanded list during save serialization:

- **Save-time list restoration**: `HookSaveGame` (`gml_Script___savegame`) temporarily trims `global.camp_list`, `global.card_deck`, `global.cards_opened`, and `global.stat_build_card_list` back to their original vanilla lengths while GameMaker writes the save file, then restores the runtime padding immediately afterward.
- **Native flat Max HP**: Rather than overloading `global.HPbonus` (which Loop Hero treats as a `1.0`-based percentage multiplier reset inside `___mountlight_check`), flat Max HP deltas are tracked directly onto `global.supl_38_bonusHP`, which Loop Hero natively adds flat inside `___HPmax` and resets on expedition start without writing to save files.
- **Batched runtime sprites and clean placement**: `BatchMergeCustomFrames()` duplicates, merges, and assigns each of the four base sprites (`s_card_face`, `s_lands`, `s_lands_build`, `s_lands_glow`) in four consolidated passes on the first safe post-loading controller `Step_0` tick. During placement, `ApplyCustomTileVars()` overrides `road_index`, `img`, `spr_glow`, `transform`, `roaddraw`, `sprite_index`, `titles_ind`, `titles_trans`, and newly spawned `o_tile_remember` instances inside `HookTileAppear` and `o_card_Mouse_56` to prevent any split-second vanilla Meadow or Cemetery flash.

***

### Requirements, Installation, and Building

#### Runtime Requirements
- **Loop Hero** (`1.155`, 32-bit Windows Steam build)
- **TinyModInjector** (`dinput8.dll`) and **YYToolkit** (`2.2.2`, `NativeMods\YYToolkit.dll`)
- **LoopHeroCallbackCore** (`autoexec\LoopHeroCallbackCore.dll`, created by `sam-k0`)

#### Installing
1. Place `LH_CustomCard.dll` (from `build\` or a release archive) into `<Loop Hero>\autoexec\LH_CustomCard.dll`.
2. Copy all `48` PNG files from `assets\` into `<Loop Hero>\Assets\CustomCard\`.
3. Launch Loop Hero and keep the game window clicked and focused during startup. *(YYToolkit 2.2.2 can occasionally throw a `D3D11Hooker.cpp:96` / `0x887A0001` dummy swapchain error if another window, such as Steam or the log console, holds foreground focus at the exact moment Direct3D11 hooks initialize.)*

#### Uninstalling
Delete `<Loop Hero>\autoexec\LH_CustomCard.dll` and `<Loop Hero>\Assets\CustomCard\`. Because no vanilla binaries, `data.win`, or save files are modified, removal leaves the base game completely clean.

#### Building from Source
Compiling `LH_CustomCard.dll` requires [Zig](https://ziglang.org/) (`0.17+`, targeting `x86-windows-gnu`), and regenerating the monochrome PNG templates requires Python 3:

```powershell
# Optional: regenerate all 48 monochrome PNG templates in assets\
python generate_assets.py

# Compile CustomCardMod\build\LH_CustomCard.dll (32-bit x86 Windows DLL)
powershell -ExecutionPolicy Bypass -File build.ps1
```

***

### Extending the Template

To replace the placeholder cards or register new ones, inspect `g_CustomCards[]` near the top of [`src/main.cpp`](src/main.cpp) alongside [`generate_assets.py`](generate_assets.py). Each `CustomCardDef` entry binds a unique `card_index` (`65+`), category (`0 = Road`, `1 = Roadside`, `2 = Special`, `3 = Landscape`), placement fallback (`swapPlaceId` and `placeObjId`), placement sound ID, expedition draw weight, optional testing hotkey, config section, text strings, and PNG filenames (including optional 6-frame `150x25` road strips). Unused gap indices or transformed-only forms (`isTransformedOnly = true`) should remain suppressed in the Deck Building Menu via `global.cards_nonexistent`.

***

### Project Structure and Development Log

- [`src/detour.hpp`](src/detour.hpp): Executable trampoline allocator supporting 6-byte and 5-byte inline x86 detours and safe restoration on unload.
- [`src/yytk_min.hpp`](src/yytk_min.hpp): Pure-C ABI-stable GameMaker and YYToolkit bindings, sprite/object constants, and verified `Loop Hero.exe` RVAs (`0x0169B6D4`, `0x0114DC80`, `0x011C7FB0`).
- [`src/main.cpp`](src/main.cpp): Card registry, batched sprite merging, 12 GML script detours, the `YYError_ShowDialog` pre-crash logger, 5-row Deck Building Menu scrollbars, and `3x3` Mega Feature detection and rendering.
- [`generate_assets.py`](generate_assets.py): Dependency-free pure-Python RGBA PNG generator emitting all `48` monochrome assets into [`assets/`](assets/).
- [`build.ps1`](build.ps1): Portable Zig build script targeting 32-bit x86 Windows.
- [`docs/screenshots/`](docs/screenshots/): In-game verification screenshots of the Deck Building Menu scrollbars and expedition placeholder tiles embedded in this README and the session log.
- [`docs/temp/LOOP HERO MODDING - SESSION 1.md`](docs/temp/LOOP%20HERO%20MODDING%20-%20SESSION%201.md): Full chronological engineering session log covering every prototype, engine disassembly finding, crash investigation, and fix from initial reconnaissance through final in-game verification.
- [`docs/temp/CALLBACKCORE_AND_LOADER_NOTES.md`](docs/temp/CALLBACKCORE_AND_LOADER_NOTES.md): Separate notes covering suggested future improvements for the third-party `LoopHeroCallbackCore`, `LH_AssetLoader`, and `YYToolkit` ecosystem, kept distinct from `CustomCardMod` itself.

***

### Credits and Attribution

`CustomCardMod` (`LH_CustomCard.dll`, `generate_assets.py`, `build.ps1`, and its documentation) was built during the session recorded in [`docs/temp/LOOP HERO MODDING - SESSION 1.md`](docs/temp/LOOP%20HERO%20MODDING%20-%20SESSION%201.md). It relies at runtime on third-party modding infrastructure that was neither authored nor modified as part of this project: **YYToolkit** and **TinyModInjector**, plus **`sam-k0`**'s **LoopHeroCallbackCore** (`sam-k0.loophero.callbackcore`).
