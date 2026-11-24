# NPC groups

A group is a named set of conditions on who an NPC is (faction, sex, race). Every NPC that fits
wears the outfit rows (the Default and the situations) of the groups they fit, merged per row
(§5), without being assigned one by one:
every blacksmith in clothes, a hood and a cloak in the rain; every Whiterun guard in another
armor. Groups are off by default; a setting adds the Groups tab the next time the window opens.

Not built. What it builds on is in `main`: custom situations (docs/custom-situations.md, the
editor and the situation registry) and layer outfits (docs/design.md §7 Layers). Step 0 of §11
is done.

## 1. Scope

- In: non-unique NPCs (bandits, guards) as well as unique ones; conditions Faction, Sex, Race;
  presets; the Groups tab; a group's outfit rows edited on the Situations page.
- Not in the first version: items left off per row (`OutfitRows::Exclusion`) for a group's rows;
  what a corpse's loot becomes; any limit on what enemies may wear; factions a mod adds, beyond
  what the picker reads from the window's NPC; a faction whose hostility changes in play.
- Choosing another NPC, or a group, as the window's target: docs/target-switching.md.

## 2. Names

- The feature's code: `GroupRules` (the model, a pure header), `GroupFactions` (the shipped
  factions and presets), `GroupStore` (`groups.json`), `GroupPages.cpp` (the tab).
- `Settings::NpcGroup`, `AccessOf`, `kNpcGroups` and `GroupOf` (the hotkey's access per kind of
  NPC, docs/design.md "group") are renamed to an access tier (`Settings::AccessTier`, ...) in a
  change of their own before anything else, so "group" means one thing.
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

- Faction rows may repeat (a Whiterun guard: `IsGuardFaction` AND `CrimeFactionWhiterun`, two
  rows); Sex and Race once each.
- A form whose plugin is not loaded stays in the file and never holds, as a situation's.
- A group with no row fits no one. A group for everyone holds `Sex is any of male, female`.
- Evaluation takes the sex, the race and a faction predicate as plain values, so the tests need
  no engine (`test/GroupRulesTests.cpp`).

## 4. Data

`Data/SKSE/Plugins/Livery/groups.json` (`src/GroupStore.cpp`), shared by every save, read at
`kDataLoaded` after `SituationStore::Load` whatever the setting says.

```json
{
  "version": 1,
  "nextKey": 2,
  "groups": [
    {
      "key": "Bandits",
      "name": "Bandits",
      "removed": false,
      "conditions": [
        { "kind": "faction", "not": false, "forms": [{ "plugin": "Skyrim.esm", "formId": "0x01BCC0", "name": "Bandits" }] }
      ]
    },
    {
      "key": "user:1",
      "name": "Whiterun guards",
      "conditions": [
        { "kind": "faction", "not": false, "forms": [{ "plugin": "Skyrim.esm", "formId": "0x086EEE", "name": "Guards" }] },
        { "kind": "faction", "not": false, "forms": [{ "plugin": "Skyrim.esm", "formId": "0x0267EA", "name": "Whiterun" }] },
        { "kind": "sex", "not": false, "values": ["female"] }
      ]
    }
  ],
  "rows": {
    "user:1": {
      "Default": { "outfits": [12], "random": false },
      "Town": { "outfits": [3, 4], "random": true, "chances": { "4": 150 } }
    }
  }
}
```

- `groups` is the window's list, top to bottom; the order is the priority (§5). A preset has a
  fixed key and a `removed` flag, a user's group `user:<n>` from `nextKey`, never reused, as
  situations.json keeps them.
