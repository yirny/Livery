# Artifact replicas

Not built. Written 2026-12-17 on the Mac (no MSVC, no game) as the handoff to the Windows PC:
§3's checks come first, and they decide between §2 and §5. Once built, the content moves into
docs/design.md, the README and the Nexus page, and this file is removed.

## 1. Problem

Dressing adds a copy of a piece's base form when the actor has none (docs/design.md §2 step
2). A player enchantment lives on the instance (`ExtraEnchantment`), so such a copy is plain.
An artifact's enchantment lives on the base record (`TESEnchantableForm::formEnchanting`), so
the copy is the artifact itself: with Ebony Mail in an outfit, the player and every follower
wear a working Ebony Mail at once, and the copies are lootable from corpses
(docs/corpse-loot.md). That breaks both immersion and balance for an item the game presents as
the only one in the world.

## 2. Decisions

- A setting, "do not hand out copies of artifacts". On, an artifact is treated as a
  player-enchanted item is: only the real instance has the effect, and everyone else gets a
  replica. A piece is never left off for this; an outfit with Ebony Mail must not leave anyone
  naked.
- What counts as an artifact is a hand-written list in Livery: the items a player takes to be
  the only one in the world. Skyrim and its DLC only. Not derived from record data (enchanted
  and without a template, a keyword), and not taken from another mod. Armor added by mods is
  out of scope for now.
- Built on the wardrobe storage (docs/memo-storage-actual-items.md): the real artifact is a
  stored actual item, handed to one wearer at a time.
- The replica is a copy of the artifact's own base form whose enchantment is overridden on the
  instance: an `ExtraEnchantment` holding an enchantment without effect, made through the
  engine's player-enchanting path (`RE::BGSCreatedObjectManager::AddArmorEnchantment`,
  `lib/commonlibsse-ng/include/RE/B/BGSCreatedObjectManager.h`). The replica keeps the
  artifact's name; no display name is set.
- Why this replica: same model, armor rating and keywords as the artifact; "a piece is its
  base form" still holds, so Replenish, Upgrade, the trade filter and release need no second
  form to track; the save holds only what a player-enchanted item holds (design.md §1 goal 3);
  no ESP; one method for every artifact.
- Copies of ordinary enchanted armor (leveled loot such as an Ebony Armor of Peerless Health)
  stay as they are.

Rejected for the replica: an armor form created at run time (FormID `0xFF......`). Nothing
found says the engine saves a plugin-created ARMO, and an inventory entry naming a form that
is gone after a load is the kind of save damage goal 3 forbids.

## 3. Checks on the Windows PC

A verification build on a branch from `main`: a temporary action (a key or a button, removed
after) that, on the game thread, makes the enchantment once, adds one Ebony Mail
(`Skyrim.esm` `0x052794`) to the player with `AddObjectToContainer`, and puts the
`ExtraEnchantment` on that instance. Hooks, the co-save and the library stay untouched. All
three checks are unverified assumptions today.

1. The enchantment can be made. `AddArmorEnchantment` with an empty effect array, and if that
   returns null or misbehaves, with one effect of magnitude 0. Pass: a non-null
   `EnchantmentItem`, no crash, and the instance survives save, quit and load.
2. The instance enchantment replaces the base one instead of adding to it. Wear the replica:
   the poison cloak does not appear near enemies, Muffle is not active, and Active Effects
   lists nothing from the armor. Then wear a real Ebony Mail to see both come back. Fail: any
   base effect still applies with the replica on.
3. What the item card and the enchanting table show for the replica: note the card's text, and
   whether the table lets the player disenchant it and what is learned.

Report the three results in the session that continues this; if 1 or 2 fails, go to §5.

## 4. Open design, once §3 passes

- Telling a replica from the real one. Dressing ranks an enchanted copy first (design.md §2
  step 1, `RankOf` in `src/Dressing.cpp` and `src/Plugin.cpp`), and a replica carries an `ExtraEnchantment`, so it
  must be recognised (by its enchantment form or its instance key) and ranked below the real
  artifact, and marked as a replica in the window instead of as enchanted.
- Artifacts whose effect does not come from the enchantment (a script on the base record, a
  perk, a quest). The override does not stop those. Go through the list in the game's data and
  decide per item.
- Whether the replica's enchantment is one shared form or one per replica, and what the engine
  does with it when the last replica is removed (`DestroyEnchantment`).
- A replica reaching the player (corpse loot, release everything) and the enchanting table.
- The list itself.
- Copies already handed out when the setting is turned on: when they are taken back.
- The setting's default.
- Armor from mods.

## 5. Fallback, if §3 fails

A hand-written table of substitutes, each chosen by lore and stats rather than by look: Ebony
Mail → Ebony Armor, Savior's Hide → Leather Armor. Ebony Mail's model differs slightly from
Ebony Armor's, so a substitute is never a look-alike. With Complete Crafting Overhaul
Remastered loaded, its replica is the substitute where it has one (§6). Cost: a piece and what
is worn are then two forms, which everything that matches a piece by base form (Replenish,
Upgrade, `GapsOf`, the trade filter, release) has to learn.

## 6. Complete Crafting Overhaul Remastered 2.6.4

