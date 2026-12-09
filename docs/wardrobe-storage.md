# Wardrobe storage

The Wardrobe can hold the player's real items, not only the record of an outfit: an enchanted or
tempered piece need not be carried while nobody wears it. The player sees one concept, the
Wardrobe; the code keeps the record of outfits (`Library`) and the real items (`Storage`,
`src/Storage.cpp`) apart. Armor only (clothing and jewelry included), never weapons.

Built so far: stages 1 and 2 (§9), behind `[Debug] WardrobeStorage=1` (docs/DEVELOPMENT.md). The
feature ships with 1.4.0 and is developed on `feat/wardrobe-storage`.

## 1. Design

- The items are kept in a container Livery places in the save at run time (§2). No ESP.
- Storage is per save, not per character: the container and its contents are in the `.ess`, its
  reference in the co-save (§5).
- An item is known by its values (§3), never by a reference to the copy. Livery never creates an
  enchanted or tempered copy of an item.
- Livery never deletes, copies or creates a stored item. Every move is one item, checked by the
  counts on both sides (§4); a move that did not take changes nothing else and is reported.
- The window offers no general store-everything action: only armor an outfit or a collection
  holds may be stored, and of the plain items one of each armor (§3).
- Removing the mod: Release everyone gives every stored item back first (§7).

## 2. The container

- Base: `MS01CIldenesWardrobe` (`Skyrim.esm` `0x020FBB`), a wardrobe that holds nothing and does
  not respawn. `ContainerBase` checks both on the loaded record (a plugin may have changed it) and
  refuses with a log line otherwise; nothing is stored then.
- Placed at the first Store, never before (`PlaceContainer`): `PlaceObjectAtMe(base, forcePersist
  = true)` at the player, then `Disable()`, so it is never drawn or reached. Log: `Storage:
  created container FF......`.
- Found by the recorded reference (`Container`): the FormID must be a reference made in game
  (`FF......`), not deleted, with that base. A recorded container that is not found is never
  replaced: Store, Take and Release everyone's return refuse with a log line, and the record is
  kept and written back, so a save never forgets where the items are.
- At each load, from a task after the co-save is read: `Storage: container FF...... holds N
  item(s)`, or an error line when it is not found. The reference in the log is the way back to the
  items when a co-save is lost (docs/DEVELOPMENT.md).

## 3. Items

`StorageRules::Identity` (`src/StorageRules.h`, unit-tested): the armor's FormID, the FormID of
the enchantment the player gave it (`ExtraEnchantment`, 0 for none), its tempering (`ExtraHealth`,
1 for none; two readings within 0.001 are the same) and the name the player gave it
(`ExtraTextDisplayData` set by the player, without the tempering suffix; empty for none). Two
items with the same values are the same item (`SameItem`); several may be stored, and a row
stands for any one of them. A plain item (`IsPlain`) has none of the three: an enchantment that
is part of the armor's own record leaves it plain.

An inventory is read one item at a time (`InstancesOf`): an extra list stands for as many items
as its count, the rest of the entry's count are items with no extra data.

What may be stored (`Storage::Candidates`, asked again by `Storage::Store`):

- Armor an outfit or a collection holds (`WardrobeArmor` in `Plugin.cpp`: the loaded pieces of
  every outfit and every chest, whatever `[Window] ItemChests` says), and not armor Livery added a
  copy of to that actor for what they wear now (`Assignments::AddedArmorOf`).
- Not worn, not a favorite (`ExtraHotkey`), not a quest item (the entry's or the copy's alias),
  not an NPC's own outfit item (`ExtraOutfitItem`), not a copy Livery locked (`ExtraCannotWear`),
  not armor made in game (`FF......`, which no outfit can name).
- Of the plain items, one of each armor: none while the storage holds a plain one of that armor
  or has one on loan (`MayStore`, §8.1), and the list shows one row for them. Enchanted, tempered or renamed items have no
  limit.

A stored item stays stored when its last outfit or collection is removed.

## 4. Moves

`Move` takes one item with `RemoveItem(armor, 1, reason, extraList, target)` and tells whether
it took: one less of the armor on the source, one more on the target, and one more item with the
same identity on the target. Anything else is logged with the six counts and reported as failed.

- `Storage::Store(owner, identity, allowed)`: the owner is the player or the window's NPC. Every
  refusal (the container recorded but not found, the plain limit, no such storable item) is ruled
  out before the container is placed, so a refused request leaves nothing in the save. Reason
  `kStoreInContainer`.
- `Storage::Take(identity)`: from the container to the player, reason `kRemove`.
- Each logs `Storage: stored / took armor ........ (enchantment, tempering, name)`.

Contract: game thread; the Live Preview is ended first (it dresses through the inventory, and its
copies are no real items). Inventory pointers go stale at each move, so the items are read again
after every one.

## 5. Co-save

Record `STOR`, version 1 (`Storage::Save` / `Load` / `Revert`, called from the `Assignments`
co-save callbacks): the container's reference FormID. Written only while a container is recorded;
no list of items is kept, the contents are read from the game each time. A record of another
version is skipped with a log line (the items stay in the container, out of reach). Read and
written whatever the `WardrobeStorage` key says.

