# Corpse loot

A setting decides which outfit stays on the corpse of an NPC Livery dresses, so that a looted
NPC does not hold two outfits: Livery's copies and their own clothes Livery took off. It matters
most for NPC groups that dress hostile NPCs (docs/npc-groups.md §7), whose corpses are looted
often.

## 1. Setting

- `[General] CorpseLoot = Both | Livery | Original`, default `Livery`. One setting for every
  NPC Livery dresses, assigned by hand or a group's member. Read once per death event, in the
  death task (`Settings::CorpseLootMode`).
- A dropdown, last in Immersion on the settings page, `Corpse loot`.
- The player's death is as with `Both`.

## 2. Behavior

`Assignments::ReleaseDead`, from the `TESDeathEvent` task (and from `PutPiecesBackOn` for a corpse
still recorded at its 3D load):

| Mode       | Livery's copies | Their own pieces Livery took off (`takenOff`)            |
| ---------- | --------------- | -------------------------------------------------------- |
| `Both`     | stay, unlocked  | stay in the inventory                                     |
| `Livery`   | stay, unlocked  | removed, but the exceptions below                         |
| `Original` | taken back      | put back on (Unassign's release, `ReleaseActor(true, true)`) |

- `Both` and `Livery` release at the first event (`dead` false); `Original` waits for the one
  with `dead` set, so the change of clothes does not show during a kill move.
- `Livery` removes with `Dressing::RemoveOwnCopies`, after the release (the locks are off), by
  each piece's `ExtraUniqueID` key, read again after each removal. It keeps:
  - everything of a unique NPC (`TESActorBaseData::IsUnique` on `GetActorBase()`; no base keeps
    everything too);
  - a copy they still wear (their own clothes beneath a layer, docs/design.md §7);
  - an enchanted copy (the armor's `formEnchanting` or the instance's `ExtraEnchantment`);
  - a quest item (`ExtraDataList::HasQuestObjectAlias`);
  - armor a CorpseLoot file lists (§3).
- Only `takenOff` is reached: an own instance Livery never took off, or one an item the player
  gave them through Livery became, stays, and so do their spare outfit copies Livery only
  locked (`lockedCopies`), so a corpse can still hold one of those. An item the player gave them otherwise (a trade) and
  wore before Livery dressed them is in `takenOff` like their own clothes.
- A group's member with a dynamic reference has no record after a load (docs/npc-groups.md §6):
  nothing is removed, and the corpse holds both outfits.
- No co-save change and no hook.

## 3. Exceptions files

`Data/SKSE/Plugins/Livery/CorpseLoot/*.json`, every file read once at `kDataLoaded`, in name
order, never written (`CorpseLootList`). Livery ships `Livery.json`; a player or another mod
adds files beside it, so an update never overwrites them.

```json
{ "items": [ { "plugin": "Skyrim.esm", "formId": "0x05A9E3", "name": "Execution Hood" } ] }
```

- An item is `PieceFile::ParsePiece`'s piece; `name` is for people only. An entry that is not
  one is skipped and counted; a file that is not JSON or has no `items` array is left out. Both
  are logged, and the total: `Loaded N corpse loot exception(s) from M file(s) in CorpseLoot`.
- An item whose plugin or form is not loaded is skipped.
- `Livery.json` lists the vanilla and DLC armor that is unenchanted, no quest item, has no other
  source (no recipe, no leveled list, nothing placed or in a container) and is worn only by
  NPCs who are not unique, not essential and do not respawn: the Execution Hood (the Dark
  Brotherhood's three captives). Armor worn also by respawning NPCs (guards, bandits, Thalmor)
  is left out on purpose.

## 4. Texts

The label, the three options (`Both outfits`, `Livery outfit only`, `Original outfit only`) and
the tooltip (`kSetCorpseLoot*` in `src/Strings.h`); the tooltip names the second and third
options as `{0}` and `{1}`. The `Default:` line is the settings page's own.
