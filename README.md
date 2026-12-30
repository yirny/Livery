# Livery - Outfit Manager

An SKSE plugin for Skyrim Special Edition / Anniversary Edition that manages what you and your NPCs wear. Save a character's equipment as an outfit, dress anyone in a saved outfit, and let Livery change outfits to suit the situation. No ESP and no Papyrus scripts.

How to use it: the [Nexus Mods page](https://www.nexusmods.com/skyrimspecialedition/mods/197766). Building from source: [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

## Features

- **Dress NPCs**: select items from their inventory, yours or the Wardrobe; what you put on stays on.
- **Save Outfits**: save what a character wears and wear it again whenever you like.
- **Store Items**: the Wardrobe stores your actual items, with their enchantments and tempering intact, and hands them out as outfits change.
- **Situational Outfits**: outfits for Town, Castle, Home, Sleep or Cold, switched automatically, per character.
- **Custom Situations**, **Layered Outfits**, **NPC Groups**, **Collections**: there when you want to take things further.

---

<!-- nexus:start -->

## Requirements

- Skyrim SE or AE. Built for SE 1.5.97 and AE 1.6.x and 1.7.x. Tested on 1.6.1170.
- [SKSE64](https://skse.silverlock.org/)
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) for SE and AE, matching your game version.
- Optional: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352), for changing the settings in game.

## Installation

1. Install the requirements above.
2. Install Livery via your mod manager.
3. Launch Skyrim via SKSE.

## Compatibility

Other outfit managers may interfere with Livery's dressing, especially automatic outfit switching. It's best to let one mod handle each character's outfits.

- **Nether's Follower Framework**: compatible, as long as you don't use its outfit features on the followers Livery dresses.
- **Helmet Toggle 2**, **Dynamic Lowered Hoods**: compatible.
- **Bathing in Skyrim (Renewed)**, **Dirt and Blood**, **Keep It Clean**: compatible. Livery doesn't redress characters while they bathe.
- **OStim NG**: compatible. Livery suspends automatic outfit changes during scenes.
- **Spell Perk Item Distributor (SPID)**: compatible. Tested with SPID 7.3.3.
- Skyrim VR is not supported.

<!-- nexus:end -->

---

## Settings

On the Livery page of SKSE Menu Framework, or in `Data\SKSE\Plugins\Livery.ini`, which is created on first start, describes each of its keys and is read when the game starts.

## Files

In `Data\SKSE\Plugins\Livery\`, shared by every save. Back them up with your saves.

- `outfits.json`: your outfits and their categories.
- `situations.json`: your situations.
- `chests.json`: your collections.
- `groups.json`, `group-rows.json`: your NPC groups and their outfits.
- `CorpseLoot\`: items never removed from a corpse. Copy `Livery.json` under a new name to add your own.

The actual items stored in the Wardrobe and each character's outfit assignments are in your save. A file that cannot be read is never overwritten; `Livery.log` in `Documents\My Games\Skyrim Special Edition\SKSE\` says why.

## Uninstall

Use **Release everyone** on the Livery page of SKSE Menu Framework first, or set `ReleaseEveryone=1` under `[Uninstall]` in `Livery.ini` and load your save. It gives your stored items back and releases every NPC Livery dressed. Then save, quit and remove Livery.

Skip this and you may lose access to the items stored in the Wardrobe, and dressed NPCs may keep their outfits locked on.

## Translations

Livery comes in English and Japanese. To add a language, copy `Data\Interface\Translations\Livery_ENGLISH.txt` as `Livery_<LANGUAGE>.txt` and translate the text after each tab. Keep `{0}`, `{1}`... and `\n`, and save as UTF-16 LE with a byte order mark, or UTF-8.

## License

Copyright (c) 2026 Livery Contributors. Licensed under the GNU GPL v3.0 or later; see [LICENSE](LICENSE). CommonLibSSE-NG is also GPL-3.0-or-later. The SKSE Menu Framework header in `lib/extern/` is LGPL-2.1; the Jost, Oswald and Sovngarde fonts are under the SIL Open Font License; the Nordic skin's ornaments are NORDIC UI art by Dopesan, used under the permissions on its mod page; the list heading rule and the enchantment bolt are SkyUI art by the SkyUI Team, used under the permissions on its mod page (see `Data/SKSE/Plugins/Livery/textures/SKYUI-CREDITS.txt`); the item icons are SkyUI art by PsychoSteve and Jelidity, used with their permission (see `Data/SKSE/Plugins/Livery/icons/ICON-CREDITS.txt`).
