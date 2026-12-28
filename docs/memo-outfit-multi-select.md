# Memo: selecting several outfits

An idea for after outfit categories (docs/outfit-categories.md) are built. Not planned in
detail, not built.

- Where: the Wardrobe page's outfit list only. On the other lists a selection is what the
  preview shows or what is loaded, so they keep one.
- Selecting, as Windows lists do: Shift + click takes the range from the last selected row,
  Ctrl + click adds or takes out one row.
- Unsaved edits of the selected outfit ask (the unsaved-changes alert) as a second outfit is
  selected.
- The right column, with more than one selected: `N outfits selected`, a Category field (the Edit page has none now),
  Duplicate and Remove. The field shows `(Mixed)` while the selected outfits are in different
  categories; choosing a category puts every selected outfit in it.
- A drag of one selected row moves them all (the main use: many outfits into a category).
  The drag of outfit categories is built with a list of outfits as its payload, so this adds
  no rework.
- Remove: one popup listing who has each of the outfits, then one library write for all;
  Duplicate asks too. Both are new library write paths (CLAUDE.md §2.1, high impact).
- The controller has no Shift or Ctrl + click; how it selects several is open.