Read from `complete crafting overhaul_remastered.esp` (Nexus SSE 28608, file dated
2026-06-24). The LE mod is "Remade"; both are CCOR.

- 33 ARMO records named `*Replica*_CCO`. None has an enchantment (no EITM) or a template (no
  TNAM); each uses vanilla armor addons, except the gilded and silvered Ebony Mail variants,
  which use CCOR's own. Each has a name of its own ("Ebony Heavy Mail", "Armor of the Hunt"),
  not the artifact's. Not checked: that the addon is the artifact's own (no `Skyrim.esm` on
  the Mac).
- Crafting them is behind the MCM option global `CCO_OptionArtifactReplicas`; the records
  exist either way.
- No form list of artifacts: none of the 75 FLST names holds "artifact" or "unique". The link
  from a replica to its artifact is only a "has the item" condition on some recipes, so a
  table has to be written by hand either way.
- Coverage is narrow. Has a replica: Ebony Mail, Savior's Hide, Masque of Clavicus Vile,
  Spellbreaker, Auriel's Shield, Dawnguard Rune Shield, Shield of Ysgramor, Helm of Yngol,
  Jagged Crown, Vampire Royal Armor, Ring of Namira, Ring of Hircine, Necromancer Amulet,
  Amulet of Articulation, Amulet of Bats, Amulet of the Gargoyle, Ring of the Beast, Ring of
  the Erudite, and one amulet whose recipe asks for `Skyrim.esm` `0x0C8913`. None for the
  dragon priest masks, Nightingale, Archmage's Robes, Deathbrand, Ahzidal's, Miraak's, the
  Aetherial Crown and Shield.
- The nine `JewelryCharm*Replica_CCO` amulets of the Divines belong to another option
  (`CCO_OptionUnenchantedVersions`) and are not artifact replicas.
- It also has replica weapons (`Replica*_CCO`, 18 WEAP); Livery dresses armor only.

Local FormIDs in the ESP (a full plugin, not ESL; they may move in another version), by
EditorID. The artifact's id is given where a recipe condition names it.

| Replica (EditorID)                     | Local FormID | Name                    | Artifact named by a recipe |
| -------------------------------------- | ------------ | ----------------------- | -------------------------- |
| `DA02ArmorHeavyReplica_CCO`            | `0x08C410`   | Ebony Heavy Mail        | `Skyrim.esm` `0x052794`    |
| `DA02ArmorLightReplica_CCO`            | `0x08C411`   | Ebony Light Mail        | `Skyrim.esm` `0x052794`    |
| `DA05SaviorsHideReplica_CCO`           | `0x0CE1D8`   | Armor of the Hunt       |                            |
| `ClavicusVileMaskReplica_CCO`          | `0x0CE1C1`   | Ebony Masque            | `Skyrim.esm` `0x0D2846`    |
| `DA13SpellbreakerReplica_CCO`          | `0x0C90AD`   | Arcane Dwarven Shield   | `Skyrim.esm` `0x045F96`    |
| `DLC1ArmorAurielsShieldReplica_CCO`    | `0x07D0C9`   | Ancient Elven Shield    | `Dawnguard.esm` `0x00284D` |
| `DLC1DawnguardRuneShieldReplica_CCO`   | `0x077FB1`   | Dawnguard Ebony Shield  | `Dawnguard.esm` `0x011BAF` |
| `ArmorShieldofYsgramorReplica_CCO`     | `0x0CE1D4`   | Ancient Nordic Ebony Shield | `Skyrim.esm` `0x0E41D8` |
| `ArmorNordHeroHelmetYngolReplica_CCO`  | `0x0C3FA7`   | Nord Hero Helm          |                            |
| `ArmorBoneCrownReplica_CCO`            | `0x091527`   | Dragonbone Crown        |                            |
| `DLC1ArmorVampireArmorRoyalRedReplica_CCO` | `0x0821CB` | Vampire Royal Armor     |                            |
| `DA11RingofNamiraReplica_CCO`          | `0x08C403`   | Ring of Feasts          | `Skyrim.esm` `0x02C37B`    |
| `DA05HircinesRingReplica_CCO`          | `0x4F6297`   | Wolf Ring               | `Skyrim.esm` `0x02AC60`    |
| `MS11NecromancerAmuletReplica_CCO`     | `0x4F6291`   | Amulet of the Skull     |                            |
| `TGAmuletofArticulationReplica_CCO`    | `0x4F6292`   | Tripartite Amulet       |                            |
| `ElderCouncilAmuletReplica_CCO`        | `0x08C3F1`   | Amulet of the Arcane    | `Skyrim.esm` `0x0C8913`    |
| `DLC1nVampireNightPowerNecklaceBatsReplica_CCO` | `0x4F6293` | Gold Ruby Amulet of Bones |                     |
| `DLC1nVampireNightPowerNecklaceGargoyleReplica_CCO` | `0x4F6294` | Copper Emerald Amulet of Bones |            |
| `DLC1nVampireBloodMagicRingBeastReplica_CCO` | `0x4F6295` | Gold Ruby Ring of Bones |                         |
| `DLC1nVampireBloodMagicRingEruditeReplica_CCO` | `0x4F6296` | Copper Emerald Ring of Bones |                  |

The ids in the last column are as the recipes give them and were not looked up in the game's
data; check each before use.
