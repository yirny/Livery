# Outfit categories

Both stages (§9) built. A category is a user-made group of Wardrobe outfits: each outfit is
in one category or in none, the outfit lists show the categories as headings, and the user
orders categories and outfits by drag. The window says *category*; the code says *folder*
(`Library::Folder`), because `Request::categories` already names the Situation marks of the
outfit list (docs/outfit-management-ui.md §1).

A category organizes the list and nothing else: it never changes what an outfit holds, who has
it or what anyone wears.

Later, apart from this: selecting several outfits at once (docs/memo-outfit-multi-select.md).

## 1. Data

`outfits.json` (`src/Library.cpp`), shared by every save and character as the outfits are.

```json
{ "version": 3, "nextId": 9, "nextCategoryId": 3,
  "categories": [ { "id": 2, "name": "Guards", "icon": "..." },
                  { "id": 1, "name": "Travel", "icon": "..." } ],
  "outfits": [ { "id": 4, "name": "Guard", "category": 2, "...": "..." } ] }
```

- `categories`: in the order the lists show them. `id` is unique and never reused
  (`nextCategoryId`), `name` unique among categories (ASCII case ignored), `icon` an outfit
  icon's key (`OutfitIcons`) with no colour: the window draws it in the text colour, or in its
  heading's name colour, as a situation's star.
- An outfit's `category` is a category's id; none, or an id no category has, is None. None is
  no entry of `categories`.
- The custom order (§4) is the order of `outfits` in the file: within a category, its outfits
  in file order. No field of its own; the window gets each outfit's place
  (`ExistingOutfit::order`).
- A file with at least one category is written as version 3; one with none as today (1, or 2
  with a layer). A build before this refuses a version 3 file and never writes it, as it does
  a layer's file.
- Kept in the INI, not here: the sort (`[Window] OutfitSort = Custom`, beside Icon and Name)
  and the collapsed categories of each page (`[Window] CollapsedCategoriesWardrobe`,
  `...Situations`, `...Load`, `...Update`: category ids, `0` for Uncategorized), written as the
  window closes. An id no category has is dropped.

## 2. Headings in the outfit lists

All four outfit lists (the Wardrobe page, the Situations page, the Load page, the Save page's
Update tab) behave alike, but for `Edit`.

- With no category, the lists show no heading and look as they do today.
- With one or more: a heading per category in the categories' order, each over its outfits,
  then `Uncategorized` over the outfits in None, always last. `Uncategorized` shows even when
  empty (it is a drop target) and is never dragged, edited or removed.
