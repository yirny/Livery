# Chests

The window, the settings page and the player docs call a chest a **collection** (the Collections
tab, `Enable collections`, `Add from Collection...`, `Dress with Collection...`). This document, the
code, `chests.json` and `[Window] ItemChests` keep the name chest.

A chest is a named set of items that is never worn: any number of them, several on one body
slot too, kept so the variants of one armor (a visor open and closed, a wig in each colour, an
alternate design) can be picked from when dressing someone, without one outfit per variant and
without the real items in an inventory. Chests are off by default: the `Enable collections` setting
(`[Window] ItemChests`, SKSE Menu Framework page, General section) adds the Collections tab and the
`Add from Collection...` link the next time the window opens. `chests.json` is read either way.

## 1. Data

- `Data/SKSE/Plugins/Livery/chests.json` (`src/Chests.cpp`), beside `outfits.json` and
  shared by every save: `{ "version": 2, "nextId": 2, "chests": [ { "id": 1, "name": "Visors",
  "color": "bone-white", "pieces": [ { "plugin": "Skyrim.esm", "formId": "0x013921",
  "name": "Imperial Light Armor" } ] } ] }`.
  A piece is stored as the outfit library stores one (`PieceFile::PieceRef`: the plugin's file
  name and the local FormID); each form once; `pieces` may be empty. A chest's name is unique
  among chests (ASCII case ignored), independent of the outfits'. Ids are never reused.
  `color` is an `OutfitIcons::kColors` key. A file at version 1 (no `color`) is still read;
  a missing or unknown key is `bone-white`. Load does not rewrite. A write is version 2, and
  the next save of any chest writes the whole file at version 2, stamping `bone-white` on a
  chest that had none. An older Livery refuses version 2 (the chests stay empty; the file is
  not overwritten).
- The same load and write rules as the library (`Chests::Load` sets the writable state once; a
  missing or empty file is no chests and may be written; a file that cannot be read or that a
  newer version wrote leaves the chests empty and is never written; a write goes through a
  temporary file and a rename). Loaded at `kDataLoaded` after `Library::Load`.
- `Chests::Create(name, color)` adds an empty chest in that colour (one that is not a
  `kColors` key is kept as `bone-white`); `Chests::Update(id, name, armor, color)` replaces its
  loaded pieces (pieces from plugins that are not loaded stay), its name and its colour; `Chests::Remove(id)`
  takes it out. Each writes first and changes nothing on a refusal. Nothing else writes the
  file: no chest is ever assigned to a row or worn, so the co-save never names one, and turning
  the setting off or removing Livery changes nothing on anyone.
- What the library and the chests share (`src/PieceFile.h` / `.cpp`): the piece record and its
  JSON, the armor a piece names, the read at load and the write through a temporary file.

## 2. The window

The window lists the chests' items beside the outfits': every loaded item of every chest is
in `Request::pieces` at Open as `PieceGroup::kNotCarried` (listed only while a chest is loaded),
so a chest edit moves indices of that fixed list and never meets a new form. `Request::chests`
(`ChestInfo`: name, items as indices, items not loaded, id, colour) is in name order;
`Request::offersChests` is the setting at Open, never with `saveOnly`. The handlers
(`onChestCreate`, `onChestUpdate`, `onChestRemove`) write first and end with `SetOutfits`, whose
`OutfitList::chests` the window takes as it takes the outfits, finding the edited and the
selected chest again by id.

### Collections tab

The fifth tab (a chest: a box with a domed lid), between Situations and Appearance, while
`offersChests`. Its heading's subtitle: `Items in a chest can be loaded on the Dress page.`
Under `Select a chest to open` the page lists the chests by name over a count line, each after
its own cards (`ChestIcon`: front in its colour, the two behind turned +30° and +60° of hue,
red toward yellow; a grey stays one grey), at the list's left edge (`Theme::Grip::kFlush`: Modern keeps
its padding); a click opens the editor on that chest. `Create New Collection...` (the outline chest icon before its label) opens the `New chest` popup: `Name / Icon`, the cards
before the name (`Collection Color` on the icon, `Collection Name` on the name). The icon opens
the colour popup (the outfit palette, the cards above the swatches in the colour under the
mouse, else the choice). It opens on `bone-white`. OK keeps the choice; Cancel or Escape closes
only that popup. Hover writes nothing. `Create` (Enter) and `Cancel` (Escape); Create hands the
name and the colour to `onChestCreate`, which
adds an empty chest, and the list shows it. Create is greyed with no name (`kNeedName`) or one
another chest has (ASCII case ignored): the field turns red as it is typed, `A collection named "{0}" already exists.`
under it, and Enter does nothing (`ChestNameProblem`). Escape closes the window.

