// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CaptureWindow.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Search, filter and sort of the library outfits listed on the outfit pages, each outfit's
// categories (the Situation marks), and the Wardrobe's categories as headings, open or closed
// (see OutfitBrowser.cpp).
// Pure logic with no ImGui or SKSE, so the unit tests build it.
//
// Contract: a State belongs to one Request: call Reset with it before anything
// else, and pass that same Request to every later call.
namespace OutfitBrowser
{
	constexpr std::size_t kSearchCapacity = 64;  // bytes, UTF-8, including the terminator

	// The outfit lists' columns, in their order (the header's): the icon's and Name's labels, then
	// the grip column's (Theme::HeaderGrip), which comes before them on screen.
	enum class SortKey
	{
		kIcon,   // the outfits before the layers, then OutfitIcons' key order, its colour order, the name
		kName,   // the name, ASCII case ignored
		kCustom  // ExistingOutfit::order, the order the user dragged them into; never descending
	};

	// One row of the Filter dropdown: a category, or the row for outfits in
	// none of its group's categories.
	struct FilterOption
	{
		std::string group;     // heading the row is listed under
		std::string label;     // shown as is
		int         category;  // index into Request::categories; -1 for the "No <group>" row
	};

	// A run of `visible` under one Wardrobe category's heading (docs/outfit-categories.md §2).
	struct Section
	{
		std::uint32_t folder = 0;  // Request::folders' id; 0 for Uncategorized
		std::size_t   begin = 0;   // into `visible`
		std::size_t   count = 0;
	};

	// Where an outfit dropped between rows under Custom goes (docs/outfit-categories.md §5).
	struct Place
	{
		std::uint32_t folder = 0;     // the category of the rows it goes among; 0 for Uncategorized, or a list with no headings
		std::uint32_t anchor = 0;     // the outfit it goes next to: ExistingOutfit::id
		bool          after = false;  // right after `anchor`; else right before it
	};

	struct State
	{
		std::array<char, kSearchCapacity> search{};      // matched anywhere in the name, ASCII case ignored
		std::vector<FilterOption>         filter;        // per group of Request::categories: its categories, then its "No <group>" row
		std::unique_ptr<bool[]>           filterTicked;  // one per filter; bool[] for the rows' bool&
		SortKey                           sort = SortKey::kName;
		bool                              descending = false;  // the whole order reversed, ties included; never for Custom
		// Indices into Request::existingOutfits that pass, in display order: with Request::folders,
		// category by category (`sections`), sorted within each.
		std::vector<int>              visible;
		std::vector<std::vector<int>> categories;  // per outfit: indices into Request::categories it is in, ascending
		// Per outfit: the tooltip of its row's situation mark, "For Town, Cold" from the situations
		// (never Default) the actor wears it for; "" for none.
		std::vector<std::string> situations;
		// With Request::folders, one per category in their order, then Uncategorized, each its
		// outfits' run of `visible`; while the search or the filter narrows the list, only those
		// with a match. Empty with no category: the list has no headings.
		std::vector<Section> sections;
		// The headings closed on this list: Request::folders' ids, 0 for Uncategorized. An id no
		// category has is dropped at Rebuild.
		std::vector<std::uint32_t> collapsed;
	};

	// Everything listed, sorted by `sort` (reversed while `descending`, never for Custom), nothing
	// typed or ticked.
	void Reset(State& state, const CaptureWindow::Request& request, SortKey sort = SortKey::kName, bool descending = false);

	// Rebuilds `visible`. Call after changing search or filterTicked.
	void Refresh(State& state, const CaptureWindow::Request& request);

	// For a request whose outfits or categories changed (CaptureWindow::SetOutfits): keeps
	// the search, the sort and the closed headings of the categories it still has, clears the
	// filter's ticks, then refreshes.
	void Rebuild(State& state, const CaptureWindow::Request& request);

	// Sorts by `key`, reversed while `descending` (never for Custom), then refreshes.
	void SetSort(State& state, const CaptureWindow::Request& request, SortKey key, bool descending);

	// Where the outfits `carried` (ExistingOutfit::id; one, or the Wardrobe page's multiple
	// selection, docs/memo-outfit-multi-select.md §4) dropped under Custom over the row shown at
	// `visible[shown]` go: right before that row, or with `below` right before the next row shown
	// under its heading, or right after it when it is the last one shown there, in that heading's
	// category. So a row the search hides never comes between them and the row they were dropped
	// by. The outfit they go next to is never one of them: where that row is carried, it keeps
	// its place and the others join it there, next to the nearest outfit of the category that
	// stays (the one before it in the custom order, else the one after it). nullopt where the drop
	// would move nothing: every outfit of the category is carried, or they stand at that place
	// together already.
	// Contract: `shown` < visible.size().
	std::optional<Place> PlaceAt(const State& state, const CaptureWindow::Request& request, std::size_t shown, bool below, std::span<const std::uint32_t> carried);

	// The outfits (ExistingOutfit::id) of the rows shown from outfit `from`'s row to outfit `to`'s,
	// both included, in the list's order whichever comes first: a Shift + click's range
	// (docs/memo-outfit-multi-select.md §2). A row under a closed heading is not shown. Empty when
	// either has no row shown.
	std::vector<std::uint32_t> RangeOf(const State& state, const CaptureWindow::Request& request, std::uint32_t from, std::uint32_t to);

	bool IsSearching(const State& state);
	bool IsFiltering(const State& state);
	void ClearSearch(State& state);
	void ClearFilter(State& state);

	// Whether the heading of category `folder` (0 for Uncategorized) shows its outfits: it is
	// not closed, or the search or the filter narrows the list, which shows every heading left
	// open.
	bool IsOpen(const State& state, std::uint32_t folder);

	// Opens or closes the heading; nothing while the search or the filter narrows the list.
	// Returns whether it changed.
	bool Toggle(State& state, std::uint32_t folder);

	// Opens the heading, as for an outfit selected from elsewhere. Returns whether it changed.
	bool OpenFolder(State& state, std::uint32_t folder);

	// The ticked rows' labels joined for the dropdown's closed frame; "Any category" for none.
	std::string FilterPreview(const State& state);
}
