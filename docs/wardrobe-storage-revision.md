# Wardrobe storage: the revision

Decided, not built. docs/wardrobe-storage.md tells what the code does; this file tells what it is
to become, and wins where the two differ on a rule not built yet. Each section moves into
docs/wardrobe-storage.md (with docs/wardrobe-edit.md and CLAUDE.md §2.1 where they state the rule)
and leaves this file as its stage (§12) is built. Points not decided: docs/memo-wardrobe-storage.md,
Revision.

What stays as built unless a section says otherwise: the container, the moves and their checks,
the co-save records, release, the favorites and quest item rules, the NPC access tiers, the last
save's log with Retrieve, Recently Saved, Variations, and the three values of `Player equipment`.
The Wardrobe stays one for every actor of the save.

## 1. Terms

- Base: an armor form. Armor with the same name, slots or look is another base.
- Plain item: a real item with no player enchantment, no tempering and no name of the player's
  (`StorageRules::IsPlain`).
- Managed item: a real item the storage holds or has on loan (`LOAN`), wherever it lies.
- Own item: a real item an actor carries that is not managed, one the player handed them
  included.
- Kind: a base, a player enchantment (none included) and the name the player gave, the tempering
  left out (`StorageRules::Designates`). A kind with no player enchantment covers the plain item
  and the tempered ones.
- Return: a managed item goes back into the storage and stays managed. Take: it goes to the
  player and is managed no more.
- Follower: `Actor::IsPlayerTeammate()` at the time it is asked, a quest's temporary teammate
  included.

## 2. What becomes managed

