# Improvement batch, December 2026 (plan)

Decided 2026-12-01. Steps 1 to 8 are in main (merged 2026-12-02, built, checked in game in sessions 1 and 2). Each step is its own branch, needs the CLAUDE.md §1 approval (per file)
before any edit, and ends with a build and `ctest`. Function names below are where the work
starts; line numbers are left out because they move.
Player-facing English below is approved wording; Japanese lines are written with each step.

In-game checks are kept to as few game sessions as possible; steps are stacked on the previous
step's unmerged branch for this. Two sessions are planned:

- Session 1: steps 1 to 6 together, plus the two fact checks the last steps rest on, made with a
  trial build: step 7's "an NPC guarded with no piece stays undressed" and step 8's "does NPC AI
  take the weapon out again at once". These two go first in the session. The trial build
  (branch `debug/trial-nothing-weapons` on step 6's, never merged) serves the whole session: its
  F7 and F8 do nothing until pressed.
- Session 2: steps 7 and 8.

Each session's checklist is one list ordered by place in the game and includes the open checks of
earlier work (docs/design.md §8).

README and the Nexus page are updated once, after the last step.

## Order

| Step | Content | Weight |
| --- | --- | --- |
| 1 | Tooltips on the Dress page's Add links, not-loaded tooltip, Groups button row | light |
| 2 | Scroll bar over nested lists, layer icon on the Layered Outfit heading (sarrai-common) | light |
| 3 | Group member line under the Dress and Situations titles | light to medium |
| 4 | Duplicate Outfit, Duplicate Group | heavy (new library write) |
| 5 | Missing items popup on saving an outfit | heavy (changes §2.1) |
| 6 | Enable situations, Show notifications (settings page) | heavy |
| 7 | Nothing (wear nothing) on a row, Unequip All on the Dress page | heavy (dressing, new record state) |
| 8 | Unequip weapons per situation | heavy (situations.json version 3) |

## 1. Small window changes

**Add links' tooltips** (`DrawCountLink`, `DrawPieceCount` in `src/CaptureWindow.cpp`): today a
tooltip shows only for a greyed link's reason. Add, in the normal state:

- Add from Wardrobe...: `Choose an outfit from the Wardrobe and add its items to the list.`
- Add from Chest...: `Add a chest's items to the list.`

**Not-loaded tooltip** (the Wardrobe page's count line, `kItemsSelectedUnloaded` and, for a group
target, `kItemsCountUnloaded` in `src/OutfitPages.cpp`): hovering the line lists the items that
are not loaded, under their plugin's name as a heading. `outfits.json` keeps a name per piece
(`PieceRef::name`); an entry without one shows its FormID. The window gets only a count today
(`ExistingOutfit::unloadedPieces`), so `ExistingOutfit` gains the list (plugin, name), filled
where `Library::LoadedPieces` is called in `src/Plugin.cpp`. Step 5 reuses this list.

**Groups button row** (`DrawGroupButtons`, `src/GroupPages.cpp`): now Remove at the left end,
[New Group...] [Exit] centred, Restore Presets (?) at the right end. Becomes: left end free for
Duplicate Group (step 4), [New Group...] [Exit] centred, Remove at the right end, and
Restore Presets (?) at the right end of a new line above the row. The list loses one line of
height. The Situations page keeps Restore Presets on its button row.

## 2. sarrai-common changes

Made in `../sarrai-common` (its `CLAUDE.md` applies), then the submodule is bumped here. Tableau's
bump stays deferred.

**Scroll bar over nested lists.** The fading bar shows only while its own window is the hovered
one (`UpdateScrollbarFade`, `Theme.cpp`). A list nested in a scroll area takes the hover while the
wheel still scrolls the area, so the area scrolls with no bar. Affected: the Groups page's
conditions (`Theme::BeginScrollArea("conditions")`, `src/GroupEditor.cpp`) over its Faction and
Race lists, and the Edit situation popup's conditions (`src/SituationPage.cpp`) over its Place and
Spell lists. No other region nests a child in a scrolling child. Fix: the hover test counts a
child window of the region too.

**Layer icon.** The Layered Outfit heading in the Dress page's list (`kGroupWornLayer`, `GroupIcon`
in `src/CaptureWindow.cpp`) uses `kDressedForm` like every worn group. Add a `HeadingIcon` for the
layer: the two stacked diamonds of the outfit icon's layer badge (`DrawIconBadge`, file-local in
`Theme.cpp`), drawn as a line drawing in the text colour like the other heading icons. `GroupIcon`
returns it for the layer group.

