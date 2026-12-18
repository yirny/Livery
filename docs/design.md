# Livery: design

Written 2026-10-19 for the AI and the developer who implement it. Current spec only;
the decisions below were settled with the user and verified where marked. The product
is Livery - Outfit Manager (`livery.dll`, `Livery.ini`, `Livery.log`,
`Data/SKSE/Plugins/Livery/`). The dressing core is `src/Dressing.cpp`, the
assignments and co-save `src/Assignments.cpp`, the library `src/Library.cpp`, the trade-menu
filter `src/TradeFilter.cpp`, the situations and their poll `src/Situations.cpp`, the NPC
groups `src/GroupStore.cpp` and `src/GroupMembers.cpp` (docs/npc-groups.md).

## 1. Goals, in priority order

1. Simplicity and few bugs: the smallest design that works, engine mechanisms over hooks.
2. Player control: the player decides what an NPC wears; nothing is forced on every frame
   or every equip (no Skyrim Outfit Equipment System NG style re-application).
3. Removing the mod can never break a save. No ESP, no Papyrus, no DOFT writes: the
   `.ess` only ever holds engine-native inventory state. The SKSE co-save record is
   skipped when the plugin is absent. The one thing Livery places in a save is the Wardrobe
   storage's container (docs/wardrobe-storage.md §2): a disabled reference of a Skyrim.esm
   container holding the player's real items, which Release everyone empties and deletes.

## 2. How an NPC is dressed

An outfit is a list of armor base forms. Dressing an actor in it:

1. For each piece, pick an instance already in the actor's inventory, in this order:
   enchanted copy, highest-tempered copy, worn copy, plain copy (a library outfit's pieces
   follow docs/wardrobe-storage.md §8 instead). Player enchantments
   (`ExtraEnchantment`) and tempering (`ExtraHealth`) live on the instance, so the
   player's own gear keeps them. Equal ranks keep the worn copy, so a swap happens once
   and then settles. A swap takes the worn copy off before the better one goes on, and
   the worn copy goes back on if the better one does not; a worn copy another mod locked
   stays. An unworn instance that carries `ExtraCannotWear` cannot be equipped and is
   skipped.
2. When the actor has none, add a plain copy (`AddObjectToContainer`), give it an
   `ExtraUniqueID` (`InventoryChanges::GetNextUniqueID`) and record the key in the
   co-save (§5). Their other copies of the armor (locked ones, or ones the outfit never wears,
   docs/wardrobe-storage.md §8) are locked for that equip and unlocked after it, so the equip,
   given no extra list, can only put on the new copy. Copies that stay are made only here, at assignment time, and when an
   item of a Wardrobe outfit taken in a menu is replaced (Keeping the outfit on); the live preview's own
   copies go back when it ends.
3. Equip each chosen instance with `ActorEquipManager::EquipObject(..., a_forceEquip =
   true)`. `forceEquip` is the game's PreventRemoval flag: the engine puts
   `ExtraCannotWear` on the worn instance and its best-gear pass (`UpdateWornGear`)
   skips that slot, so better armor the player gives later stays in the inventory, as
   long as the NPC's own outfit items do not take the piece off first (Keeping the outfit
   on). A piece already worn gets the flag added directly (`ExtraDataList::Add(new
   RE::ExtraCannotWear())` + `AddChange(kInventory)`), Tailor's way for wigs. A piece
   sharing a body slot with one already put on stays off, in the outfit's order (an
   outfit can hold two: a piece of a plugin not loaded stays through an update and comes
   back with its plugin); the live preview does the same.
