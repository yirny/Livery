# Dress page: no tick wears nothing for now (planned)

Decided 2026-12-06 to come after 1.3.0. Today no tick writes nothing (docs/realtime-dress.md):
the actor wears again what they wore. The aim is the earlier spec: no tick over an outfit or
over Nothing is a temporary state of wearing nothing, as Nothing wears (everything else off, a
layer's items aside), until a dressing of another (worn row, outfit, layer row, layer) or the
Wardrobe page's Apply ends it. Own clothes still come back only by Restore Outfit.

What it needs:

- A recorded "dressed with no piece" state: today `IsDressed` is pieces or Nothing, so an
  adjustment that leaves nothing reads as their own clothes (`ChoicesOf().dressed` false), the
  Dress page lists their own clothes and not the outfit, and `Dressing::Dress` with no piece
  keeps what they wear (`Others::kTakeOff`). The state must reach every reader of
  `WearsNothing` / `IsDressed` in `src/Assignments.cpp` (`OthersOf`, `IsEmpty`, `SyncManaged`'s
  `g_dressed`, `LockNewOutfitCopies`, `ReturnIfPiecesGone`, `GainedPicks`, `PickAnother`,
  `WearFor`, `DressMember`, `ForgetOutfit`, `ForgetSituation`, `ChoicesOf`, `AtDefaultOf`, the
  HUD lines of `Change` and `Refresh`) and the window (`WornLibraryOutfit`, `WornBaseOf`).
- `Wear` takes everything off (`Others::kTakeOffAll`) when the adjustment leaves nothing, and
  `WithAdjustment` keeps such an adjustment instead of erasing it.
- `WearTicks`: no tick sets an adjustment that leaves every item of what the rows put on off;
  the ticks over it go to the adjustment path, never to the Default's items (the base stays
  on its row: `DefaultHoldsBase`).
- Co-save: `ADJS` already holds such an adjustment; whether a load needs more than it is open.
- In-game checks: the window open and closed, a reload, a situation change ending it, a group's
  member, the player, an NPC whose 3D is not loaded.