## 3. Group member line

A member (`Assignments::MemberGroups` returns a non-empty list) gets one line:
`Dressed as a member of {0}`, `{0}` the group's name with the people icon.

- Dress page: under the existing summary line.
- Situations page: as the title's subtitle (it has none today).
- The group shown is the one that gives the base worn now; with no base, the one that gives the
  layer. Nothing records the source: `GroupMerge::Merge` picks, per row, the lowest group in the
  list holding a base (or layer). Add a function beside it that returns that group for the
  member's worn row, called only while the window builds its summary (`DescribeAssignment`,
  `src/Plugin.cpp`). No cost in normal play.
- The line goes away once the actor is the user's own: the Dress page's Apply and the Situations
  page's row save call `LeaveGroups`. A tick on the Dress page stores nothing, so the Dress page
  hides the line itself while it has unapplied changes, keeping its room so the list does not
  move under the mouse.
- The Dress page's two-line subtitle is a sarrai-common overload of `BeginHeadingDropdown`.

## 4. Duplicate Outfit, Duplicate Group

Both follow Duplicate Situation: no popup, the copy is named `X - Copy`, `X - Copy 2`, ...
(`ExampleMod::CopyName`), and is selected afterwards.

**Duplicate Outfit** — a link at the left end of the Wardrobe page's button row
(`DrawManageButtons`, `src/OutfitPages.cpp`; Apply to... and Exit stay centred, Remove at the
right end).

- New `Library::Duplicate(id, name)`: copies the stored outfit as it is (every `PieceRef`, pieces
  that are not loaded included, icon, layer, keepBeneath) under a new id and an unused name.
  `Library::Create` cannot do this: it takes armor forms, so pieces that are not loaded would be
  dropped. Same refusals and write order as `Create` (unwritable file, name taken; write first).
- With unsaved edits on the page, Discard changes / Keep editing comes first, as before another
  outfit is selected; the copy is of the saved outfit.
- CLAUDE.md §2.1 gains this path as a way a new outfit is made.

**Duplicate Group** — a link at the left end of the Groups page's button row.

- New `GroupStore::Duplicate(sourceKey, name)`: a user group with the source's conditions and its
  rows (every `StoredRow` of the source under the new key), placed right after the source in the
  list (`GroupTable::AddUser` only appends, so an insert-after variant is needed). A preset can be
  duplicated; the copy is a user's group. Same commit rules as `GroupStore::Create`.
- The window needs a request callback and a "created group" selection, which the New group flow
  does not have today.

## 5. Missing items popup

Shown before every save that updates an existing outfit holding pieces whose form is not found
(plugin not loaded, or the item gone from a loaded plugin). The five update paths: the Wardrobe
page's Save popup, the unsaved-changes alert's Save Changes, the Wardrobe page's Apply popup with
unsaved edits, the Save page's Update tab, the Apply popup's Update.

- Title: `Missing items`
- Body: `Some items in this outfit are from plugins that are not loaded.`
- List: the items under their plugin's name as a heading (step 1's list).
- Buttons: `Remove` (tooltip `Remove them from {0}.`, `{0}` the outfit), `Keep` (tooltip
  `Keep them until the plugin is enabled again.`), `Back`.
- Remove or Keep goes on to the path's existing confirmation; Back returns to the page.
- The choice is not remembered: the popup shows at each save of such an outfit.
- `Library::Update` gains an argument that drops the pieces not found instead of keeping them.
  CLAUDE.md §2.1's "pieces from plugins that are not loaded stay in it" becomes: they stay unless
  the user chose Remove on this popup.