Record `LOAN`, version 1, written while an item is on loan (§8.1): the count, then per loan the
actor's FormID, the armor's, the enchantment's (0 for none), the tempering and the name (16-bit
length, then its bytes). Record `DSGN`, version 1, written once the first designations ran
(§8.2): whether they ran, the count, then per designation the outfit's id, the armor's FormID, the
enchantment's and the name. A loan or designation whose plugin is not loaded is dropped as it is
read (a loan's item stays with that actor). A record of another version is skipped with a log line.

A Livery that does not know `STOR` drops the record at its next save: the container stays in the
`.ess` with its items, and no later version finds it by itself. Release everyone before going
back to such a version.

## 6. The window

`Request::offersStorage`: the `WardrobeStorage` key at Open, for the player or an NPC whose 3D is
loaded; never for Save only, a group target or an NPC whose 3D is not loaded. With it the
Wardrobe page's button row ends in the link `Manage Stored Items (N)` (`DrawStorageLink`), N the
stored items.

- Manage Stored Items (`kStoredItemsPopup`, `src/StoragePages.cpp`): the stored items, one row
  each with its icon and marks (enchantment, tempering), in name order; a tick per row, a count of
  the ticked ones; `Take` (greyed with none ticked), `Store Items...`, `Back`. A failed move is
  named on the popup's error line.
- Store Items (`kStoreItemsPopup`, opened inside it): what may be stored (§3), the player's items
  under their inventory heading, then the NPC's under theirs; a tick on a plain row unticks the
  other plain rows of that armor; `Store` (greyed with none ticked), `Back`.
- Both lists are 10 rows tall and 24 font sizes wide, so the popups keep their size as items
  move.

Handlers (`AttachStorage` in `Plugin.cpp`, game thread): `onStorageList` (as Manage Stored Items
opens), `onStore` and `onTake` (the ticked rows as indices). Each runs `RunStorageRequest`: the
preview ends, the items move one at a time, the lists are read (`StorageListsNow`), the preview
begins again on what the actor wears, and the window gets `OutfitList::storage` with what did not
move as its error. `g_storedRows` / `g_storableRows` hold each row's owner and identity, index for
index with the lists as handed over, and are cleared in `LeaveTarget`. The window keeps the
Wardrobe page's edits across these requests (`ShowOutfitList` skips `FillManageForm` when
`storage` is set) and unticks both lists. After a move the Dress page follows the actor's items
(`OutfitList::actorPieces`); in an NPC's window its Player's Inventory group is the list as the
window opened and follows at the next opening.

