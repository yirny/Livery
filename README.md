# Livery - Outfit Manager

An SKSE plugin for Skyrim Special Edition / Anniversary Edition that manages what you and your NPCs wear. Save what a character wears as an outfit, dress anyone in a saved outfit, and let Livery switch outfits to suit the situation: the preset ones, or situations you define with your own conditions. Dress as many followers as you like; each keeps their own outfits. No ESP and no Papyrus scripts; see [Uninstall](#uninstall) before you remove it.

Building from source: [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

---

<!-- nexus:start -->

## Requirements

- Skyrim SE or AE. Tested on 1.6.1170. Built for SE 1.5.97 and AE 1.6.x and 1.7.x; reports from other versions welcome, with your Livery.log.
- [SKSE64](https://skse.silverlock.org/)
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) for SE and AE, matching your game version (1.7.x needs a recent release)
- Optional: SKSE Menu Framework, for changing the settings in game

## Installation

1. Install the requirements above.
2. Install Livery via your mod manager.
3. Launch Skyrim via SKSE.

## Compatibility

- No ESP/ESL and no scripts, so it sits beside any other mod without setting your PC on fire; its co-save record is simply skipped once Livery is gone. A second outfit manager on the same character gets confusing, and a second mod switching outfits by situation more so. TL;DR: unless you have a reason to, don't run it beside another outfit management mod.
- **Nether's Follower Framework**: fine, as long as you don't use its outfit features on the followers Livery dresses.
- **Tailor**: fine for wigs; leave the outfits to one of the two.
- **Helmet Toggle 2** / **Dynamic Lowered Hoods**: fine in a quick test. A hidden helmet can show for a split second right after an outfit change.
- **OStim NG** / **Bathing in Skyrim** / **Dirt and Blood**: Livery doesn't redress characters on its own during their scenes and baths.
- Skyrim VR is not supported.

<!-- nexus:end -->

---

## Quick Start

### Opening Livery

Press the hotkey (Shift + V by default). Aim at an NPC to open Livery on them; aim at anything else, a horse included, to open it on yourself. Children and corpses are never available, and Livery does not open during combat; it closes if combat starts.

By default you can dress your followers and spouse, and save what your friends wear without changing it. Other NPCs are off limits. While the window is open, the HUD is hidden and the game cannot be saved.

### Dress a follower or your spouse

1. Open Livery on the NPC.
2. Select the items you want them to wear. They change at once; selecting an item deselects those on the same body slot.
3. Press **Esc** (controller: **B**).

**Add from Wardrobe...** puts a saved outfit's items on the list. Items selected under your own inventory move to the NPC when you close Livery, switch characters, or apply an outfit, enchantments and tempering included. **Update** saves the selected items to the outfit they wear. Items you add over a saved outfit last until their situation changes; **Reset** puts the outfit back on as saved.

Items Livery put on stay on: the NPC no longer swaps them for better armor you give them. Give them an enchanted or more tempered copy of an item they wear, and they put it on as the trade menu closes. An NPC Livery dresses wears only the items you selected and gear you can see in their inventory, so select the whole look: a wig on its own leaves them in nothing but the wig. **Restore Outfit** gives them back their own clothes.

### Save an outfit

1. Open Livery on yourself or the NPC, wearing what you want to save.
2. Press **Save to Wardrobe...**
3. Name it, pick an icon, **Create**, then press **Esc**.

To change an existing outfit, use the **Update Existing Outfit** tab. On a friend, Livery saves what they wear but can't change it.

### Wear an outfit from the Wardrobe

1. Pick the **Wardrobe** tab on the left edge of the window.
2. Select an outfit. Deselect an item to leave it off for this character only.
3. **Apply**, then press **Esc**.

Rename an outfit, change its icon or items, or remove it on the same page. Livery asks before every update and every removal.

### Set situational outfits

1. Pick the **Situations** tab on the left edge of the window.
2. Drag outfits from the list on the right onto the situations on the left. They are saved as you go.

Drag an outfit back to the list to clear it. Situational outfits are saved per character. The situations are:

- **Town**: a city, town, settlement, inn or other inhabited interior.
- **Castle**: a jarl's palace or keep.
- **Home**: a house.
- **Sleep**: going to bed, in it or getting up.
- **Cold**: outdoors in snow or a freezing region (snowy lands, high mountains, the northern coast), and in ice caves.

The **Default** outfit is worn where no situation applies, and in every fight. A castle or home without an outfit of its own uses the Town one. With **Random Outfit** on, a situation picks one of its outfits each time it begins; click the die beside the situation worn now to pick again at once. In a situation's **Edit** window, **Selection Chances** lists how likely each outfit is to be picked; click one to set its weight: 200 is picked twice as often as 100, 0 never. **Edit** on a situation's heading renames or removes it; **Restore Presets** brings the presets back as installed.

### Make your own situations

Turn on **Enable custom situations** in the settings first. Situations you made stay in use while it is off.

1. On the **Situations** tab, press **New Situation...** and name it.
2. Press **Edit** on its heading and add conditions with **Add Condition...**. Every condition must hold; within one condition, any of its values is enough.
3. Drag an outfit onto it.

A condition reads the NPC, or you when you pick **Player** instead of their name. The kinds:

- **State**: in combat, weapon drawn, wading, swimming, sleeping or sneaking.
- **Location type**: a town, castle, inn, player home or dungeon.
- **Indoors / Outdoors**: ice caves count as outdoors.
- **Specific Location**: locations you choose, such as Whiterun or Bleak Falls Barrow. **This Cell**, **This Location** and **Parent Location** add where you stand.
- **Weather**: rain, snow, or the climate of the region (warm, cool or freezing), read around you.
- **Time of day**: a range of game time, such as 8 PM to 6 AM.
- **Active Effects**: a spell, power, shout, potion, food or other effect on the character. Tick **Show all spells** to search everything, mods included.
- **Crafting**: using a crafting station, mining or chopping wood.

Situations lower in the list take priority; drag one by its heading to move it. A situation is skipped in combat unless **Allow during combat** is ticked. The presets' conditions can be edited the same way, and **Edit** also duplicates a situation.

### Use collections

Turn on **Enable collections** in the settings first.

1. Pick the **Collections** tab, press **Create New Collection...** and name it.
2. Click items from your inventory or the NPC's to put them in. **Add from Wardrobe...** puts in a whole outfit.
3. When dressing, press **Add from Collection...**, select the collection, **Load**. Select the items you want.

A collection can hold several items for one body slot, such as the variants of one armor. It is never worn or given to a situation.

### Live Preview

With **Live Preview** ticked, the game keeps running and the character wears the selected items. With it off, the game is paused. Either way, you can move the camera around the character. Closing the window always ends the preview and puts back what they wore.

With the cursor over the game rather than the window:

| Input         | Camera                                                                  |
| ------------- | ----------------------------------------------------------------------- |
| W / A / S / D | Moves; hold Shift for half speed. Ignored while a text field is active. |
| Left drag     | Sideways turns the view around the character; up and down tilts it.     |
| Right drag    | Pans.                                                                   |
| Mouse wheel   | Zooms.                                                                  |

## Settings

Settings live in `Data\SKSE\Plugins\Livery.ini`, created with defaults on first start and read when the game starts. With SKSE Menu Framework installed, the same settings are on its **Livery** page and take effect at once. The window's **Appearance** tab has the skin, palette and menu sounds, with or without SKSE Menu Framework.

| Section      | Key                    | Default          | Meaning                                                                                                                                                                                                                          |
| ------------ | ---------------------- | ---------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `General`    | `FollowersAndSpouse`   | `Full`           | What the hotkey lets you do with followers and your spouse: `Full`, `SaveOnly` or `Off`.                                                                                                                                         |
| `General`    | `Friends`              | `SaveOnly`       | The same, for NPCs who count you as a friend or better.                                                                                                                                                                          |
| `General`    | `OtherNPCs`            | `Off`            | The same, for every other adult NPC.                                                                                                                                                                                             |
| `General`    | `LivePreview`          | `1`              | `1` opens the window with Live Preview on; `0` opens it with Live Preview off and the game paused.                                                                                                                               |
| `General`    | `NpcReaction`          | `1`              | `1` has the NPC turn to you and say a greeting when the window opens with Live Preview on.                                                                                                                                       |
| `General`    | `CorpseLoot`           | `Livery`         | Which outfit stays on the corpse of an NPC Livery dressed: `Both`, `Livery` or `Original`; in game **Corpse loot**. `Livery` removes their original outfit, with [exceptions](#files); `Original` takes Livery's items back. |
| `General`    | `UnusedSlots`          | `ExceptHeadgear` | What NPCs in a Livery outfit may equip in slots the outfit doesn't use: `All`, `ExceptHeadgear` (no helmets, hoods or circlets) or `OutfitOnly`; in game **Gear in unused slots**. Their original outfit never goes back on. |
| `UI`         | `Palette`              | By UI mod        | Look of the window: a file in `Livery\palettes\`, named without `.ini` (see [Palettes](#palettes)).                                                                                                                              |
| `UI`         | `MenuSounds`           | `1`              | `1` plays the game's menu sounds in the window; in game on the **Appearance** tab.                                                                                                                                               |
| `Hotkey`     | `Key`                  | `47`             | The hotkey as a DirectInput scan code (`47` = V). In game, click the hotkey button and press a key.                                                                                                                              |
| `Hotkey`     | `Modifier`             | `42`             | Key to hold together with `Key`: `0` none, `42` Shift, `29` Ctrl, `56` Alt (left or right).                                                                                                                                      |
| `Hotkey`     | `Gamepad`              | `0`              | A controller button that opens Livery as the hotkey does: an XInput code (`4096` A, `8192` B, `16384` X, `32768` Y), or `0` for none. In game, set it on the settings page, which shows it while a controller is enabled.        |
| `Hotkey`     | `GamepadModifier`      | `0`              | Button to hold together with `Gamepad`: `0` none, `256` LB, `512` RB, `9` LT, `10` RT.                                                                                                                                           |
| `Camera`     | `SpeedPercent`         | `100`            | Speed of the preview camera's movement, drags and wheel zoom, in percent (`10` to `200`).                                                                                                                                        |
| `Player`     | `Equipment`            | `ActualItems`    | Where the items you wear come from: `ItemsAndCopies` (your inventory and the Wardrobe, and free copies of items you don't have), `ActualItems` (no copies) or `InventoryOnly` (your inventory only; saving an outfit doesn't store your items in the Wardrobe); in game **Player equipment**. |
| `Window`     | `ShowPlayerInventory`  | `1`              | `1` lists your armor in an NPC's window, under `<your name>'s Inventory`; never quest items.                                                                                                                                     |
| `Window`     | `ShowPlayerWornPieces` | `0`              | `1` lists the armor you wear there too; `0` leaves it out unless you carry another copy; in game the tick **Exclude equipped items** is its opposite.                                                                            |
| `Window`     | `ShowSlotColumn`       | `0`              | `1` adds a Slot column to the window's item list: each item's body slots by number.                                                                                                                                              |
| `Window`     | `ShowVariations`       | `1`              | `1` lists items similar to your selection, from your outfits and collections, under Variations on the Dress page; in game **Show equipment variations**.                                                                         |
| `Window`     | `ItemChests`           | `0`              | `1` adds the Collections tab and **Add from Collection...** to the window (see [Use collections](#use-collections)); in game the tick **Enable collections**.                                                                                   |
| `Window`     | `CustomSituations`     | `0`              | `1` lets you create situations and edit the presets' conditions (see [Make your own situations](#make-your-own-situations)); in game the tick **Enable custom situations**.                                                     |
| `Window`     | `OutfitSort`           | `Name`           | How the outfit lists are sorted: `Icon` or `Name`. Livery saves the column label you last clicked.                                                                                                                               |
| `Window`     | `OutfitSortDescending` | `0`              | `1` reverses that order.                                                                                                                                                                                                         |
| `Window`     | `ItemSort`             | `Name`           | How the item lists are sorted: `Name`, `Type` or `Slot`, saved the same way. Without `ShowSlotColumn`, and in an outfit's details, `Slot` sorts by name.                                                                         |
| `Window`     | `ItemSortDescending`   | `0`              | `1` reverses that order.                                                                                                                                                                                                         |
| `Transfer`   | `ProtectFavorites`     | `1`              | `1` leaves your favorites out of that list.                                                                                                                                                                                      |
| `Situations` | `NotifyChanges`        | `0`              | `1` shows a HUD message when a character changes outfit because a situation began or ended.                                                                                                                                      |
| `Uninstall`  | `ReleaseEveryone`      | `0`              | `1` releases everyone at every save load, to uninstall without SKSE Menu Framework (see [Uninstall](#uninstall)); not on the settings page.                                                                                      |

### Palettes

Each `.ini` in `Data\SKSE\Plugins\Livery\palettes\` sets the window's skin (`Modern`, `Vanilla` or `Nordic`) and its colours. Livery ships **Modern**, **Modern - Edge**, **Vanilla** and **Nordic**, and writes each only when it is missing, so an update never undoes your edits. The first time the game starts with Livery, it picks the one that suits your UI mod: **Nordic** for NORDIC UI and Dragonborn UI, **Modern - Edge** for Edge UI and Vel'dun UI, **Modern** for Untarnished UI, Norden UI, Oathvein UI and Dear Diary DM, and **Vanilla** otherwise. To make your own, copy one under a new name in that folder and change its colours, each `#RRGGBB` or `#RRGGBBAA`; it is listed the next time the game starts.

## Files

All in `Data\SKSE\Plugins\Livery\`, shared by every save and character. Back them up with your saves.

- `outfits.json`: the Wardrobe. Items are stored by plugin name and FormID, so outfits survive a load order change.
- `situations.json`: your situations, with the presets' names, conditions, order and removals; written only once something differs from the installed ones.
- `chests.json`: your collections.
- `CorpseLoot\`: with **Corpse loot** at its default, **Livery outfit only**, an NPC's original outfit is removed from their corpse, except a unique NPC's, enchanted items, quest items and the items listed in these files. Livery reads every `.json` file here and never writes them: copy `Livery.json` under a new name and list the items to keep by plugin name and FormID, as in `outfits.json`. Livery's own file lists the Execution Hood.

A file that cannot be read is never overwritten; `Livery.log` says why. The log is in `Documents\My Games\Skyrim Special Edition\SKSE\` (`Skyrim Special Edition GOG` for the GOG version).

## Uninstall

Press **Release everyone** on the Livery page of SKSE Menu Framework first, with a save loaded and the window closed. Without SKSE Menu Framework, set `ReleaseEveryone=1` under `[Uninstall]` in `Livery.ini` with the game closed and load your save. Either way, every NPC Livery dressed is unlocked and the items it gave them are taken back. Then save and remove Livery; it adds no plugin file, so your save loads without it. Skip the release and the NPCs keep their outfit locked on, with Livery's items lootable.

Livery never sets `ReleaseEveryone` back to `0`: set it yourself to keep playing with Livery. NPCs out of reach (not persistent, in a cell that is not loaded) are not released.

## Languages

Livery's window, HUD messages and settings page come in English and Japanese. The language follows your game's; to pick one yourself, set `Language=JAPANESE` (or `ENGLISH`) under `[UI]` in `Livery.ini`.

- The settings page needs the language's letters in SKSE Menu Framework's font: turn on **Japanese** under **Fonts** in its own settings, or the page stays English and says so.
- HUD messages use the game's own font, so they read in a game of that language (a Japanese game, or an English game with a Japanese font mod).

To translate Livery, copy `Data\Interface\Translations\Livery_ENGLISH.txt` as `Livery_<LANGUAGE>.txt` (the game's language names: `FRENCH`, `GERMAN`, `RUSSIAN`, `CHINESE`...) and translate the text after each tab. Keep `{0}`, `{1}`... (their order may change) and `\n` for a line break; save as UTF-16 LE with a byte order mark, or UTF-8. A text the file lacks stays English, and `Livery.log` names any line it could not use.

## Limits

- Japanese, Chinese or Korean names go in by paste (Ctrl + V); an IME does not open in the window.
- Items from plugins that are not loaded have no row in the window and stay in the outfit until you use **Clean Up** on the Wardrobe page.
- Gear another mod puts on an NPC can stay on in a slot their outfit leaves empty, even when **Gear in unused slots** keeps it out. It comes off the next time you trade with them or they load in.
- Your Sleep outfit goes on only with a mod that puts you into bed: the game's own beds just pass the time.
- The copies Livery adds to an NPC who has no default outfit show in the trade menu, where you can take them for free.

## License

Copyright (c) 2026 Livery Contributors. Licensed under the GNU GPL v3.0 or later; see [LICENSE](LICENSE). CommonLibSSE-NG is also GPL-3.0-or-later. The SKSE Menu Framework header in `lib/extern/` is LGPL-2.1; the Jost, Oswald and Sovngarde fonts are under the SIL Open Font License; the Nordic skin's ornaments are NORDIC UI art by Dopesan, used under the permissions on its mod page; the list heading rule and the enchantment bolt are SkyUI art by the SkyUI Team, used under the permissions on its mod page (see `Data/SKSE/Plugins/Livery/textures/SKYUI-CREDITS.txt`); the item icons are SkyUI art by PsychoSteve and Jelidity, used with their permission (see `Data/SKSE/Plugins/Livery/icons/ICON-CREDITS.txt`).
