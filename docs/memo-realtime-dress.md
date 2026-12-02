# Real-time Dress page (plan)

Decided 2026-12-02. Stages 1 to 6 are on `feat/realtime-dress` (from `main`), merged at the end;
no release before the last stage. Every stage needs the
CLAUDE.md §1 approval (per file) before any edit and ends with a build and `ctest`. Function
names below are where the work starts; line numbers are left out because they move.
Player-facing wording is drafted and approved with the stage that adds it.

## Behaviour

The Dress page has no Apply: a tick dresses the actor.

- **A row keeps its outfit.** Every loaded item of the worn outfit and layer is listed under its
  heading, worn or not, carried or not (Plugin.cpp `UnwornOutfitGroup`), so an item left off
  (`EXCL` included) stays in view after the ticks go on and when the window opens again; while
  the player dresses from their inventory only, one they do not carry stays unlisted. Unticked
  items persist on the row it is worn for (`EXCL`, `OutfitRows::ExcludedByTicks`): a ticked item is worn; an unticked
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
  Default's items (`ASGN`, as 1.2.0). Every item unticked there is temporary: the Default's
  items are left off by the adjustment and stay on the row. The Situations
  page never shows `Items not in the Wardrobe`: a Default with them alone has its name as one
  that wears something and nothing under it. Dropping a base (Nothing too) on that Default row
  asks first (`The Default has items that are not a saved outfit.` / `Replace them with {0}?`,
  Yes / Cancel; `DropOrAsk`, `src/SituationPage.cpp`); a layer goes over them, unasked. They
  leave the Default only by that drop, the Wardrobe page's Apply or Restore Outfit.
- **Situation rows hold no items**: `Row::pieces` is on the Default only, and `PCES` is gone
  (never released, so no reader stays; a save that has the record loads without it).
- **Add from Wardrobe... / Add from Chest...**: the items ticked from them are added items. An
  outfit is assigned to a row only by the Wardrobe page's Apply, Create and Apply and the
  Situations page.
- **Player's Inventory items** move (or are copied, by the setting) as the ticks go on (the
  window leaves the Dress page for a tab, closes or turns to another target), and stay under
  Player's Inventory until then.
- **Live Preview off**: ticks still dress the model; the toggle keeps the camera and the game's
  halt only.
- **Targets**
  - NPC assigned by hand: as above.
  - Group member: every Dress page change is temporary (unticked outfit items too) and they stay
    a member.
  - Player: no adjustment is recorded (it dresses them once); unticked outfit items go to
    `EXCL`, the items they do not carry counting as ticked while they dress from their
    inventory only. With no outfit on the Default, as an NPC: the Default's items.
  - NPC whose 3D is not loaded: the ticks go on as for an NPC with 3D, read against the Default
    the window shows (`Assignments::WearTicksAway`): the unticked items of its outfit and layer
    to the Default's `EXCL`, the rest an adjustment made for that Default, which their next
    dressing wears if the Default is due with the same outfit and layer and drops otherwise.
    `AtDefaultOf` shows that adjustment. Nothing moves; Update and Reset work as on an NPC with 3D.
  - Group: ticks are ignored. The Dress page has no Apply; Exit or a switch with the ticks
    changed asks `Discard your changes?`. The Wardrobe page's Apply and Save to Wardrobe... give
    the group its Default.
- **Update button**, where Apply was: `Update` followed by the worn outfit's icon in its colour
  (`Theme::Button(label, icon)`; in Vanilla at 0.6 opacity while the label is grey).
  Pressed, it updates that outfit with the ticked items, the layer's left out, at once
  (`Library::Update`, no popup but Missing items; CLAUDE.md §2.1), then the ticks go on.
  Greyed without the icon while no library outfit is worn (`No outfit to update.`); greyed with
  the icon while nothing but the layer's items is ticked (`Select at least one item.`), an item
  no outfit may hold is ticked, or the ticks equal the outfit (`No changes to save.`). Tooltip:
  `Update {0} with the equipped items.`, `{0}` the outfit's icon and name in the emphasis
  colour; Japanese `{0}を現在の装備で更新する`. Not shown on a group target.
- **Reset** link at the right end of the OUTFIT heading (`Theme::ListHeadingLink`), where the
  ticks dress the actor and a library outfit is their base: the ticks become the listed items of
  the outfit and the layer as worn together (`LayeredOver`), so as they go on `EXCL` empties and
  the adjustment goes (a base item a ticked layer item covers keeps its `EXCL` state). Hidden
  when it would change nothing. Tooltip `Equips {0} as saved in the Wardrobe.` /
  `Items you added here are unequipped.`; Japanese `{0}をワードローブの保存内容で装備する` /
  `ここで追加したアイテムは外す`.

## Mechanism