At Open only the stored list is read (the link's count); the storable list needs the preview
ended and is read as the popup opens.

## 7. Release everyone

Both release paths (the settings page's button and `[Uninstall] ReleaseEveryone=1`) call
`Storage::ReturnAll` after `Assignments::ReleaseEveryone` (`ReturnStoredItems` in `Plugin.cpp`).
`ReleaseEveryone` returns the items on loan (§8.1) of each actor it releases; `ReturnAll` returns
those of any other actor in memory, then gives every stored item to the player by `Take`, then
deletes the container (`SetDelete`) and clears its record if it holds nothing at all and no item
is on loan; log `Storage: returned N item(s) to the player and deleted container FF......`, HUD
`Livery: returned {0} stored items to you.` when any came back. A container that still holds
something, or has an item on loan to an actor not in memory, stays with its record, so a later
release can finish. Runs whatever the `WardrobeStorage` key says.

## 8. Dressing

With the key on, a dressing (`Assignments::Wear`) picks each loaded piece of the library outfits
it puts on, the base and the layer, in this order (`StorageRules::RankFor`, `Dressing::Rules`
from `RulesFor` in `Assignments.cpp`):

1. The outfit's designated item (§8.2); the most tempered of those that fit.
2. The most tempered item with no player enchantment.
3. A plain item they carry; else, for an NPC, a plain copy Livery adds; for the player, one from
   the storage (§8.1), else a plain copy when the settings let Livery add items, else nothing.

An item with a player enchantment the outfit does not designate is never worn for it: a worn one
comes off first, unless another mod locked it, and one the engine puts on in place of a plain copy
comes off again (the piece counts as refused; a copy added for it stays, logged). Equal ranks keep
the worn item. Armor of no library outfit (the Default's items, the Dress page's added items) keeps
the order of docs/design.md §2. A menu's replenish and upgrade (`Dressing::Replenish`, `Upgrade`)
pick by the same order, from what the actor carries. With the key off every piece keeps the order
of docs/design.md §2.

### 8.1 Loans

- Who borrows (`MayBorrow`): the player, and an NPC assigned by hand on whom the hotkey gives Full
  management at that dressing (`Assignments::SetMayBorrow`, `HasFullManagement` in `Plugin.cpp`).
  Never a group's member, whose corpse would keep the item.
- Before the dressing (`Storage::Lend`), for each piece it puts on: the best stored item for the
  piece moves to them when it outranks the best item they carry (`StorageRules::ShouldLend`); a
  stored item neither designated nor tempered only to the player (an NPC wears a copy). The move is
  checked as in §4 and recorded as a loan: the actor and the item's values. Log `Storage: lent
  armor ...`.
- After every dressing (`Storage::Settle`): a loan they wear stays; one they carry unworn goes back
  into the container (`Storage: returned armor ...`); one they no longer carry (sold, given, taken
  in a menu) is no longer on loan. A return that did not take keeps the loan for the next dressing.
  A dressing that ends in their own clothes because every piece is gone settles too.
- A release (Unassign, a group member's release; `ReleaseActor`) returns every item on loan to
  them that they carry, worn or not (`Storage::ReturnLoans`), after Livery's locks are off.
- A death leaves the loans on the corpse and forgets them (`Storage::ForgetLoans`); Corpse loot
  never removes an item on loan (`ReleaseDead` takes those out of the copies it may remove).
- Only a dressing borrows: a 3D load, a worn-gear pass and a menu's replenish use what they carry.
  The player who takes a loaned item off by hand keeps it until their next dressing or release.
- The plain limit (§3) counts the items on loan.
- The window reads the stored items again after each change it asks for (`OutfitList::stored`),
  so `Manage Stored Items (N)` follows a loan or a return. With the player dressed from their
  inventory only, a stored item with no player enchantment (`StorageItem::lendable`) counts as
  one they carry (`FadesNotCarried`): its row is not faded, and the outfit lists' carried mark
  and the Wardrobe page's Apply count it. A stored player-enchanted item does not, even one an outfit designates.

A loan is known by the item's values (§3): of two items alike, either answers it.

### 8.2 Designated items

A designation (`StorageRules::Designation`): a library outfit's piece, by the outfit's id and the
armor, and the item's values without its tempering (`StorageRules::Designates`), so an item
tempered since stays designated, and two items with the same armor, enchantment and name are one
for it. Designations are the save's (§5). No window shows or changes one yet.

- When an update takes the armor out of the outfit, the piece loses its designation; when the
  outfit is removed, all of its designations go (`Storage::KeepDesignations`). Those another save
  holds for a removed outfit stay unused: an outfit's id is never given again.
- The first designations (`Assignments::DesignateWornOnce`): once per save, as it loads with the
  key on, else before the first dressing by this order. Each player-enchanted item Livery has on an
  actor in memory as a piece of the library outfit it wears that holds the armor (the layer
  first) becomes that piece's designated item; none for a piece that has one, and none where two
  different items would fit one piece (`StorageRules::FirstDesignations`). Log `Storage: the
  first designations of this save: N of M worn player-enchanted item(s)`. An actor not in memory
  then is not read: their enchanted pieces give way to others at their next dressing.

## 9. Stages

1. Storage core, manual Store and Take (built).
2. Dressing takes real items from the storage (§8: the order, loans, designated items, the first
   designations; built).
3. Save to Wardrobe and Update Outfit store the saved items and designate the player-enchanted
   ones saved; the setting `Store actual items in the Wardrobe` (on for new users; for existing
   users a one-time popup before the first save that would store). Favorites are never stored
   automatically.
4. The full Manage Stored Items (on-loan state, sort, search, filters). Replaces the lists'
   contents; the popup and its handlers stay.
5. The Dress page's Recently Saved.
6. The Dress page's Variation.

Each stage is specified here as it is built.

## 10. Texts awaiting translation

`LIVERY_STRINGS_STORAGE` (`src/Strings.h`) has no line in `Livery_JAPANESE.txt` yet; the
translation test fails for these until the pass before the release: `kManageStoredItems`,
`kManageStoredItemsTip`, `kStoredItems`, `kNoStoredItems`, `kStorageSelected`, `kTake`,
`kTakeTip`, `kStoreItemsLink`, `kStoreItems`, `kStoreItemsHelp`, `kNoStorableItems`, `kStore`,
`kCouldNotStore`, `kCouldNotTake`, `kHudStored`, `kHudTookStored`, `kHudReturnedStored`.

## 11. In-game checks

Use a save of its own, with `[Debug] WardrobeStorage=1`.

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

Stage 2 (checks 12-16 and 18-20 passed on 2026-12-09; 21-23 check the fixes they led to):

12. First load with this build: the log has `Storage: the first designations of this save` with
    the player-enchanted items an outfit has on the player or a follower; they stay on.
13. Store a tempered item of an outfit a follower wears (Full management), then Apply that outfit
    again: `Storage: lent armor ...`, the follower wears it; the storage list no longer shows it.
14. Apply another outfit to that follower: `Storage: returned armor ...`, the item is back in the
    list.
15. With the player dressed from their inventory only, store the plain item of an outfit's piece,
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
22. With the player dressed from their inventory only, an outfit whose items are only in the
    storage (none player-enchanted): its rows are not faded, and Apply puts them on.
23. Check 16's player, the plain copy worn: its row shows no lightning bolt.
