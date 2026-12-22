**SESSION 2**

This report continues directly from `LOOP HERO MODDING - SESSION 1.md` (repository state `f37be7a`) and covers the next full phase of development on `CustomCardMod` (`LH_CustomCard.dll`). To match the style of Session 1 while keeping a neutral voice, this document avoids second-person phrasing and records every architectural decision, engine discovery, pixel audit, playtest bug, root cause, and fix in chronological order.

***

### 1. Session 2 Roadmap and Planning

Session 2 opened with a review of the working 10-card prototype (`card_index = 65..74`) and agreed on a four-milestone roadmap, checking in with Naym after each milestone:

1. **Milestone 1**: Externalize hardcoded C++ card definitions into one JSON file per card under `<Loop Hero>\Assets\CustomCard\cards\*.json`, and eliminate the brief monochrome Cemetery/Meadow flash occurring right after custom card placement.
2. **Milestone 2**: Replace the five independent horizontal row scrollbars in the Camp Deck Building Menu (`o_camp_deck_menu`) with full-page vertical scrolling across five stacked, full-width wrapping category groups styled natively against Loop Hero's UI assets.
3. **Milestone 3**: Build genuinely new declarative card mechanics beyond vanilla imitation, resulting in two new Special cards: an instant adjacent tile converter (`Converter Tile` -> `Converted Tile`) and a daily roaming tile (`Wandering Tile`) supporting both landscape and road states.
4. **Milestone 4**: Evaluate migrating `CustomCardMod` into an official YYToolkit MSVC SDK project, followed by cleanup, codebase modularization, and updated documentation (tracked as a final Milestone 5 session log and README pass).

***

### 2. Milestone 1: Externalizing Card Definitions to JSON and Fixing Placement Flashes

#### Zero-Dependency JSON Loader (`src/json_min.hpp`)
To avoid pulling in external C++ dependencies or risking ABI/exception incompatibilities under Zig's `x86-windows-gnu` target, a standalone UTF-8 JSON parser was implemented in `src/json_min.hpp` without C++ exceptions. The parser handles UTF-8 BOM stripping, `\uXXXX` escape sequences including surrogate pairs, nested objects and arrays, and line/column error reporting.

During host-side validation of `json_min.hpp`, compiling the test harness with `zig c++ -O2` silently defined `NDEBUG`, stripping `assert(!ParseJson("{bad}", ...))` checks. Recompiling and running the parser test under `-O0` verified that valid files and malformed JSON rejection paths all behaved as expected.

All ten existing placeholder cards (`65..74`) were migrated into `cards/01_landscape_tile.json` through `cards/10_special_2.json`, validated with Python's `json.load`, and deployed to `Assets\CustomCard\cards\`. `LoadCustomCardDefs()` dynamically populates `std::vector<CustomCardDef> g_CustomCards`, supports explicit IDs (`65+`) as well as automatic sequential ID assignment, suppresses arbitrary ID gaps via `IsPaddingCardId` and `global.cards_nonexistent`, and runs a second pass to resolve cross-card keys (`cluster_3x3.result_key` and `daily_adjacent_heal.neighbor_keys`) so cards can reference one another without hardcoding numeric indices.

#### Eliminating the Brief Monochrome Placement Flash
Playtesting revealed that newly placed custom cards briefly flashed as a monochrome Cemetery (for Road tiles) or Meadow (for Landscape/Cluster tiles) before snapping into their real artwork. Inspecting the draw pipeline established that `o_tile_remember_Draw_0` is the only draw event in `Loop Hero.exe` reading `spr_chb`, and that `o_card_Mouse_56` spawns `o_tile_remember` at the placed tile's `(x, y)` coordinates without populating `parent_id` or `parent_roadin`.

Two targeted fixes resolved both variants:

