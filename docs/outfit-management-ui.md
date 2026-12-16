# Outfit management UI

Written 2026-10-20 for the AI that implements it, from the user's draft and the decisions
made on it; current spec only: the outfit list, the Dress page's buttons, the tab column,
the Wardrobe page with Save and Remove, and the redress while the window is open. The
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
  (`ExistingOutfit::unloaded`, `DrawCountLine`; the chests' count lines alike). The Wardrobe
  page says it on a line of its own with Clean Up (§4).
- Missing items popup (`kMissingItemsPopup`, `DrawMissingItemsPopup`): before each save that
  updates an outfit holding pieces whose form is not found (plugin not loaded, or the item
  gone from a loaded plugin). Title `Missing items` (`Theme::PopupTitle`), `Some items in this
  outfit are from plugins that are not loaded.`, the pieces as the count line's tooltip lists
  them, then `Remove` (tooltip `Remove them from #{Outfit}.`), `Keep` (tooltip `Keep them until
  the plugin is enabled again.`) and `Back` (Escape). Remove or Keep goes on to the path's own
  confirmation, which hands the choice over (`SaveRequest::removeMissing`, the `removeMissing`
  of `Request::onUpdateWorn`; `Library::Update` drops the pieces with Remove); Back returns to the
  page, writing nothing. The choice is not remembered. The paths: the Wardrobe page's Save
  (before `Save changes?`), its Apply with unsaved edits (before the items-not-carried alert),
  the unsaved-changes alert's Save Changes (after the alert, whose leave Back calls off; Save's
  popup that may follow does not ask again, nor does that popup's Apply), the Save page's
  Update (before `Replace items?`) and the Dress page's Update (before its write; Back
  returns to the Dress page), and the Wardrobe page's Clean Up, where it has `Remove` and
  `Cancel` (Escape) alone. HUD: Keep `kHudUpdatedUnloaded` (`... stay in it.`), Remove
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
  `Layered Outfit ("<layer>")`, the bare form over the loaded outfit's, the chest over a
  loaded chest's (docs/chest-ui.md).
- The count line ends in `Add from Wardrobe...` (`Theme::LabelLink`, its plus mark
  first), which opens the Load page; greyed while the library is empty, showing
  `kNoOutfits` on hover, else `Add items from an outfit in the Wardrobe.` (`Add from
  Collection...`: `Add items from a collection.`). Not shown for the player while `Dress yourself from inventory only`
  is ticked (`Request::offersWardrobe`). The Load page lists the outfits and the selected one's
  details; `Load` ticks exactly its pieces and returns, listing those nobody carries under
  `"#{Outfit}"`, greyed with `kNoLoadedPiece` for an outfit with no loaded piece; `Back`
  returns with the ticks unchanged (its chest mode: docs/chest-ui.md). The buttons are `Update` (the worn outfit's icon after its label; not on a group), `Save to Wardrobe...` (wardrobe), `Exit`.
- Tooltips on hover while enabled; a greyed button shows its reason instead:
  - Update: `Update #{Outfit} with the equipped items.`, the outfit's icon and name in the emphasis colour; pressed, it asks `Update #{Outfit}?` over `Removed` / `Added` before any write; greyed: `No outfit to update.`, `Select at least one item.`, the NPC-only item's line, or `No changes to save.` (docs/realtime-dress.md).
  - Save to Wardrobe...: `Save the selected items as a new outfit, or into an existing one.`
  - Exit: none.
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
  page or the Situations page with unsaved edits asks first (§4,
  docs/situation-management-ui.md §6).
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
- Exit, which Escape also is. Nothing here is an unsaved edit, so leaving never asks.
- The settings page's dropdown and tick show the same state (`Settings::ListPalettes`,
  `ChoosePalette`, `RestoreChosenPalette`, `SetMenuSounds`); the log names the page a change
  came from.

## 4. The Wardrobe page

