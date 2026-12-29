# Included Example Pack (`packs\example_pack\`)

`example_pack` ships with **CustomCardMod** as a reference pack showing how cards, enemies, sprites, audio, and dialogues are set up. It uses simple black-and-white placeholder art so you can copy any entry as a template and replace the drawings with your own.

> **Note:** On a fresh install, `example_pack` is **disabled by default** so it does not clutter a normal game. If you want to test the placeholders in game, open the Deck Building Menu in Camp, click **PACKS**, turn **Example Pack** on, click **APPLY**, and relaunch Loop Hero. Inside the Encyclopedia, only **Spawner Tile** and **Placeholder Fiend** are shown so the remaining placeholders stay hidden.

***

### Card Overview

| Icon | Card | Category | Test Hotkey | What It Does |
| --- | --- | --- | --- | --- |
| <img src="../packs/example_pack/sprites/landscape_card_face.png" width="29" height="29" alt="Landscape Tile"> | **Landscape Tile** | Landscape | `F6` | `+10` max HP, `+1` pure damage, `+2` daily heal; doubled per adjacent River. |
| <img src="../packs/example_pack/sprites/road_card_face.png" width="29" height="29" alt="Road Tile"> | **Road Tile** | Road | `F7` | Placed on road tiles with 6-direction art. Heals `10` HP on pass-through, slows enemies by `2%`, `+1` XP per kill, heals `2` HP daily beside River or Landscape Tile. |
| <img src="../packs/example_pack/sprites/cluster_card_face.png" width="29" height="29" alt="Cluster Tile"> | **Cluster Tile** | Landscape | `F8` | `+5` max HP each. A `3x3` block merges into **Mega Feature**. |
| <img src="../packs/example_pack/sprites/mega_card_face.png" width="29" height="29" alt="Mega Feature"> | **Mega Feature** | Landscape | *(auto)* | Hidden transformed result of 9 Cluster Tiles (`+150` max HP, `+10` pure damage, `+12` daily heal). |
| <img src="../packs/example_pack/sprites/land2_card_face.png" width="29" height="29" alt="Landscape 2"> <img src="../packs/example_pack/sprites/land3_card_face.png" width="29" height="29" alt="Landscape 3"> <img src="../packs/example_pack/sprites/land4_card_face.png" width="29" height="29" alt="Landscape 4"> <img src="../packs/example_pack/sprites/land5_card_face.png" width="29" height="29" alt="Landscape 5"> | **Landscape 2..5** | Landscape | *(none)* | Extra placeholder tiles (`+4` max HP) for testing multi-row menu scrolling. **Landscape 2** is paired with **Landscape 3** in a shared Deck Menu slot (`card_double`). |
| <img src="../packs/example_pack/sprites/spec1_card_face.png" width="29" height="29" alt="Special Tile 1"> <img src="../packs/example_pack/sprites/spec2_card_face.png" width="29" height="29" alt="Special Tile 2"> | **Special Tile 1..2** | Special | *(none)* | Extra placeholder tiles (`+6` max HP) for testing multi-row menu scrolling. |
| <img src="../packs/example_pack/sprites/converter_card_face.png" width="29" height="29" alt="Converter Tile"> | **Converter Tile** | Special | `F9` | `+10` max HP. When placed, turns adjacent occupied tiles (landscape and road) into **Converted Tile**. |
| <img src="../packs/example_pack/sprites/converted_card_face.png" width="29" height="29" alt="Converted Tile"> | **Converted Tile** | Special | *(auto)* | Hidden accessory tile (`+15` max HP, `+1` pure damage) with both landscape and road art. Does not spread further. |
| <img src="../packs/example_pack/sprites/wanderer_card_face.png" width="29" height="29" alt="Wandering Tile"> | **Wandering Tile** | Special | `F10` | Placed on landscape only. `+20` max HP and `+5` daily heal. Moves 1 tile (N/S/E/W) each day onto empty land, occupied land, or road (even during battles), restoring whatever was underneath when it leaves or gets hit by Oblivion. |
| <img src="../packs/example_pack/sprites/spawner_card_face.png" width="29" height="29" alt="Spawner Tile"> | **Spawner Tile** | Roadside | `F11` | Spawns a **Placeholder Fiend** on an adjacent road tile when placed and once per day, and replaces the battle backdrop on adjacent road tiles. Shown in the Encyclopedia. |
| <img src="../packs/example_pack/sprites/animated_card_face.png" width="29" height="29" alt="Animated Tile"> | **Animated Tile** | Landscape | `F12` | `+8` max HP. Cycles 3 animation frames on the map (`Landscape 1..3`). Drops `1` Stable branches on place and `1` Preserved pebbles on loop completion. |
| <img src="../packs/example_pack/sprites/synergy_card_face.png" width="29" height="29" alt="Synergy Tile"> | **Synergy Tile** | Landscape | *(none)* | `+6` max HP. Transforms into **Converted Tile** when adjacent to River or **Landscape Tile**, dropping `1` Noticeable change. |
| <img src="../packs/example_pack/sprites/aura_beacon_face.png" width="29" height="29" alt="Aura Beacon"> | **Aura Beacon** | Roadside | *(none)* | Radius `2`: `-1` max road enemies, `+20%` Hero attack speed, `+25%` move speed, `-15%` enemy damage (`#55AAFF` highlight). Radius `1`: spawns a **Placeholder Fiend** into adjacent road battles. Uses named vanilla sound `snd_resources_time_shard`. |

### Custom Enemy

| Sprite | Enemy | Notes |
| --- | --- | --- |
| <img src="../packs/example_pack/sprites/enemy_placeholder_idle.png" width="60" height="38" alt="Placeholder Fiend"> | **Placeholder Fiend** | Sample `undead`, `soul` enemy spawned by **Spawner Tile** and **Aura Beacon**, with custom dialogue (`F9`) and a Bestiary entry. |

All card and enemy IDs in `example_pack` are assigned automatically at load time (starting at `65` for cards and `100` for enemies).

***

### Related Docs

- [Back to README](../README.md)
- [Pack Authoring Guide (`PACK_GUIDE.md`)](../packs/example_pack/PACK_GUIDE.md)
- [Building from Source](developers.md)