- **Road tile Cemetery flash**: `HookGetTileNormal`, `HookGetTileChebe`, and `HookGetTileGlow` were updated to call `ResolveCustomCardWithSwap(cid)`, resolving active temporary swap IDs (`g_SwappedMouseCard` / `g_SwappedHandCard`) back to the underlying `CustomCardDef` while vanilla placement scripts still see the swap ID (`1` = Cemetery or `47` = Meadow).
- **Landscape and Cluster Meadow flash**: `FixTileRememberInstance` and `SyncMapGridCellForTile` were added alongside coordinate-matched `o_tile_remember` lookups (`fabs(rx - tx) < 2.0 && fabs(ry - ty) < 2.0`) across `o_card_Mouse_56` PostPatch, `o_road_Alarm_3` PostPatch, and `o_tile_remember_Draw_0` PrePatch. Both Road and Landscape/Cluster flashes disappeared in live playtesting.

#### Harmless Red YYToolkit Console Error
Playtesting also captured a red console message from YYToolkit during startup: `Dummy swapchain (NULL Method) failed. Returned: 0x887A0001`. Following the log immediately showed `&Present`, `&ResizeBuffers`, and `Initialization done!`. That error originates inside YYToolkit's own Direct3D11 hooker when probing its initial NULL swapchain method before falling back to Method 1, and it does not indicate a fault in `CustomCardMod`.

***

### 3. Milestone 2: Full-Page Vertical Scrolling Deck Building Menu

Per-row horizontal scrollbars worked functionally but felt cramped and fiddly as card counts grew. Milestone 2 replaced them with a single vertically scrolling viewport hosting five full-width wrapping category groups (`cards_per_row = 9` in `config.ini`): Road (`card_type = 0`), Roadside (`1`), Landscape (`3`), Special (`2`), and Golden (`4`).

#### Visual Direction and Native Asset Alignment
The initial vertical prototype rendered custom translucent dividers, a styled steel/gold Golden counter medallion, edge fade strips, and a custom scrollbar rail. Following visual feedback from Naym across two review passes, every stylized element was replaced with native Loop Hero assets and pure black-and-white hand-drawable placeholders:

- **Native red slate and scrollbar backdrop**: Extracted directly at runtime from `SPR_S_BUILDINGMENU` (`38`, `500x340`), matching the flat untextured red slate (`RGB(96, 34, 23)`), crisp `1px` black vertical border, and grey stone scrollbar channel used by Loop Hero's own `GAME STATS` and `BUILDING MENU` screens.
- **Native scrollbar thumb**: `SPR_S_CAMP_BEGUNOK` (`39`, `17x36`, `orig = (0, 0)`) slides directly over `s_buildingmenu`'s grey channel.
- **Pure B&W placeholder assets**: `generate_assets.py` was updated to emit monochrome templates for `golden_counter.png` (`31x67`, star emblem on the fifth Golden row), `extender_top.png` (`13x5`), `extender_mid.png` (`13x4`), and `extender_bot.png` (`13x5`) so Naym can redraw them by hand later.
- **Simple dividers and full-height scrolling**: Dividers were simplified to solid `1px` black horizontal lines (`x = 67..479`), and the translucent top/bottom edge fade bars were removed.
- **Dynamic bottom badge contour**: Because the bottom total-counter badge (`7 < 15 < 15`) and its `<` chevrons are baked into `SPR_S_OKNOKART` (`82`), `EnsureBottomBadgeSprite` extracts the badge contour at runtime via `buffer_get_surface` / `buffer_set_surface` / `sprite_create_from_surface` so no copyrighted game pixels are stored in the repository.

#### Final Pixel-Polish Passes
Detailed pixel measurements against `data.win` (`s_buildingmenu`, `s_oknokart`, `s_camp_begunok`, `s_card_deck`) and uploaded close-up screenshots resolved five exact alignment issues:

