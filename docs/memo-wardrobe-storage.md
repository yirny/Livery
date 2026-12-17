# Memo: Wardrobe storage, open points

Not decided; none of this is built. The spec as built: docs/wardrobe-storage.md; decided and not
built: docs/wardrobe-storage-revision.md.

## Revision (docs/wardrobe-storage-revision.md)

- Provisional: no control stores an NPC's own item on purpose (§14 there, with what opens it
  again).
- For R1's approval: an NPC's own item they carry unworn, saved in the window of one who is no
  follower (the decision names what they wear; stored, it would not be lent back).
- For R1's approval: a follower's plain item worn at a save that Livery did not put on, which no
  copy may replace (docs/wardrobe-storage.md §4.1 keeps it on loan; the revision lends no managed
  plain item to an NPC).
- For R1's approval: an item a Create with Wear Now, or an update that dresses them, hands from
  Player's Inventory to an NPC who is no follower (worn then, so theirs by §3: the word before a
  gift should cover the save).
- For R1's approval: whether the Update Outfit popup still asks for a piece the update did not
  change.
- For R5's approval: whether the player at Inventory only gets `Add from Wardrobe...` too.
- The notice for a plain item the limit refuses: HUD, the window's line, or both; its text with
  the place named.
- Where the one-line rule of the items kept for the player's outfits is shown.

## Storage itself

- Several containers no co-save record names (a co-save lost twice with a Store between): none is
  used; merging them or choosing one is not built.
