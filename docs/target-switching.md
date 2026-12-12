# Switching the target

The window's target (the actor, or the NPC group, whose outfits it edits) can be changed from
inside the window, without closing it and aiming the hotkey again. When the new target stands
near the player the camera moves over to them, keeping the view it had of the one before.

Steps 1 to 5 (§10) are built and checked in game, step 5 being a group as a target
(docs/npc-groups.md step 7); the rest is not built.

## 1. Scope

- In: a target dropdown on the Dress and Situations pages, in a window that only saves too; an
  actor or a group as the target; the camera carried over to a near target; a far target or a
  group previewed on the actor in view; the Dress page on a target whose inventory cannot be
  read.
- Later, as a step of its own: keeping the carried camera out of walls (§8).

## 2. Names

- **Target**: who the window edits. An actor (the player or an NPC) or a group.
- **Near**: an actor whose 3D is loaded (`Actor::Is3DLoaded`) and who stands within
  `kNearUnits` (4096, a file constant in `src/Plugin.cpp`; an exterior cell's side) of the
  player, in a straight line, the height counted. Measured from the player, never from the
  target before, so a chain of switches cannot carry the camera away. Cells are not asked: an
  exterior cell border would refuse someone a step away, and an interior is one cell however
  large. **Far**: any other actor.
- **Actor in view**: the actor the camera and Live Preview show. The actor the window opened
  on, then the near actor chosen last. A far target or a group never becomes it.
- **Access**: what the hotkey access settings give an NPC (`Settings::AccessOf` of their
  `Settings::AccessTier`): Full management, Save only, or none.
- `FreeCamera::Retarget(RE::Actor&)`: sarrai-common's function (§5).

## 3. Target dropdown

- The title of the Dress page and of the Situations page (`Dress #{Name}`,
  `Situational Outfits for #{Name}`) is a dropdown, its rows the names alone, same font
  and size as the title today (`Theme::BeginHeadingDropdown`: the title, then the skin's
  dropdown arrow). No other page has one. A window that only saves (`Request::saveOnly`) has
  it on its Dress page. A group's name in the title follows the Groups tab's icon
  (`HeadingIcon::kPeople`), in the palette's emphasis.
- Its list: actors first, then a separator line, then the groups not removed (only with
  `Request::offersGroups`), each after the Groups tab's icon. The target now is marked; an actor
  whose 3D is not loaded (§7) is greyed. The list is built once, as the dropdown
  opens (`Request::onListTargets`, answered through `CaptureWindow::SetTargets`); taller than
  the screen allows, it scrolls. The order is `src/TargetOrder.h`'s.
- Near actors offered, in this order, nobody twice:
  1. The player.
  2. The actor the window opened on.
  3. NPCs with Full management: followers and spouse, then friends, then other NPCs.
  4. NPCs with Save only: followers and spouse, then friends, then other NPCs.
- Within each tier of 3 and 4, those Livery dresses come first; then the nearest to the
  player first. Livery dresses an NPC here when the user assigned them; an NPC group's member
  does not count.
- Of the other NPCs Livery does not dress, only the `kOthersOffered` (10, a file constant in
  `src/Plugin.cpp`) nearest are offered, counted apart for 3 and for 4. Nobody else is cut.
- Not offered: an NPC whose access is none, anyone the hotkey refuses (a child, a creature),
  corpses (an actor raised by Reanimate is offered), NPCs in combat and the disabled
  (docs/design.md, Combat and corpses). The target now is always listed.
- Far actors offered, after the near ones: those Livery dresses in this save (an assignment in
  the co-save, `Assignments::ActorsAssignedByHand`) who are in memory, by their names. First
  those with 3D, the nearest first; then those without 3D whom the hotkey gives Full
  management, as found (`TargetOrder::Rank::kAway`). An actor not in memory (a non-persistent NPC whose cell is not
  loaded) cannot be found and the co-save holds no name, so nobody else far is listed.

## 4. Switching

- The target before is left as the window's close leaves it: the Situations page's edits are
  saved, the Wardrobe page's unsaved-changes alert asks first when it would at Exit (Back
  cancels the switch), Live Preview ends on them, the redresses queued for the close run
  (`RedressAtClose`), and the Dress page's ticks and what it loaded are let go. A pick on the
  Dress page with ticks not applied asks first (docs/ui-redesign.md §1; Discard Changes
  switches, Back cancels).
