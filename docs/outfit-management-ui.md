# Outfit management UI

Written 2026-10-20 for the AI that implements it, from the user's draft and the decisions
made on it; current spec only: the outfit list, the Dress page's buttons, the tab column,
the Wardrobe page with Wear Now and Remove, and the redress while the window is open. The
Dress page's piece list and the Save page are in docs/ui-redesign.md, the Situations page in
docs/situation-management-ui.md, the chests in docs/chest-ui.md.

The Dress page is `Page::kCapture` in code, titled `Dress #{Name}`. Docs call it the Dress page;
code identifiers stay.

Window-wide look: field labels, list headings (folding ones included) and column labels
are drawn in ASCII capitals (`Theme`'s `Caps`), the strings in code staying as
written; count lines (`Theme::CountText`), notes, buttons and links keep their case. In
Vanilla and Nordic a page's two columns have a faint 1px rule between them, 4px short of
the columns' top and bottom. Tooltips sit (32, 20)px from the mouse at 1080p
(`style.MouseCursorScale`), clear of the game's cursor. In Vanilla and Nordic the rule after
a list heading's text (the piece list's group headings, the Situations page's situation
headings; not its `Situation List` heading) is SkyUI's MCM header rule,
knot at its left end, in the palette's `Subheading` colour (Modern's 1px rule too); lists and dropdown
popups scroll with the game's journal scroll bar, 16px wide at 1080p with 2px clear on
either side: its arrows are the game's art, its track and thumb drawn in code with 1px lines
at any resolution, the thumb's rim and its fill while held in the track's light grey
(#cccccc) (Modern keeps a 1px rule and ImGui's bar). In every skin a list's or popup's scroll
bar is hidden until the wheel turns over the list, the mouse is over the bar or its thumb is
dragged; it fades in over 0.2 s, stays while the mouse is in the list, and fades out over
0.8 s once the mouse has been out of the list for 0.1 s. Fonts at 1080p: Modern's body 20px
and headings 26px (Jost Book and Medium), Vanilla's 24px and 30px (Oswald), Nordic's 20px and
26px (Sovngarde). The letters a skin's font lacks, drawn from Windows' fonts, are 22/24 of
those sizes in Modern and 20/24 in Vanilla. The palette `[UI] Palette` names picks the skin and its colours
(`Theme::Palette`, read from `Data/SKSE/Plugins/Livery/palettes/*.ini` by sarrai-common's `Palettes`); below,
"the accent", "the selected colour" and "the hover colour" are that palette's. Field labels, their help
marks, column labels and list headings take the label font: the small font (0.85 of the body),
in Nordic 0.7 of the body (14px). Count lines, the links (`Add from Wardrobe...`,
`Edit`, `Restore`, `Remove`, `Restore Presets`) take the small font in every skin.

Popup lines name an outfit, a situation, the Default or a chest without quotes, after its icon
(the outfit's own, the star, the Default's form, the chest), the name and its icon in the
palette's emphasis (`Theme::RunText` through `RunLine`, `OutfitRun`, `RowRun`, `ChestRun`);
the docs write such a name plainly (`Remove A from the Wardrobe?`). Wording that is no name
(`items that are not a saved outfit`) stays plain text. Tooltips, HUD messages, errors and the
Restore Presets popup's lines keep their own form (quoted outfit names).

## 1. Outfit list

The outfit list shared by the Load page, the Save page's Update tab, the Wardrobe page and
the Situations page. Each page keeps its own search and sort; a click on a column label also
makes that sort the one every page's list starts in when the window opens, written to the INI
(`[Window] OutfitSort`, `OutfitSortDescending`) as the window closes.

- Wording: the window calls the library the Wardrobe (`12 outfits in the Wardrobe`,
  `Not in Wardrobe`). A page or tab name (Wardrobe, Dress, Situations, Chests) and Live Preview
  are capitalised everywhere; a chest, situation or outfit is a common noun, lower case in running
  text and capitalised only in a Title Case button, link or heading (`Dress with Collection...`).
- One category group, Situation: the captured actor's rows (`SITUATIONS (#{Name})`) that
  hold the outfit (Default and the situations), from `Request::assigned`. Never stored in
  the library.
- With one or more categories of the Wardrobe (`Request::folders`), the rows go under a heading
  per category, `Uncategorized` last; each list keeps its own closed headings
  (docs/outfit-categories.md §2, `OutfitBrowser::State::sections`, `collapsed`).
- Each row: the outfit's icon and name, one line high. A layer's icon (design.md §7 Layers)
  carries a badge, two stacked diamonds (light blue over dark blue, outlined near black) 0.6
  of the icon's side wide on its lower right corner (`Theme::RowIcon::badge`, `RowIconOf`,
  `OutfitRun`), wherever an outfit's icon shows: the lists and Selection Chances, a drag's
  copy, the name over the details, the icon fields (the Update tab's too), the popups' lines,
  the Edit page's heading and the summary line. Its name there is light blue (`#a4c4ea`,
  `kLayerNameRgb`; `RowIcon::nameRgb`, `SubtitleRun::rgb`), but for the name field beside an
  icon field, which keeps the field's colour; a popup line's icon keeps the emphasis, and the
  summary line's `B over A` follows the base's icon. The mouse over such an icon shows
  `Layered outfit` (`kLayerIconTip`; `RowIcon::tooltip`, `SubtitleRun::iconTooltip`), in
  place of any other tooltip of the frame (`Theme::ShowIconTooltip`, called after the window
  ends); the name keeps its own, an icon field that opens `Choose icon` keeps `Outfit Icon`,
  and a drag's copy shows none.
- Hover, in every list and in the dropdowns' rows: Modern fills a hovered row in the hover
  colour, graded as a selected row's fill; Vanilla lights it with a soft white ellipse fading out to the row's edges, as SkyUI
  lights its MCM title bar (a texture made at load, `Theme::LoadTextures`); Nordic draws
  NORDIC UI's list selection line under it (skyui/inventorylists.swf, `ItemsListEntry`'s
  `selectIndicator`, shape 1: a thin wedge pointed at its left end, #e5e5e5 fading from 0.4
  to nothing), from the shape's points in code, stretched across the row, as thick as the
  shape is in a 28-unit entry of the frame height.
