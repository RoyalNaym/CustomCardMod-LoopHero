# CustomCardMod Pack Authoring Guide

Hi there! This guide is meant to act as a complete reference for how to make working cards, enemies, and sprites.

## 1. Quick Start

So, first things first: you do not need to write any C++ or run any helper scripts to build a pack.

1. Copy the `example_pack` folder inside `<Loop Hero>\Assets\CustomCard\packs\`.
2. Rename the copy to your own pack folder name (for example, `my_cool_pack`).
3. Edit `pack.json` with your pack's name, author, version, and description.
4. Remove the example JSONs and PNGs you do not need, then add your own under `cards\`, `enemies\`, and `sprites\`.
5. Launch Loop Hero (keep the game window focused during startup) and test your cards in the Deck Building Menu or in an expedition using optional `"hotkey"` bindings (for example, `"F6"`).

To disable a pack without deleting it, set `"enabled": false` in its `pack.json`, or add `<pack_folder_name>=0` under `[Packs]` in `<Loop Hero>\Assets\CustomCard\config.ini`.

To uninstall a pack, you can simply delete its folder inside `packs\`. Your vanilla save files do remain untouched, don't you worry.

## 2. Folder Layout and Sprite Lookup

```text
<Loop Hero>\Assets\CustomCard\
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
| `enabled` | bool | `true` | Set to `false` to skip loading this pack. Can be overridden under `[Packs]` in `config.ini`. |

```json
{
    "name": "My Cool Pack",
    "author": "Your Name",
    "version": "1.0",
    "description": "Adds two landscape tiles and a custom cool enemy.",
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
- Advanced numeric overrides are also supported inside the `placement` object: `backind`, `swap_place_id`, `place_object` (`"road"`, `"not_road"`, or object ID), and `sound_card_id`.

### `sprites`

| Key | Required Size | Preview | Notes |
| --- | --- | --- | --- |
| `face` | `29x29` | ![face](sprites/spawner_card_face.png) | Card icon in the Deck Building Menu and hand. |
| `land` | `25x35` | ![land](sprites/spawner_land.png) | Map tile sprite. Bottom `25x25` (`y = 10..34`) is the grid footprint; `y = 0..9` is vertical overhang. Optional for pure road cards (frame 0 of `road_normal` is lifted automatically) and unused by `3x3` mega results. |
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
- `spawn_enemy` (object): Spawns a custom or vanilla enemy on a road tile.
  - `enemy_key` (string): Custom enemy key (same pack preferred, or `"other_pack:EnemyKey"`).
  - `enemy_id` (int): Vanilla enemy ID (`0..58`) or explicit custom enemy ID.
  - `interval_days` (int, default `1`): Days between spawn checks.
  - `chance` (number, default `1.0`): Spawn probability per check (`0.0` to `1.0`).
  - `max_per_tile` (int, default `4`, clamped `1..4`): Max enemies allowed on the target road tile.
  - `spawn_on_place` (bool, default `false`): Also trigger once immediately on placement.
  - `on_adjacent_road` (bool, default `false`): Set `true` for roadside or landscape tiles so spawns land on a neighboring road tile.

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
| `traits` | string array | `[]` | Optional native boolean combat flags. |
| `sprites` | object | `{}` | PNG filenames (frame counts are inferred automatically from image width). |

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
| `crit_chance` | `0.0` | Critical hit chance. |
| `crit_damage` | `0.0` | Critical hit damage bonus. |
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

`"thorny"`, `"thickhide"`, `"poisonous"`, `"truestrike"`, `"dmgalldodge"`, `"battlemaster"`, `"lone_wolf"`, `"ambush"`, `"corrosive_hit"`, `"cold_touch"`, `"nocorpse"`, `"badcorpse"` (alias `"corpse_bad"`), `"bony"`, `"reckless"`, `"chaotic"`, `"fatalist"`, `"impenetrable"`, `"coward"`, `"antimag"`.

### Enemy `sprites`

All battle frames are `60x38`, face **left** toward the Hero, have their feet aligned to row `y = 37`, and play at `10` FPS. Map icon frames are `13x13`, centered at `(6, 6)`, and play at `4` FPS.

Frame counts are inferred automatically (`width / 13` for `map_icon`, `width / 60` for battle strips). Optional `*_frames` fields still exist if you ever want to override them manually.

| Key | Required | Typical Size | Preview | Notes |
| --- | --- | --- | --- | --- |
| `map_icon` | Yes | `26x13` | ![map_icon](sprites/enemy_placeholder_map.png) | 2 frames of `13x13` (origin `6, 6`, `4` FPS). |
| `idle` | Yes | `60x38` | ![idle](sprites/enemy_placeholder_idle.png) | 1 frame (origin `0, 0`, `10` FPS). |
| `charge` | No | `60x38` | ![charge](sprites/enemy_placeholder_charge.png) | 1 frame wind-up pose; falls back to `idle`. |
| `attack` | Yes | `240x38` | ![attack](sprites/enemy_placeholder_attack.png) | 4 frames of `60x38`. |
| `hurt` | No | `240x38` | ![hurt](sprites/enemy_placeholder_hurt.png) | 4 frames of `60x38`; falls back to `idle`. |
| `death` | Yes | `300x38` | ![death](sprites/enemy_placeholder_death.png) | 5 frames of `60x38`. |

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

## 8. Troubleshooting

- **Check the log**: `<Loop Hero>\Assets\CustomCard\custom_card.log` lists every discovered pack, parsed card/enemy, resolved cross-reference, auto-inferred frame count, and any JSON or PNG errors.
- **Enemy sprite width error**: Make sure `map_icon` width is a multiple of `13` (height `13`) and battle strip widths are multiples of `60` (height `38`).
- **Missing card in Deck Menu**: Confirm the pack is enabled (`pack.json` and `config.ini` `[Packs]`), `transformed_only` is not `true`, and it is not the secondary card of a `paired_card_key` pair.
- **Startup D3D11 warning**: Keep the Loop Hero window focused while the game boots so `YYToolkit` initializes cleanly.
- **JSON syntax errors**: Trailing commas and comments are not allowed in JSON. If a file fails to parse, the exact line/error is printed in `custom_card.log`.

Have fun!