- The window stays open on the page it shows, where it stands on the screen, built again for
  the new target as the hotkey builds it (the item list, the rows, the handlers;
  `CaptureWindow::Switch`). To an NPC with Save only it becomes the window that only saves,
  and from there to someone with Full management the full window, on the Dress page both
  ways. The hotkey's checks run again first; a refusal, or an actor gone, changes nothing and
  shows its reason in the window.
- The Groups page's Dress and Set Situations (docs/npc-groups.md §9) pick the selected group
  as the dropdown would, once the page's edits are saved, and the window then shows the Dress
  page or the Situations page (`PendingLeave::pageAfterSwitch`); a refusal leaves it on the
  Groups page. With that group the target already, they only change the page.
- A near actor becomes the actor in view: the camera moves (§5), the movement hold
  (`src/MovementHold.cpp`) goes to them, and with Live Preview on (the tick as it was) the
  preview begins on them and they turn to the player with a greeting, as at Open; a refusal
  greys the tick with its reason, as at Open.
- A far actor or a group leaves the actor in view, the camera and the hold as they are (§6).
  One without 3D is taken only while Livery dresses them by the user's assignment and the
  hotkey gives Full management.
- Every step runs on the game thread (an SKSE task), in this order: the saves and the alert,
  then what the close does to the target (`LeaveTarget` in `src/Plugin.cpp`:
  `OutfitPreview::End`, the queued redresses, the hold and the greeting's end), then the new
  target's data with `OutfitPreview::Begin`, then `FreeCamera::Retarget`, as Open's
  `BeginCamera` follows the preview. Saving stays blocked throughout.

## 5. Camera

`FreeCamera::Retarget(actor)` moves the free camera from the session's actor to `actor` and
makes `actor` the session's actor. Without `Begin` it does nothing and returns false, and the
window gets no camera input, as at Open. Game thread.

- Read before the move, against the actor before, in that actor's own frame (their heading
  `GetAngleZ`, their feet `GetPosition`): the camera's offset forward of them, to their right
  and above their feet, and the camera's heading less theirs. A right drag's pan is part of
  the offset; nothing else is kept for it.
- Written: the new actor's feet plus the same three lengths in the new actor's frame; the
  camera's heading is the new actor's plus the same difference; the pitch stays. Someone seen
  from the front is followed by someone seen from the front.
- The height is measured from the feet and is not scaled by the actors' heights: on the same
  floor the camera keeps its height whether the new actor crouches or is shorter, and it goes
  up a floor with an actor upstairs.
- The session is read again as `Begin` reads it, for the new actor: the actor a left drag
  turns around, `anchor`, `actorStart`, `actorHeight`, `startDistance`, `startSide`,
  `startRise`. A glide or an eased wheel step under way ends. The place written always stays
  inside `MoveLimits`, since each bound stretches to the start.
- The move is made at once, with no glide.
- To the player while the game was in first person: their third-person model is shown as
  `Begin` shows it, and `End` hides it again. Away from the player: it stays shown until `End`.
- With no free camera (`Begin` refused: on a horse, seated) nothing moves; the rest of the
  switch is unchanged.
- sarrai-common change: Tableau builds with it unchanged.

## 6. Preview on the actor in view