- The line `kUnloadedItemsStay` is taken out of the confirmation popups (the Update confirm in
  `src/CaptureWindow.cpp`, the change lines in `src/OutfitPages.cpp`).
- HUD: Keep shows the existing "... stay in it" message, Remove the plain updated one.
- Chests are out of scope (autosave, no confirmation).

## 6. Settings

**Enable situations** — `[Situations] Enable=1`, label `Enable situations`, default on.

- Off: `Situations::Evaluate` returns nothing applicable. It is the only source of "the situations
  now" (hand assignments, group members, the player, the poll, the member preview, the Situations
  page's colours), so everyone resolves to the Default, and with no Default to their own clothes.
  No data changes; on again restores the dressing.
- At a flip, queue one SKSE task that calls `Situations::SeeAnew()`; the poll then redresses the
  loaded actors at its usual pace.
- The Situations tab stays and stays editable while off, with one line saying situations are off
  in the settings.
- Unequip weapons (step 8) does not fire while off.

**Show notifications** — label `Show notifications`, default on.

- Off: the two `Notify` wrappers (`src/Assignments.cpp`, `src/Plugin.cpp`) show nothing; the log
  line stays. The existing situation-change option is greyed while off.
- Kept even when off, since they answer a hotkey press that opens no window: `kHudNotReady`,
  `kHudWindowUnavailable`, the refusal text for a target, `kHudLoadSaveFirst`, `kHudUninstallMode`.

## 7. Nothing, Unequip All

**Nothing on a row.** A built-in entry, not a library outfit (`outfits.json` never holds it; the
library still refuses an empty outfit).

- A reserved id outside the library's range stands for it in `OutfitRows::Row::outfits`, as a
  base. The Situations page lists it first in its outfit list as a fixed, draggable entry
  `Nothing`. Random selection and Selection Weight treat it like any base. It may sit on the
  Default too. A layer still goes on over it.
- Every "is it in the library" filter must let it through: `OutfitRows::WithoutGone`, `LiveRows`
  (`src/Assignments.cpp`), `GroupMerge::Merge`'s `InLibrary`, the page's `IndexOfOutfit`.
- The co-save keeps ids only, so no record format changes are expected; `groups.json` rows keep
  ids the same way.
- Built (branch `feat/nothing-outfit`): the reserved id is `OutfitRows::kNothing` (0xFFFFFFFF);
  the dressing state is `wornOutfit` Nothing with no new record field (design.md §2). Nothing
  ignores `[General] UnusedSlots`; a group target gets no Unequip All; the player has everything
  taken off once, with no guard.
- Checked in game 2026-12-01 (trial build): an NPC kept guarded with no piece, their outfit copies
  locked, stays undressed through 3D loads, fast travel and a trade menu; a cuirass given in trade
  stays off, and Livery's later checks found nothing to take off.

**Unequip All** — a text link under the Dress page's "n of n items selected" line, tooltip
`Unequip every item.` (the tooltip is there to show it is a button). It unticks every item and
nothing else. Apply with no tick, greyed today (`kNeedPiece`), then puts Nothing on the row the
actor wears now. Armor only; the list holds no weapons.

## 8. Unequip weapons

A per-situation flag, default off, not offered for the Default.

- Checkbox `Unequip weapons` in the Edit situation popup's settings that always show
  (`DrawSituationSettings`, beside Random Outfit), not beside Allow during combat, which shows
  only with Custom situations on.
- Stored in `SituationRules::Rules`, in `situations.json`. An older build drops unknown members on
  a rewrite, so the file is written as version 3 only while a flag is set.
- Fires once, at the moment the situation becomes the one worn (`WearFor` after `Redress`, when
  `worn` changed to a flagged situation). A situation with no outfit on the actor's row is
  never the one worn, so the flag does nothing for that actor; Nothing on the row is worn, so
  it fires.
- Takes off what both hands hold: weapons, a torch, a shield (`Actor::GetEquippedObject`,
  `ActorEquipManager::UnequipObject`). Spells are left: there is no unequip call for them.
