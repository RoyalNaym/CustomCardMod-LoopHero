# Building from Source

`CustomCardMod` (`LH_CustomCard.dll`, 32-bit x86) builds with either Zig or Visual Studio. Both write to `build\LH_CustomCard.dll`.

**Zig** ([`0.17+`](https://ziglang.org/)):

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

**Visual Studio** (with the **Desktop development with C++** workload, `v145` toolset): open `CustomCardMod.sln` and build **Release | x86**. New `.cpp` files must be added to `CustomCardMod.vcxproj`; `build.ps1` picks them up automatically.

YYToolkit and LoopHeroCallbackCore are MSVC builds, and Zig uses a different C++ standard library. Never pass `std::string`, `std::tuple`, or other standard library types to or from them: use the helpers in `src/gml_bindings.hpp`, or guard the code with `#ifdef _MSC_VER`.

Optional Deck Menu width setting: edit `cards_per_row` (6 to 9) under `[DeckMenu]` in `<Loop Hero>\Assets\naym.loophero.customcard\config.ini`.

***

### Project Layout

- [`CustomCardMod.sln`](../CustomCardMod.sln) / [`CustomCardMod.vcxproj`](../CustomCardMod.vcxproj): MSBuild solution and DLL project.
- [`dllmain.cpp`](../dllmain.cpp): `DllMain`, `PluginEntry`, `PluginUnload`, and LoopHeroCallbackCore patch registration.
- [`PluginSetup.h`](../PluginSetup.h): Plugin name, `Misc::Print` logging helpers, and YYTK `Binds` wrappers.
- [`SDK/`](../SDK/): Vendored YYToolkit plugin SDK sources and headers (GameMaker structures, events, and API exports).
- [`LH/`](../LH/): Shared Loop Hero helper headers (`LHCore.h`, `CallbackCore.h`, `Config.h`, `Filesystem.h`, object/sprite enums, etc.).
- [`src/mod_state.hpp`](../src/mod_state.hpp): Shared types, layout constants, globals, and cross-module declarations.
- [`src/main.cpp`](../src/main.cpp): Main-thread initialization and clean unload cleanup.
- [`src/gml_bindings.hpp`](../src/gml_bindings.hpp): Convenience GameMaker value helpers built on top of the vendored SDK.
- [`src/mod_constants.hpp`](../src/mod_constants.hpp): Loop Hero 1.155 fallback RVAs, sprite IDs, and object IDs.
- [`src/runtime_resolver.hpp`](../src/runtime_resolver.hpp): Runtime pattern scanner and script-table discovery so functions are located dynamically in memory instead of relying on fixed RVAs.
- [`src/sprite_gen.cpp`](../src/sprite_gen.cpp): PNG header reader, RGBA PNG encoder, pure-C++ PNG decoder, and in-memory `*_build` / `*_glow` / `road_land` generator.
- [`src/card_registry.cpp`](../src/card_registry.cpp): Pack discovery, JSON card loading, pair-aware auto-IDs, pack-scoped `config.ini`, deck list syncing, and sprite merging.
- [`src/enemy_registry.cpp`](../src/enemy_registry.cpp): Pack JSON custom enemy loading, auto-inferred frame counts, enemy sprite strips, type-list registration, kill/death list padding, Bestiary frame synthesis, and `___enemy_stats` hook.
- [`src/tile_mechanics.cpp`](../src/tile_mechanics.cpp): Dual landscape/road tile helpers, grid snapshots, `3x3` merging, Converter logic, Wandering Tile movement, coin-flip encounters, battle backdrops, and enemy spawners.
- [`src/deck_menu.cpp`](../src/deck_menu.cpp): Vertically scrolling Deck Building Menu, Card Packs modal, native scrollbar/backdrop rendering, and live bottom counter badge capture.
- [`src/encyclopedia.cpp`](../src/encyclopedia.cpp): Native Camp Encyclopedia / Bestiary integration, large-enemy container drawing, `file_ini_*` text hooks, lore unlock persistence, and save-safe `pedia_lists`/`pedia_seen` stripping.
- [`src/dialogue.cpp`](../src/dialogue.cpp): Custom speaker portraits and talk sounds, JSON dialogue loading, `file_ini_section_exists`/`___dialog_faces` hooks, gameplay triggers, hotkeys, and Encyclopedia dialogue replay.
- [`src/hooks.cpp`](../src/hooks.cpp): Script detours, crash pre-logger, and event pre/post callbacks.
- [`src/json_min.hpp`](../src/json_min.hpp): Zero-dependency UTF-8 JSON parser.
- [`src/detour.hpp`](../src/detour.hpp): 5-byte and 6-byte inline x86 detour helper.

***

### Engineering Session Logs

- [Session 1 Log](temp/LOOP%20HERO%20MODDING%20-%20SESSION%201.md): Initial prototype, road strips, `3x3` Mega Feature, and crash debugging.
- [Session 2 Log](temp/LOOP%20HERO%20MODDING%20-%20SESSION%202.md): JSON card loading, vertical Deck Building Menu, Converter and Wandering mechanics, and modularization.
- [Session 3 Log](temp/LOOP%20HERO%20MODDING%20-%20SESSION%203.md): Automated test harness, all 23 native stats, battle backdrops, custom enemies, art pipeline, paired Deck Menu cards, and playtest fixes.
- [Session 4 Log](temp/LOOP%20HERO%20MODDING%20-%20SESSION%204.md): Self-contained pack architecture, pure-C++ PNG sprite auto-generation, paired card `deck_sum`/`deck_valid` fix, and YYToolkit `D3D11Hooker` WndProc startup gate.
- [Session 5 Log](temp/LOOP%20HERO%20MODDING%20-%20SESSION%205.md): Animated map tiles, resource drops, adjacency transforms, radius auras, battle-joining, named/custom audio, native Encyclopedia/Bestiary integration, `pedia_seen` fix, and native custom dialogues with custom speakers.
- [Session 6 Log](temp/LOOP%20HERO%20MODDING%20-%20SESSION%206.md): Wandering Hut prototype, coin-flip bystander encounter, hover glow and `0xC00000FD` fixes, and native `CARD PACKS` modal.
- [Session 7 Log](temp/LOOP%20HERO%20MODDING%20-%20SESSION%207.md): Roused Hut balance, Hag dialogues and Bestiary entries, large-enemy Bestiary container, pack icons, `example_pack` cleanup, `DevTools` split, and `v1.0` releases.
- [Session 8 Log](temp/LOOP%20HERO%20MODDING%20-%20SESSION%208.md): Unused `crone_attack` cleanup, `sam-k0` PR #1 review and Steam `1.155` autotest, YYTK SDK and Epic `1.154` pattern-scan integration, `Assets\naym.loophero.customcard` migration, and `v1.1` releases.

***

### Related Docs

- [Back to README](../README.md)
- [Pack Authoring Guide (`PACK_GUIDE.md`)](../packs/example_pack/PACK_GUIDE.md)
