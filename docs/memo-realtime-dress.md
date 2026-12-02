# Real-time Dress page (plan)

Decided 2026-12-02. Nothing is implemented. One branch, `feat/realtime-dress` from `main`, one
commit per stage, merged at the end; no release before the last stage. Every stage needs the
CLAUDE.md §1 approval (per file) before any edit and ends with a build and `ctest`. Function
names below are where the work starts; line numbers are left out because they move.
Player-facing wording is drafted and approved with the stage that adds it.

## Behaviour

The Dress page has no Apply: a tick dresses the actor.

- **A row keeps its outfit.** Unticked items of the worn outfit stay listed and persist on the
  row it is worn for (`EXCL`, `OutfitRows::ExcludedByTicks`): a ticked item is worn; an unticked
  one that no ticked item outside the outfit covers (body slot) is left off; an unticked one
  such an item covers keeps the state it had. An outfit with every item unticked writes nothing
  (the last non-empty state stays), so the next evaluation wears the outfit again.
- **Items outside the outfit are a temporary adjustment**, and so is every change `EXCL` does
  not take. The adjustment lives while (worn row, worn outfit, layer row, layer) stay the same:
  a dressing with the same four puts it on again (a Situations page save, `Library::Update`), a
  dressing with another four drops it (a situation change, a reroll).
- **Layer**: its unticked items persist by the same rule, the base's ticked items being outside
  it, and the base's by the layer's. A base item a layer item hid is left off once that layer
  item is unticked. Every item unticked is temporary, as for the base; a layer leaves a row only
  on the Situations page.
- **Empty is not their own clothes.** Own clothes come back only by Restore Outfit; Nothing goes
  on a row only when set by hand. No tick over Nothing or over an outfit is a temporary state.
- **An NPC with no outfit on the Default** (dressed for the Default): the ticks persist as the
  Default's items (`ASGN`, as 1.2.0). Every item unticked there stays undressed. The Situations
  page never shows `Items not in the Wardrobe`; dropping an outfit on that Default row asks
  first.
- **Situation rows hold no items**: `Row::pieces` stays on the Default only, and `PCES` goes
  (never released, so no reader stays).
- **Add from Wardrobe... / Add from Chest...**: the items ticked from them are added items. An
  outfit is assigned to a row only by the Wardrobe page's Apply, Create and Apply and the
  Situations page.
- **Player's Inventory items** move (or are copied, by the setting) when the window closes or
  the target changes, and stay under Player's Inventory until then.
- **Live Preview off**: ticks still dress the model; the toggle keeps the camera and the game's
  halt only.
- **Targets**
  - NPC assigned by hand: as above.
  - Group member: every Dress page change is temporary (unticked outfit items too) and they stay
    a member.
  - Player: no adjustment is recorded; unticked outfit items go to `EXCL`.
  - NPC whose 3D is not loaded: the ticks are kept for the Default and go on at their next
    dressing if the Default is due with the same outfit and layer; otherwise they are dropped.
  - Group: ticks are ignored, with a discard popup on leaving. The Wardrobe page's Apply and
    Save to Wardrobe... give the group its Default.
- **Update button**, where Apply was: `Update` followed by the worn outfit's icon in its colour.
  Pressed, it updates that outfit with the ticked items, the layer's left out, at once
  (`Library::Update`, no popup but Missing items; CLAUDE.md §2.1 gains this path in stage 3).
  Greyed without the icon while no library outfit is worn; greyed with the icon while the ticks
  equal the outfit or nothing is ticked. Tooltip, approved: `Update {0} with the equipped
  items.`, `{0}` the outfit's icon and name in the emphasis colour; Japanese
  `{0}を現在の装備で更新する`. Not shown on a group target.
- **Restore button** at the right of the OUTFIT heading (wording open; `Restore Outfit` is
  taken): the row's outfit as stored, no adjustment. Hidden when it would change nothing.

## Mechanism

