# Wardrobe page and Edit page

Each edit happens where its reach is plain. The Wardrobe page's details column holds the target's
own settings for an outfit, the Edit page edits the outfit itself, and the Dress page dresses the
target. Both editing places save as they go, so neither has a Save button. Ships with 1.4.0.

This file has what the two pages do; how they look (fonts, icons, places, the widgets) is in
docs/outfit-management-ui.md §4.

## 1. Roles

| Place | Edits | Reaches |
|---|---|---|
| Wardrobe page, details column | the target's settings for the outfit: the items it leaves off (`EXCL`) | the target only |
| Edit page | the outfit itself: name, icon, items, designated items, layer flags | everyone who wears it |
| Dress page | what the target wears | the target only |

- An act never changes meaning through a later act.
- The reach of an edit is known before it is made (tooltips name it).
- An outfit's definition, the target's settings for it and what they wear are kept apart.
- Saving and wearing are separate acts: editing or saving never tells anyone to wear something.
- New features go to the place whose reach they have.

## 2. Wardrobe page

### 2.1 Details column

Top to bottom:

```text
[Outfit icon] Outfit name

ITEMS FOR {target}            (help: tooltip)
[x] Item A
[ ] Item B
...

Duplicate        [ Edit... ]        Remove

[             Wear Now             ]
```

- The column only shows the outfit's name and icon. They change on the Edit page (§3), which also has
  the layer flags and the line of items not loaded with Clean Up.
- `Edit...` opens the Edit page, the ticks waiting saved first; greyed for an outfit with none of its
  pieces loaded (`None of this outfit's items are loaded.`), which only Remove tidies.