- Selected (a single-choice row, a ticked piece, a ticked dropdown row): Modern fills it in
  the selected colour, 0.6 of it at the left end, full at the centre and fading to nothing at the
  right end, with a 2px rule in the accent on its left edge; Vanilla lays the piece list's white bar fading in from the left over it,
  its right end a point 0.4 times the row's height long, as NORDIC UI's inventory bar's;
  Nordic shows no fill. In Vanilla and Nordic a list's fills (hover and selected) stop 6px
  short of its scroll bar while one shows. The mark: NORDIC UI's MCM page arrow on single-choice and dropdown
  rows in Vanilla and Nordic (Nordic's 4px larger, its window padding 32px); the equipped
  mark on piece rows. A selected outfit row (the outfit the preview shows) has Vanilla's
  equipped mark or Nordic's MCM page arrow in the equipped mark's column at its left end, as
  on a ticked piece row, its grip and name after that column (`Theme::MarkRoomX`). A
  situation's or a category's heading has no such column: its icon is 14px in in Modern, and
  at the list's indent in Vanilla and Nordic, in line with the content around the list; its
  `Edit` as far in from the right end. It has no arrow while selected (Modern's rule only).
  The text, marks and chevron at a row's right end end the frame padding short of it in
  Modern, at it in Vanilla and Nordic. Nordic puts the arrow on a ticked dropdown row
  too, at its start.
- The main window's padding across is Modern's, 24px, in every skin; the tab column keeps
  the skin's room from the window's left edge, and popups the skin's padding.
- A multi-choice dropdown row: Vanilla and Nordic draw the game's checkbox at the row's start
  (after Nordic's arrow), then the label; Modern a check mark at its right end.
- Marks at the right end of each row's name line, in LabelText's grey, the name cut short
  of them: a dressed form (a gown on the stand) for the outfit the actor wears now
  (`Request::wornOutfit`) and the layer over it (`Request::wornLayer`), else a bare form (the Dress tab's icon) for one their
  Default holds; a star (point down, lines from its centre to its inner corners, the upper left face filled) for an outfit the
  actor has for a situation (never Default alone). Each shows a tooltip while the mouse is
  over it: `Current Outfit` (and `Default Outfit` on a second line when their Default holds
  it), `Default Outfit` on the bare form, `For Town, Cold` (`OutfitBrowser::State::situations`,
  computed at Rebuild). The form and the star side by side when both apply. Farthest from
  the name, a warning triangle in the text colour for an outfit with pieces of plugins that
  are not loaded: `Some of its items are not loaded.`; with none of its pieces loaded the
  mark has no tooltip of its own, the row's `None of its items is loaded.` showing over it
  too, and the row is faded as a piece row nobody carries.
- On the Situations and the Wardrobe page, while the player dresses from their inventory
  only, a dot nearest the name: green when the player carries all the outfit's items,
  yellow when some; with none the row is faded.
- Rows meet with no gap (the list lays them out with no item spacing; each row holds the
  former gap, half above and half below, and 5px above and below its name), with no
  alternating row colour. Each name follows the outfit's icon (design.md §9), a square of the text height, 6px before
  it; the icon starts where a piece row's text starts (`Theme::TickTextShift`), or on a
  row with a drag grip 12px past its dots.
- The Filter dropdown is hidden behind a constant, its code kept: it is likely to return.
- Column labels over the list, as the piece list's (`Theme::HeaderRow`): an unnamed icon
  column centred over the rows' icons, then `NAME` over their names. A click on a label
  sorts by its column, a second one reverses the order, the arrow after the sorted label
  showing which way; every other label has the up arrow over the down one, 2px between their
  bases, faded until hovered. The icon column shows its arrows alone, with the tooltip `Sort by
  icon`. Its click area is a row icon's height and reaches on either side to where `NAME`
  starts. Where the rows have a grip, Custom's label comes first, over their dots: a label
  link's rounded square with a grip's dots cut out (docs/outfit-categories.md §4), with no
  arrow, faded until hovered and lit while Custom
  sorts, with the tooltip `Sort by custom order.` / `Drag outfits to reorder them.`; its click
  area runs from the rows' left edge to the icon column's.
  Icon sorts the outfits before the layers (design.md §7 Layers), then by
  `OutfitIcons::kKeys`' order, then `kColors`' order, then the name (icons and colours not
  in the tables last); Name by the name, ASCII case ignored; descending
  reverses the whole order; Custom keeps the order the outfits were dragged into, never
  reversed. Each page's list starts in the sort last clicked on any of them
  (Name ascending until one is).
- The count line under the list, as the piece list's: `12 outfits in the Wardrobe`, or
  `3 of 12 outfits` while the search narrows it. The list's height cap leaves room for it,
  and the list keeps the height of the whole library.
- Search: keeps the outfits whose name contains the typed text, ASCII case ignored. While it
  narrows the list the field's rule is in the accent, a cross at its right end clears it,
  and a line under it says `N found` in the green of a condition met (`0 found` in grey);
  the line is there only while the search narrows the list (the pickers' search alike).
  Escape clears it before it is Back. A selected outfit the search hides stays selected and
  named on the right.
- A second click on the selected outfit deselects it (the Load page, the Update tab, the
  Wardrobe page, the Situations page's outfit list); the preview then shows the ticks again.
- A details pane's count line (the Load page, Update's Current Items, the Situations page's
  outfit details) counts the pieces of plugins that are not loaded and says
  how many; they have no row and stay in the outfit until the user removes them (Missing
  items, below). Hovering the line lists them under their plugin's name as a heading, each by
  the name `outfits.json` keeps, or its FormID within the plugin when it has none
  (`ExistingOutfit::unloaded`, `DrawCountLine`; the chests' count lines alike). The Edit page
  says it on a line of its own with Clean Up (§4).
- Missing items popup (`kMissingItemsPopup`, `DrawMissingItemsPopup`): before each save that
  updates an outfit holding pieces whose form is not found (plugin not loaded, or the item
  gone from a loaded plugin). Title `Missing items` (`Theme::PopupTitle`), `Some items in this
  outfit are from plugins that are not loaded.`, the pieces as the count line's tooltip lists
  them, then `Remove` (tooltip `Remove them from #{Outfit}.`), `Keep` (tooltip `Keep them until
  the plugin is enabled again.`) and `Back` (Escape). Remove or Keep goes on to the path's own
  confirmation, which hands the choice over (`SaveRequest::removeMissing`, the `removeMissing`
  of `Request::onUpdateWorn`; `Library::Update` drops the pieces with Remove); Back returns to the
  page, writing nothing. The choice is not remembered. The paths: the Save page's Update
  (before `Replace items?`), the Dress page's Update (before its write; Back returns to the
  Dress page), and the Edit page's Clean Up, where it has `Remove` and `Cancel` (Escape)
  alone. HUD: Keep `kHudUpdatedUnloaded` (`... stay in it.`), Remove
  `kHudUpdated`. Chests are not asked about (autosave, no confirmation).
- The order and the situation mark text are computed when the list is refreshed, never per
  frame.

## 2. Dress page

- Each group heading of the piece list starts with an icon (`Theme::HeadingIcon`), an 18px
  square at 1080p in every skin, in its grey, centred on the text's line. In Vanilla and Nordic
  a heading starts on the list's indent, in line with the label and the count line around the
  list; in Modern it clears the accent rule, as the rows do. The icons: a backpack over
  `Inventory` and
  `#{Player}'s Inventory`, the dressed form of an outfit row's current-outfit mark over the
  three `Outfit (...)` headings, the layer badge's two diamonds, outlined (`kLayers`), over
  `Layered Outfit ("<layer>")`, the bare form over a loaded outfit's, the chest over a
  loaded chest's (docs/chest-ui.md), the wardrobe over Stored Items (docs/wardrobe-storage.md §8.4).
- The count line ends in `Add from Wardrobe...` (`Theme::LabelLink`, its plus mark
  first), which opens the Load page; greyed while the library is empty, showing
  `kNoOutfits` on hover, else `Add items from an outfit in the Wardrobe.` (`Add from
  Collection...`: `Add items from a collection.`). Not shown for the player while they get no copies
  (`Player equipment` other than Items and copies; `Request::offersWardrobe`); at Actual items
  `Add Stored Items` stands in its place (docs/wardrobe-storage.md §8.4). The Load page lists Stored Items and the outfits and the selected one's
  details; `Add` lists its items under `"#{Outfit}"`, ticking none, and returns, greyed with
  `kNoLoadedPiece` for an outfit with no loaded piece; `Wear` on that heading ticks exactly its
  pieces (docs/wardrobe-storage.md §8.4); `Back` returns with the ticks unchanged (its chest
  mode: docs/chest-ui.md). The buttons are `Update` (the worn outfit's icon after its label; not on a group) and `Save to Wardrobe...` (wardrobe); Escape closes the window, as on every page.
- Tooltips on hover while enabled; a greyed button shows its reason instead:
  - Update: `Update #{Outfit} with the equipped items.`, the outfit's icon and name in the emphasis colour; pressed, it asks `Update #{Outfit}?` over `Removed` / `Added` before any write; greyed: `No outfit to update.`, `Select at least one item.`, the NPC-only item's line, or `No changes to save.` (docs/realtime-dress.md).
  - Save to Wardrobe...: `Save the selected items as a new outfit, or into an existing one.`
- `Restore Outfit (?)`, while Livery dresses the actor, sits at the right end of the Live
  Preview line (`Theme::LineHelpLink`), its text centred on the line's height, in the count
  line's font and colour, lit on hover; the `(?)` is inside its click area and hovering it
  shows the help. A click asks `Restore #{Name}'s original outfit?` / `Their situational
  outfits are cleared too.` with `Restore` / `Cancel`. Restore leaves the window open: it
  turns to the actor again as a switch to them does (docs/target-switching.md §4), after their
  own clothes went back on, so it shows what the hotkey would after a close; where the
  hotkey would refuse them now, it closes instead.
- The `Player's Inventory` heading ends in a `(?)`; the tooltip shows while the mouse
  is over that mark alone: `Selected items move to #{Name} as you leave this page.`
  (or `#{Name} gets a new copy of each selected item; yours stay with you.`), then
  `Quest items are not listed.` or, with ProtectFavorites, `Quest items and your favorites
  are not listed.`
- Vanilla and Nordic draw text fields and dropdowns underlined, not framed. A text field has
  a grey pen at its right end, white while the field or the pen is hovered or the field is
  being typed in; a click on the pen starts typing, so the click area is the field's. A
  dropdown's arrow is grey, white while hovered or open.
- A *field* is a label (or none) and the control or list it names; a list's count line under
  it belongs to the list's field. Beyond the item spacing, fields are 6px apart in Modern and
  8px in Vanilla and Nordic (`Theme::SectionGap`); a label sits 3px (Vanilla and Nordic: 5px)
  closer to its control than the item spacing; a count line under a list keeps 6px above it.
- A *button* sits in a page's or popup's button row (`Theme::Button`); a *link* is a clickable
  label in the label font beside a field or a line (`Restore Presets`, `Remove`, `Edit`).
  Vanilla draws its buttons as text alone, 2px larger than the body font, grey
  and white while hovered, with no fill, 2px clear on either side.

## 3. Tab column

- Each page's heading starts with its tab's icon, in the text colour (`Theme::HeadingText` with an icon): the Dress and Load pages the bare form before the actor's name, Wardrobe the wardrobe, Situations the star, Chests the chest, Appearance the palette. Each is drawn as `Theme::HeadingRunText` draws a line icon.
- Player-visible text says `select` for the piece list's ticks (`Select at least one item.`, `the selected items`); specs and code keep `tick`, as `selected` already names the outfit row in the lists.
- A button or link that needs more input before it acts (a name, a choice on another page) ends in `...`; one that only asks for confirmation does not.
- A column of icon tabs at the window's left edge, a rule between it and the page:
  the Dress page (a bare dress form: a torso with round shoulders and a narrow waist, on a stand), the
  Wardrobe page (a wardrobe: a double arched cornice over two doors with upright handles and a
  drawer, on two short legs), the Situations page
  (the star, point down, of the outfit rows' situation mark;
  docs/situation-management-ui.md §3) and Appearance (a painter's palette: a
  round board with a bite out of its lower right, three dabs of paint across from it, smaller
  towards the upper right, each as far from the rim and from the next).
- Icons only, drawn as ImDrawList lines, so they scale with the resolution and take the
  skin's colours: the selected tab in the text colour on the selected row's fill (its corners
  rounded 2px), the others in
  LabelText's grey, lit on hover. Hover shows the tab's name as a tooltip.
- Each tab is centred between the window's left edge and the rule, each drawing on its own
  middle down the tab, except the palette, on its frame's. Nordic's start 8px
  lower, clear of the corner knot.
- Shown on the Dress, Wardrobe, Situations, Chests (docs/chest-ui.md) and Appearance pages
  only; the Load, Save, Edit and chest editor pages have none.
- Switching tabs keeps the Dress page's ticks until the window closes. Leaving the Wardrobe
  page saves its ticks first (§4); leaving the Situations page with unsaved edits asks first
  (docs/situation-management-ui.md §6).
- The rule: Modern, 1px in its rule colour (Tailor 3.0's sidebar divider). Vanilla, 2px in its
  rule grey. Nordic, NORDIC UI's vertical rope, the ornament left and right of the level-up
  menu's `Select an attribute to increase`, taken from its .swf with JPEXS and credited in
  `NORDIC-UI-CREDITS.txt`; without the texture, 1px in its rule colour.
- Nordic's corner knots frame the whole window, tab column included.

### Appearance page

- The SKSE Menu Framework page's Appearance section inside the window, so the look can be
  changed without that framework and seen at once. One column, as wide as the Dress page.
- Heading `Appearance`, its summary line `Other settings are in Livery.ini or on the SKSE
  Menu Framework page.`
- `Window skin`: a dropdown of the palettes, as wide as its longest name, as the settings
  page's dropdown lists them. A choice is written to `[UI] Palette` at once and the window is
  drawn in it from the next frame (`Theme::Apply` runs every frame from `Settings::Skin` and
  `Palette`; every skin's fonts and textures are loaded at start). Restore Original Palette
  at the line's right end while the chosen shipped palette's file differs from what Livery
  ships: its popup `Restore Edge.ini to its original state? Your changes will be lost.`,
  Restore / Cancel.
- Palette files (`Data/SKSE/Plugins/Livery/palettes/*.ini`, sarrai-common's `Palettes`):
  `Skin` (`Modern`, `Vanilla` or `Nordic`; Modern when left out) and the skin's colours, each
  `#RRGGBB` or `#RRGGBBAA`. A skin reads only the colours it uses (Vanilla every one but
  `AccentLight`, Nordic every one but `AccentLight` and `Selected`), and the shipped files
  hold only those. A colour left out or malformed keeps its original: the shipped palette's
  of that file name (so a key added in an update takes each shipped palette's value in an
  older file), else the skin's own; `Livery.log` names a malformed one. `Subheading` colours
  the piece list's group headings with their `(?)`, the outfit lists' category headings, the
  Situation List's situation names, and these headings' rules and fold chevrons (#8DA5AB, a
  silvery grey; Edge: its `Label` grey). The game's art (scroll bar, checkbox, equipped marks) keeps its colours.
  Shipped: Modern, Edge, Vanilla, Nordic, each written only when missing. A `[UI] Palette` key
  Livery.ini lacks (a first start) is written with the palette that suits the UI mod a loose
  file shows (`DetectUiPalette`, first match): Edge for Edge UI or Vel'dun UI, Modern for
  Norden UI, Oathvein UI, Untarnished UI or Dear Diary DM, Nordic for NORDIC UI or Dragonborn
  UI, else Vanilla; a palette already in the INI is never replaced. A new file is listed
  from the next start. The dropdowns list each as `Modern - Edge` (skin, then file), or the
  skin alone for its own palette; the settings page's choice takes effect at the next open.
- The skins: Modern, dark panels with nearly square frames after Edge UI, in Jost; Vanilla,
  the game's menus with a light band round the window and the item card's knots at its
  corners; Nordic, NORDIC UI with its corner knot and heading rope. Their fonts and textures ship in `Data/SKSE/Plugins/Livery/` with their
  licences.
- `Play menu sounds`, a tick written to `[UI] MenuSounds` at once.
- No button row: Escape closes the window. Nothing here is an unsaved edit, so leaving never
  asks.
- The settings page's dropdown and tick show the same state (`Settings::ListPalettes`,
  `ChoosePalette`, `RestoreChosenPalette`, `SetMenuSounds`); the log names the page a change
  came from.

## 4. The Wardrobe page

The page holds the target's own settings for an outfit; the outfit itself changes on the Edit
page (docs/wardrobe-edit.md §1).

- Title `Wardrobe` (the tab's name too), no summary line. Two columns as on the Load
  page: the outfit list (§1) on the left, its count line ending in `Add Category...`
  (`Theme::LabelLink`; docs/outfit-categories.md §6), outside the scrolling list; on the right
  the selected outfit, or `Select an outfit.` (`kNeedOutfit`) as a label with none:
  - its icon and name (`Theme::OutfitNameText`), as over the Load page's details.
  - `Items for #{Name}` with a `(?)` (`Theme::LabelHelpMark`): `Choose which items #{Name}
    wears from this outfit.` / `Changes affect only #{Name}.`; while the row the ticks are for
    does not hold the outfit, the second line is `Changes apply when you press Wear Now.`. On a
    group: `Choose which items this group wears from this outfit.` / `Changes affect only this
    group.` (`... Apply to #{Group}.`).
  - its pieces under `Name` and `Type` column labels (`Theme::HeaderRow`), which sort them as
    the Dress page's do: a click sorts by the column, a second reverses it, from the item sort
    at each open (docs/ui-redesign.md; Name ascending when that is Slot). This order is display
    only and shared with the Situations page's outfit details (`OutfitPieceOrder`), apart from
    the Dress page's. The pieces are the Dress page's tick rows (`Theme::TickRow`, with their
    icons); the last ticked piece cannot be unticked.
  - the count line `x of y items selected`, y the listed pieces.
  - below the room above every button row (`ButtonRowGap`), `Edit...` centred, the links
    `Duplicate` (copy icon) at the line's left end and `Remove` (minus icon) at its right end, as
    the Groups page's; then, in the page's button row 24px under the taller column, `Wear Now`
    (dressed form before its label) as wide as the column. `Edit...` opens the Edit page
    (tooltip `Edit the outfit itself.` / `Changes affect everyone who uses it.`), the ticks
    waiting saved first; greyed for an outfit with none of its pieces loaded (`None of this
    outfit's items are loaded.`), which only Remove tidies.
- The ticks (docs/wardrobe-edit.md §2.2): the ticked pieces are what Wear Now dresses the
  actor in, the unticked ones the items the outfit leaves off on the row they are for
  (`TickRow`: the row Wear Now uses, the situation the actor wears an outfit for now, else the
  Default). They start as that row leaves them, all ticked when it does not have the outfit.
  - While that row holds the outfit (`SavesManageTicks`, `OutfitRows::Holds`), the ticks are
    saved on it 0.5 s after the last one (`kAutosaveDelay`), and at once as another outfit is
    selected, a category's Edit is clicked, Duplicate or Edit... is pressed, or the page is
    left (`SaveManageTicks`): the row as the window has it, the outfit leaving the unticked
    items off, goes through `Request::onSituationsSave` as one `RowEdit`, as the Situations
    page saves an outfit's details. The actor is dressed again for their situations at once; an
    NPC whose 3D is not loaded has their rows written only (`MarkPending`); a group's rows go to
    group-rows.json. No other row and no library outfit changes. The page keeps its look while
    it saves (`quietSave`).
  - Otherwise the ticks are Wear Now's choice, dropped as another outfit is selected or the
    page is left.
- The preview shows the selected outfit less its unticked pieces; with none selected, the Dress
  page's ticks. A layer shows over the Dress page's ticks, what they wear now, less the layer's
  own pieces among them: the ticks sharing a body slot with one of its pieces give way
  (`OverWorn`, `LayeredOver`).
- Duplicate: no popup. The selected outfit as stored is copied (`Request::onManageDuplicate`,
  `Library::Duplicate`) under `X - Copy`, `X - Copy 2`, ... (`ExampleMod::CopyName` among the
  library's names), and the copy is selected and shown on the preview. HUD: `kHudSaved`.
- Wear Now: changes what the actor wears now. The outfit goes to one row in one
  `Assignments::Change`, its unticked pieces left off there (none unticked: all its items),
  the window staying open (§6); nothing moves from the player's inventory. The Save page's
  Create and Wear always gives every item. The row, from `Request::wornFor` (what
  `Request::wornOutfit`, or the Default's items not in the Wardrobe, is worn for):
  - They wear another library outfit for a situation now: a popup (`Apply outfit?`) says
    so, `#{Name} is wearing B for Town.` (random on: `#{Name} is wearing B, one of their
    Town outfits.`), and asks: random off `Make A their new Town outfit?` (B leaves the
    row's list), random on `Add A to their Town outfits and dress them in it?`, or with A
    on that list already `Switch to A for Town?`. Buttons `Yes` (that row; random on, worn as
    the pick) and `Cancel`. The Default is not offered here: the Situations page sets it while
    a situation's outfit is worn.
  - They wear it for a situation now: that row, dressed again.
  - Else (the Default, nothing of Livery's, or a situation removed since): the Default.
  - A layer goes to a row as its layer, over the row's outfit, and never replaces that. The
    rows above are then read for the layer: the situation they wear another layer for
    (`Request::wornLayerFor`), or with no layer on the one their outfit is worn for, is offered
    with `Make A their new Town layer?` when that row has a layer chosen (random off), `Wear A
    over their Town outfit?` when it has none, and the random-on questions as they are. The
    popup with no row offered asks `Wear A over their Default outfit?` (`... their Town
    outfit?`), and `This replaces C.` names only a layer the Default has chosen.
  - In the last two cases it asks first (`Apply outfit?`) only for a Default whose worn outfit
    it replaces, random off, or whose items not in the Wardrobe it replaces, random on or off:
    `Set #{Outfit} as #{Name}'s Default?`, then `This replaces C.`; buttons `Wear Now` /
    `Cancel`. With nothing to say it dresses at once.
  - Its tooltip: `Have #{Name} wear #{Outfit} now.`; for an NPC whose 3D is not loaded
    `#{Name} is not nearby.` / `They change into #{Outfit} when you next meet.`, and only their
    rows change (`ChangeAway`). On a group the button is `Apply to #{Group}`, the group's name
    after the Groups tab's people in the label's colour and no dressed form
    (`ManageApplyRuns`, `Theme::Button(id, parts)`), the popup's `Apply`, and the tooltip
    names the row: `Dress #{Group} in this outfit for Town.` / `Set this outfit as this
    group's default outfit.`
  - Through `Request::onManageApply` with the row; a waiting save of the ticks is called off,
    as this one writes them. Greyed with no outfit selected, with no piece loaded
    (`kNoLoadedPiece`), and while the actor wears the outfit now, every piece Livery put on
    still worn (`Request::piecesNotWorn` 0) and nothing else worn (`Request::extraWorn` 0), for
    the Default or a situation not removed, with the ticks that row's (`kWornAlready`), as it
    would change nothing.
- At the page's bottom, a row of the columns of its own: `Manage Stored Items`
  (docs/wardrobe-storage.md) under the outfit list and Wear Now under the form, each as wide as
  its column. Escape closes the window (it first clears a search, as on the Load page). Leaving
  never asks: there is nothing unsaved.
- `Choose icon` (no title, as every popup), opened by the category editor's icon field, the
  Edit page's and the Save page's Create tab's: the icons whose PNG is loaded, in `OutfitIcons::kKeys`' order, ten to
  a row, each a tile with 6px around it, filled in the hover colour while hovered and in the
  selected colour with a rim while chosen; for an outfit, under them the thirty colours of
  `OutfitIcons::kColors`, ten to a row, each row as wide as the icons, a 1px rim while hovered
  and 2px while chosen, the colour's name on hover; then `OK` / `Cancel`. Each colour's click
  area takes 1px of padding around it and touches the next, so the colours show 2px apart and
  the mouse is never between two. While the mouse is over a colour, every icon shows in it; a
  click chooses an icon or a colour. OK hands the choice back; Cancel or Escape leaves it.
- `Layered outfit (?)` and `Keep items beneath (?)` (`DrawLayerTick`, `DrawKeepBeneathTick`) are
  on the Save page's Create tab (docs/ui-redesign.md) and the Edit page; their helps: `Wear this
  outfit over the current one instead of replacing it.` / `For example, a hood and cloak for the
  Cold situation.`, and `When items occupy the same body slots:` / `On: Keep the items beneath
  and skip those in this outfit.` / `Off: Equip the items in this outfit, replacing those
  beneath.`

### Edit page

The outfit itself, for everyone who wears it (docs/wardrobe-edit.md §3, §4): a session from
`Edit...` on the Wardrobe page to `Done`.

- Title `Edit #{Outfit}`, the outfit as written. One column, top to bottom:
  - `Name / Icon` (`DrawNameField`): the icon field (Choose icon, with the colours) and the name;
    a name another outfit has turns red with the reason under it.
  - `Category` (`DrawCategoryField`): `None`, the categories, `New Category...` (the New
    category popup, which moves the outfit into the new one); a choice writes at once
    (docs/outfit-categories.md §6).
  - The items as the Dress page's item rows with the page's own ticks and item per piece
    (`State::editTicked`, `editItem`; docs/wardrobe-edit.md §3.2): the outfit's heading first,
    its loaded pieces as the page opened, ticked, each on the item it designates; then the
    target's headings and what a Load listed, the same item ticked alike under each. One row per
    armor for a group, an NPC whose 3D is not loaded or Save only. The last ticked item cannot be
    unticked; an item no outfit holds (`Piece::npcOnly`) shows red with the reason under the list
    and is not written.
  - The count line with `Add from Wardrobe...` (and `Add from Chest...`), which open the Load
    page: an outfit's `Load` adds its items to the ticks and lists them under its heading, a
    chest's lists its items unticked, Stored Items lists the stored items.
  - `Revert Changes` at the left end of the line under it (`Theme::LeftLineLink`, where the
    Dress page has Unequip All), tooltip `Undo every change made since you opened this page.`,
    greyed while there is nothing to undo. Its popup: `Revert changes?`, `#{Outfit} goes back to
    how it was when you opened this page.`, `Revert` / `Cancel` (Escape). Revert writes the
    outfit back as the session began (`Request::onEditRevert`, `Library::Restore`): its name,
    every piece (those Clean Up took out included), icon, layer flags, category and place; each
    piece goes back to its item as the page opened (nothing is written for only that).
  - While the outfit holds pieces of plugins not loaded (`DrawUnloadedLine`;
    `Theme::WarningCountText`, then `Theme::InlineLink`): the warning mark and `N items are not
    loaded.` (`1 item is not loaded.`), hovered the pieces as a count line's tooltip lists them
    (§1), then `Clean Up`, which asks Missing items (Remove / Cancel); Remove writes the outfit as
    the page shows it less those pieces (`EditSave::removeMissing`).
  - `Layered outfit (?)`, `Keep items beneath (?)` while it is on, Live Preview, the refusal of
    the last write, then `Done` (Escape too).
- Each edit of the name, icon, items or layer flags is written 0.5 s after the last one
  (`kAutosaveDelay`), never while the name is typed: the whole outfit as the page shows it,
  through `Request::onEditSave` (`Library::Update`, no HUD line); the page keeps its look
  (`quietSave`). A name that cannot be kept is written as the outfit's own and goes back into
  the field at Done. A change of the layer flags has the outfit's other wearers dressed anew by
  the poll after the close (`MarkPending`). No row changes and nobody is dressed before Done.
- `Done` (`Request::onEditDone`, `EditDone`): what waits is written, then the session ends
  with the items chosen (docs/wardrobe-edit.md §4: stored, a piece whose item changed designated
  anew) and the window goes back to the Wardrobe page. A refused write keeps the page with its
  reason; Done again with nothing edited since gives the edits up.
- The preview shows the ticks; a layer over what they wear now (`EditPageShown`).

## 5. Remove

- `Remove` on the Wardrobe page, enabled with an outfit selected (greyed with `kNeedOutfit` on
  hover without one). A popup names the outfit, then for an outfit with none of its pieces
  loaded `None of its items is loaded.`, and
  lists who uses it among Livery's assignments in this save, under `Used by:`: each actor
  (their FormID when not in memory) with the rows that hold it (`Lydia: Default, Town`),
  then `Situations using it fall back to the default outfit. Default outfits made from it keep their
  items.` and `Remove` / `Cancel`.
- Order: the outfit's loaded pieces are read, then `Library::Remove` writes the file; a
  refused or failed write changes no assignment. Then `Assignments::ForgetOutfit` takes the
  outfit off every row (docs/situation-management-ui.md §1): a `chosen` that was it becomes
  0, so an outfit hidden behind it is not worn, and a Default this leaves wearing nothing
  gets those pieces as its pieces. One HUD message sums it up.
- An actor wearing it for a situation is redressed for what applies now (§6), one not in
  memory at their next situation change; a random row with others on its list picks again
  from them. A Default worn from it stays on.
- Afterwards the list is rebuilt without it and nothing is selected; the preview shows the
  Dress page's ticks, or, when the captured actor was redressed, what they wear now, the
  Dress page following them (§6). The Dress page's loaded
  outfit and the Save page's chosen outfit are cleared when they were it.
- Other saves change nothing at load: their rows keep the removed outfit's id, which counts
  as not on the row and never shows (docs/situation-management-ui.md §1), and restoring
  outfits.json brings it back.

## 6. Redressing while the window is open

Assignments run only with no preview on, since the preview restores what it found at
`OutfitPreview::Begin`. A Wardrobe page change that redresses:

- the captured actor, at once, Live Preview on or off. With it on, one SKSE task runs
  `OutfitPreview::End`, the assignment change, then `OutfitPreview::Begin` with the outfit
  the Wardrobe page has selected (its ticks' save), or with what they wear now (Remove, the Edit
  page's Done), so the new
  state is what the preview later restores. The camera and the movement hold stay. When
  Begin refuses, the Live Preview tick greys with the reason, as at Open. With it off, the
  assignment runs in the game the window froze, and the NPC's model is rebuilt at once
  (`Dressing::RefreshModel`; docs/design.md §6). Then the Dress page follows what they wear, as Open would list
  it now (`CaptureWindow::OutfitList::actorPieces`): each piece's heading, the worn pieces
  ticked (the user's ticks replaced), the heading of Livery's outfit named after the one now
  on them, what the page loaded kept listed. Armor the window did not list at Open cannot be listed,
  since its indices are fixed: it shows on the preview but is not ticked.
- any other actor, taken out of a removed outfit or situation: queued and run in `onClose`,
  after the preview ended.
- A load closing the window (`kPreLoadGame`) drops the queue.

What redresses the captured actor: a save of the outfit they wear, for any row,
`Assignments::Refresh`, which reads it from the library again. Pieces are added as Assign
adds them (an NPC gets a copy of a piece they lack); nothing moves from the player's
inventory. Not worn now: nothing, since every row reads its outfit from the library each
time it goes on. Remove: §5.

An Apply (the Wardrobe page's Wear Now, the Save page's Create and Wear, Save and Wear)
dresses the captured actor at once, Live Preview on or off, as above, and the window
stays on its page, the Save page going back to the Dress page as after each of its saves
(docs/ui-redesign.md §4); with Live Preview on the preview begins again on what they wear
now (the Dress page) or the outfit the Wardrobe page has selected. The Dress page follows
what they wear (`actorPieces`), and `Restore` shows while Livery dresses them
(`OutfitList::dressed`). Restore closes the window first.

## 7. Code

- `src/CaptureWindow.cpp`: the window, the Dress page and the tab column; `src/OutfitPages.cpp`: the outfit browser, the outfit lists and the
  Load, Wardrobe and Edit pages; `src/CaptureWindowInternal.h`: the state and helpers the
  window's files share.
- `CaptureWindow`: `SetOutfits` (the rebuilt outfits and rows, the window's indices into
  them found again by id); a call that greys Live Preview with a reason;
  `onManageRemove` and each outfit's users for Remove's popup; the Edit page's session
  (`onEditBegin`, `onEditSave`, `onEditRevert`, `onEditDone`, `EditSave`, `EditDone`);
  `onManageApply` with one row (`Request::wornFor` tells the row of the outfit worn);
  `onSituationsSave` with one row for the Wardrobe page's ticks;
  Apply's popup body (`DrawApplyPopupBody`, `ApplySubject`), which the Save page's Create
  and Wear shares.
- `OutfitBrowser`: the sort keys (`SetSort`), the search and the hidden Filter
  (`kShowFilter`); per outfit its rows and situation mark text. Unit tests cover the keys
  and the marks (`test/OutfitBrowserTests.cpp`).
- `Library`: `Remove` and `Restore`, written through the temporary file as Create and Update are.
- `Assignments`: `ForgetOutfit`, returning the actors wearing it; `ForgetArmor` (the Edit page's
  Done); `ForgetArmorGone` (each co-save load, `OutfitRows::KeepHeldArmor`, unit-tested).
- `Theme` (sarrai-common): the tab column, its icons and rule (Nordic's rope texture), the
  outfit row with its marks (`OutfitMarks`), the rows' fills and NORDIC UI's line, the
  dropdown rows (`DropdownRow`), a label's `(?)` (`LabelHelpMark`), a list heading's
  (`ListHeadingHelp`), a link with its `(?)` (`LabelHelpLink`), a button with one
  (`HelpButton`), the underlined fields with the pen, the icons (bare and dressed form, star,
  palette), `AfterFieldGap`.
- `Plugin.cpp`: the Situation group for `Request::categories` and each outfit's rows, the
  Wardrobe page handlers, the redress queue (§6).

## 8. Checks

- Outfit list: each sort's order; Load from its button; the three skins.
- Wardrobe page: a tick on the outfit worn for the row in effect redresses them about 0.5 s
  later, Live Preview on and off, and survives reselection and a reopen; the same outfit's
  ticks for another row stay as they were; an outfit not on that row starts all ticked and
  its ticks are dropped on leaving it; ticks then Escape, another tab or another outfit save
  first; Add Category... moves no outfit; Wear Now and its tooltip as wide as the column; the
  three skins.
- Edit page: each field's edit reaches `outfits.json` about 0.5 s later and nobody changes
  clothes before Done; a taken name writes the old one and comes back at Done; the category at
  once; Revert Changes puts name, items, icon, layer flags, category and place back; Done on
  the outfit worn redresses them, on another changes nothing worn; a fight closing the window
  keeps the edits. Another enchanted item of a piece ticked, then Done: the outfit designates
  it (log `as designated by a save`), they wear it; a plain one leaves the piece with none.
- Co-save load: in a save where an NPC leaves off an item another save's Edit page took out of
  the outfit, the log's `Dropped N row entr(ies) and M designated item(s)` line; added back, the
  item starts ticked.
- Clean Up (Edit page): the line's count and tooltip; Remove takes the pieces out of
  `outfits.json` and the line goes, Cancel writes nothing; Edit... greyed for an outfit with
  none loaded; reached by keyboard and controller.
- Remove: Remove of an outfit in use lists its users; the captured actor wearing it for a
  situation changes at once, Live Preview on or off; a default from it keeps its
  pieces; the assignments survive save and load.
- Situations and Apply: ticking a free situation and Default, then one that wears another
  outfit (`"B" replaces "A"`, Confirm, Cancel) and saving with Save, Live Preview on (at once) and off
  (at close); Wear Now with nothing to say, for ticked rows and as a replaced Default; the row
  marks and their tooltips; Restore's popup; the heading's `(?)`.