- On a far actor, a tick on the line under Live Preview's, `Preview on #{Name}`
  (the actor in view's name, `Request::inViewName`), off each time such a target is chosen. A
  near target, a group and a window that only saves do not show it. Its tooltip: `Keeps the game
  running and shows the selected items on #{Name} instead.` / `#{Name} gets their own outfit
  back afterward.` A refusal greys it with its reason; Live Preview keeps its own.
- Off: Live Preview is greyed with its reason (`#{Name} is too far away to preview.`); nothing
  is shown on anyone. The pages behave as they do on a target with Live Preview off. The view
  shows nobody the window is about, so the window goes to the screen's middle; the tick, or a
  switch to a target the view shows, puts it back beside the character. A window the user
  dragged stays where they left it (`State::placedMiddle`, `movedByUser`).
- On: `OutfitPreview::Begin` runs on the actor in view with the ticked items, and the ticks,
  an outfit selected on the outfit pages and a row's outfit show on them as they would on a
  near target. The preview's own path covers the items they do not carry: a plain copy is
  added, and `End` takes it back; their own locks are off for the preview and back at `End`
  (`Assignments::SuspendLocks`). Enchantments and tempering of the target's copies are not
  shown. A dressing of a far target with 3D ends it and begins it again on the actor in view
  (`DressCaptured`, `g_inView` in `src/Plugin.cpp`).
- On a group the preview begins as the window turns to it, with no tick of its own, on the
  actor in view as the group's member, and stays on while the window shows the group; Live
  Preview's tick only lets the game run, as for a near actor. The group's rows alone, merged as
  for a member (`GroupMerge::Merge`), are read against the situations that apply to the actor
  in view now, as a member's dressing reads them (`Assignments::WouldPick`): a situation the
  group has no outfit for is passed over, the layer is chosen by the same rule, and a random
  row draws once for the preview. The draw is kept while the window shows the group and
  recorded nowhere; that row's die on the Situations page draws it anew. Each outfit leaves off
  the items it leaves off on the group's row (`Assignments::ArmorOf` with the merged rows). The
  Dress page ticks those items under the outfit's heading and the layer's, the outfits' other
  items unticked under them (`UnwornOutfitGroup`, as on an actor), their other worn items
  unticked.
- Under a group's name, `Previewing on #{Name}` (the actor in view), then `Wearing A for
  Town.` (`Wearing A as Default.`; `B over A` with a layer), or why the group gives them
  nothing: `This group has no outfits yet.`, `#{Outfit}'s items are from plugins that are not
  loaded.`, `Not dressed by Livery for the current situation.`, or with situations off `Not
  dressed by Livery. This group has no Default outfit.` Items not worn are not counted there.
- The Situations page colours a group's Situation List and the Edit situation popup's
  conditions as an actor's, for the actor in view as the group's member: the group's rows as
  written, read as the preview reads them (`AttachGroupChecks` in `src/Plugin.cpp`), so the
  situation in green is the one the preview wears.
- A group's preview follows every write made while the window shows it (the Situations page's
  save, an Apply, the Dress page's Update, Clear Group Outfits, an outfit saved or removed):
  its picks stay while their rows keep them, an outfit an Apply gave a row is shown as that
  row's pick, and while the actor would wear the same items nothing moves, so the Dress page's
  ticks stay (`FollowMemberPreview` in `src/Plugin.cpp`), as they do after the Dress page's own
  ticks left items off on the rows (`MemberPreview::keepTicks`). The ticks dress nobody on a
  group (§7). The Situations page's Refresh reads the situations that apply to the actor in
  view again the same way, with no write (docs/situation-management-ui.md).
- Nothing the preview does reaches the target or the actor in view's rows.

## 7. Dress page on a far actor or a group

| Target | Item list | Ticks |
| --- | --- | --- |
| Near actor | as today | dress them (docs/realtime-dress.md) |
| Far, 3D loaded | theirs, as today | as a near actor's; only the camera stays |
| Far, without 3D (in memory) | theirs, as dressed for the Default | written for the Default, worn at their 3D load |
| Group | the actor in view's and the player's | dress nobody; the outfits' items unticked are left off on the group's rows |

- "Theirs, as dressed for the Default": as a near actor's list would be after a dressing for
  the Default alone, worked out without dressing them (`Assignments::AtDefaultOf`, read again
  after each change to their rows): the Default's outfit, its items the row leaves off
  unticked, and its layer under their headings, ticked, those they carry no copy of included;
  the Default's items not in the wardrobe under `Not in Wardrobe`; with no Default, their own
  clothes, those Livery took off for a situation's outfit included (`Outfit (Unmanaged)` for
  outfit items). Livery's copies that dressing would take back are not listed. Under a base
  their own armor in slots it leaves free is not read: it shows unticked. A random Default
  shows what they wear for it, else its last pick, else the first on its list. The player's
  armor follows as usual.
- "The actor in view's and the player's": the actor in view's armor under one heading,
  `#{Name}'s Inventory` (their name, `Request::inventoryOwner`), then the player's other armor
  under the player's heading, with `Add from Wardrobe...` and `Add from Collection...` as
  usual. Opened on the player, the player's items alone. For an actor Livery dresses, their
  own clothes it took off are listed too, their outfit copies included, which an actor's own
  window leaves out (`Assignments::OwnClothesOf`, `CollectArmor`'s `own`). When the group gives
  them nothing to wear now, their own clothes are ticked and previewed: what they wear, or for
  one Livery dresses what a release would leave on them, their worn armor less the copies it
  added, then their own it took off (`InViewPieces`).
- `Save to Wardrobe...` works on every target, and so do the Create tab's and the Update tab's
  `Wear Now` ticks (Create and Wear, Update with Wear Now; on a group `Apply Now`, Create and
  Apply: they give a row of the group's, below).
- `Restore Outfit` is hidden on a group and on an actor without 3D. A group has `Clear Group
  Outfits` in its place, greyed while none of its rows holds an outfit: its popup asks `Clear
  outfits of #{Group}?`, over `Every outfit is taken off this group's situations.` and `Its
  members go back to their own clothes.`, then Clear / Cancel. Clear takes every row off the
  group in `group-rows.json` (`GroupStore::ClearRows`); its name and conditions stay, and its
  members are judged again once the window closes.
- Far actor without 3D: the window names the Default's outfit and layer as the ones they wear
  for the Default (`Request::wornOutfit`, `wornLayer`, `g_awayActor`), the line under their
  name included, and every page acts as on a near actor dressed so, but no die is a button
  (`Request::unloaded`). The Dress page's ticks go on as on a near actor, read against that
  Default (`Assignments::WearTicksAway`, docs/realtime-dress.md): the unticked items of its
  outfit and layer are left off on the Default, and the rest is an adjustment their next
  dressing wears when the Default is due with that outfit and layer; over their own clothes or
  the Default's items the ticks become the Default's items (`AssignAway`). Update and Wear
  work as on a near actor. The ticks, the Wardrobe page's Wear Now (its tooltip `#{Name} is not
  nearby.` / `They change into #{Outfit} when you next meet.`) and Save, `Create and Wear`
  and the Situations page's save write their rows at once (`Assignments::AssignAway`,
  `ChangeAway`, `SetRows` with `MarkPending`) and put nothing on them. The HUD is hidden while the window is open, so the line under their name says it
  while the dressing waits (`Choices::pending`): it ends `until they are next nearby.`, or
  reads `Not dressed by Livery until they are next nearby.` with nothing of Livery's on them.
  The record waits for a
  dressing (co-save `PEND`, docs/design.md §5): the situation poll dresses them anew once their
  3D is loaded and the window closed, and the copies of the pieces they do not carry are made
  at that dressing. Nothing moves from the player's inventory (docs/ui-redesign.md §3); those
  pieces become copies. The Situations page offers the places and spells around the player
  and reads no condition for them.
- Group: a group's row holds outfit ids, with the items each leaves off (docs/npc-groups.md
  §4). As the window closes or turns to another target, or with a save that dresses the group
  (`SaveRequest::groupTicks`, after the library write; docs/realtime-dress.md), the ticks of
  the outfit and the layer the preview shows go to the group's rows they are shown for
  (`Request::onGroupTicks`, `WriteGroupTicks`); a tab leaves them. Their unticked items are left off there,
  as an actor's ticks leave them (`OutfitRows::ExcludedByTicks`; nothing for an outfit with
  none of its items ticked), `group-rows.json` written only for a change. Its other ticks give it
  nothing; Exit or a switch with those changed asks `Discard your changes?`, naming the group
  under it and how to give it the changes, and lists those changes alone
  (`UnappliedTicks`, docs/ui-redesign.md §1); the outfits' ticks go to the rows either way.
  A refused write is shown on the Dress page after the save and logged on a close or a switch. Its Update, shown while the preview
  wears a library outfit, updates that outfit with the ticks less the layer's after the same
  popup as on an actor (`Library::Update`): no row changes, the preview follows the outfit as
  written, and the group's members wearing it are dressed anew once the window is closed
  (`Assignments::MarkPending`). `Create and Apply`, the Wardrobe page's Apply and its Save and
  Apply give the outfit to a row of the group's as they give an actor's: the Default (the
  popup asks first when the Default holds another of its kind: `Apply A as this group's
  Default?`, the title naming the group), or, while the preview wears another outfit for a
  situation, that situation's row after Yes on the popup an actor gets (`#{Name} is wearing B
  for Town.`, naming the actor in view). On a group these keep Apply in their labels (`Apply to
  #{Group}`, `Apply Now`, `Create and Apply`), since they dress nobody. The Wardrobe
  page's Apply leaves the items unticked in its list off on that row, and an outfit's details
  opened from a row on the Situations page tick its items for that row, as on an actor.
  Nothing moves from the player's inventory; members get copies as they are dressed. The write
  to `group-rows.json` comes first, and a refused or failed one changes no member; a Create and
  Apply or a Save and Apply the group cannot take (groups.json or group-rows.json unreadable,
  the group gone) is refused before the library write.