### Chest editor

Reached from the Chests page; no tab column. Title `Edit <cards> #{Chest}`
(`Theme::HeadingRunText`): the collection's cards in their own colours, the name in the palette's emphasis; the name follows the
field once it is entered, by Enter or the field losing focus. The name field is the New chest popup's (`Name / Icon`, the cards, `Collection Color`). OK on a colour that changed is saved as any edit is (`ScheduleAutosave`); a half-typed name still holds that save. A name left empty, or one another
chest has (ASCII case ignored), gives way to the name as saved; while one another chest has is
typed, the field is red with the reason under it, as the New chest popup's. Both lists' rows start at the list's left edge
(`Theme::Grip::kFlush`), level with the group headings. The name field, then two
columns, `Dress with Collection...` (the Dress tab's bare form before it), `Back`, and `Remove`
as a link at the row's right end, as the Wardrobe page's:

- Left, `Items` (the backpack before the label): the items someone carries that are not in the chest, under the Dress
  page's group headings in its order (`State::pieceOrder`), each row its icon and name, an NPC's
  non-playable outfit item (`Piece::npcOnly`, docs/ui-redesign.md) left out; then,
  under `Removed from Collection` (the outline chest icon), the items taken out that nobody carries, listed
  until the page is left. A click puts the item in. Under the list, each on its own line at the
  column's right end, `Add from Wardrobe...` and `Add from Collection...` (each with its icon before the last word)
  open the Load page (`LoadTarget::kChest`) listing the outfits or the other
  chests; its `Add` puts the selection's items in and returns. `No other chests.` greys the
  second link while this is the only chest. Otherwise they show `Choose an outfit from the
  Wardrobe and put its items in the chest.` and `Put another chest's items in this chest.` on
  hover.
- Right, `In Collection` (the outline chest icon before the label): the chest's items as edited, in the same order, over a count line that
  counts the items not loaded and lists them on hover, as an outfit's does. A click takes the item out. Each shows the
  item the collection shows it by, with a chevron that opens the item dropdown where a kind can be chosen, and a leave
  the user asked for stores the player's items of what the visit added or chose (docs/wardrobe-storage.md §8.8).
- Saving: each edit (an item put in or taken out, the Load page's `Add`, a name entered, a colour kept) starts
  the wait of `kAutosaveDelay` (0.5 s) again (`ScheduleAutosave`); then the name and items go to
  `onChestUpdate`, the page taking no input while the write runs but keeping its look, and the editor stays on the chest as
  written, the taken-out items still listed. The name being typed, an open popup or the Load
  page holds the save until it ends. The HUD says nothing of it; the log does.
- `Back` or Escape saves edits not saved yet and returns once the write took; a refused save
  stays and shows the error, and leaving again with the error showing drops the edits and
  returns. `Remove` asks (`Remove #{Chest}?`, the cards in the colour the field shows, Remove / Cancel) and hands the chest to
  `onChestRemove`; the editor returns to the Chests page.
- `Dress with Collection...` leaves as `Back` does (`PendingLeave::loadChest`), but for the Dress
  page with the chest as written loaded there, as its `Add from Collection...` and `Load` would. Greyed
  with `None of its items are loaded.` while the chest as edited has no loaded item.
- The editor dresses nobody and changes no tick: the preview keeps showing the Dress page's
  ticks. Dressing from inventory only (`Request::carriedOnly`) does not apply here.

### Using a chest when dressing

- The Dress page's and the Edit page's count line end in `Add from Wardrobe...`; while
  `offersChests`, `Add from Collection...` (greyed with `No collections yet.`) is right-aligned on the
  line below it (`Theme::LinkLine::kNext`, 4px further apart). Each link has its icon before
  the last word, `[+] Add from <icon> Wardrobe...` (`Theme::LabelLink`'s `icon` and `afterIcon`):
  the Wardrobe tab's wardrobe, the chest. For the player who gets no copies, the rows no real
  item fills are greyed (docs/wardrobe-storage.md §8.4). The chest link opens
  the Load page with the chests listed (`LoadSource::kChests`): a list by name, each after its
  cards, the selected one marked in the mark's column, on the
  left, the selected chest's name and items on the right, no preview change, its button (`Add`
  from the Dress page and the chest editor, `Load` from the Edit page) greyed while none of its
  items is loaded.
- On the Dress page, `Add` lists the chest's items under a heading of their own, `"Visors"` with
  the outline chest icon (the section's mark, not that collection's cards), and ticks none, as an outfit's (docs/wardrobe-storage.md §8.4: kept until the
  target changes, found again by id at `SetOutfits`, so it follows a rename, an edit or a removal
  made with the window open, and a tick on an item that leaves the list goes). Ticking a chest
  item unticks the ticked items on its body slots, as any tick does, and the ticks dress the
  actor in it as in any ticked items (an NPC gets a copy of an item they do not carry; the player
  gets one only with `[Player] Equipment=ItemsAndCopies`).
- On the Edit page, `Load` of a chest lists its items unticked beside the page's ticks, under
  the heading naming the outfits and chests they came from, with the outline chest icon when a chest
  brought an item to it last.
- The worn result is an ordinary set of items: with chest items among the ticks it is not a
  library outfit (`Outfit (Not in Wardrobe)`), unless saved as one.

## 3. Files

`src/Chests.h` / `.cpp` (the store), `src/CollectionIcon.h` (the hue turn; `test/CollectionIconTests.cpp`),
`Data/SKSE/Plugins/Livery/icons/collection/card-back.png`, `card-middle.png`, `card-front.png`
(white RGB, the alpha of the masks), `src/PieceFile.h` / `.cpp` (shared with `src/Library.cpp`),
`src/ChestPages.cpp` (the Chests page and the editor; the chest list and details the Load page
uses), `src/OutfitPages.cpp` (the Load page's chest mode and targets), `src/CaptureWindow.cpp`
(the tab, the count line's links, `State::inventoryShown`, `SetOutfits`),
`src/CaptureWindowInternal.h` (`Page::kChests`, `Page::kChestEdit`, `LoadTarget`, `LoadSource`,
`ChestForm`, `ChestIcon`, `ChestRun`), `src/CaptureWindow.h` (`ChestInfo`, `ChestEdit`, the handlers), `src/Plugin.cpp`
(`Chests::Load` at `kDataLoaded`, the chests in the request, the handlers), `src/Settings.cpp`
(`[Window] ItemChests`), `lib/sarrai-common` (`Theme::TabIcon::kChests`,
`Theme::HeadingIcon::kChest`, `Theme::IconLayer` on `RowIcon` and `SubtitleRun`, `Theme::LinkLine`, `LabelText` and `LabelLink` with an icon), `test/PieceFileTests.cpp`.

## 4. Checks

- Build; `dumpbin /exports` shows the three SKSE exports.
- Log: `No chests.json yet; no chests` on the first start, `Loaded N chest(s) from chests.json`
  after; `ItemChests = 1` once the setting is on.
- Setting off: the window has four tabs and no `Add from Collection...` link.
- Setting on: Collections tab (the outline stays on the tab, the page heading, `Create New Collection...`, `Add from Collection...`, `In Collection` and `Removed from Collection`); Create New Collection... writes `chests.json` version 2 with the empty chest at `bone-white`; the list, the editor heading and Remove show the coloured cards; a grey colour does not separate the cards; changing the colour writes that key; the editor
  moves items between the columns and about 0.5 s later they are in the file; Back right after
  an edit saves it with no alert; a name left empty or taken goes back to the saved one; Remove
  takes the chest out of the file; Dress with Collection... right after an edit saves it and
  shows the Dress page with the chest's items listed unticked under its heading.
- Dress page: `Add from Collection...` lists the chest's items unticked under their
  heading; ticking one unticks the item on its slot and dresses the NPC in it; as the window
  closes it stays on (HUD message).
- Load a save: nothing changes for anyone (chests are never assigned).
