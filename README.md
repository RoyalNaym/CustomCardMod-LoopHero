# CustomCardMod (`LH_CustomCard.dll`)

`CustomCardMod` is a custom card and enemy loader for **Loop Hero (`1.155`, Steam Windows)**. Content lives in self-contained pack folders using JSON definitions and PNG artwork, without editing `Loop Hero.exe`, `data.win`, or your save files. Removing the mod or any pack leaves the base game completely untouched.

It also replaces the Deck Building Menu's fixed rows with a full-page vertical scroll menu, so you can keep adding cards without running out of room.

***

### Screenshots

**Deck Building Menu** with monochrome placeholder cards, paired cards (`Landscape 2`), stacked category groups, and vertical scrolling:

![Deck Building Menu with monochrome placeholder cards](docs/screenshots/deck_building_menu.png)

**Expedition Map** showing custom landscape tiles, oriented road tiles, Converter and Converted tiles, the combined `3x3` Mega Feature, and the Roadside Spawner Tile with a `Placeholder Fiend` on the road:

![Expedition map showing custom placeholder tiles](docs/screenshots/expedition_placeholders.png)

***

### Folder Layout

Fixed Deck Menu UI assets live in `ui\`, while all cards, enemies, and sprites live in self-contained folders inside `packs\`:

```text
<Loop Hero>\Assets\CustomCard\
  config.ini                  (pack-scoped deck toggles, cards_per_row, [Packs] overrides)
  ui\                         (fixed Deck Menu UI PNGs: golden_counter, extender_*)
  packs\
    example_pack\             (reference pack demonstrating every supported feature)
      pack.json               (optional metadata: name, author, version, description, enabled)
      PACK_GUIDE.md           (full JSON schema reference and copy-paste recipes)
      cards\*.json
      enemies\*.json
      sprites\*.png
