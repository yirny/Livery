# Dress page, Save page and Apply

Written 2026-10-19 for the AI that implements it, decided with the user; current spec only.
The Dress page's piece list and buttons (§1), the settings and the transfer from the player's
inventory (§2, §3), the Save page (§4) and Apply (§5). The outfit list, the tab column, the
Wardrobe page and Remove are in docs/outfit-management-ui.md, the Situations page in
docs/situation-management-ui.md, the chests in docs/chest-ui.md; design.md §2 has the
dressing itself.

## 1. Dress page

- Title: `Dress for #{Name}`, the actor's name. The summary line under it stays; for the
  player it names an outfit or is left out (no `Not dressed by Livery right now.` or
  `Dressed by Livery, 1 extra item worn.`).
- A group's member wearing a library outfit of a group has a second line,
  `Dressed as a member of #{Group}.`, the group after the Groups tab's icon: the one giving the
  base worn now, else the layer (`GroupMembers::FindGiver`). While the ticks differ from those
  last dressed or applied the line is blank, its room kept so the list does not move.
- The piece list is grouped under headings, in this fixed order, a heading with no piece hidden:
  1. `Outfit ("#{Outfit}")`: worn pieces Livery put on from a library outfit,
     named by the outfit worn now (the default's or the worn situation's).
  2. `Outfit (Not in Wardrobe)`: worn pieces Livery put on that are not a saved
     outfit (outfit id 0, or the outfit has left the library).
  3. `Outfit (Unmanaged)`: worn pieces Livery did not put on whose worn copy is an outfit
     item (`ExtraOutfitItem` of any outfit: the actor's own, or one another mod such as SPID
     handed out).
  4. `Inventory`: carried, not worn, and worn pieces Livery did not put on that are not
     outfit items (an item the player gave them, anything the player put on), ticked as worn.
     The player has no default outfit, so everything they wear that Livery did not put on is
     here. The actor's own outfit copies (`ExtraOutfitItem` naming their base's
     `defaultOutfit`) are left out while unworn, as the trade menu leaves them out
     (design.md §3). A form both worn as an outfit item and carried as a plain copy is one
     row, under 3.
  5. `#{Player}'s Inventory`, the player's name (`Player` when it has none; NPC target only): the player's armor, per the settings (§2);
     a form the NPC also carries is listed once, under 1–4.
  6. `"#{Outfit}"`: pieces of the loaded outfit nobody carries, listed while
     it is loaded (`owned == false` rows); a loaded chest's items too (docs/chest-ui.md).