- A heading: the fold chevron at its left end, the category's icon and name, `(n)`, the number of its outfits the list
  shows (those the search finds while it narrows the list), in the name's colour as a Situation heading's count,
  and on the Wardrobe page `Edit` at its right end (as a Situation heading's). A click
  anywhere else on the row, the chevron included, opens or closes it. The name and the icon are drawn in the
  palette's `Subheading` colour, as a Situation heading's; so is the copy that follows the
  mouse while it is dragged (§5).
- An empty category shows its heading with no count, its name and icon at half that colour's
  opacity, its chevron and rule at half theirs (`Uncategorized` too).
- Open or closed is kept per page (§1). A new category starts open on every page.
- The selected outfit's category is opened when the selection is made from elsewhere (the
  `New category` popup's Create, the Category field, a Duplicate, Open in Wardrobe), and
  stays open.
- Search: a category with no match is hidden, `Uncategorized` included; a closed category
  with a match shows open while the search narrows the list, and a click on a heading does
  nothing then. Clearing the search shows each as it was. The Filter (hidden today) hides and
  opens the same way.
- The count line counts outfits only, as today.

## 3. Category order

Manual only: a heading dragged between two others takes that place, its outfits with it. No
sort moves a category. A new category goes first.

## 4. Sort and the custom order

- The sort orders the outfits inside each category; Icon and Name work as today
  (docs/outfit-management-ui.md §1), within the category.
- Custom: the outfits in the order the user dragged them into (§1). A new outfit goes last in
  its category (None); a Duplicate's copy goes right after its source, in its category.
- The grip column's label, a rounded square with a grip's dots cut out, over the rows' grips,
  is Custom's column label: a click sorts by Custom, and the mark is lit while it does. It has
  no descending order. Icon
  and Name keep their labels and arrows.
- Custom is remembered and shared by the lists as the other sorts are.
- Sorting by Icon or Name never changes the custom order.

## 5. Drag and drop

Every outfit row has a grip (`Theme::Grip::kName`; in Modern level with the headings' dots), and every
category's heading drags from anywhere on it, its dots in its icon's place while hovered
(`Theme::SituationHeading`'s `grip`). Not in a window with no Wardrobe (Save only), which has
no handlers (`Request::onOutfitPlace`, `onFolderPlace`). Drops within the list:

| Dragged | Sort | Dropped on | Result |
| --- | --- | --- | --- |
| Outfit | Custom | a row's upper half: before it; its lower half: before the next row shown under the heading, or after it when it is the last (insert line) | that place in the custom order, and that category |
| Outfit | Icon, Name | a category's heading or rows (the whole category framed) | that category, last in its custom order |
| Outfit | Custom | a heading, open or closed (framed) | that category, last in its custom order |
| Heading | any | a heading's upper half: before it; lower on it or its rows: after it; `Uncategorized`: before it (insert line) | §3 |

- A drop next to the outfit itself, or into its own category, does nothing and shows nothing.

- While the search narrows the list, a drop works as without it. Under Custom the place is
  taken from the rows shown: right before the row under the insert line, or, below the last
  row shown of a category, right after that row. Rows the search hides never move, and none
  comes between the outfit and that row.
- The list scrolls while a drag is held within a row's height of its top or bottom edge, 10
  rows a second.
- On the Situations page a drop on a situation's row still gives the outfit to that row; only
  a drop inside the outfit list moves it.
- With no category and a sort other than Custom, a drop inside the list does nothing.
- The controller has no drag: it changes an outfit's category through the Category field
  (§6). Category order and the custom order are mouse only.
- Each drop is one library write (§8), made at once, with no popup; while it runs the list
  takes no drop and the page does not grey (`State::quietSave`). It changes no page's edits:
  the Wardrobe page's ticks, the Situations page's edits still to be saved and the Save page's
  Update tab stay, and no heading opens or closes.

## 6. The Wardrobe page

- **Category field** (`DrawCategoryField`, on the Edit page, docs/wardrobe-edit.md §3): a
  dropdown, `None`, the categories in their order, then `New Category...`. Choosing one writes
  at once (§8).
- **`Add Category...`** (`Theme::LabelLink` at the right end of the outfit list's count line,
  outside the scrolling list) and the Category field's **`New Category...`**: the `New
  category` popup, as `New group`: `Name the new category and choose its icon.`, the icon field
  and the name field, `Create`, `Cancel`. The icon field opens `Choose icon` over the popup.
  Create is refused while the name is empty, taken or reserved (§7). From Add Category... the
  icon starts as the icon list's first (`OutfitIcons::kKeys`, `armor_head`) and no outfit
  moves (`FolderForm::newMovesOutfit` off, `onFolderCreate` with outfit 0); from New
  Category... it starts as the edited outfit's icon, without its colour, and the new category
  becomes that outfit's.
- **Category editor**: the right column after `Edit` on a heading, in place of an outfit's
  form; the selected outfit is deselected first, its ticks saved (docs/wardrobe-edit.md §2.2).
  The icon field (`Choose icon`), the name, `N outfits` with `Remove` at its line's
  right end. A category's `Choose icon` offers no colour and shows the icons in the text
  colour, as its icon fields do. Edits are
  saved shortly after the last one and as the editor is left; never while the name is empty,
  taken or reserved, which gives way to the category's own name as the editor is left.
- **Remove**: a popup, `Remove #{Category}?` / `Its outfits will move to Uncategorized.`, `Remove`,
  `Cancel`. Its outfits go to None after those already there, in their order. No outfit is
  removed and nobody is redressed.

## 7. Names

A category's name: not empty, unused by any other category (ASCII case ignored), and never
`None` or `Uncategorized` as shown.

## 8. Writes (to add to CLAUDE.md §2.1)

- A category is created only by the `New category` popup's Create (moving the selected outfit
  into it only when opened by New Category...); its name and icon change
  only through the category editor's save; it is removed only through the editor's Remove
  popup, which leaves its outfits in None. The categories' order changes only by a heading's
  drag.
- An outfit's category changes only by the Category field, New Category...'s Create, a drop of the
  outfit in an outfit list, or the removal of its category; its place in the custom order only
  by such a drop, a move to another category, a Create or a Duplicate. Duplicate keeps the
  source's category.
- These writes change no outfit's name, items, icon or layer flags, no row and no assignment,
  and redress nobody. `Library::Update` keeps an outfit's category and place.
- Each is one write of `outfits.json`, game thread only, under the library's load and write
  rules; a refused or failed write leaves the lists as they were.

## 9. Stages

Both ship in one release; each needs its own approval.

1. The data and the library functions, headings with open and close, the search rules, the
   Category field, `New Category...`, the category editor and Remove. Categories stay in
   creation order, newest first.
2. Grips on every list, drag and drop, the Custom sort and its label.

## 10. Open points

- The wording of every new text (`New Category...`, `New category`, `Uncategorized`, `None`,
  the Remove popup, the grip label's tooltip).
- When the Wardrobe becomes per character, the collapsed state moves from the INI to it.
- Export and import (docs/export-import.md) carry categories by name.

## 11. In-game checks

1. No category: the four lists look and sort as before; `outfits.json` keeps its version.
2. Create, rename, re-icon and remove a category; the file after each; a 1.3.x build refuses
   the version 3 file and leaves it unchanged.
3. Headings: open and close, kept per page across a restart; `Uncategorized` last; an empty
   category shown; search hides, opens and restores.
4. Category field: the change shows in all four lists. Add Category...: the new category is
   first, empty, with the head icon, and no outfit moves.
5. Drag: an outfit under Custom, Icon and Name and during a search; onto a closed heading; a
   heading with its outfits; on the Situations page a drop on a row still assigns.
6. Custom survives a sort by Name and back, a Duplicate, a Create, an Update and a restart.
7. A failed write (read-only file): nothing moves in the lists.
