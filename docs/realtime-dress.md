# Real-time Dress page

The Dress page's ticks dress the actor; this is the spec of what they change and how. Other
docs point here for the Dress page's dressing.

## Behaviour

The Dress page has no Apply: a tick dresses the actor.

- **When the ticks go on.** The preview shows them at once; they go on for real only as the
  window closes (Escape), turns to another target, or with a save that dresses the target:
  Create and Wear, Update with Wear Now, an Update (the Dress page's, or the Save page's
  Update Existing Outfit) of the outfit they wear now as the base or the layer, the Edit page's
  Done on that outfit (docs/wardrobe-edit.md §4: the armor the session added ticked, the armor it
  removed unticked). Leaving the Dress page for a tab keeps them as they are. Until then they can
  be changed back.
  - A save that dresses nobody (Create, or Update of an outfit they do not wear, with Wear
    Now off) puts the ticks back to what they wear once it took.
  - Any other act that changes what they wear now drops them, and the Dress page follows what
    they wear: the Wardrobe page's Wear Now (it gives the row in effect), the save of its ticks
    for the outfit they wear, a Situations page save that changes what they wear, Restore
    Outfit. A Situations page save that leaves what they wear as it was (the rows and outfits of
    the base and the layer and the armor Livery has on them, as the window shows them;
    `ShownWear`: a row they do not wear now), a rename, or a Wear Now after which they wear
    neither the outfit nor its row keeps them (`ApplyOutfits`).
  - A Take or Store of the Wardrobe page's storage popups, a Retrieve, or the Edit page's Done
    on an outfit they do not wear, that moved an item keeps them (docs/wardrobe-storage.md §6,
    `OutfitList::keepTicks`): the Dress page follows
    what they wear and carry now, each tick that differs from what they wore staying on the
    item with its values, wherever it went.
  - Escape or a switch, from any page, while the ticks would move the player's items
    (Player's Inventory) to an NPC who is not their follower now (`Request::follower`, the
    teammate flag at Open) asks first on the Dress page (`kGivePopup`, `LeaveGifts`): `Give items
    to X?`, the items, that X may not give them back, and, when a save would keep them in the
    Wardrobe (`Piece::storage`), `Save the outfit to keep them in the Wardrobe instead.`. Give
    goes on; Discard Changes goes on with none of the ticks (handed over as shown last first);
    Back and Escape stay, the ticks kept. A save that would hand them over for good (one the
    Wardrobe keeps out: Inventory only, a group's member) says so on its page instead
    (`DrawGiveNote`: the Save page, the Dress page's Update popup).
  - A close the window did not ask for drops them, so nobody is dressed in them: a fight or a
    death (`WatchForCombat`), the game closing the menu (Overlay `close`), a load.

- **A row keeps its outfit.** Every loaded item of the worn outfit and layer is listed under its
  heading, worn or not, carried or not (Plugin.cpp `UnwornOutfitGroup`), so an item left off
  (`EXCL` included) stays in view after the ticks go on and when the window opens again; while
  the player gets no copies (`Request::carriedOnly`), one they do not carry stays unlisted, and
  the ticks count it as ticked (`Assignments::WithNotCarried`: not carrying it leaves nothing
  off for good), unless a dressing borrows a stored item for it (`Storage::HoldsFor`,
  `BorrowsOutfitPiece` in `Plugin.cpp`; docs/wardrobe-storage.md §6.1): that one is listed and
  ticked as one they carry. Unticked
  items persist on the row it is worn for (`EXCL`, `OutfitRows::ExcludedByTicks`): a ticked item is worn; an unticked
  one that no ticked item outside the outfit covers (body slot) is left off; an unticked one
  such an item covers keeps the state it had. An outfit with every item unticked writes nothing
  (the last non-empty state stays), so the next evaluation wears the outfit again.
- **A shield Livery keeps off is not unticked by the user.** While their situation's `Unequip
  weapons`, or Nothing, keeps a shield among the pieces off (docs/design.md §7 Switching,
  `Assignments::ShieldsKeptOff`), the Dress page lists it unticked (`Piece::keptOff`). As the
  ticks go on it counts as ticked unless a ticked item has its slot (`OutfitRows::WithKeptOff`
  in `WearTicks`), so no row leaves it off (`EXCL`), the adjustment does not either, and the
  dressing leaves it off; ticked by hand it goes on. The Update button counts it among the
  outfit's items the same way (`BaseTicks`), so it is neither `Removed` nor the only change, and
  so does the Save page's Update Existing for the outfit or the layer they wear (`PiecesToWrite`),
  whose list shows the shield only when it was ticked by hand. While it is kept off it leaves its
  outfit or its row only on the Wardrobe page or the Edit page. A group's member's Wardrobe ticks
  are read as they are (`WearMemberTicks`).
- **Items outside the outfit are a temporary adjustment**, and so is every change `EXCL` does
  not take. The adjustment lives while (worn row, worn outfit, layer row, layer) stay the same:
  a dressing with the same four puts it on again (a Situations page save, `Library::Update`), a
  dressing with another four drops it (a situation change, a reroll), and so does an Apply that
  gives one of its rows an outfit (the Wardrobe page's Wear Now, Create and Wear; `Assignments::Change`),
  so they wear the outfit as the Wardrobe page shows it. An added item the player takes from
  them in a trade or pickpocket menu, with no other copy left, leaves it
  (`Assignments::ForgetTaken`, design.md §2 Keeping the outfit on).
- **Layer**: its unticked items persist by the same rule, the base's ticked items being outside
  it, and the base's by the layer's. A base item a layer item hid is left off once that layer
  item is unticked. Every item unticked is temporary, as for the base; a layer leaves a row only
  on the Situations page.
- **No tick at all wears nothing for now**, for anyone, the player and one Livery has not
  dressed before too. It is an adjustment with none ticked (`Adjustment::allOff`) for what they
  wear: Livery keeps every item off them, as under Nothing, and writes no row, no `EXCL` and no
  Default's item. It stays through a save and load and ends as every adjustment does: a dressing
  of anything else, or a Wear Now on its row. Items ticked again (`Equip All`) replace it. Own
  clothes come back only by Restore Outfit; Nothing goes on a row only when set by hand. For an
  NPC whose 3D is not loaded it is for the Default the window shows and goes on when they are
  next dressed (`WearTicksAway`).
- **An adjustment with items ticked never leaves them bare**: one that would leave nothing of
  what the rows put on is erased as it goes on (`WithAdjustment`; `AtDefaultOf` does not show
  it). When every ticked item stayed with the player, nothing is written and they wear again what
  they wore, their last adjustment included.
- **An NPC with no outfit on the Default** (no base on its list, dressed for the Default): the
  ticks persist as the Default's items (`ASGN`, as 1.2.0). A base on the Default's list, even
  one that put nothing on, is never replaced by them: the ticks are then an adjustment. A
  Default's item unticked there is temporary: the adjustment leaves it off and it stays on the
  row. The Situations
  page never shows `Items not in the Wardrobe`: a Default with them alone has its name as one
  that wears something and nothing under it. Dropping a base (Nothing too) on that Default row
  asks first (`The Default has items that are not a saved outfit.` / `Replace them with {0}?`,
  Yes / Cancel; `DropOrAsk`, `src/SituationPage.cpp`); a layer goes over them, unasked. They
  leave the Default only by that drop, the Wardrobe page's Wear Now or Restore Outfit, or one by
  one as the player takes them in a trade or pickpocket menu with no other copy left
  (`Assignments::ForgetTaken`).
- **Situation rows hold no items**: `Row::pieces` is on the Default only, and `PCES` is gone
  (never released, so no reader stays; a save that has the record loads without it).
- **Add from Wardrobe... / Add from Collection...**: the items ticked from them are added items. An
  outfit is assigned to a row only by the Wardrobe page's Wear Now, Create and Wear (on a group Apply, Create and Apply) and the
  Situations page.
- **Player's Inventory items** move (or are copied, by the setting) as the ticks go on (the
  window closes or turns to another target, or a save dresses the target), and stay under
  Player's Inventory until then. Their heading's help says so (`kPlayerHelpMove`).
- **Real items**: an armor's items that differ (player enchantment, name, tempering, favorite,
  on loan) each have a row; a tick names that item, which moves, is lent from the Wardrobe or
  goes on as it is as the ticks go on, and for an outfit's piece may become the row's own item
  (docs/wardrobe-storage.md §8.3).
- **Live Preview off**: ticks still dress the model; the toggle keeps the camera and the game's
  halt only.
- **Targets**
  - NPC assigned by hand: as above.
  - Group member: every Dress page change is temporary (unticked outfit items too) and they stay
    a member.
  - Player: no adjustment is recorded (it dresses them once) but one with no tick; unticked outfit items go to
    `EXCL`, the items they do not carry counting as ticked while they dress from their
    inventory only. With no outfit on the Default, as an NPC: the Default's items.
  - NPC whose 3D is not loaded: the ticks are read against the Default the window shows
    (`Assignments::WearTicksAway`; docs/target-switching.md §7): the unticked items of its outfit
    and layer go to the Default's `EXCL`, the rest to an adjustment made for that Default, which
    their next dressing wears if the Default is due with the same outfit and layer and drops
    otherwise. `AtDefaultOf` shows that adjustment. Nothing moves; Update and Equip All work as on
    an NPC with 3D.
  - Group: the ticks dress nobody. The unticked items of the outfit and the layer the preview
    shows go to the group's rows (docs/target-switching.md §7); a close or a switch with the other
    ticks changed asks first (docs/ui-redesign.md §1).
- **Update button**: `Update` followed by the worn outfit's icon in its colour
  (`Theme::Button(label, icon)`; in Vanilla at 0.6 opacity while the label is grey).
  Pressed, it asks `Update {0}?` (`{0}` the outfit's icon in its colour and its name in the
  emphasis colour), over `Removed`, its loaded items not ticked, and `Added`, the ticks less
  the layer's it does not hold, each item after its icon, by the name the player gave it
  (`Removed`: the item the outfit designates; `Added`: the one ticked); Update / Cancel (Escape). Update
  writes the outfit so (`Library::Update`, the Missing items popup first when it holds items
  not loaded; CLAUDE.md §2.1), then the ticks go on.
  Greyed without the icon while no library outfit is worn (`No outfit to update.`); greyed with
  the icon while nothing but the layer's items is ticked (`Select at least one item.`), an item
  no outfit may hold is ticked, or the ticks equal the outfit (`No changes to save.`), none of
  them on a player-enchanted item the outfit does not designate; with one it is offered, and
  skips `Update {0}?` for the Update Outfit popup (after Missing items; `StartUpdateWorn`,
  docs/wardrobe-storage.md §4.1). Tooltip:
  `Update {0} with the equipped items.`, `{0}` the outfit's icon and name in the emphasis
  colour. On a group target it updates the outfit the
  preview on the actor in view wears, and nobody is dressed (docs/target-switching.md §7).
- **Equip All** link at the right end of the OUTFIT heading (`Theme::ListHeadingLink`), where the
  ticks dress the actor and a library outfit is their base: the ticks become the listed items of
  the outfit and the layer as worn together (`LayeredOver`), so as they go on `EXCL` empties and
  the adjustment goes (a base item a ticked layer item covers keeps its `EXCL` state). Hidden
  when it would change nothing.

## Mechanism

- **Adjustment** (`OutfitRows::Adjustment`) on the actor's record: the four values it was made
  for (`IsFor`), the items added, the items of what the rows put on left off for now, and
  whether none was ticked (`allOff`; `UndressedForNow` while it is on them).
  `Wear()` (`src/Assignments.cpp`), once the armor list is put together and before
  `Dressing::Dress`, applies it when the four match what is due and erases it otherwise, or
  when it would leave nothing of a list that is not empty, unless none was ticked (`allOff`),
  which takes everything off (`Others::kTakeOffAll`).
  Applying (`Adjusted`) takes the left-off items out, takes out every item an added item covers
  (body slot), and puts the added items first: `Dressing::Dress` and the preview leave off a
  piece whose slot an earlier one holds.
- **Commit** (`Assignments::WearTicks`, called with the preview ended): the window hands its
  ticks over as they change (`Request::onDressTicks`, `Plugin.cpp` `g_dressTicks`), and they go
  on in `LeaveTarget` (close, switch) and in the save that dresses the target (`Request::onSave`
  after the library write, before the save's own dressing: Create and Wear's `Change`, or the
  updated outfit going on; `onUpdateWorn`). A refused or failed write leaves them as they are.
  The Player's Inventory items move first (once: Create and Wear moves only those not among
  the ticks), each the real item ticked (`DressTicks::items`); then `EXCL` is written for the
  base and the layer (`ExcludedByTicks`; the items ticked designate nothing,
  docs/wardrobe-storage.md §8.3), what the rows put on is worked out as `Wear()` does (`RowsArmor`;
  under a layer over their own clothes those clothes count, and unticking one of them is not
  kept), the adjustment is set from the ticks against that (`SetTicks`), and they are dressed
  (`Refresh`), the real items ticked first. The adjustment is for what they wear (`WornDue`), so
  when another situation is due by then the dressing erases it and wears that situation's outfit
  as it is. Only when the base or the layer they wear has left the library since (another save's
  co-save, a file removed; `WearsGoneOutfit`) is it for what that dressing wears instead
  (`DueFor`, the rows as `LiveRows` sees them, its picks given to `Refresh`), and the ticks go on
  over that. The items they keep stay on through a dressing of what they wear already
  (docs/design.md §2). With no tick only the adjustment is set (`allOff`), and `Refresh` takes
  everything off them.
  The poll after the close finds them in what is due and leaves the adjustment on.
- **While the window is open** the ticks reach the actor through the preview's inventory-only
  dressing (`src/OutfitPreview.cpp`), which writes nothing; the preview stays on with Live
  Preview off, rebuilding an NPC's model while the game is halted. Another page shows its own
  preview over them, and the Dress page shows them again. Any other dressing in the window that
  changes what they wear drops the ticks not yet gone on (`DressCaptured`; the Dress page
  follows what they wear); a save that dresses the target makes them go on after its write.
  The window puts them back itself after a save that dresses nobody (`State::ticksBackAfterSave`).
- **Co-save**: the adjustment has a record of its own, `ADJS` (design.md §5), attached after
  `ASGN`. `ASGN`, `EXCL`, `LAYR` keep their versions.

## Open

- Order of the queued tick and untick tasks from `UntickSharingSlots` against the preview's
  list order.