- Built (branch `feat/unequip-weapons` on step 7's): `SituationRules::Rules::unequipWeapons`;
  situations.json version 3 (`SituationTable::UnequipsWeapons`), version 2 again with every flag
  off; `Dressing::UnequipHands`. User decisions: the flag is part of the rules, so Restore
  Presets lists a preset with it on as `conditions reset` and turns it off; a group's member
  dressed from the Default into a flagged situation (`DressMember`) fires too; not while the
  actor is in combat; the player too. The checkbox sits under Random Outfit (above Selection
  Chances), with custom situations off too. Tooltip: `On: Each time this situation begins, the
  weapons, shield or torch in hand are unequipped.` / `Spells stay equipped.`
- Checked in game 2026-12-01 (trial build): after the unequip an NPC stays unarmed at idle (34 s
  seen) and draws the weapon again for combat; after a 3D load they are still unarmed
  (2026-12-02). The flag unequips once, as the situation becomes the one worn.
- After session 2: a dressing from the window that changes the worn situation to a flagged one
  (`Refresh`, `Change`) unequips too, and the flag turned on for a situation worn now unequips
  its wearers as the window closes or switches target (`Assignments::UnequipWeaponsWornFor`).

## Session 1 checks

Load a save (no New Game) and first check that `Livery.log`'s build line names
`debug/trial-nothing-weapons`. Two game starts; each list is in the order it is walked, the
step in brackets. Steps 1 to 6 are on branches `feat/window-small-changes`,
`feat/nested-scrollbar-layer-icon` (sarrai-common branch of the same name),
`feat/group-member-line` (sarrai-common `feat/heading-subtitle-lines`),
`feat/duplicate-outfit-group`, `feat/missing-items-popup`,
`feat/settings-situations-notifications`.

### Start 1: every plugin loaded

Fact checks, first (a follower Livery dresses, then any armed NPC):

- (7) F7 with the crosshair on the follower: every item they wear comes off, HUD
  `Livery trial: ...`. They stay undressed through a 3D reload (leave them behind through a load
  door and come back), fast travel, and a cuirass given in the trade menu. The log's `Trial:`
  lines say what each take-off took; none repeats every few seconds. F7 again: their outfit goes
  back on.
- (8) F8 on an armed NPC: what both hands hold comes off; F8 about 10 s later logs what they
  hold then (taken out again or not). The same as combat starts near them, and after their 3D
  reload.

Settings page (SKSE Menu Framework, Livery):

- (6) `Enable situations` and `Show notifications` on by default, with their hover text;
  `Show situation notifications` indented under `Show notifications` and greyed while it is off.
  Restore default settings turns both on.
- (6) The existing `Livery.ini` gains `[Situations] Enable` and `[General] ShowNotifications`
  with their comments.

In Whiterun, the window on a group's member (NPC groups on; a guard who fits two groups, one
with an outfit on its Default):

- (3) The Dress page shows `Dressed as a member of #{Group}.` under the summary line and the
  Situations page as its subtitle, the group after the people icon. With two fitting groups, the
  one whose outfit they wear (the lower one in the Group List); with the lower one giving only a
  layer, the base's group.
- (3) Dress page: a changed tick blanks the line and the list stays where it was; ticking back
  shows it again.
- (3) Modern, Vanilla and Nordic: the gap between the two lines and down to the page; Nordic's
  rule under the second line.
- (1) Groups page: Restore Presets (?) at the right end of its own line above the buttons,
  greyed with its reason while the presets are as installed, its help on the (?), its popup;
  Remove at the button row's right end, greyed with no group selected; with many groups, the
  list and the editor end level above Restore Presets' line.
- (2) Groups page with a long condition list holding Faction and Race rows: the wheel over a
  row's list scrolls the conditions and shows their scroll bar, which stays while the mouse is
  over the area.
- (4) Groups page: `Duplicate Group` at the button row's left end, greyed with no group
  selected. On a user's group with outfits: the copy right below it, selected, with its
  conditions, and the Situations page on the copy's target shows the same rows; on a preset
  (Guards): a user's copy named `Guards - Copy`. A member of the source shows the copy's name in
  the Dress page's member line.
