# Per-character Wardrobe, export and import

Two features, planned together:

- The Wardrobe and the chests can be one character's: a new game starts without the outfits
  made in other playthroughs.
- A setup file carries outfits, chests, custom situations, groups and the groups' rows between
  playthroughs and between users.

Not built. The groups' rows already live apart from their definitions (`group-rows.json`,
docs/npc-groups.md §4), and the first user's key ever made in a file is random
(`SituationTable::NextKeyNumber`). Once built, this file's content moves into docs/design.md
(§4, §5), CLAUDE.md §2.1, the README and the Nexus page, and this file is removed.

## 1. Aims

- A new game need not start with a full Wardrobe: armor the character has not come across
  does not show.
- Nothing the user made is lost to a death, a crash or a quit without saving: every write goes
  to a file at once, as today. The co-save holds only the playthrough's id.
- A setup made by one user is reproduced exactly by another: an automatic dressing in the
  manner of Wet and Cold, built from custom situations (rain, snow), several groups by race or
  faction (Argonians wear no rain gear), layered outfits (cloaks, hoods) and the groups' rows
  for those situations with selection chances (Nords seldom wear winter gear), is exported
  whole, and importing it into an installation that has none of it gives the same setup. The
  test: a fresh installation that imports the file and exports the same things writes the same
  file.
- The mod's page can offer such setups as optional files.

## 2. What is shared

| Data                                         | Scope                                                  |
| -------------------------------------------- | ------------------------------------------------------ |
| Situations (`situations.json`), their order  | every save                                             |
| Groups' definitions (`groups.json`), order   | every save                                             |
| Groups' rows (`group-rows.json`)             | every save; an outfit the playthrough does not see gives nothing |
| Outfits (`outfits.json`), chests (`chests.json`) | each one every character's, or one playthrough's   |
| An actor's rows (co-save)                    | one save, as today                                     |

- The definitions stay shared: a situation or group no outfit is given to does nothing, and a
  setup imported once works in every save and every new game.
- Outfit and chest ids stay unique across the installation, so no row, co-save or file ever
  names another outfit by mistake, whatever playthrough reads it.

## 3. Per-character Wardrobe

- A playthrough has an id, made at New Game and stored in a co-save record of its own; a save
  loaded without one is given one. The co-save is written even when no assignment is stored
  (`Assignments` `OnSave` returns early today).
- An outfit or chest is every character's or one playthrough's (its id in the file). The
  window shows the shared ones and the playthrough's own; a row holding an outfit the
  playthrough does not see counts it as gone (`OutfitRows::WithoutGone`), as a removed one.
- A name is unique among the outfits one playthrough sees (ASCII case ignored); two
  playthroughs may each have their own outfit of one name.
- Every outfit made before this is every character's, so nothing disappears.
- A file holding a playthrough's outfit is written as a new version, which an older Livery
  refuses (as `outfits.json` version 2 for layers), so it never writes the field away.
- A playthrough's outfits can be copied into another: the window lists the other playthroughs
  by a name kept with the id (the character's name at the last save), and a copy gets a new id.

## 4. The setup file

One JSON file in `Data/SKSE/Plugins/Livery/exports/`, written by Export, never over an existing
file.

- Export starts from what the user ticks: an outfit, a chest, a custom situation, a group with
  or without its rows. A group with its rows brings the outfits and the custom situations
  those rows hold, and the preset situations and groups they name, as they are here.
- Each thing is stored as its store keeps it, with every id and `user:<n>` key replaced by a
  name: a row names its outfits and its situation by name, a preset by its fixed key in a field
  of its own. Items stay `PieceFile::PieceRef` (plugin file name and local FormID), so an item
  whose plugin the importer lacks stays in the outfit, not loaded.
- A row keeps its outfits in order, random, the selection chances (0 included) and the items
  each outfit leaves off; a layered outfit keeps `layer` and `keepBeneath`.
- The file records the relative order of the situations and of the groups it holds, since the
  order is the priority (docs/custom-situations.md §8, docs/npc-groups.md §5).
- Not exported: a random row's current draw; an actor's rows; the Default's items not in the
  Wardrobe, which are the actor's own.

```json
{ "format": "livery-setup", "version": 1, "name": "Rain and Snow Gear",
  "situations": [ { "name": "Rain", "applyInCombat": false, "conditions": [ ... ] } ],
  "situationOrder": [ { "preset": "Cold" }, "Rain", "Snow" ],
  "outfits": [ { "name": "Fur Cloak", "layer": true, "keepBeneath": true, "pieces": [ ... ] } ],
  "groups": [ { "name": "Nords", "conditions": [ ... ],
                "rows": { "Rain": { "outfits": ["Fur Cloak"], "random": true, "chances": { "Fur Cloak": 40 } } } } ],
  "groupOrder": [ { "preset": "Everyone" }, "Nords", "Argonians" ] }
```

## 5. Import

The window lists the files in `exports/`, then the things in the chosen one, each with a tick.

- Additive: no outfit, chest, situation or group is removed. One of the same name and the same
  content is used as it is; one of the same name and other content comes in under another
  name, and the rows of the file that name it name the new one.
- An outfit or chest comes in as every character's, or as the playthrough's, as the user
  chooses on the import popup.
- A group the installation lacks comes in with its rows. A group it has, a preset included,
  gets only the rows the file holds for it, each in place of its row for that situation; its
  other rows stay.
- Order: what exists keeps its order. A situation or group that comes in is put where the
  file's relative order places it among those already there; alone, at the bottom of the list
  (the highest priority), as a new one is made. Where the existing order differs from the
  file's, the window says so.
- A row for a preset removed here is not imported, and the window says which.
- While `[Window] NpcGroups` is off, an import holding groups says so and offers to turn it on.
- Writes: after one popup naming what comes in, the files are written first (outfits,
  chests, situations, groups, rows), each read back before it is made; a refused or failed one
  changes nothing after it. Every thing is checked before the first write: names, the
  situation limit (`Situations::kMaxSituations`), an outfit's rules (CLAUDE.md §2.1: at least
  one piece, no non-playable armor).

## 6. Open

- Whether the per-character Wardrobe is a setting, off by default, and the scope a new outfit
  takes.
- A group's random row is shared: every character's members of one group draw from the same
  list, but one character's outfits may not be seen by another.
- A `uid` per setup or per thing, so a later version of a file updates what it brought instead
  of coming in beside it.
- Whether a setting names a setup file a new game imports by itself.
- The window: where Export and Import live, the lists, the strings.

## 7. Rules for CLAUDE.md §2.1, added as each part is built

- An outfit or chest is every character's or one playthrough's; a playthrough sees the shared
  ones and its own; its scope changes only by the user's choice.
- A new outfit, chest, situation or group also comes from Import, by the user's tick, under an
  unused name; an import never removes one.
- Import replaces a group's row only for a situation the file holds a row for, after the popup
  that names what comes in, and only once every earlier write took.
- Export writes only under `exports/` and never over an existing file.

High impact when built (CLAUDE.md §1): the playthrough id's co-save record and `OnSave`'s early
return, the new `outfits.json` and `chests.json` versions, and every new write to the library,
the chests, `situations.json`, `groups.json` and `group-rows.json`.