```

When a card or enemy JSON references a sprite filename (like `"spawner_land.png"`), the loader searches `<json_dir>`, then `<pack>\sprites\`, then `<pack>\`. Sharing or uninstalling a content pack is a single folder copy or delete inside `packs\`.

***

### Included Example Pack (`packs\example_pack\`)

All bundled cards and the sample enemy use simple black-and-white placeholder art so you can copy them as references and swap in your own drawings.

| Card | Category | Test Hotkey | What It Does |
| --- | --- | --- | --- |
| **Landscape Tile** | Landscape | `F6` | `+10` max HP, `+1` pure damage, `+2` daily heal; doubled per adjacent River. |
| **Road Tile** | Road | `F7` | Placed on road tiles with 6-direction art. Heals `10` HP on pass-through, slows enemies by `2%`, `+1` XP per kill, heals `2` HP daily beside River or Landscape Tile. |
| **Cluster Tile** | Landscape | `F8` | `+5` max HP each. A `3x3` block merges into **Mega Feature**. |
| **Mega Feature** | Landscape | *(auto)* | Hidden transformed result of 9 Cluster Tiles (`+150` max HP, `+10` pure damage, `+12` daily heal). |
| **Landscape 2..5** | Landscape | *(none)* | Extra placeholder tiles (`+4` max HP) for testing multi-row menu scrolling. **Landscape 2** is paired with **Landscape 3** in a shared Deck Menu slot (`card_double`). |
| **Special Tile 1..2** | Special | *(none)* | Extra placeholder tiles (`+6` max HP) for testing multi-row menu scrolling. |
| **Converter Tile** | Special | `F9` | `+10` max HP. When placed, turns adjacent occupied tiles (landscape and road) into **Converted Tile**. |
| **Converted Tile** | Special | *(auto)* | Hidden accessory tile (`+15` max HP, `+1` pure damage) with both landscape and road art. Does not spread further. |
| **Wandering Tile** | Special | `F10` | Placed on landscape only. `+20` max HP and `+5` daily heal. Moves 1 tile (N/S/E/W) each day onto empty land, occupied land, or road (even during battles), restoring whatever was underneath when it leaves or gets hit by Oblivion. |
| **Spawner Tile** | Roadside | `F11` | Spawns a **Placeholder Fiend** on an adjacent road tile when placed and once per day, and replaces the battle backdrop on adjacent road tiles. |

All card and enemy IDs in `example_pack` are assigned automatically at load time (starting at `65` for cards and `100` for enemies).

***

### Installing & Uninstalling

#### Requirements
- **Loop Hero** (`1.155`, Steam Windows)
- **TinyModInjector** (`dinput8.dll`) and **YYToolkit** (`2.2.2`, `NativeMods\YYToolkit.dll`)
- **LoopHeroCallbackCore** (`autoexec\LoopHeroCallbackCore.dll`, by `sam-k0`)

#### Install
1. Copy `LH_CustomCard.dll` into `<Loop Hero>\autoexec\`.
2. Copy `ui\` into `<Loop Hero>\Assets\CustomCard\ui\`.
3. Copy `packs\example_pack\` into `<Loop Hero>\Assets\CustomCard\packs\example_pack\` (or any other packs you want to load).
4. Launch Loop Hero and keep the game window focused while it starts up.

Your deck toggles and menu width live in `<Loop Hero>\Assets\CustomCard\config.ini`, created automatically on first launch. Toggles are scoped by pack (`[example_pack:LandscapeTile]`). To change how many cards appear per row in the Deck Building Menu, edit `cards_per_row` (6 to 9) under `[DeckMenu]`. To disable a pack without deleting it, set `"enabled": false` in its `pack.json` or add `<pack_folder_name>=0` under `[Packs]` in `config.ini`.

#### Uninstall
Delete `<Loop Hero>\autoexec\LH_CustomCard.dll` and `<Loop Hero>\Assets\CustomCard\`. Your saves and base game files stay clean.

***

### Creating a Pack

For the full field-by-field reference, exact stat units, native enemy types/traits, and copy-paste recipes, see [`packs/example_pack/PACK_GUIDE.md`](packs/example_pack/PACK_GUIDE.md) (also shipped right inside `example_pack` in your Loop Hero folder).

Create a new folder inside `<Loop Hero>\Assets\CustomCard\packs\<your_pack>\` with:
- Optional `pack.json` (`name`, `author`, `version`, `description`, `enabled`).
- `cards\*.json` for your cards.
- `enemies\*.json` for your custom enemies.
- `sprites\*.png` for all PNGs used by that pack.

#### Cards
- **Automatic IDs**: Omit `"id"` and the loader assigns free IDs automatically (including consecutive IDs for `"paired_card_key"` pairs). Explicit `"id"` (`>= 65`) is still supported as an optional override.
- **Automatic derived sprites**: You only need to draw normal PNGs. `LH_CustomCard.dll` automatically generates dimmed cool-grayscale placement sprites (`*_build`), black-and-white hover highlights (`*_glow`), and 25x35 road fallback frames (`road_land` lifted from frame 0 of `road_normal`) in memory at load time. Specifying `build`, `glow`, `road_build`, `road_glow`, `mega_build`, or `mega_glow` in JSON still works as an optional manual override.
  - Card face icon (`face`): `29x29`
  - Landscape tile (`land`): `25x35`
  - Optional road variant (`road_normal`): `150x25` horizontal strip of 6 frames (`WE`, `NS`, `SE`, `SW`, `NE`, `NW`)
  - Optional `3x3` merged monument (`mega_normal`): `225x35` horizontal strip of 9 frames
  - Optional battle backdrop (`battle_backdrop`): `285x24` horizon strip (or taller full-arena PNG), plus optional `battle_backdrop_frames`, `battle_backdrop_fps`, `battle_backdrop_y_offset`, and `"battle_backdrop_adjacent": true` under `effects`
- **Category defaults & readable `placement` / `sound`**: Each category (`road`, `roadside`, `landscape`, `special`, `golden`) defaults to matching placement rules and sounds (`roadside` now defaults properly to roadside placement like Vampire Mansion). When overriding, use readable names such as:
  - `"placement": "roadside"` (or `"road"`, `"landscape"`)
  - `"placement": { "rule": "roadside", "sound": "stone" }` (or top-level `"sound": "stone"`, accepting `"water"`, `"river"`, `"stone"`, `"crystal"`, `"chrono"`, `"rock"`, `"meadow"`, `"grass"`, `"road"`, `"cemetery"`, `"vampire"`, `"building"`)
  - Numeric `swap_place_id` / `sound_card_id` / `backind` remain accepted for advanced overrides.
- **Pack-scoped cross-references**: `enemy_key`, `result_key`, `paired_card_key`, and `neighbor_keys` resolve within the same pack first, falling back to other loaded packs (or explicit `"pack_id:Key"` syntax).
- **Supported JSON effects**:
  - Passive stats: `max_hp`, `max_hp_percent`, `pure_damage`, `daily_heal`, `enemy_slow`, `xp_bonus`, `attack`, `magic_damage`, `damage_to_all`, `defense`, `magic_hp`, `retaliation`, `regen`, `vampirism`, `evasion`, `counter`, `attack_speed`, `crit_chance`, `crit_damage`, `max_skeletons`, `skeleton_level`, `skeleton_quality`, `loot_level`, `river_doubling`
  - Road triggers: `pass_heal`, `daily_adjacent_heal` (`amount`, `neighbor_ids`, `neighbor_keys`)
  - Deck Menu pairing: top-level `"paired_card_key"` (or `"paired_card_id"`) to tuck a second same-category card behind the primary card in one shared Deck Menu slot (like Rock + Mountain). Both cards toggle together and stay in sync in `config.ini`, and paired cards in the rightmost column automatically slide left on hover so they stay inside the scroll viewport.
  - Special mechanics: `cluster_3x3` (`result_key`), `on_place_convert_adjacent` (`result_key`, `include_diagonals`, `include_road`, `occupied_only`), `wander_daily` (`include_diagonals`, `allow_road`, `allow_empty`, `allow_occupied`, `restore_on_leave`, `restore_on_oblivion`), `spawn_enemy` (`enemy_key` or `enemy_id`, `interval_days`, `chance`, `max_per_tile`, `spawn_on_place`, `on_adjacent_road`)

#### Custom Enemies
Every custom enemy is a `.json` file inside your pack's `enemies\` folder. Omit `"id"` for automatic assignment (or set `"id" >= 100`).

- **Sprites & automatic frame counts**: Place PNGs in your pack's `sprites\` folder. Frame counts (`*_frames`) are optional and inferred automatically from PNG width (`width / 13` for `map_icon`, `width / 60` for battle strips).
  - `map_icon`: `26x13` horizontal strip of 2 frames (`13x13` each, origin `(6, 6)`, `4` FPS)
  - Battle animations (`60x38` per frame, origin `(0, 0)`, facing left toward the Hero, `10` FPS, feet aligned to bottom row `y = 37`):
    - `idle`: `60x38` (`1` frame, required)
    - `charge`: `60x38` (`1` frame, optional; falls back to `idle`)
    - `attack`: `240x38` (`4` frames, required)
    - `hurt`: `240x38` (`4` frames, optional; falls back to `idle`)
    - `death`: `300x38` (`5` frames, required)
- **Supported JSON sections**:
  - `types`: array of native type tags (`living`, `undead`, `vampire`, `swarm`, `tree`, `liquid`, `thing`, `artificial`, `cosmic`, `magicdamage`, `soul`)
  - `stats`: `hp`, `damage`, `defense`, `attack_speed`, `evasion`, `regen`, `magic_hp`, `counter`, `crit_chance`, `crit_damage`, `vamp_heal_percent`, `xp` (automatically scaled by loop, chapter difficulty, desert, oasis, and quest flags)
  - `loot`: `item_chance`, `min_items`, `max_items`, `bonus_level`, `tier`
  - `traits`: optional boolean native combat flags (`thorny`, `thickhide`, `poisonous`, `truestrike`, `dmgalldodge`, `battlemaster`, `lone_wolf`, `ambush`, `corrosive_hit`, `cold_touch`, `nocorpse`, `badcorpse`, `bony`, `reckless`, `chaotic`, `fatalist`, `impenetrable`, `coward`, `antimag`)
- **Spawning**: Attach `"spawn_enemy"` to any card JSON `"effects"` block with `enemy_key` (custom enemy) or `enemy_id` (vanilla `0..58`).
- **Save & Bestiary safety**: `stat_kill_list` and `stat_death_enemy_list` are padded in memory for custom enemy IDs and trimmed back to their vanilla lengths before every save, so save files stay strictly vanilla.

***

### For Developers

Compiling from source requires Visual Studio with the **Desktop development with C++** workload (MSBuild / `v145` toolset locally, or the `v143` override used by CI).

```powershell
# Build CustomCardMod\build\LH_CustomCard.dll (Release x86) via MSBuild
powershell -ExecutionPolicy Bypass -File build.ps1