- Title `Wardrobe` (the tab's name too), no summary line. Two columns as on the Load
  page: the outfit list (§1) on the left; on the right the selected outfit, editable:
  - icon and name on one line: the icon field (`Theme::IconField`), the outfit's icon with
    8px on either side, as tall as the name field, filled in the hover colour while hovered
    (`Outfit Icon` on hover); then the name, as the Save page's field.
  - A click on the icon field opens `Choose icon` (no title, as every popup): the icons
    whose PNG is loaded, in `OutfitIcons::kKeys`' order, ten to a row, each a tile with 6px
    around it, filled in the hover colour while hovered and in the selected colour with a
    rim while chosen; under them the thirty colours of `OutfitIcons::kColors`, ten to a row,
    each row as wide as the icons, a 1px rim while hovered and 2px while chosen, the colour's
    name on hover; then `OK` / `Cancel`. Each colour's click area takes 1px of padding around
    it and touches the next, so the colours show 2px apart and the mouse is never between two.
    While the mouse is over a colour, every icon shows in it; a click chooses an icon or a
    colour. OK makes the choice the edited icon, an edit as a rename is; Cancel or Escape
    leaves it. Nothing is written until Save. The Save page's Create tab opens the same
    popup for the new outfit's icon (docs/ui-redesign.md).
  - `Layered outfit (?)` (`DrawLayerTick`; its help `Wear this outfit over the current one
    instead of replacing it.` / `For example, a hood and cloak for the Cold situation.`): the outfit's layer flag as edited, an edit as a rename is
    (Save's popup lists it as `Layered outfit: on` or `Layered outfit: off`). Apply and its
    popup treat the outfit as what the tick says, since the edits are saved first.
  - `Keep items beneath (?)` under it, its box under the `Layered outfit` label
    (`DrawKeepBeneathTick`), shown only while `Layered outfit` is on (the lines below move
    up while it is hidden); its help `When items occupy the same body slots:` / `On: Keep the items beneath and
    skip those in this outfit.` / `Off: Equip the items in this outfit, replacing those
    beneath.`): the outfit's `keepBeneath` as edited (design.md §7 Layers), an edit while
    `Layered outfit` is on (Save's popup lists it as `Keep items beneath: on` or `off`, unless
    `Layered outfit` goes off). The Edit page has neither tick. With `Layered outfit` on,
    its preview shows the ticks over what they wear (`EditShown`, as the Wardrobe page's
    `ManagedPreview`), shown whole again at each tick.
  - 4px of extra room, then its pieces under `Name` and `Type` column labels
    (`Theme::HeaderRow`), which sort them as the Dress page's do: a click sorts by the column,
    a second reverses it, from the item sort at each open (docs/ui-redesign.md; Name ascending
    when that is Slot). This order is display only and
    shared with the Situations page's outfit details (`OutfitPieceOrder`), apart from the Dress
    page's; the outfit's own list keeps its order, so sorting is no edit. Under the list, the
    count line ending in `Edit Items...` (`Theme::LabelLink`; its tooltip `Add or remove items
    in this outfit.`), as on the Dress page: `x of y items
    selected`, y the listed pieces. While the outfit holds pieces from plugins that are not
    loaded, a line under it (`DrawUnloadedLine`; `Theme::WarningCountText`, then
    `Theme::InlineLink`): the warning mark and `N items are not loaded.` (`1 item is not
    loaded.`), hovered the pieces as a count line's tooltip lists them (§1), then `Clean Up`,
    greyed with `Save or discard your changes first.` while the outfit has library edits. Clean
    Up asks Missing items (Remove / Cancel), and Remove writes the outfit as stored, its name,
    icon, layer flags and loaded pieces, less those pieces (`RequestCleanUp`, through
    `Request::onManageUpdate` as Save, `SaveRequest::removeMissing`), changing no row; with none
    of its pieces loaded it opens Remove's popup instead (§5), as nothing would be left. The
    list leaves room for the line only while it shows. Then `Save` (wardrobe
    icon before its label), centred in the column below the room above every button row
    (`ButtonRowGap`, as the page's own
    buttons have), not shown with no outfit selected. The pieces are the Dress
    page's tick rows (`Theme::TickRow`, with their icons): the ticked ones are what Apply
    dresses the actor in, the unticked ones the items the outfit leaves off on the row Apply gives it (design.md §2).
    They start as that row leaves them, the row the actor wears the outfit for now, else the
    Default (all ticked when it does not have the outfit); the last ticked piece cannot be
    unticked. A tick is not an unsaved edit (no unsaved-changes alert asks about it):
    selecting an outfit, or a change the window takes (`SetOutfits`), starts the ticks again
    from the rows; Save makes the ticked pieces the outfit's, Remove ignores
    them. The Load page's details and the Save page's piece columns keep the same room before
    their count line, which stays over their list. Their read-only piece rows have the same icons
    (`Theme::TextRow`), and the outfit's name over the Load page's details, its icon as the
    outfit list draws it (`Theme::OutfitNameText`).
- With an empty library the page shows the empty list.
- Edits are kept for one outfit at a time. Selecting another outfit while the selected one
  has unsaved edits asks `Changes to #{Outfit} will be lost.` with the lines of what the
  edits change (as Save's popup lists them, the item count that of the edited items), then
  `Discard changes` / `Keep editing`.
- The preview shows the selected outfit as edited, less its unticked pieces; with none
  selected, the Dress page's ticks. A layer shows over the Dress page's ticks, what they wear
  now, less the layer's own pieces among them: the ticks sharing a body slot with one of its
  pieces give way (`OverWorn`, `LayeredOver`).
- Buttons `Apply to #{Name}` (dressed form before its label) and `Exit`. `Save` is in the right
  column, above, with `Remove` (§5) at its line's right end, a link drawn as Restore is, without
  the `(?)` (`Theme::LineLink`), and `Duplicate` at its left end (`Theme::LeftLineLink`); the
  column shows them only with an outfit selected.
  - Duplicate: no popup. The selected outfit as saved is copied (`Request::onManageDuplicate`,
    `Library::Duplicate`) under `X - Copy`, `X - Copy 2`, ... (`ExampleMod::CopyName` among the
    library's names), and the copy is selected and shown on the preview. With unsaved edits, Discard
    changes / Keep editing first, as before another outfit is selected. HUD: `kHudSaved`.
  - Save: writes the outfit as edited less its unticked pieces: the ticked pieces become its
    pieces in the library, for every actor and row that has it (unlike Apply, which leaves
    them off on one row only). Greyed until that differs from the library (icon, trimmed
    name, ticked pieces), with an empty name (`kNeedName`), and with one another outfit has,
    the field red with the reason under it as it is typed (`OutfitNameProblem`, as the Save
    page's). A popup (`Save changes?`) lists
    what changes under `Save your changes to #{Outfit}?`, one line each (`Items: N to M`,
    `New name: B`, `Icon: changed`); the buttons are `Confirm` / `Cancel`. An outfit holding
    pieces that are not loaded shows the Missing items popup first (§1). When the save takes unticked items out of the outfit
    (library pieces left unticked; those the Edit page took out are not among them), the popup
    is instead titled `Remove items from the outfit?` (`Theme::PopupTitle`), then
    `These unselected items will be removed from #{Outfit}:` (the outfit's icon
    and name in the emphasis colour, `Theme::RunText`), the items as bullets, the other
    changes (rename, icon, the item count only when the Edit page changed the pieces),
    `To keep these items in the outfit, choose Apply to #{Name} instead.`,
    and the buttons `Save` (wardrobe icon) / `Apply to #{Name}` (dressed form; greyed as the
    page's Apply) / `Cancel`. An NPC-only item among the edits greys Save, and Apply with
    unsaved edits, before any write (docs/ui-redesign.md, `Piece::npcOnly`). Its Apply closes the popup and goes on as the page's Apply,
    writing nothing first beyond what that Apply writes; Apply and Cancel call off a leave
    the unsaved-changes alert started. The window hands the edits to
    `Request::onManageUpdate`; no row changes. CLAUDE.md §2.1 applies: a name another outfit
    has (ASCII case ignored) is refused, and a refused or failed write changes nothing and
    shows the error. On success the window stays open: the list is rebuilt
    (`CaptureWindow::SetOutfits`), the edits start again from the library, the outfit stays
    selected (found by id), and the captured actor is redressed when they wear it (§6).
  - Apply to #{Name}: changes what the actor wears now. The outfit goes to one row in one
    `Assignments::Change`, its unticked pieces left off there (none unticked: all its items),
    the window staying open (§6); nothing moves from the
    player's inventory. The Save page's Create and Apply always gives every item. The row, from `Request::wornFor` (what
    `Request::wornOutfit`, or the Default's items not in the Wardrobe, is worn for):
    - They wear another library outfit for a situation now: a popup (`Apply outfit?`) says
      so, `#{Name} is wearing B for Town.` (random on: `#{Name} is wearing B, one of their
      Town outfits.`), and asks: random off `Make A their new Town outfit?` (B leaves the
      row's list), random on `Add A to their Town outfits and dress them in it?`, or with A
      on that list already `Switch to A for Town?`; with library edits `Save changes and
      make A their new Town outfit?` (`Save changes, add A to their Town outfits, and dress
      them in it?`, `Save changes and switch to A for Town?`) and their lines. Buttons `Yes`
      (that row; random on, worn as the pick),
      `Apply as Default (?)` and `Cancel`. Apply as Default gives the Default the outfit,
      the situation's outfit staying; its help: `Sets "A" as #{Name}'s default outfit. Their
      current situational outfit stays equipped.` (`Sets "A" as #{Name}'s default outfit, replacing
      "C". ...` when it replaces the Default's), and `Your changes are saved first.` with
      library edits (a tooltip: the names quoted).
    - They wear it for a situation now: that row, dressed again.
    - Else (the Default, nothing of Livery's, or a situation removed since): the Default.
    - A layer (the tick as edited) goes to a row as its layer, over the row's outfit, and
      never replaces that. The rows above are then read for the layer: the situation they wear
      another layer for (`Request::wornLayerFor`), or with no layer on the one their outfit is
      worn for, is offered with `Make A their new Town layer?` when that row has a layer chosen
      (random off), `Wear A over their Town outfit?` when it has none, and the random-on
      questions as they are; Apply as Default's help: `Sets "A" as #{Name}'s default layer.` /
      `It is worn wherever no situation has a layer of its own.` (`..., replacing "C".`). The
      popup with no row offered asks `Wear A over their Default outfit?` (`... their Town
      outfit?`), and `This replaces C.` names only a layer the Default has chosen.
    - In the last two cases it asks first (`Apply outfit?`) only with library edits or a
    Default whose worn outfit it replaces, random off, or whose items not in the Wardrobe it
    replaces, random on or off: `Apply #{Outfit} as #{Name}'s
    Default?` (`... to #{Name} for Town?`), with library edits `Save changes and apply
    #{Outfit} ...?` and their lines, then `This replaces C.` when it replaces the
    Default's; buttons `Apply` (`Save and Apply` with library edits) /
    `Cancel`. With nothing to say it dresses at once. Its tooltip says which: `Dress #{Name}
    in this outfit as their Town outfit, or make it their default outfit.` / `... for Town.` /
    `... as their default outfit.` With library edits it goes through `onManageUpdate` with
    `apply` and the row: the library write first (CLAUDE.md §2.1), a refused or failed one
    assigns nothing and shows the error; else through `Request::onManageApply` with the
    row. Greyed with no outfit selected, with no edited piece (`kNoLoadedPiece`), with
    library edits and an empty name (`kNeedName`) or one another outfit has, and with no library edits while the actor
    wears the outfit now, every piece Livery put on still worn (`Request::piecesNotWorn` 0)
    and nothing else worn (`Request::extraWorn` 0), for the Default or a situation not
    removed, with the ticks that row's (`kWornAlready`), as Apply would change
    nothing.
  - Exit closes the window. Escape does what Exit does (it first clears a search, as on the
    Load page).
- Exit, Escape or another tab with unsaved edits shows `Unsaved changes to #{Outfit}.`
  with the lines Save's popup lists, then `Save Changes` /
  `Discard Changes` / `Back`: Save Changes saves, then goes once the write took (a refused
  one stays); when the save takes unticked items out of the outfit it first opens Save's
  popup, whose Save does the same (Cancel stays); Discard Changes starts the edits again from
  the library and goes; Back stays.

### Edit page

- Reached from `Edit Items...`: the Dress page's piece list (headings, columns, sorting) with the
  outfit's edited pieces listed and ticked exactly, those nobody carries under their own
  heading, as after Load. Its ticks are its own; the Dress page's stay as they were.
- Title `Edit <outfit icon> #{Outfit}` (`Theme::HeadingRunText`), the icon and the name in the
  palette's emphasis, the name and icon as edited on the Wardrobe page (the saved name while its
  field is empty), no summary line, no tab column. It has the window's Live Preview
  tick; the preview shows this page's ticks.
- The count line ends in `Add from Wardrobe...`, as on the Dress page (§2): the
  Load page opens, and Load adds the selected outfit's pieces to this page's ticks instead
  of replacing them: a ticked piece sharing a body slot with one of them is unticked, as a
  tick would untick it. Its pieces nobody carries stay listed, and their heading names every
  outfit they come from (`"A", "B"`). While the Load page is open the
  preview shows this page's ticks with the selected outfit added; Load and Back return to
  this page, nothing written.
- `Use Selected Items` (needs a tick, `kNeedPiece`): the ticks become the outfit's edited
  pieces and the page returns to the Wardrobe page, its unticked pieces among them staying
  unticked (all ticked again when they were all); nothing is written. `Back` and Escape
  return with the edited pieces as they were.

## 5. Remove

- `Remove` on the Wardrobe page, enabled with an outfit selected (greyed with `kNeedOutfit` on
  hover without one); Clean Up opens the same popup for an outfit with none of its pieces
  loaded. A popup names the outfit, then for such an outfit `None of its items is loaded.`, and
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
  the Wardrobe page has selected (Update), or with what they wear now (Remove), so the new
  state is what the preview later restores. The camera and the movement hold stay. When
  Begin refuses, the Live Preview tick greys with the reason, as at Open. With it off, the
  assignment runs in the game the window froze, and the NPC's model is rebuilt at once
  (`Dressing::RefreshModel`; docs/design.md §6). Then the Dress page follows what they wear, as Open would list
  it now (`CaptureWindow::OutfitList::actorPieces`): each piece's heading, the worn pieces
  ticked (the user's ticks replaced), the heading of Livery's outfit named after the one now
  on them, the loaded outfit let go. Armor the window did not list at Open cannot be listed,
  since its indices are fixed: it shows on the preview but is not ticked.
- any other actor, taken out of a removed outfit or situation: queued and run in `onClose`,
  after the preview ended.
- A load closing the window (`kPreLoadGame`) drops the queue.

What redresses the captured actor: a save of the outfit they wear, for any row,
`Assignments::Refresh`, which reads it from the library again. Pieces are added as Assign
adds them (an NPC gets a copy of a piece they lack); nothing moves from the player's
inventory. Not worn now: nothing, since every row reads its outfit from the library each
time it goes on. Remove: §5.

An Apply (Apply to #{Name}, Save and Apply, the Save page's Create and
Apply) dresses the captured actor at once, Live Preview on or off, as above, and the window
stays on its page, the Save page going back to the Dress page as after each of its saves
(docs/ui-redesign.md §4); with Live Preview on the preview begins again on what they wear
now (the Dress page) or the outfit the Wardrobe page has selected. The Dress page follows
what they wear (`actorPieces`), and `Restore` shows while Livery dresses them
(`OutfitList::dressed`). Restore closes the window first.

## 7. Code

- `src/CaptureWindow.cpp`: the window, the Dress page, the tab column and the
  unsaved-changes alert; `src/OutfitPages.cpp`: the outfit browser, the outfit lists and the
  Load, Wardrobe and Edit pages; `src/CaptureWindowInternal.h`: the state and helpers the
  window's files share.
- `CaptureWindow`: `SetOutfits` (the rebuilt outfits and rows, the window's indices into
  them found again by id); a call that greys Live Preview with a reason;
  `Request::onManageUpdate`, `onManageRemove` and each outfit's users for Remove's popup;
  `onManageApply` with one row (`Request::wornFor` tells the row of the outfit worn);
  Apply's popup body (`DrawApplyPopupBody`, `ApplySubject`), which the Save page's Create
  and Apply shares.
- `OutfitBrowser`: the sort keys (`SetSort`), the search and the hidden Filter
  (`kShowFilter`); per outfit its rows and situation mark text. Unit tests cover the keys
  and the marks (`test/OutfitBrowserTests.cpp`).
- `Library`: `Remove`, written through the temporary file as Create and Update are.
- `Assignments`: `ForgetOutfit`, returning the actors wearing it.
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
- Wardrobe page: switching tabs keeps the ticks and the edits; Save's popup, HUD message and
  rebuilt list; sorting by Name and Type leaving Save greyed; a taken name refused; Edit, Use Selected Items and Back; the three warnings;
  Save of the outfit the captured actor wears, at once with Live Preview on and off (the
  frozen game showing the new outfit, no empty torso); the three skins.
- Clean Up: the line's count and tooltip; greyed with edits; Remove takes the pieces out of
  `outfits.json` and the line goes, Cancel writes nothing; with none loaded, Remove's popup
  and its extra line; reached by keyboard and controller.
- Remove: Remove of an outfit in use lists its users; the captured actor wearing it for a
  situation changes at once, Live Preview on or off; a default from it keeps its
  pieces; the assignments survive save and load.
- Situations and Apply: ticking a free situation and Default, then one that wears another
  outfit (`"B" replaces "A"`, Confirm, Cancel) and saving with Save, Live Preview on (at once) and off
  (at close); Apply to #{Name} with nothing to say, with edits (Save and Apply; a taken
  name refused, nothing assigned), for ticked rows and as a replaced Default; the row marks
  and their tooltips; Restore's popup; the heading's `(?)`; Exit with and without edits;
  leaving for another tab with edits, Save Changes, Discard Changes and Back.