- `rows` is apart from the definitions, by group key then situation key (`Situations::Name`,
  as the co-save's rows), so the rows alone can move to the co-save later. A row holds outfit
  ids, `random` and `chances`, the selection chances other than 100 by outfit id
  (docs/situation-management-ui.md §1; the object left out when there are none). No `chosen` or
  `chosenLayer` is stored: with random off the row wears the first base and the first layer on
  its list (as `OutfitRows::SetRandom` sets them when random turns off), and the group's edits
  keep at most one of each there; with random on each member keeps their own picks. Items left
  off are not stored (§1). An
  outfit id the library no longer has is dropped at load (`OutfitRows::WithoutGone`); a
  situation key the registry does not know is kept and written back.
- A group's name is unique among groups (ASCII case ignored).
- The same load and write rules as every shared file (CLAUDE.md §2.1): `GroupStore::Load` sets
  the writable state once; a write goes through a temporary file and a rename
  (`PieceFile::WriteText`), comes before any change to a member, and a refused or failed one
  changes none. `Library::Remove` takes the outfit off the groups' rows too, after its own
  write.
- Writers: the Groups tab's New popup (a name, no conditions, no outfit), the editor's save of
  the user's edits (name, conditions), a drag in the list (order), the Remove popup, Restore
  Presets' popup, the Situations page's save of the rows the user dragged outfits onto while a
  group is its target, and the Dress page's Apply and Create and Apply while a group is its
  target (the group's Default; docs/target-switching.md §7). Nothing else writes the file.

## 5. Who fits

- A group **can dress** when it is not removed, has an outfit in at least one row, and holds
  no hostile faction while the hostile setting is off (§7).
- Candidates: every actor but the player that is humanoid (`Actor::IsHumanoid`, as the hotkey
  asks), not a child, not dead, and not assigned by hand (an assignment without a group
  marker). Someone assigned by hand never fits a group, whatever their rows hold. The hotkey's
  access setting gates the hotkey only and is not asked.
- An NPC fits every group that can dress and whose conditions hold. Their rows are merged per
  row (the Default and each situation) and per kind (docs/design.md §7 Layers): of the groups
  they fit, the lowest in the list holding a base in that row gives its base, and the lowest
  holding a layer gives its layer, as in the Situation List and as `OutfitRows::Resolve` and
  `ResolveLayer` walk the two apart. A guards group's Default armor and an everyone group's
  Default cloak (a layer) both reach a guard, the cloak over the armor; so does the everyone
  group's Rain.
- A merged row takes each kind's outfits, with their chances, from the group that gives that
  kind. It is random when either of those rows is; a kind from a row with random off is then
  its one outfit at the default chance, so it is always worn. The merge takes the groups' rows
  as plain values, tested without the engine.
- When: as their cell attaches (`TESCellAttachDetachEvent`, `attached`) and at their 3D load
  (`TESObjectLoadedEvent`, `loaded`), and for the actors already loaded
  (`ProcessLists::ForEachHighActor`) after a save is loaded, after a write to `groups.json`
  took, and when either setting turns on. Both events are needed (step 0): an NPC whose 3D
  stayed loaded while the player stepped through a door gets the attach alone, and one who
  follows the player into another cell the 3D load alone. A member is judged again at each:
  someone whose set of groups changed has the rows merged anew, and someone who fits none any
  more is released; an unchanged set does nothing, so the second of the two events for one NPC
  costs a lookup.
- The sinks: while the feature is off, or no group can dress and no member is left (one
  atomic flag), they return before anything else, so play without groups costs what it does
  today. Otherwise each puts the FormID on a pending list under a lock and queues one SKSE
  task; the events name every reference of a cell and arrive on several threads (step 0), so
  the task, on the game thread, looks the actor up and filters. One member is dressed per
  task; the rest wait for the next.

## 6. Members

A member is an ordinary assignment (`Assignments.cpp`) with the keys of the groups they fit:
its rows are those groups' rows merged (§5), with its own picks (`chosen`, `chosenLayer`) for a
random row, its Default
with no outfit is what they wore when they fitted (`defaultPieces`), and the situation poll,
the locks, the death release and the trade filter treat it as any other.

- Rows changed (§4's last writer): every member of that group has the rows merged anew; the
  poll redresses those in memory, one per second.
- Group removed or no longer able to dress: its members who fit another group have the rows
  merged anew without it. The rest, and every member when the feature is turned off, are
  released: in reach one per task; the others keep their record, marked for release, and are
  released as they are met again (§5's attach or 3D load).
- Apply or a row edit on a member through the window makes the assignment the user's own: the
  group keys go, and no group dresses them again while it lasts. There is no other way to
  leave someone out.
- Release everyone releases members as it releases anyone, and groups dress no one from then
  until a save is loaded, so the save made for an uninstall holds no one dressed again.
- Lifetime: a member wears Livery's items only while their cell is attached. As it detaches
  (`TESCellAttachDetachEvent`, `attached` false) a task releases them, as Unassign does, and
  their record goes; they are judged anew as it attaches again (§5). This bounds the records
  and leaves nothing on NPCs out of reach at an uninstall. The detach is the signal, not the 3D
  unload: in step 0 a guard whose 3D stayed loaded got no unload, while every NPC tried got the
  detach, and its task still found them, 3D loaded, and released them, worn and carried.
- A member who is the player's teammate at the detach (`Actor::IsPlayerTeammate`: a follower)
  is not released then: every door detaches their cell, and they load in the next one. They
  are released at the first detach after they stop being one. A follower who stops while out
  of reach (left waiting until they go home) keeps the items until met again, as anyone
  assigned by hand.
- Co-save: `ASGN` v6 is unchanged and holds a member as any assignment; a save holds the
  members whose cell was attached when it was made, and followers. A record of its own,
  written after it, names the members: entry count; per entry the actor FormID, a key count
  and the group keys (each as a situation key is written). A Livery that does not know it reads
  the members as assigned by hand. At load, a key whose group is gone or cannot dress is
  dropped and the rows merged anew; an entry with no key left marks the member for release.
- A member whose reference is dynamic (`TESForm::IsDynamicForm`) is written to neither record:
  the co-save cannot tell such ids apart. After a load they are met at attach or 3D load as
  someone new.

## 7. Hostile factions

No relation to `PlayerFaction` marks them in Skyrim.esm (bandits, Forsworn, vampires and
necromancers have none; hostility comes from aggression), so the shipped list (§10) carries
Livery's own `hostile` flag. While the hostile setting is off:

- an NPC in any shipped hostile faction fits no group, a group without a Faction row included;
- a group holding a hostile faction stays in the file and in the list, marked, and dresses no
  one; its members are released as §6 says;
- hostile presets are not offered and the faction picker lists no hostile faction.

## 8. Settings

Under Optional Features on the settings page, both off by default, read when the window opens
as `ItemChests` is (labels and tooltips to settle before the build):

- `[Window] NpcGroups`: adds the Groups tab and the groups in the target dropdown, and lets
  groups dress. Off: members are released (§6); `groups.json` is kept.
- `[Window] HostileGroups`: §7. Greyed while the first is off.

## 9. Window

- **Groups tab** (`Page::kGroups`, `src/GroupPages.cpp`, a new `Theme::TabIcon` in
  sarrai-common), shown with `Request::offersGroups`, never with `saveOnly`. The list, top to
  bottom, each group dragged by its row to another place (the order, saved shortly after the
  drop as the Situations page saves); `New Group...` (a name, as the New situation popup),
  Edit, Remove (a popup naming how many NPCs wear it now), Restore Presets. A group that
  cannot dress shows why (no outfit, no condition, hostile setting off). The handlers write
  first and end with `SetOutfits`, as the chests'.
- **Edit group popup**: the name and the conditions, in the condition editor's look (a box per
  row, `is` / `is not` / `is any of` / `is none of`, forms with ×, `Add Condition...`). The
  drawing is the tab's own over `GroupRules`; the parts it shares with the Situations page
  (the operator dropdown, the values dropdown, the remove cross, the box) move out of
  `SituationPage.cpp`'s file scope in a change of their own, with no change in behavior. The
  situation kinds are not extended: a group's kinds never reach situations.json or
  `Situations::RowHolds`.
- **Pickers**: the Add spell popup's structure (search, tick rows, the count line, Clear All,
  Add) becomes a picker over a name, a form and an icon, in a change of its own with no change
  in behavior, then lists factions and races too.
  - Factions: the shipped list (§10; hostile ones only with the setting), the factions of the
    window's NPC (`Actor::VisitFactions`; `TESFullName`, else the plugin and the FormID, as
    the engine keeps no editor ID for a faction), and the factions the existing groups hold.
    No history is kept.
  - Races: the playable races (`TESRace` `kPlayable`), read at Open.
- **Target**: with `offersGroups`, the target dropdown in the title of the Situations page and
  of the Dress page lists the groups not removed under its actors
  (docs/target-switching.md §3). On a group, the Situations page's rows shown and saved are
  the group's (§4), through a handler of its own; there is no dice or reroll, no note on the
  Default's own items, and the texts that name the NPC name the group. Live Preview shows a
  group only on the actor in view, and the Dress page lists that actor's items
  (docs/target-switching.md §6, §7).

## 10. Shipped factions and presets

`src/GroupFactions.h`: plugin, local FormID, Livery's label (a `LIVERY_STRINGS` text), the
`hostile` flag. Skyrim.esm, read from the file on 2026-11-20 (editor ID, FormID):

| Faction                                   | FormID   | Hostile |
| ----------------------------------------- | -------- | ------- |
| BanditFaction                             | 0001BCC0 | yes     |
| ForswornFaction                           | 00043599 | yes     |
| NecromancerFaction                        | 00034B74 | yes     |
| VampireFaction                            | 00027242 | yes     |
| SilverHandFaction                         | 000AA0A4 | yes     |
| IsGuardFaction                            | 00086EEE |         |
| ThalmorFaction                            | 00039F26 |         |
| PenitusOculatusFaction                    | 0002584B |         |
| CWImperialFaction                         | 0002BF9A |         |
| CWSonsFaction                             | 0002BF9B |         |
| CompanionsFaction                         | 00048362 |         |
| CollegeofWinterholdFaction                | 0001F259 |         |
| DarkBrotherhoodFaction                    | 0001BDB3 |         |
| KhajiitCaravanFaction                     | 000EB091 |         |
| CrimeFactionWhiterun                      | 000267EA |         |
| CrimeFactionEastmarch                     | 000267E3 |         |
| CrimeFactionFalkreath                     | 00028170 |         |
| CrimeFactionHaafingar                     | 00029DB0 |         |
| CrimeFactionHjaalmarch                    | 0002816D |         |
| CrimeFactionPale                          | 0002816E |         |
| CrimeFactionReach                         | 0002816C |         |
| CrimeFactionRift                          | 0002816B |         |
| CrimeFactionWinterhold                    | 0002816F |         |
| JobBlacksmithFaction                      | 0005091D |         |
| JobInnkeeperFaction                       | 0005091B |         |
| JobMerchantFaction                        | 00051596 |         |
| JobApothecaryFaction                      | 0005091C |         |
| JobCourtWizardFaction                     | 0005091E |         |
| JobHousecarlFaction                       | 0005091F |         |
| JobJarlFaction                            | 00050920 |         |
| JobStewardFaction                         | 00050922 |         |
| JobFarmerFaction                          | 00051591 |         |
| JobLumberjackFaction                      | 00051595 |         |
| JobMinerFaction                           | 00051597 |         |
| JobPriestFaction                          | 0005159A |         |
| JobBardFaction                            | 00053514 |         |

- Which of these ship, their labels and the presets (Bandits, Forsworn, Guards, Blacksmiths,
  Innkeepers, ... each with its conditions and no outfit) are settled at step 2 of §11, with
  Dawnguard.esm and Dragonborn.esm read the same way.
- A preset has no outfit, so it dresses no one until the user gives it one.
- Candidate preset, decided with the rest: Everyone (`Sex is any of male, female`), for rain and
  cold layers over every NPC.

## 11. Implementation order

Each step is a branch from `main`, built, checked and merged before the next.

0. Done in game: (a) Release everyone with a dressed NPC out of reach takes Livery's items off
   them, worn and carried, as they are met again; (b) the events and the lifetime of §5 and §6,
   from a debug log on a branch that is not merged (`debug/unload-release`). Not tried: a
   dynamic reference.
1. The access tier rename (§2).
2. `GroupRules.h` and its tests (a new file in `CMakeLists.txt`'s test list), `GroupFactions.h`
   with the presets, `GroupStore` and its load at `kDataLoaded`. Checked by `ctest` and the
   log's load line.
3. The two settings (§8).
4. Fitting and members (§5, §6), in two branches, each checked in game with a `groups.json`
   written by hand:
   - 4a. The sinks, the pending list, the tasks, the merge, the group keys, the co-save
     record. Checked: bandits and guards dressed, a guard who fits an everyone group too
     wearing both groups' rows, someone assigned by hand left alone, a save and a load.
   - 4b. The release paths: the detach, a follower kept, a group removed or unable to dress,
     the feature turned off, Release everyone, `Library::Remove`. Checked: members released as
     the player leaves and dressed again on return, a follower dressed through doors, nothing
     left on anyone after Release everyone, the feature turned off.
5. The shared editor parts and the picker (§9), behavior unchanged.
6. The Groups tab, the Edit group popup, the pickers.
7. A group as the window's target (docs/target-switching.md §10 step 5), after that spec's
   steps 1 and 2 (the target dropdown).
8. Texts into `LIVERY_STRINGS` with their Japanese lines; docs/design.md, the README and the
   Nexus page; CLAUDE.md §2.1 gains the `groups.json` rules.

To check while building step 4:

- A dynamic member met again after a load wears locked copies and has no record: dressing
  them must not add copies.
- Whether a respawned leveled NPC keeps its reference with another sex or race.
- Whether leveled guards are in their hold's crime faction for `Actor::IsInFaction`.
- Whether `GetActorBase()->GetSex()` is the sex shown for a leveled NPC.
- The cost of the pending list while a cell attaches (every reference raises both events).
- Whether a task queued at the detach still finds a dynamic member.
- Whether two SKSE tasks can run at once: in step 0 they ran on several thread IDs, around
  loading screens too, while every game-thread contract assumes one at a time.
