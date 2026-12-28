# NPC groups

A group is a named set of conditions on who an NPC is (faction, sex, race, level). Every NPC
that fits wears the outfit rows (the Default and the situations) of the groups they fit, merged
per row (§5), without being assigned one by one:
every blacksmith in clothes, a hood and a cloak in the rain; every Whiterun guard in another
armor. Groups are off by default; a setting adds the Groups tab the next time the window opens.

Built and checked in game (§11): groups dress the NPCs who fit and release them (§6); the
Groups tab lists, orders, creates, edits, removes and restores them; a group is offered as
the window's target (§9). What it
builds on is in `main`: custom situations (docs/custom-situations.md, the editor and the
situation registry) and layer outfits (docs/design.md §7 Layers).

## 1. Scope

- In: non-unique NPCs (bandits, guards) as well as unique ones; conditions Faction, Sex, Race,
  Level; presets; the Groups tab; a group's outfit rows edited on the Situations page, with the
  items each outfit leaves off there (`OutfitRows::Exclusion`, §4).
- Not in the first version: any limit on what enemies may wear; factions a mod adds, beyond
  what the picker reads from the window's NPC; a faction whose hostility changes in play.
- Choosing another NPC, or a group, as the window's target: docs/target-switching.md.
- What a corpse's loot becomes: `[General] CorpseLoot` (docs/corpse-loot.md), one setting
  for everyone Livery dresses.

## 2. Names

- The feature's code: `GroupRules` (the model, a pure header), `GroupFactions` (the shipped
  factions and presets), `GroupTable` (the format of `groups.json` and `group-rows.json`, a
  pure header, as `SituationTable`), `GroupStore` (the two files), `GroupMerge` (the merged rows, a pure
  header), `GroupMembers` (the sinks and who is judged), `GroupPages.cpp` (the tab).
- The hotkey's access per kind of NPC is an access tier (`Settings::AccessTier`, `TierOf`,
  docs/design.md), so "group" means one thing.
