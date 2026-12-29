# CustomCardMod Pack Authoring Guide

Hi there! This guide is meant to act as a complete reference for how to make working cards, enemies, and sprites.

## 1. Quick Start

So, first things first: you do not need to write any C++ or run any helper scripts to build a pack.

1. Copy the `example_pack` folder inside `<Loop Hero>\Assets\naym.loophero.customcard\packs\`.
2. Rename the copy to your own pack folder name (for example, `my_cool_pack`).
3. Edit `pack.json` with your pack's name, author, version, and description.
4. Remove the example JSONs and PNGs you do not need, then add your own under `cards\`, `enemies\`, and `sprites\`.
5. Launch Loop Hero (keep the game window focused during startup) and test your cards in the Deck Building Menu or in an expedition using optional `"hotkey"` bindings (for example, `"F6"`).

To enable or disable a pack without deleting it, click the **PACKS** button in the top-right corner of the Deck Building Menu, toggle the pack, and click **APPLY** (this saves under `[Packs]` in `<Loop Hero>\Assets\naym.loophero.customcard\config.ini` and closes Loop Hero so you can restart to apply the changes), or set `"enabled": false` in its `pack.json`.

To uninstall a pack, you can simply delete its folder inside `packs\`. Your vanilla save files do remain untouched, don't you worry.

## 2. Folder Layout and Sprite Lookup

```text
<Loop Hero>\Assets\naym.loophero.customcard\
  config.ini                  (pack-scoped deck toggles, cards_per_row, [Packs] overrides)
  ui\                         (fixed Deck Menu UI PNGs; leave these alone)
  packs\
    my_pack\
      pack.json               (optional pack manifest)
      PACK_GUIDE.md           (optional documentation)
      cards\
        01_my_card.json
      enemies\
        01_my_enemy.json
      sprites\
        my_card_face.png
        my_card_land.png
        ...
```

When a card or enemy JSON references a sprite filename such as `"my_card_land.png"`, the loader checks in this order:
1. `<json_dir>\my_card_land.png` (next to the JSON file itself)
2. `<pack>\sprites\my_card_land.png`
3. `<pack>\my_card_land.png`

Files inside `cards\` and `enemies\` are loaded in alphabetical order. Using numeric prefixes (`01_`, `02_`, ...) keeps auto-assigned IDs and reading order predictable.

`LH_CustomCard.dll` automatically generates dimmed cool-grayscale placement previews (`*_build`), black-ink and white hover highlights (`*_glow`), and `25x35` fallback frames lifted from frame 0 of `road_normal` (`road_land`) in memory at load time, to mirror the game's own stilistic conventions. You only need to draw normal PNGs.

## 3. `pack.json` Reference

`pack.json` is, of course, optional. If omitted, the folder name is used as the pack's display name and it loads enabled.

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `name` | string | folder name | Display name shown in `custom_card.log`. |
| `author` | string | `""` | Pack author name. |
| `version` | string | `""` | Version string (for example `"1.0"`). |
| `description` | string | `""` | Short summary of what the pack adds. |
| `icon` | string | `""` | Optional PNG filename (custom `31x31`, or any existing `29x29` card face sprite in the pack, drawn 1:1 inside a `31x31` frame) displayed next to the pack in the Deck Building Menu's **PACKS** toggle modal. Uses the same lookup rules as card sprites. |
| `enabled` | bool | `true` | Set to `false` to skip loading this pack. Can be overridden under `[Packs]` in `config.ini` or via the **PACKS** menu. |

```json
{
    "name": "My Cool Pack",
    "author": "Your Name",
    "version": "1.0",
    "description": "Adds two landscape tiles and a custom cool enemy.",
    "icon": "my_pack_icon.png",
    "enabled": true
}
```

## 4. Card JSON Reference

Each card is a single `.json` file inside `packs\<your_pack>\cards\`.

### Top-Level Fields

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `key` | string | filename stem | Unique identifier within your pack (used for cross-references and `config.ini` section `<pack>:<key>`). |
| `id` | int | auto | Optional explicit card ID (`>= 65`). Omit this to avoid collisions with other packs. |
| `category` | string | `"landscape"` | One of `"road"`, `"roadside"`, `"landscape"`, `"special"`, or `"golden"`. |
| `deck_weight` | int | `0` | Relative draw weight in the expedition card bag. Use `0` for cards that should not be drawn normally. |
| `transformed_only` | bool | `false` | If `true`, hides the card from the Deck Building Menu and deck bag (used for merged or converted results). |
| `hotkey` | string | none | Optional debug key (`"F1"`..`"F12"`, single letter `"a"`..`"z"`, or digit `"0"`..`"9"`) to spawn the card directly into your hand during an expedition. |
| `name` | string | `key` | Display name shown in tooltips and the Deck Menu. |
| `flavor` | string | `""` | Flavor text paragraph in the card tooltip. |
| `effects_text` | array or string | `""` | Bullet lines shown in the card tooltip. Arrays are joined with `#` (Loop Hero's line break). |
| `paired_card_key` | string | `""` | Optional second same-category card tucked behind this card in one shared Deck Menu slot (like Rock + Mountain). Auto-IDs keep paired cards consecutive automatically. |
| `paired_card_id` | int | none | Optional numeric alternative to `paired_card_key`. Requires `secondary.id == primary.id + 1`. |
| `sound` | string or int | category default | Convenience alias for placement sound. |
| `placement` | string or object | category default | Placement rule and sound overrides (see below). |
| `sprites` | object | `{}` | Sprite filenames and backdrop options. |
| `effects` | object | `{}` | Passive stats and special mechanics. |

### Category Defaults