1. **Scrollbar horizontal/vertical fit**: Shifting `DECK_SB_X` from `488.0` to `487.0` aligned the thumb flush between the black border (`487`) and the cream vertical highlight (`504`). Expanding the `SPR_S_BUILDINGMENU` blit to `left = 7, top = 24, width = 487, height = 292` (covering sprite rows `24..315` inclusive) eliminated stray top shadow and bottom cream lines inherited from `s_oknokart`, while `DECK_SB_TRACK_Y1 = 35.0` and `DECK_SB_TRACK_Y2 = 325.0` seated both ends into the native bevels.
2. **Bottom scroll padding**: Adding `DECK_BOTTOM_PAD = 20.0` to `g_DeckContentHeight` (including the top margin `DECK_TOP_Y - DECK_VP_Y1`) and tightening the viewport to `DECK_VP_X1 = 21.0`, `DECK_VP_Y1 = 36.0`, `DECK_VP_X2 = 487.0`, `DECK_VP_Y2 = 323.0` kept scrolled-down Golden cards clear of the bottom border and counter badge.
3. **Unshaved badge silhouette and click protection**: Expanding the badge box to `x = 224, y = 301, w = 75, h = 25` (`spriteX = 212..286`, `spriteY = 291..315`) preserved the entire top octagon cap and side borders. Click blocking in `o_deck_card_Mouse_4` switched to a stepped two-rectangle hitbox matching the badge wings and center cap.
4. **Live vanilla bottom badge capture**: Hand-drawn `draw_text` replacements on the bottom badge differed from vanilla's font/spacing and lacked the animated 8-frame `s_signal` (`83`, `17x19`, flashing orange `RGB(205, 102, 39)`) warning shown when `deck_sum` falls outside `[card_min, card_max]`. Because vanilla `o_camp_deck_menu_Draw_0` finishes drawing the live badge before our PostPatch runs, `CaptureLiveBottomBadge` captures that `75x25` region straight from `surface_get_target()` (falling back to `application_surface`) onto `g_BottomBadgeLiveSurf`, applies the extracted badge silhouette alpha on the GPU via `gpu_set_blendmode_ext(bm_zero, bm_src_alpha)`, and blits the result over the scrolled cards.
5. **Mathematically centered group dividers**: `s_card_deck` (`300`, `41x58`, `orig = (-2, 55)`) spans `[layoutY - 55, layoutY + 2]`, while Golden cards are `57px` tall (`[layoutY - 54, layoutY + 2]`). Setting `firstRowY = (g == 4) ? (curTopY + 58.0) : (curTopY + 59.0)` aligned every group's visual top edge to `curTopY + 4.0`, giving every `1px` black divider placed at `round((prev.lastCardBot + curr.firstCardTop) * 0.5 - scrollInt)` an exact `11px` gap above and `11px` gap below across all four group boundaries.

***

### 4. Milestone 3: New Mechanics (`Converter Tile` and `Wandering Tile`)

Following a requirements alignment with Naym, two new Special cards and one transformed-only accessory card were added to the template (`card_index = 75..77`), bringing the total to `13` JSON cards and `70` monochrome PNG assets (including 18 new PNGs and parameterized 6-frame road strip generation in `generate_assets.py`):

- **`Converter Tile` (`11_converter_tile.json`, `id = 75`, hotkey `F9`, weight `5`)**: Grants `+10` max HP. On placement (`on_place_convert_adjacent`), immediately converts all orthogonally adjacent occupied tiles (both landscape and road) into `ConvertedTile`, skipping empty land, Wasteland road tiles, Campfire (`1000`), Incursion (`1001`), Mountain Peak (`44`), existing `Mega Feature` blocks, active Wanderers, and other Converters.
- **`Converted Tile` (`12_converted_tile.json`, `id = 76`, `transformed_only = true`)**: Accessory card that cannot be selected in camp or drawn directly and does not spread further. Grants `+15` max HP and `+1` pure damage, with both a monochrome `"C"` landscape sprite and a 6-frame `"C"` road strip (`converted_road_*_6frames.png`).
- **`Wandering Tile` (`13_wanderer_tile.json`, `id = 77`, hotkey `F10`, weight `5`)**: Placeable on landscape only (not directly on roads). Grants `+20` max HP and `+5` daily healing, wanders 1 tile orthogonally (N/S/E/W) each day onto valid empty land, occupied land, or road (switching to its 6-frame `"W"` road strip while preserving `road_img`), avoids the Hero's current tile and occupied combat roads, and restores whatever tile was underneath when leaving or erased by Oblivion.