Built with R1 and R2: docs/wardrobe-storage.md §3 (the plain limit), §4.1 (a save, an update),
§8.1 (who borrows), §8.7 (the dropdown's Store). Still to come: a normal leave of the collection
editor (§8) also starts management, under the plain limit as a Store is; wearing, ticking or
carrying an item never does.

## 3. Who is lent managed items

Built with R1 and R2: docs/wardrobe-storage.md §8.1, §8.3 and §8.7.

## 4. What a save stores and designates

Built with R1: docs/wardrobe-storage.md §4.1. The Update Outfit popup asks as built: the dropdown
sets the actor's own choice, the popup the outfit's.

## 5. Ticks and designations

Built with R1 and R2: docs/wardrobe-storage.md §8 (a dressing's pick), §8.3 (ticks) and §8.7
(the per-actor designation).

## 6. The item dropdown

Built with R2: docs/wardrobe-storage.md §8.7.

## 7. Manage Stored Items

Built with R3 and R2: docs/wardrobe-storage.md §6 (the tabs, Your Inventory), §6.1 (Inventory
only) and §8.7 (the dropdown's entries read again after a move).

## 8. Collections

- Storing: a normal leave of the collection editor (Done, a change of page, the window's close
  by the user) stores the items of the armor the visit added and of the pieces whose item it
  chose, under the plain limit; at Inventory only none of the player's. Never the 0.5 s save of the edits, and
  never a forced close: armor those left registered and unstored is stored from Your Inventory
  (§7). What was stored joins the last save's log with Retrieve.
- The representative: per collection and base, the kind last chosen for it in the editor, kept
  in a co-save record of its own (chests.json is every save's). Never an item or a tempering.
- A collection's row, in the editor and loaded on the Dress page, has the dropdown of §6 and
  shows the representative's best tempered available item; with the kind away, an available item
  with no player enchantment, else another available real item, shown as a substitute and never
  written back.
- `Add from Collection...` only lists. A tick on a row wears what it shows, for that wearing
  (§5); another kind chosen on the Dress page is for that wearing too and leaves the
  representative. The representative never reaches a dressing Livery makes by itself.

## 9. Adding from the Wardrobe without copies

- The player at Actual items only has `Add from Wardrobe...` and `Add from Collection...` as
  every other target, and `Add Stored Items` goes (Stored Items is on the Load page).
- A row no real item can fill is greyed with its reason, never filled by a copy. The Load page's
  `Add` is greyed with a reason while the selection has nothing wearable. `Wear` on a loaded
  outfit's heading ticks the wearable rows alone, and tells so (§11).
- At Inventory only a collection's rows are wearable from the player's own items alone.

## 10. Items kept for the player's outfits

The last stage, on its own.

- Asked as a dressing would lend an NPC a managed item, never otherwise: nothing is taken off
  anyone for it, a change of the player's outfits recalls nothing, and an item that returns or
  becomes available starts no dressing.
- The player's outfits in use: the Default's, those on an enabled situation's row, each random
  candidate with a weight, the layers, and what they wear now; less the items a row leaves off
  (`EXCL`). An outfit only in the library, or a collection, keeps nothing.
- For each base and kind those outfits would wear (§5's pick), one available item stays for the
  player: stored, or on loan to the player. An item an NPC has, or one of an actor whose 3D is
  not loaded, is not available.
- While a designated kind is not available, the item with no player enchantment the player's
  dressing would wear instead is kept. One item per base and kind, however many outfits want it.
- The plain item counts as the one that remains, so a tempered one may be lent while it is
  there: the best tempering is not kept for the player.
- No setting. Where a row is greyed for it, its tooltip says so (§11).

## 11. Marks and texts

Marks on an item's row:

- The wardrobe filled: a managed real item supplied from the Wardrobe (`From the Wardrobe.`).
- The wardrobe in outline: a copy supplied for the outfit (`Provided for this outfit.`).
- Neither: an own item, even of a base the Wardrobe knows.
- The inventory mark after the name: where a candidate lies (the owner on hover).
- The person mark: in use by someone else, in the text's colour; in the warning colour, with a
  text naming whom it leaves and what that changes, only where the selection as it stands would
  move it.

Texts. Final: the first group. Drafts, written as they stand and confirmed by the user once R6 is
built: the second.

| Use                                             | Text                                                                 |
| ----------------------------------------------- | -------------------------------------------------------------------- |
| The tabs                                        | `Stored Items`, `Your Inventory`                                     |
| Their buttons                                   | `Take`, `Store`, `Done`                                              |
| The dropdown's heading                          | `AVAILABLE TO STORE`                                                 |
| The dropdown's entries                          | `Use Outfit Default`, `No Player Enchantment`                        |
| A kept item's row, for a follower               | `Reserved for your outfits.` / `Followers won't equip this item automatically.` |
| The rule in one line                            | `Followers won't automatically equip the last item you need for an outfit.` |
| The marks                                       | `From the Wardrobe.`, `Provided for this outfit.`                    |
| A plain item the limit refuses, HUD (draft)     | `{0} stays in your inventory. The Wardrobe already has an unmodified version of this item.` |
| Its row's reason (draft)                        | `The Wardrobe already has an unmodified version of this item.`       |
| What Your Inventory lists (draft)               | `Only items used in outfits or collections can be stored here.`      |
| A row refused to an NPC who is no follower (draft) | `Only followers take items from the Wardrobe.`                    |
| `Wear` with rows left out (draft)               | `Some items are unavailable.` / `Only available items will be equipped.` |

Each sentence of a tooltip is on its own line.

## 12. Stages

Built in this order: R1, R3, then the in-game checks of R1 and R3 in one session, then R2, R4,
R5, R6 (the checks of §13 are done). The user approved the run as a whole; it stops only for a choice of high impact that goes
against the design principles, a check whose result could undo much work, or my own judgment.

- R1 (built), the boundaries: the plain limit on every storing path, no managed plain item lent
  to an NPC and loans to followers alone, explicit ones too, a save on an NPC who is no follower,
  an update judging its changes alone, ticks that designate nothing (§2 to §5).
- R2 (built), the item dropdown with its Store (§5, §6).
- R3 (built): Manage Stored Items' tabs (§7).
- R4: collections' storing and representative, with its co-save record (§8).
- R5: adding from the Wardrobe and a collection without copies (§9).
- R6: items kept for the player's outfits (§10).

## 13. Checks in game

Both done (2026-12-17, build `v1.3.1-110-g1a7a6f8`); the facts are in docs/wardrobe-storage.md
§3 and §8.1.

- Enchantment form: items the player enchants alike share one form, across a save and load and
  with items made later; unlike strength or effects get another. §6 tells kinds apart by that
  form as designed, and `StorageRules::Identity` stays.
- Teammate flag: Simple Follower Framework sets it as a follower is recruited, keeps it while one
  is told to wait, and clears it only at a dismissal, so a waiting follower is a follower (§1).
- For R2, not a stop: the game counts the uses of an enchantment it created
  (`BGSCreatedObjectManager`); once no item carries one, its FormID may be given to another
  enchantment later, so a kind kept by FormID alone (`DSGN`, `RDSG`, the representative of §8)
  could come to name another one.

## 14. Provisional

Not a rule; never argue from it. No control stores an NPC's own item on purpose: Your Inventory
lists the player's alone, the dropdown offers what the target carries as an entry with no Store,
and a difference in tempering makes no entry. Such an item works as theirs, and one of an NPC the
player can trade with can be taken in the trade menu and stored from Your Inventory. To open
again when play shows it to be unnatural, when coming from an older version proves a burden, or
when users report it.