| `category` | Default Placement Rule | Default Sound | Vanilla `backind` |
| --- | --- | --- | --- |
| `"road"` | `"road"` (`swap_place_id = 1`, `o_road`) | `"stone"` (`33`) | `1` |
| `"roadside"` | `"roadside"` (`swap_place_id = 5`, `o_not_road`) | `"stone"` (`33`) | `2` |
| `"landscape"` | `"landscape"` (`swap_place_id = 47`, `o_not_road`) | `"water"` (`18`) | `3` |
| `"special"` | `"landscape"` (`swap_place_id = 47`, `o_not_road`) | `"water"` (`18`) | `3` |
| `"golden"` | `"landscape"` (`swap_place_id = 47`, `o_not_road`) | `"water"` (`18`) | `4` |

### `placement` and `sound`

Most cards don't actually need a `placement` block at all. When you want to override defaults, you can use readable shorthand:

- String shorthand: `"placement": "roadside"` (accepts `"road"`, `"roadside"`, `"adjacent_road"`, `"landscape"`, `"any"`, or `"not_road"`).
- Object form: `"placement": { "rule": "roadside", "sound": "stone" }`.
- Named `sound` values:
  - `"water"` or `"river"` (`18`)
  - `"stone"`, `"crystal"`, or `"chrono"` (`33`)
  - `"rock"` (`10`)
  - `"meadow"` or `"grass"` (`47`)
  - `"road"` or `"cemetery"` (`1`)
  - `"vampire"` or `"building"` (`5`)