Dual-mode landscape/road rendering was implemented via `IsRoadTileId` and `IsRoadContext`, allowing `ApplyCustomTileVars`, `FixTileRememberInstance`, and `HookGetTileNormal`/`Chebe`/`Glow` to serve standard `SPR_S_LANDS` artwork on `o_not_road` tiles and 6-frame strips on `o_road` tiles without affecting single-mode `Road Tile` (`66`). Tooltip `name`/`text` arrays and `map_grid*` values are cloned safely into C++ structs (`SavedTileState`, `GridCellValues`) so leaving or Oblivioning restores original tile tooltips and stats cleanly.

#### Debugging Wandering Tile Movement (Empty Cells and Battle Days)
The Converter Tile worked on the first playtest, while the Wandering Tile stayed stationary. Inspecting `custom_card.log` and `Loop Hero.exe` surfaced two causes:

1. **Empty landscape cells have no instances**: Loop Hero only creates `o_not_road` instances when a card is placed (and destroys them on Oblivion). Because the initial `ProcessDailyWanderers` only checked neighbors present in `gridMap`, a Wanderer placed on isolated empty land had zero candidate neighbors.
2. **Days passing during battles**: Triggering movement from `o_road_Alarm_1` risked missing or delaying day transitions during long battles. Scanning `Loop Hero.exe` showed `global.day_timer` (`0x1897D`) and `global.day_timer_max` update continuously inside `o_controller_Step_0` during both walking and battles.

`ProcessDailyWanderers` was rebuilt around `BoardGridInfo` to handle all four movement transitions: empty-to-empty (moving `o_not_road` coordinates directly), occupied/road-to-empty (restoring the origin and spawning a new `o_not_road` via `instance_create_depth`), empty-to-existing (restoring empty grids, destroying the old `o_not_road` with `instance_destroy(id, false)`, and overtaking the destination), and occupied/road-to-existing (restoring origin and overtaking destination). `ReconcileOblivionedWanderers` was expanded to recreate destroyed `o_not_road` instances when an overtaken landscape tile was beneath an Oblivioned Wanderer (guarded by `OBJ_O_HERO > 0`). Daily tick detection moved to `global.day_timer` wrap detection (`curDayTimer < g_PrevDayTimer - dayMax * 0.25`) inside `o_controller_Step_0`.

#### Fixing the 1-Row Grid Offset on Vacated and Occupied Cells
In the next playtest, the Wandering Tile moved properly (including onto roads and during battles), yet vacated origin cells could no longer accept cards while the Wanderer's new cell allowed cards to be placed on top of it.

Checking `custom_card.log` and the uploaded screenshots showed `BoardGridInfo (modulo_fallback): origin=(0,25)` had shifted every computed `gy` index up by one row. Loop Hero's `21x13` grids (`map_grid`, `map_grid_road`, `map_grid_road_img`, `remember_grid`) are indexed directly by `(x / 25, y / 25)` with `origin = (0, 0)`, where row `gy = 0` (`y = 0..24`) sits underneath the top HUD bar and playable rows are `gy = 1..12` (`y = 25..300`). Locking `ComputeBoardGridInfo` to `origin = (0, 0)` with `minGy = (minRoadY < 20.0) ? 0 : 1`, updating `SyncMapGridCellForTile` to use direct `x / 25` and `y / 25`, starting `EnsureEmptyNotRoadGridVals` at `minGy`, and restricting Wanderer movement to `ny >= minGy` resolved both placement issues completely.

#### Fixing Expedition Reload Persistence for Wandering Tiles
Reloading a saved expedition after closing and reopening Loop Hero caused active Wandering Tiles to stop moving. In `o_controller_Step_0`, `ProcessDailyWanderers` and `ReconcileOblivionedWanderers` were gated behind `!g_WandererSavedUnder.empty()`, which resets to empty on a fresh launch, and overtaken-tile snapshots (`SavedTileState`) lived only in RAM.

Two changes addressed both parts of the reload issue:

