**SESSION 1**

Everything in this project took place across one extended, continuous session, beginning with an open-ended exploration of an existing Loop Hero modding folder and finishing with a complete, multi-card C++ plugin framework tested end to end in-game. To match the structure of earlier session logs while keeping a neutral voice, this report avoids second-person phrasing and documents every investigation, design pivot, crash, root cause, and fix in full detail.

***

### 1. Workspace Audit and Engine Reconnaissance

The session opened with a straightforward goal proposed by Naym: pick at the Loop Hero workspace and get a brand-new card working inside the game. Inspecting `Loop Hero Modding` showed several pre-existing folders already on disk, including `Winterland.Pack-2026.10.29(1)` (and its `.zip` archive), `Loop Hero - BACKUP`, `Loop_hero - SAVE FILES BACKUP`, `s_mount_big`, `UndertaleModTool_v0.9.2.0-Windows-SingleFile`, an empty `New Text Document.txt`, and a reference screenshot. The live Steam installation at `C:\Program Files (x86)\Steam\steamapps\common\Loop Hero` (`LOOP HERO 1.155 modded`) was already running an injected modding stack consisting of `dinput8.dll` (`TinyModInjector`), `NativeMods\YYToolkit.dll` (`2.2.2`, `390,144` bytes), `autoexec\LoopHeroCallbackCore.dll` (`296,448` bytes, logging as `sam-k0.loophero.callbackcore`), and `autoexec\MusicMaker.dll` (`36,864` bytes).

*It is worth noting explicitly that none of those pre-existing mods (`Winterland.Pack`, `LH_AssetLoader.dll`, `LoopHeroCallbackCore.dll`, `MusicMaker.dll`, `YYToolkit.dll`, or `TinyModInjector`) were created by Naym.* According to `Winterland.Pack-2026.10.29(1)\Assets\readme.md`, that asset pack and the `LH_AssetLoader` / `LoopHeroCallbackCore` framework are the work of `sam-k0`, with festive artwork contributed by Loop Hero Discord artists Soph and Sparks System. Every existing mod binary, asset, vanilla game file (`Loop Hero.exe`, `data.win`, `variables.ini`, `local\lang_*.ini`), and save file was left completely untouched throughout this session; all new code was developed inside a standalone sibling project, `CustomCardMod`, compiled into `LH_CustomCard.dll`, and dropped alongside the existing plugins in `autoexec\`.

Inspecting `Loop Hero.exe` and `data.win` showed why naive GameMaker bytecode patching would not work directly. Loop Hero is a 32-bit x86 GameMaker Studio 2 YYC (YoYo Compiler) executable whose GML scripts are compiled ahead of time into native x86 machine code rather than stored as editable bytecode. However, the executable retains a `2,612`-entry `YYGMLFuncs` script lookup table at RVA `0x0169B6D4` (relative to the original `0x00400000` PE image base), along with `YYCreateString` at RVA `0x0114DC80` and `YYError_ShowDialog` at RVA `0x011C7FB0`. Combined with `YYToolkit.dll` exports (`VfLookupFunction`, `GetGlobalInstance`, `PrintMessage`, `PmGetPluginAttributes`, `PmGetExported`) and `LoopHeroCallbackCore.dll` pre/post event hooks (`CoreReady`, `API_InstallPrePatch`, `API_InstallPostPatch`), a native x86 DLL plugin could intercept GML scripts cleanly in memory at runtime.

To keep the toolchain self-contained and safe across compiler boundaries, `CustomCardMod` was structured around three C++ files compiled with `zig c++` targeting `x86-windows-gnu` (`build.ps1`): `detour.hpp` for inline function trampolines, `yytk_min.hpp` for pure-C ABI-stable GameMaker/YYToolkit bindings (strictly forbidding MSVC STL types like `std::string` or `std::vector` from crossing DLL boundaries), and `main.cpp` for all game logic and sprite composition.

***

### 2. First Prototype: Moonwell (`card_index = 65`) and Initial Bring-Up

The first playable prototype chosen was a new Landscape card named **Moonwell** at `card_index = 65`. Vanilla `s_card_face` (`SPR 301`) contains `64` frames indexed `0..63`, so `65` was selected just past the end of the vanilla table (temporarily leaving slot `64` as a padding frame, which soon became an important lesson). Moonwell was designed to share Meadow's placement rules (any empty non-road tile), add `8` weighted copies when enabled, and provide `+12` max HP, `+2` pure damage (`ATTmagbonus`), and `+4` daily HP healing (`meadow_heal`), multiplied by $2^N$ for $N$ orthogonally adjacent River tiles (`road_index = 18`). An `F9` testing hotkey was added to deal a copy directly into the player's hand during expeditions, while the deck toggle state was persisted externally in `Assets\CustomCard\config.ini` rather than modifying save files.

Three immediate runtime bring-up problems surfaced while getting the DLL (`492,032` bytes) to boot cleanly:

1. **Automated startup confirmation with `TinyModInjector`**: Launching `Loop Hero.exe` with `dinput8.dll` opens a `#32770` modal dialog pausing startup until confirmed. Automated smoke tests initially hung at `20` seconds waiting on the injector prompt before that confirmation step was handled programmatically in test scripts.
2. **`RValue` kind initialization crash**: Early startup traces halted at the first native GML builtin call inside `LoadCustomSprites()`. Inspecting `yytk_min.hpp` revealed that the default `RValue` constructor initialized `Kind = VALUE_UNSET` (`0x0ffffff`), causing `YYCreateString` and string-taking builtins to choke on an uninitialized value mask. Zero-initializing the `RValue` properly prior to calling `YYCreateString` eliminated the startup crash.
3. **Mutating built-in sprite IDs in place**: Calling `sprite_merge` directly onto GameMaker's built-in sprite IDs (`SPR_S_CARD_FACE = 301`, `SPR_S_LANDS = 194`, `SPR_S_LANDS_BUILD = 198`, and `SPR_S_LANDS_GLOW = 199`) crashed the runtime. Duplicating each target sprite via `sprite_duplicate`, merging the loaded PNG frames onto the duplicate with `sprite_merge`, assigning the result back via `sprite_assign`, and deleting the temporary duplicate with `sprite_delete` cleanly bypassed the protected built-in sprite guard.