- (4) A name being typed in the group editor, then Duplicate Group: the edit is saved first and
  the copy is named after the new name.
- (3) Apply on the Dress page, or a row edit on the Situations page: the line goes from both
  pages.

The window on the follower:

- (3) An NPC assigned by hand, the player and a group target: no member line.
- (1) Add from Wardrobe... and Add from Chest... on the Dress page and the Edit page: their
  hover text, and the greyed reason instead while greyed (empty Wardrobe, no chest).
- (1) The chest editor's two links: their own hover text (put in the chest), and
  `No other chests.` while greyed.
- (2) Dress page with a layer worn: the `Layered Outfit` heading has the two-diamond icon, crisp
  and centred on the line in Modern, Vanilla and Nordic; the chest editor's list shows it too.
- (4) Wardrobe page: `Duplicate Outfit` at the button row's left end, clear of
  `Apply to #{Name}` with a long name, greyed with `Select an outfit.` while none is selected.
  Pressed on a layer with Keep items beneath and an icon of its own: `X - Copy` appears selected
  with the same icon, flags and items; `outfits.json` holds both; HUD
  `Livery: saved X - Copy (n items).`. Again on the source: `X - Copy 2`.
- (4) With unsaved edits on the Wardrobe page: Discard changes / Keep editing first; Discard
  copies the outfit as saved, Keep editing copies nothing.
- (design.md §8) The Wardrobe page's Save popup lists `Layered outfit: on` / `off` and
  `Keep items beneath: on` / `off` as changed.
- (2) The Edit situation popup with Place and Spell rows: the wheel over a row's list scrolls the
  conditions and shows their scroll bar, which stays while the mouse is over the area.

An NPC Livery does not dress:

- (design.md §8) Apply of a layer alone: their own clothes stay on beside it.

Still in Whiterun (the follower with a Town outfit and a Default, the player with a Town outfit,
an NPC whose only outfit is for Town):

- (6) `Enable situations` off: the follower and the player change to their Default within a few
  polls; the NPC with only a Town outfit goes back to their own clothes. The Situations page
  shows `Situations are disabled in the settings.` over its columns, and its rows can still be
  edited and saved. On again: the Town outfits come back.
- (6) `Show notifications` off: Apply on the Dress page shows no HUD message (the log has it);
  the hotkey on an NPC whose access is Off still shows its refusal; with
  `Show situation notifications` on, a situation change shows no message.

The player, last:

- (design.md §8) The window on the player: the left-hand weapon is back in hand after a
  shield's preview ends.
- (6) Release everyone (the window closed) with `Show notifications` off: its result still
  shows.
- (design.md §8) Quickload with the window open: the save loads, the window is closed, and
  Livery works after it (the hotkey opens the window).

### Start 2: one plugin disabled in MO2

An outfit and a chest holding an item of that plugin:

- (6) The settings page shows the two settings as start 1 left them.
- (1) Hovering the count line lists the item under its plugin's name, on the Wardrobe page, the
  Situations page's outfit details, the Load page (outfit and chest), the Update tab's Current
  Items and the chest editor's In Chest. A line with no such item shows no tooltip.
- (4) Duplicate Outfit on that outfit: the copy has the same not-loaded count.
- (5) One change made each time. `Missing items` with the item under its plugin's name, the
  hover text of Remove (names the outfit) and Keep, before: the Wardrobe page's Save (then
  `Save changes?`, with no `... stay in it.` line), its Apply to #{Name} with unsaved edits
  (then the not-carried alert or `Apply outfit?`), the unsaved-changes alert's Save Changes
  (Exit with edits), the Save page's Update (then `Replace items?`, no `... stay in it.` line)
  and, on the Dress page, after the Apply popup's Update.
- (5) Keep: `outfits.json` still holds the item, HUD `... stay in it.`; Remove: the item is gone
  from `outfits.json`, HUD the plain `Livery: updated X (n items).`, the count line has no
  `not loaded`.
