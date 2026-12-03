# Per-playthrough data, export and import

Two changes that ship together:

- The Wardrobe, the chests and the groups' outfit rows belong to one playthrough instead of
  every save.
- An export file carries outfits, chests, custom situations, groups and one target's rows
  between playthroughs and between users.

Not built. Written on 2026-12-03 against `main` at `22a7654`, which has neither NPC groups
(docs/npc-groups.md) nor the finished custom situations: their code on the Windows PC was not
read. Find the functions and files named here again in the current code before building, and
keep to this file's rules where they differ. Once built, its content moves into docs/design.md
(§4, §5), CLAUDE.md §2.1, the README and the Nexus page, and this file is removed.

## 1. Aims

- A new game starts with an empty Wardrobe and no chests: armor the character has not come
  across does not show.
- Nothing the user made is lost to a death, a crash or a quit without saving: every write
  goes to a file at once, as today. Nothing is stored in the co-save but an id.
- Loading an older save of the same playthrough shows what was made after it. Accepted.
- Users exchange what they set up; the mod's page can offer situations as optional files.

## 2. Per-playthrough data

- A playthrough has an id, made at New Game and stored in the co-save (a record of its own).
  Every save descended from that new game has it.
- Its files are in `Data/SKSE/Plugins/Livery/wardrobes/<id>/`: `outfits.json`, `chests.json`
  and the groups' rows (§6), each in today's format with today's load and write rules
  (CLAUDE.md §2.1): the writable state set once per load, a temporary file and a rename, the
  write before any change to a row.
- Outfit and chest ids are per playthrough. Nothing shared by every save may hold one.
- Shared by every save, as today: `situations.json`, the groups' definitions in `groups.json`
  (names, conditions, order), `Livery.ini`.
- The library, the chests and the groups' rows are loaded when a save is loaded or a new game
  starts, not at `kDataLoaded`, and emptied on revert. `situations.json` and the groups'
  definitions still load at `kDataLoaded`, first.
- A file is created at its first write, so a playthrough with no outfit has no folder.

## 3. Saves made before this

- A save with no playthrough id uses the files in `Data/SKSE/Plugins/Livery/` itself
  (`outfits.json`, `chests.json`, the groups' rows) and keeps writing them. Its rows' outfit
  ids stay right, and nothing is converted or copied.
- Downgrade: a Livery that does not know the id record would read the root `outfits.json`
  for a save whose rows name another file's ids. The co-save must be made unreadable to it
  (a new `ASGN` version, or as the code allows) for a save that has an id.
- A crash before a new game's first save leaves a folder no save names. Import lists the other
  playthroughs' folders as sources (§5), which recovers it.

## 4. The export file

One JSON file in `Data/SKSE/Plugins/Livery/exports/`, holding any of five kinds:

| Kind             | Holds                                                                  | Imported into                         |
| ---------------- | ---------------------------------------------------------------------- | ------------------------------------- |
| Outfit           | name, items, icon, layer flags                                         | this playthrough's Wardrobe           |
| Chest            | name, items                                                            | this playthrough's chests             |
| Custom situation | name, conditions, Allow during combat                                  | `situations.json`                     |
| Group            | name, conditions; never its rows                                       | `groups.json`                         |
| Rows             | one target's rows: per situation the outfits, random, selection chances, items left off, the layer chosen | the window's target (NPC, player or group) |

- No outfit id, chest id, `user:<n>` situation key or group key leaves an installation: they
  collide between users. Inside the file a row names its outfits and situations by name;
  import gives each new thing a new id or key. A preset is named by its fixed key.
- An export of rows always includes the outfits on them and the custom situations they are
  for. An export of a custom situation alone is that part alone.
- An export of rows also records the Situation List as it bears on them: the order of the
  situations used, and the conditions of each, a preset's edited ones included (§5).
- Not exported: a random row's current draw; the Default's items not in the Wardrobe
  (`defaultPieces`), which are the actor's own.
- Items are stored as the library stores them (plugin file name and local FormID,
  `PieceFile::PieceRef`), so an item whose plugin the importer lacks stays in the outfit, not
  loaded.
- Export never overwrites an existing file.
- The mod's optional files are export files holding custom situations.

## 5. Import

The window lists the files in `exports/` and the other playthroughs' folders, then the things
in the chosen one, each with a tick.

- Additive: no existing outfit, chest, situation or group is changed or removed. One of the
  same name and the same content is used as it is; one of the same name and other content
  comes in under another name.
- An imported custom situation becomes a user's situation, editable; a later version of the
  file it came from changes nothing already imported.
- Rows are an assignment path. After a popup that names the target, the files are written
  first (outfits, then situations); a refused or failed write changes no row. Then the
  target's rows are replaced whole by the file's, so the target is as it was when exported.
- The Situation List, by default: what exists stays as it is. A custom situation the list
  lacks is put where the file's order places it among the ones already there. Where the
  existing order differs from the file's, the window says so. A row for a preset removed here
  is not imported, and the window says which.
- The Situation List, with a tick the user sets: the order, the presets' conditions and their
  removed state are made the file's too, after a popup saying this changes every character in
  every save. Open (§7).
- Order within the list is priority, so the same rows under another order dress differently:
  between two playthroughs of one installation the list is the same and rows alone reproduce
  the target; between users only the tick does.

## 6. Order of work

1. In the update that ships NPC groups: move the groups' rows out of `groups.json` into a
   file of their own beside it, with the same writers and rules. Nothing else. A `groups.json`
   that shipped with rows in it would hold shared definitions and one playthrough's rows
   together for good.
2. The update after, in this order: the playthrough id and folder (§2, §3); export and import
   of outfits and chests; of custom situations and groups; of rows. A new game's empty
   Wardrobe is only a loss without import, so §2 does not ship without the first of them.

## 7. Open

- Whether the tick that makes the Situation List the file's (§5) is in the first version.
- Whether a setting names an export file that a new game imports by itself. Without it a new
  game starts empty, which is the aim (§1).
- The name of the groups' rows file (`group-rows.json` here).
- The window: where Export and Import live, the lists, the strings.

## 8. Rules for CLAUDE.md §2.1, added as each part is built

- The library and the chests are one playthrough's, the files chosen by the co-save's id; a
  save without one uses the root files.
- A new outfit or chest also comes from Import, by the user's tick, under an unused name; an
  import never changes or removes an existing one.
- A situation or group is also created by Import, with an unused name; the Situation List's
  order, a preset's conditions and removed state change by Import only with the tick and its
  popup.
- A target's rows are replaced by an import of rows only after the popup that names the
  target, and only once every file write took.
- Export writes only under `exports/` and never over an existing file.

High impact when built (CLAUDE.md §1): the co-save record and version, the init order (the
library's load moving off `kDataLoaded`), and every new write to the library, the chests,
`situations.json` and `groups.json`.