With those fixes in place, the initial smoke test booted cleanly to `LOOP HERO 1.155 modded (win)`, reporting `frames=66 (target=65)` across all four base sprites and `8/8` GML script detours installed (`__texts_all`, `__card_name`, `__good_tile`, `__tile_appear`, `__mountlight_check`, `__card_deck_shuffle`, `__calc_deck`, `__savegame`).

***

### 3. First In-Game Playtest: Missing Deck Card, Meadow Fallback, and Sound

Naym's first live playtest immediately exposed three gaps between code-level initialization and real gameplay. First, Moonwell was nowhere to be found in the Camp Deck Building Menu. Second, dealing Moonwell in an expedition with `F9` worked visually in the hand, yet placing the card on the map turned the tile into a standard Meadow (`47`) instead of Moonwell (`65`). Third, placing it played the vanilla Meadow sound effect.

Tracing the placement pipeline uncovered what happened. Because `Moonwell` needed Meadow's valid-tile highlight mask when hovered over empty terrain, `CodePrePatch` on `gml_Object_o_card_Mouse_56` temporarily swapped `card_index` from `65` to `47` so vanilla placement logic would accept the drop, intending to restore `65` on `o_card.placed` afterward. In practice, `o_card.placed` did not reliably point to the newly spawned `o_not_road` (`OBJ 262`) instance at that moment in `o_card_Mouse_56`, leaving the tile stranded at `road_index = 47`. Updating `CodePrePatch` to snapshot existing Meadow `o_not_road` instance IDs before the swap allowed `CodePostPatch` to isolate the newly created tile immediately and rewrite its `road_index`, `img`, `map_grid_road` cell, `titles_ind` entry, `name`, and `text` back to `65`.

The audio issue had a simpler cause: `gml_Script___snd_crd` had not been hooked yet, and the fallen-back tile had id `47`. Detouring `__snd_crd` (`HookSndCrd`) allowed both card `65` and the temporary `47` placement swap state to route cleanly to River's water placement sound (`18`).

Finally, Moonwell had vanished from the Deck Building Menu because `o_camp_deck_menu_Other_10` creates `o_deck_card` (`OBJ 136`) objects before their `card_type` variables are populated, causing a type-based Landscape search to find zero cards. Updating the menu injection logic to match Landscape cards by explicit `card_index`, invoking it across both `o_camp_deck_menu_Other_10` and `o_camp_deck_menu_Step_0`, and enforcing `activate` and text values during `o_deck_card_Alarm_0` fixed the omission (`501,248` bytes).

***

### 4. The `"ERMAK"` Mystery, Row Mapping, and Frost Hearth (`card_index = 66`)

Once Moonwell showed up inside the Deck Building Menu, Naym sent a screenshot showing two surprising artifacts: Moonwell was overlapping **Row 4** (on top of Ancestral Crypt, pushing Row 4's counter from `5` to `6`), and a blank black card labeled **`"ERMAK"`** had appeared at the right end of **Row 2** (pushing Row 2's max from `9` to `10`).

Contrary to Naym's half-joking guess that `"ERMAK"` was an easter egg from the assistant, disassembly proved `"ERMAK"` is Loop Hero's own hardcoded fallback card string compiled into `Loop Hero.exe`, almost certainly named by the Russian developers after Mortal Kombat's Error Macro glitch character. Because vanilla `s_card_face` stops at frame `63` (`0..63`) and Moonwell occupied slot `65`, slot `64` held the blank padding sprite `blank_29x29.png`. Because `64` had not been registered in `global.cards_nonexistent`, `o_camp_deck_menu_Other_10` treated slot `64` as a real card, assigned its unmapped default type (`Row 2`), and labeled it `"ERMAK"`. As for Moonwell landing on Row 4, disassembly of `gml_Script___card_name` showed the true `card_type` row table: `0` is Road (Row 1), `1` is Roadside (Row 2), `2` is Special (Row 4 left), and `3` is Landscape (Row 3). Changing Moonwell's `card_type` from `2` to `3` moved it cleanly onto Row 3.