- (5) Back (and Escape) on each: nothing written; the page as it was. After the alert's Save
  Changes, Back stays on the Wardrobe page; after the Dress page's alert's Apply, Back stays on
  the Dress page.
- (5) The Wardrobe page's Save that takes unticked items out (`Remove items from the outfit?`):
  asked once, before it; that popup's Apply to #{Name} asks no more.
- (5) An outfit with every item loaded: no popup on any of these paths.

## Session 2 checks

Load a save (no New Game); `Livery.log`'s build line names `feat/unequip-weapons` (it holds
steps 1 to 8).

Checked 2026-12-02: every item below passed but two of step 8, changed since (step 8's
section): an outfit put on Town's row in town dressed the follower without the unequip, and the
flag turned on for the situation worn did nothing until a load. The user's changes after it:
Nothing in the names' colour wherever an outfit's name is, and `Nothing` capitalised on the HUD.
To check on the build with these:

- In town, an outfit dragged onto Town's row: the follower's hands are emptied with the
  dressing.
- Unequip weapons turned on for the situation worn now: their hands are emptied as the window
  closes.
- Nothing in the summary line and in the Apply popup: in the names' colour, with no icon.
- HUD: `Livery: Lydia now wears Nothing for Home.`

### Step 7

The window on a follower Livery dresses (an outfit on their Default and on Town):

- Situations page: `Nothing` first in the Outfit List whatever the search and the sort, no
  icon (the name starts at the icon column), hover `Wear no armor or clothing.`; a click on it
  shows no details; the count line counts the library's outfits alone.
- Nothing dragged onto Home (or any row), saved: in that situation every worn item comes off,
  HUD `Livery: Lydia now wears Nothing for Home.`; the Dress page's summary
  `Wearing Nothing for Home.`.
- Nothing on a random row beside an outfit: Selection Chances lists it as a base; the dice pick
  it at times.
- A layer on a row whose base is Nothing: the layer alone is worn, nothing beneath.
- Dress page: `Unequip All` at the left end of `Add from Chest...`'s line (its own line with
  chests off), hover `Unequip every item.`; it unticks every item and the preview follows.
- Dress page, no item ticked: Apply's hover `Unequip every item Lydia wears.`; Apply gives
  Nothing to the row worn now (the popup asks first when it replaces an outfit), HUD ending
  `Undressed now` (`Undressed now for Town` for a situation); a layer worn comes off too. Apply
  again: greyed, `Already worn as is.`.
- Kept in Nothing: through a 3D reload (leave them behind through a load door and come back),
  fast travel and a cuirass given in the trade menu, they stay undressed.
- A group as the window's target: no Unequip All, and Apply greyed with no tick.
- The player: Apply with no tick takes everything off once; equipping an item by hand
  afterwards stays on (no guard).
- Nothing on the Default of a follower, then the Default's outfit dropped back on: their
  outfit goes on again.

### Step 8

Checked 2026-12-02 (log): with Unequip weapons on Town, `situations.json` became
`"version": 3` with `"unequipWeapons"` on all 10 entries, and a follower changing to the Town
outfit had their hands emptied at once (`Unequipped 1 item(s) in FF00082E's hands for Town`);
group members dressed for the Default were left alone.

A follower with a Town outfit, armed, out of combat; the Town situation's Edit situation popup:

- `Unequip weapons (?)` under Random Outfit, its hover text; not on the Default's popup; with
  `Enable custom situations` off too.
- Unticked again: `situations.json` back to `"version": 2` with no `unequipWeapons` field.
- In town after the unequip: they stay unarmed and draw a weapon for a fight; after the fight,
  back in Town, no unequip while in combat.
- The player in a flagged situation: the weapon or torch in hand comes off once as it begins;
  a spell in hand stays.
- Right after a 3D load (leave the follower behind through a load door and come back, in
  town): they stay unarmed; the flag does not fire then.
- Restore Presets with only the flag changed on a preset: `Town: conditions reset`, and the
  flag is off after it.
- A group's member (NPC groups on) newly dressed in a flagged situation: their hands emptied.