# Build, deploy, and run the save-safe automated in-game test suite
powershell -ExecutionPolicy Bypass -File run_autotest.ps1 -Suite full -TimeoutSeconds 150
```

The project can also be opened and built directly from `CustomCardMod.sln` (target **Release | x86**).

#### Project Layout
- [`CustomCardMod.sln`](CustomCardMod.sln) / [`CustomCardMod.vcxproj`](CustomCardMod.vcxproj): MSBuild solution and DLL project.
- [`dllmain.cpp`](dllmain.cpp): `DllMain`, `PluginEntry`, `PluginUnload`, and LoopHeroCallbackCore patch registration.
- [`PluginSetup.h`](PluginSetup.h): Plugin name, `Misc::Print` logging helpers, and YYTK `Binds` wrappers.
- [`SDK/`](SDK/): Vendored YYToolkit plugin SDK sources and headers (GameMaker structures, events, and API exports).
- [`LH/`](LH/): Shared Loop Hero helper headers (`LHCore.h`, `CallbackCore.h`, `Config.h`, `Filesystem.h`, object/sprite enums, etc.).
- [`src/mod_state.hpp`](src/mod_state.hpp): Shared types, layout constants, globals, and cross-module declarations.
- [`src/main.cpp`](src/main.cpp): Main-thread initialization and clean unload cleanup.
- [`src/gml_bindings.hpp`](src/gml_bindings.hpp): Convenience GameMaker value helpers built on top of the vendored SDK.
- [`src/mod_constants.hpp`](src/mod_constants.hpp): Loop Hero 1.155 fallback RVAs, sprite IDs, and object IDs.
- [`src/runtime_resolver.hpp`](src/runtime_resolver.hpp): Runtime pattern scanner and script-table discovery so functions are located dynamically in memory instead of relying on fixed RVAs.
- [`src/sprite_gen.cpp`](src/sprite_gen.cpp): PNG header reader, RGBA PNG encoder, pure-C++ PNG decoder, and in-memory `*_build` / `*_glow` / `road_land` generator.
- [`src/card_registry.cpp`](src/card_registry.cpp): Pack discovery, JSON card loading, pair-aware auto-IDs, pack-scoped `config.ini`, deck list syncing, and sprite merging.
- [`src/enemy_registry.cpp`](src/enemy_registry.cpp): Pack JSON custom enemy loading, auto-inferred frame counts, enemy sprite strips, type-list registration, kill/death list padding, and `___enemy_stats` hook.
- [`src/tile_mechanics.cpp`](src/tile_mechanics.cpp): Dual landscape/road tile helpers, grid snapshots, `3x3` merging, Converter logic, Wandering Tile movement, battle backdrops, and enemy spawners.
- [`src/deck_menu.cpp`](src/deck_menu.cpp): Vertically scrolling Deck Building Menu, native scrollbar/backdrop rendering, and live bottom counter badge capture.
- [`src/hooks.cpp`](src/hooks.cpp): Script detours, crash pre-logger, and event pre/post callbacks.
- [`src/autotest.cpp`](src/autotest.cpp): Save-safe autonomous in-game test suite and screenshot harness.
- [`src/json_min.hpp`](src/json_min.hpp): Zero-dependency UTF-8 JSON parser.
- [`src/detour.hpp`](src/detour.hpp): 5-byte and 6-byte inline x86 detour helper.

#### Engineering Session Logs
- [Session 1 Log](docs/temp/LOOP%20HERO%20MODDING%20-%20SESSION%201.md): Initial prototype, road strips, `3x3` Mega Feature, and crash debugging.
- [Session 2 Log](docs/temp/LOOP%20HERO%20MODDING%20-%20SESSION%202.md): JSON card loading, vertical Deck Building Menu, Converter and Wandering mechanics, and modularization.
- [Session 3 Log](docs/temp/LOOP%20HERO%20MODDING%20-%20SESSION%203.md): Automated test harness, all 23 native stats, battle backdrops, custom enemies, art pipeline, paired Deck Menu cards, and playtest fixes.

***

### Credits

`CustomCardMod` relies on third-party modding tools that are not part of this repository: **YYToolkit**, **TinyModInjector**, and **`sam-k0`**'s **LoopHeroCallbackCore**.