At this point, Naym suggested testing a completely original card inspired by `Winterland.Pack`, specifically a Road tile with its own gameplay effects rather than a reskin. Using textures read non-destructively from `Winterland.Pack-2026.10.29(1)\Assets\mayak.png` and `newroad.png`, `generate_assets.py` composited **Frost Hearth** (`card_index = 66`, `card_type = 0`, `backind = 1`). Frost Hearth was designed to place onto empty Wasteland (`o_road`, `OBJ 221`) tiles using the Chrono Crystals (`33`) sound effect, trigger a `10 + 4*loop` heal via `gml_Script___hero_quickheal` whenever the hero steps onto the tile (`o_hero_Step_0`), slow all enemies' attack speed by `3%` (`ATTSPDfoe_oasis`), grant `+2` XP per defeated enemy (`XPbonus`), and heal `3` HP once per day (`o_road_Alarm_1`) when cardinally adjacent to a River (`18`) or Moonwell (`65`). A test hotkey on `F10` dealt Frost Hearth directly to hand.

While compiling and smoke-testing that `605,184`-byte build (`9/9` detours), an intermittent DLL load failure was also fixed in `yytk_min.hpp`: resolving `YYToolkit.dll` was updated to call `GetModuleHandleA` directly before falling back to `CreateToolhelp32Snapshot` with `ERROR_BAD_LENGTH` retries, and `custom_card.log` flushes were committed immediately prior to calling `PrintMessage`.

***

### 5. Wrong `ds_exists` Constants, the `F10` Crash, Counters, and First Scrollbar

The next playtest brought a mix of progress and sharp regression signals. Frost Hearth appeared visually on Row 1 and Moonwell moved to Row 3, yet the blank `"ERMAK"` card lingered on Row 2, deck counters still disagreed with the displayed cards (`6 / 2 / 2` on Row 1 instead of `7`), and Naym asked how to expand rows horizontally (such as with a horizontal scrollbar) rather than running off the menu bounds. Worse, pressing `F10` threw a fatal GameMaker runtime error dialog:

```
ERROR in action number 1 of Step Event0 for object o_controller:
array_set :: variable Index [-1] out of range [6]
```

Tracing why `"ERMAK"` refused to vanish exposed a critical low-level bug across the whole DLL. Disassembling `F_DSExists` (`0x0158C4D8`) inside `Loop Hero.exe` proved GameMaker Studio 2 uses **`ds_type_list = 2`** and **`ds_type_grid = 5`**, whereas `main.cpp` had been passing `1` and `4` (misremembered from older GML enum tables). Consequently, `DsListExists()` and `DsGridExists()` had always returned `false`. Padding frame `64` was never actually appended to `cards_nonexistent`, so `"ERMAK"` stayed visible; worse, `HookMountlightCheck`, `HookCardDeckShuffle`, `o_hero_Step_0`, and `o_road_Alarm_1` had been silently skipping their list and grid blocks on every tick.

Correcting the constants to `2.0` and `5.0` immediately fixed `"ERMAK"` and restored Row 2's max to `9`. Meanwhile, Row 1's counter stayed at `6` because `global.camp_list` in vanilla saves and memory ends before custom ID `66`, causing `gml_Script___calc_deck` to skip counting Frost Hearth. Adding `EnsureCampListCoversCustomCards()` (with matching save-time trimming in `HookSaveGame`) synchronized all counters accurately.

To address the `F10` error, disassembly of `o_controller_Step_0` and `BuildCardTextArray` showed `F10` collided with Windows `WM_SYSKEYDOWN` system menu activation during UI state transitions while triggering `SpawnCustomCardInHand()` unguarded. Test hotkeys were reassigned from `F9`/`F10` to **`F6`/`F7`** with explicit expedition safety guards (`o_hero` active, valid `hand_list`, `!menu_open`) and diagnostic logging. Simultaneously, `main.cpp` gained a first implementation of per-row horizontal scrolling rendered through `o_camp_deck_menu_Draw_0`, `Step_0`, and `Destroy_0`, controlled by `[DeckMenu] max_visible_per_row = 8` in `config.ini` (`638,464` bytes built).

***

### 6. Scrollbar Geometry, Cemetery Sprite Takeover, and Natural Expedition Drops

Playtesting that build revealed three important issues captured in two screenshots:

1. **Row 2 Scrollbar Drawn Behind Row 3**: The newly added horizontal scrollbar was positioned below `rowY + 59`, which dropped it directly behind the cards of Row 3 instead of sitting between Row 2 and Row 3.
2. **Frost Hearth Rendering as a Cemetery**: Once placed on a Wasteland road tile, Frost Hearth lost its Winterland hearth artwork and drew the vanilla Cemetery sprite instead.
3. **Zero Natural Expedition Drops**: Neither Moonwell nor Frost Hearth ever dropped naturally from defeated enemies during an expedition.

Each of the three had a clean mechanical explanation once checked in `Loop Hero.exe`:

