# Memo: SPID and NPC groups

Temporary. Findings of a read of the code and docs at `8c1755f` (2026-11-30, on the Mac: no
build, no game). Check each against the current `main`, fold what still holds into
`docs/npc-groups.md` and `docs/design.md` (§5 below), then delete this file.

SPID's source is not in this repo: what SPID does is taken from Livery's comments and
`docs/design.md`, not read from SPID.

## 1. State

- NPC groups are not built: `docs/npc-groups.md` only, no `GroupRules` / `GroupStore` in `src/`.
  `Settings::NpcGroup` is the hotkey's access per kind of NPC, another thing.
- `docs/npc-groups.md` does not mention SPID.
- A member is an ordinary assignment (`docs/npc-groups.md` §6), so what holds between an
  assignment and SPID holds for a member.

## 2. What the code does today (any assigned NPC)

- **The distributed outfit is not put on.** `OwnOutfitGuard`'s thunk (`AddWornOutfit::thunk`)
  leaves out the outfit call at the start of `UpdateWornGear` for an NPC Livery has pieces on
  (`Assignments::IsDressedNpc`) and for the previewed NPC. SPID replaces that call at
  `kPostLoad`; Livery's hook goes in at `kDataLoaded` and wraps it, so the call left out is
  SPID's. An NPC with no pieces (not assigned, or on a row in their own clothes) gets SPID's
  call as before. Checked in game: runtime 1.6.1170, SPID 7.3.3, one follower
  (`docs/design.md` §6).
- **Distributed items come off and are locked unworn.** `Dressing` takes off a worn copy with
  any `ExtraOutfitItem` (the NPC's own outfit or a distributed one) and
  `Dressing::LockOutfitCopies` locks the outfit copies. Under a layer over their own clothes
  Livery puts the outfit items on itself. A release unlocks them; nothing is removed.
- **The trade-menu filter depends on hook order.** `TradeFilter::Install` runs in
  `SKSEPluginLoad`. `Assignments::MarkAddedCopies` marks Livery's copies with the id of
  `base->defaultOutfit` as read inside Livery's thunk. SPID swaps `defaultOutfit` around the
  same call (`docs/design.md` §3). With SPID's hook outside Livery's, Livery reads the swapped
  id and its copies are hidden; the other way round, on an NPC with a distributed outfit, the
  copies carry the old id and may be listed. When SPID hooks these sites is not sourced here,
  and the menu of such an NPC is not checked in game.
- Skyrim VR and AE before 1.6.640 have no own-outfit guard: a distributed item can take a
  locked piece off until the next trade or 3D load.

## 3. What groups add (from the design, nothing built)

- **Reach.** A group with an outfit in a row replaces the distributed outfit on every NPC that
  fits, not on a few assigned by hand. A mod that distributes armor to bandits or guards and a
  group for them meet on the same NPCs, and the group wins on the rows it holds.
- A row with no outfit leaves the member in their own clothes, the distributed outfit
  included; a layer over their own clothes goes over it.
- A member released (group removed, feature off, no longer fits) wears the distributed outfit
  again.
- **Not specified: `defaultPieces`.** A group whose Default holds no outfit records what the
  member wore when they fitted (`Assignments`, `defaultPieces`, armor FormIDs). Whether that is
  the clothing before or after SPID's distribution depends on which runs first at a 3D load.
- **Not specified: distributed factions.** A Faction condition is read once per 3D load. A
  faction SPID distributes holds only when the distribution came first; otherwise the NPC
  fits at their next 3D load.
- With the lifetime of `docs/npc-groups.md` §6 as "released at unload", a member goes from the
  distributed outfit to the group's at every 3D load.
- A dynamic member has no record and is met as someone new after each load, so the
  `defaultPieces` question comes up at every load for them.

## 4. For the player (source for a README or Nexus FAQ line, wording not settled)

| Case                                              | Result                                                         |
| ------------------------------------------------- | -------------------------------------------------------------- |
| An NPC Livery does not dress                      | Wears what the SPID mod gave them.                             |
| An NPC in a Livery outfit                         | Wears Livery's only; the distributed items stay in inventory.  |
| Cell change, load, fast travel, better armor given | Stays in Livery's outfit.                                      |
| A situation that returns them to their own clothes | Wears the distributed outfit for that time.                    |
| A layer over their own clothes                    | The layer over the distributed outfit.                         |
| Restore Outfit, Release everyone                  | Back in the distributed outfit; nothing of Livery's is left.   |

## 5. Proposed doc changes

`docs/npc-groups.md`:

- A section on distributed outfits (SPID) holding §3 above, placed before Implementation
  order; the `§11` references follow the renumbering.
- "To check while building step 4" gains:
  - the trade menu of a member with a distributed outfit lists none of Livery's copies;
  - whether `defaultPieces` holds the clothing before or after SPID's distribution;
  - whether an NPC fits by a faction SPID distributed at the 3D load that follows it.

`docs/design.md` §3: one sentence on the hook order of the trade-menu filter (§2 above, third
item), with its unchecked state.
