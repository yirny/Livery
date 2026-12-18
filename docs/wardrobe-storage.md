# Wardrobe storage

The Wardrobe can hold the player's real items, not only the record of an outfit: an enchanted or
tempered piece need not be carried while nobody wears it. The player sees one concept, the
Wardrobe; the code keeps the record of outfits (`Library`) and the real items (`Storage`,
`src/Storage.cpp`) apart. Armor only (clothing and jewelry included), never weapons.

Built so far: stages 1 to 6, and stages R1 to R6 of the revision (§9). The storage is always on; the setting `Player
equipment` (§6.1) decides whether the player borrows from it and whether a save stores the
player's items. The feature ships with 1.4.0 and is developed on `feat/wardrobe-storage`.

## 1. Design

- The items are kept in a container Livery places in the save at run time (§2). No ESP.
- Storage is per save, not per character: the container and its contents are in the `.ess`, its
  reference in the co-save (§5).
- An item is known by its values (§3), never by a reference to the copy. Livery never creates an
  enchanted or tempered copy of an item.
- Livery never deletes, copies or creates a stored item. Every move is one item, checked by the
  counts on both sides (§4); a move that did not take changes nothing else and is reported.
- A copy Livery added is no real item (§3): it is never stored, kept on loan or handed to an NPC,
  judged copy by copy. One the player enchanted, tempered or renamed is theirs from then on.
- The window offers no general store-everything action: only armor an outfit or a collection
  holds may be stored (§3).
- Removing the mod: Release everyone gives every stored item back first (§7).

## 2. The container

- Base: `MS01CIldenesWardrobe` (`Skyrim.esm` `0x020FBB`), a wardrobe that holds nothing and does
  not respawn. `ContainerBase` checks both on the loaded record (a plugin may have changed it) and
  refuses with a log line otherwise; nothing is stored then.
- Placed at the first Store or the first item a save keeps on loan (§4.1), never before
  (`PlaceContainer`): `PlaceObjectAtMe(base, forcePersist
  = true)` at the player, then `Disable()`, so it is never drawn or reached. Log: `Storage:
  created container FF......`.
- Found by the recorded reference (`Container`): the FormID must be a reference made in game
  (`FF......`), not deleted, with that base. A recorded container that is not found is never
  replaced: Store, Take and Release everyone's return refuse with a log line, and the record is
  kept and written back, so a save never forgets where the items are.
- At each load, from a task after the co-save is read: `Storage: container FF...... holds N
  item(s)`, or an error line when it is not found.
- While no container is recorded (a lost co-save, or one a Livery without `STOR` wrote), the save
  is searched once per loaded game, as the window opens (`Storage::FindLostContainer`) or before a
  container would be placed: every reference made in game with that base, disabled and not
  deleted (`PlacedContainers`, one walk of the form map). The only one found becomes the
  container again (`Storage: adopted container FF...... holding N item(s)`); with several none is
  used, the log names each with its count, and the console reaches them (docs/DEVELOPMENT.md).
  The loans, the own items and the designations a lost record held are not recovered: an item
  that was on loan stays with whoever carries it.

## 3. Items

`StorageRules::Identity` (`src/StorageRules.h`, unit-tested): the armor's FormID, the FormID of
the enchantment the player gave it (`ExtraEnchantment`, 0 for none), its tempering (`ExtraHealth`,
1 for none; two readings within 0.001 are the same) and the name the player gave it
(`ExtraTextDisplayData` set by the player, without the tempering suffix; empty for none). Two
items with the same values are the same item (`SameItem`); several may be stored, and a row
stands for any one of them. A plain item (`IsPlain`) has none of the three: an enchantment that
is part of the armor's own record leaves it plain. Verified in game (2026-12-17): items the
player enchants alike share one enchantment form (`FF......`), also across a save and load and
with items enchanted later, and unlike strength or effects get another; so items alike stack.

An inventory is read one item at a time (`InstancesOf`): an extra list stands for as many items
as its count, the rest of the entry's count are items with no extra data.

What may be stored (`Storage::Candidates`, asked again by `Storage::Store`):

- Armor an outfit or a collection holds (`WardrobeArmor` in `Plugin.cpp`: the loaded pieces of
  every outfit and every chest, whatever `[Window] ItemChests` says), and not a copy Livery added
  (below); their other items of that armor may be stored.
- Not worn, not a favorite (`ExtraHotkey`), not a quest item (the entry's or the copy's alias),
  not an NPC's own outfit item (`ExtraOutfitItem`), not a copy Livery locked (`ExtraCannotWear`),
  not armor made in game (`FF......`, which no outfit can name), not an item on loan to them
  (§8; of items alike, as many unworn ones as their loans with those values past the worn ones:
  `LentUnworn` in `Storage.cpp`), which goes back by `Storage::Settle`, its loan with it.
- Any number of each: items with the same values are listed once, with their count
  (`Storage::Item::count`), and the storage lists them so too; but the plain limit below.

A stored item stays stored when its last outfit or collection is removed.