- **Scrollbar origin math (`s_card_rubashka`)**: Inspecting `SPR 299` (`s_card_rubashka`, `41x58`) showed its sprite origin sits near the bottom-left at **`(-2, 55)`**, meaning each `o_deck_card` `yy` coordinate anchors the bottom edge of the card (`top = rowY - 55`, `bottom = rowY + 3`). `GetRowScrollLayout()` was rebuilt to seat the scrollbar trough neatly in the `8px` gap directly beneath each row (`rowY + 3` to `rowY + 8`, styled with dark iron borders, drop shadow, and a parchment thumb), place beveled `<` / `>` paddle buttons and page indicator pips in the open right margin (`rowRight + 6` to `rowRight + 40`) when `visibleSlots <= 8` (falling back to end-cap arrows at `9`), and align the mouse wheel hitbox with `rowY - 56` to `rowY + 10`.
- **The Cemetery fallback (`roaddraw`)**: Disassembling `o_road_Draw_0` and `___get_tile_normal` showed that any `o_road` tile with `roaddraw != -1` ignores `sprite_index` and draws whatever sprite `__get_tile_normal(roaddraw)` returns for that ID. Swapping Frost Hearth briefly through `CEMETERY_CARD_ID` (`1`) on drop left `roaddraw = 1.0`, forcing the Cemetery sprite `s_kladbishe`. Setting `roaddraw = -1.0`, `sprite_index = SPR_S_LANDS (194)`, `img = 66`, and `spr_glow = SPR_S_LANDS_GLOW (199)` restored Frost Hearth's sprite immediately (a stepping stone before adding full 6-orientation road strips in the next pass).
- **Why natural drops never happened (`_card_list` vs. `card_deck_spawn`)**: Previously, the mod had assumed `global.card_deck_spawn` held the expedition draw bag, when `gml_Script___card_deck_shuffle` actually uses `card_deck_spawn` only for enemy spawner pity tracking. Instead, `___card_deck_shuffle` reads `global.card_deck` (size `64` in vanilla) as `0/1` enable flags indexed by `card_index` and fills **`global._card_list`** (the real draw bag) using `[cards]` weights from `variables.ini`, where custom card IDs `65` and `66` do not exist. Implementing `EnsureCardDeckCoversCustomCards()` (padded to max custom ID with save-time trimming via `RestoreCardDeckOriginalSize()`) and directly seeding enabled custom cards into `global._card_list` inside `HookCardDeckShuffle` (`g_SeededCurrentCardBag` tracked per expedition) made custom cards drop naturally in combat (`647,168` bytes built).

***

### 7. Monochrome Placeholder Templates and 6-Orientation Road Arrows

With the core mechanics behaving properly, Naym proposed pivoting both cards into clean, self-documenting black-and-white placeholder templates designed for posterity and future mod authoring: clear category names, explicit placeholder descriptions and stat lines, high-contrast monochrome pixel art, and directional arrows on the Road tile so players and developers could tell straight segments from all four corner bends.

`generate_assets.py` was rewritten to emit crisp grayscale/monochrome PNGs for two foundational templates:

- **`Landscape Tile` (`card_index = 65`, hotkey `F6`, weight `6`)**: `29x29` white `"L"` card face plus `25x35` tile/build/glow sprites (`+10` max HP, `+1` pure damage, `+2` HP daily, doubled per adjacent River).
- **`Road Tile` (`card_index = 66`, hotkey `F7`, weight `5`)**: `29x29` white `"R"` card face with 4-way edge arrows, plus three `150x25` six-frame horizontal tile strips (`road_tile_6frames.png`, `road_build_6frames.png`, `road_glow_6frames.png`) containing directional arrows for every `road_img` orientation index in Loop Hero: `0 = WE` (horizontal), `1 = NS` (vertical), `2 = SE`, `3 = SW`, `4 = NE`, and `5 = NW`.

To wire those 6-frame strips natively into Loop Hero's road renderer without breaking corners or rotation, three new GML script detours were added to `InitOnMainThread`: `gml_Script___get_tile_normal`, `gml_Script___get_tile_chebe`, and `gml_Script___get_tile_glow` (`12` detours total). Whenever `roaddraw == 66`, each hook returns the custom loaded 6-frame strip sprite instead of redirecting to `SPR_S_LANDS`, allowing `o_road_Draw_0` and `o_road_Alarm_2` to automatically pick frame `road_img` `0..5` as adjacent roads connect. Placeholder Road effects (`+10` HP pass-through heal, `2%` enemy slow, `+1` XP per kill, `+2` daily HP beside River or `Landscape Tile`) were kept active so every trigger type stayed testable.

***

### 8. Split-Second Placement Flash, Row 4 Split Scrollbars, Stress-Test Cards, and 3x3 `Cluster Tile` -> `Mega Feature`

Playtesting confirmed the monochrome placeholders and directional arrows worked, while surfacing four remaining items from Naym:

1. Newly placed custom tiles flashed briefly for a fraction of a second as a vanilla Meadow or Cemetery before snapping into their placeholder artwork.
2. There was a question of how horizontal scrolling would behave on the bottom **Row 4**, where Special cards occupy the left half and Golden cards share the right half on the same horizontal band.
3. Extra placeholder cards were requested to stress-test multi-card row overflow and scrolling.
4. Naym asked to build a Landscape card capable of combining in a `3x3` square into a unified large feature, mirroring how `Rock` cards merge into a `Mountain Peak`.

