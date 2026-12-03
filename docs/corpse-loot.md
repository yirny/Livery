# Items on corpses

A setting decides whether the items Livery gave an NPC stay on their corpse. On (the default)
is today's behavior (docs/design.md §2, Death): the locks go, the copies stay, lootable. Off
takes the copies back at death, so a corpse's loot is what it would be without Livery; it is
meant for NPC groups that dress hostile NPCs (docs/npc-groups.md §7), where every corpse would
otherwise yield an outfit.

Built on `feat/corpse-loot`, in-game check open (§5); the player's death is as with the
setting on. Its content is in docs/design.md (§2 Death and Items), docs/npc-groups.md (§1,
§6, §8) and the README's INI table; this file is removed once §5 is checked.

Written against `main` at `8c1755f`. The functions, arguments and files named here are that
commit's: find them again in the current code before building, and keep to §2's rules where
they differ.

## 1. Setting

- `[General] LeaveItemsOnCorpses`, default `1`. One setting for every NPC Livery dresses,
  assigned by hand or a group's member.
- A checkbox under Immersion on the settings page, saved to the INI as the others there are.
  Read once per death, in the death task; takes effect at the next death.

## 2. Behavior

Rules, whatever the code looks like:

- On: death is as today. The locks go, nothing is removed, their own pieces stay off.
- Off: death releases the NPC as the window's Restore does.
- Taken back: only the copies Livery added, by their instance keys, through the release that
  already takes them back. This is no new place that deletes items.
- Kept, and lootable as before: the NPC's own instances, and the instances the player gave
  them, whatever the setting says.
- Their own pieces Livery took off go back on, after the locks on their outfit copies are
  released. A slot whose own piece is gone stays empty.
- The actor is forgotten at death either way: no co-save change and no hook. Off waits for
  the `TESDeathEvent` with `dead` set, since the change of clothes showed during a kill move
  from the first; the record stays until then, and a corpse still recorded at its 3D load
  is released there.

At `8c1755f`: `Assignments::ReleaseDead` (`src/Assignments.cpp`) calls
`ReleaseActor(actor, false, false)`; Restore's release is `ReleaseActor(actor, true, true)`
(`removeCopies`, `putBack`), so off is that call. The copies Livery added are
`Dressing::Piece::added`, taken back by `Dressing::Release` with `removeCopies`; the player's
instances come from `Dressing::MoveFromPlayer` and are not `added`; `Dressing::PutBack` puts
their own pieces on.

## 3. Texts

Whole sentences in `LIVERY_STRINGS` (`src/Strings.h`), their Japanese lines in
`Livery_JAPANESE.txt` at the same place in the table's order, `Livery_ENGLISH.txt` rewritten
(`liveryTests "[.write-template]"`). The `Default: On` line is the settings page's own
(`SettingTooltip` with `Text::kSetOn`), not part of the tooltip's text.

Label:

```
Leave items on corpses
死体にアイテムを残す
```

Tooltip:

```
Items Livery gave an NPC remain on their corpse and can be looted.
Items you gave them yourself always stay.

Off: Livery takes back its items when the NPC dies and restores their original outfit.
```

```
Livery が NPC に与えたアイテムは死体に残り、回収できます。
自分で渡したアイテムは設定にかかわらず残ります。

オフ: NPC が死亡すると、Livery が与えたアイテムを回収し、NPC を元の衣装に戻します。
```

## 4. Files

As at `8c1755f`:

- `src/Assignments.cpp`: `ReleaseDead` and its comment; `ReleaseActor`'s comment (a corpse
  can get its pieces back).
- `src/Settings.h`, `src/Settings.cpp`: the INI key, its load and log line, the checkbox.
- `src/Strings.h` and the two translation files.
- docs/design.md, `README.md`, `docs/nexus-bbcode.bbcode`.
- docs/npc-groups.md: §1's "what a corpse's loot becomes" leaves the list of what the first
  version lacks and points to this setting; §8's `HostileGroups` tooltip names it.

## 5. To check in game

With the setting off, on an NPC wearing copies Livery added:

- Kill them: the log's `Released ..., who died` line, the copies gone from the corpse's loot,
  their own clothes worn by the corpse and in its loot.
- Whether the unequip, the removal and the equip take on a dying actor from the task queued at
  the first `TESDeathEvent`, and the corpse's 3D shows it.
- A kill move: whether the change of clothes shows during it. If it does, the release waits for
  the event with `dead` true, which changes the death sink (high impact).
- An item the player gave them stays on the corpse.
- With the setting on: unchanged from today.

Open, for NPC groups: a member with a dynamic reference has no record after a load
(docs/npc-groups.md §6), so their death releases nothing and the setting cannot reach their
copies.