- `Duplicate`: no popup. The selected outfit as stored is copied (`Request::onManageDuplicate`,
  `Library::Duplicate`) under `X - Copy`, `X - Copy 2`, ... (`ExampleMod::CopyName` among the
  library's names), and the copy is selected and shown on the preview. HUD: `kHudSaved`.
- `Remove`: docs/outfit-management-ui.md §5.
- The column has nothing unsaved, so leaving never asks.

**A base and a layer together.** The outfit list holds one selected base and one selected layer
at once, both rows shown selected (`ManageForm::paired` holds the one the column does not show).

- The column shows the outfit clicked last. A click on the outfit it shows deselects that one, and
  the other selected one, if any, takes the column. A click on the other selected one moves the
  column to it; both stay selected. A click on any other outfit selects it in place of the
  selected one of its kind and shows it.
- The preview: a layer over the selected base; a layer alone over what the target wears now; a
  base alone as before; with none, what they wear now.
- Each outfit keeps its own ticks while the column shows the other, and they are saved on their
  own rows as in §2.2. Wear Now's choice of ticks stays until the page is left, also across a
  write that leaves the outfit off the row they are for.
- Selections stay while the search hides their rows. A keyboard or controller press on a row acts
  as a click: there is one focus, never a second cursor.
- Open in Wardrobe selects the outfit alone. An outfit removed lets the other take the column.

### 2.2 Item ticks

- The list chooses which of the outfit's items the target wears; the outfit never changes from
  here. The last ticked item cannot be unticked.
- A row names the item it stands for, with its marks (`ChoiceRowsOf`): for an outfit the target
  wears, the one they wear for it; for an item it leaves off, or an outfit they do not wear, the
  one wearing it puts on (`WornItemOf`, by what the outfit designates). Its name is the one the
  player gave it, else the armor's (`ItemName`), and the list sorts by it; with no item, the
  armor's name and only its own enchantment (a copy goes on). The Situations page's outfit
  details name the item likewise. None of this where the window lists no real items (a group, an
  NPC whose 3D is not loaded, Save only).
- The row a tick writes is the row Wear Now uses (§2.3, `TickRow`); the ticks start as that row
  leaves them. While the outfit is on that row (`SavesManageTicks`, `OutfitRows::Holds`), the ticks
  save the row's `EXCL` 0.5 s after the last one (`kAutosaveDelay`), and at once as another outfit
  is selected, a category's Edit is clicked, Duplicate or Edit... is pressed, or the page is left
  (`SaveManageTicks`): one `RowEdit` through `Request::onSituationsSave`, as the Situations page
  saves an outfit's details. A target who wears the outfit now is redressed by it at once; the
  page keeps its look while it saves (`quietSave`). No other row is ever touched: an outfit that
  leaves the helmet off on Castle and is worn with Wear Now on the Default keeps the helmet off for
  Castle only.
- While the outfit is not on that row, the ticks are Wear Now's choice: all ticked when the
  outfit is selected, written with Wear Now, dropped when the outfit or the page is left. The
  tooltip's second line says so.
- On a group target the same rule holds for the group's rows in `group-rows.json` (`excluded`).
- An NPC whose 3D is not loaded: written to their rows only (`ChangeAway`), as Wear Now.
- A group's member: no row is written. The ticks of the outfit they wear now as the base or the
  layer go to their adjustment, as the Dress page's do, and they stay a member
  (docs/npc-groups.md §6); those of any other outfit are Wear Now's choice.

### 2.3 Wear Now

A full-width button under the column's buttons. Through `Request::onManageApply` with the row, the
window staying open (docs/outfit-management-ui.md §6); nothing moves from the player's inventory.

- It gives the outfit to one row with the ticks (the unticked items left off there; none unticked:
  all its items) and dresses the target in one `Assignments::Change`. A waiting save of the ticks is
  called off, as this one writes them. The row, from `Request::wornFor` (what `Request::wornOutfit`,
  or the Default's items not in the Wardrobe, is worn for):
  - They wear another library outfit for a situation now: a popup says so, `#{Name} is wearing B
    for Town.` (random on: `#{Name} is wearing B, one of their Town outfits.`), and asks: random
    off `Make A their new Town outfit?` (B leaves the row's list), random on `Add A to their Town
    outfits and dress them in it?`, or with A on that list already `Switch to A for Town?`.
    Buttons `Yes` (that row; random on, worn as the pick) and `Cancel`. The Default is not offered
    here: the Situations page sets it while a situation's outfit is worn.
  - They wear it for a situation now: that row, dressed again.
  - Else (the Default, nothing of Livery's, or a situation removed since): the Default.
  - A layer goes to a row as its layer, over the row's outfit, and never replaces that. The rows
    above are then read for the layer: the situation they wear another layer for
    (`Request::wornLayerFor`), or with no layer on the one their outfit is worn for, is offered
    with `Make A their new Town layer?` when that row has a layer chosen (random off), `Wear A over
    their Town outfit?` when it has none, and the random-on questions as they are. The popup with
    no row offered asks `Wear A over their Default outfit?` (`... their Town outfit?`), and `This
    replaces C.` names only a layer the Default has chosen.
  - In the last two cases it asks first only for a Default whose worn outfit it replaces, random
    off, or whose items not in the Wardrobe it replaces, random on or off: `Set A as #{Name}'s
    Default outfit?`, then `This replaces C.`; buttons `Wear Now` / `Cancel`. With nothing to say it
    dresses at once.
- Tooltip: `Have {target} wear {outfit} now.`
- Greyed with no outfit selected, with no piece loaded (`kNoLoadedPiece`), and while it would change
  nothing (`WearsManagedAsIs`, `kWornAlready`): the target wears the outfit now for the Default or a
  situation not removed, with that row's ticks, every piece Livery put on still worn
  (`Request::piecesNotWorn` 0) and nothing else worn (`Request::extraWorn` 0).
- Group target: label `Apply to {group}`; it writes the group's row (`GiveGroupRows`) and dresses
  nobody. The popup's button is `Apply`. Its tooltip names that row: `Assign this outfit to {group}
  for {situation}.` / `Assign this outfit to {group} as the default outfit.`
- NPC whose 3D is not loaded: rows only (`ChangeAway`), dressed when next loaded with the window
  closed. Tooltip: `{0} is not nearby.` / `They will change into {1} when you next meet.`
- A base and a layer selected together (§2.1): Wear Now gives both, each to its own row by the
  rule above, and dresses the target once (`Assignments::Change` with both changes, one HUD
  message naming each). The items-not-carried popup lists each outfit's under its name; the Apply
  popup shows the lines of each outfit that asks (the base's first), then `Wear Now` / `Cancel`.
  Greyed only when the target wears both as is, or when either has no item loaded. Tooltip:
  `Have {0} wear {1} with {2} over it now.` (not nearby: `{0} is not nearby.` / `They will change into {1} with {2} over it when you next meet.`); on a group `Assign both outfits to {group}.`,
  written in one write of `group-rows.json` (`GiveGroupRows`).

### 2.4 Add Category...

`[+] Add Category...` in the outfit list's fixed footer, outside the scrolling list. It opens the
New category popup without moving any outfit; the icon starts at the first key of the icon list
(`armor_head`).

## 3. Edit page

### 3.1 Layout

```text
[Outfit icon] [ Outfit name ]

OUTFIT heading: the outfit's items
[x] Item A
...
Inventory / Player's Inventory / Stored Items / added outfits and collections ...
[ ] Item D
...
x of y selected                 [+] Add from Wardrobe...
                                      [+] Add from Collection...
N items are not loaded.  Clean Up

[ ] Layered outfit (?)
    [ ] Keep items beneath (?)   (only while Layered outfit is on)
[ ] Live Preview (?)

               [ Done ]                Revert Changes
```

- No title and no section labels: the name field comes first.
- The Add from links open the Load page: an outfit's `Load` adds its items to the ticks and lists
  them under its heading, a collection's lists its items unticked, Stored Items lists the stored
  items.

### 3.2 Item list

- The rows are the Dress page's: one row per real item (docs/wardrobe-storage.md §8.3), with the
  page's own choice of item per armor (`State::editItem`), not a tick per armor. A group, an NPC
  whose 3D is not loaded, and Save only have no item rows: one row per armor (`ListsRealItems`).
- The outfit's own heading (its quoted name) comes first, listing each of its loaded pieces as the
  page opened by its designated item while a row of it can be ticked, one on loan to an NPC
  included, else by the item the target would wear (`EditItemOf`); one whose designated item no
  row can tick shows the designated item's name and marks with a warning mark
  (`PieceRow::standIn`; its hover: why, then what is worn instead), its tick on the row's own
  item.
- Then the target's headings (Inventory, Player's Inventory, ...) and what the page's Load listed:
  an outfit loaded (its pieces ticked, each on the item its heading lists), a collection, or
  Stored Items (the Load page offers it from the Edit page too). Duplicates are allowed: each
  heading lists every item it holds, the outfit's own included, and every row of the same item
  ticks together. The one exception: while the target wears the outfit edited, the worn outfit's
  heading leaves out the rows the outfit's own heading lists, and is left out with none left
  (`ListSections`).
- Ticking an item on loan to an NPC asks nothing (`kTakeLentPopup` is the Dress page's): the page
  only chooses which item the outfit names. No heading has Equip All, and there is no Recently
  Saved. The headings fold as the Dress page's; the target's share their folds with it.
- The order is set when the page opens and kept while it is open: a tick never moves a row. An item
  ticked during the session joins the outfit's heading the next time the page opens.

### 3.3 Saving as it goes

- Each edit of the name, icon, items, designated items or layer flags is written to
  `outfits.json` after the 0.5 s autosave delay, never while the name is typed: the whole outfit
  as the page shows it (`Request::onEditSave`, `Library::Update`), with no HUD line, the page
  keeping its look (`quietSave`).
- Never written: a name that is empty or used by another outfit (the outfit's own is written in
  its place, and the field gives way to it at Done); an outfit with no item (the last ticked item
  cannot be unticked); an item no outfit holds (`Piece::npcOnly`), named in red under the list.
  Items of plugins not loaded are always kept; only Clean Up removes them, after its Missing items
  popup, in the same write (`EditSave::removeMissing`). Nothing is written while the page differs from the outfit only by
  what it cannot write: its own name as the field holds it untouched (cut to the field's 63
  bytes, or with spaces around it), and an item no outfit holds that it already holds (a hand
  edit, or a plugin that made the armor non-playable), which a write of another edit leaves out.
- A write that changes the layer flags has the outfit's other wearers dressed anew by the poll
  once the window is closed (`MarkPending`). The designated items (`DSGN`) are not touched before
  Done.
- `Revert Changes` writes the outfit back as it was when the page opened (`Request::onEditRevert`,
  `Library::Restore`): its name, every piece (those Clean Up took out included), icon, layer
  flags, category and place in the order (while the other outfits stand among themselves as they
  did then; after a drop of another outfit it keeps its place, so no other moves); each piece goes
  back to the item it had as the page
  opened (with only an item chosen anew, nothing is written). Greyed while nothing changed. It
  asks first: `Revert changes?` / `{outfit} will return to how it was when you opened this page.`,
  `Revert` / `Cancel`.
- `Done` ends the session (`Request::onEditDone`, with what still waits to be
  written) and returns to the Wardrobe page; Escape does the same. A refused write keeps the page
  with its reason; Done again with nothing edited since gives the edits up.
- Live Preview is the window's setting, not the outfit's.

## 4. End of an Edit session

The writes above change the outfit only. Everything that moves items or touches rows happens once,
at Done or Escape, from the difference between the outfit as the page opened and as it is now; an
item ticked and unticked again inside the session changes nothing.

1. When the target wears the outfit, the Dress page's pending ticks go on first (as for the Save
   page's Update of the outfit they wear), following the outfit as edited: the armor the session
   added ticked, the armor it removed unticked with its items, an item the Dress page added too,
   but armor the other outfit they wear (the layer or the base) holds (`TicksAfterEdit`). For an
   NPC whose 3D is not loaded and whom the window shows wearing it, they go on their rows so
   (`WearTicksAway`). When the target does not wear it and Done stores an item, the ticks stay,
   each following its item wherever it went (`OutfitList::keepTicks`, as a Store of Manage
   Stored Items).
2. Real items: the pieces added and the pieces whose item changed to a real item are stored as
   the Save page's Update stores them (`StoreAtSave`, docs/wardrobe-storage.md §4.1), each the
   item the page chose (`EditDone::items`), with its HUD line and Retrieve log line. Not for a
   group, an NPC whose 3D is not loaded, or an NPC without Full management (as the Save page).
3. Designated items: a piece the outfit held as the page opened whose chosen item changed
   (`EditDone::redesignate`) loses the item the outfit designated for it, without the Update
   Outfit popup (the choice is explicit here), and the item chosen is designated when it has a
   player enchantment; a plain item or the piece's own row leaves it with none. An added piece's
   player-enchanted item is designated as Update Existing designates one. Same rule as item 2 for
   who gets this.
4. Recently Saved notes the outfit once when its armor or designations changed.
5. `DSGN` and `EXCL` entries for armor that left the outfit are dropped
   (`Storage::KeepDesignations`, `Assignments::ForgetArmor` on every actor's rows,
   `GroupStore::ForgetPieces` on the groups' rows; §5).
6. Dressing: a target who wore the outfit wears it as changed (the pending ticks first, then
   `RedressFor`, at once, Live Preview on or off); anyone else wears again what they wore before
   the page opened. Opening or leaving the Edit page is never a Wear Now. When the session added
   or removed loaded armor, everyone else who wears the outfit now, as the base or the layer
   (a group's members included; every wearer while a group is the target), is queued
   (`MarkPending`): the poll dresses them in it as changed once the window is closed, one whose
   3D is not loaded as it loads. A change of the layer flags queues those who hold it on a row
   (`MarkPending`) as it is written, and the target too at Done when they hold it on a row
   without wearing it. A target whose 3D is not loaded is queued (`MarkPending`) when they wear
   it.

A close the window did not ask for (combat, a load, the game hiding the menu): the outfit stays as
written; nothing is stored or designated, a target who wears the outfit (or holds it on a row,
its layer flags changed) is queued for a redress (`MarkPending`), the others who wear it are
queued as at Done (point 6), and the `DSGN`, `EXCL` and group rows' entries for armor
that left the outfit are dropped as at Done (point 5).

## 5. The target's settings when an outfit changes

- Settings for items the outfit still holds stay: an item added does not reset another item's
  `EXCL`.
- An `EXCL` entry for armor no longer in the outfit is dropped, so the armor added back
  later starts ticked: at the end of an Edit session (§4, Done or a close) and at each other write
  of the outfit's items (the Save page's Update Existing, the Dress page's Update;
  `ForgetArmorLeft` in `Plugin.cpp`) for the rows in this game save and the group rows, and at
  each co-save load for the rows read, kept rows included (other game saves;
  `Assignments::ForgetArmorGone`, `OutfitRows::KeepHeldArmor`), the outfit's `DSGN` entries
  likewise (`Storage::KeepHeldDesignations`), against the outfit's loaded pieces as the library
  has them; an outfit the library does not have keeps its entries. One log line counts what went.
  The group rows drop theirs as `group-rows.json` is read (`GroupTable::KeepHeldPieces`, by plugin
  and FormID against the outfit's pieces, those of plugins not loaded included), in memory: the
  file gets the rows so at their next write.
- Items of plugins not loaded: the co-save records drop entries for them as they are read (they
  cannot be resolved), as before. The group rows keep them while the outfit still holds them and
  drop them with Clean Up's removal of them (by plugin and FormID).

## 6. Wording

Wearing an outfit now says Wear; other acts have their own verbs. Internal names (`Apply`, `Reset`)
differ.

| Act | Verb |
|---|---|
| wear an outfit now | Wear |
| make a new outfit | Create |
| change an existing outfit | Update |
| record | Save |
| give an outfit to a situation | Assign |
| make it the Default | Set |
| apply settings or changes | Apply |
| describe dressing someone | Dress / Have ... wear |

On a group these acts dress nobody, so they keep Apply: `Apply to {group}`, `Apply Now`,
`Create and Apply`, `Apply` / `Save and Apply`; the question naming the row reads `Set {0} as the {1} outfit for {2}?` ({2} the group).