Four major extensions were built into `CustomCardMod` to satisfy all four points:

- **Eliminating the split-second Meadow/Cemetery flash**: Added `OBJ_O_TILE_REMEMBER = 224` (`yytk_min.hpp`), created `ApplyCustomTileVars()` to override `road_index`, `img`, `spr_glow`, `transform`, `roaddraw`, and `sprite_index` *before* `OrigTileAppear` runs inside `HookTileAppear`, synced `titles_trans` alongside `titles_ind`, and rewrote newly created `o_tile_remember` drop-in animation objects inside `o_card_Mouse_56` post-patch.
- **Row 4 Split Scrollbars (`g_DeckRows[5]`)**: Replaced the single Row 4 concept with two independent scrollable sub-rows, **Row 4A (Special, left, `5` visible slots)** and **Row 4B (Golden, right, `4` visible slots)**, using inline bottom `<` / track / `>` controls tucked beneath each sub-row so neither half intrudes into the other.
- **Stress-test placeholders (`card_index = 69..74`)**: Added **Landscape 2..5** (`69..72`, labeled `L2`..`L5`, weight `3` each, `+4` max HP) on Row 3 and **Special Tile 1..2** (`73..74`, labeled `S1`..`S2`, weight `2` each, `+6` max HP) on Row 4A, expanding `CustomCardMod\assets\` to `48` monochrome PNG files.
- **`Cluster Tile` (`67`, `F8`, weight `10`) -> `Mega Feature` (`68`, transformed-only)**: Added `Cluster Tile` (`+5` max HP individually) along with three `225x35` nine-slice sprite strips (`mega_feature_9frames.png`, `mega_feature_build_9frames.png`, `mega_feature_glow_9frames.png`) depicting a unified `75x75` stepped monument with peaked roof and `"M"` emblem. Surrounding one `Cluster Tile` with eight others (`3x3` block) was scripted to transform all nine tiles into `Mega Feature` (`68`, hidden from the Deck Building Menu via `cards_nonexistent`), granting `+150` max HP, `+10` pure damage, and `+12` HP healed daily.

***

### 9. Resolving the `0x01648115` Fatal Crash and Hooking `YYError_ShowDialog`

Expanding from `2` custom cards (`65..66`) to `10` (`65..74`) immediately triggered a fatal crash during Naym's test run:

```
YYToolkit - Fatal Error
Message: Exception 0xC0000005 occured at 01648115
File: Src\MainEntry.cpp, Line: 24
```

Translating the runtime offset using `Loop Hero.exe`'s relocated image base (`0x00480000`, shifted `0x80000` above `0x00400000`) mapped `0x01648115` directly to VA `0x015C8115` (`mov ecx, dword ptr [ecx]`) inside **`YYError_ShowDialog`** (`0x015C7FB0`, RVA `0x011C7FB0`, called by `0x0154C04D` and `0x0154DE1C`). That meant a GML runtime error had fired, and `YYError_ShowDialog` itself access-faulted while walking the YYC call-stack linked list `[01B3B514h]` before any error message could ever appear on screen.

Four architectural hardening fixes were applied together:

1. **Batched sprite merging (`BatchMergeCustomFrames`)**: Previously, `LoadCustomSprites()` ran `sprite_duplicate` + `sprite_merge` + `sprite_assign` + `sprite_delete` `40` separate times (`4` base sprites across `10` cards), putting heavy strain on the texture page allocator during startup. Batching each base sprite into a single duplicate-merge-assign cycle cut that overhead down to just `4` passes total.
2. **Deferred main-thread initialization**: `InitOnMainThread()` had previously fired on whatever random `CodePrePatch` event arrived first (even during early loading). Deferring it initially to `gml_Object_o_controller_Step_0` addressed the early startup crash in principle, yet an extended menu check exposed a catch: `o_controller` only exists inside an active expedition, so `InitOnMainThread()` never ran on the title screen or in camp. Expanding the trigger list to `o_menu_Step_0`, `o_intro_controller_Step_0`, `o_camp_controller_Step_0`, and `o_controller_Step_0` ensured safe post-loading initialization in every mode.
3. **Fast-path guard on `o_road_Draw_0` and transformed-only field initialization**: Calling `variable_instance_get` on every road and landscape draw frame even when no `Mega Feature` existed risked performance and instability, so `o_road_Draw_0` was gated behind a fast check on `g_MegaTileIds`. `HookCardName` was also updated to initialize fields for `isTransformedOnly` card `68` (`Mega Feature`) before appending `68` to `cards_nonexistent`.
4. **5-byte `YYError_ShowDialog` pre-logger (`Detour::Install5Byte`)**: Extended `detour.hpp` with `Install5Byte()` (and length-aware `RemoveAll()`) targeting the `55 8B EC 6A FF` prologue at RVA `0x011C7FB0` so any GML error message passed to `YYError_ShowDialog` is printed straight to `custom_card.log` before the dialog routine executes.

***

### 10. Five Breakthroughs Debugging the 3x3 `Mega Feature`

With the `0x01648115` crash eliminated, testing the `3x3` `Cluster Tile` block kicked off a five-step diagnostic chain where each screenshot peeled back one deeper GameMaker engine behavior.

#### Breakthrough 1: `global.map_grid` Does Not Store Tile Instances
In the first live test after the crash fix, Naym placed a full `3x3` grid of `Cluster Tile` cards (`F8`) on the map, yet neither the transformation nor the `+5` max HP per tile occurred. Inspecting `F_ds_exists` (`0x0158C3A0` / `0x0158C4D8`) and `ds_grid_width` (`0x0158E190`) re-verified `ds_type_grid = 5`, ruling out type enums. The true culprit was that Loop Hero does not store `o_not_road` or `o_road` instance IDs inside `global.map_grid`, so every cell lookup returned `-999` and reported an empty board. Replacing grid lookups with `CollectBoardTiles()` to enumerate placed `o_not_road` and `o_road` instances directly on the `25x25` pixel coordinate grid resolved board detection. At the same time, `MEGA_FEATURE_ID`'s base `s_lands` / `s_lands_build` / `s_lands_glow` entries were switched to `blank_25x35.png` so vanilla tile edges would not show behind the `25x35` (`origin (0, 10)`) transparent roof corners of the `9`-frame monolith strips, and `o_card_Mouse_56` was updated to trigger immediate stat recalculation after every custom tile drop.

#### Breakthrough 2: `___tile_transform_actII (line 250)` and `stat_build_card_list` vs. `stat_card_played`
In the next test, placing the ninth `Cluster Tile` triggered `Formed 3x3 Mega Feature at grid (-1, -1)` in `YYToolkit Log`, proving detection worked, while throwing two dramatic symptoms in the screenshot: a permanent solid white `3x3` box obscuring the sprite alongside an explosion to **`MAX HP: +86618`** (`+86905`), and a GameMaker Code Error caught by the new `YYError_ShowDialog` hook:

```
ERROR in action number 1 of Step Event0 for object o_tile_remember:
unable to add undefined to a string
gml_Script___tile_transform_actII (line 250)
```

Disassembling `Loop Hero.exe` around `0x008CC57F..0x008CC75F` showed line `250` calls `ds_list_find_value(list, road_index) + 1`, returning `undefined` (`1` cannot be added to `undefined`) whenever `road_index = 68` (`Mega Feature`) exceeded the list's vanilla length. An initial script inspection misread the global variable entry layout (`[vid, str_va]` instead of the true `[str_va, vid]`), shifting the result by 4 bytes and misidentifying variable `0x18EC8` as `global.stat_card_played`. Padding `stat_card_played` (which only has size `3`) left the line `250` crash untouched in the following test. Re-reading the table with the correct `[str_ptr, var_id]` alignment identified `0x18EC8` cleanly as **`global.stat_build_card_list`** (size `57` in vanilla, indexed directly by `road_index` `0x18DBB`). Adding `EnsureStatBuildCardListCoversCustomCards()` (padded with `0.0` across `0..74`, plus save-time trimming via `RestoreStatBuildCardListOriginalSize()` in `HookSaveGame`, and pre-guarded on `o_tile_remember_Step_0` and `o_card_Mouse_56`) cleared the fatal script error completely.

#### Breakthrough 3: `global.HPbonus` Is a Multiplier, Native `global.supl_38_bonusHP`, and YYToolkit's Focus Race
To diagnose `MAX HP: +86618` / `86905`, `___mountlight_check` (`0x005AF7D4..0x005AF960`) was disassembled. That routine proved `___mountlight_check` resets its accumulators on every pass: `HPbonus = 1.0` (`0x3FF00000`), `HP_desscale = 1.0`, `ATTSPDbonus = 0.0`, `ATTSPDhero_oasis = 1.0`, `ATTSPDfoe_oasis = 1.0`, `ATTmagbonus = 0.0`, `meadow_heal = 0.0`, and `XPbonus = 0.0`. Adding `150` to `global.HPbonus` had actually granted **`+15,000%` Max HP**, and enemy attack slow on `ATTSPDfoe_oasis` needed to subtract from `1.0` rather than add to it.

After briefly routing flat Max HP through a 6-byte detour on `gml_Script___HPmax` (`0x00589C80`), deeper disassembly at `0x0058BD33` (`0x00407870` -> `0x00407947 addsd`) revealed an even cleaner native variable: **`global.supl_38_bonusHP`** (`0x18F2E`). Loop Hero natively adds `supl_38_bonusHP` flat into `global.HPmax`, resets it to `0` inside `o_controller_Create_0`, and never persists it to save files. Applying tracked exact deltas to `global.supl_38_bonusHP` inside `HookMountlightCheck` and calling `OrigHPmax` whenever the delta changes delivered clean native flat Max HP without needing a detour on `___HPmax`.

During this build round, one startup screenshot also caught a transient error inside YYToolkit itself right after `[CustomCard]` finished loading (`sprites=OK, detours=13/13, yyErrHook=OK`):

```
YYToolkit - Fatal Error
Failed to acquire a dummy swapchain
File: Src\Core\Utils\D3D11Hooker\D3D11Hooker.cpp, Line: 96
Error: 0x887A0001
```

This is a known YYToolkit 2.2.2 focus quirk occurring when the `YYToolkit Log` console or Steam holds window focus at the exact instant YYToolkit tries to create its D3D11 dummy swapchain. Keeping the Loop Hero window clicked and focused during boot avoided it cleanly.

#### Breakthrough 4: `o_not_road` Inheritance Double-Counting and `GlobalInst()` Invisible Alpha
With crashes and `+86,905` HP gone, Naym's next screenshot proved `Formed 3x3 Mega Feature` ran with zero crashes, yet showed **double stats (`PURE DAMAGE: 20` instead of `10`, `HP PER DAY: +54` instead of `+42`)** and an **invisible 3x3 sprite**.

Two subtle GameMaker behaviors explained both:

1. **Object inheritance double-counting**: In GameMaker Studio 2, `o_not_road` (`262`) inherits from `o_road` (`221`). Calling `CollectBoardTiles(true, true)` and querying `instance_find` for both `OBJ_O_NOT_ROAD` and `OBJ_O_ROAD` returned every `o_not_road` instance twice, doubling `Cluster Tile` and `Mega Feature` effects. Deduplicating instance IDs with `std::unordered_set<int> seenIds` fixed `PURE DAMAGE` (`10`) and `HP PER DAY` (`+42` = `30` base + `12`) immediately.
2. **Why `draw_sprite` drew invisibly (`GlobalInst()` `image_alpha = 0.0`)**: In `gml_Object_o_road_Draw_0`, `draw_sprite` reads `self.image_alpha`. Calling `draw_sprite` through `YYTK::CallBuiltin` without forwarding `selfInst` defaulted `self` to `GlobalInst()`, whose `image_alpha` is `0.0`, whereas `g_MegaBuildSpr` appeared only because it used `draw_sprite_ext` with an explicit alpha argument. Updating both normal and hover glow draws to `draw_sprite_ext(..., 1.0, 1.0, 0.0, 16777215.0, 1.0)` with `(selfInst, selfInst)` resolved the draw call, while replacing unused `appear = 1.0` (`o_road` animates `appear_timer`) with a C++ `g_MegaFlashAlpha` fade (`-= 0.06` per frame) handled the build flash cleanly.

#### Breakthrough 5: Persistent `o_menu_Step_0` Wiping Expedition State Every Frame
Despite those fixes, one stubborn issue remained in Naym's next test: `PURE DAMAGE: 10` and `HP PER DAY: +42` were finally exact, `supl_38_bonusHP` worked, yet the `3x3` sprite was *still* invisible and the log revealed `supl_38_bonusHP` re-adding `+150` on loop (`870 -> 1020 -> 1170 -> 1320 -> 1470`).

The screenshot log exposed the final mystery in one glance: **`o_menu` is a persistent GameMaker object** whose `gml_Object_o_menu_Step_0` event continues running every single frame during expeditions. When `o_menu_Step_0` was added earlier to the expedition cleanup branch alongside `o_camp_controller_Step_0`, it cleared `g_MegaTileIds`, `g_MegaFlashAlpha`, `g_AppliedFlatHpBonus`, and `g_SeededCurrentCardBag` every frame, simultaneously hiding the `3x3` sprite and resetting the flat HP delta tracker so `+150` kept re-applying.

Gating the `o_camp_controller_Step_0` and `o_menu_Step_0` cleanup branch on `instance_number(OBJ_O_HERO) == 0` fixed both bugs in one stroke. The final `685,056`-byte build of `LH_CustomCard.dll` passed automated startup (`CRASHED=False`, `Init complete: sprites=OK, detours=12/12, yyErrHook=OK`), and Naym confirmed in live gameplay that the `3x3` `Mega Feature` combined, displayed its sprite properly, and calculated exact stats.

***

### 11. Final Architecture and Inventory

By the close of the session, `CustomCardMod` stood as a self-contained, non-destructive C++ mod template in `CustomCardMod`:

- **Core Source (`CustomCardMod\src\`)**:
  - `detour.hpp` (`4,397` bytes, `135` lines): Executable trampoline allocator plus `Install6Byte`, `Install5Byte`, and `len`-aware `RemoveAll`.
  - `yytk_min.hpp` (`12,993` bytes, `422` lines): Pure-C ABI definitions (`RValue`, `RefString`, `YYGMLFuncs`, object/sprite IDs, and verified Loop Hero RVAs `0x0169B6D4`, `0x0114DC80`, `0x011C7FB0`) with safe builtin/global/instance wrappers.
  - `main.cpp` (`99,429` bytes, `2,377` lines): Card table `g_CustomCards[10]`, `BatchMergeCustomFrames()`, `CollectBoardTiles()`, 3x3 `CheckAndFormMegaFeatures()`, `g_DeckRows[5]` split scrollbar input/renderer, save-safe list expansion/trimming, `config.ini` persistence, `12` 6-byte GML script detours, the 5-byte `YYError_ShowDialog` logger, and CallbackCore pre/post event hooks (`o_camp_deck_menu_*`, `o_deck_card_*`, `o_card_place_Alarm_0`, `o_card_Mouse_56`, `o_road_Alarm_1`, `o_road_Alarm_2`, `o_road_Draw_0`, `o_hero_Step_0`, `o_tile_remember_Step_0`, `o_controller_Step_0`, `o_camp_controller_Step_0`, `o_menu_Step_0`, and `o_intro_controller_Step_0`).
- **Build & Assets**: `build.ps1` (`821` bytes) producing `LH_CustomCard.dll` (`685,056` bytes, 32-bit x86 PE `0x014c`, UCRT-only imports), `generate_assets.py` (`22,807` bytes, `671` lines) generating `48` monochrome RGBA PNGs in `CustomCardMod\assets\` (deployed to `Assets\CustomCard\`), and `README.md` (`5,113` bytes).
- **10 Placeholder Cards (`card_index = 65..74`)**:
  - `65` **Landscape Tile** (`F6`, weight `6`, Row 3)
  - `66` **Road Tile** (`F7`, weight `5`, Row 1, 6-orientation arrows)
  - `67` **Cluster Tile** (`F8`, weight `10`, Row 3, `+5` HP each)
  - `68` **Mega Feature** (transformed-only `3x3` monolith, hidden from deck menu via `cards_nonexistent`, `+150` max HP, `+10` pure damage, `+12` daily heal)
  - `69..72` **Landscape 2..5** (`L2..L5`, weight `3` each, Row 3 scroll test)
  - `73..74` **Special Tile 1..2** (`S1..S2`, weight `2` each, Row 4A Special left scroll test)
- **Save Safety**: Vanilla `Loop Hero.exe`, `data.win`, localization files, and save files remain untouched. `HookSaveGame` (`gml_Script___savegame`) temporarily trims `global.camp_list`, `global.card_deck`, `global.cards_opened`, and `global.stat_build_card_list` back to their original lengths during every save write and restores them immediately afterward.

***

### 12. Interaction with Pre-Existing Mods

Throughout this entire session, none of `sam-k0`'s existing binaries or assets (`LoopHeroCallbackCore.dll`, `LH_AssetLoader.dll`, `Winterland.Pack-2026.10.29(1)`, `MusicMaker.dll`) or `YYToolkit.dll` were edited. Early on, `Frost Hearth` (`66`) briefly composited two PNG textures read from `Winterland.Pack-2026.10.29(1)\Assets` into `CustomCardMod\assets\`, and those were later replaced outright by freshly generated monochrome sprites. At runtime, `LH_CustomCard.dll` only consumes `LoopHeroCallbackCore`'s public exported C interface (`CoreReady`, `API_InstallPrePatch`, `API_InstallPostPatch`).

***

### 13. Repository Cleanup and Documentation Packaging

Once all ten cards and mechanics were verified in-game, Naym asked for `CustomCardMod` to be tidied into a portable, shareable directory ready for GitHub or direct distribution, with `README.md` rewritten in the same style as this session log and the log itself housed inside the folder.

Several final cleanup steps prepared the folder cleanly without disturbing any surrounding backups or third-party mods:

- **Temporary build cleanup**: Deleted Python bytecode cache `CustomCardMod\__pycache__\` along with intermediate compiler outputs `LH_CustomCard.pdb` (`4,157,440` bytes) and `main.lib` (`1,720` bytes), keeping `build\LH_CustomCard.dll` (`685,056` bytes) intact so the directory stays immediately usable when shared directly.
- **Portable paths and ignore rules**: Replaced the hardcoded local Zig fallback path in `build.ps1` (`820` bytes) with `Join-Path $env:LOCALAPPDATA "Programs\zig\zig.exe"`, verified `0` PowerShell AST parse errors, added `.gitignore` (`392` bytes, excluding `build/`, `__pycache__/`, debug symbols, `*.log`, `config.ini`, and OS metadata), and removed local username paths from every file in the tree.
- **Rewritten `README.md` and `docs\temp\` organization**: Rewrote `CustomCardMod\README.md` in the same neutral, non-second-person narrative technical style as this session log, covering all `10` placeholder cards, the 5-row Deck Building Menu scrollbars, non-destructive save-trimming behavior, Zig build instructions, the YYToolkit `0x887A0001` startup focus note, and clear attribution crediting `YYToolkit`, `TinyModInjector`, and `sam-k0`'s `LoopHeroCallbackCore`. Following `sam-k0`'s suggestion to keep session notes in a dedicated `docs/temp` directory pushed alongside the project, this session log was moved to `docs\temp\LOOP HERO MODDING - SESSION 1.md` and the upstream framework improvement notes were split out into `docs\temp\CALLBACKCORE_AND_LOADER_NOTES.md`, with `README.md` updated to link cleanly to both.
- **In-game verification screenshots (`docs\screenshots\`)**: Copied two final in-game screenshots into `docs\screenshots\deck_building_menu.png` and `docs\screenshots\expedition_placeholders.png` and embedded them in both `README.md` and below so the final working state is documented visually alongside the code.

![Deck Building Menu with monochrome placeholder cards and horizontal scrollbars](../screenshots/deck_building_menu.png)

![Expedition map showing Landscape Tile, oriented Road Tiles, Cluster Tile, and combined 3x3 Mega Feature](../screenshots/expedition_placeholders.png)