- **Adjustment** (`OutfitRows::Adjustment`) on the actor's record: the four values it was made
  for (`IsFor`), the items added, the items of what the rows put on left off for now.
  `Wear()` (`src/Assignments.cpp`), once the armor list is put together and before
  `Dressing::Dress`, applies it when the four match what is due and erases it otherwise.
  Applying (`Adjusted`) takes the left-off items out, takes out every item an added item covers
  (body slot), and puts the added items first: `Dressing::Dress` and the preview leave off a
  piece whose slot an earlier one holds.
- **Commit** once, in `LeaveTarget` (`src/Plugin.cpp`: window close, target switch): write
  `EXCL` for the base and the layer (`ExcludedByTicks`); work out what the rows put on with it,
  as `Wear()` does, and set the adjustment from the ticks against that (`SetTicks`), or the
  Default's items; move the Player's Inventory items; dress; then record the actor's applicable
  situations as seen (`Situations.cpp` `g_lastSeen`), so the first poll after the close does not
  drop the adjustment.
- **While the window is open** the ticks reach the actor through the preview's inventory-only
  dressing (`src/OutfitPreview.cpp`), which writes nothing. A dressing in the window (Wardrobe
  Apply, Situations save, Update) keeps the ticks when the four values stay and resets them to
  what is worn otherwise.
- **Co-save**: one new record for the adjustment, added as `PCES` was (constants, `SaveX` at the
  end of `OnSave`, `ReadX`, `AttachX` after `ASGN`). `ASGN`, `EXCL`, `LAYR` keep their versions.

## Stages

| # | Content | Files | Check |
| --- | --- | --- | --- |
| 1 | Pure rules (done): `Adjustment`, `IsFor`, `SetTicks`, `Adjusted`, `ExcludedByTicks` | `src/OutfitRows.h`, `test/OutfitRowsTests.cpp` | unit tests; no behaviour change |
| 2 | Engine: the adjustment on the record, applied or erased in `Wear()`, the co-save record, `SetAdjustment` and its variant for an NPC without 3D | `src/Assignments.cpp/.h` | load a save, dress as before (no caller yet) |
| 3 | Dress page for a target with 3D: Apply and its popups (Update / Apply Only / over Nothing / loaded outfit / Apply changes) go, the Update button comes, ticks dress with Live Preview off, commit in `LeaveTarget` for an NPC, a member, the player and an NPC with no Default outfit | `src/CaptureWindow.cpp`, `src/CaptureWindowInternal.h`, `src/Plugin.cpp`, `src/OutfitPreview.cpp`, `src/Strings.h` | in game, the main session |
| 4 | Restore button on the OUTFIT heading | `src/CaptureWindow.cpp`, `src/Strings.h`, translations | in game |
| 5 | NPC without 3D and group target: `ApplyAway` replaced, the group's Apply gone, discard popup | `src/Plugin.cpp`, `src/CaptureWindow.cpp` | in game: the NPC's next load |
| 6 | Situation-row items removed: `PCES`, `GivePieces` on a situation, `PiecesRow`, `AutoApplyRow`; the Situations page's items line; the drop confirmation on the Default | `src/Assignments.cpp`, `src/OutfitRows.h`, `src/SituationPage.cpp`, `src/Plugin.cpp`, tests | load a 1.2.0 save with Default items |
| 7 | Unused strings and their translations, docs, README, the Nexus page | docs | `ctest` |

CLAUDE.md §2.1 is rewritten with the stage that changes the rule (3, 5, 6). Between stages 3 and
5 an NPC without 3D and a group keep the old Apply.

Group inheritance (an NPC's own rows override the group's per row) is separate work after
stage 7: members with own rows need a lifetime rule for the adjustment.

## Open

- How "dressed for the Default, every item unticked" is stored: an empty record is dropped at
  load today (`IsEmpty`).
- `ExcludedByTicks` against the stored `EXCL` at the commit reads "untick the helmet, then tick a
  hat" in one window session as a temporary change. Running it at each tick with its last result
  as `a_excluded` would keep the order of the ticks.
- A layer over their own clothes (`overOwn`): their clothes are ticked but not what the rows put
  on, so `SetTicks` would read them as added items unless the commit counts them as due.
- Wording: the Update button's tooltips for its greyed states, the Restore button.
- Order of the queued tick and untick tasks from `UntickSharingSlots` against the preview's
  list order.
