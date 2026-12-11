# Memo: Wardrobe storage, open points

Not decided; none of this is built. The spec as built: docs/wardrobe-storage.md.

## Storage itself

- A lost co-save loses the container's reference. The log names it at each load and the console
  can reach it (docs/DEVELOPMENT.md); no automatic search for a container of that base is made.
- A save made by a Livery without `STOR` drops the record and strands the items. A version check
  or a warning at load is not built.
- A copy Livery added that is no longer tracked (one that left the inventory and came back, or
  one a refused equip left beside the actor's own items, docs/wardrobe-storage.md §8) looks like
  a real item and can be stored; with the plain limit gone, nothing bounds how many.
- Favorites cannot be stored by hand either. Storing them by hand, and restoring the favorite at
  Take, wait for the cost and the feel in play.
- Items with other mods' own instance data (durability, several rings) get no special handling.

## Later stages

- The designated item's place in an outfit's details, how it is chosen and cleared.
- When the Update Outfit popup can be skipped: it asks for every piece whose saved item differs
  from the designated one, the designated item available or not; the Dress page's per-item rows
  (stage 3D) may make an explicit choice that needs no asking.
- Recently Saved: when a real item moves as an on-loan or missing one is picked; whether its
  history survives a restart.
- What is given when the real item would come from the player, or no copy may be given.
- Group by Outfit in Manage Stored Items (plain sorts first).
- Variation's name rules beyond the settled part (other languages, EditorIDs, the base-form
  search).
- A per-character Wardrobe together with this (the real items stay per save either way).
- Which settings move from the SKSE Menu Framework page into the window.

## Stage 1 limits

- In an NPC's window the Dress page's Player's Inventory group does not follow a Store or Take
  until the window opens again.
- A move reloads the Dress page's listing of the actor's items, as a dressing does.

## Stage 2 limits

- The Live Preview picks copies by the order of docs/design.md §2: it can show a player-enchanted
  item the dressing will not wear, and never shows a stored item a dressing would borrow.
- A loaned item the player takes off by hand goes back only at their next dressing; no equip event
  is watched.
- A loaned item tempered or renamed while on loan no longer answers its loan: the loan ends at the
  next dressing and the item stays with them.
- The Dress page's move of the player's items to an NPC can move a loaned one: the loan ends at
  the player's next dressing and the item is the NPC's own.
- An NPC's own player-enchanted item that a dressing takes off for a plain one is not put back on
  at their release (it counts as replaced by a copy of its armor).
- Manage Stored Items and its count show no item on loan until stage 4.
- With `Player equipment` at Actual items only, a stored player-enchanted item an outfit
  designates does not count as carried (the window reads no designation). To look at again once
  the stages are built; fix it in a stage that already reads designations.

## Stage 3A limits

- A Create's or Create and Apply's player-enchanted items are designated with no word; only an
  update asks (the Update Outfit popup).
- The window counts any player-enchanted row as one a save may designate, so a save that dresses
  nobody may end and begin the Live Preview and refresh the Dress page for an item already
  designated.

## Release limits

- An NPC's own item a save took is known by its values alone: of two alike, a release may give
  back the other, and a Take of one of them ends the record of either.
- Restore Outfit releases nothing for an NPC Livery does not dress (`Assignments::Unassign` needs
  their record): their items kept on loan and stored wait for Release everyone or their death.
- The player's item kept on loan that a later dressing put on as a piece and then took off goes
  into the storage even while their Default has no outfit, unless its armor is among the
  Default's items; an NPC's is kept by its record as theirs.

## Stage 3B limits

- A plain item kept on loan to an NPC (one Livery did not put on at the save) that a later
  dressing puts on as a piece stays on as the real item: a copy replaces it only at the next save
  of an outfit holding it.

## Commit-point limits

- A Take or Store of the storage popups that moved an item drops the Dress page's ticks not
  gone on yet (`RunStorageRequest`), though it gives no new instruction on what the target
  wears. Stage 4 rebuilds those popups: keep the ticks then, unticking only items no longer
  carried.
- Whether the Dress page needs a page-wide line saying its ticks can be changed back until
  Livery closes or an outfit is saved: judged in game.
- Changelog lines for 1.4.0, for the wording pass: `Changes on the Dress page now apply when you
  close Livery, switch characters, or apply an outfit, instead of when you change tabs.`;
  `Added Apply Now to the Update Existing Outfit tab.`

## Player equipment limits

- The popup that explains the storage once, after the first save that stored something (the
  design review's `Your Wardrobe now stores actual items`), comes with Log + Retrieve, which its
  text points to; until then only the save's note and HUD message tell.
- Inventory only keeps the player's items out of a save by armor: an NPC's own item of an armor
  the save hands them from the player is not stored either.
- Without copies for the player, a stored item they may borrow counts as carried and can be
  unticked on the Dress page, but `WithNotCarried` ticks it again while it is not in their
  inventory, so the untick leaves nothing off (from stage 2; seen in code, not in game).
- Changelog lines for 1.4.0, drafts for the wording pass: `Removed "Transfer items to NPCs":
  items you select from your inventory now always move to the NPC.`; `"Dress yourself from
  inventory only" is now "Player equipment": Items and copies, Actual items only (default) or
  Inventory only. Your earlier choice carries over.`; and, high on the list, that an item you
  enchanted yourself is worn with an outfit only when that outfit was saved with it.

## Window ideas, with stage 3 where they fit

- Manage Stored Items: Select All and Deselect All (wording not settled).
- The Dress page: one row per item of an armor that differs in tempering or player enchantment.
  A tick on such a row names that item, which for an outfit's piece is a designation, so it
  comes with stage 3's designating (Save, Update); the Dress page's adjustment (co-save `ADJS`)
  would then need the item's values, not the armor's. It replaces the rows' marks of the worn copy.
- Without copies for the player: Apply to... greyed while nothing could go
  on, and the Situations page's green and yellow carried mark on the Wardrobe page too.
- The count line `... selected, N not loaded`: a warning icon before it, in the text's colour,
  when an outfit holds items not loaded.