The plain limit (`Storage::RefusesPlain`, `StorageRules::OnSave`'s `kRefused`, unit-tested): the
Wardrobe manages one plain item per armor, the stored one and one on loan to anyone counted alike.
Every path that newly stores or keeps on loan judges it right before its move: a save (§4.1), an
update, each Store of Manage Stored Items (§6), so of several plain items of an armor in one operation one
goes in. Items with a player enchantment, a tempering or a name have no limit. A return (§8.1) is
always taken and never judged so. A plain item it refuses stays with its owner and the save still
succeeds: the player's is told per item on the HUD (`Livery: {0} stays in your inventory. The
Wardrobe already has an unmodified version of this item.`, `kHudPlainKept`) and on the window's
kept line (§6.2), an NPC's is not, and
a dressing that takes items off tells nothing. Log `Storage: left out by the plain limit armor
...`. Saves made before the limit keep what they hold: plain items over it and a plain item on
loan to an NPC stay as they are until a return or a Take.

A copy Livery added (a piece's `added` item, known by its `ExtraUniqueID`: `Assignments::AddedCopiesOf`)
is not the player's item while it is plain (`Dressing::IsAddedCopy`): no save stores it or keeps
it on loan, Your Inventory (§6) does not list it, and Player's Inventory neither counts it nor hands it
over (`OfferedPlayerArmor` in `Plugin.cpp`, `Dressing::MoveFromPlayer`). A form the player has
nothing of but such copies is not listed there, and the heading's tooltip then ends in `Copies
created by Livery cannot be transferred.` (`Request::copiesLeftOut`). Once the player enchants,
tempers or renames it, it is theirs: a release or a redress no longer takes it back
(`Dressing::Release`, `Upgrade`; log `The copy of armor ........ Livery added to ........ was
changed by the player; it stays with them`), the trade menu shows an NPC's, and it is stored as any
item. A copy that leaves the inventory (sold, dropped, put in a container) is not followed.

## 4. Moves

`Move` takes one item with `RemoveItem(armor, 1, reason, extraList, target)` and tells whether
it took: one less of the armor on the source, one more on the target, and one more item with the
same identity on the target. Anything else is logged with the six counts and reported as failed.

- `Storage::Store(owner, identity, allowed)`: the owner is the player or the window's NPC. Every
  refusal (the container recorded but not found, the plain limit of §3, no such storable item) is
  ruled out before the container is placed, so a refused request leaves nothing in the save.
  Reason `kStoreInContainer`.
- `Storage::Take(identity)`: from the container to the player, reason `kRemove`.
- Each logs `Storage: stored / took armor ........ (enchantment, tempering, name)`.

Contract: game thread; the Live Preview is ended first (it dresses through the inventory, and its
copies are no real items). Inventory pointers go stale at each move, so the items are read again
after every one.

### 4.1 A save

The Save page's Create (Wear Now on or off) stores the items of every piece it saves. An update
judges only what it changes: the Save page's Update (Update Existing) and the Dress page's Update
store and designate the items of the armor they add to the outfit (by its loaded pieces as the
library had them before the write) and of the pieces whose item the user chose again on the
Update Outfit popup (`ChangedPieces` in `Plugin.cpp`), and the Edit page's Done those of the
pieces the session added and of those whose item it changed, the items the page chose (`EditDone`,
docs/wardrobe-edit.md §4). A tick made earlier and a difference in tempering alone change nothing,
so an item taken out with Take is not managed again by an update of another piece, an own item
worn for an unchanged piece is neither stored nor designated, and an item worn in place of a
designated one that is away does not become the designation. This for the player or an NPC whose
3D is loaded, on whom the hotkey gives Full management and whom no group dresses (`StoresAtSave`
in `Plugin.cpp`, judged before the save's dressing); never for a group target or a Save only
window. With `Player equipment` at Inventory only (§6.1) the player's items stay out of it.

In the window of an NPC who is no follower (the teammate flag, `ManagesTheirItems`) the save puts
nothing of theirs under management, worn or carried: no store, no loan, no `OWND` record, no copy
in its place; their dressings pick from what they carry. The player's items the save names and does
not hand over are stored as ever, and the designations are made as ever. An item the save's
dressing hands them from Player's Inventory is a gift, theirs, as the window's gift line says
before the save.

- The item a saved piece stands for (`Storage::SavedItems`): the real item the Dress page ticked
  for it (§8.3, `SaveRequest::items`), looked for only in the inventory it was ticked in (theirs,
  or the player's), the worn one or an unworn one as its row was (`Storage::WantedItem`), never a
  twin with its values the other carries, but the player's that the save's dressing handed to
  the NPC (Create and Apply, an update that dresses), looked for on the NPC, the worn one first,
  so it is kept on loan as one saved without a dressing is, and in the player's only when the
  move did not take (`SaveTick::handed`); one in the storage (or on loan to an NPC) stays there,
  is designated by its values, and the save stores or keeps on loan nothing for its piece. Else,
  as its row's marks: the one the actor
  wears, else the best they carry (a player enchantment first, then the most tempered; of two
  alike, one that may be stored). For a row under Player's Inventory in an NPC's window: the one
  the player would hand over, the best not worn, the worn one only when it is their only one.
- What the save does with it (`StorageRules::OnSave`, unit-tested), under §3's rules but for a
  worn item's lock by Livery: not worn, it moves into the storage (`Storage::Store`); worn, it
  stays on and is recorded as on loan to its wearer (`Storage::KeepSaved`, the container placed
  first when there is none; log `Storage: kept on loan armor ...`). A plain item an NPC wears as a
  piece Livery put on them that was theirs (`Assignments::WearsOwnPiece`; not a copy it added) is
  replaced instead (`Assignments::StoreWornPiece`, `Dressing::StoreAndReplace`): it comes off, its
  lock first, and moves into the storage; once that took, a copy of its armor goes on in its place,
  locked, picked as a dressing picks it (one they carry, else a new plain copy, which a release
  takes back), and the piece names it; when it did not, the item goes back on and no copy is made.
  Log `Replaced the item of armor ........ moved from ........ with a new / carried copy`. A plain
  item an NPC wears that no copy may replace (an NPC Livery does not dress, or armor outside its
  pieces) stays theirs, unmanaged: no plain item is on loan to an NPC (§8.1). Nothing for one
  already on loan, and nothing for a plain one the plain limit refuses (§3). Favorites, quest items
  and an NPC's own outfit items are never stored.
- A plain item of the player's the limit refuses is never handed to a follower in the stored
  one's stead (`HoldBackPlain`): a save that dresses them takes it out of the hand-over before the
  dressing, the item stays with the player (the HUD tells it), and the dressing gives them what it
  gives a follower for that armor, one of their own, else a copy.
- An NPC's item stored, replaced or kept on loan, and one the player wears kept on loan, is
  recorded as theirs (`Storage::KeepSaved`, `Storage::StoreReplaced`; log `Storage: recorded as
  their own ...`), with whether they wore it, for their own clothes (§8.1) and their release (§7).
  An item the player does not wear is the storage's once stored: no record.
- A save takes nothing off: what the actor wears stays on, whether Livery dresses them or not. Gear
  outside the pieces that Livery would not let an NPC it dresses keep (`[General] UnusedSlots`,
  `Dressing::TakeOffExtras`) is kept on loan like any other worn item, comes off at the take-off
  check once the window closes, and goes into the storage at a later dressing (§8.1).
- Order (`StoreAtSave`): the library write first, and a refused or failed one stores nothing; then,
  with no preview on, the player's plain items the limit refuses leave a follower's hand-over
  (above), the designations the user gave up on the Update Outfit popup (below) go
  (`Storage::Undesignate`), and the player-enchanted items of the pieces it stores become the
  outfit's designated items for its pieces with none (`Storage::Designate`, by `StorageRules::FirstDesignations`; a
  piece designated already keeps its item); the saving target's row designations of the pieces
  whose designated item that changed go (§8.3); then the dressing the save makes (Create with Wear Now, an
  Update of the outfit they wear, the Dress page's Update), which so wears them; then each item is
  stored or kept on loan as it is now.
- The Update Outfit popup (`kDesignationPopup`, `DrawDesignationPopup` in `src/StoragePages.cpp`):
  an update (the Save page's Update tab after its Confirm, the Dress page's Update after its
  popup, each past the Missing items popup) whose saved pieces hold one whose item (`Piece::storage.item`, the row's marks) is not the item the outfit
  designates for that armor (`ExistingOutfit::designated`, `StorageRules::Designates`: a plain or
  tempered item, or another player enchantment) asks first (`AsksDesignations`); a piece nobody
  carries asks nothing, and its designation stays. Per such piece, under its name: `Original`, the
  designated item, and `Current`, the item saved now, each with its icon and marks, one of them
  chosen, Original at first, the chosen one in the green of a met condition. `Update` goes on with
  the save, the armor of the Current rows in `SaveRequest::redesignate` (the Dress page's Update
  hands it to `onUpdateWorn`): their designations go, and Designate then gives the piece the saved
  item when it has a player enchantment, else none, and stores that piece's item as an update
  stores what it changes. `Back` and Escape keep the window's edits and
  save nothing (the Missing items popup's answer goes too). The popup moves nothing; the dressing
  the update makes picks by §8 as always, so an Original kept that they carry or the storage holds
  goes back on. A save that dresses nobody does this only when the window saw an
  item to keep or designate among what it stores (`SaveRequest::keepsItems`, `StoringPieces`), or
  the popup chose an item again; the Dress page then follows what they wear
  and carry, its ticks with it, as after a Store of Manage Stored Items.
- HUD `Livery: stored {0} items in the Wardrobe.` for the items that went into the storage
  (stored, or replaced by a copy; not those kept on loan), which become the window's log (§6.2);
  those that were not are named on the window's error line (`Could not store {0}.`). Neither
  undoes the library write or the row.
- The window: `Piece::storage` (`stores`: a save would store or keep the row's item; `move`: which
  (`SaveMove`); `item`: its values, nullopt while nobody carries one), read at Open and after each
  dressing or move, with no preview on (`PieceStorageNow`; `ActorPieces::storage`); each outfit's
  designated items (`ExistingOutfit::designated`, from `Storage::Designations`) come with the
  outfit lists. The Save page (above its buttons) and the Dress page's Update popup show `{0}
  items will be stored in the Wardrobe.` for the ticked rows the save stores (`StoringPieces`: an
  update's changes alone) whose item goes into the storage at the save, the count the HUD message
  gives (`DrawStoreNote`, `StorageRules::GoesIntoStorage`, unit-tested): one stored or replaced;
  with a save that dresses the outfit (Create with Wear Now, an Update of the outfit they wear, the
  Dress page's Update) only a plain item in an NPC's window, as the dressing puts the others on and
  they stay on loan; none the save gives an NPC who is no follower (`GiftPieces`); none the plain
  limit refuses. No line for none. Its tooltip tells what moves now, what stays on, what a copy
  replaces on an NPC Livery dresses, and Manage Stored Items.

## 5. Co-save

Record `STOR`, version 1 (`Storage::Save` / `Load` / `Revert`, called from the `Assignments`
co-save callbacks): the container's reference FormID. Written only while a container is recorded;
no list of items is kept, the contents are read from the game each time. A record of another
version is skipped with a log line: the items stay in the container, out of reach, and until
another game loads no container is taken (§2) or placed in its stead, so nothing is stored or kept
on loan. The record itself cannot be kept: the next save writes none.

Record `LOAN`, version 1, written while an item is on loan (§8.1): the count, then per loan the
actor's FormID, the armor's, the enchantment's (0 for none), the tempering and the name (16-bit
length, then its bytes). Record `OWND`, version 1, written while anyone has an item of their own
recorded (§4.1): the count, then per item the actor's FormID, the item's values as in `LOAN`, and
whether they wore it at the save (one byte); the player's entries are of items they wore. Record `DSGN`, version 1, written once the first
designations ran (§8.2) or a save designated an item (§4.1): whether the first designations ran,
the count, then per designation the outfit's id, the armor's FormID, the enchantment's and the
name. A loan, an item of someone's own or a designation whose plugin is not loaded is dropped as it is read
(the item stays where it is). Once every record is read, a designation of armor its outfit no
longer holds as the library has it goes (`Storage::KeepHeldDesignations`, docs/wardrobe-edit.md
§5), as do `EXCL` and `RDSG` entries alike; an outfit the library does not have keeps its own. A
record of another version is skipped with a log line; a Livery
without `OWND` drops it at its next save, and nobody then gets an item of their own back from the
storage.

Record `CREP`, version 1, written while a collection has a representative (§8.8): the count,
then per entry the collection's id (chests.json's) and the kind's values without the tempering,
as `DSGN` holds them. An entry of a plugin not loaded is dropped as it is read, and one of armor
its collection no longer holds once every record is read. A Livery that does not know `CREP`
drops it: the collections show their items as they come.

Record `RDSG`, version 1, written by Assignments' co-save callbacks while a row has a row
designation (§8.3): the count, then per entry the actor's FormID, the row's situation by its key
(as `ASGN` writes it), the outfit's id and the item's values without the tempering, as `DSGN`
holds them (`Storage::WriteItem`). An entry whose actor, armor or enchantment is of a plugin not
loaded, whose row this session neither has nor keeps, or whose outfit is not on the row is
dropped as it is read, and one of armor the outfit no longer holds once every record is read
(`OutfitRows::KeepHeldArmor`). A Livery that does not know `RDSG` drops it: every outfit wears what
it designates.

A Livery that does not know `STOR` drops the record at its next save: the container stays in the
`.ess` with its items, and a later version takes it again as its window opens (§2), without the
loans, own items and designations. Release everyone before going back to such a version.

## 6. The window

`Request::offersStorage`: at Open, for the player or an NPC whose 3D is loaded; never for Save
only, a group target or an NPC whose 3D is not loaded. With it
the Wardrobe page's button row has `Manage Stored Items (N)` (`DrawStorageButton`) under the outfit
list, as wide as its column and level with Wear Now, N the stored items.

- Manage Stored Items (`kStoredItemsPopup`, `src/StoragePages.cpp`): two tabs as its heading,
  drawn as the Save page's (`Theme::BeginHeadingTabs`) with an icon before each
  (`Theme::HeadingTab`: a wardrobe, a backpack), `Stored Items` and `Your Inventory`, the
  tab's subtitle under them (`Theme::EndHeadingTabs`), each a table with one row for the items with the same values, the count after the
  name for two or more (`{0} ({1})`, `kStoredItemCount`); a tick per row, the count line `{0}
  selected`, or `{0} selected ({1} hidden)` while the search or the filter hides ticked rows; the
  tab's button (greyed with none ticked), then `Done` (Escape too), which closes it; no Back. A
  ticked row moves one item, hidden or not; a double-click moves the row's one item alone. The
  popup stays open over a request, greyed while it waits, and a failed move is named on its error
  line. It opens on Stored Items with no filter (`OpenStoredItems`). A change of tab keeps the
  search and the filter and clears every tick, so a button never moves a row of the other tab, and
  the error line. After a move both tabs' lists and the link's count are read again. N in the link
  counts the items, stored and on loan, not the rows.
- Stored Items: the stored items and those on loan (§8.1; on loan, one row for those lent to one
  actor and worn, or carried, by them alike); `Take`. A row on loan to an NPC whose 3D is not
  loaded is greyed, its person mark's hover adding `Not available until they are nearby.`. Its
  subtitle: `Taking actual items does not remove their entries from saved outfits.`
  (`kStoredItemsTabHelp`).
- Take (`TakeStoredRows` in `Plugin.cpp`): a stored item goes to the player (`Storage::Take`); one
  on loan to the player stays where it is, a worn one on, and is no longer on loan
  (`Storage::EndPlayerLoan`, log `Storage: ended the loan of armor ...`). One on loan to an NPC
  (`MoveFromBorrower`) moves from them to the player and is no longer on loan, nor theirs if it was
  (`Storage::TakeLoan`, log `Storage: took from its borrower armor ...`): a row of one they carry
  unworn moves at once; a row of one they wear asks first (`kTakeWornPopup`, `Take worn items?`,
  a line per such row: `{0}: {1} will wear a copy instead.` / `{0}: {1} will no longer wear it.`,
  Take / Back), then the worn one moves: a piece Livery put on them through
  `Assignments::StoreWornPiece` (taken off, moved, and a copy of its armor put on, locked, picked
  as their dressing picks it: one they carry, else a new plain copy), any other worn item taken
  off and moved with its slot left to them (refused while a lock keeps it on; it goes on again
  when the move does not take). Their model is rebuilt while the game is halted.
- Your Inventory: the player's items that may be stored (§3), whoever the window's target is,
  never an NPC's (`StorageListsNow`), its subtitle `Only items used in outfits or collections can
  be stored here.` (`kStorableItemsHelp`); `Store` (`Request::onStore`, `StoreRows`). A plain item the plain limit refuses (§3) is greyed,
  its hover giving the reason (`The Wardrobe already has an unmodified version of this item.`,
  `StorageItem::refusal`); one the limit came to refuse after the list was read is judged again
  right before its move and stays, with the HUD notice. An item changed since its Take
  (tempered, enchanted, renamed) is listed as any other, with no outfit to look for; armor that
  left every outfit and collection can be taken but not stored. Every Store is judged as a
  save's storing is (§2, §3); nothing stores every row at once. Offered at Inventory only too
  (§6.1).
- Both tabs' tables are 44 font sizes wide and 14 rows tall (`kTableWidthInFonts`,
  `kTableRowsTall`), so the popup keeps its size as items move. Over the table, in the small font:
  `Search by name` (ASCII case ignored; Escape with text typed clears it), `Filter by outfit`
  (while a row is ticked, a cross inside it right before its arrow clears it; `Theme::FieldStyle::
  clearable`) and `Columns`. The search and the filter are both tabs' (the filter offers what
  either tab's list calls for, `StorageBrowser::Refresh`'s `a_others`), the search kept until the
  window leaves the target; the columns and the sort are both tabs', kept in Livery.ini.
- Columns (`StorageBrowser::Column`, `src/StorageBrowser.h`, unit-tested): Name (always), then as
  ticked in `Columns` (`[Window] StoredItemColumns`, default `Enchantment,Improvement,Class,Type,
  Outfits`): Enchantment and Improvement (labelled by the bolt and the hammer, their names on
  hover; the marks a piece shows after its name, here in cells of their own), Class (Light,
  Heavy, Clothing, Jewelry: `ArmorInfo::ClassOf`), Type and Slot (as the Dress page's), Outfits
  (the icons of the outfits that use the item, in the Wardrobe's own order, as many as fit, then
  `+N`; their names on hover) and Collections (their names; offered only with
  `Request::offersChests`).
- An outfit uses an item (`MakeStorageItem` in `Plugin.cpp`) when it holds its armor; one with a
  player enchantment only when the outfit also designates it, for everyone (§8.2) or on someone's
  row (§8.3, `Assignments::RowDesignations`). Marks after the name, in the text colour: a person
  on an item on loan (`Worn by {0}.` / `Held by {0}.`; the player's `Worn by you.` / `In your
  inventory.`), a broken link on one no outfit uses (`Not used in any outfit.`). One the window's
  actor wears that the Dress page's ticks not gone on yet leave off (its armor unticked, or
  another item of it ticked) reads as held (`UntickedOnDressPage`); Take still takes it as worn.
- Sort (`StorageBrowser::Click`): a click on a label sorts by its column, a second one on the
  first key reverses it; the three columns clicked last count, the last first, then the name
  (`[Window] StoredItemSort`, `-` before a reversed column). Enchantment: a player enchantment,
  then the armor's own, then none; Improvement: the most tempered first; Outfits: by the first
  outfit's place in the Wardrobe (categories in order, then Uncategorized, each by its custom
  order), none last; Collections by the first's place in the Collections tab. Only the first
  key's arrow shows.
- Filter (`StorageBrowser::Refresh`): the outfits that use a listed item, then `No outfit` while
  an item has none (the broken link's rule), then the collections holding a listed item's armor,
  under `Outfits` and `Collections`; an item passes with any ticked row, and the search too.
- A player enchantment's bolt is purple wherever a row stands for a real item (the Dress page,
  these tables, the Update Outfit popup), its hover starting with `Enchanted by you.`
  (`Piece::playerEnchanted`, `EnchantMarks`); the armor's own stays blue.

Handlers (`AttachStorage` in `Plugin.cpp`, game thread): `onStorageList` (as Manage Stored Items
opens), `onStore` and `onTake` (the ticked rows as indices). Each runs `RunStorageRequest`: the
preview ends, the items move one at a time, the lists are read (`StorageListsNow`), the preview
begins again on what the actor wears, and the window gets `OutfitList::storage` with what did not
move as its error. `g_storedRows` / `g_storableRows` hold each row's owner and identity, index for
index with the lists as handed over, and are cleared in `LeaveTarget`. The window keeps the
Wardrobe page's edits across these requests (`ShowOutfitList` skips `FillManageForm` when
`storage` is set) and unticks both lists. After a move the Dress page follows the actor's items
(`OutfitList::actorPieces`), and in an NPC's window its Player's Inventory follows the player's
armor now (`g_offered`, read again by `OfferedNow`; every handler of the window reads it). Its
ticks stay (`OutfitList::keepTicks`, `FollowActorPieces`): a piece whose tick and item were what
the actor wore follows what they wear now (an item on loan to them that a Take took: the copy in
its place, or nothing); any other keeps its tick, on the item with its values
(`StorageRules::SameItem`) that can be ticked, in its place first, else in another (a stored item
taken: Player's Inventory; an item ticked and stored: Stored Items, listed last for it if it was
not, §8.4, `ListStoredTicks`), and is unticked when none is
left; an own row's tick goes to the piece's primary item now. The ticks handed over are dropped
(`g_dressTicks`), their items' places as they were, and the window hands them over again.

At Open only the stored list is read (the link's count); the storable list needs the preview
ended and is read as the popup opens.

### 6.1 Player equipment

The storage has no switch: every dressing picks by §8's order, NPCs borrow (§8.1), saves store
(§4.1) and Manage Stored Items offers Store. `[Player] Equipment` (`Settings::PlayerEquipmentMode`), the
settings page's `Player equipment` dropdown (Immersion, after NPC reaction), decides the player's
part:

| Value                    | The player borrows (§8.1) | Copies for the player | A save stores the player's items |
| ------------------------ | ------------------------- | --------------------- | -------------------------------- |
| `ItemsAndCopies`         | yes                       | yes                   | yes                              |
| `ActualItems` (default)  | yes                       | no                    | yes                              |
| `InventoryOnly`          | no                        | no                    | no                               |

- Copies: `Settings::PlayerAddsMissingPieces`. Without them (`Request::carriedOnly`) the piece
  lists fade what the player would not get; a stored item they may borrow counts as carried
  unless InventoryOnly (`Request::borrowsStored`, `FadesNotCarried`). The Dress page greys such a
  row and never fills it with a copy (§8.4); its Add from Wardrobe... and Add from Collection...
  are offered at every value, a collection's rows at Inventory only filled from the player's own
  items alone.
- InventoryOnly (`KeptFromStorage` in `Plugin.cpp`): a save neither stores nor keeps on loan an
  item of the player's, in their window or an NPC's, nor one it hands to an NPC from Player's
  Inventory (Create with Wear Now, an update that dresses them: the armor of those ticks), which
  becomes the NPC's. The NPC's own items are stored as always, a player enchantment is still
  designated, and Manage Stored Items keeps Take and Store: a Store there is the player's act,
  and the item then waits for a Take, as the player does not borrow.
- Items ticked under Player's Inventory always move to the NPC as the ticks go on
  (`MovePlayerPieces`), never a copy Livery added to the player (§3); an NPC whose 3D is not
  loaded and a group get copies (`Request::movesFromPlayer`).
- An INI without the key gets it appended from `[Player] AddMissingPieces`, the setting it
  replaces (`1`: `ItemsAndCopies`, else `ActualItems`; `MigratedPlayerEquipment`), and a missing
  key (an INI that could not be written) reads the same. The old keys `AddMissingPieces`,
  `[General] StoreActualItems` and `[Transfer] MoveFromPlayer` stay in such an INI, unread.
  Restore defaults writes `ActualItems`.

### 6.2 The last save's stored items

- The log (`g_storeLog` in `Plugin.cpp`): the items the window's last save that put one into the
  storage stored (§4.1: stored, or replaced by a copy; not those kept on loan), those alike from
  one owner once, the player's first, then the NPC's, each by name. A save that stores none
  leaves it; the close clears it; a switch keeps it. Its rows go to the window with every
  reading of the stored items (`StoreLogNow`, `OutfitList::storeLog`, `Request::storeLog` at
  Open), each count cut to what the storage still holds of it (those alike shared out in the
  log's order); a row at 0 leaves for good, so a lent item returned later does not come back.
- The line, under the button rows of the Dress, Save and Wardrobe pages while
  `Request::offersStorage` and the log has a row (`DrawStoreLog` in `src/StoragePages.cpp`):
  `{0} items stored in the Wardrobe.` (the items), then the inline link `Retrieve`. On hover its
  items with their icons, then `Retrieve moves them to your inventory.`. As a save replaces the
  log, the line's fill lights and fades over `kLightSeconds`, as a condition opened from the
  Applies text does.
- The kept line, in the log line's place while the log has no row (the HUD is hidden under the
  window): the player's items the plain limit kept (§3) from the last save, Store (Manage Stored
  Items, the item dropdown) or collection editor's leave that kept one (`g_keptLog`, `LogKept`;
  a save that stores an item clears it, so does the close), `{0} items kept in your inventory.`
  (the items, `StoreLog::keptCount`); on hover their names, those alike once with their count,
  then `The Wardrobe already has unmodified versions of these items.`. It lights as the log
  line does; no link.
- Retrieve's popup (`kRetrievePopup`): `Retrieve Items`, `Select the items to move to your
  inventory.`, the count of the ticked rows, the rows as Manage Stored Items draws them (10 rows
  tall at most); with any of the NPC's, under `Your Items` and `{0}'s Items`. The player's rows
  are ticked as it opens, the NPC's not: theirs to get back at their release (§7). `Retrieve`
  (greyed with none ticked) closes it and hands the rows to `Request::onRetrieve`: each row's
  items, as many as it counts, go to the player by `Storage::Take`, which ends an NPC's record
  of one as theirs (`RetrieveRows`, through `RunStorageRequest`; HUD and error as Take's), and
  the log counts them no more. `Back` and Escape close it.
- The popup that explains the storage once (`kStorageIntroPopup`): after the first save that
  put an item into the storage while `[Window] StorageExplained` is not 1
  (`Settings::StorageExplained`, written at once by `SetStorageExplained`; not in the INI
  template, kept by Restore defaults), over the Dress page: `Your Wardrobe now stores actual
  items`, what a save does and where to get the items back, with Player equipment at Inventory
  only that the player's own items stay in their inventory, then `OK` (Enter, Escape).

## 7. Release

A release gives back the state from before Livery (`Storage::Release`, after Livery's locks are
off and an NPC's own pieces are back on).

- The player (Restore Outfit, and the player's part of Release everyone): no item is on loan to
  them any more; every item on loan stays where it is, a worn one on (`Storage: left with its
  owner ...` for one of their own, `Storage: N item(s) on loan to the player stay with them ...`
  for the others). Each item of their own in the storage (one they wore at a save, §4.1) comes
  back to them (`Storage: gave back ...`) and goes on, without a lock, while nothing they wear
  covers its body slots. The Wardrobe keeps its other items, for the player to take.
- An NPC (Restore Outfit, a group member's release; `ReleaseActor`): their own items a save took
  (§4.1, record `OWND`) are paired with their loans by the item's values
  (`StorageRules::PairOwned`, unit-tested). A loan on an item of theirs ends, and the item stays
  with them (`Storage: left with its owner ...`); any other loan they carry, worn or not, goes
  back into the storage (`Storage: returned ...`). Each item of theirs no loan answers that is in
  the storage by its values comes back to them (`Storage: gave back ...`), and one they wore at
  the save goes on, without a lock, while nothing they wear (their own pieces back on) covers its
  body slots; else it stays in their inventory, as the outfit they wear may hold a stronger item
  for that slot. One lent to someone else, taken by the player, or changed
  since (tempered, enchanted, renamed) does not: its record ends as it leaves the storage
  (`Storage::Take`, `Lend`), or it is not found (`... is not in the storage as it was`). Their
  records end with the release, except while the container is out of reach: those of their items
  no loan answers stay, as the items are still in it.
- A death: the loans stay on the corpse and end; their items in the storage stay there and their
  records end (`Storage::ForgetDead`). A release of someone dead does the same. The player's death
  is a release like any other of theirs: nothing of theirs is forgotten.

Release everyone: both paths (the settings page's button and `[Uninstall] ReleaseEveryone=1`)
call `Storage::ReturnAll` after `Assignments::ReleaseEveryone` (`ReturnStoredItems` in
`Plugin.cpp`). `ReleaseEveryone` releases the storage's part of each actor it releases, as above;
`ReturnAll` does so for any other actor in memory with a loan or an item of their own, then gives
every stored item to the player by `Take`, then deletes the container (`SetDelete`) and clears its
record and the NPCs' items if it holds nothing at all and no item is on loan; log `Storage:
returned N item(s) to the player and deleted container FF......`, HUD `Livery: returned {0} stored
items to you.` when any came back. A container that still holds something, or has an item on loan
to an actor not in memory, stays with its record, so a later release can finish. An item of an
NPC not in memory goes to the player with the rest.

## 8. Dressing

A dressing (`Assignments::Wear`) picks each loaded piece of the library outfits it puts on, the
base and the layer, in this order (`StorageRules::RankFor`, `Dressing::Rules` from `RulesFor` in
`Assignments.cpp`):

1. The item it was told to put on, its tempering too (`PieceRule::exact`): the one the Dress page
   ticked (§8.3), in the dressing its ticks or the save make only, whatever its enchantment; for
   an NPC never a plain one from the storage (§8.1).
2. The item the actor's row designates for the piece (§8.3), else the outfit's designated item
   (§8.2; `StorageRules::DesignatedFor`); the most tempered of those that fit. A row's item with
   neither a player enchantment nor a name designates none.
3. The most tempered item with no player enchantment.
4. A plain item they carry; else, for an NPC, a plain copy Livery adds; for the player, one from
   the storage (§8.1) but with InventoryOnly, else a plain copy with ItemsAndCopies (§6.1), else
   nothing.

An item with a player enchantment neither the row nor the outfit designates is never worn for it,
unless the dressing was told to put it on (1): a worn one comes off first, unless another mod
locked it. An item the Dress page ticked
of armor of no library outfit goes on first too, by a rule only for it
(`PieceRule::wardrobeOrder` off), the armor's other items keeping the order of docs/design.md §2. A copy Livery adds goes on while the actor's other
items of that armor are locked (`LockOtherCopies` in `Dressing.cpp`), so the engine, given no extra
list, cannot put one of those on in its place; one that goes on anyway comes off again (the piece
counts as refused; the copy added stays, logged). A copy the engine refuses is taken back, unless
they carry another item of that armor, which a removal with no extra list could take: it then
stays, logged (`... did not go on; it stays with them beside their own`). Equal ranks keep the
worn item. Armor of no library outfit (the Default's items, the Dress page's added items) keeps
the order of docs/design.md §2. A menu's replenish and upgrade (`Dressing::Replenish`, `Upgrade`)
pick by the same order, from what the actor carries.

### 8.1 Loans

- Who borrows (`MayBorrow`): the player but with InventoryOnly (§6.1), and an NPC who is a
  follower at that dressing (`Actor::IsPlayerTeammate`, a quest's temporary teammate included),
  assigned by hand, on whom the hotkey gives Full management (`Assignments::SetMayBorrow`,
  `HasFullManagement` in `Plugin.cpp`). No setting. Never a spouse who is not following, any other
  NPC with Full management, or a group's member, whose corpse would keep the item. Verified in
  game with Simple Follower Framework (2026-12-17): the flag is set as a follower is recruited,
  stays while one is told to wait, and falls only at a dismissal. Losing the
  status recalls nothing and undresses nobody: a loan they wear stays on until a dressing takes it
  off, then returns and is not lent again; their own items stored while they were a follower still
  come back with their own clothes and at their release. Following again starts no dressing.
- Before the dressing (`Storage::Lend`), for each piece it puts on: the best stored item for the
  piece moves to them when it outranks the best item they carry (`StorageRules::ShouldLend`), for
  an NPC never the last item the player's outfits need (§8.9); a
  stored item neither designated nor tempered only to the player (an NPC wears a copy). A plain
  item is never lent to an NPC, not even the one the Dress page ticked (`StorageRules::MayLend`):
  the stored item stays, and they wear one of their own of that armor, else a copy. The move is
  checked as in §4 and recorded as a loan: the actor and the item's values. Log `Storage: lent
  armor ...`.
- After every dressing (`Storage::Settle`): a loan they wear stays; one they carry unworn goes back
  into the container (`Storage: returned armor ...`), an item of their own too; one they no longer carry (sold, given, taken
  in a menu) is no longer on loan, and an NPC's record of it as theirs (§7) ends. A return that did
  not take keeps the loan for the next dressing. A dressing that ends in their own clothes because
  every piece is gone settles too.
- As a trade or container menu that listed an NPC's items closes (`Storage::EndLoansGone`, from
  `Assignments::ReplenishTaken`, before any copy is added): a loan whose item they no longer carry
  ends at once, and their record of it as theirs with it; the item is the player's, as after
  Manage Stored Items' Take. Same log line as Settle's. One they still carry stays on loan.
- Their own items (§4.1, record `OWND`) come back before a dressing (`Storage::TakeBack`, in
  `Wear` and `ReturnToOwnClothes`): for their own clothes (no base and not Nothing, a layer over
  them too), each item of theirs in the storage they wore at the save; for the Default's items,
  each of an armor among them. It goes on without a lock and is on loan to them again (`Storage:
  took back armor ...`). Any other dressing that takes it off returns it to the storage like any
  loan: a situation's outfit puts it in the storage, and the return to their own clothes brings
  it back on. Who borrows does not matter here: the item is theirs. A return by a dressing is not
  in the last save's log (§6.2).
- A release (§7): the player keeps what is on loan to them and gets their own items back; an NPC
  keeps an item of their own, gets back those in the storage, and returns the others, after
  Livery's locks are off.
- A death leaves the loans on the corpse and forgets them (`Storage::ForgetDead`); Corpse loot
  never removes an item on loan (`ReleaseDead` takes those out of the copies it may remove).
- Only a dressing borrows: a 3D load, a worn-gear pass and a menu's replenish use what they carry.
  A save keeps an item worn on loan without moving it (§4.1). The player who takes a loaned item
  off by hand keeps it until their next dressing, and for good at a release.
- The window reads the stored items again after each change it asks for (`OutfitList::stored`),
  so `Manage Stored Items (N)` follows a loan or a return. With ActualItems, a stored item with no
  player enchantment (`StorageItem::lendable`) counts as one the player carries
  (`FadesNotCarried`): its row is not faded, and the outfit lists' carried mark
  and the Wardrobe page's Wear Now count it. A stored player-enchanted item does not, even one an outfit designates.

A loan is known by the item's values (§3): of two items alike, either answers it.

### 8.2 Designated items

A designation (`StorageRules::Designation`): a library outfit's piece, by the outfit's id and the
armor, and the item's values without its tempering (`StorageRules::Designates`), so an item
tempered since stays designated, and two items with the same armor, enchantment and name are one
for it. Designations are the save's (§5). A save of an outfit adds them, and an update changes one
only by the user's choice on the Update Outfit popup (§4.1); no window shows them otherwise yet.

- When an update takes the armor out of the outfit, the piece loses its designation; when the
  outfit is removed, all of its designations go (`Storage::KeepDesignations`). Those another save
  holds for a removed outfit stay unused: an outfit's id is never given again.
- The Wardrobe page's Duplicate gives the copy its source's designations (`Storage::Designate`),
  in this save only: another save has none for it. No row designation goes with them, as the
  copy is on no row.
- The first designations (`Assignments::DesignateWornOnce`): once per save, as it loads, or before
  the first dressing by this order when that comes first. Each player-enchanted item Livery has on an
  actor in memory as a piece of the library outfit it wears that holds the armor (the layer
  first) becomes that piece's designated item; none for a piece that has one, and none where two
  different items would fit one piece (`StorageRules::FirstDesignations`). Log `Storage: the
  first designations of this save: N of M worn player-enchanted item(s)`. An actor not in memory
  then is not read: their enchanted pieces give way to others at their next dressing.

### 8.3 The Dress page's items

The Dress page lists real items, not only armor (`CaptureWindow::PieceItem`, `Piece::items`, read
by `PieceItemsOf` in `Plugin.cpp` at Open and after each dressing or move, with no preview on),
for the player and an NPC whose 3D is loaded; a group target, an NPC whose 3D is not loaded and
Save only keep one row per armor.

- Rows: one per item of an armor in one place, those with the same values (player enchantment,
  tempering, name), favorite (`ExtraHotkey`) and loan to the window's actor once, the count after
  the name for two or more (`{0} ({1})`). The name is the one the player gave it, else the
  armor's. Marks, in the text colour but the first two: enchantment and tempering as a piece's; a
  star on a favorite, with no hover text; a filled wardrobe (`Theme::HeadingIcon::kWardrobeFilled`)
  on as many items as are on loan to the window's actor with those values, the worn ones first,
  never on every item alike (`MarkLoans`; `From the Wardrobe.`); an outlined wardrobe on a copy
  Livery added to them (`Provided for this outfit.`; `HeldItemsOf` lists it apart from their own
  items alike); none on their own item, even of armor the Wardrobe knows, and neither wardrobe
  under Recently Saved (§8.5); a dressed form on an item an outfit designates (§8.2; `Saved in
  {0}.`, the outfits in quotes).
- Places: the window's actor's items (as `CollectArmor` lists their armor; armor created in game
  is left to its piece's own row); in an NPC's window the player's (as Player's Inventory offers
  them: no quest item, no copy Livery added, a favorite only with `ProtectFavorites` off, a worn
  one only with `ShowPlayerWornPieces` on); then the stored items, and those on loan to anyone
  else (`ItemPlace::kStorage`; those on loan as the next item says), listed only under `Stored
  Items` once it is loaded (§8.4); the armor of every one is read from the opening
  (`AddStoredPieces`), in an outfit or not. The stored items are greyed for one who never borrows
  (§8.1, `StorageRefusal`): the player with Inventory only (`Not available while Player equipment
  is set to Inventory only.`), a group's member (`Members of a group don't take items from the
  Wardrobe.`), an NPC who is no follower (`Only followers take items from the Wardrobe.`); and for
  an NPC a plain one (`Followers wear a copy of unmodified items instead.`, `PlainRefusal`). The way
  to give a non-follower a stored item is Take, then Player's Inventory in their window.
- Items on loan to someone else (`PieceItem::lentTo`): one on loan to an NPC whose 3D is loaded,
  for a window's actor who borrows (`BorrowsStored`, as `Request::borrowsStored`), has a person
  mark after its name (`Worn by {0}.` or `Held by {0}.`) and can be ticked, but a plain one for
  an NPC; any other (on loan to the player, to an NPC whose 3D is not loaded, adding `Not
  available until they are nearby.`, or for one who may not have it, adding the reason above) is
  greyed with that text, but for one who never borrows with the reason above alone, as a stored
  one. While a tick of the Dress page is on it (not the Edit page's), its person
  mark is in the caution colour and reads what the tick changes (`PieceItem::taking`):
  `{0}: {1} will wear a copy instead.` or `{0}: {1} will no longer wear it.` for one they wear,
  `Held by {0}.` for one they carry, then `The item moves when you close Livery, switch
  characters, or apply an outfit.`; so does the Dress page's item dropdown on the entry that shows
  the ticked item. A tick on one they wear asks first
  (`kTakeLentPopup`: `Take item from {0}?`; `{0}: {1} will wear a copy instead.` for a piece
  Livery put on them, else `{0}: {1} will no longer wear it.`; `The item moves when you close
  Livery, switch characters, or apply an outfit.`; Take / Back); one they carry is ticked at
  once. Nothing moves at the tick: as the ticks go on (the close, a switch, Create with Wear Now, an
  update that dresses them; `RecallTicked` right before the dressing) the item comes back into
  the storage from them (`Storage::Recall`, log `Storage: recalled from its borrower armor ...`;
  as Take of §6 does: their worn piece through `Assignments::StoreWornPiece`, a copy put on, any
  other worn item taken off with its slot left to them), and the dressing lends it
  (`Storage::Lend`, which ends an NPC's own item's record). One that does not come back is logged
  (`could not be taken back for the Dress page's tick`) and the dressing picks by §8. A Create
  without Apply (its designation names the item; it stays with them), the Live Preview, Back, an
  untick and a dressing that drops the ticks move nothing; a tick that follows its item after a
  Take, a Store or a Retrieve stays only on an item on loan to the same NPC, or to none.
- A piece's own row stands for its primary item (`PieceItem::primary`), under the piece's
  heading: the one the window's actor wears; else theirs a dressing in what they wear picks
  (§8's order, `Assignments::RulesNow`), or for other armor the best by player enchantment, then
  tempering; else, for a piece under Player's Inventory, the player's they would hand over. Its
  other items are listed under their places' headings. With no primary item the piece keeps its
  own row (an outfit's piece nobody carries: a copy).
- Ticks: one row per piece at a time (`State::pieceItem`); ticking another item of a ticked piece
  changes only which one goes on, and the Live Preview, which shows the armor, is left as it is.
  Reset and the ticks given back after a save tick the primary item (`DefaultItemOf`), Wear on a
  loaded outfit the item its row stands for (§8.4). The
  Save page names the item ticked, and a save designates, stores or hands over that item
  (`SaveRequest::items`).
- As the ticks go on (`DressTicks::items`, `Assignments::WearTicks`): a player's item moves to the
  NPC (`Dressing::MoveFromPlayer` with its values) and is theirs, a stored one is lent
  (`Storage::Lend` by `PieceRule::exact`, as §8.1 allows: a plain one to the player alone, unless
  they carry one alike), and each goes on first in that dressing and in the save's own
  (`RedressOptions::items`, `Changes::items`), so Create and Apply wears what was ticked. A plain
  one goes on while their other copies of the armor are locked (`Instance::alone`). A tick is for
  that wearing only: it writes no designation, and the next dressing or a menu's upgrade picks by
  §8 again, the tempering ticked with it.
- Row designations (`OutfitRows::Row::designations`, `StorageRules::Designation`; co-save `RDSG`,
  §5): set by the item dropdown alone (§8.7); entries the Dress page's ticks made before the
  revision stay and show there. A dressing picks by the row's before the outfit's (§8). They go with the outfit off the row
  (`OutfitRows::Take`, a `Place` that replaces it, `Assignments::ForgetOutfit`), with it on a
  Situations page drag, and are hidden with a gone outfit (`WithoutGone`, `KeepGone`). The
  Wardrobe page's Wear Now and the Situations page's save keep them. A save or the Edit page's
  Done that changes a piece's designated item (§4.1, docs/wardrobe-edit.md §4) drops the target's
  row designations of that piece on every row (`Assignments::ForgetDesignations`); other actors
  keep theirs. The item dropdown shows the row's (§8.7).
- The Edit page lists the same item rows with its own ticks and its own item per piece
  (`State::editItem`; docs/wardrobe-edit.md §3.2): its outfit's heading first, each piece on the
  item it designates; a tick never asks before taking an item from an NPC, as it only chooses the
  item the outfit names, which its Done designates (§4.1).

### 8.4 The Dress page's loaded lists

The Load page opened by the Dress page's `Add from Wardrobe...` or `Add from Collection...`
lists the selection on the Dress page and ticks nothing; its button is `Add` (`Load` stays on
the Edit page's Load page, which ticks an outfit's pieces on that page and lists the outfit, a
collection or Stored Items under its own headings, `State::editSources`; docs/wardrobe-edit.md
§3.2).

- Headings (`State::inventorySources`, `ShownSource`, `ListSections`): after the actor's own
  groups, one per outfit, collection and Stored Items added, in the order added, each kept until
  the window leaves the target (Open, a switch); a dressing, an Apply and a save keep them. Adding
  one already listed keeps its place, its heading and rows as they are now; the list scrolls to
  the heading added (`State::scrollToSource`). An outfit or a collection removed from its file
  takes its heading with it (`FollowSources`); one renamed or edited follows. No heading
  is taken off by hand. A heading with no row is not drawn. A Store of an item ticked here lists
  Stored Items last, with no scroll, if it was not, so the tick that followed the item stays
  listed (§6, `ListStoredTicks`).
- Rows: an outfit's heading (`"#{Name}"`, the bare form) and a collection's (the chest) list one
  row per armor (`SourceItemOf`): the outfit's designated item (§8.2) while it can be ticked at
  once (`TickableAtOnce`: not greyed, not on loan to an NPC) or while the piece is ticked on it on
  loan to an NPC (`TakenLentRow`), else the piece's own row's item (`DefaultItemOf`). Stored
  Items (the wardrobe, its (?) `Selected items come out of the Wardrobe when you close Livery,
  switch characters, or apply an outfit.` / `They go back when no longer worn.`) lists every
  `ItemPlace::kStorage` row (`StoredRows`). Each list
  keeps the column sort. The same row may stand under several headings: its tick is the piece's
  on that item (`State::pieceItem`), so all of them tick together, and the count line counts it
  once. An item with the same armor but other values is another row, never ticked with it.
- A designated item that cannot be ticked at once (`StandInFor`, `PieceRow::standIn`): the
  outfit's row for the piece keeps the item `DefaultItemOf` gives, its tick and its effect, but
  shows the designated item's name and marks with a warning mark after them
  (`Theme::HeadingIcon::kWarning` in the error colour), never silently another item. A tick on
  that row, while the designated item is on loan to an NPC it may be taken from (§8.3,
  `DesignatedLentRow`), worn or carried, asks first (`kTakeLentPopup`, as §8.3 says): Take ticks
  the designated item, and the row then shows it with its person mark; `Wear Another Item` or
  `Wear a Copy` (as the warning says, none when nothing would go on) ticks the row's own item;
  Back ticks nothing. Wear and Reset tick the row's own item, never one on loan to an NPC not
  ticked yet. The mark's hover text (`StandInWarning`): why, its greyed row's reason or who has it
  (`Worn by {0}.`, `Held by {0}.`, the refusals of §8.3), else `In your inventory.` for an item
  the player carries that the list leaves out (`DesignatedItem::withPlayer`, read with the
  outfits), else `The item saved with this outfit could not be found.`; then what goes on when
  the row is ticked (`WornInstead`): `Another
  item will be worn instead.` for a real item (the row's, or a stored one a dressing lends, §8.1,
  `Request::borrowsStored` now for an NPC too), `A copy will be worn instead.`, or nothing for a
  row faded as not carried. A save of that row designates or stores the item it wears, as for
  any row; an update of that outfit asks as §4.1 says. None where the Dress page lists no real
  items (a group, an NPC whose 3D is not loaded, Save only: `ListsRealItems`), which cannot tell.
- Wear on a loaded outfit's heading (`WearRows`; the worn outfit's Reset text and tooltip): the
  ticks become exactly its pieces, each on its row's item, and the Live Preview follows as for
  Reset. Not offered while those are the ticks, nor for Save only; a collection and Stored Items
  have none.
- The Load page from the Dress page, for an actor (not a group): `Stored Items` first in the left
  column, an outfit row with the wardrobe and no grip, then the `Outfit List` label over the search
  and the outfits (the label shows on every outfit Load page). Selected, the right column shows
  its name with the wardrobe as an outfit's name shows, `N items` and its rows read only with their marks, those the Dress page
  greys greyed with their reason; the preview keeps the ticks. Greyed with `Stored items are not
  available while the NPC is far away.` / `Move closer to the NPC to access them.` for an NPC
  whose 3D is not loaded (no item rows), else with `No items are stored.` while it has no row.
- Every target but Save only has Add from Wardrobe... and Add from Collection...
  (`Request::offersWardrobe`), the player who gets no copies (§6.1) too, Stored Items on the Load
  page. For them a row no real item fills (the piece's own row, faded: `FadesNotCarried`) is
  greyed on the Dress page, its hover `kNotCarriedHint`, never filled by a copy; one ticked stays
  clickable, so its tick can go. The Load page's `Add` is greyed with `None of its items is
  available.` while none of the selected outfit's or collection's rows would be filled
  (`NothingWearable`). `Wear` on a loaded outfit's heading ticks the filled rows alone
  (`WearRows`), and while it leaves one out its tooltip ends in `Some items are unavailable.` /
  `Only available items will be equipped.`; with none filled it is not offered. The Edit page,
  which chooses an outfit's items, greys none.
- The Load page from the Dress page is titled `Add from {0}`: `Wardrobe` with the wardrobe, or
  `Collection` with the chest, over the actor's summary line (`DrawAddFromHeading`); from the Edit
  page and the collection editor it keeps the actor's name.
- Folding (`Theme::FoldListHeading`, `IsFolded`): every heading of the Dress page folds, a click
  anywhere left of its link (Reset, Wear, Clear) or of the list's right end; the "(?)" shows its
  help on hover or while the heading has the keyboard focus. A closed heading's rows are not drawn
  and the list's height leaves them out; their ticks stay and go on as ever, so a closed heading
  holding a ticked row is marked where a ticked row's mark goes (Vanilla and Nordic: the equipped
  mark; Modern: a dot in the accent's colour), the heading's text starting past that column then;
  unmarked, it starts where a list heading's does (in Vanilla and Nordic left of a tick row's
  text, so it moves right as a heading holding a ticked row closes). The actor's groups' headings (`State::foldedGroups`) stay open or closed until the
  game closes, for every target, written nowhere; a loaded heading (`ShownSource::folded`) goes
  with its source, and a Load of it lists it open. The Edit page's headings fold alike, the
  actor's groups' sharing their folds with the Dress page's.

### 8.5 Recently Saved

The Dress page lists the items of the outfits saved last under `Recently Saved`, its last
heading, after what the Load page added, for every target (one row per armor where §8.3 keeps
one).

- History (`g_recentOutfits` in `Plugin.cpp`, `StorageRules::NoteRecent`): the library ids of the
  last `StorageRules::kRecentOutfits` (3) different outfits saved, newest first; an outfit saved
  again moves first. It is the game's, not the save's: kept until the game closes, whatever save
  is loaded, and written nowhere. It takes an outfit at every save of the Save page (Create, Create
  and Apply, Update Existing, its items alike or not) and of the Dress page's Update. A Clean Up,
  a Duplicate, a category change and an Apply add none. An outfit
  removed leaves it (`onManageRemove`); one gone from the library is not listed anyway.
- Rows (`RecentRows`): each outfit's as a loaded outfit's heading lists them (§8.4,
  `SourceItemOf`, a designated item's warning too), the newest outfit's first, each outfit's in
  the column sort; a row a newer outfit lists as it is shown is not listed again
  (`SameShownRow`: one in a designated item's place and the same item row without it are both
  listed, two in the places of items alike once). The same row under another heading ticks with
  it. Its rows show no wardrobe mark (§8.3; the other headings' still do) and no item dropdown.
  No row, no heading.
- `Clear` at the heading's right end (`Clear the recently saved outfit history.`): no
  confirmation; the history goes in the window and in the game (`Request::onClearRecent`), and a
  tick on a row no other heading lists goes with it, the Live Preview following
  (`DropUnlistedTicks`). No outfit or item changes. An outfit pushed out of the history by a
  newer save unticks its rows alike.
- The heading has the history's clock (`Theme::HeadingIcon::kHistory`) and no Wear, and never
  scrolls the list. It folds (§8.4): closed as the window opens, opened by a save while it is open
  (`ShowOutfitList`: its outfit goes first and the history keeps as many or more), until the user
  opens or closes it (`State::recentChosen`), which a switch of the target keeps.

### 8.6 Variations

The Dress page lists the items related to what is ticked under `Variations`, its last heading,
after Recently Saved, so another colour or make of a piece can be tried in turn. Every target
but Save only; never on the Edit page.

- Bases (`VariationList::bases`, `RebuildVariations`): each row ticked as it was made, in the
  list's order. Made again when the ticks change other than by a click on its own rows (a row
  under another heading, Reset, Wear, Unequip All, a dressing, a storage move, Clear), as the
  request begins and as the items are read again (`FollowActorPieces`). A click on its rows, and
  Take or Wear Another Item on the word such a click asks first (`LentAsk::variation`), keeps it:
  a base unticked stays listed, so the user can go back to it.
- Looks: Variations offers another look, never the base's: armor with the same ArmorAddons
  (`Piece::addons`) looks the same, so the base's other items and armor of its look are not
  listed (choosing an item of one armor belongs to its place's heading).
- Related (`VariationCandidates`, `VariationRules::Relate`, unit-tested): armor sharing a body
  slot with the base piece, of another look, that
  - a collection holds with it (`Request::chests`, so only with Item chests on);
  - has the same name (ASCII case ignored), from any plugin;
  - has the same base name (`VariationRules::BaseName`: what follows the first ` - `, ` – `,
    ` | `, `: `, `：` or ` with ` (ASCII case ignored) dropped, then the parts in (), [], （）, ［］
    or 【】, spaces trimmed and made one, ASCII letters in lower case; an empty one matches
    nothing) with a strong word in it, or, where each of its words is weak for both, one that is
    no common word ("Common Robes", "Common Robes with Scarf"), from any plugin;
  - has words in order with it: the shorter base name's words in the longer's in order, the last
    word the same, a strong word among them ("Orcish Helmet", "Orcish Crested Helmet"), from any
    plugin;
  - or, from the same plugin (the FormID's index, a light plugin's FE and its own index) and of
    the same armor class (light, heavy, clothing: `Piece::armorClass`), shares two thirds or more of the strong words of the one with fewer, or half with the same first
    strong word ("Vagabond Crimson Armor", "Vagabond Leather Armor").

  The names are those of the look (`Piece::lookName`: its template's, else the armor's own,
  never one the player gave). Words (`VariationRules::Words`): the bracketed parts left out,
  split at each byte that is no ASCII letter, digit or apostrophe and at an en dash, a full-width
  colon or space, ASCII letters in lower case; a byte past ASCII is part of a word. A strong word
  is neither a common one (the parts' names, the joining words, the colours:
  `VariationRules::Detail::kCommonWords`) nor one in a fifth or more of the names of its
  plugin's armor, for a plugin with 20 or more (`VariationRules::FrequentWords`; `VariationWords`
  reads every armor's name once, at the first window, `Piece::frequentWords`); a name with none
  takes its words not common. Only armor a library outfit or a collection holds is related
  (`InOutfitsOrCollections`); a base may be any.
- Order: each base, then its related rows: a collection's, the same name's, the same base
  name's, words in order, shared words; in each the armor of the base's plugin first, then the
  armor on the same body slots, then the column sort. The first 20 after each base
  (`VariationRows`). Each row once. A base with nothing related is listed only when it stood
  `alone`: no other heading listed it as Variations was made (a row ticked here), so a tick never
  goes unlisted.
- One row per look (`StandsForLook`, `ListsInVariations`, `VariationItemRank`), at the place of
  the closest: the one ticked, else the actor's, the player's, the storage's, one on loan to an
  NPC it may be taken from, one greyed or a copy; then armor with no enchantment of its own, the
  one on the base's body slots, the column sort. An armor nobody has an item of has its own row
  (a copy), left out while it fades as not carried (`FadesNotCarried`), as nothing would go on.
- Ticks as on any heading (§8.3, §8.4): the same row under another heading ticks alike; a tick
  that takes an item from an NPC asks first.
- Heading: four dots in a diamond (`HeadingIcon::kFourDots`); a "(?)" (`kVariationsHelp`); folds (`State::variationsFolded`), open at
  first, as left until the game closes.
- Cost: made, or its rows found again, only when the ticks, the outfits, the collections, the
  items or the list's order changed (`RefreshVariations`, at each frame of the Dress page, which
  compares the ticks, and as SetOutfits ends).
- Test mode (`[Debug] VariationTest`, docs/DEVELOPMENT.md; `VariationTest`): the listed plugins'
  playable, named armor on a body slot is in each window but Save only as pieces nobody carries
  (`Request::variationTest`, `AddVariationTestPieces`), held as if an outfit held it, and every
  armor they define is written to `LiveryArmorList.tsv` at data load. Off, nothing of it runs.
- Log: each base and why each row is related, those past the first 20 too, while the test mode
  is on (`LogVariations`).

### 8.7 The item dropdown

Which kind of item the target wears for one piece of an outfit they wear, as their own choice
(the row designation, `OutfitRows::Row::designations`, co-save `RDSG`; `src/ItemDropdown.cpp`).
A kind: the armor, the player enchantment (none included) and the name the player gave it, the
tempering left out (`StorageRules::KindOf`, unit-tested). Kinds are told apart by the
enchantment's form (§3), not by the text shown.

- Where: an arrow at the right end of a piece's name column (`Theme::RowArrow`; the list opens
  under the row from its left end to the arrow's, wider to the right for a longer entry), on the Dress page under
  the heading of the outfit the target wears or of its layer (one per piece, on its ticked row,
  else on its first; `ItemDropdownRows`), and on the Wardrobe page's details column while the
  outfit shown is one they wear (`DrawPieceChoices`). The row it writes: the one that outfit is
  worn for (`Request::wornFor`, `wornLayerFor`), while it holds the outfit. None for a group, a
  group's member, an NPC whose 3D is not loaded, Save only, or an outfit they do not wear
  (`ItemDropdownFor`). The arrow shows only where the list opens: two entries or more to choose
  beside Use Outfit Default, a kind to store, or a designation of the row's to end.
- Entries (`EntriesOf`), read from the piece's item rows (§8.3) each frame it is open, so they
  follow a Store, a Take or a dressing. Each but Use Outfit Default starts with the piece's icon
  (`Theme::DropdownRowLook`):
  - `Use Outfit Default ({0})`: ends the row's designation, the piece then follows what the
    outfit designates (§8.2) as it changes. Always offered; ticked while the row designates
    nothing. `{0}` is the piece's icon with the marks of the item the outfit designates (its
    enchantment; a designation has no tempering), the icon alone while it designates none; the
    hover shows that item's icon and name (the armor's with none) and, on the next line, its
    enchantment.
  - The plain kind, named as the armor: the kind with neither a player enchantment nor a name, a
    designation that holds when the outfit designates an enchanted item
    (`StorageRules::DesignatedFor`: the most tempered item with no player enchantment is worn),
    hover `Wears an item you have not enchanted.`. Greyed for the player who gets no copies
    (`Player equipment` not at Items and copies) while no such item is theirs to wear (`None
    available without a player enchantment.`); an NPC gets a copy.
  - One per other kind (`StorageRules::KindsOf`, the order first met), named as its items (the
    player's name, else the armor's), with the marks of the best of it the target may wear now
    (`StorageRules::BestOfKind`): theirs, a stored one they may borrow (§8.1) or, on the Dress
    page of an NPC, the player's under Player's Inventory, which the ticks hand over; of equal
    tempering the one they wear, then theirs, then a stored one, then the player's. With none,
    one on loan to an NPC it may be taken from (§8.3), its person mark naming who has it and the
    hover adding `Choosing it takes the item from them.`; else greyed with its items' reason
    (`Only followers take items from the Wardrobe.`, `Worn by {0}.` with `Not available until
    they are nearby.`). The row's own kind and the outfit's are listed while no item stands for
    them, greyed with `The item saved with this outfit could not be found.`.
  - The row's designation ticked. Choosing a kind is a designation of it even when the outfit
    designates the same: it no longer follows the outfit's.
- `Available to Store` (on the Wardrobe page, for an NPC who borrows, §8.1): the player's items of
  a kind with a player enchantment or a name that no entry offers (a favorite and an item on loan
  to the player left out), greyed, after the piece's icon, with their marks and the inventory mark after them (`In your
  inventory.`), the link `Store` (`Theme::LineLink`, no icon) at the right end. Store stores that item at once (`Request::onStoreItem`,
  `StorePlayerItem` in `Plugin.cpp`), under the plain limit and Store's rules (§3, §4), the
  window greyed while it runs; with several items of the kind (another tempering) it asks first
  (`Store which item?`, one row each after the piece's icon, `Store` / `Cancel`). The list stays open and is read again;
  the designation is unchanged until the user picks an entry. A Store made stays when the
  page's ticks are given up. The Dress page lists none: there the player's items are entries
  (handed over), and in the player's own window their items are.
- A choice on the Dress page (`Request::onDesignate`, `Assignments::Designate`): the row is
  written at once and nobody is dressed; the piece is ticked on the item the choice wears
  (`TickItemRow`): the entry's item, else for Use Outfit Default and the plain kind what a
  dressing would pick (`StorageRules::PickedFor`), else the piece's own row, listed beside its
  items while ticked (`SortPieces`; hover `A copy will be worn instead.`). It goes on with the
  ticks (the close, a switch, a save that dresses them). A kind only on loan to an NPC asks first
  (`kTakeLentPopup`, as a tick on that item, §8.3); Take ticks that item and writes the row, Back
  changes nothing.
- A choice on the Wardrobe page: the row with the designation, and the page's ticks of that row
  with it, is saved as the page's ticks are (`onSituationsSave`), which dresses the target at
  once. A kind only on loan to an NPC asks first (`kTakeLentPopup` with no line on when it moves);
  Take brings the item back into the storage from them before the dressing
  (`SituationSave::recall`, `RecallTicked`), which lends it.
- A save or the Edit page's Done that changes what the outfit designates for a piece drops the
  saving target's row designations of it (§4.1); other actors keep theirs.
- A designation names the enchantment by its FormID. The game may give the FormID of an
  enchantment it created to another one once no item carries it, so a designation whose items are
  all gone may come to name a new enchantment of the player's on the same armor; it is then worn
  as designated. Accepted: it needs the old kind gone for good and a new one made on that armor.

### 8.8 Collections

A collection (docs/chest-ui.md) shows each of its armor by a kind, and a visit of its editor
stores the player's items of what it added.

- The representative (`Storage::Represent`, co-save `CREP`, §5): per collection and armor, the
  kind last chosen in the collection editor's item dropdown, in this game save (chests.json is
  every save's). Never an item or a tempering. It goes with its armor at the editor's save
  (`Storage::KeepRepresentatives`), with the collection at its Remove, and at each co-save load
  for armor its collection no longer holds (`KeepHeldRepresentatives`; a collection chests.json
  does not have keeps its own). It never reaches a dressing Livery makes by itself.
- The item a collection's row shows (`CollectionItemOf`), in the editor's In Chest list and under
  its heading on the Dress page: the most tempered of its kind the target may have at once (as a
  tick takes it: not greyed, not on loan to an NPC), else the most tempered with no player
  enchantment, else the most tempered other real item, a stand-in never written back; the
  piece's own row with none. On the Dress page a piece ticked shows its ticked item there.
- The editor's In Chest rows show that item's name (the player's, else the armor's) and its
  enchantment and tempering marks, and, where two kinds or more can be chosen or a kind is
  recorded, a chevron pointing down (`Theme::RowChevron::kDown`) that opens the item dropdown
  (§8.7) with the plain kind and one entry per kind, no Use Outfit Default and no Store. A
  choice records the kind at once (`Request::onChestRepresent`) and marks the piece chosen in
  this visit. A click elsewhere on the row takes the item out, as before.
- On the Dress page a collection's row has the same dropdown, the kind of the item it shows
  ticked; a choice there ticks the best of the kind for that wearing (an item on loan to an NPC
  they wear after the word a tick on it asks, the piece's own row for a copy) and leaves the
  representative. `Add from Collection...` lists and ticks nothing; a tick wears what the row
  shows.
- Storing (`RequestChestStore`, `Request::onChestStore`, `StoreCollectionItems` in `Plugin.cpp`):
  a leave of the editor the user asked for (Back or Escape, Dress with Collection..., the
  window's close; `Leave`), after its edits were saved, sends the armor the chest holds as
  written that the visit added (not in it as the editor opened from the Chests page) or whose
  kind it chose. For each, one of the player's items of that armor that may be stored (§3) goes
  in: the most tempered of the representative's kind, else (none recorded) as the row would show
  one; under the plain limit (`Livery: {0} stays in your inventory. ...`); none at Inventory
  only (§6.1). HUD and error line as Store's; what went in is the last save's log with Retrieve
  (§6.2). Never the editor's 0.5 s save of its edits, the Load page's round trip, or a close the
  window did not ask for; armor so left unstored is stored from Your Inventory.

### 8.9 Items kept for the player's outfits

A follower's dressing leaves in the storage the last item the player's outfits in use need, so
followers do not take it automatically. No setting.

- Asked only where a dressing would lend an NPC a managed item (`Storage::Lend` with
  `Storage::Keep`, from `Assignments::Wear`), never otherwise: nothing is taken off anyone for
  it, a change of the player's outfits recalls nothing, and an item that returns or becomes
  available starts no dressing. The item a dressing was told to put on (a Dress page tick,
  `PieceRule::exact`) is lent as ever. A dressing of what they wear already gives up a copy
  Livery added ahead of it only for an item it would lend by the same rule (`WouldBeLent`).
- Nothing is kept while the player never borrows (`Player equipment` at Inventory only;
  `Assignments::KeepForPlayer`).
- The player's outfits in use (`Assignments::PlayerOutfitPieces`): the Default's row, and with
  situations on the rows of the situations not removed; a random row's outfits with a chance
  above 0, else a row's base and layer; less the items a row leaves off (`EXCL`). Each piece with
  the item the row or the outfit designates (`StorageRules::DesignatedFor`). None while Livery
  does not dress the player. An outfit only in the library, or a collection, keeps nothing.
- Their needs (`StorageRules::NeedsOf`, unit-tested): per armor, the designated kind while the
  player may have an item of it, else, or with none designated, any item with no player
  enchantment, as their dressing would wear one in its place. One per armor and kind, however
  many outfits want it. The player may have: their items, those on loan to them included, and the
  stored ones (`Storage::KeepFor`, read once per dressing or list); an item an NPC has is not, nor
  a copy Livery added to the player (`Dressing::IsAddedCopy`).
- At the lend (`StorageRules::KeptForPlayer`, unit-tested): the best stored item for the piece is
  left when it is the last of those the player may have that a need fits; the dressing then lends
  the best of the others, else the NPC wears one of their own or a copy (log `Storage: armor ...
  stays in the storage for the player's outfits; not lent to ...`). The plain item counts as the
  one that remains, so a tempered one may be lent while it is there: the best tempering is not
  kept for the player.
- In an NPC's window a stored item so kept (`PieceItem::kept`) reads on hover `Reserved for your
  outfits.` / `Followers won't equip this item automatically.`; a tick still takes it. In the
  Wardrobe page's item dropdown, whose choice dresses them at once, it counts as unavailable, and a
  kind of only such items is greyed with that text. The Dress page's Stored Items help ends, for an
  NPC who borrows, in `Followers won't automatically equip the last item you need for an
  outfit.`.

## 9. Stages

1. Storage core, manual Store and Take (built).
2. Dressing takes real items from the storage (§8: the order, loans, designated items, the first
   designations; built).
3. Save to Wardrobe and Update Outfit store the saved items and designate the player-enchanted
   ones saved, in four parts, each with its own approval:
   - 3A (built): a save's storing, keeping on loan and designating, and the note (§4.1).
     Favorites are never stored automatically.
   - 3B (built): an NPC's plain item worn at a save as Livery's piece is stored and replaced by
     a copy of its armor (§4.1).
   - 3C (built): the Update Outfit popup when a saved item differs from a piece's designated one
     (§4.1).
   - Before 3D (built): the Dress page's ticks go on only as the window closes or switches, or
     with a save that dresses the target, and the Update tab has Wear Now
     (docs/realtime-dress.md), so a save stores the items only ticked as they lie.
   - Before 3D (built): the storage always on, `Player equipment` in place of the settings for
     copies, moves and storing (§6.1).
   - Before 3D (built): an NPC's own items a save took go back to them at their release, the
     player's release leaves what is on loan with them, and what a save kept on loan stays with
     its wearer while their Default has no outfit (§7, §8.1).
   - Before 3D (built): a copy Livery added is never a real item, judged copy by copy, and one
     the player changed is theirs (§3); a copy added goes on alone (§8).
   - Before 3D (built): no limit of one plain item per armor; items alike are listed once with
     their count (§3, §6).
   - 3D (built): the Dress page's real items, and the rows' designations their ticks make
     (§8.3).
   - After 3D (built): the last save's stored items with Retrieve and the popup that explains
     the storage once (§6.2); the Dress page's word before the player's items go to an NPC who
     is not their follower (docs/realtime-dress.md).
4. The full Manage Stored Items, in three parts, each with its own approval:
   - 4A (built): the tables, the items on loan listed and counted, Take of the player's loans
     (§6).
   - 4B (built): Take of an item on loan to an NPC, after a word that names who loses what for a
     worn one, a copy put on in place of Livery's piece (§6).
   - 4C (built): the Dress page's ticks kept across a Take, a Store and a Retrieve, and its
     Player's Inventory following them (§6).
5. The Dress page's lists and Recently Saved, in five parts, each with its own approval:
   - 5A (built): what the Load page adds listed under headings of its own until the target
     changes, Wear on a loaded outfit's, Stored Items on the Load page in place of its heading
     always shown (§8.4).
   - 5B (built): Recently Saved, the outfits last saved, with Clear (§8.5).
   - 5C (built): headings that fold, a mark on a folded one holding a ticked item, and the Load
     page's title with its icon (§8.4, §8.5).
   - 5D (built): a designated item that cannot be ticked shown with a warning in its place
     (§8.4, §8.5).
   - 5E (built): an item on loan to an NPC ticked on the Dress page, after a word at the click
     for one they wear or an outfit's stand-in row, and taken from them as the ticks go on
     (§8.3, §8.4).
6. The Dress page's Variations, in three parts, each with its own approval:
   - 6A (built): the rules by armor, collection and plugin with base name, the heading, its bases
     kept while its own rows are ticked, the debug log (§8.6).
   - 6B (built): a test mode that counts every armor of chosen plugins as held by an outfit, and a
     list of their armor written to a file, to tune the rules on real plugins (§8.6).
   - 6C (built): one row per look, none of the base's; the name rules by the look's name, its
     strong words and other plugins; the order and a limit, as 6B's data showed (§8.6).

Each stage is specified here as it is built.

The revision decided after stage 6 (stages R1 to R6): docs/wardrobe-storage-revision.md. Until a
stage of it is built, this file tells what the code does.

- R1 (built): the plain limit (§3), loans to followers alone and no plain item lent to an NPC
  (§8.1, §8.3), a save in the window of an NPC who is no follower and an update judging its
  changes alone (§4.1), ticks that designate nothing (§8.3).
- R3 (built): Manage Stored Items' tabs, Stored Items and Your Inventory, in place of Store Items;
  Your Inventory lists the player's items alone, a plain one the plain limit refuses greyed with
  the reason (§6).
- R2 (built): the item dropdown with its Store (§8.7).
- R4 (built): collections' representatives and storing (§8.8).
- R5 (built): Add from Wardrobe... and Add from Collection... for the player with no copies, rows
  no real item fills greyed, Add Stored Items gone (§6.1, §8.4).
- R6 (built): items kept for the player's outfits (§8.9).
- The marks of the revision (built): the filled and the outlined wardrobe, and the person mark in
  the caution colour while a tick would move its item (§8.3).

## 10. Texts awaiting translation

`LIVERY_STRINGS_STORAGE` (`src/Strings.h`) has no line in `Livery_JAPANESE.txt` yet; the
translation test fails for these until the pass before the release: `kManageStoredItems`,
`kManageStoredItemsTip`, `kStoredItems`, `kStoredItemCount`, `kNoStoredItems`, `kStorageSelected`, `kTake`,
`kTakeTip`, `kYourInventory`, `kNoStorableItems`, `kStoredItemsTabHelp`, `kStorableItemsHelp`, `kPlainInWardrobe`, `kStore`,
`kCouldNotStore`, `kCouldNotTake`, `kHudStored`, `kHudPlainKept`, `kHudTookStored`, `kHudReturnedStored`,
`kItemsWillBeStored`, `kItemsWillBeStoredTip`, `kDesignationTitle`, `kDesignationBody`,
`kOriginalItem`, `kCurrentItem`, `kStoredItemsHelp`, `kFromWardrobe`, `kProvidedForOutfit`, `kSavedIn`, `kWornBy`,
`kHeldBy`, `kNotWithInventoryOnly`, `kNotForGroupMembers`, `kOnlyFollowersTake`, `kFollowersWearCopy`,
`kItemsWillBeGiven`, `kStoreLog`,
`kRetrieve`, `kStoreLogTip`, `kKeptLog`, `kKeptLogTip`, `kRetrieveTitle`, `kRetrieveHelp`, `kRetrieveYourItems`,
`kRetrieveNpcItems`, `kStorageIntroTitle`, `kStorageIntroBody`, `kStorageIntroInventoryOnly`,
`kColumnEnchantment`, `kColumnImprovement`, `kColumnClass`, `kColumnOutfits`, `kClassLight`,
`kClassHeavy`, `kClassClothing`, `kClassJewelry`, `kStorageColumns`, `kFilterByOutfit`,
`kNoOutfit`, `kStorageSelectedHidden`, `kMoreIcons`, `kWornByYou`, `kInYourInventory`,
`kEnchantedByYou`, `kNotUsedInOutfit`, `kTakeWornQuestion`, `kTakeWornCopy`, `kTakeWornNoCopy`,
`kNotAvailableUntilNearby`, `kStoredItemsFarAway`, `kRecentlySaved`, `kClearRecentTip`,
`kSavedItemNotFound`, `kAnotherItemInstead`, `kCopyInstead`, `kTakeLentQuestion`, `kTakeLentWhen`,
`kWearAnotherItem`, `kWearACopy`, `kVariations`, `kVariationsHelp`, `kUseOutfitDefault`,
`kWearsUnenchanted`, `kAvailableToStore`, `kChoosingTakesIt`, `kNoUnenchantedAvailable`,
`kStoreWhichItem`, `kSomeItemsUnavailable`, `kOnlyAvailableEquipped`, `kNoneAvailable`,
`kReservedForYou`, `kFollowersWontEquip`, `kKeptForPlayerRule` (and
`kTakeTip`, given a second line); in
`LIVERY_STRINGS_DRESS`, `kGiveItemsQuestion`, `kGiveItemsBody`, `kGiveItemsNotFollower`,
`kGive`, `kAddFromTitle`, `kCollection`; and in `LIVERY_STRINGS_SETTINGS`, `kSetPlayerEquipment`,
`kSetItemsAndCopies`, `kSetActualItemsOnly`, `kSetInventoryOnly` (once the label of a tick, its
old Japanese line removed) and `kSetPlayerEquipmentTip`. In
`LIVERY_STRINGS_SAVE`, `kApplyNowUpdateHelp` and `kApplyNowWornHelp` have none either, nor has
`kPlayerHelpNoCopies` in `LIVERY_STRINGS_DRESS`, and
`kPlayerHelpMove`'s Japanese line still has the wording from before the ticks stopped going on
as the Dress page is left (the test does not see it).

## 11. In-game checks

Use a save of its own, with `[Player] Equipment=ActualItems` unless a check says otherwise.

The checks below headed `covered by the batch of 2026-12-16` were not run one by one: that batch
covers them (2026-12-17). The fixes of 5d5e33e and the checks of docs/wardrobe-edit.md count as
passed too.

Batch of 2026-12-16 (`v1.3.1-88-gb6d2445`, every step matched in Livery.log): checks 26, 28, 33,
38, 40, 42, 45, 54, 57, 58, 60, 61, 62, 73, 81, 83, 86, 88, 95 and 102 passed, and so did, with no
check of their own here: a Take of an item on loan that its borrower wears (a copy goes on in its
place), the player ticking an item a follower wears on loan (`Take item from {0}?`), and the player
taking an item on loan from a follower in the trade menu (its loan ends). Checked in game after it:
the fixes of that day (`v1.3.1-93-gc9e03de`: Items for {0} untick and tick with no body blink, a
Situations drag that changes nothing worn, Restore, Store Items' double-click, Unequip All and
Refresh, items on loan not lost through a dressing of what they wear already) and those of
2026-12-17 (`v1.3.1-96-g7adacde`, `v1.3.1-98-g9b6f47a`: Livery's keys of items gone from an actor
forgotten, `Forgot the keys of N item(s) no longer on ...`, at a window's open, a drop and a trade
take; a copy the player dropped cannot make a later dressing remove another item of its armor).

Stage 1 (checks 1-4 and 8 passed on 2026-12-09):

1. The first Store logs `Storage: created container FF......`; nothing appears in the world.
2. The item leaves the inventory and is listed in Manage Stored Items with its marks.
3. Save, quit, load: the log has `Storage: container FF...... holds N item(s)`, the list is the
   same.
4. Travel far and wait 31 days or more: the items are still there.
5. Take returns the item with its enchantment, tempering and name.
6. Take, temper, Store: the row shows the new quality.
7. Two items with the same enchantment: the log's enchantment FormIDs tell whether they share a
   form.
8. Load an older save: the item is in the inventory, the storage empty; the newer save: stored.
9. Another character's save: the storage is empty.
10. Release everyone: every item comes back, the log has the deletion, and after a save and load
    no container is recorded.
11. Store an unworn item from a follower's inventory.

Stage 2 (checks 12-23 passed on 2026-12-09; 21-23 check the fixes they led to):

12. First load with this build: the log has `Storage: the first designations of this save` with
    the player-enchanted items an outfit has on the player or a follower; they stay on.
13. Store a tempered item of an outfit a follower wears (Full management), then Apply that outfit
    again: `Storage: lent armor ...`, the follower wears it; the storage list no longer shows it.
14. Apply another outfit to that follower: `Storage: returned armor ...`, the item is back in the
    list.
15. With `Player equipment` at Actual items only, store the plain item of an outfit's piece,
    carry no other copy of it, and Apply the outfit to the player: the stored item goes on, on
    loan.
16. A player-enchanted item not designated, carried by the player, with an outfit of that armor
    applied: the plain copy goes on, not the enchanted one.
17. Restore Outfit on the follower wearing a loaned item: it goes back to the storage.
18. Save, load: the loans and designations come back (no `LOAN` / `DSGN` warning; check 14 still
    returns the item).
19. A group's member never borrows: no `lent` line for them.
20. Release everyone with an item on loan to a follower: it reaches the player, and the container
    is deleted.
21. Check 13 with the window left open: the row's hammer shows at once, and `Manage Stored Items
    (N)` drops by one; check 14 likewise: it goes up by one.
22. With `Player equipment` at Actual items only, an outfit whose items are only in the
    storage (none player-enchanted): its rows are not faded, and Apply puts them on.
23. Check 16's player, the plain copy worn: its row shows no lightning bolt.

Stage 3A (covered by the batch of 2026-12-16):

26. On the player: tick an unworn tempered item and a worn player-enchanted one, then Save to
    Wardrobe...: the note reads `1 items will be stored in the Wardrobe.`. Create with Wear Now
    off: the unworn one leaves the inventory (`Storage: stored armor ...`), the worn one stays on
    (`Storage: kept on loan armor ...`, `Storage: outfit N wears armor ... with enchantment ...
    (name "...") as designated by a save`); the HUD reads `Livery: stored 1 items in the Wardrobe.`; `Manage Stored Items (N)` goes
    up by one. With Wear Now on, the note is gone (both go on and stay on loan).
27. Apply another outfit to the player: the item kept on loan goes into the storage
    (`Storage: returned armor ...`).
28. Create with Wear Now on a follower (Full management) with a player-enchanted item from
    Player's Inventory: the item moves to them, is worn, and is kept on loan to them; Restore Outfit
    leaves it with them (`left with its owner`).
29. A favorite in the outfit: it is neither stored nor counted in the note.
31. Live Preview on, Create (Wear Now off) storing an item: the preview stays on, and the Dress
    page lists what they wear and carry after it.
32. Save, load after 26: the loan and the designation come back (no `LOAN` / `DSGN` warning).

Stage 3B (covered by the batch of 2026-12-16):

33. Give a follower (Full management) a plain armor and Create with Wear Now an outfit holding it: the
    log has `Storage: stored armor ...` and `Replaced the item of armor ... with a new copy`; they
    look the same; `Manage Stored Items (N)` goes up by one; the copy is not listed in their trade
    menu.
34. Restore Outfit on that follower: as 58.
35. As 33 with a plain item of that armor stored already: it is stored and replaced as in 33, and
    Manage Stored Items shows the armor once, with `(2)` after its name.
36. An NPC Livery does not dress, wearing a plain item the player gave them: Create (Wear Now off)
    an outfit holding it: the item stays on (`Storage: kept on loan armor ...`); Apply that outfit
    later and then another one: `Storage: returned armor ...`.
37. Check 33 with Live Preview off: the model shows the copy at once (no empty torso).

Stage 3C (covered by the batch of 2026-12-16):

38. The player wears an outfit with a designated player-enchanted item (check 26's). Put a plain
    copy of that armor on by hand in the inventory, open the window, tick an item of another armor
    too (with the outfit's armor unchanged Update is greyed, `No changes to save.`), press Update on
    the Dress page and Update on its popup: the `Update Outfit` popup lists the piece with `Original` (the
    enchanted item, its bolt mark) and `Current` (the plain one), Original green. Back: nothing is
    saved, the ticks stay, Update is still offered.
39. As 38 with Original kept and Update: no `no longer wears ... as designated` line in the log,
    and the dressing puts the enchanted item back on (§8's order).
40. As 38 with Current chosen: the log has `Storage: outfit N no longer wears armor ... with
    enchantment ... (name "...") as designated, by the user's choice at an update`; the plain copy stays on; save and load, then
    Apply the outfit again: the plain copy is worn, not the enchanted item.
41. The Save page's Update tab on that outfit, a second player-enchanted item of that armor worn:
    Confirm, then the popup with Current chosen: `... with enchantment ... (name "...") as
    designated by a save` names the new item,
    and the next Apply wears it.

When the Dress page's ticks go on (covered by the batch of 2026-12-16):

42. On a follower, tick an item under Player's Inventory, open the Wardrobe tab and come back:
    no `moved` HUD message, the item still under Player's Inventory and ticked, the preview
    showing it. Its heading's (?) reads `Selected items move to ... when you close Livery,
    switch characters, or apply an outfit.`.
43. As 42, then Escape: the item moves (HUD), and the follower wears it.
44. As 42, then Save to Wardrobe... and Create with Wear Now off: the outfit is saved, the
    Dress page's ticks are back to what they wear, the preview shows that; the item goes into the
    storage from the player (`Storage: stored armor ...`).
45. As 42, then Create with Wear Now: one `moved` HUD message, the follower wears the new outfit;
    Live Preview off: no empty torso.
46. The Save page's Update tab on the outfit the follower wears: Wear Now is ticked and greyed,
    its (?) reads `This outfit is worn now, ...`; Update: they wear it as updated, with the
    Dress page's extra ticks on.
47. The Update tab on an outfit they do not wear, Wear Now on, while they wear another outfit
    for a situation: one popup (`Save changes and make ... their new ... outfit?` with the
    `Replace ...` line under it); Yes gives it that row and they wear it. Wear Now off: the
    confirm popup only, no row changes, the ticks are back to what they wear.
48. With ticks pending, the Wardrobe page's Wear Now for the row they wear now: the ticks are
    dropped and the Dress page shows what they wear.
49. With ticks pending, start a fight (or let the game close the menu): nothing moves, they wear
    what they wore before the window opened.
50. A group target: untick an item of the outfit its preview shows, open the Wardrobe tab:
    group-rows.json is not written (its time stays); Escape writes it.

Player equipment (covered by the batch of 2026-12-16):

51. A Livery.ini with `[Player] AddMissingPieces=1` and no `Equipment`: the log has `Added
    missing INI key [Player] Equipment` and `Player Equipment = Items and copies`, and the settings
    page's `Player equipment` shows it; with `AddMissingPieces=0` or no such key: `Actual items
    only`. The page has neither `Store actual items in the Wardrobe` nor `Transfer items to NPCs`.
52. Items and copies: an outfit item the player neither carries nor has stored goes on them as a
    new copy; Actual items only: it does not, and its row is faded.
53. Inventory only, on the player: an outfit whose plain item is only in the storage: its row is
    faded, and Apply leaves it off (no `Storage: lent` line).
54. Inventory only, on the player: tick an unworn tempered item and a worn player-enchanted one,
    then Create: no note, both stay in the inventory, no `stored` or `kept on loan` line; the log
    has `... as designated by a save` for the enchanted one, which the next Apply of the outfit
    keeps on.
55. Inventory only, on a follower (Full management): Create with Wear Now an outfit with an item
    under Player's Inventory and a plain item of theirs: the player's item moves to them and is
    worn, with no `stored` or `kept on loan` line for it; theirs is stored and replaced
    (`Replaced the item of armor ...`). Manage Stored Items still offers Store Items....

Release and loans kept (covered by the batch of 2026-12-16):

56. On a follower Livery does not dress, wearing their own enchanted cuirass: tick it, Create
    without Apply. The log has `kept on loan` and `recorded as their own, worn,`. Release
    everyone: the log has `left with its owner`, the cuirass stays on them, and the container is
    deleted when nothing else is stored.
57. On a follower Livery dresses by hand (Full management), carrying an unworn tempered helmet of
    their own: tick it, Create without Apply: `stored` and `recorded as their own`. Restore Outfit:
    `gave back`, the helmet is in their inventory and not worn.
58. On that follower, a plain item of theirs worn as a piece, saved and replaced (`Replaced the
    item of armor ...`): Restore Outfit gives it back (`gave back`), the copy gone; it goes on only
    when nothing of their own outfit came back on in its slots, so a stronger item of their outfit
    stays on.
59. As 57, but Take the helmet from Manage Stored Items first (`... no longer theirs to get back`)
    and Store it again: Restore Outfit gives nothing back, and the helmet stays in the storage.
60. The player, wearing an enchanted ring kept on loan by a Create without Apply (`recorded as
    their own, worn,`), and dressed by Livery: Restore Outfit leaves it on (`left with its
    owner`); a later dressing never moves it into the storage.
61. The player with no Default outfit and a situation outfit for Cold: wear an enchanted cuirass,
    Create an outfit with it without Apply (`kept on loan`, `recorded as their own, worn,`). Step
    into Cold: the cuirass comes off and goes into the storage (`returned`). Step out: it comes
    back and goes on (`took back`). Apply an outfit with another cuirass as Default, then step
    into Cold and out: the cuirass stays in the storage.
62. As 61 with a follower dressed by hand: the same.
63. The player dressed by the Default's items (no Default outfit) holding an enchanted cuirass:
    Create an outfit with it without Apply; step into Cold and out: the Default's items go on
    again with the cuirass (`took back`), not a bare slot.
64. Save and load after 56-58's saves but before their release: the log has no OWND error, and
    the release then does as above.
65. A follower with an item of their own in the storage dies: the item stays in the storage, and
    Release everyone gives it to the player.
104. 61's player in Cold, the cuirass in the storage: Restore Outfit gives it back (`gave back`);
     it goes on when the Cold outfit's cuirass was a copy Livery added (taken back), and stays in
     the inventory while one of theirs covers the slot.
105. 57's follower with a Cold outfit: step into Cold with the helmet of their own in the storage
     (stored unworn): stepping out does not bring it back (it was not worn at the save).

Copies (covered by the batch of 2026-12-16):

66. Items and copies: Apply an outfit to the player with an item they neither carry nor have
    stored, so a new copy goes on. Open a follower's window: that armor is not under Player's
    Inventory, and the heading's tooltip ends in `Copies created by Livery cannot be
    transferred.`. Buy a real one of that armor: it is listed, and ticking it moves the real one;
    the copy stays on the player.
67. As 66, before buying: Store Items does not list the copy; Create an outfit on the player with
    its row ticked: no `stored` or `kept on loan` line for it. Buy a real one of that armor: Store
    Items lists it.
68. Temper that copy at a workbench, then Apply another outfit: the log has `... was changed by
    the player; it stays with them`, and the tempered item stays in the inventory; Store Items
    lists it.
69. A follower dressed by hand who carries, of an outfit's armor, only a player-enchanted item the
    outfit does not designate: Apply the outfit. No `never wears went on` or `did not go on`
    line; they wear a new copy, the enchanted item unworn in their inventory. Restore Outfit
    takes the copy back and leaves the enchanted item.

The Dress page's items (covered by the batch of 2026-12-16):

70. The player wears an outfit's Steel Armor (Fine) and carries a Superior one: the Fine one is
    ticked under the outfit's heading, the Superior one under Inventory, each with its hammer.
    Tick the Superior one, then the Fine one again, and close: Fine stays on. Step into another
    situation and back: Superior goes on.
71. A follower (Full management) wears an outfit that designates a Silver Ring of Health; the
    player carries a Silver Ring of Stamina they enchanted. On the follower's Dress page, tick
    the Stamina ring under Player's Inventory and close: it moves to them and goes on, the log
    has `wears armor ... with enchantment ... for outfit N on Default`. Step into another
    situation and back: Stamina again. A second follower in the same outfit wears Health.
72. On that follower, tick the Health ring (theirs, under Inventory) and close: the log has
    `wears what outfit N designates for armor ... on Default again`, and the next dressing
    wears Health.
73. A tempered helmet stored: the player's Dress page lists it under Stored Items once added
    (§8.4), with the heading's (?). Tick it and close: `Storage: lent armor ...`, it is worn;
    Manage Stored Items (N) keeps its count (N counts the items on loan too).
74. An item lent to a follower: the player's Stored Items rows show it greyed, `Worn by
    {follower}.` on hover; once the follower carries it unworn, `Held by {follower}.`.
75. With Player equipment at Inventory only: the player's Stored Items rows are greyed with
    `Not available while Player equipment is set to Inventory only.`.
76. Save and load after 71: no `RDSG` line in the log, and the follower still wears Stamina after
    a change of situation.
77. As 71, with a third follower ticked to a Magicka ring the same way: tick Stamina on the first
    one, with an item of another armor ticked too (Update is greyed while the outfit's armor is
    unchanged), press the Dress page's Update and choose Current on the Update Outfit popup. The log
    has `A save of outfit N changed what it designates`; the outfit designates Stamina, the
    second follower wears Stamina at their next dressing, the third keeps Magicka.
78. A favorite of the player's in their own window: a row of its own with a star, beside the
    other items of that armor.
79. Create with Wear Now on a follower with their Fine item ticked while they also carry a Superior
    one: right after, Fine is worn.
80. A Save page opened with a ticked item row shows that item's name; Create stores that item
    (not another of its armor) from the player or the follower.

The last save's stored items and the word before a gift (covered by the batch of 2026-12-16):

81. With a Livery.ini that has no `StorageExplained`: on the player, tick an unworn tempered item
    and an unworn plain item of an outfit's armor, Create with Wear Now off. Back on the Dress
    page, `2 items stored in the Wardrobe.` and `Retrieve` sit under the buttons, the line lit
    for a moment; the HUD reads `Livery: stored 2 items in the Wardrobe.`; the `Your Wardrobe now
    stores actual items` popup opens once, and the INI then has `[Window] StorageExplained=1`.
    Another such save, in this game session or after a restart: no popup.
82. Hover the line: both items with their icons, then `Retrieve moves them to your inventory.`.
    The Wardrobe page and the Save page show the line too; the Situations page does not.
83. Retrieve: both rows ticked; untick one, Retrieve: that item is back in the inventory (HUD
    `took 1 items`), the line reads `1 items ...`, and Retrieve offers the other one alone.
84. A save that stores nothing (every saved item worn): the line stays as it was; the HUD says
    nothing of storing.
85. Close the window (Escape) and open it again: no line.
86. A follower (Full management) wearing a plain item of their own as an outfit's piece: Create
    and Apply. The Retrieve popup lists it under `{Follower}'s Items`, unticked; ticked and
    retrieved, it is in the player's inventory, and Restore Outfit on the follower gives it not
    back.
87. Switch to another actor: the line stays; switch to a group: it is gone; back to an actor:
    it is there again.
88. An NPC who is not a follower, with Full management (`Other NPCs` set so): tick an item under
    Player's Inventory, Escape. The `Give items to ...?` popup lists it. Back: the window stays,
    the tick too. Discard Changes: the window closes, nothing moves, they wear what they wore.
    Again with Give: the item moves to them and goes on.
89. As 88 with a follower: no popup.
90. As 88 with a switch of the target instead of Escape: the same popup; Give moves the item, then
    the window turns to the new target.
91. As 88, then start a fight: the window closes with no popup and nothing moves.
92. Player equipment at Inventory only, as 88: the Save page's Create (Wear Now on)
    shows `1 of your items will be given to ...`, its hover that they may not give it back.

Stage 4A, Manage Stored Items as tables (covered by the batch of 2026-12-16):

93. Manage Stored Items opens wide, with Search, Filter and Columns over the header; the link's N
    counts the stored items and those on loan.
94. An item on loan to a follower is listed with a person after its name: `Worn by {Follower}.`
    while worn, `Held by {Follower}.` when carried unworn.
95. An item on loan to the player: `Worn by you.`; Take leaves it on, the log has `Storage: ended
    the loan of armor ...`, the row is gone, and at their next dressing it is not returned.
96. A stored item of armor no outfit holds, and a player-enchanted item no outfit designates: a
    broken link after the name, `Not used in any outfit.` on hover; `No outfit` in the filter
    lists both.
97. Click Improvement (most tempered first), then Enchantment: items of equal enchantment stay
    most tempered first. Click Enchantment again: reversed. Close the window and restart the game: the same
    order and columns (`[Window] StoredItemSort`, `StoredItemColumns` in Livery.ini).
98. Columns: untick Class and tick Slot; the table follows at once, and Store Items shows the
    same columns. Collections is offered only with collections on.
99. The Outfits column: an item in five outfits shows three icons and `+2`; hover lists the five
    names in the Wardrobe's order.
100. Search `iron` with a ticked row it hides: `1 selected (1 hidden)`; Take moves the hidden row's
     item too. Escape with text typed clears the search; Escape again closes the popup.
101. Double-click a row while another is ticked: only the double-clicked row's item moves.
102. Store Items: the same table under the player's and the NPC's headings, each sorted; a
     double-click stores that row's item and leaves the popup open, so another row can be
     double-clicked next.
103. The Dress page: a player-enchanted item's bolt is purple and its hover starts with `Enchanted
     by you.`; an item with the armor's own enchantment keeps the blue bolt.