- **Adjustment** (`OutfitRows::Adjustment`) on the actor's record: the four values it was made
  for (`IsFor`), the items added, the items of what the rows put on left off for now.
  `Wear()` (`src/Assignments.cpp`), once the armor list is put together and before
  `Dressing::Dress`, applies it when the four match what is due and erases it otherwise.
  Applying (`Adjusted`) takes the left-off items out, takes out every item an added item covers
  (body slot), and puts the added items first: `Dressing::Dress` and the preview leave off a
  piece whose slot an earlier one holds.
- **Commit** (`Assignments::WearTicks`, called with the preview ended): the window hands its
  ticks over as they change (`Request::onDressTicks`, `Plugin.cpp` `g_dressTicks`), and they go
  on as it leaves the Dress page for a tab (`Request::onDressCommit`), so the page opened writes
  to the rows and the library as that dressing left them, and in `LeaveTarget` (close, switch).
  The Player's Inventory items move first; then `EXCL` is written for the base and the layer
  (`ExcludedByTicks`), what the rows put on is worked out as `Wear()` does (`WornRowsArmor`;
  under a layer over their own clothes those clothes count, and unticking one of them is not
  kept), the adjustment is set from the ticks against that (`SetTicks`), and they are dressed
  (`Refresh`). The poll after the close finds them in what is due and leaves the adjustment on.
- **While the window is open** the ticks reach the actor through the preview's inventory-only
  dressing (`src/OutfitPreview.cpp`), which writes nothing; the preview stays on with Live
  Preview off, rebuilding an NPC's model while the game is halted. Any other dressing in the
  window drops the ticks not yet gone on (the Dress page follows what they wear); Update makes
  them go on after its write. Restore and a load drop them.
- **Co-save**: one new record for the adjustment, added as `PCES` was (constants, `SaveX` at the
  end of `OnSave`, `ReadX`, `AttachX` after `ASGN`). `ASGN`, `EXCL`, `LAYR` keep their versions.

## Stages

| # | Content | Files | Check |
| --- | --- | --- | --- |
| 1 | Pure rules (done): `Adjustment`, `IsFor`, `SetTicks`, `Adjusted`, `ExcludedByTicks` | `src/OutfitRows.h`, `test/OutfitRowsTests.cpp` | unit tests; no behaviour change |
| 2 | Engine (done): the adjustment on the record, applied or erased in `Wear()`, the co-save record, `SetAdjustment` and its variant for an NPC without 3D | `src/Assignments.cpp/.h` | load a save, dress as before (no caller yet) |
| 3 | Dress page for a target with 3D (done): no Apply and none of its popups, the Update button, ticks dress with Live Preview off, the commit for an NPC, a member, the player and an NPC with no Default outfit | `src/CaptureWindow.cpp/.h`, `src/CaptureWindowInternal.h`, `src/Plugin.cpp`, `src/OutfitPreview.cpp/.h`, `src/Assignments.cpp/.h`, `src/Strings.h`, translations | in game, the main session |
| 3d | The Create tab's Apply Now tick (done): Create and Apply's button gone, Create with the tick on is Create and Apply, Save to Wardrobe... of the old Apply popups included | `src/CaptureWindow.cpp`, `src/CaptureWindowInternal.h`, `src/Strings.h`, translations | in game |
| 4 | Reset on the OUTFIT heading (done), the worn outfit's and layer's unworn items listed | `src/CaptureWindow.cpp`, `src/Plugin.cpp`, `src/Strings.h`, translations, sarrai-common `Theme` | in game |
| 5a | NPC without 3D and group target (done): `WearTicksAway`, the group's Apply hidden, discard popup | `src/Assignments.cpp/.h`, `src/Plugin.cpp`, `src/CaptureWindow.cpp`, `src/Strings.h`, translations | in game: the NPC's next load |
| 5b | The Dress page's Apply removed (done), which no button called any more: its popups, `Request::onApply`, `LayerApply`, `ApplyAway`, `ApplyNothing`, `PiecesRow`, `AutoApplyRow`, `SetLayerExcludedOn` / `TakeOffLayerOn` and the rest, their strings | `src/CaptureWindow.cpp/.h`, `src/CaptureWindowInternal.h`, `src/Plugin.cpp`, `src/Assignments.cpp/.h`, `src/Strings.h`, translations | build; in game as 5a |
| 6 | Situation-row items removed (done): `PCES`, `GivePieces` on a situation; the Situations page's items line; the drop confirmation on the Default | `src/Assignments.cpp`, `src/OutfitRows.h`, `src/SituationPage.cpp`, `src/Plugin.cpp`, tests | load a 1.2.0 save with Default items |
| 7 | Unused strings and their translations, docs, README, the Nexus page | docs | `ctest` |

CLAUDE.md §2.1 is rewritten with the stage that changes the rule (3, 5a, 6).

Group inheritance (an NPC's own rows override the group's per row) is separate work after
stage 7: members with own rows need a lifetime rule for the adjustment.

## Open

- The Player's Inventory heading's help still names Apply (`kPlayerHelpMove`, `kPlayerHelpCopy`).
- Order of the queued tick and untick tasks from `UntickSharingSlots` against the preview's
  list order.