- Custom audio & vanilla sound assets: any string ending in `.ogg` loads from `<pack>\sounds\` (via `audio_create_stream`), and any string starting with `snd_` resolves a vanilla Loop Hero sound asset (via `asset_get_index`), automatically scaled by `volume_all * volume_eff`.
- Advanced numeric overrides are also supported inside the `placement` object: `backind`, `swap_place_id`, `place_object` (`"road"`, `"not_road"`, or object ID), and `sound_card_id`.

### `sprites`

| Key | Required Size | Preview | Notes |
| --- | --- | --- | --- |
| `face` | `29x29` | ![face](sprites/spawner_card_face.png) | Card icon in the Deck Building Menu and hand. |
| `land` | `25x35` (or `25*N x 35` strip) | ![land](sprites/spawner_land.png) | Map tile sprite. Bottom `25x25` (`y = 10..34`) is the grid footprint; `y = 0..9` is vertical overhang. Horizontal strips wider than `25` px (multiples of `25x35`) animate automatically on the map. Optional for pure road cards (frame 0 of `road_normal` is lifted automatically) and unused by `3x3` mega results. |
| `land_frames` | int (default auto) | - | Optional explicit frame count for an animated `land` strip (auto-inferred from `width / 25`). |
| `land_fps` | number (default `4.0`) | - | Playback speed in FPS for animated `land` strips. |
| `land_anim_on_wander` | bool (default `false`) | - | When `true` on a `wander_daily` card, holds the current frame while stationary and advances 1 frame per wander step (`0 -> 1 -> ... -> N-1 -> 0`), persisted per tile in `wanderer_state.json`. |
| `road_normal` | `150x25` | ![road_normal](sprites/road_tile_6frames.png) | Optional 6-frame horizontal strip of `25x25` tiles in exact order: `0: W-E`, `1: N-S`, `2: S-E`, `3: S-W`, `4: N-E`, `5: N-W`. Used on road cards and dual-mode tiles (Converted / Wandering). |
| `mega_normal` | `225x35` | ![mega_normal](sprites/mega_feature_9frames.png) | Optional 9-frame horizontal strip of `25x35` tiles for a `3x3` merged monument (row-major `0..8`, top-left to bottom-right). Only frames `0..2` use the `y = 0..9` overhang. |
| `battle_backdrop` | `285x24` (or taller) | ![battle_backdrop](sprites/spawner_battle_backdrop.png) | Optional custom battle arena horizon strip (can be taller than `24` px). |
| `battle_backdrop_frames` | int (default `1`) | - | Frame count if `battle_backdrop` is an animated horizontal strip. |
| `battle_backdrop_fps` | number (default `4.0`) | - | Playback speed in FPS for animated battle backdrops. |
| `battle_backdrop_y_offset` | number (default `0.0`) | - | Vertical draw offset in pixels inside the battle window. |
| `build`, `glow`, `road_build`, `road_glow`, `mega_build`, `mega_glow` | matches source | - | Optional manual overrides. Omit these to let the DLL generate them automatically. |

### `effects` (Exact Units)

Pay attention to percentage units: three fields take decimal fractions (`0.10` = `10%`), while six fields take whole-number percentages (`10` = `10%`) to match Loop Hero's internal globals.

#### Decimal Fractions (`0.10` = `10%`)
| Key | Effect |
| --- | --- |
| `max_hp_percent` | Percentage bonus to Max HP (`global.HPbonus`). |
| `enemy_slow` | Reduces enemy attack speed multiplier (`global.ATTSPDfoe_oasis`, floored at `0.25`). |
| `attack_speed` | Hero attack speed bonus (`global.ATTSPDbonus`). |

#### Whole-Number Percentages (`10` = `10%`)
| Key | Effect |
| --- | --- |
| `vampirism` | Vampirism (`global.ITM_VAMP`). |
| `evasion` | Evasion (`global.ITEM_EVADE`). |
| `counter` | Counter chance (`global.ITEM_COUNTER`). |
| `crit_chance` | Critical hit chance (`global.ITM_CRITCHAN`). |
| `crit_damage` | Critical hit damage (`global.ITM_CRITPERC`). |
| `skeleton_quality` | Skeleton quality (`global.ITM_SKELPROF`). |

#### Flat Values
| Key | Effect |
| --- | --- |
| `max_hp` | Flat Max HP (`global.supl_38_bonusHP`). |
| `pure_damage` | Pure damage (`global.ATTmagbonus`). |
| `daily_heal` | Daily HP recovery (`global.meadow_heal`). |
| `xp_bonus` | Extra XP per defeated enemy (`global.XPbonus`). |
| `attack` | Flat attack damage (`global.ITM_ATT`). |
| `magic_damage` | Magic damage (`global.ITM_DMG`). |
| `damage_to_all` | Damage to all enemies (`global.ITEM_DMGALL`). |
| `defense` | Defense (`global.ITM_DEF`). |
| `magic_hp` | Magic HP shield (`global.ITM_HPmag`). |
| `retaliation` | Retaliation damage (`global.ITM_RETURNDMG`). |
| `regen` | HP regen per second (`global.ITEM_REGEN`). |
| `max_skeletons` | Max skeletons (`global.ITM_SKELMAX`). |
| `skeleton_level` | Skeleton level bonus (`global.ITM_SKELPOWER`). |
| `loot_level` | Item/loot level bonus (`global.ITM_LVLPLUS`). |

#### Flags and Special Triggers
- `river_doubling` (bool): Doubles this tile's passive stats for each orthogonally adjacent River (vanilla card ID `18`).
- `battle_backdrop_adjacent` (bool): Applies this tile's `battle_backdrop` to fights on orthogonally adjacent road tiles.
- `pass_heal` (number): Heals the Hero by this amount when stepping onto the road tile.
- `daily_adjacent_heal` (object): Heals the Hero once per day for each matching orthogonal neighbor.
  - `amount` (number): HP healed per matching neighbor.
  - `neighbor_ids` (int array): Vanilla card IDs (for example `[18]` for River).
  - `neighbor_keys` (string array): Custom card keys (for example `["LandscapeTile"]`).
- `cluster_3x3` (object): Turns a complete `3x3` block of this card into another card.
  - `result_key` (string) or `result_id` (int).
- `on_place_convert_adjacent` (object): Converts neighboring tiles when placed.
  - `result_key` (string) or `result_id` (int).
  - `include_diagonals` (bool, default `false`).
  - `include_road` (bool, default `true`).
  - `occupied_only` (bool, default `true`).
- `wander_daily` (object): Moves this tile 1 step each day.
  - `include_diagonals` (bool, default `false`).
  - `allow_road` (bool, default `true`).
  - `allow_empty` (bool, default `true`).
  - `allow_occupied` (bool, default `true`).
  - `restore_on_leave` (bool, default `true`).
  - `restore_on_oblivion` (bool, default `true`).
- `wander_occupant` (object): Tethers a single custom enemy to a `wander_daily` tile. When ready and on a road tile, its map token appears and moves with the tile; while off-road it stays tucked inside.
  - `enemy_key` (string): Custom enemy key to tether.
  - `replenish_days` (int, default `4`): Days to replenish after a Tails coin-flip victory.
  - `ready_on_place` (bool, default `true`): Whether the occupant starts ready upon placement.
- `spawn_enemy` (object): Spawns a custom or vanilla enemy on a road tile.
  - `enemy_key` (string): Custom enemy key (same pack preferred, or `"other_pack:EnemyKey"`).
  - `enemy_id` (int): Vanilla enemy ID (`0..58`) or explicit custom enemy ID.
  - `interval_days` (int, default `1`): Days between spawn checks.
  - `chance` (number, default `1.0`): Spawn probability per check (`0.0` to `1.0`).
  - `max_per_tile` (int, default `4`, clamped `1..4`): Max enemies allowed on the target road tile.
  - `spawn_on_place` (bool, default `false`): Also trigger once immediately on placement.
  - `on_adjacent_road` (bool, default `false`): Set `true` for roadside or landscape tiles so spawns land on a neighboring road tile.
- `loop_heal` (number): Heals the Hero by this amount whenever a loop is completed (Campfire heal trigger).
- `resource_drop` (object) / `resource_drops` (array of objects): Grants vanilla camp resources through Loop Hero's native `___resource_get` animation.
  - `trigger` (string, default `"on_place"`): One of `"on_place"`, `"daily"`, `"on_pass"`, `"on_loop"`, or `"on_transform"`.
  - `resource` (string or int `0..23`): Named resource (see table below) or random pool (`"simple"`, `"rare"`, `"chunk"`). Numeric `resource_id` is also accepted.
  - `amount` (int, default `1`): Quantity to grant.
  - `chance` (number, default `1.0`): Drop probability (`0.0` to `1.0`).
  - `interval_days` (int, default `1`): For `"daily"` drops, days between grants per tile.
- `adjacency_transform` (object or array of objects): Transforms this tile and/or matching neighboring tiles whenever adjacent conditions are met after any card placement.
  - `neighbor_ids` (int array) / `neighbor_keys` (string array): Matching vanilla IDs or custom card keys.
  - `any_occupied` (bool, default `false`): If `true`, matches any occupied non-boss neighbor tile.
  - `min_neighbors` (int, default `1`): Minimum matching neighbors required.
  - `include_diagonals` (bool, default `false`): Check 8 neighbors instead of 4 orthogonal neighbors.
  - `result_key` (string) / `result_id` (int): Target card to turn **this** tile into.
  - `neighbor_result_key` (string) / `neighbor_result_id` (int): Target card to turn matching neighbor(s) into.
  - `transform_all_matching_neighbors` (bool, default `false`): Transform every matching neighbor instead of only the first.
  - `resource_drop` (object): Optional resource drop fired when the transformation triggers.
  - `sound` (string or int): Optional placement/transform sound alias.
- `radius_aura` (object): Projects a dynamic, save-safe aura over nearby road tiles (with translucent hover/placement highlight).
  - `radius` (int, default `1`): Tile radius around this tile.
  - `square` (bool, default `true`): `true` for square/Chebyshev radius, `false` for diamond/Manhattan radius.
  - `spawn_cap_reduction` (int, default `0`, clamped `0..4`): Lantern-style reduction to max enemies per road tile in radius.
  - `hero_move_speed` (number): Beacon-style movement speed bonus on `o_hero.spd_bonus` while the Hero stands in radius.
  - `hero_attack_speed` (number, fractional `0.20` = `+20%`), `hero_defense`, `hero_attack`, `hero_magic_damage`, `hero_evasion`, `hero_crit_chance`, `hero_vampirism`, `hero_regen`: Hero stat bonuses active while in radius.
  - `enemy_attack_speed` (number, fractional delta), `enemy_damage_mult` (number, default `1.0`), `enemy_hp_mult` (number, default `1.0`), `enemy_defense_bonus` (number): Modifiers applied to both vanilla and custom enemies fighting on in-radius road tiles.
  - `aura_color` (hex string, e.g. `"#55AAFF"`): Highlight tint for road tiles inside radius on hover or card hold.
- `join_adjacent_battle` (object): Summons an enemy into any fight starting on a road tile inside radius (up to Loop Hero's 5 melee slots).
  - `radius` (int, default `1`), `square` (bool, default `true`).
  - `enemy_key` (string, custom enemy) or `enemy_id` (int, vanilla `0..58` or custom).
  - `chance` (number, default `1.0`), `max_joins` (int, default `1`, clamped `1..4`).

#### Vanilla Resource IDs and Names (`0..23`)

| ID | Name / Accepted Aliases | ID | Name / Accepted Aliases |
| --- | --- | --- | --- |
| `0` | `stable_branches` (`branches`, `wood_fragment`) | `12` | `noticeable_change` (`change`) |
| `1` | `stable_wood` (`wood`) | `13` | `metamorphosis` |
| `2` | `preserved_pebbles` (`pebbles`, `rock_fragment`) | `14` | `pitiful_remains` (`remains`) |
| `3` | `preserved_rock` (`rock`, `stone`) | `15` | `orb_of_afterlife` (`afterlife`) |
| `4` | `scrap_metal` (`scrap`, `metal_fragment`) | `16` | `time_shard` (`shard`) |
| `5` | `stable_metal` (`metal`) | `17` | `astral_orb` (`astral`) |
| `6` | `ration` (`food_fragment`) | `18` | `craft_fragment` (`craft`) |
| `7` | `food_supply` (`food`) | `19` | `orb_of_crafts` (`crafts`) |
| `8` | `orb_of_expansion` (`expansion`) | `20` | `living_fiber` (`fiber`) |
| `9` | `orb_of_immortality` (`immortality`) | `21` | `orb_of_evolution` (`evolution`) |
| `10` | `memory_fragment` (`memory`) | `22` | `shapeless_mass` (`mass`) |
| `11` | `book_of_memories` (`book`) | `23` | `orb_of_unity` (`unity`) |

### Cross-Pack Key References

Anywhere a card accepts `result_key`, `paired_card_key`, `neighbor_keys`, or `enemy_key`:
- Plain `"MyKey"` searches the same pack first, then falls back to other loaded packs.
- Explicit `"other_pack:MyKey"` targets a specific pack by its folder name.

## 5. Enemy JSON Reference

Each custom enemy is a single `.json` file inside `packs\<your_pack>\enemies\`.

### Top-Level Fields

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `key` | string | filename stem | Unique enemy identifier referenced by `spawn_enemy.enemy_key`. |
| `id` | int | auto | Optional explicit enemy ID (`>= 100`). Omit to avoid collisions with other packs. |
| `name` | string | `key` | Name displayed in battle tooltips. |
| `types` | string array | `[]` | Native enemy type tags (see below). |
| `stats` | object | defaults below | Base stats before Loop Hero's loop, chapter, desert, oasis, and quest scaling. |
| `loot` | object | defaults below | Item drop configuration. |
| `traits` | array | `[]` | Optional native combat flags: plain strings (`"thorny"`) or chapter-gated objects (`{ "trait": "impenetrable", "min_chapter": 2 }`, `1..4` against `global.difficulty + 1`). |
| `sprites` | object | `{}` | PNG filenames (frame counts are inferred automatically from image width). |
| `sounds` | object | `{}` | Optional `"appear"`, `"attack"`, `"attack_alt"`, `"hurt"`, and `"death"` audio references (`.ogg` in `<pack>\sounds\` or vanilla `snd_*` asset name). |
| `description` | string | `""` | Base Bestiary `DESCRIPTION` text for enemies (falls back to first `lore` entry if omitted). |
| `lore` | string or string[] | `[]` | Optional Encyclopedia / Bestiary unlockable lore articles (`#` inserts a newline, `^` marks native paragraph style). |
| `encyclopedia_section` | string | `"common"` | Enemy Bestiary section: `"common"`, `"boss"`, or `"secret_boss"`. |
| `encyclopedia_initial_articles` | int | `0` | How many `lore` articles start unlocked before using the native unlock button (`0..lore.size()`). |
| `encyclopedia_unlocked` | bool | `true` | If `false`, unlocks only after defeating at least one instance (`stat_kill_list[id] > 0`). |
| `encyclopedia_unlock_on_encounter` | bool | `false` | If `true`, unlocks the Bestiary entry upon encountering the enemy (useful for untargetable bystanders). |
| `encyclopedia_hidden` | bool | `false` | If `true`, omits the enemy from the Bestiary grid. |
| `bystander` | bool | `false` | If `true`, keeps the enemy in the untargetable 3rd/range row with `spd = 0` and `turn = 0` so it never attacks. |
| `center_when_solo` | bool | `false` | If `true`, centers a solo coin-flip Heads enemy vertically across from the Hero in the arena. |
| `coin_flip_encounter` | object | none | Optional branching encounter triggered when entering battle against this enemy: `heads_chance`, `first_heads_dialogue`, `first_tails_dialogue`, `repeat_heads_dialogue`, `repeat_tails_dialogue`, `after_first_dialogue`, `skip_repeat_dialogue` (`false`), `bystander_hoist_sprite`, `bystander_heads_sprite`, `bystander_tails_sprite`, `flip_idle_frames` (`24`), `flip_hoist_frames` (`30`), `flip_reveal_frames` (`24`), `heads_enemy_key`, `heads_destroy_tile_card_key`, `tails_enemy_id` (`7`), `tails_count` (`3`), `tails_alt_enemy_id` (`22`), `tails_alt_chance` (`0.12`), `tails_alt_chance_ch4` (optional Chapter 4 override). |
| `custom_skill` | string or object | none | Optional custom skill entry shown in battle hover tooltips and Bestiary `Abilities And Notes` (`"^Title^#Description"` or `{ "text": "...", "min_chapter": 1 }`). |
| `encyclopedia_icon` | string | auto | Optional custom `39x29` Bestiary icon PNG (also accepted inside `sprites`, drawn facing right). If omitted, uses a horizontally flipped 1:1 crop of `idle` frame 0 (with edge flood-fill black BG removal) so it faces right like vanilla monsters. |