- Listed: every playable armor from a plugin. Non-playable armor (body mods' physics objects)
  is left out, but for a worn outfit item: an NPC's outfit may be non-playable so it cannot be
  looted (the Thieves Guild's variant armor). Such a row (`Piece::npcOnly`) is the NPC's own
  clothes: Apply may give it, but no outfit or chest takes it (`PieceFile::ToPieces` refuses
  it, `{0} is an NPC-only item and cannot be saved.`; the chest editor does not list it). The
  window says so before any write (`NpcOnlyProblem`): ticked on the Save page, or among the
  Wardrobe page's items, the row is in the error colour with that line as its tooltip, and the
  buttons that would save it are greyed with it, the first such item named (Create, Create and
  Apply, Update; the Wardrobe page's Save and, with unsaved edits, Apply), so the name field
  never shows that refusal.
  Player-enchanted armor stands for the plugin armor it was made from
  (`templateArmor`, `PluginArmor` in `src/Plugin.cpp`), which is what the library stores; other
  runtime-created armor, with no plugin record, is left out.
- Three columns: Name, Type, Slot; Slot only with `ShowSlotColumn` on (INI `[Window]`, SKSE
  Menu Framework; off by default), else Type ends at the list's right end. Type's strings and rules are SkyUI's, from the biped
  slots, taken from the SkyUI source (schlangster/skyui on GitHub, the inventory data setter),
  or the Type an I4 rule gives (design.md §9). Slot lists the piece's body slots by number,
  lowest first (`32, 34`), sorts by the lowest, and is as wide as its widest text up to four
  slots; a longer list ends in an ellipsis. A click on a
  column header sorts by that column, a second click reverses the order; the headings always
  come first. The item sort is the last one clicked on this list or on an outfit's details
  (Name and Type only), written to the INI (`[Window] ItemSort`, `ItemSortDescending`) as the
  window closes and the order every item list starts in when the window opens; Name ascending until one is clicked,
  and while it is Slot, on a list without that column.
- The count line `x of y items selected` sits under the list, ending in `Add from
  Wardrobe...` (the Load page; docs/outfit-management-ui.md §2). `Unequip All` sits at the left
  end of the line below it (`Add from Chest...`'s, or a line of its own without it), tooltip
  `Unequip every item.`, not on a group: it unticks every item, each to the preview as a click on
  its tick, and nothing else. Live Preview follows them.
- Buttons: `Apply` (with no ticked piece it gives Nothing, §5), `Save to Wardrobe...` (needs a ticked piece; opens the Save page),
  `Exit` (Escape too: closes the window and changes nothing). `Restore Outfit` at the right end of the Live Preview line: a borderless text
  button lit on hover, with a `(?)`, shown only while Livery dresses the actor. It ends
  Livery's dressing of them. Its `(?)`: "Takes Livery's outfit off #{Name} and forgets their
  situational outfits. Items moved from your inventory stay with them."
- Exit, Escape or a switch of the target (a pick in the target dropdown, the Groups page's
  `Dress` and `Set Situations`), from any page, while Apply could give the ticks and they are
  not those the actor was last dressed in or an Apply that took left (`HasUnappliedTicks`,
  a far actor's or a group's Apply included), first asks `Apply your changes?`, over the items unticked since
  under `Removed` and those ticked since under `Added`, each after its icon (a heading with no
  item is left out): Apply, Discard Changes and Back (Escape). Apply is the page's own, its popup included;
  the window closes, or turns to the pick, once it took, and stays when it was refused, its
  popup cancelled, or it opened the Save page (a group's ticks that are no saved outfit). From
  another page, that page's own edits are settled first (the Wardrobe page's alert, a save of
  the Situations page, the Groups page or the chest editor), then the window turns to the
  Dress page and asks there. A tab keeps the ticks and asks nothing; a close the game makes
  (a load) cannot ask.
- `Assignments::Choices` exposes the armor FormIDs of the pieces Livery has on them, which
  the headings are built from.

Checks: headings and columns on an NPC Livery dresses in a library outfit, on one it dresses in
loose pieces, on an undressed NPC and on the player; Restore on a dressed NPC; sorting.

## 2. Settings

INI + SKSE Menu Framework, nothing in the window.

| Key | Default | Meaning |
| --- | --- | --- |
| `[Window] ShowPlayerInventory` | 1 | NPC target: list the player's armor under heading 5 |
| `[Window] ShowPlayerWornPieces` | 0 | ...including what the player wears |
| `[Transfer] MoveFromPlayer` | 1 | Apply moves the player's instance to the NPC (§3); off: a plain copy |
| `[Transfer] ProtectFavorites` | 1 | favorites are left out of heading 5, as quest items always are |

## 3. Transfer

- At Apply only, for ticked pieces under heading 5: `TESObjectREFR::RemoveItem(armor, 1,
  ITEM_REMOVE_REASON::kStoreInContainer, extraList, npc)` moves the instance with its extra
  data (the container menu's path). The instance is chosen as Dress does: enchanted, else the
  most tempered, else plain. Then Dress finds it in the NPC's inventory.
- Quest items (`InventoryEntryData::IsQuestObject`, per form) and, with ProtectFavorites,
  favorites (`IsFavorited`) are not listed. Heading 5's `(?)` says so.
- The NPC's inventory is read again after the moves. A piece that did not move is dropped
  from Dress's list and counted in the HUD message; never a silent copy.
- A moved instance is not `added`: Restore leaves it with the NPC, as a traded item.
- The preview and Save to Wardrobe... move nothing; Create and Apply moves as Apply does.

Checks: an enchanted piece moves with its enchantment; a quest item and a favorite are not
listed; the HUD counts moved pieces; the NPC keeps the piece after Restore.

## 4. Save page

Reached from `Save to Wardrobe...` with the ticked pieces. Both tabs list them with ticks of
the page's own (`State::saveTicked`, `saveShown`), all ticked each time the page opens
(`StartSaveTicks`); the pieces still ticked there are what both tabs save (`SavePieces`), so
a layer of a cloak alone is saved without taking the rest off first. A tick changes neither
the Dress page's ticks nor the preview, and `Create` and `Update` are
greyed with `kNeedPiece` while none is ticked. The page
writes the library; only Create with `Apply Now` ticked (Create and Apply, here and in the
other docs) gives the outfit a row. Giving an outfit to a
situation is the Situations page's job (docs/situation-management-ui.md).

- Heading: `Create New Outfit / Update Existing Outfit` in place of the title, in the
  heading font, where the title goes (Nordic: centred, over its rule), separated by a greyed
  `/`, text only (no box), the unselected one half transparent (`Theme::BeginHeadingTabs`);
  no actor name or summary line. The page is widened when the tabs would not fit on one
  line. Each tab keeps its name while the window is open, the Update tab its outfit, until a
  Create starts the Create tab again (Order, below).
- Both tabs start with the name, as the Wardrobe page's field: no label (`Outfit Name` on hover
  while not being typed in; a failed save's error instead). An empty field shows `kNeedName`
  inside it. A name another outfit has (the Update tab's own aside, ASCII case ignored) turns
  it red as it is typed, `An outfit named "X" already exists.` under it, and greys Create or
  Update with that reason, Enter included (`OutfitNameProblem`); a failed
  save turns it red, its error on hover, until the name is edited (`DrawNameField`). The game's typed characters come in the ANSI code page, a double-byte one
  in several events; the window turns them into UTF-8 (`RecordChar`).
- `Create New Outfit`: the icon field and the name, as the Wardrobe page's (its `Choose icon`
  popup, docs/outfit-management-ui.md §4), the name starting from the first free `New Outfit
  NNN`, then the Wardrobe page's `Layered outfit (?)` and `Keep items beneath (?)` ticks, off
  as the tab starts and after a Create (`State::createLayer`, `createKeepBeneath`; Create and
  Apply then gives the new outfit as a layer), then the page's tick rows (`DrawSaveTicks`): each piece with the Dress page's icon, in its
  order, faded when nobody carries it, under `N of M items selected`, then the `Apply Now`
  tick (`State::createApplyNow`): on as the window opens, kept while it is open (a target
  switch included), not in the INI; none in a Save only window, greyed and off for a target
  Apply cannot dress (`Request::onApply`, docs/target-switching.md §7). Buttons `Create`,
  `Back`; Enter is Create, Create and Apply with the tick on (`CreateApplies`).
- The icon follows the page's ticks until the user presses OK in `Choose icon`, which keeps it until
  a Create or the window's close (`OutfitIcons::SuggestKey`): the icon of the first ticked piece on the
  body slot, then head (head, hair, long hair), circlet, hands, feet, amulet, ring, then any,
  whose key `OutfitIcons::kKeys` lists and whose PNG is loaded; else the default key. Its
  colour is Bone white (`bone-white`). Create writes it with the outfit; the Update tab keeps the
  outfit's icon and shows it before the name, as the Wardrobe page's icon field without its
  click, hover fill or tooltip (the default icon, greyed with the name, while none is chosen).
- Create and Apply saves as Create does and gives the new outfit the row the Wardrobe page's
  Apply would (docs/outfit-management-ui.md §4), through the same popup body
  (`ApplySubject`), its question starting `Create #{Outfit}, then`:
  - while the actor wears another outfit, or a row's items not in the Wardrobe, for a
    situation: `Lydia is wearing B for Town.`, `Create A, then make it their new Town outfit?`
    (random on: `Create A, add it to their Town outfits, and dress them in it?`); Yes gives it
    that row, Apply as Default (?) the Default;
  - else the Default; when the Default holds an outfit or pieces it asks first: `Create A,
    then apply it as Lydia's Default?`, `This replaces B.`,
    `Create and Apply` / `Cancel`; else it saves at once.
  Cancel saves nothing. The Player's Inventory pieces move first, and those that do not move
  stay out of the one dressing (`SaveRequest::fromPlayer`, `Assignments::Changes::leaveOut`).
- Opened by `Save to Wardrobe...` in a popup of the Dress page's Apply (§5), the Create tab
  remembers that popup's row while its Layer tick is off (`State::createApplyRow`,
  `AutoApplyRow`): Create and Apply then gives the new outfit,
  with no popup, the row the base they wear is from (`DirectApplyRow`), which that popup named:
  random off in the place of that base, random on added to the row's list and worn; Create
  with the tick off only saves. With the Layer tick on, and on the Update tab, the page is as
  above. Leaving the page forgets the row.
- `Update Existing Outfit`: greyed while the library is empty (`kNoOutfits`). The page widens
  for three equal columns (`kWideWidthRatio`, 1.05 of the screen height) under the name: the
  outfit list (docs/outfit-management-ui.md §1, with its own search and sort), `CURRENT
  ITEMS` (the chosen outfit's pieces as the library has them, its count line counting those
  of unloaded plugins; `Select an outfit to update` while none is chosen) and `NEW ITEMS`
  (the page's tick rows, as on the Create tab), each piece with the Dress page's icon. Each column's list grows with its rows until the window would pass 90% of the screen's
  height (`kMaxWindowHeightRatio`, `ListBottom`), then scrolls. The tab opens with its outfit, or else the one last loaded, or else the
  library outfit Livery has on the actor, chosen. A click on an outfit chooses it, fills the
  name from it and shows it on the preview; a second click unchooses it, which greys the name
  and shows the ticks. Choosing the outfit already chosen keeps the name typed. Create and
  Back show the ticks again. Buttons `Update #{Outfit}` (`Update`,
  greyed with `kNeedOutfit`, while none is chosen) and `Back`; Escape clears the search
  first.
- The name may be changed: a name must be unused, ASCII case ignored, by any other outfit
  (CLAUDE.md §2.1); `Library::Update` takes the name. The Update tab keeps the outfit's
  layer flags.
- Update's confirm popup (`Replace items?`): `Replace A's N items with the M selected
  items?` and a line for a rename (`New name: B`), then `Confirm` / `Cancel`. No row changes.
  An outfit holding pieces that are not loaded shows the Missing items popup first
  (docs/outfit-management-ui.md §1).
- Order: Create and Apply on an actor no longer there sets its error before any write; then
  the library write, on failure `SetError` and nothing assigned. On success Create and
  Apply's row in one call that redresses once, or after Update the captured actor dressed
  again when they wear the outfit, at once with the window open, Live Preview on or off
  (`DressCaptured`, as Apply; docs/outfit-management-ui.md §6); one HUD message for the
  library and one for the dressing. Then the window goes back to the Dress page, as Back
  does: it follows what they wear when they were dressed, else the preview shows the ticks
  (`SetOutfits`). After a Create the Create tab starts again: its name the next free `New
  Outfit NNN` (`OutfitList::suggestedName`), its icon following the ticks; the new outfit
  becomes the Dress page's loaded outfit (`OutfitList::created`), as Load makes one, so
  Apply with the ticks unchanged gives it as that outfit (§5).

Checks: the Save page's ticks start as the Dress page's each time it opens, an untick changes
neither the Dress page's ticks nor the preview, and Create (Apply Now on or off) and Update
save only the pieces ticked there and are greyed with none; Create with Apply Now off saves,
changes no row and goes back to the Dress page, the Create tab then
named with the next free `New Outfit NNN`, and Apply then dresses the actor in the new outfit
by name, not as `Outfit (Not in Wardrobe)`; Create and Apply while wearing a Town outfit asks
(Yes, Apply as Default, Cancel saves nothing), with a Default held asks before replacing it,
and with neither dresses at once, the window open, Live Preview on and off; Update renames,
changes no row and dresses the actor again when they wear it; a failed write assigns nothing
and stays on the Save page with its error.

## 5. Apply

- Apply assigns the ticks as the default, after the transfer (§3). The Default then holds the
  outfit last loaded on the Load page, or created on the Save page (§4), when the ticks are
  exactly its pieces, else the ticks as pieces with no outfit (`outfit` 0 in
  `Request::onApply`).
- When the outfit worn now is a library outfit X (the default's id when the default is worn,
  else the worn situation's) and the ticks are all or some of its loaded pieces and nothing
  else, Apply asks nothing: X goes to the row it is worn for in one `Assignments::Change`,
  the unticked pieces left off there (`OutfitRows::Exclusion`, as the Wardrobe page's Apply
  leaves them; none unticked wears all its items). The library does not change.
- Ticks that are exactly the loaded outfit's pieces go to a row as the Wardrobe page's Apply
  gives an outfit (docs/outfit-management-ui.md §4), after its popup when that asks first
  (`ApplyAsksFirst`; `Request::onApply`'s `row`, `Assignments::Change`).
- Other ticks become items not in the Wardrobe of the row the base they wear is from
  (situation-management-ui.md §1 `pieces`; the Default for their own clothes). Over items or
  their own clothes they go on at once.
- Modal `Update X with the selected items?` when the ticks hold a piece X does not and are not
  exactly the loaded outfit. For a situation it adds `This is #{Name}'s Town outfit.`
  - `Update`: `Library::Update(X, pieces = ticks, name kept)`, after the Missing items popup
    when X holds pieces that are not loaded (docs/outfit-management-ui.md §1). Default
    worn: then `Assign(ticks, X)`. Situation worn: the default is not touched; a forced
    redress puts the updated outfit on (`Assignments::Refresh`; `WearFor` only redresses on a
    change).
  - `Apply Only`: the ticks take X's place on the row X is worn from as its `pieces`
    (`OutfitRows::GivePieces`), X staying in the Wardrobe; its `(?)` says both. Offered only
    with random off on that row: with random on it would take every outfit off the row's list,
    and `Save to Wardrobe...` takes its place (the Save page's Create tab, §4 `AutoApplyRow`:
    Create and Apply adds the new outfit to that list and dresses them in it).
  - `Cancel`: back to the window.
- Modal `Dress #{Name} in the selected items instead of Nothing?` over Nothing, with `This is
  #{Name}'s Town outfit.` for a situation: `Apply Only (?)` as above (random off only), `Save
  to Wardrobe...` (the Save page's Create tab, §4 `AutoApplyRow`: Create and Apply puts the new
  outfit in Nothing's place, or with random on adds it to the row's list) and `Cancel`.
- While they wear a layer (`Request::wornLayer`, design.md §7 Layers), its items are listed
  under a heading of their own, `Layered Outfit ("<layer>")` (`PieceGroup::kLiveryLayer`), and Apply
  takes them apart from the rest (`LayerApplyOf`): the layer's items left unticked are left
  off on the row the layer is from (`Assignments::SetLayerExcluded`, before the one dressing);
  with none ticked and one unticked that the row does not leave off already (or every one
  unticked) the layer comes off (`Assignments::TakeOffLayer`): random off, it leaves that row;
  random on, the row's draw becomes none, kept as a draw of none is. A layer item the ticked
  items beneath keep off (`LayerPieces` with it ticked, design.md §7 Layers) is not left
  unticked, unless that row leaves it off already, so Apply keeps a layer whose items all
  stay off. Everything above then reads the ticks less the layer's items (`BaseTicks`): an
  item of X the ticked items of the layer keep off (`LayerPieces` with it ticked) is not left
  unticked, unless that row leaves it off already; Update and Apply Only take the ticks less
  the layer's. With no library outfit under the layer and the other ticks
  as they wear them, only the layer changes and nothing is made their Default.
- With no ticked piece Apply gives Nothing (design.md §2) as the Wardrobe page's Apply gives an
  outfit (`Request::onManageApply`, docs/outfit-management-ui.md §4): to the situation they wear
  another outfit for now after Yes on its popup (Apply as Default for the Default), else to the
  row it would go to, after the popup names what it replaces there when it holds something; the
  layer they wear comes off as with its items all unticked. Its tooltip is `Unequip every item
  #{Name} wears.`; greyed (`Already worn as is.`) while they wear Nothing with no layer and
  nothing else. On a group it is greyed with no ticked piece (`kNeedPiece`).

Checks: no modal on a dressed NPC with one piece unticked, which comes off and stays unticked
on the Wardrobe page; the modal with a piece of another outfit ticked; Update while a Town outfit is worn updates that outfit and the NPC wears it at once; Apply Only
on a Town outfit with random off dresses them in the ticks at once, and the Situations page shows
Town's `Items not in the Wardrobe` line; over a Town outfit with random on the modal offers
Update, Save to Wardrobe... and Cancel, and Save to Wardrobe... then Create and Apply adds the new
outfit to Town's list and dresses them in it; over Nothing with random off the same puts it in
Nothing's place.
