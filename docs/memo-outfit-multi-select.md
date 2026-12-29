# Memo: selecting several outfits

Built in three steps: the selection alone, then the category of several outfits, then their
removal. Each new library write path is in CLAUDE.md §2.1.

## 1. Where

- The Wardrobe page's outfit list only. On the other lists (the Situations page, the Load page,
  the Save page's Update tab) a selection is what the preview shows or what is loaded, so they
  keep one.
- Mouse and keyboard only. The controller has no Ctrl or Shift + click, as it has no drag
  (docs/outfit-categories.md §5).

## 2. Selecting

A plain click works as today (docs/wardrobe-edit.md §2.1: one base and one layer together, the
right column showing the one clicked last). Ctrl and Shift make a multiple selection, as Windows
lists do:

- Ctrl + click adds the row to the selected ones or takes it out. The rows selected before (the
  outfit shown and the one paired with it) stay in.
- Shift + click selects the rows shown from the row clicked last (by a plain or a Ctrl + click)
  to this one, in place of the selection. Rows the search hides and rows under a closed heading
  are not in the range. With no such row shown, it selects this row alone.
- Two or more outfits selected by these clicks are a multiple selection, a base and a layer
  alone included: how they were selected decides, and the right column tells the two apart.
- Left with one outfit, the selection is a plain one again, the right column showing that
  outfit; left with none, nothing is selected.
- A plain click on any row during a multiple selection selects that outfit alone.
- A selected row stays selected while the search hides it or its heading is closed.
- As a multiple selection begins, the ticks of the outfit shown are saved first, as when another
  outfit is selected (§2.2 there); Wear Now's choice of ticks goes.
- A heading's Edit lets the selection go, as today. Open in Wardrobe selects its outfit alone.
- After a write, the outfits no longer in the library leave the selection.

## 3. The right column

With a multiple selection, in place of an outfit's form: `N outfits selected` with Remove (§5)
at that line's right end, then the Category field (§4). The preview shows what the target wears
now. No Wear Now, Duplicate or Edit...: those act on one outfit.

## 4. Category

- The Category field, only while there is a category: the category every selected outfit is in,
  or `(Mixed)` while they are in different ones. Its choices are the categories in their order,
  then `Uncategorized`.
- A choice writes at once, with no popup, as a drop does: the selected outfits already in that
  category keep their place, the others go last in its custom order, in the order they stood in.
  One write of `outfits.json`.
- A drag of a selected row carries the whole multiple selection; a drag of any other row
  carries that row alone and leaves the selection. The copy that follows the mouse reads
  `N outfits`. The payload carries a mark that it stands for the selection, whose ids are read
  at the drop.
- Drops (docs/outfit-categories.md §5) with several outfits carried: between two rows under
  Custom, they go to that place together, in the order they stood in; on a heading or a
  category's rows, as the field's choice. Nothing where every outfit carried is in that
  category already.
- The outfit they go next to is never one of them (`OutfitBrowser::PlaceAt`): where the row the
  place is taken from is carried, it keeps its place and the others join it there, next to the
  nearest outfit of the category that stays (the one before it in the custom order, else the
  one after it). A drop where they stand together already does nothing and shows nothing, a
  single outfit's too.
- `Library::PlaceOutfit` and `SetOutfitFolder` take several outfits, each still one write;
  `Request::onOutfitPlace` hands them over, the field's choice as a drop on that category.

## 5. Remove

- One popup (`DrawRemoveSeveralPopup`), of a fixed width: `Remove N outfits from the Wardrobe?`,
  each outfit's name, in name order, with who has it under it (the lines of a single
  Remove's `Used by:`), in an area that scrolls to keep the popup within the screen; while
  anyone has one, the line on what becomes of them (§6); then `Remove` / `Cancel` (Escape).
- `Request::onManageRemove` takes the outfits, one for a single Remove.
- One write of `outfits.json` takes them all out, or none: a refused or failed write changes no
  row and nobody's clothes.
- Then, for each outfit, what a single Remove does (docs/outfit-management-ui.md §5): its
  designated items, Recently Saved, `Assignments::ForgetOutfit`. The groups' rows lose them in
  one write of `group-rows.json` (`GroupStore::ForgetOutfit`). The window's target is redressed
  once, the others who wore one as after a single Remove. One HUD line,
  `Livery: removed N outfits.`, without the count of characters: the popup named them.
- Accepted: a Default whose outfits all go at once keeps the items of the one taken last, not
  of the one worn, as two single removes in a row leave it. `Assignments` does not change for
  this.

## 6. Text

Drafts, but the first, which is settled:

- `{0} outfits selected`
- `Category`, `(Mixed)`
- `Remove {0} outfits from the Wardrobe?`
- `Situations using them fall back to the default outfit. Where one is the default outfit, its
  items stay as an outfit not in the Wardrobe.`
- `Livery: removed {0} outfits.`
