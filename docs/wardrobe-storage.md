# Wardrobe storage

The Wardrobe can hold the player's real items, not only the record of an outfit: an enchanted or
tempered piece need not be carried while nobody wears it. The player sees one concept, the
Wardrobe; the code keeps the record of outfits (`Library`) and the real items (`Storage`,
`src/Storage.cpp`) apart. Armor only (clothing and jewelry included), never weapons.

Built so far: stage 1 (§8), behind `[Debug] WardrobeStorage=1` (docs/DEVELOPMENT.md). The feature
ships with 1.4.0 and is developed on `feat/wardrobe-storage`.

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
  (`MayStore`), and the list shows one row for them. Enchanted, tempered or renamed items have no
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
`Storage::ReturnAll` after `Assignments::ReleaseEveryone` (`ReturnStoredItems` in `Plugin.cpp`):
every stored item goes to the player by `Take`, then the container, if it holds nothing at all,
is deleted (`SetDelete`) and its record cleared; log `Storage: returned N item(s) to the player
and deleted container FF......`, HUD `Livery: returned {0} stored items to you.` when any came
back. A container that still holds something stays with its record. Runs whatever the
`WardrobeStorage` key says.

## 8. Stages

1. Storage core, manual Store and Take (built; this document).
2. Dressing takes real items from the storage: the selection order, items registered as on loan
   while worn (the player and NPCs alike) and returned when taken off or released, an outfit's
   designated enchanted item (by its values), and once per save the designation of the
   player-enchanted items worn then (worn items only; none where two would fit).
3. Save to Wardrobe and Update Outfit store the saved items; the setting `Store actual items in
   the Wardrobe` (on for new users; for existing users a one-time popup before the first save that
   would store). Favorites are never stored automatically.
4. The full Manage Stored Items (on-loan state, sort, search, filters). Replaces the lists'
   contents; the popup and its handlers stay.
5. The Dress page's Recently Saved.
6. The Dress page's Variation.

Each stage is specified here as it is built.

## 9. Texts awaiting translation

`LIVERY_STRINGS_STORAGE` (`src/Strings.h`) has no line in `Livery_JAPANESE.txt` yet; the
translation test fails for these until the pass before the release: `kManageStoredItems`,
`kManageStoredItemsTip`, `kStoredItems`, `kNoStoredItems`, `kStorageSelected`, `kTake`,
`kTakeTip`, `kStoreItemsLink`, `kStoreItems`, `kStoreItemsHelp`, `kNoStorableItems`, `kStore`,
`kCouldNotStore`, `kCouldNotTake`, `kHudStored`, `kHudTookStored`, `kHudReturnedStored`.

## 10. In-game checks (stage 1, not yet made)

Use a save of its own, with `[Debug] WardrobeStorage=1`.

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

Checks 1, 3, 4 and 8 decide whether a container placed at run time holds; stage 2 waits for them.