### Native `types`

`"living"`, `"undead"`, `"vampire"`, `"swarm"`, `"tree"` (alias `"plant"`), `"liquid"`, `"thing"` (alias `"object"`), `"artificial"`, `"cosmic"`, `"magicdamage"` (alias `"mage"`), `"soul"`.

### `stats` Defaults

| Field | Default | Notes |
| --- | --- | --- |
| `hp` | `13.0` | Scaled by loop, difficulty, desert, and quest flags. |
| `damage` | `3.0` | Scaled by loop, difficulty, and quest flags. |
| `defense` | `0.0` | Scaled by loop and difficulty. |
| `attack_speed` | `0.6` | Scaled by Oasis multiplier. |
| `evasion` | `0.0` | Evasion chance. |
| `regen` | `0.0` | Scaled by loop and difficulty. |
| `magic_hp` | `0.0` | Scaled by loop and difficulty. |
| `counter` | `0.0` | Counter chance. |
| `crit_chance` | `0.0` | Base critical hit chance (`0.0..1.0` fraction or `0..100` percentage). |
| `crit_damage` | `2.0` | Critical hit damage multiplier (e.g. `1.5` or `150` for 150%; `<= 0` defaults to vanilla `2.0`). |
| `crit_gain_per_hit` | `0.0` | Optional crit chance gained per hit taken (`0.0..1.0` fraction or `0..100` percentage; resets on a crit swing, like Flesh Golem's Heavy Hitter). |
| `crit_splash_ratio` | `0.0` | Optional fraction (`0.30` or `30`) of full crit damage splashed to all other units on the hero's side. |
| `crit_splash_on_evade` | `true` | If `true`, crit splash still targets the rest of the hero's side when the primary target evades. |
| `vamp_heal_percent` | `0.0` | Vampiric heal percentage on hit. |
| `xp` | `10.0` | Scaled by `1 + 0.1 * (loop - 1)`. |

### `loot` Defaults

| Field | Default | Description |
| --- | --- | --- |
| `item_chance` | `35.0` | Percent chance to drop loot. |
| `min_items` | `1` | Minimum number of items dropped. |
| `max_items` | `2` | Maximum number of items dropped. |
| `bonus_level` | `0` | Bonus added to dropped item level. |
| `tier` | `1` | Loot tier (`>= 1`). |

### Supported `traits`

`"thorny"`, `"thickhide"`, `"poisonous"`, `"truestrike"`, `"dmgalldodge"`, `"battlemaster"`, `"lone_wolf"`, `"ambush"`, `"corrosive_hit"`, `"cold_touch"`, `"nocorpse"`, `"badcorpse"` (alias `"corpse_bad"`), `"bony"`, `"reckless"`, `"chaotic"`, `"fatalist"`, `"impenetrable"`, `"coward"`, `"antimag"`, `"deathrow"`.

Trait entries can be plain strings or objects with optional `"min_chapter"` (`1..4`), `"value"` (for `thickhide`, `bony`, or `impenetrable` incoming damage multiplier), or `"reduction"` (e.g. `{ "trait": "impenetrable", "min_chapter": 3, "reduction": 0.20 }` for 20% idle damage reduction without affecting vanilla enemies).

Custom dialogues also support `"also_unlock_dialogues": ["other_key"]` to mutually unlock paired/branching Bestiary dialogue entries as soon as either one is seen.

### Enemy `sprites`

All battle frames are `60x38`, face **left** toward the Hero, have their feet aligned to row `y = 37`, and play at `10` FPS. Map icon frames are `13x13`, centered at `(6, 6)`, and play at `4` FPS.

Frame counts are inferred automatically (`width / 13` for `map_icon`, `width / 60` for battle strips). Optional `*_frames` fields still exist if you ever want to override them manually.

| Key | Required | Typical Size | Preview | Notes |
| --- | --- | --- | --- | --- |
| `map_icon` | Yes | `26x13` | ![map_icon](sprites/enemy_placeholder_map.png) | 2 frames of `13x13` (origin `6, 6`, `4` FPS). |
| `idle` | Yes | `60x38` | ![idle](sprites/enemy_placeholder_idle.png) | 1 frame (origin `0, 0`, `10` FPS). |
| `appear` | No | `180x38` | - | Optional entrance strip (`appear_frames`). Set `appear_drop_px` (`> 0`) for a gravity drop-from-above entrance using `appear_fall_ticks` (`16`) and `appear_land_ticks` (`10`), playing `sounds.appear` on impact. |
| `charge` | No | `60x38` | ![charge](sprites/enemy_placeholder_charge.png) | 1 frame wind-up pose; falls back to `idle`. |
| `attack` | Yes | `240x38` | ![attack](sprites/enemy_placeholder_attack.png) | 4 frames of `60x38`. |
| `attack_alt` | No | `240x38` | - | Optional secondary attack strip paired with `attack_alt_frames`, `attack_alt_chance` (default `0.25`), or `attack_alt_on_crit` (`true` to play on critical hits). |
| `origin_x` / `origin_y` | No | `0, 0` | - | Optional battle sprite origin offset for oversized enemies (e.g. `80x68` boss-tier sprites). |
| `hurt` | No | `240x38` | ![hurt](sprites/enemy_placeholder_hurt.png) | 4 frames of `60x38`; falls back to `idle`. |
| `death` | Yes | `300x38` | ![death](sprites/enemy_placeholder_death.png) | 5 frames of `60x38`. |

### Encyclopedia / Bestiary Fields (Cards & Enemies)

Custom cards and enemies render inside Loop Hero's **native Encyclopedia layout** via `file_ini_key_exists` and `file_ini_read_string` hooks, including native category placement (`Road`, `Roadside`, `Landscape`, `Special`, `Golden` for cards; `Common enemies`, `Bosses`, `Secret bosses` for enemies), animated `o_camp_encyclo_enemysprite` combat previews, native type badges, ornamental dividers, and the native lore-article unlock button.

- `description` (enemies only): base `DESCRIPTION` paragraph shown below Resource Drops.
- `encyclopedia_notes` (cards only): optional extra string or string array mapped to native `crd<id>_4` notes.
- `lore`: a single string or an array of unlockable lore article strings (`#` for newlines).
- `encyclopedia_section` (enemies only): `"common"` (default), `"boss"`, or `"secret_boss"`.
- `encyclopedia_initial_articles`: integer (default `0`). Number of `lore` articles unlocked by default; remaining articles can be unlocked in Camp by spending native resources on the Encyclopedia unlock button.
- `encyclopedia_unlocked`: boolean (default `true`). When `false`, the entry stays locked (`???`) until built (`stat_build_card_list[id] > 0`) or defeated (`stat_kill_list[id] > 0`).
- `encyclopedia_unlock_on_encounter`: boolean (enemies only, default `false`). When `true`, unlocks the Bestiary entry upon encountering the enemy in battle even if it is not defeated (useful for bystanders).
- `encyclopedia_hidden`: boolean (default `false`). When `true`, hides the entry from the Encyclopedia list while keeping it usable in game.
- `encyclopedia_icon` (enemies only, top-level or inside `sprites`): optional `39x29` PNG merged into `s_encyclomonsters` at the enemy's ID slot (used as drawn; face right to match vanilla Bestiary icons). If omitted, frame 0 of `idle` (or `map_icon`) is horizontally flipped and cropped at exact 1:1 pixel scale (flood-filling outer opaque-black backgrounds) without downscaling so it faces right like vanilla monsters.
- `encyclo_frame` (enemies only, inside `sprites`): optional custom PNG for the Bestiary preview container. If omitted and `idle` is larger than `60x38`, an ornate container sized to `idle` is automatically synthesized from vanilla `s_battlebossramka`.
- `encyclo_icon_offset_x` / `encyclo_icon_offset_y` (enemies only, inside `sprites` or top-level, integer, default `0`): shifts the `39x29` 1:1 auto-cropped portrait window horizontally or vertically.

Lore-article unlock progress, custom enemy kills, and encounter unlocks are persisted under `[EncyclopediaProgress]`, `[EncyclopediaKills]`, and `[EncyclopediaEncountered]` in `Assets\naym.loophero.customcard\config.ini`. Custom Encyclopedia `pedia_lists[0..1]` slots and `pedia_seen` keys are stripped before every save and restored afterward so vanilla save files stay untouched.

## 6. Copy-Paste Recipes

### Recipe A: Simple Landscape Stat Card

```json
{
    "key": "Sunstone",
    "category": "landscape",
    "deck_weight": 5,
    "hotkey": "F6",
    "name": "Sunstone",
    "flavor": "A warm, sun-looking stone of sorts.",
    "effects_text": [
        "• +12 max HP.",
        "• +10% attack speed.",
        "• +4% critical hit chance.",
        "• Doubled per adjacent River."
    ],
    "sprites": {
        "face": "sunstone_face.png",
        "land": "sunstone_land.png"
    },
    "effects": {
        "max_hp": 12,
        "attack_speed": 0.10,
        "crit_chance": 4,
        "river_doubling": true
    }
}
```

### Recipe B: Road Tile with Healing and Slow

No `land` sprite is needed because frame 0 of `road_normal` is lifted automatically.

```json
{
    "key": "MossRoad",
    "category": "road",
    "deck_weight": 4,
    "name": "Moss Road",
    "flavor": "Soft footing that dulls hurried footsteps.",
    "effects_text": [
        "• Heals 8 HP when passing through.",
        "• Slows enemies by 3%.",
        "• Heals 2 HP daily next to River or Sunstone."
    ],
    "sprites": {
        "face": "moss_road_face.png",
        "road_normal": "moss_road_6frames.png"
    },
    "effects": {
        "pass_heal": 8,
        "enemy_slow": 0.03,
        "daily_adjacent_heal": {
            "amount": 2,
            "neighbor_ids": [18],
            "neighbor_keys": ["Sunstone"]
        }
    }
}
```

### Recipe C: Paired Deck Menu Cards (Like Rock + Mountain)

Both cards must share the same `category`. Omit `id` and the loader assigns consecutive IDs automatically.

Primary card (`01_pebble.json`):
```json
{
    "key": "Pebble",
    "category": "landscape",
    "deck_weight": 3,
    "paired_card_key": "Boulder",
    "name": "Pebble",
    "flavor": "Part of a shared Deck Menu slot with Boulder.",
    "effects_text": [
        "• +5 max HP."
    ],
    "sprites": {
        "face": "pebble_face.png",
        "land": "pebble_land.png"
    },
    "effects": {
        "max_hp": 5
    }
}
```

Secondary card (`02_boulder.json`):
```json
{
    "key": "Boulder",
    "category": "landscape",
    "deck_weight": 3,
    "name": "Boulder",
    "flavor": "Tucked behind Pebble in the Deck Menu.",
    "effects_text": [
        "• +15 max HP.",
        "• +1 defense."
    ],
    "sprites": {
        "face": "boulder_face.png",
        "land": "boulder_land.png"
    },
    "effects": {
        "max_hp": 15,
        "defense": 1
    }
}
```

### Recipe D: Roadside Spawner Card + Custom Enemy

Card (`cards\01_brier_den.json`):
```json
{
    "key": "BrierDen",
    "category": "roadside",
    "deck_weight": 4,
    "hotkey": "F11",
    "name": "Brier Den",
    "flavor": "Something stirs beneath the thorns.",
    "effects_text": [
        "• Spawns a Thornlingus on an adjacent road tile every 2 days.",
        "• Replaces the battle backdrop on adjacent road tiles."
    ],
    "sprites": {
        "face": "brier_den_face.png",
        "land": "brier_den_land.png",
        "battle_backdrop": "brier_den_backdrop.png"
    },
    "effects": {
        "battle_backdrop_adjacent": true,
        "spawn_enemy": {
            "enemy_key": "Thornlingus",
            "interval_days": 2,
            "chance": 0.75,
            "max_per_tile": 3,
            "spawn_on_place": true,
            "on_adjacent_road": true
        }
    }
}
```

Enemy (`enemies\01_thornling.json`):
```json
{
    "key": "Thornlingus",
    "name": "Thornlingus",
    "types": ["tree", "living"],
    "stats": {
        "hp": 16,
        "damage": 3.5,
        "defense": 1,
        "attack_speed": 0.55,
        "xp": 15
    },
    "loot": {
        "item_chance": 45,
        "min_items": 1,
        "max_items": 2,
        "bonus_level": 0,
        "tier": 1
    },
    "traits": ["thorny"],
    "sprites": {
        "map_icon": "thornlingus_map.png",
        "idle": "thornlingus_idle.png",
        "attack": "thornlingus_attack.png",
        "death": "thornlingus_death.png"
    }
}
```

### Recipe E: `3x3` Cluster + Mega Feature Pair

Source tile (`01_brick.json`):
```json
{
    "key": "AncientBrick",
    "category": "landscape",
    "deck_weight": 8,
    "name": "Ancient Brick",
    "flavor": "Form a 3x3 square to raise a Big Brick.",
    "effects_text": [
        "• +5 max HP.",
        "• 3x3 square merges into a Big Brick."
    ],
    "sprites": {
        "face": "brick_face.png",
        "land": "brick_land.png"
    },
    "effects": {
        "max_hp": 5,
        "cluster_3x3": {
            "result_key": "Big Brick"
        }
    }
}
```

Merged result (`02_bigbrick.json`):
```json
{
    "key": "Big Brick",
    "category": "landscape",
    "transformed_only": true,
    "deck_weight": 0,
    "name": "Big Brick",
    "flavor": "A towering Brick built from nine Ancient Bricks.",
    "effects_text": [
        "• +150 max HP.",
        "• +10 pure damage.",
        "• Heals 12 HP each day."
    ],
    "sprites": {
        "face": "bigbrick_face.png",
        "mega_normal": "bigbrick_9frames.png"
    },
    "effects": {
        "max_hp": 150,
        "pure_damage": 10,
        "daily_heal": 12
    }
}
```

## 7. What Each File in `example_pack` Demonstrates

| File | Sprite | Demonstrates |
| --- | --- | --- |
| `cards\01_landscape_tile.json` | ![Landscape Tile](sprites/landscape_card_face.png) | Passive stats, `river_doubling`, adjacent `battle_backdrop`, hotkey `F6`. |
| `cards\02_road_tile.json` | ![Road Tile](sprites/road_card_face.png) | Road tile with auto-derived `road_land`, 6-frame `road_normal`, `pass_heal`, `enemy_slow`, `xp_bonus`, `daily_adjacent_heal`, direct `battle_backdrop`, hotkey `F7`. |
| `cards\03_cluster_tile.json` | ![Cluster Tile](sprites/cluster_card_face.png) | `cluster_3x3` source tile, hotkey `F8`. |
| `cards\04_mega_feature.json` | ![Mega Feature](sprites/mega_card_face.png) | `transformed_only` `3x3` merged monument with 9-frame `mega_normal`. |
| `cards\05_landscape_2.json` | ![Landscape 2](sprites/land2_card_face.png) | Primary card paired via `paired_card_key` with `Landscape3`. |
| `cards\06_landscape_3.json` | ![Landscape 3](sprites/land3_card_face.png) | Secondary paired card (hidden from standalone Deck Menu slots). |
| `cards\07_landscape_4.json`..`10_special_2.json` | ![Landscape 4](sprites/land4_card_face.png) ![Special 1](sprites/spec1_card_face.png) | Minimal stat-only Landscape and Special cards for Deck Menu row scrolling. |
| `cards\11_converter_tile.json` | ![Converter Tile](sprites/converter_card_face.png) | `on_place_convert_adjacent` trigger, hotkey `F9`. |
| `cards\12_converted_tile.json` | ![Converted Tile](sprites/converted_card_face.png) | `transformed_only` dual-mode tile (both `land` and `road_normal`). |
| `cards\13_wanderer_tile.json` | ![Wandering Tile](sprites/wanderer_card_face.png) | `wander_daily` dual-mode tile with `"placement": { "sound": "stone" }`, hotkey `F10`. |
| `cards\14_spawner_tile.json` | ![Spawner Tile](sprites/spawner_card_face.png) | `roadside` category default, `spawn_enemy` referencing `PlaceholderFiend`, adjacent `battle_backdrop`, hotkey `F11`. |
| `enemies\01_placeholder_fiend.json` | ![Placeholder Fiend](sprites/enemy_placeholder_idle.png) | Custom enemy with auto ID, auto-inferred sprite frame counts, `types`, `stats`, `loot`, and `traits`. |
| `speakers\01_placeholder_fiend.json` | ![Placeholder Fiend Portrait](sprites/portrait_placeholder_fiend.png) | Custom dialogue speaker portrait (`160x140`, transparent background) and talk sound (`snd_talk_7`). |
| `dialogues\01_fiend_encounter.json` | | Custom encounter dialogue using Hero (`H`) and custom speaker (`-FIEND`), `enemy_encounter` trigger, native Encyclopedia enemy slot (`encounter`), hotkey `F9`. |
| `dialogues\02_beacon_whisper.json` | | Custom dialogue using vanilla speakers (`H`, `-YOTA`), `card_place` trigger on `AuraBeacon`, custom card Encyclopedia dialogue section (`slot: "custom"`). |

## 8. Custom Speakers & Dialogues

Packs can define custom speakers in `speakers\*.json` and native Loop Hero dialogues in `dialogues\*.json` (using the game's own dialogue window, typewriter text, `#` line breaks, `^highlight^` spans, portraits, voice blips, and Encyclopedia replay buttons).

### Speaker JSON (`speakers\*.json`)
```json
{
  "key": "FIEND",
  "portrait": "sprites/portrait_placeholder_fiend.png",
  "frames": 1,
  "fps": 6.0,
  "origin_x": 0,
  "origin_y": 0,
  "talk_sound": "snd_talk_7"
}
```
- `key`: Short speaker tag used inside a dialogue's `speakers` list (prefix with `-` in the dialogue to place on the right side and mirror horizontally so the portrait faces left).
- `portrait`: PNG path relative to the JSON or `sprites\`. Loop Hero does **not** stretch portraits to fill a fixed box: portraits are drawn at **`1:1` native pixels** in the `640x360` game coordinate space (anchored to the bottom-left/bottom-right corners, where the dialogue box is `377x117`), so any canvas size works. Typical vanilla portraits are roughly `150..190 x 130..185` (for example Hero Knight `167x147`, Vampire `161x136`, Yota `142x137`, Lich `174x185`), with oversized exceptions such as Fishman (`s_dia_Portrfish` `253x130`, `origin_x: 30` and angry `s_dia_zlobnoriba` `220x294`, `origin_x: 0`). A raw `60x38` battle sprite will look small compared to full portraits. **Draw portraits facing right** (matching vanilla `s_dia_Portr*`) so `"-TAG"` flips them to face left toward the other speaker. Opaque black exterior backgrounds are automatically stripped.
- **Expression / portrait changes mid-dialogue**: Define multiple speaker JSONs (such as `FIEND` and `FIEND_ANGRY`, mirroring vanilla `VAMP0`/`VAMP1` or `FISH`/`FISHang`), list both in `"speakers": ["H", "-FIEND", "-FIEND_ANGRY"]`, and switch the `speaker` index on the lines where the portrait should crossfade.
- `origin_x`, `origin_y`: Portrait origin offset in pixels (default `0, 0`). Vanilla portraits generally use `(0, 0)`, though some use a negative `origin_x` (such as `-10` on Yota and Bandit) to nudge the portrait slightly inward.
- `talk_sound` / `talk_sound_file`: Named vanilla `snd_*` asset or custom `.ogg` file (defaults to `snd_talk_hero`).

### Dialogue JSON (`dialogues\*.json`)
```json
{
  "key": "fiend_encounter",
  "title": "First Encounter",
  "speakers": ["H", "-FIEND"],
  "lines": [
    { "speaker": 1, "text": "Hello from a custom speaker!#Press on to read more." },
    { "speaker": 0, "text": "That's the ^native^ dialogue runner." }
  ],
  "trigger": {
    "type": "enemy_encounter",
    "enemy": "PlaceholderFiend",
    "once": true
  },
  "encyclopedia": {
    "enemy": "PlaceholderFiend",
    "slot": "encounter",
    "unlocked": true
  },
  "hotkey": "F9"
}
```
- **Trigger types** (`trigger.type`): `manual`, `card_place` (`card`), `card_transform` (`card`), `enemy_encounter` (`enemy`), `enemy_kill` (`enemy`), `camp_enter`, `expedition_start`. Set `"once": false` to allow repeating.
- **Encyclopedia slots** (`encyclopedia`):
  - For enemies (`enemy`): `"encounter"`, `"kill"`, `"alt_encounter"`, `"alt_kill"` hook into Loop Hero's native enemy dialogue slots; `"custom"` appends an extra button.
  - For cards (`card`): `"custom"` appends a native `DIALOGUES` section and replay button to the card page.
  - Set `"unlocked": true` to make it replayable immediately, or omit it to unlock automatically after seeing the dialogue. Seen flags are saved in `config.ini` under `[DialoguesSeen]` so vanilla save files stay untouched.

## 9. Troubleshooting

- **Check the log**: `<Loop Hero>\Assets\naym.loophero.customcard\custom_card.log` lists every discovered pack, parsed card/enemy, resolved cross-reference, auto-inferred frame count, and any JSON or PNG errors.
- **Enemy sprite width error**: Make sure `map_icon` width is a multiple of `13` (height `13`) and battle strip widths are multiples of `60` (height `38`).
- **Missing card in Deck Menu**: Confirm the pack is enabled (`pack.json` and `config.ini` `[Packs]`), `transformed_only` is not `true`, and it is not the secondary card of a `paired_card_key` pair.
- **Startup D3D11 warning**: Keep the Loop Hero window focused while the game boots so `YYToolkit` initializes cleanly.
- **JSON syntax errors**: Trailing commas and comments are not allowed in JSON. If a file fails to parse, the exact line/error is printed in `custom_card.log`.

Have fun!