1. **External state persistence (`Assets\CustomCard\wanderer_state.json`)**: `SaveWandererStateToDisk` atomically writes active wanderer entries (grid coordinate, road/land flag, `wander_card_id`, full `SavedTileState`, and `GridCellValues`) whenever a Wanderer is placed, moves, is Oblivioned, or when `HookSaveGame` runs with an active hero. `ClearWandererStateOnDisk` clears the file only when entering Camp (`o_camp_controller_Step_0` with `OBJ_O_HERO == 0`), keeping it intact on the main menu (`o_menu_Step_0`) until the player clicks Continue.
2. **One-time expedition rehydration (`RehydrateExpeditionOnLoad`)**: On the first tick where `OBJ_O_HERO > 0` and road tiles exist, the mod refreshes `g_BoardGrid`, `g_EmptyNotRoadGridVals`, and `g_OccupiedNotRoadGridVals`, reapplies live runtime sprite IDs and tooltips to reloaded custom tiles (and registers `g_MegaTileCardId`), matches saved `wanderer_state.json` entries by `(gx, gy, isRoad, wanderCardId)` to the new runtime instance IDs, registers safe fallback entries for any unmatched `effWanderDaily` tiles (including Wasteland fallback for roads), and triggers a board stat recalculation. Day-wrap detection in `o_controller_Step_0` now checks `!g_WandererSavedUnder.empty() || HasAnyWandererCardDef()`.

***

### 5. Toolchain Assessment, Modularization, and Documentation

Before beginning Milestone 4 (official YYToolkit SDK integration), installed toolchains were audited. Visual Studio 2022 and 2019 Build Tools directories were present without `cl.exe`, `msbuild`, or `cmake` (the x86 C++ compiler workload was not installed). Because the official YYToolkit SDK exposes MSVC STL types across DLL boundaries, it cannot be compiled with Zig's MinGW target. Weighing the trade-offs (gaining official headers/ImGui interop versus losing the fast single-tool Zig build and taking on zero-feature refactor risk), Milestone 4 was deferred until MSVC/CMake work is actually needed.

Instead, the project was cleaned up in three practical steps:

1. **Modularizing `src/main.cpp`**: The single `4,175`-line file was split verbatim (preserving all logic and comments) inside `namespace CustomCardMod` into six focused modules:
   - `src/mod_state.hpp` (`404` lines): Shared types, constants, `extern` globals, and cross-module declarations.
   - `src/main.cpp` (`240` lines): Global definitions, `InitOnMainThread`, `ResolveCoreThread`, `PluginUnload`, and DLL exports.
   - `src/card_registry.cpp` (`828` lines): JSON loading, `config.ini` persistence, DS list syncing, and batched sprite merging.
   - `src/tile_mechanics.cpp` (`972` lines): Dual-mode tile helpers, grid snapshots, Converter logic, Wandering Tile movement, and `3x3` Mega Feature merging.
   - `src/deck_menu.cpp` (`1,016` lines): Vertical multi-row Deck Building Menu, native scrollbar/slate rendering, and live bottom badge capture.
   - `src/hooks.cpp` (`924` lines): `YYError_ShowDialog` pre-logger, `12` GML script detours, and CallbackCore pre/post event hooks.
   `build.ps1` was updated to compile all five `.cpp` files together; after removing one duplicated `struct BoardTile` definition in `tile_mechanics.cpp`, `LH_CustomCard.dll` built cleanly (`903,680` bytes), deployed, and passed the automated startup smoke test (`LOOP HERO 1.155 modded (win)`, `Loaded 13 custom card(s)`, `sprites=OK`, `detours=12/12`, `yyErrHook=OK`, `customCards=13`).
2. **Approachable `README.md`**: Rewritten for non-coders with concise overview text, a compact card table covering all `13` example cards (`65..77`), plain install/uninstall steps, a no-code JSON card editing guide, and a brief developer section documenting the modular layout and Zig build.
3. **Session 2 Log**: Recorded here in `docs/temp/LOOP HERO MODDING - SESSION 2.md`.
