# Dress page and Save page

Written 2026-10-19 for the AI that implements it, decided with the user; current spec only.
The Dress page's piece list and buttons (§1), the settings and the transfer from the player's
inventory (§2, §3), the Save page (§4) and the Dress page's dressing (§5; its rules in
docs/realtime-dress.md). The outfit list, the tab column, the
Wardrobe page and Remove are in docs/outfit-management-ui.md, the Situations page in
docs/situation-management-ui.md, the chests in docs/chest-ui.md; design.md §2 has the
dressing itself.

## 1. Dress page

- Title: `Dress #{Name}`, the actor's name. The summary line under it stays; for the
  player it names an outfit or is left out (no `Not dressed by Livery right now.` or
  `Dressed by Livery, 1 extra item worn.`).
- A group's member wearing a library outfit of a group has a second line,
  `Dressed as a member of #{Group}.`, the group after the Groups tab's icon: the one giving the
  base worn now, else the layer (`GroupMembers::FindGiver`). The ticks keep them a member, so
  the line stays as they change.
- The piece list is grouped under headings, in this fixed order, a heading with no piece hidden:
  1. `Outfit ("#{Outfit}")`: pieces of the library outfit worn now (the default's or the worn
     situation's), worn or not, carried or not, the items the row leaves off included; then
     `Layered Outfit ("<layer>")`, the same for the layer they wear (docs/realtime-dress.md).
     While the player gets no copies, one they neither carry nor borrow from the storage is not listed (docs/realtime-dress.md).
     The first heading ends in `Equip All` while it would change the ticks (§5). An item Livery put
     on that is in neither outfit (the adjustment's) is listed under `Inventory`.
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
  6. What `Add from Wardrobe...` and `Add from Collection...` added, each under its own heading
     (`"#{Outfit}"`, a collection's, Stored Items) with all its items, those listed above too,
     until the target changes (docs/wardrobe-storage.md §8.4).
- Listed: every playable armor from a plugin. Non-playable armor (body mods' physics objects)
  is left out, but for a worn outfit item: an NPC's outfit may be non-playable so it cannot be
  looted (the Thieves Guild's variant armor). Such a row (`Piece::npcOnly`) is the NPC's own
  clothes: the ticks may dress them in it, but no outfit or chest takes it (`PieceFile::ToPieces` refuses
  it, `{0} is an NPC-only item and cannot be saved.`; the chest editor does not list it). The
  window says so before any write (`NpcOnlyProblem`): ticked on the Save page, the row is in
  the error colour with that line as its tooltip, and the
  buttons that would save it are greyed with it, the first such item named (Create, Create and
  Apply, Update), so the name field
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
- The count line `x of y selected` sits under the list, ending in `Add from
  Wardrobe...` (the Load page; docs/outfit-management-ui.md §2). `Unequip All` sits at the left
  end of the line below it (`Add from Collection...`'s, or a line of its own without it), tooltip
  `Unequip every item.`, not on a group: it unticks every item, each to the preview as a click on
  its tick, and nothing else. Live Preview follows them.
- Buttons: `Update` with the worn outfit's icon (§5; on a group the outfit its preview wears), `Save to Wardrobe...`
  (needs a ticked piece; opens the Save page). Escape closes the window, and the ticks go on as
  it closes. `Restore Outfit` at the right end of the Live Preview line: a borderless text
  button lit on hover, with a `(?)`, shown only while Livery dresses the actor. It ends
  Livery's dressing of them. Its `(?)`: "Takes Livery's outfit off #{Name} and forgets their
  situational outfits. Items moved from your inventory stay with them."
- On a group target the ticks dress nobody. By Escape, by a switch or with a save that
  dresses the group (docs/realtime-dress.md), the ticks of the outfit and the layer its preview
  shows leave their unticked items off on the group's rows (docs/target-switching.md §7), while
  an item under that heading stays ticked; a tab leaves them as they are. Escape or a switch of the target (a pick in the target dropdown, the
  Groups page's `Dress` and `Set Situations`), from any page, with the other ticks changed
  since they were shown (`HasUnappliedTicks`, `UnappliedTicks`), first asks `Discard your
  changes?`, then `You are dressing the group {0}.` / `To apply your changes to the group,
  save them to the {0} and assign the outfit in {1}.` (Wardrobe and Situations, each after its
  tab's icon), over those items unticked since under `Removed` and those ticked since under
  `Added`, each after its icon (a heading with no item is left out): Discard Changes and Back
  (Escape). From another page, that page's own edits are settled first (the Wardrobe page's
  alert, a save of the Situations page, the Groups page or the chest editor), then the window
  turns to the Dress page and asks there. A tab keeps the ticks and asks nothing; a close the
  game makes (a load) cannot ask and gives the group nothing.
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
| `[Transfer] ProtectFavorites` | 1 | favorites are left out of heading 5, as quest items always are |

## 3. Transfer

- Only as the ticks go on (§5), for ticked pieces under heading 5, which stay listed there
  until then: `TESObjectREFR::RemoveItem(armor, 1,
  ITEM_REMOVE_REASON::kStoreInContainer, extraList, npc)` moves the instance with its extra
  data (the container menu's path). The instance is chosen as Dress does: enchanted, else the
  most tempered, else plain. Then Dress finds it in the NPC's inventory.
- Quest items (`InventoryEntryData::IsQuestObject`, per form) and, with ProtectFavorites,
  favorites (`IsFavorited`) are not listed. Heading 5's `(?)` says so.
- The NPC's inventory is read again after the moves. A piece that did not move is dropped
  from Dress's list and counted in the HUD message; never a silent copy.
- A moved instance is not `added`: Restore leaves it with the NPC, as a traded item.
- The preview and Save to Wardrobe... move nothing; Create and Apply moves as the ticks do.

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
other docs) and Update with the Update tab's `Apply Now` ticked give the outfit a row. A save
that dresses the target (those two, and Update of an outfit they wear) puts the Dress page's
ticks on first; any other puts them back to what they wear (docs/realtime-dress.md). Giving an outfit to a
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
  order, faded when nobody carries it, under `N of M selected`, then after a blank line (one line of text, `ApplyNowGap`, on both tabs) the `Apply Now`
  tick (`State::createApplyNow`), its `(?)` reading `Wear the new outfit immediately.` (on a
  group `Apply the new outfit to the group immediately.`): on as the window opens, kept while it is open (a target
  switch included), not in the INI; none in a Save only window. Buttons `Create`,
  `Back`; Enter is Create, Create and Apply with the tick on (`CreateApplies`).
- The icon follows the page's ticks until the user presses OK in `Choose icon`, which keeps it until
  a Create or the window's close (`OutfitIcons::SuggestKey`): the icon of the first ticked piece on the
  body slot, then head (head, hair, long hair), circlet, hands, feet, amulet, ring, then any,
  whose key `OutfitIcons::kKeys` lists and whose PNG is loaded; else the default key. Its
  colour is Bone white (`bone-white`). Create writes it with the outfit; the Update tab keeps the
  outfit's icon and shows it before the name, as the Wardrobe page's icon field without its
  click, hover fill or tooltip (the default icon, greyed with the name, while none is chosen).
- Create and Apply saves as Create does and gives the new outfit the row the Wardrobe page's
  Apply would (docs/outfit-management-ui.md §4), through the same popup lines
  (`ApplySubject`, `DrawApplyLines`), its question starting `Create #{Outfit}, then`:
  - while the actor wears another outfit for a situation: `Lydia is wearing B for Town.`, `Create A, then make it their new Town outfit?`
    (random on: `Create A, add it to their Town outfits, and dress them in it?`), which gives it
    that row;
  - else the Default; when the Default holds an outfit or pieces it asks first: `Create A,
    then set it as Lydia's Default outfit?`, `This replaces B.`; else it saves at once.
  The popup (`DrawSaveApplyPopup`) has, under the lines, the tab's `Wear Now` tick (on a group
  `Apply Now`; `State::createApplyNow` itself, so it stays as left after Cancel), then `Create
  and Wear` (on a group `Create and Apply`) / `Cancel` in both forms. Unticked, the question
  and `This replaces` give way to `This won't change which outfits are assigned to Lydia
  for Town.` (one text for every row, as it may hold a list, no outfit or items not saved; on a
  group `... assigned to Bandits for Town.`; `DrawKeptRowLines`), under the wearer's line while a situation is offered, and
  the button is `Create`, which saves as Create with the tick off does, giving no row.
  Cancel saves nothing. The Dress page's ticks go on first (docs/realtime-dress.md), their
  Player's Inventory pieces moving with them; with none pending the saved Player's Inventory
  pieces move. Those that do not move stay out of the dressing (`SaveRequest::fromPlayer`,
  `Assignments::Changes::leaveOut`).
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
  Back show the ticks again. Under `NEW ITEMS` the `Apply Now` tick (`State::updateApplyNow`):
  off as the window opens, kept while it is open (a target switch included), none in a Save
  only window, greyed while no outfit is chosen; its `(?)` reads `Wear the updated outfit
  immediately.` (on a group `Apply the updated outfit to the group immediately.`). For an
  outfit they wear now, as the base or the layer (on a group, the one its preview shows;
  `UpdatesWornOutfit`), it is ticked and greyed, its `(?)` reading `This outfit is already being
  worn.`, `Changes take effect when you save.`.
  Buttons `Update #{Outfit}` (`Update`,
  greyed with `kNeedOutfit`, while none is chosen) and `Back`; Escape clears the search
  first.
- The name may be changed: a name must be unused, ASCII case ignored, by any other outfit
  (CLAUDE.md §2.1); `Library::Update` takes the name. The Update tab keeps the outfit's
  layer flags.
- Update's confirm popup (`Replace items?`): `Replace the items in A with the selected
  items?` and a line for a rename (`New name: B`), then `Confirm` / `Cancel`. No row changes
  but with `Apply Now`: then the outfit gets the row the Wardrobe page's Apply gives when it
  asks nothing (`ConfirmedApplyRow`). When that Apply would ask (`ApplyAsksFirst`), its popup
  opens in the confirm popup's place (`DrawSaveApplyPopup`): the question starting `Save
  changes and`, the confirm popup's lines under it, the Update tab's `Wear Now` tick
  (`State::updateApplyNow`), `Save and Wear` (on a group `Save and Apply`) / `Cancel`.
  Unticked: the confirm popup's lines, then the Create tab's unticked lines, and `Save`, which
  saves as Confirm does. Cancel saves nothing (`OpenUpdateQuestion`).
  An outfit holding pieces that are not loaded shows the Missing items popup first
  (docs/outfit-management-ui.md §1).
- Order: Create and Apply on an actor no longer there sets its error before any write; then
  the library write, on failure `SetError` and nothing assigned (the Dress page's ticks stay
  as they are). On success the Dress page's ticks go on when the save dresses the target, then
  Create and Apply's row in one call, or after Update the captured actor dressed
  again when they wear the outfit, at once with the window open, Live Preview on or off
  (`DressCaptured`, as the Wardrobe page's Apply; docs/outfit-management-ui.md §6); one HUD message for the
  library and one for the dressing. Then the window goes back to the Dress page, as Back
  does: it follows what they wear when they were dressed, else the ticks go back to what they
  wear (`State::ticksBackAfterSave`) and the preview shows them (`SetOutfits`). After a Create the Create tab starts again: its name the next free `New
  Outfit NNN` (`OutfitList::suggestedName`), its icon following the ticks; the new outfit
  becomes the outfit last loaded (`OutfitList::created`), which the Update tab starts from.

Checks: the Save page's ticks start as the Dress page's each time it opens, an untick changes
neither the Dress page's ticks nor the preview, and Create (Apply Now on or off) and Update
save only the pieces ticked there and are greyed with none; Create with Apply Now off saves,
changes no row and goes back to the Dress page, its ticks back to what they wear, the Create
tab then named with the next free `New Outfit NNN`; Create and Apply while wearing a Town
outfit asks (Create and Wear, Cancel saves nothing), with a Default held asks before
replacing it, and with neither dresses at once, the window open, Live Preview on and off;
Update renames, changes no row and dresses the actor again when they wear it (its Apply Now
ticked and greyed); Update of another outfit with Apply Now on asks as Create and Apply does
(one popup in the confirm popup's place) or confirms and dresses at once; in that popup the
tick off turns its lines and button (`Create`, `Save`), which save with no row, and Cancel
leaves the tab's tick off; a failed write
assigns nothing and stays on the Save page with its error.

## 5. Dressing by the ticks

The Dress page has no Apply; docs/realtime-dress.md has the rules.

- The ticks dress the actor through the preview while the window is open, Live Preview on or
  off (the toggle keeps the camera and the game's halt only), and go on for good as the window
  closes or turns to another target, or with a save that dresses the target (Create and Apply,
  Update with Apply Now, Update of the outfit they wear; `Request::onDressTicks`,
  `Assignments::WearTicks`; for an NPC whose 3D is not loaded `WearTicksAway`); a tab leaves
  them as they are (docs/realtime-dress.md). The Player's Inventory items move then (§3). On a
  group they dress nobody (§1).
- A row keeps its outfit: unticked items of the outfit and the layer are left off on the row
  they are worn for (`EXCL`), every other change is the actor's adjustment (`ADJS`), and an
  NPC dressed for the Default with no outfit there gets the ticks as the Default's items. No
  tick puts Nothing on a row or takes a layer off one: every item unticked is for now only, and
  with none ticked nothing is written.
- `Update`, the worn outfit's icon after it: asks `Update {0}?` over `Removed` / `Added` lists
  (docs/realtime-dress.md), and on Update writes the ticks less the layer's to the worn
  library outfit (`Library::Update`, name kept; the Missing items popup first when it holds
  items not loaded), then the ticks go on. Greyed without the icon while no library
  outfit is worn, greyed with it while nothing but the layer's items is ticked, an NPC-only
  item is ticked, or the ticks equal the outfit. Tooltip `Update {0} with the equipped items.`
- `Equip All` at the right end of the first heading (§1): the ticks become the outfit and the
  layer as saved, so as they go on the items left off on the row and the adjustment go.
  Hidden when it would change nothing.

Checks: an item unticked on a dressed NPC comes off at once and stays listed, unticked, after
the window closes and opens again; an item added over an outfit stays until their situation
changes; Update while a Town outfit is worn updates that outfit and they wear it at once;
Wear puts the outfit back as saved; on a group, an outfit's item unticked goes to the group's
row as the window closes, and a close with an item outside the outfits ticked asks `Discard your
changes?` with the group named under it.
