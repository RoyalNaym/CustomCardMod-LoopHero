# Notes and Suggested Improvements for `LoopHeroCallbackCore`, `LH_AssetLoader`, and `YYToolkit`

These notes are separate from `CustomCardMod` itself and capture observations encountered naturally while building a custom-card plugin on top of the existing Loop Hero modding stack (`sam-k0`'s `LoopHeroCallbackCore.dll` and `LH_AssetLoader.dll`, alongside `YYToolkit` `2.2.2` and `TinyModInjector`). None of those pre-existing binaries or assets (`LoopHeroCallbackCore.dll`, `LH_AssetLoader.dll`, `Winterland.Pack-2026.10.29(1)`, `MusicMaker.dll`, or `YYToolkit.dll`) were modified during development; `CustomCardMod` only consumes `LoopHeroCallbackCore`'s public exported C interface (`CoreReady`, `API_InstallPrePatch`, and `API_InstallPostPatch`).

Because `sam-k0` expressed openness to ideas, features, or bug findings for future updates, the six points below record practical additions that would meaningfully reduce friction for other plugin authors building content mods on top of the same ecosystem.

***

### 1. Post-Loading `OnGameReady` Callback in `LoopHeroCallbackCore`

Plugins currently have to guess which early `CodePrePatch` event is safe for one-time sprite merging and script detour installation. Initializing too early risks colliding with `o_loading` or `YYToolkit`'s startup hooks, while gating on `o_controller` fails on the title screen and inside camp because `o_controller` only exists during expeditions. Exposing a single built-in post-loading readiness callback (triggered cleanly when `o_menu` or `o_intro_controller` first ticks) would remove that guesswork for every plugin author.

### 2. Shared GML Script Resolution, Detouring, and `RValue` / String Helpers

Every plugin currently needs to reverse-engineer or hardcode raw `Loop Hero.exe` RVAs (`0x0169B6D4` for `YYGMLFuncs`, `0x0114DC80` for `YYCreateString`, and `0x011C7FB0` for `YYError_ShowDialog`). Having `LoopHeroCallbackCore` locate and export version-resilient wrappers, including length-aware 5-byte and 6-byte inline script detouring, safe `RValue` string helpers, and accurate GameMaker Studio 2 constants (`ds_type_list = 2` and `ds_type_grid = 5`), would lower the barrier to writing new content mods and help prevent crashes from uninitialized `RValue` fields.

### 3. Optional `YYError_ShowDialog` Pre-Crash Logging

When a YYC runtime error causes `YYError_ShowDialog` itself to access-fault (`0xC0000005` at `0x015C8115`) while walking `[01B3B514h]`, `YYToolkit` can only report a generic hex crash address with no indication of which GML error fired. Logging the formatted error string inside `YYError_ShowDialog` before the stack walk executes would save mod developers hours of blind debugging.

### 4. Shared Custom-Card Registry, Save-Safe List Trimming, and Deck Menu Scrolling

If two separate custom-card DLLs both append cards at index `65+`, both pad and trim `camp_list`, `card_deck`, `cards_nonexistent`, and `stat_build_card_list`, or both draw independent scrollbars over `o_camp_deck_menu`, their hooks will collide. A lightweight card-registration service inside `LoopHeroCallbackCore` (assigning non-overlapping card IDs, exposing a shared 5-row Deck Building Menu scroll layout including independent Row 4A Special and Row 4B Golden halves, and coordinating `__savegame` trimming) would let multiple third-party card mods coexist cleanly.

### 5. Subimage Appending and Sprite Metadata Docs in `LH_AssetLoader.dll`

Supporting per-frame appending onto `s_card_face`, `s_lands`, `s_lands_build`, `s_lands_glow`, and `s_newroad` (rather than full-sheet replacement or manual `sprite_duplicate` -> `sprite_merge` -> `sprite_assign` batching) would let asset packs and custom-card mods compose without overwriting one another. Documenting a handful of vanilla engine quirks alongside the loader would also save newcomers substantial trial and error:

- `s_lands` uses `25x35` frames with origin `(0, 10)` rather than `(0, 0)`.
- `s_card_rubashka` (`SPR 299`) uses `41x58` frames with origin `(-2, 55)`, anchoring cards near their bottom edge.
- Custom road tiles require `roaddraw = -1` for static `s_lands` rendering, or 6-frame `150x25` strips wired through `__get_tile_normal`, `__get_tile_chebe`, and `__get_tile_glow` in `0 = WE, 1 = NS, 2 = SE, 3 = SW, 4 = NE, 5 = NW` order.
- `o_not_road` (`OBJ 262`) inherits from `o_road` (`OBJ 221`), so querying both with `instance_find` returns every non-road tile twice unless deduplicated.
- `global.HPbonus` is a `1.0`-based percentage multiplier reset inside `___mountlight_check`, while `global.supl_38_bonusHP` provides native flat Max HP inside `___HPmax` without persisting to save files.
- `o_menu` is persistent and continues running `gml_Object_o_menu_Step_0` during expeditions.

### 6. Boot-Focus Troubleshooting Note for `YYToolkit` / `TinyModInjector`

During startup, `YYToolkit` `2.2.2` can occasionally throw a transient fatal dialog (`D3D11Hooker.cpp:96`, `Failed to acquire a dummy swapchain`, error `0x887A0001`) if another window such as Steam or the `YYToolkit Log` console holds foreground focus while Direct3D11 hooks initialize. Mentioning that focus race in installation or troubleshooting documentation would prevent newcomers from mistaking it for a broken mod.
