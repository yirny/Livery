# Situation management

Written 2026-10-21 for the AI that implements it, from the user's draft and the decisions
made on it; current spec only:

- The rows: per-row outfit lists, the random flag, the chosen outfit, the selection
  chances (§1); the co-save records that keep them are in design.md §5.
- `situations.json`: situation names, removed situations, the names in sentences (§2); its
  version 2 (the user's situations, conditions, the order) is in docs/custom-situations.md §6.
- The Situations page (§3-§6).

Terms: a *row* is the Default or one situation, per actor. The *preset situations* are
the ones Livery ships: Default, Town, Castle, Home, Sleep, Cold (the ids up to
`Situations::kPresetCount`); the others are the user's (docs/custom-situations.md).

## 1. Rows

Per actor, per row:

- `outfits`: library outfit ids, and Nothing (design.md §2) as a base, in the user's order. The
  order means nothing to what is worn; it is only how the page lists them.
- `random`: off by default.
- `chosen`: the base worn with random off, 0 for none. With random on, the last base picked,
  recorded by `Assignments` as the row goes on. It is always on `outfits` or 0.
- `chosenLayer`: the layer worn with random off over the base, 0 for none; with random on,
  the last layer picked (a draw of none leaves it). Always on `outfits` or 0. Which of the two
  an outfit is, is read from the library each time (design.md §7 Layers).
- `pieces`: the Default's only: armor FormIDs not in the Wardrobe, worn while the row has no
  base on it; a layer goes over them. The page never shows them. A row never holds both:
  giving a base drops them, and giving them takes every base off `outfits` (Changes below).
- `excluded`: per outfit on `outfits`, the armor FormIDs it leaves off for this actor
  (`OutfitRows::Exclusion`; design.md §2). Set by Wear Now from the Wardrobe page's
  ticks, by the ticks of the details of an outfit selected under the row (§5) and by the Dress
  page's ticks as they go on (`OutfitRows::ExcludedByTicks`; docs/realtime-dress.md); Create
  and Wear gives the outfit with all its items. An outfit that
  leaves `outfits` (taken off, or replaced as `chosen`) loses them. Kept in the co-save's
  `EXCL` record (design.md §5).
- `chances`: per outfit on `outfits`, its selection chance, 0 to 200, 100 when not set
  (`OutfitRows::Chance`; only those not 100 are stored). Set only by the Selection Weight
  slider of the row's Selection Chances in the Edit situation popup (§5), saved as its other
  edits are, once it closes. A new
  outfit on the row has 100; a reorder, random off and on again, and a drag to another
  situation keep it (the target's own value wins when it has the outfit already); an outfit
  that leaves `outfits` loses it. Kept in the co-save's `CHNC` record (design.md §5).

What a row wears (the base and the layer apart; design.md §7 Layers):

- Random off: `chosen` and `chosenLayer`. With no base chosen: its `pieces`.
- Random on: one of `outfits`, picked when the actor starts wearing the row (the resolved
  row changes, edge-triggered as the poll is) and kept until it changes again; the record
  holds the picked id (`wornOutfit`, since `chosen` cannot tell it). The pick is in
  proportion to the chances (`OutfitRows::Pick`): an outfit's chance over the sum of the
  list's, so 200 is picked twice as often as 100 and 0 never; repeats are possible. A row
  with an outfit above 0 always wears one: the chances are ratios, never a chance of
  nothing. The bases are picked among the bases, the layers apart (a list whose layers are
  all below 100 may wear none: design.md §7 Layers). With no base on its list, or every base
  at 0: its `pieces`.
- A row *has a base* when it wears one by these rules, or has `pieces` (`OutfitRows::PicksBase`:
  a random row needs a base above 0); `Situations::Applicable` is walked as today, the first
  row that has one is worn, else the Default, else their own clothes. A pick worn stays on when its chance
  is set to 0 while other bases of the row are above it; with every one at 0 the row is
  passed over at the next dressing. A random row with a layer on its list gives the layer at
  any chance, so layers all at 0 draw none and end the walk for a layer
  (`OutfitRows::PicksLayer`, design.md §7 Layers). `Situations::Evaluate` reads the conditions
  of every row that holds an outfit or `pieces` (`OutfitRows::HoldsAny`).
- A row *holds* an outfit when it is `chosen` or `chosenLayer` (random off) or on `outfits`
  (random on).
  "Holds" is what the outfit list's Situation headings and star mark, and Remove's popup
  show.

Every row reads its outfit from the library each time it goes on, the Default included;
only the Default's `pieces` are kept as given.

Changes:

- Giving a row an outfit (Wear Now, Create and Wear, a drop on the page; `OutfitRows::Give`, `Place`): random on, it goes to the front
  of `outfits` (a drop: the drop place), or moves there if it is on it already. Random off
  the list keeps its length: an outfit on it becomes the chosen one of its kind (`chosen` for
  a base, `chosenLayer` for a layer) where it is; one not on it takes the place of the one of
  its kind, and the replaced outfit leaves the list; with none of its kind it goes in at the
  front (a drop: the drop place). Either way it is the one of its kind, with no question.
  Wear Now and Create and Wear then dress the actor; with random on and the row
  worn now, it is worn as the pick.
- A base given to the Default, random on or off, drops its `pieces` (a drop on the page asks
  first, §4); a layer goes over them.
- Turning random off (`OutfitRows::SetRandom`) keeps `chosen` and `chosenLayer` on: the last
  picks worn, or the outfits chosen before random went on; with none, the first base and the
  first layer of the list, but no base on a Default with `pieces`. A base kept on drops them.
- Taking an outfit off a row (a drag off it on the page; `OutfitRows::Take`) takes it off
  `outfits`; `chosen` or `chosenLayer` becomes 0 if it was that.
- Giving the Default `pieces` (`OutfitRows::GivePieces`): every base leaves `outfits`, with the
  items it left off and its chance, and `chosen` is 0; the layers and `random` stay. Only the
  Dress page's ticks give them, as they go on for an actor dressed for the Default with no
  outfit there (their own clothes or the Default's items; docs/realtime-dress.md).
- Remove (`Assignments::ForgetOutfit`): the outfit leaves every row's `outfits`; a `chosen`
  or `chosenLayer` that was it becomes 0, so an outfit hidden behind it is not worn. When this
  leaves the Default wearing nothing (random off: `chosen` was it; random on: it was the only
  one on the list) and it was no layer, the outfit's pieces become the Default's `pieces`,
  read before `Library::Remove`. Those wearing it, as a layer too, are redressed as today
  (outfit-management-ui.md §5).
- Another save's rows still naming a removed outfit keep its id in the co-save, so restoring
  outfits.json brings it back. Until then the id counts as not on the row
  (`OutfitRows::WithoutGone`): the window never shows it or names it, Remove Situation's
  popup does not count it, a random row never picks it, and a situation row with only such
  ids is passed over as one without an outfit. The page's save keeps it (`OutfitRows::KeepGone`);
  an outfit given in its `chosen` place leaves it on the list.
- Update of an outfit: whoever wears it, for any row, wears the new pieces at their next
  redress; the captured actor at once by docs/outfit-management-ui.md §6.
- A redress forced by a change (`Assignments::Change`, `Refresh`) keeps a random row's pick
  while it is still on the list, else picks again; a layer row's draw of none is kept too.

The co-save keeps the rows in the `ASGN` record (version 6, situations by key; the Default's
`pieces` too), the items left off in `EXCL`, the selection chances in `CHNC`, `chosenLayer` in
`LAYR` and the Dress page's adjustments in `ADJS`; the layout is in design.md §5.

## 2. Situation data

`Data/SKSE/Plugins/Livery/situations.json`, global like `outfits.json`:

```json
{ "version": 1, "situations": [ { "key": "Town", "name": "City", "removed": false } ] }
```

- `key` is a preset's (`Default`, `Town`, `Castle`, `Home`, `Sleep`, `Cold`) or a user's
  situation's (`user:<n>`), never shown or changed. Version 1, shown here, holds only the
  presets that differ from installed, and is written while nothing else differs
  (`SituationTable::FitsVersion1`, the presets' colours included); version 2 holds every
  situation in the window's order with its conditions and its `color` (an outfit-colour key;
  left out, a preset keeps the colour it was installed with and a user's situation is bone
  white), and version 3 Unequip weapons too while a situation has it on
  (docs/custom-situations.md §6). A missing or empty file (nothing but
  whitespace) means every preset as installed and is not written at load. An entry's other
  fields are ignored, and a rewrite drops them.
- Presets: name as the key, stored in English; a preset still named so shows in the chosen
  language (`SituationTable::DisplayName`), and that name handed back unchanged is stored as
  the key (`StoredName`).
- Names: never empty; unique among the situations not removed, as stored and as shown, ASCII
  case ignored (`SituationTable::CheckNames`). The
  Default can be renamed but not removed; its name shows wherever a row is named (the
  HUD still adds no ` for <name>` for it).
- The same write rules as `outfits.json` (CLAUDE.md §2.1): `Load` sets the writable state
  once and never writes a file it could not read or that a newer version wrote; writes go
  through a temporary file and a rename; game thread only; only after the user's action
  (§5, §6).
- A removed situation offers no row anywhere: not in an outfit's details, the Situation
  category group, the sort's headings, or the page's
  list; `Situations::Evaluate` still reports it and nothing wears it. Removing it clears
  its rows in this save (§5); another save's rows for it are dropped when that save loads,
  with a log line. A save not loaded between a preset's Remove and Restore Presets keeps its
  rows; a user's situation leaves the file for good.
- `SituationStore::Name` (the name as shown, `DisplayName`) replaces `Situations::Name`
  wherever the window and the HUD show a situation; the log's own lines keep the key.

The sentences that say what is worn end in ` for <name>` (the texts of `LIVERY_STRINGS_HUD_DRESSING`),
nothing for the Default; the summary line names the Default too. Only these:

| Where | Text |
| --- | --- |
| Inventory summary line (`DescribeAssignment`) | `Wearing X for Town.`, `Wearing X as Default.`, each name with its icon in the palette's `Emphasis` colour (`Theme::SubtitleRun`); `Dressed by Livery.` for pieces that are not a saved outfit or an outfit gone from the library; with pieces Livery put on no longer worn (`Request::piecesNotWorn`), `Assigned X as Default, 1 item not worn.`, `Dressed by Livery, 2 items not worn.`; with worn armor Livery did not put on, `, 1 extra item worn` after them (`GapsOf`) |
| Situation change HUD (`SituationChangeText`) | `Livery: Lydia now wears "X" for Town.` |
| Assign HUD, nothing went on | `...; dressed now for Town.` |
| Change HUD, the end | `. Dressed now for Town` |
| Refresh HUD | `Livery: Lydia now wears "X" for Town` |

The names also show in: the star's `For Town, Cold`, the Situation headings, the rows' labels,
Remove's popup (`Lydia: Default, Town`), the Change HUD's `"X" for Town, Cold` and `no
outfit for Town any more`.

## 3. The Situations page

- The third tab of the tab column (docs/outfit-management-ui.md §3): the star, point down,
  that marks a situational outfit in the outfit list, tooltip `Situations`.
- Title `Situational Outfits for #{Name}` after the star, no summary line; a group's member has
  `Dressed as a member of #{Group}.` as its subtitle (docs/ui-redesign.md §1). Two columns as on the Wardrobe page:
  the Situation List (§4) on the left, the outfit list (§5) on the right; while the selected
  outfit's details are open, a third column of the same width holds them (§5). A situation's
  settings are in its Edit situation popup (§5), opened by its heading's Edit.
- The third column opens and closes on the right: the window widens or narrows by a column
  and the gap, keeping its left edge (moved left only as far as the screen's right edge
  needs; `SituationForm::detailsOpen`, `detailsShown`). Leaving the page closes it and
  deselects the outfit.
- The preview shows the Dress page's ticks, or the outfit selected (§4).
- Every change on the page is an edit, saved shortly after the last one, once the Edit
  situation popup closes, or as the page is left (§6); the popup's Remove and Restore Presets
  save the edits, then write after their popups.

## 4. Situation List (left pane)

- Label `Situation List (?)` above the list (`Theme::LabelText` + `LabelHelpMark`):
  `Each situation lists the outfits #{Name} can wear in it.` / `The lowest applicable situation
  takes priority. Otherwise, the default outfit is worn.` / `Drag a situation by its grip to
  reorder it.`, a line each, the last only with `Enable custom situations`
  (docs/custom-situations.md §1). (The order: docs/custom-situations.md §8.)
- The Default's heading first, pinned, under it the rule of
  docs/custom-situations.md §7, then one heading per situation not removed in
  `Situations::Order()`, each with a grip that drags it with `Enable custom situations` (§7 there). Each: that situation's coloured star (none for the Default, whose name starts in its place; `SituationIcon`, three masks in its colour), a square 4px short of the name's line height, in Modern 14px in from the row's left edge (in Vanilla and Nordic at the list's indent; outfit-management-ui.md), then 6px on the name in the outfit list's row style,
  which leaves the select mark its room; with
  random on, `(n)`, the length of `outfits`, in the small heading style in the name's colour (green while worn, faded with it), `ItemInnerSpacing.x`
  after the name; with random on and anything showing under it, a chevron, pointing
  down while open and right while folded, in the palette's `Subheading` colour, lit while
  hovered (white in Vanilla and Nordic, the accent in Modern); then, 12px on, a rule in the
  `Subheading` colour; 12px on,
  with random on, a die (a hexagon split into three faces with one, three and two pips, a
  square 4px short of the name's line height, grey), its square ending 8px short of `Edit`;
  and `Edit` at the pane's right end, in the small heading style, lit as the chevron is. A heading
  without a chevron is never folded: random off shows its one outfit; a heading with nothing
  under it wears nothing and its name is in the `Subheading` colour at half opacity, its star,
  count, chevron and rule at half theirs (`SituationHeadingLook::faint`).
  Every heading is open when the page opens.
  The name of the situation worn now (the one the base is from: the lowest that
  applies and has a base, or the Default; and the one the layer is from, `EntriesWornNow`, by
  the rows as edited) is in the palette's `Positive` colour; that of a situation met now but outranked
  by a lower one, in that colour at half opacity; any other in the `Subheading` colour, a
  heading wearing nothing at half its opacity; the never-worn error colour wins
  (`SituationHeadingLook::nameColor`). The star keeps its own colour through all of these. While the page shows the
  list, the window asks `Request::onCheckSituations` what applies now, at once and every 0.5 s
  once answered (`Assignments::SituationsNow`, the poll's reading; `CaptureWindow::
  SetSituationsNow` takes the latest ask's answer); nothing is coloured before the first answer.
  Hovering the star or the name shows a tooltip (`SituationHeadingLook::nameHovered`): for an
  outranked situation `Met now, but #{Situation} takes priority.` naming the one worn, with its
  star, then a blank line; then the situation's `Applies` text (§5's, each condition met now in
  the `Positive` colour, one with nothing selected greyed after a warning mark, asked for the hovered situation as the
  popup asks for its own; the Default's words without its star). The never-worn mark's tooltip
  (docs/custom-situations.md §7) ends with the same `Applies` text after a blank line.
- Click areas: from the chevron (with its padding) to the die (to Edit with no die), rule
  included, folds; left of it is the name's area (with no chevron, everything left of the die
  or Edit), hovered as a row is but doing nothing when clicked; the die with 4px on each side;
  Edit with its padding to the right end. Edit opens the situation's Edit situation popup
  (§5), the page's edits saved first; its heading is drawn selected (the selected row's fill,
  with Modern's rule on its edge; no arrow in Vanilla and Nordic) while the popup is open. A drag from anywhere on a heading still
  moves it in the order (docs/custom-situations.md §7).
- The die's area (random on) is a button while the actor wears an outfit of the row's list
  (as edited) for it and another is on the list: lit as the chevron while hovered, with `One of these
  outfits is picked at random each time this situation begins. Click to pick again now.` on
  hover. A click saves the page's edits
  with it (Saving below), then puts on an outfit of the list picked anew by the chances
  (§1), the one worn included, never one at 0 (a row their layer is from draws the layer anew,
  none or the same one included; the die is lit for a row their base is from with two bases on its
  list, or one their layer is from with a layer on it; `SituationSave::reroll` names the row); an outfit's details close and the outfit is deselected, so the preview shows what they wear. Else a click
  there does nothing, the die stays grey, and hovering it shows the same first sentence, then
  why: `#{Name} is not wearing one of them now.` or `Add another to pick from.`
- Random off, a heading shows the base it wears, then the layer over it. A drop replaces only
  the outfit of its own kind (§1).
- Under a heading, its outfits as rows of the outfit list (name, the form marks but no
  star, since each is chosen for a situation), each with a drag grip: two columns of three
  dots, in LabelText's grey at low alpha, here past the select mark's room (`Theme::Grip::kName`; in Modern level with the headings' icons), in the
  outfit list where its fold headings' text starts, after the chevron (`kEdge`); the name
  starts 12px past the dots. Random on: every outfit on the list. Random off: `chosen`
  only. A row that wears nothing shows nothing under its heading, and so does a Default
  holding its `pieces` alone, its name shown as one that wears something; an id the library
  no longer has (another save's) shows nothing (§1).
- While the player gets no copies (`Request::carriedOnly`), an outfit row
  here, in the outfit list or as the name row of its details carries a dot nearest
  the name (`OutfitMarks::dot`, 7px across in a 21px square that takes the mouse too) for how
  many of its items the player has, those `PieceGroup::kNotCarried` missing: here only those
  the row puts on (the items it leaves off out), elsewhere all; none to put on, no dot. All: the
  palette's `Good` colour, tooltip `All items in this outfit are in your inventory.`. Some:
  `Caution`, tooltip `kOutfitNotCarriedHint` (`Some items in this outfit are unavailable and won't be equipped.` and a line on Player equipment). None: no dot; tooltip
  `kOutfitNoneCarriedHint` (`None of this outfit's items are available.` and the same line), and the whole row faded as an item
  list's rows not carried (`OutfitMarks::alpha`, `kNotCarriedAlpha`), that tooltip shown
  anywhere on the row but over another mark (`OutfitMarks::rowTooltip`); the row clicks and
  drags as any other. Each tooltip's sentences a line each.
- An outfit row, here or in the outfit list, ends in a chevron after its marks
  (`OutfitMarks::chevron`, drawn as a heading's folded chevron: grey, lit while hovered, never
  faded), the marks moved left for it; its click area is a square of the row's height at the
  right end of the row's fills, on to the row's end where the list reaches past them, an item of its own that the keyboard and controller reach by Right from the
  row. `Nothing`'s rows keep its room empty (`RowChevron::kRoom`); the pieces line has none.
- A click on an outfit row selects it and puts it on the preview, the details staying open
  (now on that outfit) or closed; a click on the outfit selected deselects it and closes the
  details. A click on a chevron pointing right selects that outfit and opens its details in
  the third column (§5) a frame after; on the selected row with the details open the chevron
  points left, and a click on it closes them, the outfit staying selected. The selected rows
  in both lists show as selected (docs/outfit-management-ui.md §1): in Vanilla and Nordic the
  equipped mark sits left of the dots here, and in the outfit list takes the dots' place,
  shrunk to leave 2px on either side. A click on the pieces line does nothing. A drag, from the
  chevron too, never counts as a click.

Drag and drop (`ImGui::BeginDragDropSource` / `Target`):

| From | Dropped on | Result |
| --- | --- | --- |
| an outfit list row | a heading or its rule | added at the front (§1) |
| an outfit list row | between two outfit rows of a situation | added there |
| a situation's outfit row | another situation, as above | moved: off the source row (its `chosen` 0 if it was that), added to the target with the items it left off there and its selection chance, unless the target has it already; its selection, when selected under the source, follows it |
| a situation's outfit row | its own situation | reordered |
| a situation's outfit row | the outfit list's column, or the details' beside it | taken off that row (`chosen` 0 if it was that) |

- Random on: an outfit the target already holds moves to the drop position instead of being
  added twice. Random off: the outfit dropped becomes `chosen` by §1's rule, the one it
  replaces leaving the list, so the list keeps its length.
- A base (Nothing too) dropped on a Default holding `pieces` asks first (`DropOrAsk`, popup
  `Replace items?`): `The Default has items that are not a saved outfit.` / `Replace them with
  #{Outfit}?`, Yes / Cancel; Yes drops the items. A layer goes over them, unasked.
- Between two outfit rows (random on): over a row's upper half the drop goes before it,
  over its lower half after it. With random off a drop on a situation shows only `chosen`.
  While a drop would land, a line in the accent colour shows where, across the pane; over
  the outfit list's column, or the details', a frame in that colour around both.
- While dragged, a see-through copy of the row (`Theme::OutfitDragGhost`) follows the mouse,
  held where the row was grabbed: the popup background, the grip's dots and the name, no
  fills or marks in any skin; the pieces line's copy is greyed as the line is. No tooltip.
- A folded heading opens after the drag hovers it for `kDragExpandDelay` (1 s, an
  anonymous-namespace constant in the page's file); a drop before that acts the same.
- An outfit's details and the selection stay during a drag and its drop.
- The outfit list's drags add copies: the outfit list keeps every outfit.

## 5. Outfit list, outfit details and the Edit situation popup

The second column always shows the outfit list. The third shows the selected outfit's
details while it is open (§4: a chevron opens it): its chevron pointing left, Escape (once a
search is cleared), opening the Edit situation, New situation or Restore Presets popup close
it and leave the outfit selected; a click on the outfit selected, a die's click or leaving
the page closes it and deselects the outfit. Nothing else does: a click on another
outfit (the details follow it), a drag and its drop, a tick or sort of the details' pieces,
the outfit list's search, sort and scroll, a save.

The outfit list: the label `Outfit List (?)`, level with `Situation List (?)`, its help `Drag
an outfit onto a situation to add it, or between outfits to set its position.` / `Drag it to
another situation to move it, or back here to remove it.` / `Click an outfit to preview it,
or its arrow to see its items.`, a line each; under it the shared outfit list (docs/outfit-management-ui.md §1) with
its own search and sort, each row with the drag grip, and nothing under the list. Its star and
Default marks (and the star's `For Town, Cold`) follow the page's edits, saved or not, at
once; in the Situation List too, the Default mark does. `Nothing` comes first, whatever the
search and the sort, with no icon (its name where the others' icons are; a line naming it shows its name alone, in the names' colour); it drags and shows its
marks as an outfit does, its hover says `Wear no armor or clothing.`, and a click on it, here or under a heading,
selects nothing. The count line counts the library's outfits alone.

An outfit's details, in the Wardrobe page's order (`DrawOutfitSummary`): its name with no
label, as a list of one outfit row drawn as the outfit list's but with no grip (icon, the worn
and Default marks, no situation star), its name cut short with an ellipsis; it does not drag,
and a click on it does nothing. Then `SITUATIONS (#{Name})`, its label starting with the star of the
Situations tab, a square of the label's line height in its grey, and 6px (`Theme::LabelText`),
with the rows the page's edits
give it (`Default, Town`), placed as the Applies text is; neither the label nor the text while
no row holds the outfit. Then its pieces, with the Dress page's icons, under the
`Name` and `Type` labels that sort them as on the Wardrobe page, over their count line. Selected
under a situation's heading, the pieces are the Wardrobe page's tick rows, ticked as that row wears the
outfit; a tick is an edit of that row (§1 `excluded`), saved as any edit is, and the last
ticked piece cannot be unticked. Selected on the outfit list, or once that row no longer
holds the outfit, they are read only: no row ticked, none taking a click, drawn ungreyed. The outfit's row in the Situation List is drawn
selected only under the heading it was selected under. The preview shows the outfit less its
unticked pieces. The room above every button row, then `Open in Wardrobe` (wardrobe icon before its label) centred; no Back.
The details grow with the pieces, moving the page's
buttons down when taller than the Situation List, as the Wardrobe page's selection does; the
pieces' list scrolls only to keep the window within 90% of the screen's height, as every
list does (`ListBottom`). As they close, the preview shows the Dress page's ticks again. Open in Wardrobe goes to
the Wardrobe page with the outfit selected and on the preview, once the page's edits are saved
(§6).

The Edit situation popup, a modal dressed and placed as docs/custom-situations.md §7 says:
the heading `Edit` and the situation's name after its coloured star (the Default's form for the
Default; `Theme::HeadingRunText`), the name as last entered, not while it is typed; no
subtitle. Its left column holds the situation's settings, its fields evenly spaced with no
headings; with `Enable custom situations`, every situation but the Default has a right column,
`Conditions (?)`, with the help of `Applies`, over the condition editor of docs/custom-situations.md §7. Off, and for
the Default, the left column alone. The popup's edits (the name, Random Outfit, Unequip
weapons, the selection weights, the conditions) are saved once it closes (§6). The left column:

- `Name`, an underlined field (as the Save page's), its label with no icon. Ending the edit with it empty, with a
  name another situation has (ASCII case ignored), or with another preset's name as installed
  it did not have as the edit began (`SituationTable::IsReservedName`), puts the previous name
  back; with that empty too, `Unnamed Situation`. While such a name is typed, the field is red
  with the reason under it (`A situation named "X" already exists.`, `The name "X" is reserved
  for a preset situation.`) and Done is greyed with it (`SituationNameProblem`). Enter or the field losing focus ends the edit, and the name
  is saved as any edit is; no save starts while it is being typed. Under the Default's, after
  `SectionGap`, `This is #{Name}'s default outfit.` (`Theme::RunText`).
- `Icon Color`, every situation's but the Default's: its coloured star (`Theme::IconField`).
  A click opens the outfit colours. OK keeps the choice and saves it as any edit is; Cancel and
  Escape close the popup alone. A new situation starts bone white. The installed colours are
  Town snowberry red, Castle dwarven gold, Home spriggan green, Sleep deathbell purple, Cold
  coldharbour cyan. Restore Presets puts a changed one back (`Town: icon color reset`).
- `Applies`: every situation's but the Default's is the Applies text with its links and the
  label's help of docs/custom-situations.md §7; the Default's, read only and greyed, with no
  help, is two lines `Worn where no ★situation applies,` and `and in
  combat.`, the star the Situations tab's in the text's grey (`Theme::RunText`'s
  `plainNames`), the lines as close as a wrapped text's. The text sits a field's
  frame padding below the label, where a field's text would (`DrawFieldText`).
- `Random Outfit (for #{Name}) (?)`, a checkbox: `On: Each time this situation begins, #{Name}
  wears a random outfit from the list until it ends.` Unticking it keeps the last pick on
  (§1).
- `Unequip weapons (?)`, a checkbox, every situation's but the Default's, with custom
  situations off too: `On: Each time this situation begins, the weapons, shield or torch in
  hand are unequipped.` / `Spells stay equipped.` Saved with the conditions
  (`SituationRules::Rules::unequipWeapons`, docs/custom-situations.md §6); what it does is
  docs/design.md §7 Switching.
- `Selection Chances (?)` while Random Outfit is on and the row has an outfit (`Theme::LabelText`,
  `Theme::LabelHelpMark`; its help `The chance each outfit is picked.` / `Click an outfit to set
  its weight with the slider.` / `An outfit with a weight of 0 is never picked.`): the row's
  outfits in its order as the outfit list's rows, with no grip and no marks; in their place, at
  the row's right end, the chance a new pick is that outfit, to one decimal place (`7.5%`,
  `100.0%`, `0.0%` with every one at 0). Bases and layers are drawn apart (design.md §7
  Layers): a base's is its chance over the sum of the row's bases' (`OutfitRows::ChanceTotal`,
  as `Pick` draws); a layer's is the chance a layer is drawn at all
  (`OutfitRows::LayerDrawChance`) times its chance over the sum of the row's layers' with a
  loaded item, so one layer alone at 70 shows `70.0%`, and a layer with no loaded item `0.0%`.
  A click on a row draws it selected and opens its slider under
  it, pushing the rows below down, and closes the one open; a click on the open one closes it;
  every one is closed as the popup opens. The slider, 0 to 200 (§1 `chances`), runs from where
  the row's icon starts to where its chance ends, an item spacing above and below it, 8px lower
  than a frame, its grab in the scroll bar's grey (`ScrollbarGrab`, the label colour while
  dragged), `Selection Weight: 100` on it. Moving it edits the row's chance and every row's
  chance shown follows at once. The list scrolls once the popup would pass
  `kMaxWindowHeightRatio` of the screen's height.

Under the columns, the room above every button row (`ButtonRowGap`), then `Done` centred;
Escape is Done unless it closed a dropdown or a popup over the popup.

- `Duplicate Situation` at the left end of Done's row while custom situations are offered,
  not on the Default (docs/custom-situations.md §7).
- `Remove Situation` at the right end of Done's row, drawn as Restore Presets is, without
  the `(?)` (`Theme::LineLink`); not on the Default. It closes the Edit situation popup;
  Remove's popup opens once the edits made in it are saved. Its popup: `Remove Town?`, then under `Used by:` the
  actors in this save with outfits on their Town row's list, hidden ones included
  (`Lydia: 2 outfits`, the length of `outfits`; a FormID when not in memory), for a preset `Restore
  Presets can bring it back, but not their outfits.` (`... can bring it back.` when nobody has any), for a user's situation no such line; `Remove` /
  `Cancel`. The page's edits are saved first, and a refused save opens no popup. Remove writes `situations.json` first; a refused or
  failed write changes nothing and shows the error. Then `Assignments::ForgetSituation`
  clears the row for every actor in this save, and those wearing it are redressed by
  docs/outfit-management-ui.md §6 (the others in memory at close, the rest when they load).
  Nothing is selected.

## 6. Buttons and leaving

- With `Enable custom situations`, `New Situation...` (the star before its label), where the
  other pages put their buttons (else the row holds its links alone, a button's height); New
  Situation... saves the
  page's edits, then opens the New situation popup (docs/custom-situations.md §7). At the row's right
  end `Restore Presets (?)`, a link drawn as the Edit situation popup's Remove Situation is, its
  `(?)` inside its click area, its text centred on the buttons' height
  (`Theme::LineHelpLink`). At the row's left end `Refresh`, a link after its icon, two arrows
  round a circle (`Theme::LeftLineLink` with `HeadingIcon::kReload`).
- Refresh: the poll waits while the window is open, so what they wear can fall behind the
  Situation List's colours. A click saves the page's edits at once, with `SituationSave::refresh`,
  then dresses the actor anew for the situations that apply now (`Assignments::Refresh`), even in
  what they wear and with no edit to save; a random row keeps its pick; an outfit's details
  close and the outfit is deselected, as with a die's click. No row, file or library outfit
  changes for it. Its tooltip: `Checks the situations again and dresses Lydia for the one that
  applies now.`, `A random outfit keeps its pick.` Greyed for an NPC whose 3D is not loaded
  (`Lydia is too far away.`): nobody there to dress.
- Refresh on a group dresses nobody: the save's handler reads `refresh` as any save, and the
  preview on the actor in view follows the situations that apply to them now as the group's
  member, its picks kept (`FollowMemberPreview`, docs/target-switching.md §6). The preview goes
  back to the Dress page's ticks first (`DeselectOutfit`), as the preview moves nothing while
  they would wear the same. Its tooltip: `Checks the situations again and previews what Lydia
  would wear now.`, `A random outfit keeps its pick.` (the actor in view,
  `Request::inventoryOwner`). Greyed while the preview is refused, its reason as the tooltip.
- Restore Presets: greyed, with `Every preset situation is as installed.`, while they are.
  Its help: `Brings the preset situations back as installed: a removed one returns, empty,
  and a renamed or edited one gets its name, conditions and icon color back.`, `"Unequip
  weapons" is turned off.`, `Situation order and outfit assignments stay the same.` It always asks: `Restore the preset situations?`,
  then the changes (`Town: restored`, `Home: name reset`, `Cold: conditions reset`,
  `Sleep: name and conditions reset`, Allow during combat counting as a condition; an Unequip
  weapons that is on has a line of its own after them, `Cold: Unequip weapons off`); `Restore` / `Cancel`. The page's edits are
  saved first, and a refused save opens no popup. Restore writes `situations.json` (a refused
  or failed write changes nothing and shows the error) and keeps the selection.
- Saving: each edit (a drop, Random Outfit, a tick of an outfit's details, a selection
  weight, a name entered, a colour, a condition, Allow during combat, Unequip weapons, a situation moved in the order)
  starts the wait of `kAutosaveDelay` (0.5 s) again, so a burst of edits writes and redresses
  once (`ScheduleAutosave`, `TakeAutosaveDue`). A drag, an open popup (the Edit situation
  popup's edits wait for it to close) or a name being typed holds the save until it ends. The page takes no input while a save runs but keeps its look
  (`BeginPageDisabled`, `State::quietSave`), and the HUD says nothing
  of a rename (the log does); the redress has its usual HUD message. A save writes the global edits (names, colours, conditions, the order; `SituationStore::Apply`, one write) to `situations.json` first, when there are any; a
  refused or failed write changes no row and shows the error. Then, when a row changed, it
  replaces the captured actor's rows at once (`Assignments::SetRows`, so the page shows them
  even before the redress) and dresses them once (`Assignments::Refresh`), unless the save left
  what they wear as it was: the rows their base and layer are from unchanged, no random row they
  wear gained a pick, nothing else due (`SaveLeftWornAsIs`); then nobody is dressed and the preview
  stays as it is. Never so for one Livery has nothing on, whose rows wait for a dressing, or whom a
  group dresses. The dressing goes by
  docs/outfit-management-ui.md §6 (at once, Live Preview on or off; with it on the preview
  begins again on the outfit selected (§4), else on what they wear); a random
  row they wear wears the outfit it gained first. A die's click (§4) saves at once, with
  `SituationSave::reroll`: after the rows, `Assignments::PickAnother` picks an outfit
  of the row they wear anew, the one worn included, and the `Refresh` wears it, even with no edit to save. The page
  stays, the outfit selected and its details too, and the edits start again from what was saved.
- HUD: `Livery: created the situation "X".` (Create, Duplicate), `Livery: removed the
  situation "X".` or `...; cleared from 2 characters.` (Remove), `Livery: restored the preset
  situations.` (Restore Presets).
- Escape steps back one at a time: it clears the outfit list's search, else closes the
  details, else deselects the outfit, else closes the window. While
  a write runs (a save, Remove, Restore Presets) the page takes no input, Remove and Restore
  Presets greying it, and Escape does nothing.
- Escape, another tab or an outfit's Open in Wardrobe with edits not saved yet saves them at once
  and goes once the write took; no alert asks. A refused save stays and shows the error, and
  leaving again with the error showing drops the edits and goes, so a write that keeps failing
  cannot hold the window open.

## 7. Code

- `src/SituationStore.cpp` / `.h`: load, names as shown, removed, the rules (`RulesOf`), the
  situations offered (`Offered`), the `Apply` (names, conditions and the order in one write) /
  `Create` / `Duplicate` / `Remove` / `RestorePresets` writes, Restore's change lines. The
  rules that need no game (the presets, both versions' parse and write, the name rules with
  `DisplayName` / `StoredName`, the order, Restore's change lines) in `src/SituationTable.h`,
  which `test/SituationStoreTests.cpp` reaches.
- `src/Assignments.cpp`: the rows, the co-save record, the
  pick, "has an outfit" and "holds", `ForgetOutfit`'s rules, `ForgetSituation` and the rows
  of removed situations dropped at load. The row rules that need no game (insert at front,
  move, `chosen` on remove, resolve) are in `src/OutfitRows.h`, which
  `test/OutfitRowsTests.cpp` reaches.
- `src/SituationPage.cpp`: the page, its drag and drop, popups and buttons;
  `CaptureWindowInternal.h` holds the page and its state. `CaptureWindow.cpp` has the tab
  column's tabs and what leaving a page does (`RequestLeave`, `FinishLeave`).
- `src/OutfitRows.h`: `Place`, a drop at a place in a row's list (`Give` is a drop at the
  front); `src/Assignments.cpp`: `SetRows`, `HoldersOf`, `Refresh`'s pick, `PickAnother`.
- `Theme`: the tab icon (the star of `OutfitMarks`), the Situation List heading
  (`SituationHeading` with its `SituationHeadingLook`, the die of random on, a button with
  `diceButton` and a tooltip with `diceTip`, right-hand chevron and Edit with their
  own click areas, `HeadingClick::kEdit`, `kDice`), the
  drag grip (`Theme::Grip` for `OutfitRow`), the outfit rows' chevron (`OutfitMarks::chevron`,
  `RowChevron`, its click in `chevronClicked`), the
  Edit situation popup's Remove Situation link (`LineLink`), each condition's Remove
  (`LabelLineLink`),
  Restore Presets' (`LineHelpLink`).
- `CaptureWindow::Request`: the situations offered (`SituationInfo`: key, name,
  whether the user's, rules, who has outfits on it) from the store; each row's
  `outfits`, `random`, `chosen` for the captured actor; `onSituationsSave`,
  `onSituationCreate`, `onSituationDuplicate`, `onSituationRemove`, `onRestorePresets`, each
  writing first by §5/§6; `onCheckConditions` and `onCheckSituations`, which write nothing.
- `Plugin.cpp`: the handlers, the redress queue (docs/outfit-management-ui.md §6), the
  summary line.

## 8. Checks

- Rows: save and load again; Remove
  of a chosen outfit with another hidden behind it wears neither; Remove of the Default's
  outfit keeps its pieces on; Update of an outfit an NPC wears for a
  situation shows at their next change. Unit tests cover the row rules.
- Situation data: no `situations.json` until something is written; the summary line and the
  HUD read ` for Town`; the summary line `as Default` for the Default.
- The page: each drop of §4's table; the 1 s open; Edit opening the Edit situation popup and
  a click elsewhere on a heading doing nothing; the popup's columns with Enable custom
  situations on and off and for the Default, its Remove, New Situation... opening it on the
  new situation; a click selecting and deselecting an outfit with the details open and closed,
  a chevron opening the details from either list in the third column and closing them (the
  outfit staying selected), the window keeping its left edge as it opens and closes (and on
  the screen near its right edge), each way of closing it and what leaves it open (§5), Escape's
  steps (search, details, selection, the window), a drag from a row's chevron, a drop on either column
  taking an outfit off, the chevron by controller (Right from a row, Right again to the next
  column), its gap to a scroll bar, Open in Wardrobe, the labels' sort, and the preview; several drops in a row redressing
  once, about 0.5 s after the last (Live Preview on and off); Random Outfit on, picks at situation changes;
  Selection Chances in the Edit situation popup only with Random Outfit on and an outfit on the
  row, a row's slider opening and closing, every chance following the slider, the list
  scrolling once the popup reaches its height limit, a 0 never picked and every one at 0
  passing the row over, the value kept across a save and load;
  the die of the row worn lit with its tooltip, a click picking anew, the same outfit at times (Live Preview on and off),
  the other dice unlit with their reasons;
  rename refused when empty or taken; Remove and its popup, the rows gone; Restore Presets brings it back empty; the
  Escape and a tab right after an edit, saving before they go; the three skins.
