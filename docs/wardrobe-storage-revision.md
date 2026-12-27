# Wardrobe storage: the revision

Built (§11), not checked in game yet. docs/wardrobe-storage.md tells what the code does
(with docs/wardrobe-edit.md and CLAUDE.md §2.1 where they state the rule); each section here points
to where its rule went. Left here: the texts still drafts (§10), the checks in game (§12) and the
provisional point (§13). Points not decided: docs/memo-wardrobe-storage.md, Revision.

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

Built with R1 and R4: docs/wardrobe-storage.md §3 (the plain limit), §4.1 (a save, an update),
§8.1 (who borrows), §8.7 (a collection editor's leave).
Wearing, ticking or carrying an item never starts management.

## 3. Who is lent managed items

Built with R1: docs/wardrobe-storage.md §8.1 and §8.3.

## 4. What a save stores and designates

Built with R1: docs/wardrobe-storage.md §4.1. The Update Outfit popup asks as built.

## 5. Ticks and designations

Built with R1: docs/wardrobe-storage.md §8 (a dressing's pick) and §8.3 (ticks).

## 6. Manage Stored Items

Built with R3: docs/wardrobe-storage.md §6 (the tabs, Your Inventory) and §6.1 (Inventory only).

## 7. Collections

Built with R4: docs/wardrobe-storage.md §8.7.

## 8. Adding from the Wardrobe without copies

Built with R5: docs/wardrobe-storage.md §6.1 and §8.4.

## 9. Items kept for the player's outfits

Built with R6: docs/wardrobe-storage.md §8.8.

## 10. Marks and texts

The marks: built, docs/wardrobe-storage.md §8.3.

Texts. Final: the first group. Drafts, written as they stand and confirmed by the user once R6 is
built: the second.

| Use                                             | Text                                                                 |
| ----------------------------------------------- | -------------------------------------------------------------------- |
| The tabs                                        | `Stored Items`, `Your Inventory`                                     |
| Their buttons                                   | `Take`, `Store`, `Done`                                              |
| A kept item's row, for a follower               | `Reserved for your outfits.` / `Followers won't equip this item automatically.` |
| The rule in one line                            | `Followers won't automatically equip the last item you need for an outfit.` |
| The marks                                       | `From the Wardrobe.`, `Provided for this outfit.`                    |
| A plain item the limit refuses, HUD (draft)     | `{0} stays in your inventory. The Wardrobe already has an unmodified version of this item.` |
| Its row's reason (draft)                        | `The Wardrobe already has an unmodified version of this item.`       |
| What Your Inventory lists (draft)               | `Only items used in outfits or collections can be stored here.`      |
| A row refused to an NPC who is no follower (draft) | `Only followers take items from the Wardrobe.`                    |
| `Wear` with rows left out (draft)               | `Some items are unavailable.` / `Only available items will be equipped.` |

Each sentence of a tooltip is on its own line.

## 11. Stages

Built in this order: R1, R3, then the in-game checks of R1 and R3 in one session, then R4, R5,
R6 (the checks of §12 are done). The user approved the run as a whole; it stops only for a choice of high impact that goes
against the design principles, a check whose result could undo much work, or my own judgment.

- R1 (built), the boundaries: the plain limit on every storing path, no managed plain item lent
  to an NPC and loans to followers alone, explicit ones too, a save on an NPC who is no follower,
  an update judging its changes alone, ticks that designate nothing (§2 to §5).
- R3 (built): Manage Stored Items' tabs (§6).
- R4 (built), collections' storing (§7).
- R5 (built), adding from the Wardrobe and a collection without copies (§8).
- R6 (built), items kept for the player's outfits (§9).

## 12. Checks in game

Both done (2026-12-17, build `v1.3.1-110-g1a7a6f8`); the facts are in docs/wardrobe-storage.md
§3 and §8.1.

- Enchantment form: items the player enchants alike share one form, across a save and load and
  with items made later; unlike strength or effects get another. Kinds are told apart by that
  form as designed (docs/wardrobe-storage.md §8.2), and `StorageRules::Identity` stays.
- Teammate flag: Simple Follower Framework sets it as a follower is recruited, keeps it while one
  is told to wait, and clears it only at a dismissal, so a waiting follower is a follower (§1).
- Not a stop: the game counts the uses of an enchantment it created (`BGSCreatedObjectManager`);
  once no item carries one, its FormID may be given to another enchantment later, so a kind kept
  by FormID alone (`DSGN`) could come to name another one.

## 13. Provisional

Not a rule; never argue from it. No control stores an NPC's own item on purpose: Your Inventory
lists the player's alone. Such an item works as theirs, and one of an NPC the player can trade
with can be taken in the trade menu and stored from Your Inventory. To open again when play shows it to be unnatural, when coming from an older version proves a burden, or
when users report it.
