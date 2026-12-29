# CustomCardMod (`LH_CustomCard.dll`)

`CustomCardMod` lets you add custom cards, enemies, dialogues, and toggleable content packs to **Loop Hero (`1.155`, Steam Windows)** without editing `Loop Hero.exe`, `data.win`, or your save files. Removing the mod or any pack leaves the base game completely untouched.

It also replaces the Deck Building Menu's fixed rows with a scrollable menu and adds a **PACKS** menu so you can turn installed content packs on or off right inside the game.

***

### Screenshots

**Deck Building Menu** with stacked category groups, paired cards, and vertical scrolling:

![Deck Building Menu with monochrome placeholder cards](docs/screenshots/deck_building_menu.png)

**Card Packs Menu** for enabling or disabling installed packs from the Deck Building Menu:

![Card Packs Menu showing installed packs and toggle checkboxes](docs/screenshots/packs_menu.png)

**Expedition Map** with custom tiles, oriented roads, and a custom enemy on the road:

![Expedition map showing custom placeholder tiles](docs/screenshots/expedition_placeholders.png)

***

### Content Packs

- [**Wandering Hut**](https://github.com/RoyalNaym/WanderingHut-LoopHero) (by Naym): Adds a restless Special tile that paces the map each day and brings the Hag to the road when it steps onto one.
- [**Example Pack**](docs/example_pack.md) (bundled, off by default): A reference pack with simple placeholder art showing the features the mod supports.

***

### Installing & Uninstalling

#### Before you install

`CustomCardMod` requires three community modding tools to be installed into your Loop Hero folder first (on Steam, right-click **Loop Hero** -> **Manage** -> **Browse local files**; this is usually `C:\Program Files (x86)\Steam\steamapps\common\Loop Hero`).

1. **Loop Hero** (`1.155` Steam Windows, or `1.154` Epic Games).
2. [**TinyModInjector**](https://github.com/YAL-Game-Tools/TinyModInjector): Place `dinput8.dll` directly in your Loop Hero folder next to `Loop Hero.exe`.
3. [**YYToolkit**](https://github.com/AurieFramework/YYToolkit) (`2.2.2`): Place `YYToolkit.dll` inside `<Loop Hero>\NativeMods\`.
4. [**LoopHeroCallbackCore**](https://github.com/sam-k0/LoopHeroCallbackCore) by `sam-k0`: Place `LoopHeroCallbackCore.dll` inside `<Loop Hero>\autoexec\`.

#### Install CustomCardMod

1. Download either package from the [GitHub Releases](https://github.com/RoyalNaym/CustomCardMod-LoopHero/releases) page:
   - **`CustomCardMod-with-WanderingHut-v1.1.zip`** if you want **CustomCardMod** with Naym's [**Wandering Hut**](https://github.com/RoyalNaym/WanderingHut-LoopHero) pack already included.
   - **`CustomCardMod-v1.1.zip`** if you want **CustomCardMod** on its own (includes the bundled `example_pack`, disabled by default).
2. Extract the zip directly into your `<Loop Hero>` folder (next to `Loop Hero.exe`).
3. To add other standalone packs later (such as [**Wandering Hut**](https://github.com/RoyalNaym/WanderingHut-LoopHero)), extract their zip into your `<Loop Hero>` folder the same way.

> `v1.0` and packs made for it use `Assets\CustomCard\`. If you are updating or adding one of those packs, move the files into `Assets\naym.loophero.customcard\`.

When everything is in place, your Loop Hero folder should look like this:

```text
Loop Hero\
  Loop Hero.exe
  dinput8.dll                         (TinyModInjector)
  NativeMods\
    YYToolkit.dll                     (YYToolkit)
  autoexec\
    LoopHeroCallbackCore.dll          (LoopHeroCallbackCore)
    LH_CustomCard.dll                 (CustomCardMod)
  Assets\
    naym.loophero.customcard\
      ui\
      packs\
        example_pack\                 (bundled, off by default)
        wandering_hut\                (optional separate pack)
```

5. Launch Loop Hero and keep the game window focused while it starts up. If a popup mentions `D3D11Hooker` or `swapchain`, close it and launch the game again while keeping focus on the Loop Hero window.

#### Managing packs in game

Open the **Deck Building Menu** in Camp and click **PACKS** in the top-right corner. Toggle any installed pack on or off, then click **APPLY**. The game will close to save the change, and your new selection will take effect the next time you launch Loop Hero.

Your pack selections are saved automatically in `<Loop Hero>\Assets\naym.loophero.customcard\config.ini`.

#### Uninstall

Delete `<Loop Hero>\autoexec\LH_CustomCard.dll` and `<Loop Hero>\Assets\naym.loophero.customcard\`. Your save files and base game files stay untouched.

***

### Making Your Own Pack & Source Code

- [**Pack Authoring Guide (`PACK_GUIDE.md`)**](packs/example_pack/PACK_GUIDE.md): Quick start, folder layout, full JSON field reference, and copy-paste recipes for cards, enemies, Bestiary entries, and dialogues.
- [**Included Example Pack**](docs/example_pack.md): Overview and icons of the placeholder cards and enemy included in `packs\example_pack\`.
- [**Building from Source**](docs/developers.md): Compiling `LH_CustomCard.dll` with Zig or Visual Studio, project layout, and development session logs.

***

### Credits

`CustomCardMod` relies on third-party modding tools that are not part of this repository: [**YYToolkit**](https://github.com/AurieFramework/YYToolkit), [**TinyModInjector**](https://github.com/YAL-Game-Tools/TinyModInjector), and `sam-k0`'s [**LoopHeroCallbackCore**](https://github.com/sam-k0/LoopHeroCallbackCore).