- `CaptureWindow::PieceGroup` (the Dress page's item groups) keeps its name.

## 3. Conditions

`src/GroupRules.h`, as `SituationRules` reads: rows are ANDed, a row's values are ORed, `not`
turns the row around. The kinds describe who the NPC is and are read once per 3D load, never
polled.

| Kind    | Values                                   | Read from                          |
| ------- | ---------------------------------------- | ---------------------------------- |
| Faction | forms (`PieceFile::PieceRef`), any of    | `Actor::IsInFaction`               |
| Sex     | `male`, `female`                         | `Actor::GetActorBase()->GetSex()`  |
| Race    | forms, any of                            | `Actor::GetRace()`                 |
| Level   | a range, both ends included              | `Actor::GetLevel()`                |

- Faction rows may repeat (a Whiterun guard: `IsGuardFaction` AND `CrimeFactionWhiterun`, two
  rows); Sex, Race and Level once each.
- Level: a minimum from 1 to `GroupRules::kMaxLevel` (100) and a maximum from it to 100 or none
  (`kNoMaxLevel`), which holds for any level from the minimum up; the file keeps
  `{ "kind": "level", "not": false, "min": 10, "max": 30 }`, `max` left out for none. A level
  that changes in play (an NPC who levels with the player) is seen at their next attach or 3D
  load (§5), as any condition.
- Current Follower (`GroupFactions::kCurrentFollower`, stored as Skyrim.esm's
  CurrentFollowerFaction) holds while the NPC is the player's teammate
  (`Actor::IsPlayerTeammate`, as the hotkey's access tiers tell followers), not by the faction:
  follower mods may not use it. Read as any
  condition, so a follower taken on or dismissed is judged again at their next attach or 3D
  load (§5); a follower assigned by hand fits no group.
- A form whose plugin is not loaded stays in the file and never holds, as a situation's.
- A row with nothing selected (Sex with no value, Faction or Race with no form) is left out
  (`GroupRules::NothingSelected`); a group with no other row fits no one (`GroupRules::FitsNoOne`). A group for everyone
  holds `Sex is any of male, female`.
- Evaluation takes the sex, the race, the level and a faction predicate as plain values, so the
  tests need no engine (`test/GroupRulesTests.cpp`).

## 4. Data

Two files under `Data/SKSE/Plugins/Livery/` (`src/GroupStore.cpp`, the format in
`src/GroupTable.h`), shared by every save, read at `kDataLoaded` after `SituationStore::Load`
whatever the setting says: `groups.json`, the definitions, which hold no outfit id and so can
go to another installation as they are, and `group-rows.json`, the groups' rows, which name
library outfits by id.

`groups.json`:

```json
{
  "version": 1,
  "nextKey": 412907734,
  "groups": [
    {
      "key": "Bandits",
      "name": "Bandits",
      "color": "dwarven-gold",
      "removed": false,
      "conditions": [
        { "kind": "faction", "not": false, "forms": [{ "plugin": "Skyrim.esm", "formId": "0x01BCC0", "name": "Bandits" }] }
      ]
    },
    {
      "key": "user:412907733",
      "name": "Whiterun guards",
      "color": "snowberry-red",
      "conditions": [
        { "kind": "faction", "not": false, "forms": [{ "plugin": "Skyrim.esm", "formId": "0x086EEE", "name": "Guards" }] },
        { "kind": "faction", "not": false, "forms": [{ "plugin": "Skyrim.esm", "formId": "0x0267EA", "name": "Whiterun" }] },
        { "kind": "sex", "not": false, "values": ["female"] }
      ]
    }
  ]
}
```

`group-rows.json`:

```json
{
  "version": 1,
  "rows": {
    "user:412907733": {
      "Default": {
        "outfits": [12], "random": false,
        "excluded": { "12": [{ "plugin": "Skyrim.esm", "formId": "0x013911", "name": "Iron Helmet" }] }
      },
      "Town": { "outfits": [3, 4], "random": true, "chances": { "4": 150 } }
    }
  }
}
```

- `groups` is the window's list, top to bottom; the order is the priority (§5). A preset has a
  fixed key and a `removed` flag, a user's group `user:<n>` from `nextKey`, never reused, as
  situations.json keeps them. The first user's key ever made in the file (`nextKey` 1) takes a
  random number, 1 to 900,000,000 (`SituationTable::NextKeyNumber`, `DrawFirstKey`; situations.json
  the same), so a groups.json deleted or replaced does not hand out the key of a group whose rows
  outlived it. A `groups.json` that holds `rows` (a test build's) is refused.
- `rows` is by group key then situation key (`Situations::Name`, as the co-save's rows), written
  in key order, so a change of the list's order leaves the file as it was. A row of a group the
  list does not hold (the files parted: groups.json replaced, or a change's second write failed)
  is kept and written back, never worn or shown; an outfit removed from the library leaves it
  too. A row holds outfit ids, `random` and `chances`, the selection chances other than 100 by
  outfit id
  (docs/situation-management-ui.md §1; the object left out when there are none). No `chosen` or
  `chosenLayer` is stored: with random off the row wears the first base and the first layer on
  its list (as `OutfitRows::SetRandom` sets them when random turns off), and the group's edits
  keep at most one of each there; with random on each member keeps their own picks.
  `excluded` holds the items an outfit leaves off on the row, by outfit id, each item as a
  piece (`PieceFile::PieceRef`, plugin and FormID within it; `GroupTable::ExcludedRefs`), the
  object left out when there are none. `GroupStore` reads their FormIDs in this game's load
  order into the row (`OutfitRows::Row::excluded`) at load and after each write; an item whose
  plugin is not loaded stays in the file and is written back while its outfit stays on the
  row, and leaves with it (`GroupStore::SetRows`, `GroupTable::ForgetOutfit`). An item its
  outfit no longer holds is dropped as the file is read (in memory, written at the rows' next
  write; docs/wardrobe-edit.md §5). An outfit id the
  library no longer has stays in the file, as a co-save row keeps it, so restoring outfits.json
  brings it back; the merge reads the rows through `OutfitRows::WithoutGone`. A situation key
  the registry does not know is kept and written back.
- A group's `color` is an outfit-icon palette key (`OutfitIcons::kColors`), written for a user's
  group always and for a preset only while it differs from its colour as installed (Everyone
  bone white, Commoners jazbay blue, Guards dwarven gold, Bandits snowberry red), so a later Livery's installed colour reaches a preset the user did not
  recolour. Left out, not text, or not a key, it is a preset's as installed, bone white for a
  user's group, and the rest of the file still loads; the next write drops such a value. The
  version stays 1, so a build that ignores unknown fields keeps the groups. Duplicate copies the
  source's. Restore Presets brings a preset's colour back as installed, with a line of its own
  in its popup (`Guards: icon color reset`). An older Livery that writes the file drops the
  field; the next load here reads it as left out.
- A group's name is unique among the groups not removed, as stored or as shown (ASCII case
  ignored). A preset not renamed is stored under its key and shown in the chosen language
  (`GroupTable::DisplayName`, `StoredName`), as situations.json keeps a preset situation's. A
  preset's name as installed, its key or as shown, is kept for that preset, a removed one too
  (`GroupTable::IsReservedName`): only a name being given is refused, so a file written by hand
  that holds one still loads.
- The same load and write rules as every shared file (CLAUDE.md §2.1): `GroupStore::Load` sets
  each file's writable state once; a write goes through a temporary file and a rename
  (`PieceFile::WriteText`), comes before any change to a member, and a refused or failed one
  changes none. Every write is read back as the next load reads it before it is made, so none
  leaves a file a later session refuses. A change writes only the files whose text it changes,
  groups.json first; Duplicate and Remove may write both. When groups.json took and
  group-rows.json failed, the groups' change stays and the rows stay as that file has them (a
  group removed leaves its rows behind, a copy has none); the other order could lose a group's
  rows while the group stays. group-rows.json is read only once groups.json could be used; while
  it cannot be used, there are no rows, and Duplicate, Remove and every rows write are refused.
  After `Library::Remove` took an outfit out of the library, `GroupStore::ForgetOutfit` takes it
  off the groups' rows; a failed write there is logged and undoes nothing, as the id left on a
  row gives nothing (§5).
- Writers: the Groups tab's New popup (a name, bone white, no conditions, no outfit), its Duplicate (a
  user's group right after the source with its conditions, rows and colour, `GroupTable::Duplicate`), the tab's save of the
  user's edits (the selected group's name, colour and conditions, the order dragged in the list; one
  write, shortly after the last edit, as another group is selected, as the page is left, or
  before a popup opens), the Remove popup, Restore
  Presets' popup, the Situations page's save of the rows the user dragged outfits onto, or of
  the ticks of an outfit's details opened from a row, while a group is its target, Create and
  Apply and the Wardrobe page's Apply (with the items unticked in its list left off) and ticks
  (on the row that Apply uses, while it holds the outfit)
  while a group is its target (the group's Default, or the situation its preview wears another
  outfit for; docs/target-switching.md §7), the Dress page's ticks on that target as the page is
  left (the items of the outfit and the layer its preview shows left off on their rows), and
  Clear Group Outfits (every row of the group): the Dress page's on that target, or the Groups
  tab's on the selected group. Nothing else writes the files.

## 5. Who fits

- A group **can dress** when it is not removed, has an outfit in at least one row, and holds
  no hostile faction while the hostile setting is off (§7).
- Candidates: every actor but the player that is humanoid (`Actor::IsHumanoid`, as the hotkey
  asks), not a child, not dead, with their 3D loaded in an attached cell, and not assigned by
  hand (an assignment without a group marker). Someone assigned by hand never fits a group,
  whatever their rows hold. The hotkey's access setting gates the hotkey only and is not asked.
- An NPC fits every group that can dress and whose conditions hold. Their rows are merged per
  row (the Default and each situation) and per kind (docs/design.md §7 Layers): of the groups
  they fit, the lowest in the list holding a base in that row gives its base, and the lowest
  holding a layer gives its layer, as in the Situation List and as `OutfitRows::Resolve` and
  `ResolveLayer` walk the two apart. A guards group's Default armor and an everyone group's
  Default cloak (a layer) both reach a guard, the cloak over the armor; so does the everyone
  group's Rain.
- A merged row takes each kind's outfits, with their chances, from the group that gives that
  kind. It is random when either of those rows is; a kind from a row with random off is then
  its one outfit at the default chance, so it is always worn. A row for a situation removed or
  unknown to this session, and an outfit gone from the library, give nothing; someone whose
  merged rows hold no outfit fits no group. The merge (`GroupMerge::Merge`) takes the groups'
  rows as plain values, tested without the engine.
- When: as their cell attaches (`TESCellAttachDetachEvent`, `attached`) and at their 3D load
  (`TESObjectLoadedEvent`, `loaded`), and for the actors already loaded (`ProcessLists`'
  high and middle-high actors) after a save is loaded, after a write to either file (§4)
  took, when either setting changes, and after an outfit left the library or its layer flag
  changed (`GroupMembers::OnOutfitsChanged`); the NPC the window showed, as it closes or
  turns to another target (`GroupMembers::Reconsider`), so one the window left assigned by
  hand no more is dressed by the groups once it is closed. The events do not get everyone
  judged (§11: a guard who walks in through a load door on their own), so the situation poll
  also sweeps those actors every 2 seconds (`GroupMembers::Sweep`, from `Resume`): whoever has
  their 3D loaded in an attached cell and was not judged since they loaded waits for their
  turn like one an event named. Someone judged without their 3D is dropped and not counted as
  judged, and someone who left and comes back is new to the sweep. It runs only while the
  sinks have something to do (below) and not while the poll's task does nothing (the game
  paused, a loading or dialogue menu, the window open, a preview on); a sweep that finds
  nobody new allocates and logs nothing. Both events are needed (step 0): an NPC whose 3D
  stayed loaded while the player stepped through a door gets the attach alone, and one who
  follows the player into another cell the 3D load alone. A member is judged again at each:
  someone whose set of groups changed has the rows merged anew, and someone who fits none any
  more is released; an unchanged set does nothing, so the second of the two events for one NPC
  costs a lookup. The first time a member is judged after a load, a settings change, a write
  to either file or a change of the library's outfits, the rows are merged anew whatever the
  set: the groups' rows may have changed under them.
- The sinks: while no member is left and the feature is off or no group can dress (atomic
  flags), they return before anything else and nothing is swept (`GroupMembers::SweepDue`), so
  play without groups costs what it does today; a detach is queued only while someone is a
  member. Otherwise each puts the FormID on a
  pending list under a lock, with whether it was a detach, and queues one SKSE task; the
  events name every reference of a cell and arrive on several threads (step 0), so the task,
  on the game thread, looks the actor up and filters. An NPC already on the list takes the
  newer event: a member who steps out and back in before the task stays dressed. A task
  releases every member whose cell detached (§6), then judges those waiting in
  `Situations::DressPriority`'s order (on screen first, nearer the player first) up to the
  first NPC it dresses or releases; the rest wait for the situation poll, which judges on in
  the same way at each of its passes (`GroupMembers::Resume`; docs/design.md, Switching), and
  everyone waits while the window is open or a preview is on.
- Nobody is judged between `kPreLoadGame` and the load's end (`kPostLoadGame`, `kNewGame`),
  after Release everyone until a save is loaded, or in the uninstall mode (`[Uninstall]
  ReleaseEveryone`).

## 6. Members

A member is an ordinary assignment (`Assignments.cpp`) with the keys of the groups they fit:
its rows are those groups' rows merged (§5), with its own picks (`chosen`, `chosenLayer`) for a
random row, its Default with no outfit is their own clothes (no row has `pieces`), and the
situation poll, the locks, the death release and the trade filter treat it as any other. No HUD
message tells of a member's dressings; the log does.

- Rows changed (§4's last writer): every member of that group has the rows merged anew; the
  poll redresses those in memory, one per pass. The merged rows carry the items each outfit
  leaves off on the row of the group that gave it (`GroupMerge::Merge`), so a member is dressed
  as an actor with those rows would be; one whose worn base or layer leaves other items off now
  is dressed again in it (`Assignments::DressMember`).
- Outfit removed from the library (the Wardrobe page's Remove): `Assignments::ForgetOutfit`
  gives a member no pieces for their Default, and the members wearing it, as their Default
  too, are redressed at the window's close. Then, and after an outfit's layer flag changed,
  every member in reach has the rows merged anew, one per
  pass, and one whose rows give nothing is released.
- Group removed or no longer able to dress: its members who fit another group have the rows
  merged anew without it. The rest, and every member when the feature is turned off, are
  released: in reach one per pass; the others keep their record and are released as they
  are met again (§5's attach or 3D load), the sinks staying on while anyone is a member.
- Apply or a row edit on a member through the window makes the assignment the user's own: the
  group keys go, and no group dresses them again while it lasts. The Dress page's ticks keep
  them a member, every change in their adjustment (docs/realtime-dress.md), and so do the
  Wardrobe page's ticks of the outfit they wear now as the base or the layer
  (`CaptureWindow::MemberWear`, `SituationSave::memberTicks`, `Assignments::WearMemberTicks`):
  saved after the 0.5 s autosave delay into their adjustment, not a row, and they are dressed in
  it at once (an NPC whose 3D is not loaded at their next dressing, `WearTicksAway`); the ticks
  read what they leave off now, their rows' and their adjustment's (`MemberLeavesOff`). Those of
  any other outfit are Wear Now's choice alone. The help says the change lasts while the
  adjustment does: `Choose which items {0} wears from this outfit.` / `Changes last until the
  situation changes or {0} leaves the area.` There is no other way to
  leave someone out. Until then the Dress and Situations pages name the group under the title
  (docs/ui-redesign.md §1).
- Release everyone releases members as it releases anyone, and groups dress no one from then
  until a save is loaded, so the save made for an uninstall holds no one dressed again.
- Lifetime: a member wears Livery's items only while their cell is attached. As it detaches
  (`TESCellAttachDetachEvent`, `attached` false) a task releases them, as Unassign does, and
  their record goes; they are judged anew as it attaches again (§5). This bounds the records
  and leaves nothing on NPCs out of reach at an uninstall. The detach is the signal, not the 3D
  unload: in step 0 a guard whose 3D stayed loaded got no unload, while every NPC tried got the
  detach, and its task still found them, 3D loaded, and released them, worn and carried.
  Every member whose cell detached is released in that one task, not one per pass: their 3D
  goes some seconds later (bandits ~16 s in step 0), and one left waiting could be out of reach
  by then. A member the task cannot find keeps the items until met again, with a warning in
  the log. A dynamic member (below) in an interior can be missed by that task (§11): they keep
  the items while out of reach, and after a save no record names them, so Release everyone
  cannot reach them either.
- A member who is the player's teammate at the detach's task (`Actor::IsPlayerTeammate`: a
  follower) is not released then: every door detaches their cell, and they load in the next
  one. They are released at the first detach after they stop being one. A follower who stops
  while out of reach (left waiting until they go home) keeps the items until met again, as
  anyone assigned by hand.
- Co-save: `ASGN` v6 is unchanged and holds a member as any assignment; a save holds the
  members whose cell was attached when it was made, and followers. A record of its own,
  written after it (`GRPM` v1), names the members: entry count; per entry the actor FormID, a
  key count (32 bits) and the group keys (each as a situation key is written). A Livery that
  does not know it reads the members as assigned by hand. After a load a member is judged as
  anyone met (§5): the groups that are gone or cannot dress fit no more, the rows are merged
  anew, and a member who fits none is released.
- A member whose reference is dynamic (a FormID from `0xFF000000`) is written to neither record:
  the co-save cannot tell such ids apart. After a load they are met at attach or 3D load as
  someone new: the copies they carry from before the save and their own pieces Livery took
  off are not known any more, so their death leaves both outfits on the corpse whatever
  `[General] CorpseLoot` says (docs/corpse-loot.md).
- Another mod's distributed outfit (SPID): a member is an ordinary assignment, so the
  own-outfit guard (docs/design.md §2) holds for them. A member in a base wears none of the
  distributed items, which stay in the inventory; a layer over their own clothes goes over
  the distributed outfit; released (the detach included), they wear the distributed outfit
  again and keep nothing of Livery's. A faction SPID distributes holds for a Faction row
  from the NPC's first 3D load of a session.

## 7. Hostile factions

No relation to `PlayerFaction` marks them in Skyrim.esm (bandits, Forsworn, vampires and
necromancers have none; hostility comes from aggression), so the shipped list (§10) carries
Livery's own `hostile` flag. While the hostile setting is off:

- an NPC in any shipped hostile faction fits no group, a group without a Faction row included;
- a group holding a hostile faction (in a Faction row not turned around: Commoners' `is none
  of` row leaves them out and holds none) stays in the file and in the list, marked, and
  dresses no one; its members are released as §6 says;
- hostile presets are not offered and the faction picker lists no hostile faction.

## 8. Settings

Under Optional Features on the settings page, after Enable chests, both off by
default (`Settings::NpcGroups`, `Settings::HostileGroups`, safe from any thread). The window
reads them as it opens, as `ItemChests`; groups read them as they dress.

- `[Window] NpcGroups`, `Enable NPC groups`: adds the Groups tab and the groups in the target
  dropdown, and lets groups dress. Off: members are released (§6); `groups.json` is kept.
- `[Window] HostileGroups`, `Include hostile NPCs`: §7. Indented under the first and greyed
  while it is off. With it every corpse of a member yields Livery's outfit unless
  `[General] CorpseLoot = Original` (docs/corpse-loot.md).
- Turning either on or off takes effect at once (§5, §6), Restore default settings included
  (`GroupMembers::OnSettingsChanged`).

## 9. Window

- **Groups tab** (`Page::kGroups`, `src/GroupPages.cpp`, a new `Theme::TabIcon` in
  sarrai-common), shown with `Request::offersGroups`, never with `saveOnly`: two columns, as
  wide as the Situations page's. On the left the Group List label, its help (?) saying which
  group wins and that a grip drags; the list, top to bottom, each group dragged by its grip
  to another place, its row and the drag's ghost the group's two figures in its colour (the
  right figure with 20% black); a click selects a group, another click on it lets it go. On the right the
  selected group's editor, or a line saying to select one. Under the editor's conditions,
  Clear Group Outfits at the right end of a line of its own (greyed while the group has no
  outfit; the Dress page's popup and write, on the selected group), then Dress and Set
  Situations centred, `Duplicate` at that line's left end and Remove at its right end (Remove:
  a popup naming how many NPCs it dresses now and, for a preset, what Restore Presets brings
  back). Under both columns `New Group...` (the line icon; the popup is the name field with no label, the figures
  opening the colour popup, bone white as it opens; the new group
  is selected, `OutfitList::createdGroup`) centred, Restore Presets (?) at the row's right end. Duplicate has no popup: once the page's edits are saved, the copy (`Request::onGroupDuplicate`,
  `GroupStore::Duplicate`) is a user's group right after the source, a preset included, with its
  conditions and rows, named `X - Copy`, `X - Copy 2`, ... (`ExampleMod::CopyName` among the
  names shown, never a preset's); being lower, it takes the source's members, in the same
  outfits. The copy is selected. The same figures name the group on Remove, Clear Group Outfits
  and the Dress page's discard-changes popup, on the Dress and Situations titles while a group
  is the target, in the target dropdown, on the member line, and on Apply to the group. The
  Groups tab, the page heading and New Group... stay the line icon. A
  group that cannot dress says why at its row's right end, greyed (no outfit, no condition
  with something selected (`GroupRules::FitsNoOne`), hostile setting off). The handlers write first, then judge the NPCs again
  (`GroupMembers::OnGroupsChanged`), and end with `SetOutfits`, as the chests'.
- **Save**: the order and the selected group's name, colour and conditions are saved as they are
  edited, in one write (`Request::onGroupsSave`, `GroupStore::Apply`): `kAutosaveDelay` after
  the last edit as the Situations page saves, as another group is selected (the selection
  follows once the write took), as the page is left, or before a popup opens. No save is made
  while the name's field is being typed in or holds a name that cannot be kept (empty, taken,
  reserved); selecting another group, leaving the page or opening a popup then gives the group
  its own name back, with no message, and saves the rest. After a refused or failed write the edits stay
  with the reason shown; selecting or leaving again gives them up.
- **Group editor** (`src/GroupEditor.cpp`), the right column: the icon and name with no label (the figures in the
  group's colour; a click opens the colour popup, OK on a change saved as the name is), `Applies` over the
  conditions as edited in one sentence, a clause per row in order joined as a situation's Applies
  line (`In Guards or Stormcloaks, not in Thalmor, female, Nord or Imperial, level 10 to 30.`;
  `level 10 or higher`, negated `below level 10`; the forms by the names the boxes show), plain
  text with no links, a row with nothing selected `Faction (nothing selected)` greyed after a
  warning mark, `-` with no row; then the conditions, in
  the condition editor's look (a box per row; `The NPC is in` / `is not in` / `is in any of` /
  `is in none of` for a faction, `is` / `is not` / `is any of` / `is none of` for Sex and
  Race, `The level is between` / `not between` with two dropdowns, 1 to 100, the second with
  `Max` (no maximum) first, a bound chosen past the other taking it along; forms with ×,
  `Add Faction...` / `Add Race...`; `Add Condition...`, Sex, Race and Level greyed once
  held; Faction or Race opens its picker instead, and its row joins last on the picker's Add,
  with the forms ticked, nothing joining when it closes without Add, `GroupForm::pickerNewKind`;
  a row with nothing selected has the situations' warning mark after its heading), the
  conditions in an area that scrolls to keep the window's height. A
  name taken or reserved turns the field red as it is typed, with the reason under it; the
  group's own name always stays. Under the conditions, `Dress` and `Set Situations`, each
  with its icon: the window's target becomes the group (docs/target-switching.md §4) and the
  window shows that page. The drawing is the tab's own over `GroupRules`, with the parts it shares
  with the Situations page (`src/ConditionParts.cpp`: the operator dropdown, the values
  dropdown over `ValueOption`s, the form list's frame, the box). The situation kinds are not
  extended: a group's kinds never reach situations.json or `Situations::RowHolds`.
- **Pickers**: a picker popup (`src/FormPicker.cpp`, `DrawFormPicker` over a
  `FormPickerSource`: search, options, tick rows, the count line, Clear All, Add) is the Add
  spell popup's structure; a faction and a race source join the spells'.
  - Factions: the shipped list (`GroupFactions::kShipped`: Current Follower, §10's picker
    factions, the hostile ones, offered only with the setting, and Commoners' DLC soldiers,
    each under a label in the chosen language), the factions the window's NPC is a member of
    (`Actor::VisitFactions`, the last rank 0 or above) by their `TESFullName`, and the
    factions the existing groups hold. A faction with no name, or on
    `GroupFactions::kNotOffered` (§10), is not offered; one a group holds is still shown
    there, nameless as its plugin and FormID. Read at Open. No history is kept.
  - The factions go section by section (`GroupFactions::Section`): Current Follower; the
    soldiers (Guards, Raven Rock guards, Imperial Legion, Penitus Oculatus, Stormcloaks,
    Thalmor); the guilds (Companions, College of Winterhold, Thieves Guild, Dark Brotherhood,
    Khajiit caravans, Dawnguard); the holds; the jobs; the hostile ones; then those not
    shipped. The holds, the jobs, the hostile ones and those not shipped are ordered by their
    labels as shown (`_stricmp`, so by bytes past ASCII), the soldiers and the guilds as
    listed here. With nothing typed in the search, a gap of a quarter of a row parts two sections
    (`FormPickerSource::Section`).
  - When the window's NPC (the actor in view for a group target) is not the player, the
    factions offered that they are in come first, a line under them and no gap among them,
    in the same order: the shipped ones under their labels, Current Follower while they are
    the player's teammate, then the others (`GroupFormChoice::npc`,
    `FormPickerSource::ListedFirst`). For the player, none comes first.
  - Races: the playable races (`TESRace` `kPlayable`) and the races the existing groups hold,
    read at Open.
  - A hover gives the form's editor ID when the game keeps one, and its plugin and FormID.
- **Target**: with `offersGroups`, the target dropdown in the title of the Situations page and
  of the Dress page lists the groups not removed under its actors
  (docs/target-switching.md §3). On a group, the Situations page's rows shown and saved are
  the group's (§4), through a handler of its own; a random row's die draws the preview's pick
  anew (docs/target-switching.md §7), Refresh previews the actor in view anew for the situations
  that apply to them now, there is no note on the Default's own items, and the texts that name the
  NPC name the group (the Apply popup's question for the Default says `this group`). The items
  an outfit leaves off on the group's rows change as an actor's do: by the ticks of an outfit's
  details opened from a row, by the Wardrobe page's ticks and its Apply with them, and by the Dress
  page's ticks (docs/target-switching.md §7). Create and Apply
  and the Wardrobe page's Apply give the group's Default, or the situation its preview wears
  another outfit for (§4); the Dress page's ticks dress nobody, its Update updates the outfit
  the preview wears, and Clear Group Outfits takes every outfit off the group's rows. A group is
  previewed on the actor in view from the moment it is the target, and the Dress page lists
  that actor's items (docs/target-switching.md §6, §7).
  The target group renamed on the Groups tab, by its editor or Restore Presets, is
  named anew at once (`OutfitList::targetName`); removed there, the window turns back to the
  actor it opened on, as the dropdown would, or says why when it cannot take them.

## 10. Shipped factions and presets

`src/GroupFactions.h`, read from the plugins on 2026-11-20, 2026-11-24 and 2026-11-29 (editor
ID, local FormID).

The hostile factions (§7):

| Faction            | Plugin         | FormID |
| ------------------ | -------------- | ------ |
| BanditFaction      | Skyrim.esm     | 01BCC0 |
| ForswornFaction    | Skyrim.esm     | 043599 |
| NecromancerFaction | Skyrim.esm     | 034B74 |
| VampireFaction     | Skyrim.esm     | 027242 |
| WarlockFaction     | Skyrim.esm     | 026724 |
| SilverHandFaction  | Skyrim.esm     | 0AA0A4 |
| DLC2CultistFaction | Dragonborn.esm | 034FBC |

- Dragonborn's Reavers are in BanditFaction.
- Dawnguard's DLC1VampireFaction (the Volkihar court) is not hostile: that depends on the side
  the player takes.

The presets, in the installed order, top to bottom (the lowest that fits gives a row, §5). Each
key is the preset's name in English until the user renames it; each condition is one row:

| Key       | Condition                  |
| --------- | -------------------------- |
| Everyone  | Sex is any of male, female |
| Commoners | Faction is none of (below) |
| Guards    | IsGuardFaction             |
| Bandits   | BanditFaction (hostile)    |

- Commoners: the friendly NPCs who are neither soldiers nor nobles, for rain and cold layers over
  town folk. Its row lists the hostile factions; the soldiers' IsGuardFaction,
  CWImperialFaction, CWSonsFaction, ThalmorFaction, PenitusOculatusFaction, Dawnguard.esm's
  DLC1HunterFaction (003375, the Dawnguard) and Dragonborn.esm's DLC2RavenRockGuardFaction
  (0195AD); and the court's JobJarlFaction, JobStewardFaction, JobCourtWizardFaction and
  JobHousecarlFaction, as no faction marks the nobility.
- Everyone wins over none, for rain and cold layers over every NPC; Commoners over Everyone
  alone.
- A preset has no outfit, so it dresses no one until the user gives it one.

The factions the picker never offers (§9, `GroupFactions::kNotOffered`), read from the plugins'
English names on 2026-11-29: those named by the developers' notes or quest codes, which say
nothing of who an NPC is. They are spell effects (Charm Faction), dialogue factions (`Guard
Faction (for dialogue)`, the `Dialogue Faction for ... Guards` of seven holds' guards, two of them
named Falkreath's), switches for the AI and scripts (`Put in this faction to get WI follower
comments`), the civil war's machinery (`NPC faction (creates hostility to enemy)`,
`Whiterun Guard Neutral Faction`, forts, allies, field commanders), the crime factions of the
sides and of the Thieves Guild (CrimeFactionThievesGuild, 10A794, added on 2026-11-30), whose
members are in the shipped Imperial Legion, Stormcloaks and Thieves Guild, relations to a party or the
player, and a quest's own (MQ101, TG02, the Dark Brotherhood's contracts). Factions only
creatures are in are left out.

The picker's shipped factions (§9, `GroupFactions::kShipped`, each with a label among the
`LIVERY_STRINGS` texts), besides the hostile ones and Commoners' DLC soldiers, are these
Skyrim.esm factions:

| Faction                    | FormID |
| -------------------------- | ------ |
| CurrentFollowerFaction     | 05C84E |
| IsGuardFaction             | 086EEE |
| CWImperialFaction          | 02BF9A |
| PenitusOculatusFaction     | 02584B |
| CWSonsFaction              | 02BF9B |
| ThalmorFaction             | 039F26 |
| CompanionsFaction          | 048362 |
| CollegeofWinterholdFaction | 01F259 |
| ThievesGuildFaction        | 029DA9 |
| DarkBrotherhoodFaction     | 01BDB3 |
| KhajiitCaravanFaction      | 0EB091 |
| CrimeFactionEastmarch      | 0267E3 |
| CrimeFactionFalkreath      | 028170 |
| CrimeFactionHaafingar      | 029DB0 |
| CrimeFactionHjaalmarch     | 02816D |
| CrimeFactionPale           | 02816E |
| CrimeFactionReach          | 02816C |
| CrimeFactionRift           | 02816B |
| CrimeFactionWhiterun       | 0267EA |
| CrimeFactionWinterhold     | 02816F |
| JobApothecaryFaction       | 05091C |
| JobBardFaction             | 053514 |
| JobBlacksmithFaction       | 05091D |
| JobCourtWizardFaction      | 05091E |
| JobFarmerFaction           | 051591 |
| JobHousecarlFaction        | 05091F |
| JobInnkeeperFaction        | 05091B |
| JobJarlFaction             | 050920 |
| JobLumberjackFaction       | 051595 |
| JobMerchantFaction         | 051596 |
| JobMinerFaction            | 051597 |
| JobPriestFaction           | 05159A |
| JobStewardFaction          | 050922 |

## 11. Implementation order

Each step is a branch from `main`, built, checked and merged before the next.

0. Done in game: (a) Release everyone with a dressed NPC out of reach takes Livery's items off
   them, worn and carried, as they are met again; (b) the events and the lifetime of §5 and §6,
   from a debug log on a branch that is not merged (`debug/unload-release`). Not tried: a
   dynamic reference.
1. Done: the access tier rename (§2).
2. Done: `GroupRules.h` (the conditions), `GroupFactions.h` (the hostile factions and the presets),
   `GroupTable.h` (the file's format), their tests, and `GroupStore` with its load at
   `kDataLoaded`. No text a player sees. Checked by `ctest` and the log's load line.
3. Done: the two settings (§8), stored and shown.
4. Fitting and members (§5, §6), in two branches, each checked in game with a `groups.json`
   written by hand:
   - 4a. Done: the sinks, the pending list, the tasks, the merge, the group keys, the co-save
     record, the hold after Release everyone. Checked: bandits and guards dressed, a guard who fits an everyone group too
     wearing both groups' rows, someone assigned by hand left alone, a save and a load.
   - 4b. Done: the release paths: the detach, a follower kept, a group removed or unable to
     dress, the feature turned off, an outfit removed from the library or its layer flag
     changed. Checked: members released as the player leaves and dressed again on return,
     one per second; a follower dressed through doors; nothing left on anyone after Release
     everyone; the feature and the hostile setting turned off; a member's outfit removed in
     the Wardrobe. A trip through a door releases and dresses again: the loading screen puts
     the detach and the attach in separate tasks.
5. Done: the shared editor parts and the picker (§9), behavior unchanged. Checked: the Edit
   situation popup's conditions and the Add spell popup as before, in Vanilla and Nordic too.
6. The window's groups, in three branches; each adds its texts to `LIVERY_STRINGS` with their
   Japanese lines:
   - 6a. Done: `GroupStore`'s writes (Create, Apply of names, conditions and order, Remove,
     RestorePresets, ForgetOutfit) over `GroupTable`'s edits, their tests, and the Wardrobe's
     Remove taking the outfit off the groups' rows. Checked: a bandit whose group's outfit was
     removed wears Everyone's; groups.json untouched when no row held the outfit.
   - 6b. Done: the Groups tab: the list and its order, `New Group...`, Remove, Restore Presets,
     why a group cannot dress, the presets' names shown in the chosen language and kept for
     them. Checked: the tab and its icon in the three skins, the presets in Japanese, a taken
     or reserved name refused as it is typed, the order kept after the window opens again,
     Remove and Restore Presets, a removed group's members released after the close.
   - 6c. Done: the group editor, the faction and race pickers, the factions' labels shown
     in the chosen language. Checked: names and conditions edited and written, NPCs dressed and
     released by the new conditions, the pickers (no nameless faction, no Charm Faction),
     the hostile setting, taken and reserved names. The Japanese texts are checked later.
7. A group as the window's target (docs/target-switching.md §10 step 5), in two branches:
   - 7a. Done, checked in game: the groups in the target dropdown, `GroupStore::SetRows`, and
     the group's window: the actor in view's items, Preview on #{Name}, the Situations page
     showing and saving the group's rows.
   - 7b. Done: Apply, Create and Apply and the Wardrobe page's Apply give the group's Default
     (docs/target-switching.md §7).
     Checked: the Wardrobe page's Apply, the Dress page's Apply (a matching outfit, its popup,
     the Save page for no match), Create and Apply, the members dressed after the close.
8. Done: docs/design.md and CLAUDE.md §2.1's `groups.json` rules. The README and the Nexus
   page are written with the release that ships groups.
9. Built, in-game check open: the Groups tab in two columns (§9): the editor in the right
   column in place of a popup, its edits saved as they are made, `Dress` and `Set Situations`.
10. Built, in-game check open: the items an outfit leaves off on a group's rows (§4
    `excluded`): set by the Situations page's outfit details, the
    Wardrobe page's Apply and the Dress page's ticks on a group target, carried to the members
    by the merge (§6) and shown by the group's preview.
11. Built, in-game check open: the rows in `group-rows.json` apart from `groups.json` (§4),
    and the first user's key ever made a random number.

Checked in game 2026-11-28, from a debug log on a branch that is not merged
(`debug/group-checks`):

- A dynamic member met again after a load (a `PlaceAtMe` NPC) was dressed with no copy added.
- A task queued at the detach found the dynamic members outdoors (an encounter's, `PlaceAtMe`
  ones after a load), but twice not a `PlaceAtMe` one in Dragonsreach after a load:
  `LookupByID` gave nothing. Met again seconds later, the same FormID was dressed with no new
  lock: the same NPC, still wearing Livery's items (§6).
- Leveled guards fit `IsGuardFaction`; unique NPCs fit `CrimeFactionWhiterun`; a leveled NPC's
  `GetActorBase()->GetSex()` seemed to match the sex shown (bandits of both sexes, by eye).
- The pending list costs little: the largest attach (Whiterun, 164 events) spent 30 µs in the
  sinks and 7 µs sorting the lists; judging and dressing one NPC take 0.1–0.2 ms.
- No two SKSE tasks ran at once in about 450 (docs/design.md §6).

Checked in game 2026-12-03 and 2026-12-04 (runtime 1.6.1170, SPID 7.3.3, `main` at 1ec021c):

- Whiterun guards with a distributed outfit: a group with a base, a group with a layer only,
  the group's conditions removed, the feature turned off, Release everyone, doors and a load
  went as §6 says; no item worn twice, nobody undressed, nothing of Livery's left after a
  release.
- The pickpocket menu of such a member listed none of Livery's copies.
- A faction distributed to Whiterun guards (`Faction = 0x1F259~Skyrim.esm|Whiterun Guard`)
  was offered by the picker and dressed them at their first 3D load after a game restart.
- Leveled guards are in their hold's crime faction: two groups of `IsGuardFaction` and
  `CrimeFactionWhiterun` / `CrimeFactionRift` dressed each hold's guards apart.
- `CorpseLoot = Original`: a `PlaceAtMe` bandit killed with no load between left the original
  outfit alone; one killed after a save and a load left both outfits (§6).

Seen in livery.log 2026-12-16 (`main` at 1976d12, Whiterun guards, the window closed):

- Three guards who came into the loaded area on their own, through a load door as far as the
  user could tell, were dressed after neither event in 74 s and 2 min of play, and at once
  when the window closed on them (`Reconsider`). Whether no event names such an NPC or one
  does before their 3D is not known; `TESMoveAttachDetachEvent` is not sunk.
- A member left the loaded area with no detach event and was not released: they keep
  Livery's items until judged again.

Checked in game 2026-12-16 (`fix/group-arrivals-sweep` at 42a0a17):

- The sweep (§5) dressed guards who walked in on their own with the window never opened
  (`NPC groups: N loaded NPC(s) not judged yet wait for their turn`, then `Dressed ... as a
  member`).

Still to check:

- Whether a respawned leveled NPC keeps its reference with another sex or race.
- Whether a dynamic member in an interior can be released at the detach through the event's
  own reference, kept until the task runs, where `LookupByID` gives nothing.