- A copy Livery added that is no longer tracked (one that left the inventory and came back, or
  one a refused equip left beside the actor's own items, docs/wardrobe-storage.md §8) looks like
  a real item and can be stored; until the plain limit of docs/wardrobe-storage-revision.md §2 is
  built, nothing bounds how many. Direction: close the sources. Two log lines tell what a
  removal that names no extra list would take, the fact the first source's fix waits for: `Storage: armor ... left ... with
  no extra list named: N on an extra list there before, M after` (a plain item moved beside
  others on extra lists; N = M: the engine took the one with none) and `An added copy of armor
  ... is left with ... untracked` (the refused copy's case itself). A copy taken in trade from an
  NPC whose base has no default outfit is not hidden (the mark names an outfit) and is
  replenished: open.
- Favorites cannot be stored by hand either. Storing them by hand, and restoring the favorite at
  Take, wait for the cost and the feel in play.
- Items with other mods' own instance data (durability, several rings) get no special handling.

## Later stages

- The item dropdown on the Situations page's outfit details (docs/wardrobe-storage-revision.md §6
  names the Dress page and the Wardrobe page's right column), and a tooltip for a piece with a
  designation of the actor's own.
- Whether the last save's log line shows in the collection editor once it stores
  (docs/wardrobe-storage-revision.md §8, docs/wardrobe-storage.md §6.2).
- When the Update Outfit popup can be skipped: it asks for every piece whose saved item differs
  from the designated one, the designated item available or not; the Dress page's per-item rows
  (stage 3D) may make an explicit choice that needs no asking.
- Recently Saved: whether its history survives a restart.
- What is given when the real item would come from the player, or no copy may be given.
- Group by Outfit in Manage Stored Items (plain sorts first).
- From the user's spec 2026-12-08 §5.2, not in stage 4: the same column choice on the Dress page,
  the settings page's `Show Slot` removed with it; a Favorite column (a stored item is never a
  favorite).
- Which settings move from the SKSE Menu Framework page into the window.

## Stage 1 limits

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
- With `Player equipment` at Actual items only, a stored player-enchanted item an outfit
  designates does not count as carried (the window reads no designation). To look at again once
  the stages are built; fix it in a stage that already reads designations.

## Stage 3A limits

- A Create's or Create and Wear's player-enchanted items are designated with no word; only an
  update asks (the Update Outfit popup).
- The window counts any player-enchanted row as one a save may designate, so a save that dresses
  nobody may end and begin the Live Preview and refresh the Dress page for an item already
  designated.

## Release limits

- An NPC's own item a save took is known by its values alone: of two alike, a release may give
  back the other, and a Take of one of them ends the record of either.
- Restore Outfit releases nothing for an NPC Livery does not dress (`Assignments::Unassign` needs
  their record): their items kept on loan and stored wait for Release everyone or their death.
- An item of someone's own comes back by `Storage::TakeBack` only with their own clothes (those
  worn at the save) or the Default's items (those of that armor). One that came back and was then
  put on by Livery as a piece, and taken off by a later dressing, waits in the storage for one of
  those dressings like the others; an item stored unworn never comes back with their own clothes.
- The note before a save that dresses the outfit (Create and Wear on a situation's row they do
  not wear now included) counts as if the outfit went on; one that does not go on (another
  situation, a refused piece) may store more than the note says. The HUD message counts what
  took.
- A release gives an item of their own back on only where nothing they wear covers its body
  slots (`Storage::Release`). An NPC's own outfit item the engine puts on after the release
  (not PutBack's) is not seen, so the item may go on over a slot their outfit then wants; to
  tell the item Livery put on in place of theirs from one they wore before Livery would need a
  new field in `OWND`.
- **To reconsider: "the player's Restore Outfit" as a concept.** It is hard to understand what
  it does for the player (they keep what they wear, less the copies Livery added; their own
  items a save kept come back; items on loan stay with them). It gives the cuirass back for now
  (2026-12-12); what Restore should mean for the player is to be designed again.

## Stage 3B limits

- A plain item kept on loan to an NPC (one Livery did not put on at the save) that a later
  dressing puts on as a piece stays on as the real item: a copy replaces it only at the next save
  of an outfit holding it.

## Commit-point limits

- After a Store, a Take or a Retrieve the Player's Inventory help's copies line
  (`Request::copiesLeftOut`) stays as the window opened, and an item stored of armor the window
  did not list as it opened (a chest's only, with Item chests off) shows under Stored Items from
  the next opening.
- Whether the Dress page needs a page-wide line saying its ticks can be changed back until
  Livery closes or an outfit is saved: judged in game.
- Changelog lines for 1.4.0, for the wording pass: `Changes on the Dress page now apply when you
  close Livery, switch characters, or apply an outfit, instead of when you change tabs.`;
  `Added Wear Now to the Update Existing Outfit tab.`

## Player equipment limits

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

## Stage 3D limits

- The Live Preview shows the armor, not the item ticked: an item of another enchantment or
  tempering of the same armor looks alike, and the preview may wear another of them.
- An item ticked of armor of no library outfit (an added item) goes on as ticked once; the
  adjustment names its armor alone, so a later dressing of the same outfit picks by the order of
  docs/design.md §2.
- Items with the same values in two places (the actor's and the storage's): the one they carry
  goes on, none is lent.
- The Update Outfit popup with Original kept: an actor whose Dress page ticks chose the Current
  item keeps it as their row's (§8.3); one wearing it by hand gets the Original back. Whether the
  popup should say so: judged in game.
- A row designation is known by values: of two items alike, either answers it, and one tempered
  since still does.
- A row designation of armor that left the outfit stays on the row, unused, and is worn again if
  the armor comes back, as `EXCL` keeps its items.

## Window ideas, with stage 3 where they fit

- Without copies for the player: Apply to... greyed while nothing could go
  on, and the Situations page's green and yellow carried mark on the Wardrobe page too.
- The count line `... selected, N not loaded`: a warning icon before it, in the text's colour,
  when an outfit holds items not loaded.

## Last save's log limits

- The log is the last save's alone and lasts until the window closes; its counts only go down,
  so an item lent by a dressing and returned later, or an item of someone's own a dressing took
  off, is reached through Manage Stored Items only (the user's choice, 2026-12-12).
- To do: the line's tooltip names each item with its icon, without the enchantment and tempering
  marks Manage Stored Items shows. sarrai-common's Theme has no call for text with marks outside
  a list (an `IconText` with marks would do; its own repo, then a bump). No favorite mark: a save
  never stores a favorite.
- An item stored by a save and one alike stored before are one to the storage: the log counts at
  most what the save stored, and Retrieve or Take may move either.
- Retrieve on the Save page's Update tab shows the Dress page's ticks on the preview afterwards,
  not the tab's outfit.
- The word before a gift reads the follower flag at Open, and a spouse who is not following is
  asked as any other NPC. A save's note counts the Save page's ticks under Player's Inventory,
  not the Dress page's ticks the save puts on with them.

## Stage 4B limits

- An NPC whose 3D is not loaded keeps their loans in Manage Stored Items (greyed), even an item
  only carried; a Take from afar is not built.
- A worn item that is not Livery's piece on them (kept on loan by a save, or worn beside their
  outfit) leaves its slot to them: no copy, as an untracked copy would not be hidden in trade or
  taken back at release.
- The copy put on in place of a piece is the one their dressing would pick, so it may be another
  item of theirs of that armor rather than a new copy, which `will wear a copy instead` does not
  tell apart.
- The HUD line of a Take counts items taken from an NPC as taken from the Wardrobe.

## Stage 5A limits

- `Add from Wardrobe...`'s tooltip (`Add items from an outfit in the Wardrobe.`) does not name the
  stored items: for the wording pass.
- No unit test: the rules live in CaptureWindow.cpp, which the test target does not build.

## Stage 5B limits

- Right after a save, its rows repeat the rows the actor's headings list (the same items,
  ticked alike).
- The history ends with the game; keeping it across a restart waits (docs/wardrobe-storage.md
  §8.5).

## Stage 5C limits

- A save of the outfit already first in Recently Saved leaves the history as it was, so it does
  not open the heading (the window tells a save by the history's change).
- A loaded heading's fold goes with its source: Stored Items, like an outfit's, opens again when
  the target changes or it is added again; only the actor's groups' folds last until the game
  closes.

## Stage 5D limits

- The warning shows on the Dress page's loaded outfits and Recently Saved only: not on the Load
  page's right column, nor in the Wardrobe and Situations pages' outfit details.
- A Create from a warning row saves the item it wears, not the designation it stood in for.

## Stage 5E limits

- An item on loan to the player stays greyed in an NPC's window (Player's Inventory still hands
  it over); taking it off the player for an NPC is not built.
- An item ticked on loan to an NPC moves only at the commit: one no longer with them then (or
  whose 3D is no longer loaded) is let go with a log line, and the dressing picks by the order;
  the window says nothing.
- A stand-in row's word is asked for an item the NPC only carries too (to offer the row's own
  item); a Stored Items row of one they carry is ticked at once.
- The copy put on the NPC in place of their piece is the one their dressing would pick (as
  Take's, stage 4B limits).

## Stage 6A limits

- EditorIDs cannot help the name rules: the game keeps none for armor at run time
  (`TESObjectARMO` has no `GetFormEditorID`, `TESForm`'s returns ""), short of reading the
  plugin files.
- Collections relate armor only with Item chests on, which hands the window the collections.
- A dressing or a storage move (Store, Take, Retrieve) makes Variations again from the ticks, so
  a base unticked by a click on its rows is no longer listed after one.
- A base listed for the rows related to it keeps its tick when the heading it came from goes (an
  outfit removed, Recently Saved cleared): Variations still lists it.

## Stage 6B limits

- The test mode lists every armor of its plugins in each window, so with a large plugin the
  window may open slowly and the Dress page may lag (not measured); normal play is unaffected.

## Stage 6C limits

- Tuned on the test mode's lists of Skyrim.esm, Cloaks of Skyrim, Winter Is Coming, Divine
  Elegance Store, Tembtra Thief Armor, Immersive Armors, Armor Variants Expansion and Modular
  Clothing System; Common Clothes and Armors is kept for the last check.
- A variant whose name keeps none of its source's (Armor Variants Expansion's Nordic Vanguard
  beside Nordic Carved) relates to it only through a collection.
- A name without spaces (Japanese, Chinese) is one word: it relates by the same name or base
  name only. The common words are English; elsewhere a plugin's frequent words stand in for
  them, and only in a plugin with 20 or more armor.
- Armor with the same name (Skyrim.esm's eight Clothes, Immersive Armors' painted shields) lists
  rows with the same text; the Slot column and the preview tell them apart.
- One word shared from the same plugin can relate unlike parts on one slot (Modular Clothing
  System's Big Fur Neckpiece and Big Brown Scarf).

## Stage 4A limits

- A ticked row takes one item, as Store stores one; several items alike need a Take each (the
  user's choice, to judge in play).
- A move unticks every row of both lists (they are read again), after a double-click too.
- The Outfits column counts anyone's row designation and does not say whose.

## Wear Now (docs/wardrobe-edit.md step 1)

- Changelog lines for 1.4.0, drafts for the wording pass: `Apply to <name> on the Wardrobe page
  is now Wear Now, and Apply Now and Create and Apply on the Save page are now Wear Now and Create
  and Wear.`; `Removed Apply as Default: to change the default outfit while a situation's outfit
  is worn, use the Situations page.`
- Texts that still say "apply an outfit" (`kPlayerHelpMove`, `kStoredItemsHelp`,
  `kTakeLentWhen`) and the Save page's tick help, shown on a group too (`Wear the new outfit as
  soon as it is saved.`), wait for the wording pass; so do docs/nexus/*.bbcode (`Apply Now`,
  `Apply to [character name]`).