## 8. Keeping the camera out of walls

A later step. After §5's place is found, a ray from the new actor's chest to that place
(`TES::Pick` with a `bhkPickData`, or `bhkWorld::PickObject`); on a hit the camera stops a
little short of it, on the same line, so the angle stays and the distance shrinks.
`minActorDistance` wins over the hit. Not known yet: the collision filter that leaves out the
actor, other actors and worn items; to be taken from an open-source SKSE plugin that casts
such a ray, named in this section, then checked in game. A wall beside the camera, not between
it and the actor, is not seen by the ray.

## 9. Checks in game

- Camera: a switch between two NPCs facing different ways, on different floors, one
  crouching; to and from the player, from first and third person; with Live Preview on and
  off; someone just inside and just outside `kNearUnits`, outdoors across a cell border.
- Where `GetPosition` is for an actor riding, seated, in a bed, swimming or ragdolled; a
  camera that jumps there needs a rule of its own.
- The Dress page's ticks or an Apply on an NPC without 3D, a save and a load, then a visit: they are dressed once their
  3D loads (`Dressed <FormID> for ..., their rows changed while away`), and not again after
  the next load.
- The player's third-person model after a switch to them from first person, and after `End`.
- Preview on the actor in view: copies gone after `End`; the actor in view's locks back on.

## 10. Implementation order

Each step is a branch from `main`, built, checked and merged before the next; steps 2 to 4 are
stacked branches, checked in one session.

1. Done: `FreeCamera::Retarget` and a switch among near actors on the Dress page, a window that
   only saves included (§3–§5), for the feel of the camera, of `kNearUnits` and of
   `kOthersOffered`. Checked: the dropdown's list, switches among NPCs and to and from the
   player, the camera carried over.
2. Done: the Situations page's dropdown (a pick saves the page's edits first, as a tab does);
   far actors with 3D, Live Preview greyed on them (`{0} is too far away to preview.`) and its
   tick taken back at the next near actor.
3. Done: far actors without 3D, in memory (§3, §7), dressed at their 3D load.
4. Done: preview on the actor in view (§6).
   Steps 2 to 4 and §9 checked in game in one session.
5. Done: groups as targets (§6, §7), docs/npc-groups.md's step 7, checked in game.
6. The wall check (§8).
7. Texts into `LIVERY_STRINGS` with their Japanese lines; docs/design.md, docs/ui-redesign.md,
   the README and the Nexus page. CLAUDE.md §2.1 holds the Dress page's write to
   `group-rows.json` (docs/npc-groups.md step 8).