4. Take off worn armor that is not part of the outfit, except non-playable armor and
   pieces another mod locked (a lock already on a worn piece is never claimed). A
   non-playable outfit item counts as clothing here and in every step that reads what the
   NPC wears (the tags below, the preview): an NPC's outfit may be non-playable so it
   cannot be looted (the Thieves Guild's variant armor); a body-mod part stays unless it is
   an outfit item. Only
   when at least one piece went on: otherwise nothing is assigned and the actor keeps
   what they wear. Every copy worn before step 1 is tagged (`ExtraUniqueID`) first; the
   ones that are off at the end, taken off here or by the engine for a slot a piece
   filled, are recorded as the actor's own pieces (§5) and go back on at release, unless
   a better copy of the same armor replaced them in step 1. An
   earlier assignment of the same actor is released first, its own pieces back on, so
   they are what the new one records; but a dressing of what they wear already (the same
   rows, outfit and layer, not over their own clothes: a rows save, the Dress page's ticks,
   an Apply of the same outfit) keeps its pieces on, gives up only the copies another item
   it puts on takes the place of, and keeps the notes of their own pieces taken off.

A library outfit given to a row is dressed less the items it leaves off on that row
(`OutfitRows::Exclusion`, per actor, row and outfit): those unticked in its piece list on
the Wardrobe page when Apply gave it the row, on the Situations page in its details opened
from the row, or on the Dress page as its ticks went on (`OutfitRows::ExcludedByTicks`,
below). The outfit's other items, those added to it later included, are worn; when
the items left off are all it has, it is dressed whole. The library outfit itself never
changes for this.

Slots the outfit leaves empty, those of the items it leaves off on the row included, are
governed by `[General] UnusedSlots` (in game `Gear in unused slots`): `All` leaves them the
engine's, `ExceptHeadgear` (the default) keeps headgear out of them (armor in any of body
slots 30, 31, 41, 42: helmets, hoods, circlets), `OutfitOnly` keeps them empty. The engine's
best-gear pass can put armor they own there (a helmet given in the trade menu, a hat a
dressing just took off); armor the setting keeps out comes off again right after each run of
that pass where the own-outfit guard is in (while the window's Live Preview shows them, as the
preview takes off what it does not show), at once while a trade menu is open, as it closes
and when their 3D loads (`Dressing::TakeOffExtras`, Keeping the outfit on). Armor another mod puts on them by script
stays on until the next of those. A change of the setting takes effect at the next of those. Whatever the setting, an NPC Livery has pieces on
never wears an outfit item that is not one of them (any `ExtraOutfitItem`: their own outfit,
or another mod's distributed one; the trade menu hides them): the own-outfit guard keeps the
worn-gear pass from putting them on, their unworn outfit copies carry Livery's lock so the
pass's best-armor step does not put them on either, and `Dressing::TakeOffExtras` takes off
any worn anyway, in any slot (Keeping the outfit on). Without the lock that step put an outfit
item on over armor given to them that is the same armor or weaker (2026-11-05, log), and one
the take-off had just taken off again at the pass's next run (2026-11-10, log); with it, armor
given to them for a slot where other armor may stay is what the step puts on. An actor in
their own clothes (no pieces) keeps every slot the engine's, their outfit items included.

Nothing (`OutfitRows::kNothing`, id 0xFFFFFFFF, which no library outfit takes: `Library::Load`
refuses a file holding it) is a base with no items that a row holds as it holds an outfit: the
Situations page lists it first in its Outfit List, and only a drop there puts it on a row (the
Dress page's ticks never do). Every filter of outfits gone from the library lets it through
(`Library::IsKnown`); the co-save and `group-rows.json` keep its id as any outfit's. Dressed in it
(`Assignments` `Wear`: `wornOutfit` Nothing, no piece, or a layer's pieces alone), an NPC has
every worn armor taken off, step 4 even with no piece on and whatever `UnusedSlots` says
(`Dressing::Others::kTakeOffAll`), what came off recorded as in step 4, and their outfit copies
locked; they stay in the own-outfit guard's list (`IsDressed`), so the take-offs at a 3D load,
a menu's close and after the worn-gear pass keep them so (§6). A layer still goes over it, with
nothing beneath. It never falls back to the Default, and a random row records it as any pick.
The player has everything taken off once, unlocked. A dressing that puts Nothing on also
empties their hands, on any row (§7 Switching). The HUD and the summary line name it
(`Livery: Lydia now wears Nothing for Home.`, `Wearing Nothing for Home.`), the window's lines in
the names' colour with no icon.

Pieces from the player's inventory (the window's `Player's Inventory`) move to an NPC
as the Dress page's ticks go on, before the dressing (`Dressing::MoveFromPlayer`; an NPC whose
3D is not loaded and a group get copies instead): `TESObjectREFR::RemoveItem(armor, 1, kStoreInContainer,
extraList, npc)`, the container menu's path, so the instance keeps its extra data. The copy
given is an unworn one ranked as step 1 ranks them, the worn one only with
`ShowPlayerWornPieces` on and no other. The NPC's inventory is read again after the moves;
a piece that did not arrive is left out of that dressing and counted on the HUD, never
replaced by a copy. A moved instance is the NPC's own: step 1 picks it, it is not recorded
as added, and Unassign leaves it with them. Quest items (`InventoryEntryData::IsQuestObject`)
are never offered, favorites (`IsFavorited`) not while `ProtectFavorites` is on. The
preview and the Save page move nothing, but Create and Wear, which moves them as the ticks do.

The Default is the outfit worn where no situation applies. An outfit chosen for a situation (§7)
replaces it while the situation lasts, by the same steps: the worn pieces are released
(copies removed, the actor's own pieces back on) and the new outfit is dressed. The Dress page
has no Apply: its ticks dress the actor (docs/realtime-dress.md). A row keeps its outfit: the
unticked items of the outfit and the layer they wear are left off on the rows they are worn for
(`OutfitRows::ExcludedByTicks`), and every other change, items added included, is the actor's
adjustment (`OutfitRows::Adjustment`, co-save `ADJS`), worn while the worn row, outfit, layer
row and layer stay those it was made for. An NPC or the player dressed for the Default with no
outfit there gets the ticks as the Default's items (`OutfitRows::Row::pieces`, items not in the
Wardrobe; `Assignments::Assign`); a situation row holds none. The Dress page's Update writes the
ticks, the layer's left out, to the worn library outfit (`Library::Update`, name kept), then the
ticks go on; Save to Wardrobe... opens the Save page's Create tab, whose Create with Wear Now
ticked (Create and Wear) saves the ticks as a new outfit and gives it the row the Wardrobe
page's Wear Now would (docs/ui-redesign.md §4); the Update tab's Wear Now does the same for an
outfit they do not wear. The ticks go on for real only as the window closes or switches, or
with a save that dresses the target (docs/realtime-dress.md). The library write comes first; a
failed one moves and assigns nothing.

Never through `TESNPC::defaultOutfit` (DOFT): `Actor::SetDefaultOutfit` writes an NPC_
change form into the save, a runtime 0xFF outfit does not survive a load,
`RemoveOutfitItems` strips the NPC's own copies, and it is per base record, not per
reference. The DOFT path also does not stop the better-armor swap (SPID's description
says so), so a lock would be needed anyway.

### Keeping the outfit on

- `ExtraCannotWear` is saved with the instance, so nothing is re-applied on load.
- `UpdateWornGear`, seen when an item reaches the NPC and as their 3D loads, starts by equipping
  their outfit items: their own, or another mod's distributed outfit (SPID marks its items with
  that outfit's id). The trade menu hides those, and one in the slot of a locked piece takes
  the piece off and clears its lock (§6), after which the pass's best-armor step fills the
  slot. `src/OwnOutfitGuard.cpp` hooks that first call (SPID's `24234+0x1C3` on SE,
  `418622+0x25E` on AE, found as in §3; the 1.5.97, 1.6.1170, 1.6.1179, 1.7.99 and 1.7.104
  tables hold the ID) and leaves it out for every NPC Livery has pieces on or keeps in Nothing
  (`Assignments::IsDressedNpc`; an NPC in their own clothes whose situation rows wait is not
  one) and for the NPC the window's Live Preview shows, assigned or not
  (`OutfitPreview::IsPreviewedNpc`, an atomic id), so their outfit items stay off while they
  wear Livery's pieces or the preview's (under a layer over their own clothes Livery puts them
  on itself, §7 Layers); the rest of the pass, its best-armor step included,
  runs as before. The pass is not always on the game thread (§6), so the hook only reads those
  two and queues an SKSE task that runs after the pass. While the window's Live Preview shows them, the preview dresses
  them in its pieces again (`OutfitPreview::Reapply`), which takes off what it does not show;
  else `Assignments::TakeOffAfterPass` first puts on again, locked, the pieces they carry but
  no longer wear (`Dressing::PutBackOn`, below), in place of the call left out, which would
  put their own outfit on again: a script that undresses them (`UnequipAll`) and later makes
  the pass run to dress them again gets Livery's outfit back on, where the best-armor step
  alone would choose among all they carry (§6). A mod's undressing so lasts until the next
  pass, as it does in the game. Then it takes off what that step put on them that Livery keeps
  off (`Dressing::TakeOffExtras`, below) and, when it took something off, locks their outfit
  copies that came since (below), rebuilding their model only while the game is paused
  or frozen (a menu, the window with Live Preview off): a running game's actor update shows
  the change, and a rebuild makes body-morph mods refit. When the task changed what the NPC
  the open window dresses (not a Save only one) wears, the window reads what they wear again
  (`CaptureWindow::SetOutfitsWhileIdle`, skipped while a change of the window's own runs).
  After Create and Wear dressed a
  follower in body armor alone, the hat the dressing took off and their own outfit boots were
  on again seconds later, with no dressing by Livery between (2026-11-09, log; §6 for the
  take-off). The hook writes nothing, so it leaves no
  residue: once they have no pieces (Restore Outfit, Release everyone, a row in their own
  clothes) and the preview is off, the call runs for them again. SPID replaces the same call at `kPostLoad` and never
  calls the original, so Livery's goes in at `kDataLoaded` and calls SPID's in turn. Skyrim VR,
  AE before 1.6.640 (SPID's oldest, older tables unchecked, and a missing ID is fatal) and a
  build where the signature is not found run without it; there `Dressing::TakeOffExtras`
  takes their outfit items off again at a trade or 3D load (below), and their pieces go back
  on at the next 3D load.
- Their outfit copies are locked while Livery has pieces on an NPC or keeps them in Nothing (`Dressing::LockOutfitCopies`):
  every copy of an outfit item they carry (any `ExtraOutfitItem`) that is unworn, unlocked and
  none of the pieces gets `ExtraCannotWear` and a tag, and its key goes into the co-save (§5),
  so the best-armor step leaves it in the inventory (§6) and the pass needs no take-off. They
  are locked after each dressing that puts pieces on, and the copies that came since (another
  mod's outfit change, a copy the take-off just took off) after each 3D load, menu close and
  take-off after the pass that took something off. Not under a layer over their own clothes
  (§7 Layers): their outfit items are those clothes. Livery takes those locks off
  (`Dressing::UnlockOutfitCopies`) before anything puts their own copies on, since a locked
  unworn copy cannot be equipped: at each dressing (before their own pieces go back on), at
  Restore, at death, at Release everyone, at a menu's close those of the armor of a piece taken
  there (`Dressing::Replenish`, below), and for the live preview (`SuspendLocks`; locked
  again at its end). A lock already on a copy is another mod's and stays. A locked copy the
  engine marks worn comes off: `Dressing::TakeOffExtras` takes the lock off first. A locked
  copy the player took in a trade, container or pickpocket menu (an item of another NPC's
  outfit given to them, which the menu shows) is unlocked in the player's inventory
  (`Assignments::UnlockTakenCopies`): as the menu closes, and before the lock pass of a
  take-off while the menu lists them, which forgets the copies they no longer carry. It is
  found by its armor, every unworn locked copy of the armor Livery locked on that NPC
  (`Dressing::UnlockUnwornCopies`), since its key did not find it there (in game,
  2026-12-08); a lock another mod put on such a copy goes too. The player's own outfit
  copies are never locked.
- An NPC who carries none of the pieces Livery put on them any more (an outfit change, an
  inventory reset, a script that took their items) gets their own clothes back, as Restore
  leaves them (`Assignments::ReturnIfPiecesGone`): the outfit copies are unlocked, their own
  pieces Livery took off go back on, then each outfit item they carry fills a slot no worn
  armor takes (`Dressing::PutOnOutfitItems`), and the pieces are forgotten. The record keeps
  their rows, so a situation row dresses them again at their next change of situation; with
  none it ends, and the window dresses them next. Checked at their 3D load, as a trade or
  container menu closes (after the replenish, below), and at each take-off check after the
  worn-gear pass, not while such a menu lists them: a follower going through a door with the
  player need not reload their 3D (§6).
- On `TESObjectLoadedEvent` for a managed NPC, after that check: if the instance chosen for a piece is
  still in the inventory but not worn (another mod took it off; taking off clears the
  lock), equip it again with the lock. A piece off with Livery's lock still on, which no
  equip can put on so, has that lock taken off first; one off with another mod's lock stays
  off, and so does a shield a situation's `Unequip weapons` took off (§7 Switching). Pieces
  whose instance is gone are left alone. No
  copies are created here. Then worn armor that is none of the pieces and is an outfit item
  (in any slot), shares a body slot with a worn piece, or takes a slot no piece has, is taken
  off (`Dressing::TakeOffExtras`; non-playable armor that is no outfit item and another mod's locked pieces stay, and
  so does other armor only in the slots of pieces gone): fast travel can mark the NPC's own outfit
  items worn again beside the locked pieces (§6), and the best-gear pass fills a slot the
  outfit leaves empty. The sink only checks a mutex-guarded id list
  and queues an SKSE task, since the event's thread is not documented.
- Other mods' scenes and baths (`src/SceneMods.cpp`): some mods undress an actor for a while
  and dress them again themselves, none with prevent-equip. While one of them has the actor,
  Livery leaves them as they are: the situation poll holds their change of situation (§7
  Switching), an NPC group neither dresses nor releases them (`GroupMembers::Judge`, judged
  again by its sweep once that mod lets them go; one log line per hold), and neither the
  take-off after the worn-gear pass nor the 3D-load check above
  runs for them (a log line names the mod each time); the window's close still puts the pieces
  back on (`ResumeLocks`), and a menu's close still puts on again what the player took there
  (below): held off, a layer left alone would stay so after that mod dresses them. That mod's
  redress puts the pieces on again unlocked, and the next
  pass or 3D load after it locks them again. Each mod is told by a form it puts on the actor
  from before it undresses them until after it dresses them again, as read in its scripts
  (2026-12-08): OStim NG's scene faction (OStim.esp `0xD93`, the player included; its scene
  package goes to NPCs only), Bathing in Skyrim's bath spell (`mzinPlayBathingAnimation`,
  Bathing in Skyrim.esp `0x03D`) and Dirt and Blood's list of bathers (`Dirty_BathingActors`,
  Dirt and Blood - Dynamic Visuals.esp `0xDC4`); a mod not loaded is never found. A form left
  on (a script broken off) keeps Livery away until it goes. With OStim's Papyrus or animated
  redress the faction goes before that redress ends, so a pass then (its scene objects'
  removal) puts the pieces on at once, as it would put a vanilla outfit on. Keep It Clean
  undresses NPCs only in the Riften pool, with `UnequipAll` and a pass at the exit as the baths
  in §6, and needs no form.
- A piece the player takes from an assigned NPC in the trade, container or pickpocket
  menu goes on again as that menu closes (`Dressing::Replenish`): a copy of that armor
  they still carry (their outfit copies of that armor Livery locked are unlocked first, and
  those left unworn locked again after), else, for an item of the Wardrobe outfits they wear (the library
  pieces of the base and the layer), a new plain copy, recorded as added (hidden in trade,
  taken back at release). Only pieces that were the actor's or the player's get one: a
  copy Livery added of such an item that is taken (where §3's filter does not hide it)
  stays gone, so taking it again makes no new copy. A shield their situation's
  `Unequip weapons` keeps off (§7 Switching) goes off again at once, locked. Any other item taken (one the Dress
  page added, the Default's items) that they carry no copy of stays off, its slot empty,
  and leaves their rows (`Assignments::ForgetTaken`: the adjustment's added items, and the
  Default's items while they wear those; a group's member keeps their rows), so no later
  dressing adds a copy; with no piece left their own clothes go back on, and with only a
  layer's left after every one of the Default's items they are dressed again, the layer over
  their own clothes (§7 Layers), less the copies Livery added that were taken there, which
  stay gone. The filter's list fill notes the NPC (`Assignments::NoteShownInMenu`, an
  atomic id); a `MenuOpenCloseEvent` sink takes the note when `ContainerMenu` or
  `BarterMenu` closes and queues an SKSE task; other menus return after the name compares.
  The note is not cleared at opening, since whether the list fills before that event is
  not documented; only those two menus list an NPC's inventory. While one of them is open
  the sink keeps a `TESEquipEvent` sink registered (added as it opens, removed as it
  closes, so normal play sends it nothing): armor an assigned NPC puts on then (the
  best-gear pass at a give) queues an SKSE task that takes the armor outside the pieces off
  at once (`Dressing::TakeOffExtras`) and rebuilds their model (`Dressing::RefreshModel`),
  since the menu pauses the game and with it the actor update that would show the change.
  That task first puts on again, locked, the pieces they carry but no longer wear
  (`Dressing::PutBackOn`), as the take-off after the worn-gear pass does (above): a give
  there after console `killall` took every piece off (§6).
  A piece still missing (refused, a runtime where the
  filter found no call site, another mod's inventory access) leaves the slot to the
  vanilla picker until the player assigns again. After that replacing, the same task
  swaps each worn piece for a better copy the NPC now carries (`Dressing::Upgrade`, step 1's
  ranks): the piece's lock comes off, the better copy goes on locked and the piece names
  it, and a replaced copy Livery added is taken back; a piece another mod locked stays.
  Then the armor the engine put on them outside the pieces comes off, as on a 3D load
  (`Dressing::TakeOffExtras`): a helmet given for a slot the outfit leaves empty.
  `GiftMenu` is not one of these menus, so a better copy given there waits for the next
  dressing; armor the pass puts on for a gift comes off after it (`UpdateWornGear`, above).
  The window counts the pieces Livery
  put on that the actor wears no copy of, and the worn armor it did not put on (`GapsOf` in `Plugin.cpp`, read as it opens
  and after each dressing with it open, no preview on): the summary line then says the
  outfit is only assigned, `Assigned X as Default, 1 item not worn.`, an extra piece
  is added as `, 1 extra item worn`, and the Wardrobe page's Wear Now is not greyed as worn
  already; it dresses them again, a copy added for a piece they no longer carry (§2 step 2),
  the extra pieces taken off (step 4).
- Unassign (the window's Restore): release the mod's locks, those on their outfit copies
  included, remove the mod's copies
  still present (by co-save key; never a player-given instance), put the actor's own
  pieces it took off back on (those still carried, unworn and unlocked, without a lock;
  not on the player, below),
  forget the actor. A slot whose own piece is gone is left to the engine's next
  re-evaluation, which can be a cell change or two later.
- Death: release the mod's locks (`TESDeathEvent`) and forget the actor; `[General]
  CorpseLoot` (in game `Corpse loot`; read once per death, in the death's task;
  docs/corpse-loot.md) decides the corpse's loot. `Both`: as vanilla, the copies stay on it,
  lootable, and its own pieces are not put back on. `Livery` (the default): the same, but
  the own pieces Livery took off and the corpse no longer wears are removed, except a
  unique NPC's, an enchanted copy, a quest item and armor a `CorpseLoot/*.json` file lists.
  `Original`: released as Unassign does, so the corpse's loot is what it would be without
  Livery: the mod's copies are removed, the instances the player gave stay, and their own
  pieces go back on after the locks on their outfit copies are released. That release
  waits for the event with `dead` set (the first comes as they start to die), so the change
  of clothes does not show during a kill move; the record stays until then, and an event
  that never comes (a save or a cell left in between) is made up for at their next 3D
  load. The player's death is as with `Both`.
- Release everything (for uninstall): Release everyone at the end of the SKSE Menu
  Framework settings page, confirmed in a popup, refused without a loaded save or while
  the capture window is open; no key does it. Without SKSE Menu Framework, `[Uninstall]
  ReleaseEveryone=1` in the INI (read once at start) queues the same release as an SKSE
  task at every `kPostLoadGame` (not `kNewGame`), after a HUD message that the mode is on;
  Livery never resets the key. Unassign every managed actor. Actors not
  in memory (non-persistent NPCs whose cell is not loaded) cannot be reached and keep
  their locks and copies, their outfit copies locked too: with Livery removed, such an NPC
  who loses Livery's pieces cannot put those copies on until their cell resets. Locks and
  copies are otherwise the only residue after removal; they do not break a save.

### The player

Same dressing path, three differences: no lock (a locked piece cannot be taken off in
the inventory menu, verified); adding pieces the player lacks is OFF by default,
switchable in the settings (`[Player] Equipment=ItemsAndCopies`, docs/wardrobe-storage.md §6.1)
with a warning that it creates items; nothing is put back on the player when they load. Situation outfits (§7) switch
on the player as on an NPC, unlocked like the default, and not in beast form. Restore and
Release everyone leave the player in what they wear, less the copies Livery added: their
own pieces Livery took off are not put back on, since what they wore before Livery is no
look they would know to expect back. A change of outfit still puts them back on first (§2
step 4).

### Who the hotkey opens on

The hotkey is a keyboard key with Shift, Ctrl or Alt held or none (`[Hotkey] Key`, `Modifier`).
A controller button with LB, RB, LT or RT held or none (`[Hotkey] Gamepad`, `GamepadModifier`,
the ButtonEvent ID code: an XInput button mask, 9 / 10 for a trigger; none by default) opens it
the same way. The settings page sets the key by waiting for the next key press, and the
controller button with two dropdowns (the button to hold, the button), shown only while
`BSInputDeviceManager::IsGamepadEnabled`, so a player without a controller sees no change.
A wait for the next press cannot work for the controller: SKSE Menu Framework moves through
its menu with A, B, Y, LT and the D-pad, and closes on LB, whatever its input callback
returns (checked in game). A key wait the menu closed on (`GetMainWindow()->IsOpen`) ends at
the next input event, taking nothing. Checked in game: the dropdowns set with the controller,
LB, RB and LT as modifiers, the controller hotkey opening the window, a key wait ending as
the menu closes.

With nothing under the crosshair, or anything but a person (`TESObjectREFR::IsHumanoid`, the
`ActorTypeNPC` keyword: not a horse or a creature), the hotkey opens the window on the player,
always Full management. An NPC falls in the first access tier that fits, read at the
hotkey press (`TierOf` in `src/Plugin.cpp`): followers and spouse (teammate flag or
`PlayerMarriedFaction`), friends (`BGSRelationship::GetRelationship` of `Actor::GetTemplateBase`
and the player's base at Friend or better; no record is Acquaintance), other NPCs. Relationship
data is not stored for templated actors and what scripts set on one is gone when the game
session ends (CK wiki, GetRelationshipRank), so such an NPC may count as other NPCs after a
restart. Each tier has an access in `[General]` (`Settings::AccessOf`), defaults in brackets:
`FollowersAndSpouse` (`Full`), `Friends` (`SaveOnly`), `OtherNPCs` (`Off`). Children are refused first.

- `Full`: the whole window. `Off`: a HUD message, no window.
- `SaveOnly` (`Request::saveOnly`): the window lists only the worn armor with its ticks fixed,
  has the Dress and Appearance tabs, no Update, Reset, Restore, Wear Now tick or link to the
  Wardrobe, and writes the library only through the Save page. Its Live Preview only keeps
  the game running and never calls `OutfitPreview`, so the inventory stays untouched. An Update of the
  outfit the NPC wears still redresses them, as for every wearer of an updated outfit.

The tier is read only there: outfits an NPC already wears stay on when their tier changes,
and a Save only NPC in a Livery outfit is released by Full management or Release everyone.

#### Combat and corpses

The window never opens or turns to a corpse (`Actor::IsDead`, not `ActorState::IsReanimated`:
an actor raised by Reanimate counts as alive), nor while the player or the actor is in combat
(`Actor::IsInCombat`; `BusyRefusal` in `src/Plugin.cpp`). A corpse under the crosshair is
refused, not passed over for the player. The target dropdown leaves out corpses and NPCs in
combat. While the window is open, `WatchForCombat` (the overlay menu's advance, once a frame)
closes it as the player, the actor in view or the actor it dresses enters combat or dies: the
Dress page's ticks are dropped, so the actor wears what they wore as it opened, and edits not
saved yet are given up, as a load gives them up.

With `[General] ShowNotifications` off (in game `Show notifications`, on by default), Livery's
HUD messages go to the log only (the two `Notify` wrappers, `src/Plugin.cpp` and
`src/Assignments.cpp`), `NotifyChanges` included. `NotifyAlways` still shows those that answer
an action that opens no window or ends it: not ready, no window available, the hotkey's
refusal (combat and corpses included), the close for combat or a death, Release everyone's
refusal and result, and uninstall mode.

### Items

Livery deletes a copy it added in two places only, each by its own `ExtraUniqueID` key:
`Dressing::Release` with `removeCopies` (Unassign, a redress, release everything, an NPC's death with
`CorpseLoot = Original`) and the live
preview's take-back of the copies it added. A copy the player enchanted, tempered or renamed
since is theirs and is never deleted (docs/wardrobe-storage.md §3). An actor's own instance is deleted in one place
only, `Dressing::RemoveOwnCopies`, by its key: an NPC's death with `CorpseLoot = Livery` (Death
above, docs/corpse-loot.md). Otherwise the pieces Livery takes off stay in the inventory. The
one removal without an instance key is the rollback of a refused equip (`PutOn` in
`Dressing.cpp`), one copy of the armor just added with `AddObjectToContainer`; it runs only when
the actor carries no other copy of the armor, so it can only reach the one just added. With
another, the added copy stays, logged. `MoveFromPlayer` moves the player's instance to the NPC, who
owns it from then on: lootable at their death, gone with a respawned NPC.

Copies Livery adds to an NPC reach the player only by looting the corpse (not even so with
`CorpseLoot = Original`); through the trade,
container or pickpocket menu of an NPC whose base has no `defaultOutfit`, or on a runtime where
the filter found no call site (§3); through other mods' inventory access (follower frameworks,
Papyrus `RemoveAllItems`), which the menu filter does not see; or from an actor out of reach at
release everything, whose copies are ordinary items once Livery is removed. Copies on the player exist only with
`[Player] Equipment=ItemsAndCopies`: unlocked ordinary items, and Release takes back only those still
carried and unchanged; Livery never stores one or hands it to an NPC (docs/wardrobe-storage.md §3). The capture menu swallows every input event and disables the pause menu, so no save is
made while a preview is on, and no preview copy reaches a save; only the testing aid `[Debug]
AllowConsole` (docs/DEVELOPMENT.md) lets the console open over the window, and a save typed
there breaks this. While the window is open the
HUD is hidden and an NPC is held where they stand (`src/MovementHold.cpp`); the game's menus
are shown even if the console's `tm` hid them, since the window is drawn and reads its input
only while they are, and hidden again as it closes. A button the game saw go down before the
window opened (the hotkey, its modifier) is released to it after the close, with the gameplay
mapping and a long held time, or the game keeps it held (movement locked, Shift held). The game closes its Cursor Menu as another
menu closes, even while the window's menu is open (the Fader Menu after a save loaded; another
mod's HUD menu closing as the window opened); sarrai-common's overlay shows it again.

A dressing's HUD message names the pieces not carried (the player without copies)
and those the engine refused to put on (`WithDressingNotes` in `src/Assignments.cpp`).

### Live Preview camera

While the window is open the actor is seen through sarrai-common's free camera, Live Preview
on or off (on, the game runs; off, it is paused). It starts where the view was, so an NPC's
view does not change as the window opens; on the player it glides from SmoothCam's shoulder
offset until they stand in the middle. The window's close puts the view back. With the cursor over the game,
not the window: W/A/S/D move (Shift for half speed; ignored while a text field is active),
a left drag orbits the actor sideways and tilts up and down, a right drag pans, the wheel
zooms; `[Camera] SpeedPercent` scales all four. The camera stays near where the actor stood
when the window opened: it stops with them at the edge of the view, and just short of
passing through them.

### Keyboard and controller in the window

The arrow keys move the focus between the window's items (ImGui keyboard navigation), Space or
Enter presses the focused item. Every sarrai-common widget takes part (`ImGuiButtonFlags_EnableNav`
on its `InvisibleButton`) and a list's rows are reached directly (`ImGuiChildFlags_NavFlattened`).
Up and Down stay in the part the focus is in: the tab column or the page, and on a page of
`BeginColumns` the column (`PushNavPart`, `NextColumn`); ImGui alone scores an item beside the
focus as one pixel further and would jump across. Left and Right cross the parts. ImGui reaches
with them only an item level with the focus, so a Left or Right that found nothing, in the window
or in a modal popup (a dropdown's list aside), goes again in the next frame, scored from just past the focus's edge with the screen's height in reach
(`RetryNavMoveWide`, `WidenNavMove`): the nearest part that way, its item nearest in height.
ImGui gives no focus to a greyed item, to text or to a read-only row; a greyed item with a
tooltip, a "(?)" drawn as text, and the rows of the read-only item lists get a stand-in that
takes it (`FocusStandIn`), so the tooltip shows and the list scrolls to the row; pressing it
does nothing. A greyed item with no tooltip, and the page while a write runs, stay out.
Navigation never claims the keyboard (`ConfigNavCaptureKeyboard` off), so W/A/S/D still move
the camera. An Escape that ImGui spent closing a combo is not also the page's Back, its close
of the window or Cancel (`HoldNavEscape`). A field that takes the focus itself (a name field, the spell search)
shows no focus frame unless one was shown already (`KeepFocusFrameHidden`), so a popup it sits
in leaves none on the item under it. The right stick's return to the centre is handed over too, or the
Cursor Menu keeps moving the cursor at the last tilt. sarrai-common's overlay drops the
controller keys ImGui's Win32 backend reads from XInput itself: a button change there made
ImGui hold back the game's cursor for a frame, the OS cursor standing in its place (the focus
highlight went out; a window being dragged jumped). The controller works as
the keyboard does: the D-pad is the arrow keys, B is Escape, and A presses the focused item
after a D-pad press, or clicks under the cursor after the right stick moved it (the right stick
is handed to the Cursor Menu, as the mouse moves are), so drag and drop works with A held.
Text fields still need a keyboard.

### Contracts

Building calls and anything taking `RE::Actor*` run on the game thread (SKSE task).
Raw inventory pointers are read again after every native call; an instance is found
again only by its `ExtraUniqueID` key. That key is unique only among the items an actor holds
at once: an item that arrives gets the lowest number not in use there, a departed item's too
(§6), so before anything tags an item of theirs or takes a copy back (a dressing, the preview's
start, a menu's replenish, the lock of new outfit copies, a Take of a worn loan, a release, a
death), the keys of items no longer on them are forgotten (`ForgetGoneItems`): their own copies
taken off and outfit copies locked leave the lists, and a piece keeps its place with a key that
names no item. An armor item leaving the player or an NPC Livery dresses (`TESContainerChangedEvent`,
sent inside the move) does the same the next frame (`ForgetLeftItems`), ahead of an item handed to
them in the same menu; the event's ID is the one the destination gave, so it cannot name the key.
`InitInventoryIfRequired` is never called before
worn state is read: on an NPC who wears outfit items it takes `ExtraWorn` off every
outfit copy (§6).

## 3. Hiding the mod's copies in the trade menu (stage 3)

Copies the mod adds are ordinary items, so the trade, container, pickpocket and gift menus
would list them and the player could take them for free. The engine hides an NPC's own outfit items in
those menus by one rule, applied inside the functions that fill a menu's item list from an
inventory: an entry whose `ExtraOutfitItem` names the actor base's current `defaultOutfit` is
skipped. `src/TradeFilter.cpp` hooks the calls to those functions, the ones SPID hooks for
its distributed outfits (`SPID/src/Outfits/OutfitManager+Hooks.cpp`, `FilterInventoryItems*`;
SPID swaps `defaultOutfit` around the call). Around the original call, the copies Livery added
to an assigned NPC (the co-save's `added` keys), but one the player enchanted, tempered or renamed
since, carry a temporary `ExtraOutfitItem` with the
NPC's `defaultOutfit` (`Dressing::MarkAsOutfitItems`); it is taken off again before the call
returns, so no `SetOutfit` can ever see it and nothing is flagged as changed. Only the mod's
copies are hidden: player-given instances stay visible and takeable even while they are part
of the outfit (taking back one's own item is not a dupe; as the menu closes the NPC gets a copy
of an item of a Wardrobe outfit, which leaves them as a dressing without the gift would, and
goes without any other, §2 Keeping the outfit on). Not filtered: the player's own list
(the menus show the player the copies added to them), an NPC without a default outfit, and
corpses (Livery forgets an actor at death, and vanilla shows a corpse's outfit items too).
The capture window's `Inventory` heading follows the engine's rule: an NPC's own outfit
copies are left out while unworn (`Plugin.cpp`, `CollectArmor`), so the list shows what the
trade menu shows; a worn piece Livery did not put on is listed there too unless its worn copy
is an outfit item (`ExtraOutfitItem` of any outfit), which goes under `Outfit (Unmanaged)`.
A group's window lists the own clothes Livery took off the actor in view all the same, so its
preview can show them in their own clothes (docs/target-switching.md §7).

With SPID 7.3.3 on 1.6.1170 the pickpocket menu of an NPC group's member with a distributed
outfit listed none of Livery's copies (2026-12-03); which of the two plugins' hooks runs
around the other is not sourced.

Call sites, Address Library IDs (the 1.6.1170, 1.6.1179 and 1.7.104 tables hold them all, the
overlay's callees in sarrai-common's `src/Overlay.cpp` included), with SPID's offsets: AE from 1.6.1130, 1.7.x included,
`51145+0xEB`, `51146+0x15B`, `51144+0x10F` (an AE function inlines the caller of the first); AE
up to 1.6.629 `51145+0xBE`, `51146+0x12E`; AE 1.6.640 `51144+0xE2`; SE 1.5.97 `50216+0xED`,
`50217+0x152`. The Steam executable is DRM-wrapped, so the bytes are checked at install instead:
a site is hooked where SPID's signature, the `call` and the instructions after it
(`E8 ?? ?? ?? ?? 90 48 85 DB` for the list fill), matches, at SPID's offset or else at the one
place in the function's first `kScanBytes` (0x400) where it does, which the log reports; a
signature found nowhere, or twice, leaves the site alone with a warning. Skyrim VR is not
covered. Checked in game on 1.6.1170 only; the overlay's own two hooks (sarrai-common, `src/Overlay.cpp`) check
at install that their sites hold a `call` reaching the callee dMenu NG verified on 1.6.1170,
1.7.99 and 1.7.104, or code outside the game's `.text` (another plugin hooked the call first, as
HotkeyAtlas does the input dispatch; Livery's hook then calls that one in turn, and the log says
so), and leave the overlay off otherwise.

Rejected: a permanent `ExtraOutfitItem` on the copies (id = the NPC's DOFT hides them in
vanilla, but any `SetOutfit` then deletes them, and a non-outfit id has no precedent);
removing the entries from the filled `ItemList` (its GFx array and its engine-heap `Item`s
would have to be kept in step).

## 4. Data

- Outfit library: own JSON under `Data/SKSE/Plugins/Livery/`, shared by every save.
  Armor identity = local FormID + plugin file name, resolved with
  `TESDataHandler::LookupForm` (ESL ids are 12-bit), as Tailor's `outfits.json`. A file that
  cannot be read leaves the library empty and is never written; `Livery.log` says why
  (`Documents/My Games/Skyrim Special Edition/SKSE/`, `Skyrim Special Edition GOG` for GOG).
- An outfit has no gender (the window calls the library the Wardrobe). It is in one category
  of the Wardrobe or in none (`"category"`, a category's id; `Library::Folder`, the file's
  `"categories"`; docs/outfit-categories.md), which orders the lists and nothing else.
  Other fields are ignored and gone at the next write. Situations are per actor (§7), not in
  the library.
- An outfit has an icon: `"icon"`, PieceIcons' key of a PNG under `icons/`
  (`skyui/icons_item_psychosteve/armor_body`), and `"color"`, the key of its tint in
  `OutfitIcons::kColors` (`glass-teal-light`), so a tint changed there shows on every outfit
  that has it. A missing or unreadable one, or a colour key the table does not have, is the
  default (`OutfitIcons::kDefaultKey`, `bone-white`), so a file edited by hand still reads; `Library::Create` takes the Save page's Create tab's icon.
- An outfit may be a layer, `"layer": true` (written only when on), worn over the outfit
  beneath (§7 Layers), and a layer may keep the items beneath, `"keepBeneath": true` (written
  only for a layer with it on, read only beside `"layer"`). A library with no layer is written
  as version 1, one with a layer as version 2, one with a category as version 3; all are read.
  A Livery without layers refuses version 2, one without categories version 3, so neither
  writes the fields away.
- `Library::Update` replaces pieces, name, icon and the layer flags; a name is taken when
  another outfit has it (ASCII case ignored). The Save page's Update keeps the icon and the
  flags.
- An update that adds or removes loaded armor (the Save page's Update Existing, the Dress page's
  Update, the Edit page's session as it ends; `ForgetArmorLeft` in Plugin.cpp) queues everyone
  but the window's target who wears the outfit now, as the base or the layer, a group's members
  included (`Assignments::MarkPending`): the poll dresses them in it as written once the window
  is closed, one whose 3D is not loaded as it loads. The target is the caller's to dress.
- `Library::Duplicate` adds a copy of an outfit as stored (every piece, those of plugins not
  loaded included, the icon and the layer flags) under a new id and an unused name; the
  Wardrobe page's Duplicate names it `X - Copy`, `X - Copy 2`, ... (`ExampleMod::CopyName`).
- `Library::Remove` takes an outfit out; ids are never reused. `Assignments::ForgetOutfit`
  then takes it off every row in this save (a `chosen` or `chosenLayer` that was it becomes
  0), and a Default this leaves wearing nothing gets the outfit's pieces, read before the
  remove, as its pieces, unless it was a layer. Other saves' rows naming it keep the id, which counts as not on the row and never
  shows (docs/situation-management-ui.md §1); restoring outfits.json brings it back.
- Situation data: `situations.json` beside the library (`src/SituationStore.cpp`; the
  presets, the file's parse and write and the name rules in `src/SituationTable.h`): every
  situation's name, removed flag and conditions, the presets' and those the user defines, in
  the window's order (version 2, docs/custom-situations.md §6; version 3 while a situation has
  Unequip weapons on; version 1, the presets' names and
  removed flags alone, while nothing else differs from as installed); a missing or empty file is every preset as
  installed and is not written at load. The same load and write rules as the library (docs/situation-management-ui.md
  §2); an empty `outfits.json` is an empty library too. Loaded at `kDataLoaded`, before the library and any co-save load.
  A preset still named as installed is stored under its English name and shown in the chosen
  language (`SituationTable::DisplayName`, `StoredName`); no two situations may share a name as
  stored or as shown, ASCII case ignored (`CheckNames`; `Parse` checks the file with
  `Strings::English`).
- Chests (docs/chest-ui.md): `chests.json` beside the library (`src/Chests.cpp`), named sets of
  items that are never worn, several on one body slot too, offered when dressing; a chest may
  be empty. Each chest keeps a colour from the outfit icon palette (`color`; a file without one
  reads as `bone-white`; the file is written as version 2, and version 1 still reads). The pieces are stored as the library's (`src/PieceFile.h`, shared), with the same
  load and write rules; loaded at `kDataLoaded` after the library, whether or not the
  `[Window] ItemChests` setting (off by default) shows the window's Collections tab. Never named by
  the co-save.
- NPC groups (docs/npc-groups.md): two files beside the library (`src/GroupStore.cpp`; the
  format in `src/GroupTable.h`, §4 there): `groups.json`, every group's name, removed flag and
  conditions, the presets' and the user's, in the window's order, which name no outfit; and
  `group-rows.json`, the groups' outfit rows by group key then situation key, with the items
  each outfit leaves off by plugin and FormID, a group's the list does not hold kept. The same
  load and write rules as the library, each write read back before it is made, groups.json
  first when a change writes both; loaded at `kDataLoaded` after `SituationStore::Load`,
  whether or not the `[Window] NpcGroups` setting (off by default) shows the Groups tab and
  lets groups dress. The co-save names a member's group keys (`GRPM`, §5), never a group's rows.
- A user's situation's or group's key (`user:<n>`) is never reused; the first one ever made in
  its file takes a random number (`SituationTable::NextKeyNumber`), so a file deleted or
  replaced does not hand out keys that rows elsewhere still hold.
- Settings: `Data/SKSE/Plugins/Livery.ini`, written with defaults at first start; keys a newer
  version adds are appended to an existing file, so an update never resets it. Read once at
  start through the profile API; written only by Livery's own file I/O, which edits the file as
  the profile API would, in the file's encoding as the API reads it (UTF-16 LE after its byte
  order mark, else the ANSI code page), and replaces it through a temporary file and a rename,
  never `WritePrivateProfileString`: INI cache plugins such as PrivateProfileRedirector hold those
  writes in memory and drop them when they reload the file. A setting is written as it changes,
  the lists' sorts as the window closes (lost if the game crashes first).
  The SKSE Menu Framework page shows the same settings and applies a change at once;
  its Restore default settings, after a popup, resets every one but the palette. README.md's
  Settings table lists the keys.

## 5. Co-save

Co-save id `LVRY`, records `ASGN` (version 6), `EXCL` (version 2), `CHNC` (version 1), `LAYR` (version 1), `PEND` (version 1) and `ADJS` (version 1; `GRPM` in docs/npc-groups.md §6, `STOR`, `LOAN`, `OWND`, `DSGN` and `RDSG` in docs/wardrobe-storage.md §5), read in the SKSE load
callback, cleared on revert; a record of another version is skipped with a log line. A
situation is stored by its key (`Situations::Name`, the key `situations.json` uses): a
length byte and its characters, so situations can be added or removed without a new
version. A key the session does not have drops its row with a log line, or reads a row worn
as the Default; but while `situations.json` cannot be read, a user's situation's row
(`user:<n>`, `SituationTable::KeepsUnknownRow`) is kept as read (`Assignment::kept`, never worn
or shown), the items it leaves off and the selection chances included, and written back at the next save after the
known rows, so the row returns once the file can be read again. `ForgetOutfit` takes the
outfit off kept rows too, and a kept row then holding nothing goes.

- Per assigned actor, the player included (FormID, fixed with `ResolveFormID`): the
  library outfit the pieces on them are from (`wornOutfit`, 0 for none or a row's
  pieces), the pieces Livery has on them, each as its instance key `(armor FormID,
  ExtraUniqueID baseID, uniqueID)`, both 0 for a piece whose item left them (§2 Contracts),
  and two flags: Livery added the copy, Livery set its
  lock. NPCs are locked, the player never, so no per-actor lock flag is stored. Then the
  instance keys of their own copies Livery took off (§2 step 4), and those of their outfit
  copies Livery locked unworn (§2 Keeping the outfit on), each a count and the keys.
- The Default's pieces (`OutfitRows::Row::pieces`; a situation row holds none): armor FormIDs
  not in the Wardrobe, worn while its row has no base (docs/situation-management-ui.md §1). Then the situation of the row the
  base is for, and the rows (`OutfitRows`): a count, and per row its situation, random,
  `chosen` and its library outfit ids. `wornOutfit` is the base; the layer's pieces are among
  the pieces, and the rest of the layer is in `LAYR`. Every row
  reads its outfit from the library each time it goes on; the window names the outfits
  from the ids. A row for a situation the session does not know is dropped with a log line,
  or kept as above.
- A piece, own copy, locked outfit copy or a row's piece whose plugin is gone is dropped at load, and an
  assignment with nothing on the actor, no row (the Default's included) holding an outfit or pieces,
  no row random and no kept row (`IsEmpty`; a row holding an outfit none of whose items is loaded keeps it). Before that
  check, the row of a situation removed in `situations.json` (§4) is dropped, with a log
  line; pieces worn for it stay on until the poll's next dressing. A key whose
  instance is gone is skipped whenever the actor is dressed or released.
- `EXCL`, written after `ASGN` while any row's outfit leaves items off (§2): a count, and
  per entry the actor FormID, the row's situation, the library outfit id and the armor
  FormIDs it leaves off. A record of its own, so a Livery that does not know `EXCL` skips
  it and dresses every item. At load, after `ASGN`, an
  entry for an actor without an assignment, a row the session neither knows nor kept, or an outfit
  no longer on that row is dropped, and so is an armor form whose plugin is gone.
- `CHNC`, written after `ASGN` while any row's outfit has a selection chance other than
  100 (docs/situation-management-ui.md §1): a count, and per entry the actor FormID, the
  row's situation, the library outfit id and the chance (one byte, 0 to 200; a larger one
  reads as 200). A record of its own, so a Livery that does not know `CHNC` skips it and
  every outfit has 100. At load, after `ASGN`, an entry is dropped as an `EXCL` one is.
- `LAYR`, written after `ASGN` while an assignment has a layer row or a layer over their own
  clothes, or a row has a layer chosen (§7 Layers): a count, and per assignment the actor
  FormID, whether it has a layer row and whether the layer is over their own clothes (a byte
  each), then with a layer row its situation and the layer worn (0 for a draw of none); then a
  count, and per row with a layer chosen the actor FormID, the row's situation and
  `chosenLayer`. A record of its own, so a Livery that does not know `LAYR` skips it: the
  layers wait on their rows' lists. At load, after `ASGN`, a layer row this session does not
  have is dropped (the next dressing draws anew), and a row entry as an `EXCL` one is. An
  assignment, or a kept row, that holds nothing is dropped only after every record is read,
  since `LAYR` may give a row its layer.
- `PEND`, written after `ASGN` while an assignment waits for a dressing (`Assignment::pending`):
  a count and the actor FormIDs. The window marks it when it changes the rows of an NPC whose
  3D is not loaded, without dressing them (docs/target-switching.md §7,
  `Assignments::AssignAway`, `ChangeAway`, `MarkPending`); the situation poll watches such an
  actor and, once their 3D is loaded and the window closed, dresses them anew even in what they
  wear (`WearFor`), the pieces they lack added as copies (§2 step 2). Any dressing clears it. A
  record of its own, so a Livery that does not know `PEND` skips it: they keep what they wear
  until their next change of situation. At load, after `ASGN`, an actor without an assignment
  is dropped.
- `ADJS`, written after `ASGN` while an actor has an adjustment from the Dress page
  (`OutfitRows::Adjustment`, docs/realtime-dress.md): a count, and per entry the actor FormID,
  the base's row (its key, as in `ASGN`) and outfit id, whether it has a layer row (one byte)
  and with one that row's key, the layer's outfit id, then the items added and the items left
  off, each a count and the armor FormIDs. A record of its own, so a Livery that does not know
  `ADJS` skips it and dresses them as their rows say. At load, after `ASGN`, an entry for an
  actor without an assignment or made for a row the session does not have is dropped, and so
  is an armor form whose plugin is gone.

Per character and per save by construction. The per-character Wardrobe and the setup files'
export and import: docs/export-import.md (not built).

## 6. Verified facts (2026-10-19, in game, runtime 1.6.1170)

- `ExtraCannotWear` on an NPC's worn pieces, their own outfit items: better armor given in
  trade is not put on; survives save/load and fast travel.
- `EquipObject(..., forceEquip = true)` on a fresh copy: worn at once, and the engine
  added `ExtraCannotWear` itself. Equipping a copy of the same armor the NPC wears
  worked first time, unlike the DOFT preview path.
- Removing the flag does not trigger a re-evaluation; the NPC changed at the second cell
  change after a release.
- The player cannot unequip a locked piece.
- A locked piece the NPC owns as a normal item can be taken in the trade menu; DOFT
  outfit copies are hidden by the engine only when their `ExtraOutfitItem` id is the
  current DOFT (SPID's filter handler shows the rule).
- `TESObjectREFR::InitInventoryIfRequired` on an NPC wearing outfit items (Whiterun
  guards, a follower) left every outfit copy without `ExtraWorn` (one copy per armor,
  `ExtraOutfitItem` kept, the 3D unchanged); a non-outfit copy kept it.
- Fast travel (two in a row, 2026-10-29) left a follower in Livery's locked outfit with
  their own outfit items (body, feet) marked worn again beside the locked pieces of the
  same slots: the window listed both, the 3D showed only Livery's, and the trade menu
  showed neither (Livery's copies filtered, their own outfit items hidden by the
  engine). A load door and waiting an hour did not do it; the next dressing took them off.
- Armor given in the trade menu with Skyrim Souls keeping time running (2026-10-31, log, SPID
  7.3.3 installed, no own-outfit guard yet): a follower in three locked pieces, with their own
  outfit's body and feet items unworn in the inventory. At the give those items went on, which
  took the locked cuirass and boots off and cleared their locks; then the given cuirass and the
  outfit's boots went on as the best armor, unlocked. The gauntlets, in a slot their own outfit
  does not hold, stayed locked. With their own outfit items as the worn locked pieces, only the
  weapon was equipped in the trade menu and the locks stayed. As their 3D loaded those items went
  on again and read unlocked; `Dressing::PutBackOn` locked them again.
- The own-outfit guard (2026-10-31, runtime 1.6.1170, SPID 7.3.3): `Own-outfit guard installed
  at UpdateWornGear+0x25e`, and the follower above kept the outfit on with better armor given
  in trade, the armor staying in the inventory, unworn; doors and fast travel changed nothing.
  In the log only the weapon was equipped at a give and at their 3D load, the three pieces
  stayed locked, and Restore put their own items back on. With a cuirass-only outfit, their own
  boots stayed off, after a cell change too.
- The own-outfit guard on NPC groups' members (2026-12-03, runtime 1.6.1170, SPID 7.3.3):
  Whiterun guards with a distributed outfit kept the group's outfit on through doors and a
  load, the distributed items unworn in the inventory, and wore the distributed outfit again
  once released (docs/npc-groups.md §11).
- The take-off after the worn-gear pass (2026-11-10, runtime 1.6.1170): Create and Wear of a
  body-armor-only outfit on a follower carrying a hat, Live Preview off: the pass ran 26 ms
  after the dressing, in the frozen game, and the task took the hat and their outfit boots off
  (`Took off 2 item(s) ... after the game's worn-gear pass`). After the window's close the pass
  ran again 5 to 22 s later, each run putting one or two of them on and the task taking them
  off, never in a loop.
- A lock on an unworn outfit copy (2026-11-10, runtime 1.6.1170, a verification build): a
  follower's two outfit copies (body and boots), locked unworn right after the take-off, were
  never put on by the 7 passes that followed over 15 minutes (gives in the trade menu, Livery
  dressings, the live preview); they stayed unworn and locked. The pass stopped re-running
  every few seconds.
- The worn-gear pass's thread (same build): the hook ran once on another thread than the SKSE
  task it queued (likely a door's load), and afterwards on the same thread as its tasks. The
  hook cannot count on the game thread.
- SKSE tasks' threads (2026-11-28, a debug build): Livery's tasks ran on seven thread IDs that
  changed almost every second in normal play, the tasks of one frame on the same one, and no
  two of about 450 ran at once. SKSE runs its queue outside its lock, from two call sites
  (skse64 `Hooks_Threads.cpp`). "Game thread" in Livery's contracts means one task at a
  time, never one OS thread: nothing may rely on a thread ID or `thread_local`.
- A follower going through load doors with the player (2026-11-10, same build and the
  locks' build): three door changes showed no worn-gear pass on the follower, and with their
  only piece removed by console the 3D-load check did not run until the window's close; they
  stayed unclothed until then.
- An NPC's own outfit copy taken off and equipped again, the same instance in a later
  frame, goes back on (live preview).
- A give in the trade menu after console `killall` (2026-12-08, runtime 1.6.1170): a
  follower in three locked pieces, who survived it and could not talk for a while, was given
  a helmet, looted from a corpse or added by console alike. Every piece came off at once and
  stayed in her inventory (the window read nothing worn); Livery's log showed only the
  helmet taken off. The take-offs in the menu, which then put back on only pieces off
  without a lock, put none back on; once `Dressing::PutBackOn` took Livery's lock off such a
  piece first, all three went on again at the first take-off, so the lock had stayed on
  them. Every give did this until a fast travel; with a fast travel after `killall`, or in a
  new game without it, nothing came off.
- A script's `UnequipAll` on a follower in locked pieces (2026-12-08, runtime 1.6.1170;
  Elysium Estate's baths, whose trigger casts a spell that calls it on entry and, as they
  leave, adds, equips and removes a ring so that the worn-gear pass dresses them again), while
  Livery put pieces back on after a pass only in a trade or container menu: in the first runs
  the follower wore the pieces again after the bath; given Steel Armor in the trade menu before
  it, they wore the Steel Armor after it. With the put-back after every pass (same day, build
  v1.3.0-10-g3d323d1): carrying the Steel Armor, they wore nothing in the bath and their two
  pieces again as they left, one put-back in the log for each time they left; Steel Gauntlets
  given under an outfit with no item on the hands came off in the bath and went on again
  after it.
- An NPC in the own-outfit guard with no piece on (2026-12-01, a trial build for Nothing): with
  every worn item taken off and their outfit copies locked, a follower stayed undressed through
  3D loads, fast travel and the trade menu; a cuirass given there was not put on, and the
  take-offs that followed found nothing to take off.
- An NPC's hands emptied by `ActorEquipManager::UnequipObject` (2026-12-01, a trial build for
  Unequip weapons; a left-hand weapon or torch with the left-hand equip slot, the rest with
  none): out of combat they stayed unarmed (34 s seen) and drew a weapon again for a fight; left
  behind through a load door and met again, they were still unarmed after the 3D load
  (2026-12-02). Going through a load door with the player in a situation with Unequip weapons
  (2026-12-08, build v1.3.0-17-g3140001, whose unequip took Livery's lock off the shield), a
  follower went through a worn-gear pass that put her weapon and her shield on again. With the
  shield kept locked (build v1.3.0-19-gf6fb271, dressed from the window with Live Preview on),
  it stayed off through the door.
- Other mods' baths with the scene and bath hold (2026-12-08, build v1.3.0-17-g3140001, the
  user's check): a follower bathed by Dirt and Blood 2.38 or Bathing in Skyrim Renewed 2.7.11
  stayed undressed through the bath and wore the outfit again after it. In Keep It Clean
  3.15a's Riften pool (`UnequipAll`, a ring at the exit) the log showed nothing while she was
  in it and one put-back of her four pieces as she left (`Put 4 piece(s) back on ... after the
  game's worn-gear pass`).
- Situation outfits on a follower (§7): Town in a town and the default outside it; Cold
  outdoors by weather (a region that is not snowy, while cloudy weather still counted); the default
  during a fight and the situation outfit after it; the choices and the switching survive
  save and load.
- Clearing situation choices (§7): two cleared at once; Town cleared while in a town put
  the default back on at once; the cleared choices stayed cleared across save and load.
- Situation outfits on the player (§7): Town in Whiterun, Cold by weather, and the
  in-water condition when wading on foot (while a situation used it); no redress while a
  werewolf, and the right outfit on after turning back; wading on horseback is not in
  water; the choices survive save and load.
- Dressing while the capture window froze the game (Live Preview off, 2026-10-23):
  `EquipObject` and the assignment change the equipment data at once, so the window's list
  follows at once, but an NPC's new pieces get no 3D until their actor update, which the
  frozen game skips, while a copy taken back (`RemoveItem`) loses its 3D at once (the torso
  showed empty). `Set3DUpdateFlag(kModel)` + `Update3DModel` on the NPC right after the
  dressing shows the new outfit at once, in the frozen game. The preview's end does the same
  for an NPC when the game freezes next (`OutfitPreview::End` with `gameHalts`: Live Preview
  turned off, a switch to a target shown with it off): unticking the body armor, then switching
  to a group, left the torso empty (2026-12-01).
- Armor 3D left on an NPC (2026-12-12, `[Debug] DumpBiped`, Kestrel Gloves: ARMO slots 33+34,
  their wrist a shape of partition 34 alone; Farm Clothes 04: ARMO 32, addon 32+34+38):
  - An armor gets a whole 3D clone for each body slot its ARMO lists (`BipedAnim::objects[33]`
    and `[34]` each held one). An entry of a slot only the addon lists holds the addon as its
    item and no 3D.
  - `EquipObject` claims the entries at once (item and addon; the 3D comes at the actor
    update); `UnequipObject` leaves them until the update. An incoming armor whose ARMO lists a
    slot takes the holder's 3D off at once.
  - Armor that covers a slot only through its addon, put on while another armor's own 3D is in
    that slot's entry, takes the entry over with that 3D in it (item: the incoming addon). The
    update keeps the 3D and shows only the partition of that slot: the wrist over the clothes.
    When the gloves come off, only their own entries go, and the wrist stays, in normal play
    too. It goes once the entry changes owner (the clothes off, a copy taken back and put on
    again) or the 3D loads again. `bufferedObjects` was empty in every dump.
  - `Dressing::ClearLeftover3D` runs after each dressing on an NPC (`Dressing::Dress`, the
    preview's `Dress` and `Restore`, before preview copies go back). For an entry that has an
    addon as its item and holds 3D while no worn armor's ARMO lists the slot, it puts on and
    takes off again, in the same task, an unworn armor they carry whose ARMO lists that slot
    and no slot their worn armor lists. Its claim takes the 3D off.
- The player's model is rebuilt only while the game is halted (2026-11-21): the rebuild in a
  running game ended a concentration spell being cast (a situation on Healing's effect
  flipped back at once), and a running game shows the player's equip change without it,
  Live Preview on included.
- The trade-menu filter (§3) hides Livery's copies in the pickpocket menu too (2026-10-23):
  it fills its list through the hooked container-menu call sites.
- `ExtraUniqueID` across moves (2026-12-16 and 12-17, log): an item moved between a follower
  and the Wardrobe's storage container, either way, arrived with a new ID whose baseID is the
  destination and whose number was the lowest not in use there; the number a departed item had
  went to the next item, a copy Livery tagged or an item that arrived. No item kept its ID.
- Sources for the PreventRemoval semantics: Tailor `src/wig/WigEquipment.cpp`
  (prevents removal when worn, equip when unworn), SPID `SPID/src/Outfits/Helpers.h`
  (blocks the slot in `UpdateWornGear`).

## 7. Situations

An assigned actor has a row per situation, the presets Town, Castle, Home, Cold, Sleep and
those the user defines, in the window's order (docs/custom-situations.md §8,
`Situations::Order()`), and the Default, worn where none of them applies. A row is a list of library outfit ids (Nothing among them, §2), a random flag, the base and the
layer chosen and each outfit's selection chance (docs/situation-management-ui.md §1,
`src/OutfitRows.h`), and on the Default alone the items not in the Wardrobe it wears while it
has no base (`Row::pieces`). Every row reads its outfit from the library each time it goes
on. Each situation's name comes from `situations.json` (§4), a preset still named as installed
shown in the chosen language (`SituationStore::Name`): the window and the HUD show it as a
value of whole texts (`Wearing {0} for {1}{2}.`, `Wearing {0} as {1}{2}.` for the Default;
`Livery: {0} now wears {1} for {2}.`, `Livery: {0} now wears the default outfit.`), and the
log's own lines keep the key (`Situations::Name`). A removed situation offers no row
and nothing wears it. What follows is the base; a layer is chosen, picked and worn apart from
it (Layers below). Random off, the row wears `chosen`; random on, one of the list is picked as the row
goes on, in proportion to the outfits' selection chances (0 never; a row with every outfit at
0 is passed over), and kept until it changes, a forced redress keeping it while it is on the list,
and recorded as `chosen`, so turning random off keeps the last pick on. A click on the
die of the row worn on the Situations page picks again among the outfits above 0, the one worn
included (`Assignments::PickAnother`), and puts the pick on at once. Giving a row an
outfit (`OutfitRows::Give`) with random on puts it at the front of the list; with random
off it becomes `chosen` in the place of the outfit it replaces, which leaves the list, so
the list keeps its length. The Save page changes no row but by Create and Wear, which gives
the new outfit the row the Wardrobe page's Wear Now would (below) in one `Assignments::Change`, after
the library write, with one forced redress. The Wardrobe page's ticks change only the items the outfit leaves off on
the row its `Wear Now` uses, while that row holds it (docs/wardrobe-edit.md §2.2); its `Wear Now` changes
what the actor wears now: while they wear another outfit for a situation, its popup gives
the outfit that row (Yes, `OutfitRows::Give`, worn now); else the outfit goes to the situation
they wear it for, or the Default. The Default changes here only while it is in effect; the
Situations page sets it otherwise (docs/wardrobe-edit.md §2.3). While the player gets no copies
(`Request::carriedOnly`), that Apply first lists the ticked items they do not carry, before
its popup and any library write: OK goes on, greyed when they carry none of the ticked items;
Back changes nothing.
The Situations page (docs/situation-management-ui.md §3-§6) edits every row of the captured
actor by drag and drop, the random flags included, and the situations' names; each save,
0.5 s after the last edit or as the page is left, writes `situations.json` first, then replaces the rows
(`Assignments::SetRows`, the record only) and dresses them once (`Assignments::Refresh`,
at once, Live Preview on or off; a random row worn now wears the outfit it gained
first). Removing a situation writes `situations.json`, then clears the situation's rows
in this save (`Assignments::ForgetSituation`) and takes those wearing it out of it as Remove takes them out of a removed outfit; Restore Presets changes no row. An actor can have situation outfits without a default and then wears their
own clothes outside them. Restore forgets the choices with the rest. The
player has the same rows.

### Detection (`Situations::Evaluate`)

The situations an actor is in, the lowest in the window's list first
(`Situations::Applicable`); the first one whose row has a base to wear gives the base, else
the Default (`OutfitRows::Resolve`), and the first one whose row has a layer gives the layer,
else the Default's, if any (`OutfitRows::ResolveLayer`, Layers below). Every situation is its rules (docs/custom-situations.md
§2-§5, §8): the presets' as installed are below, edited like the user's. Evaluate reads only
the situations whose row holds an outfit for the actor. In combat a situation applies only
with `Allow during combat` on or with a State condition of In combat alone
(`SituationRules::AppliesInCombat`); neither holds for any preset as installed, so a fight is
fought in the default outfit unless one does. The rules are Tailor 3.0's
(`src/events/SituationHandler.cpp` and its policy headers). Verified in game in Livery
(§6) through the first release's fixed rules: Town, Cold by weather (while cloudy weather
counted), combat, in water by wading; through the model: Town, Cold by snow and by region,
Sleep, an NPC's Town in a player home. Not yet: Castle, Home. The presets as installed, and
what each condition reads:

- In water (no preset uses it; the State condition's `Wading` value is in water and not
  swimming, its `Swimming` value the swimming flag alone): the actor state's
  swimming flag, or the engine reports a water height
  relevant to them no lower than 40 units under their feet (wading counts); once they were
  told in water, they stay in it until that water is 60 units under
  their feet, so a shore does not flip it on and off. On a mount only the swimming flag
  counts: a rider's feet are above the water the horse wades.
- Sleeping (Sleep = State {Sleeping}): sit/sleep state `kWantToSleep` to `kWantToWake` (the other states are chairs
  and mounts), or on furniture flagged CanSleep. Vanilla beds never put the player into
  bed (Tailor's note in `SituationHandler.cpp`), so the player's Sleep needs a mod that does.
- Cold (Weather {Snow, Freezing region} and Outdoors): the weather read around the player,
  whoever wears it, is snowy (while the sky blends weathers, the last one decides until the
  new one is halfway in), or the climate where they stand is freezing (`RegionClimate`,
  docs/custom-situations.md §3): Survival Mode's freezing areas by the cell's regions and the
  player's height, Windhelm's city too; a place it does not class when a region of its cell
  has snow weathers for at least 40% of its weather chance; its ice caves. And the wearer is
  outdoors, Survival Mode's ice caves included; never otherwise indoors.
- Home (Location type {Player home}): the current location has `LocTypePlayerHouse`, for
  every actor. Town applies there too and is above it in the list as installed, so a home
  without a Home outfit wears the Town one.
- Castle (Location type {Castle}): the current location has `LocTypeCastle`. In Skyrim.esm these are the jarls'
  seats but Winterhold's longhouse (a house), and Solitude's Castle Dour with its Emperor's
  Tower; the DLCs add none. Each is a dwelling too, so Town applies there and is above it in the list as installed.
- Town (Location type {Town}): `LocTypeCity`, `LocTypeTown`, `LocTypeSettlement`,
  `LocTypeDwelling`, `LocTypeInn`, `LocTypeHouse` or `LocTypePlayerHouse`, for every actor. Keywords keep their editor IDs at runtime and are found by
  them; a location's own keywords only.

The conditions of the user's situations are in docs/custom-situations.md §3.

### Switching

A thread (`std::jthread`, no hook) queues one SKSE task per second, every `[Situations]
DressInterval` seconds (0.25 by default, 0.05 to 1; docs/DEVELOPMENT.md) while the
last task left someone's turn to a later one (here or for the groups), and none while nobody
has a situation outfit or waits for a dressing, no NPC waits for the groups and no sweep of
theirs is due (`Assignments::AnyWatched`, `GroupMembers::AnyWaiting`,
`GroupMembers::SweepDue`: every 2 seconds while the groups have someone to dress or release,
docs/npc-groups.md §5). The task does nothing
while the game is paused, the loading menu or the dialogue menu is up (a conversation does
not pause the game), the capture window is open or a preview
is on, since a redress would undo the preview's restore. For each actor with a situation
outfit, or still wearing one whose row a Remove cleared (a layer the Default had too), who is 3D-loaded and alive, the player not in beast form (a race without the
ActorTypeNPC keyword: werewolf, Vampire Lord; a vampire's race is not playable but has it; the transformation takes the gear off and puts it back
on), it evaluates the situations and, when they differ from the last poll's, calls `Assignments::WearFor`, which redresses only when the resolved
rows or the base or layer they wear differ from those worn (`worn`, `wornOutfit`, `layerRow`,
`layer` in the record). One dressing per poll, the groups' (`GroupMembers::Resume`) first:
when the weather turns for everyone, those due are taken in `Situations::DressPriority`'s order
(on screen, by the world camera's view frustum with walls not counted and the player always
counted, before the others; nearer the player first), and the others follow at the next
polls. The poll redresses an
actor at most once in 2 seconds; a change it holds back is not marked seen, so it is
evaluated again at a later poll. It holds back the same way, with a log line once per hold,
the change of an actor another mod has in a scene or a bath (§2 Keeping the outfit on), until
that mod lets them go. A change is acted on
once: a situation outfit that puts nothing on falls back to the default and is not tried
again until the situations change. A situation with `Unequip weapons` on
(`SituationRules::Rules::unequipWeapons`, not the Default's) takes off what both hands hold
(`Dressing::UnequipHands`: weapons, a torch, a shield; a spell stays) once, when a dressing
changes `worn` to it: the poll's (`WearFor`), a group's member's (`DressMember`, a new member
from the Default), or the window's (`Refresh`, `Change`: an outfit put on the row of the
situation they are in). When the Situations page's save turns the flag on, those who wear that
situation have their hands emptied as the window closes or switches target
(`Assignments::UnequipWeaponsWornFor`, while the flag is still on). Never while the actor is in
combat; a fallback to the Default never does, and a dressing that keeps `worn` and a 3D load do
not. Nothing as the base does the same on any row, the Default included, with no flag: once, when
a dressing on those paths puts it on (`worn` changed, or the base on the same row changed to
Nothing), the player included; not while they keep wearing it, at a 3D load or in the live
preview. A shield among the pieces stays off while they wear such a situation, or Nothing, out
of combat: the unequip leaves Livery's lock on it (sets it again if the unequip cleared it), so
the worn-gear pass's best-armor step does not put it on again (§6), and the put-back after the
pass, at a 3D load or as the window closes leaves it off (`Assignments::KeepsShieldOff`) and
locks it again when the lock is gone: the live preview takes every piece's lock off while it
runs (`SuspendLocks`), and a door's pass put a shield left unlocked so back on (2026-12-08). The
next dressing takes the lock off (`Dressing::Release`), and a player who takes it in a menu
gets it unlocked (`Assignments::UnlockTakenCopies`); its replacement as the menu closes goes
off again at once, locked (`Dressing::Replenish`). During a fight a put-back takes the lock
off and puts it on, which the engine's own equip cannot; once on, it stays until the next
dressing. Weapons and a torch are the engine's: a worn-gear pass can put them on again (§6).
With
`[Situations] Enable` off (in game `Enable situations`,
on by default), `Situations::Evaluate` finds no situation, so everyone resolves to the Default
(the player, group members, the member preview and the Situations page's colours included); no
row or file changes, and the Situations page stays editable with a line saying situations are
disabled. A flip on the settings page queues `Situations::SeeAnew` as an SKSE task and the poll
redresses at its usual pace. With `[Situations] NotifyChanges` on (off by default),
each such redress shows a HUD message naming what they wear now; after a fallback to the
default it says why instead (they carry none of the outfit's items, none could be put on, or
none is loaded). The window's messages add the same reason, and the log always has it. The Dress page's ticks,
the Wardrobe page's Wear Now and the Save page dress for the current situations at once. The trade menu's
opening runs one pass of the poll while paused, for the State value Bartering
(docs/custom-situations.md §5). The poll stops at `kPreLoadGame` and starts at `kPostLoadGame` and
`kNewGame`, forgetting what it last saw; the close of a window that saved the situations'
conditions or order, or restored the presets, forgets it too (`Situations::SeeAnew`), so
everyone is dressed for the situations as edited. The Situations page's save of changed
conditions or order dresses the captured actor at once when another row or outfit is due
(`Assignments::WouldRedress`); otherwise nothing runs, and the preview and the Dress page
stay as they are. A save of rows alone does the same when the rows their base and layer are
from are unchanged, no random row they wear gained a pick and nothing else is due
(`SaveLeftWornAsIs` in `Plugin.cpp`); a die's click and Refresh always dress them. The record's `pieces` describe whatever is worn,
so a situation outfit is kept on, locked and put back at 3D load like the default.

### Layers

A layer (`Library::Outfit::layer`) is worn over the outfit beneath, the base: a cloak and a
hat for Cold over whatever the actor wears otherwise. Each dressing derives the base and the
layer from the rows anew, so a base change keeps the layer while its situation applies, a
layer comes off when its situation ends, and a layer never goes over a layer.

- Kinds: whether an outfit is a layer is read from the library each time (`a_isLayer` of
  `OutfitRows`), so an outfit whose flag changed is worn as what it is now. Random off, a row
  wears `chosen` as the base and `chosenLayer` as the layer, each read by what it is now
  (`ChosenOf`): a field holding the other kind counts for that kind, and of two of one kind
  one is worn. Giving a row an outfit replaces only the one of its kind (`Place`, after
  `SortChosen` puts each in its own field).
- Resolution: the base row and the layer row are found apart (Detection above). A row has a
  layer when, random off, its layer has an item loaded, or, random on, a layer with an item
  loaded is on its list, at any chance: layers all at 0 draw none and end the walk as a draw
  of none does. A layer with nothing loaded is passed over, so a lower row's or another of the
  list is worn.
- Random: the bases are picked as before, among the bases only. The layers apart:
  no layer with probability Π(1 − min(c, 100) / 100) over the list's layers, else one in
  proportion to their chances (`OutfitRows::DrawLayer`), so one layer at 70 is worn 70% of
  the time and one at 100 or above means a layer always. A draw of none is kept as a pick is:
  the record holds the layer row with layer 0 until that row stops being the layer row, so a
  redress (rain, a cell change, a row edit) does not draw again. A layer worn stays on when its
  chance is set to 0 while another wearable layer of the list is above it; with every one at 0
  the row wears none at the next dressing (`OutfitRows::WearsLayer`). A layer gained by the row of
  the base or of the layer is worn as its pick (`Assignments::SetRows`). A row's die
  (`Assignments::PickAnother`) picks the base anew, the same one included, when their base is
  from it, and draws the layer anew, none or the same one included, when their layer is.
- Dressing (`Assignments` `Wear`): one list through the existing path, the base's pieces
  and the layer's that `OutfitRows::LayerOver` keeps, the base's first. A base piece that
  stays leaves off every layer piece sharing a body slot with it; then the layer pieces kept
  leave off the base pieces under them (`OutfitRows::Uncovered`). Every base piece stays when
  the layer keeps the items beneath (`Library::Outfit::keepBeneath`, the `Keep items beneath`
  tick); else only body armor (slot 32) while the layer has none, so a layer of gloves leaves
  on the cuirass that takes the forearms too, and its gloves stay off. A piece pushed off by
  either is never put on, so `PutBackOn` at 3D load cannot put it back and push the other
  off. The items a row leaves off apply to the layer as to a base, before `LayerOver`. A layer
  whose pieces all stay off still counts as worn (the summary line and the HUD name it).
- No base (no row has one, nor pieces): the layer goes over their own
  clothes (`overOwn`). `LayerOver` reads as the base the armor they wear once their own pieces
  from before and then their outfit items, in the slots left free (`Dressing::PutOnOutfitItems`),
  are back on (`Dressing::WornArmor`), less Livery's pieces from before and the layer's own
  armor; so a dressing right after their 3D load, ahead of `PutOwnClothesOn` below, reads
  their outfit items too. `Dressing::Dress` then takes nothing else off (`keepOthers`); the own pieces the
  engine pushes off for the layer's slots are noted in `takenOff` and go back on at the next
  dressing or release. `Dressing::TakeOffExtras` takes off only armor sharing a body slot with
  a worn piece, outfit items included, since their clothes are their own outfit's. Their
  outfit copies are not locked. Their 3D load takes their outfit items off and OwnOutfitGuard
  leaves out the pass's call that would put them on again (seen in game, 2026-11-24), so at
  their 3D load (after `PutBackOn`) and after each pass Livery puts them on in the slots no
  worn armor takes (`Assignments` `PutOwnClothesOn`, `Dressing::PutOnOutfitItems`), the
  copies an earlier build locked unlocked first; never from the trade menu's equip sink.
- A situation's base that puts nothing on falls back to the Default's under the same layer;
  a layer that puts nothing on (not carried, refused) is no fallback.
- Remove of a layer: the actors wearing it are redressed as for a situation outfit; a Default
  that held it does not get its pieces. Update redresses the actor when they wear it as the
  layer too.
- The window: the flags are ticked on the Save page's Create tab (`Layered outfit`, then
  `Keep items beneath` under its label, shown only while the first is on; docs/ui-redesign.md
  §4) and written by Create; the Edit page changes them (docs/wardrobe-edit.md §3); a flag changed on an outfit the captured actor wears redresses them at
  the Edit page's Done, on one they have on a row after the window's close (`MarkPending`), and the others who have it on a row are queued (`MarkPending`) as the flag is written. The `Keep items beneath`
  tooltip leaves the body armor rule above unsaid. A layer's icon carries a
  badge wherever an outfit's icon shows, its name is light blue there, and the icon
  shows `Layered outfit` on hover (docs/outfit-management-ui.md §1). Apply gives a layer to a row as its layer (docs/outfit-management-ui.md §4); the Dress
  page lists the worn layer's items under a heading of their own, and its unticked items are
  left off on the row by the base's rule, the base's ticked items being outside it; with every
  one unticked the layer is off for now only, and a layer leaves a row only on the Situations
  page (docs/realtime-dress.md). The previews show a layer over what they wear, by the
  same `LayerOver`. The summary line and the HUD name both outfits, `B over
  A` (`Livery: {0} now wears {1} for {2}.` with it for the base's situation, `Livery: {0} now
  wears {1}.` over the Default's or their own clothes), and a layer over their own clothes
  counts none of those as extra items.

Checks the design rests on:

1. The engine pushes off a worn piece by body-slot overlap, so `LayerOver` matches what
   equipping the layer piece would do (checked in game, 2026-11-24).
2. A layer over their own clothes: an own piece the layer pushed off (unlocked, in the
   inventory) is not put back by the engine's best-gear pass through a slot the layer leaves
   free (checked in game, 2026-11-24). An NPC's own outfit items are locked unworn
   (`LockOutfitCopies`); other own armor is not.
3. A layer over their own clothes stays with those clothes across a 3D reload and a cell
   reset (2026-11-24: their outfit items came off at a 3D reload and were locked; they stay
   since `PutOwnClothesOn`, checked in game).
4. The feel of an outfit whose layer flag changed after rows were given it (Kinds above;
   checked in game, 2026-11-24).
5. `Dressing::WornArmor` needs no 3D: it reads their inventory's worn flags, and every
   dressing is of an actor whose 3D is loaded (the poll and the redress at the window's close
   pass over the others, the window dresses the captured actor or the player); checked in the
   code, 2026-11-24.

## 8. Plan

Built and checked in game: the dressing core (§2), the library and the capture window
(hotkey Shift + V by default), the trade-menu filter (§3), situation outfits for NPCs and
the player (§7), the window's pages (docs/ui-redesign.md, docs/outfit-management-ui.md,
docs/situation-management-ui.md) and the chests (docs/chest-ui.md, behind the `Enable collections`
setting, off by default) and the user-defined situations (docs/custom-situations.md: the
conditions, one order for the presets and the user's, the presets' rules editable, behind the
`Enable custom situations` setting, off by default) and the NPC groups (docs/npc-groups.md:
the NPCs who fit a group's conditions wear its rows, the Groups tab, a group as the window's
target, behind the `Enable NPC groups` setting, off by default). Open:

1. Layer outfits (§7 Layers): in `main` since 2026-11-24 (pushed); checked in
   game: an existing save, a situation's layer and `B over A`, its end, the draws and
   Selection Chances, the Dress page's layer heading and its items unticked, the Wardrobe
   page's preview after Apply or Save, `Keep items beneath` (on and off, over a base and over
   their own clothes, the body armor rule, the Dress page's Apply), a layer over their own
   clothes across a 3D reload, checks 1, 2 and 4 of §7 Layers, the diamond badge on every
   outfit icon, a size larger, with the layer's name light blue and `Layered outfit` over the
   icon on hover, the Edit page's preview of a layer, the dice picking the one worn again at
   times, the Save page's ticks, the `Layered outfit` tick's example line, a layer over their
   own clothes after its situation changed while they were away, the Icon sort's layers after
   the other outfits, `outfits.json` staying `"version": 1` until an outfit is a layer and
   returning to it when none is, the `Layered outfit` and `Keep items beneath` ticks on the
   Create tab and the Wardrobe page (their place on each, and the badge's
   size), Wear Now and Create and Wear of a layer, with and without a situation's
   outfit worn, the other previews. Tableau's `lib/sarrai-common` is not bumped to the icon
   badge.
   - In game, open: Save's `Layered outfit: on` / `off` and `Keep items beneath: on` / `off`
     lines; a layer alone on an NPC Livery does not dress (their clothes stay).
2. The open in-game checks: quickload with the window open, then New Game; the player's
   left-hand weapon back after a shield preview.

## 9. Piece icons

- The piece list draws an icon left of each piece's name (`src/PieceIcons.cpp` picks it,
  `Theme::TickRow` draws it). An icon is a white PNG, square, any size, tinted on draw, at
  `Data/SKSE/Plugins/Livery/icons/<iconSource without .swf>/<iconLabel>.png`, matched ASCII
  case-insensitively. Every PNG there is loaded at the overlay's start with its halvings
  down to 1 pixel, and a row draws the smallest one still as wide as the icon on screen:
  ImGui's DX11 sampler reads only a view's top level, so each halving has its own view.
- A piece shows the icon the game's inventory shows for it with SkyUI and I4, whenever Livery
  may use that icon's art: Livery ships every icon of an icon swf whose art it has permission
  for, and reads SkyUI's rules and I4's as below.
- A piece starts with the icon SkyUI 5 gives its armor (`processArmorIcon`): the label by
  weight class and main slot (`lightarmor_*`, `armor_*`, `clothing_*`; `armor_amulet`,
  `armor_ring`, `armor_circlet`; else `default_armor`) under `skyui/icons_item_psychosteve`,
  tinted `#756000` for Light, `#6B7585` for Heavy and `#EDDA87` otherwise. SkyUI 6's cloak
  and backpack (slots 46 and 47, the main slot when it is the lowest an armor covers and none
  of SkyUI 5's named slots is covered) take `clothing_cloak` and `clothing_backpack` whatever
  their class, in their class's colour, and the Type `Cloak` and `Back`.
- Then the rules of Inventory Interface Information Injector (I4), read at `kDataLoaded`
  as I4 reads them: `SKSE/Plugins/InventoryInjector/<plugin>.json` for each active plugin,
  in load order, comments and a comma before a closing bracket allowed as I4 allows them.
  Each rule a piece matches sets the icon, the colour and the Type text
  (`subTypeDisplay`) it assigns, so a later rule wins field by field. Livery reads only the rules for `formType: "Armor"` whose
  match uses `keywords`, `formId` and `parts` alone; an array there is conditions that must
  all hold, `{"anyOf": [...]}` one met by any of its values. A rule's icon whose PNG is
  missing is ignored and the earlier icon stays; a rule without `iconSource` names
  SkyUI's swf.
- A piece's Type column shows the Type text of its rules in place of SkyUI's slot name, as
  SkyUI with I4 does; the column still sorts by slot. A `$` key is looked up in the game's
  translations (`Interface/Translations/<name>_<sLanguage>.txt`, through
  `SKSE::Translation::Translate`) when the window lists the pieces; a key with no
  translation is ignored and the earlier text stays, so a raw `$` key never shows.
- Keywords are tested by editor ID when the window lists the pieces, so those KID adds count.
- While the player gets no copies (`Request::carriedOnly`), every piece
  list draws the rows of `PieceGroup::kNotCarried` at half opacity, with the reason on hover.
  Their ticks and what they do stay as they are.
- The tick rows (the Dress page's and the Wardrobe page's) draw marks after a piece's name
  (`Theme::RowMark`), in this order: SkyUI's enchantment bolt
  (`Data/SKSE/Plugins/Livery/textures/skyui-enchant-bolt.png`, `inventorylists.swf` symbol
  `enchIcon`) tinted in its blue `#A2BEFF` on an enchanted piece, then a hammer drawn in code
  in pale orange `#F2B880` on a tempered one (a hammer alone sits where the bolt would). Over the bolt
  alone they show the game's description of the enchantment (`MagicSystem::GetMagicItemDescription`); over the
  hammer alone, its quality as the game names the item: the text inside the name's last parentheses
  (`Fine` from `Iron Helmet (Fine)`), else the whole name, from an `ExtraTextDisplayData`
  built apart from the copy, so the inventory does not change. Both are read when the window
  lists the pieces, and again after each change that redresses the actor (`ActorPieces`).
- Both marks are those of the copy the row stands for: of a piece the actor carries, the worn
  copy, else the best one as Dressing ranks copies (enchanted, then most tempered;
  `ExtraEnchantment`, `ExtraHealth`); under Player's Inventory, the copy the player
  would hand over, the best unworn one, the worn one only when it is the only copy. A copy
  without an enchantment of its own, and a piece nobody carries, have the armor's own
  (`formEnchanting`); a piece nobody carries is never tempered.
- Magic icons: the Situations page's spell lists (the `Add spell` popup's, `Theme::SelectRow`,
  and a Spell row's lines, `Theme::IconText`) draw before a name the icon SkyUI 5 gives the
  item (`PieceIcons::ResolveMagic`, read when the window lists the spells), from the base
  effect of its costliest effect, as SKSE hands the menus an item's school, resistance and
  actor value. A spell (`processSpellIcon`): `default_alteration`, `default_conjuration`,
  `default_illusion`, `default_restoration` by school; a Destruction spell `magic_fire`
  `#C73636`, `magic_shock` `#EAAB00` or `magic_frost` `#1FFBFF` by what resists it, else
  `default_destruction`; no school, `default_power`. A scroll: `default_scroll`, in the
  resisting element's colour (shock `#FFFF00`). A potion (`processPotionIcon`): food
  `default_food`, with the potion's use sound `food_wine`; a poison `potion_poison` `#AD00B3`;
  else by the actor value, `potion_health` `#DB2E73`, `potion_magic` `#2E9FDB`, `potion_stam`
  `#51DB2E` (each with its rate and rate multiplier), `potion_fire`, `potion_shock`,
  `potion_frost` in the spells' colours; else `default_potion`. An ingredient:
  `default_ingredient`. SkyUI names the rest by the menu's entry, so Livery goes by the spell
  type: a power or lesser power `default_power`, a shout's word `default_shout`, anything else
  (an ability, a disease) `default_effect`. An icon SkyUI gives no colour is drawn in the
  skin's text colour (`RowIcon::textColor`). No I4 rule is read for these: I4's `Skyrim.json`
  assigns the same.
- Livery ships a PNG for every label of SkyUI's `icons_item_psychosteve.swf` (PsychoSteve's
  art, and Jelidity's SkyUI 6 additions) and of `I4IconAddon/icons.swf` (Jelidity's art),
  rendered from the swf frames as is, with their permission (`icons/ICON-CREDITS.txt`). Other
  icon packs' PNGs are not in the repository.
- Outfit icons use the same PNGs (§4: an outfit's `icon` and `color`). The outfit rows, their
  drag copies, the icon fields (the Wardrobe page's, the Create tab's, the Update tab's, shown
  only) and the outfit names over the Load page's and the Situations page's outfit details draw the outfit's icon
  tinted with its colour; a key whose PNG is not loaded draws the default key's PNG in that
  colour. The picker offers the keys of `OutfitIcons::kKeys` whose PNG is loaded, in that
  order: SkyUI's slots (helmet, circlet, body, hands, feet, necklace, ring, shield; each
  heavy, light, clothing), Jelidity's cloak and backpack, SkyUI's other items (weapons, the
  schools of magic in the game's order and magic effect, the elements, book, potion, misc),
  then BOOBIES' `bodyparts` from head to feet; ten to a row. An icon drawn the same as one listed is left out (SkyUI's forearms and calves,
  BOOBIES' torso, ring and circlet). The colours are `OutfitIcons::kColors`, each a key, a name
  and a tint: three rows of ten, the colours, then each `- Light` and `- Muted`
  (the leftmost of those rows are Nordic silver and Ash grey); each row
  Bone white, Snowberry red, Sheogorath pink, Deathbell purple, Jazbay blue, Coldharbour
  cyan, Glass teal, Spriggan green, Luna yellow and Dwarven gold. A key is never changed once
  shipped; a tint may be.

## 10. Translations

- Every text Livery shows the player comes from `LIVERY_STRINGS` (`src/Strings.h`): an id
  and its English. English on purpose: the log's own lines, the JSON keys, what a file's
  check says of a file it cannot use (`SituationTable::Parse` and the like, in the log
  only), popup IDs, and the outfit list's category filter, which is hidden (`kShowFilter`).
  The HUD's messages are logged as shown, so those log lines are in the chosen language.
- The settings page is drawn in SKSE Menu Framework's font, which has a language's letters
  only while the player turns that language on in the framework's font settings (`[Fonts]
  EnableJapanese` and the like; it never follows `sLanguage`). Each frame the page asks the
  font for a glyph of `Strings::Probe` (`ImFont_FindGlyphNoFallback`); without it, or on a
  framework without that export, the page is in English (`Strings::English`) under
  `kSetFontHint`, which names `kLanguageName`. The log keeps the English option names. sarrai-common's widgets get their own words through
  `Theme::SetTexts`, right after `Strings::Load`.
- A sentence with a name drawn in a look of its own (an outfit after its icon) is one text
  with values; `Strings::Pieces` gives it cut at them (at `Strings::Load`, so drawing
  allocates nothing) and the window's `RunsOf` puts each value's part in its place. A
  sentence is never built from fragments, so a translation can order it freely; the HUD's
  dressing sentences (`LIVERY_STRINGS_HUD_DRESSING`, built in `src/Assignments.cpp`) are a
  main clause, then notes that each take the sentence so far as `{0}` (`kHudNoteNotCarried`,
  `kHudNoteRefused`), then `kHudEnd`, and the summary line takes its
  `kGap*` text as `{2}`, so each part is still a text a translation orders. `Strings::Format`
  fills a text's values; `Strings::English` gives the table's English whatever the language.
- `Data/Interface/Translations/Livery_JAPANESE.txt` ships with Livery, deployed and packaged
  with it, and so does `Livery_ENGLISH.txt`, the translators' template: the table's texts in
  its order, written by the hidden test `[.write-template]`. The unit tests fail while the
  English file differs from the table or the Japanese file lacks a text, so a new text is
  never shipped untranslated by mistake (docs/DEVELOPMENT.md, Translations). The test build
  links no `src/Strings.cpp`: `test/StringsTests.cpp` defines `Strings::Get` as the English.
- `[UI] Language` in `Livery.ini` picks the file: `Auto` (the default) is the game's
  `sLanguage`, another value a language name (letters, digits and `_`). `Strings::Load` reads
  `Data/Interface/Translations/Livery_<language>.txt` once, first at `kDataLoaded`; until then,
  and without the file, every text is English.
- The file: one text a line, `$Livery_<id without k>`, one or more tabs, the text. UTF-16 LE
  with its byte order mark, as the game's translation files, or UTF-8; a file in neither is
  not read. `\n` is a line break, `\\` a backslash. A text with values names them `{0}`,
  `{1}`... and may leave some out; `{{` and `}}` are braces. A text with any other brace, or a
  value it is not given, keeps the English and is logged; so are unknown ids. A text is given
  the values its English names, the four time texts (`kTimeAm`, `kTimeAmMinutes`, `kTimePm`,
  `kTimePmMinutes`) three whatever their English names (`Strings::Detail::ValuesGiven`): `{0}`
  the hour of 12, `{1}` the minutes, `{2}` the hour of 24, so a translation can write
  `{2}:{1}`. Lines not starting with `$` are notes.
- The log names the language and how many texts the file gave (`Language = JAPANESE (Auto)`,
  `Read 586 of 586 texts from Livery_JAPANESE.txt`).
- A label that is also an ImGui ID (a tab, a button) changes with the language; the language
  stays for the whole game, so every use of the label through `Strings::Get` agrees. A popup's
  ID stays English: popups have no title bar, so it is never shown.
