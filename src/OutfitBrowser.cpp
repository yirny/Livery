// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Helpers   - name matching and ordering, the icon order, the categories an outfit is in,
//               filter rows, the Wardrobe categories' runs of the list
//   Browser   - Reset / Rebuild / Refresh / SetSort, where a drop under Custom goes, the search
//               and filter accessors, and the headings' open and closed state
#include "OutfitBrowser.h"

#include "Strings.h"
#include "Utils.h"

#include <algorithm>
#include <compare>
#include <cstddef>
#include <iterator>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
	// --- Helpers --------------------------------------------------------------

	// Outfit names are UTF-8; only ASCII letters fold.
	unsigned char AsciiLower(unsigned char a_c)
	{
		return a_c >= 'A' && a_c <= 'Z' ? static_cast<unsigned char>(a_c - 'A' + 'a') : a_c;
	}

	std::weak_ordering CompareNames(std::string_view a_left, std::string_view a_right)
	{
		const auto compare = [](unsigned char a, unsigned char b) { return AsciiLower(a) <=> AsciiLower(b); };
		return std::lexicographical_compare_three_way(a_left.begin(), a_left.end(), a_right.begin(), a_right.end(), compare);
	}

	// In OutfitIcons' tables: the icon's key, then its colour.
	std::weak_ordering CompareIcons(const OutfitIcons::Icon& a_left, const OutfitIcons::Icon& a_right)
	{
		if (const auto order = OutfitIcons::KeyOrder(a_left.key) <=> OutfitIcons::KeyOrder(a_right.key); order != 0) {
			return order;
		}
		return OutfitIcons::ColorOrder(a_left.color) <=> OutfitIcons::ColorOrder(a_right.color);
	}

	// Contract: the situation group's n-th category is row n of Request::assigned
	// (Request::categories). A row shows the outfits it holds (OutfitRows::Holds).
	bool HoldsRow(const CaptureWindow::Request& a_request, std::size_t a_row, std::uint32_t a_outfit)
	{
		const auto& assigned = a_request.assigned;
		return a_row < assigned.size() && OutfitRows::Holds(assigned[a_row].row, a_outfit);
	}

	// Indices into Request::categories the outfit is in, ascending: the actor's rows holding it.
	std::vector<int> CategoriesOf(const CaptureWindow::ExistingOutfit& a_outfit, const CaptureWindow::Request& a_request)
	{
		const auto&      options = a_request.categories;
		std::vector<int> in;
		std::size_t      row = 0;
		for (std::size_t i = 0; i < options.size(); ++i) {
			if (options[i].group == CaptureWindow::kSituationGroup && HoldsRow(a_request, row++, a_outfit.id)) {
				in.push_back(static_cast<int>(i));
			}
		}
		return in;
	}

	// "For Town, Cold": the situations (rows after Default, in their order) the actor wears
	// the outfit for; "" for none.
	std::string SituationsText(const CaptureWindow::ExistingOutfit& a_outfit, const CaptureWindow::Request& a_request)
	{
		std::string names;
		for (std::size_t row = 1; row < a_request.assigned.size() && row < a_request.situations.size(); ++row) {
			if (HoldsRow(a_request, row, a_outfit.id)) {
				names += (names.empty() ? "" : Strings::Get(Strings::Text::kListSeparator)) + a_request.situations[row].name;
			}
		}
		return names.empty() ? names : Strings::Format(Strings::Text::kForSituations, names);
	}

	// The outfit's categories in one group: indices into Request::categories, ascending.
	std::vector<int> GroupKey(const std::vector<int>& a_categories, const CaptureWindow::Request& a_request, std::string_view a_group)
	{
		std::vector<int> key;
		for (const int index : a_categories) {
			if (a_request.categories[static_cast<std::size_t>(index)].group == a_group) {
				key.push_back(index);
			}
		}
		return key;
	}

	bool MatchesRow(const OutfitBrowser::FilterOption& a_row, const std::vector<int>& a_categories, const CaptureWindow::Request& a_request)
	{
		if (a_row.category >= 0) {
			return std::ranges::binary_search(a_categories, a_row.category);
		}
		return GroupKey(a_categories, a_request, a_row.group).empty();
	}

	// Within a group the ticked rows are alternatives (any one matches); every
	// group with a ticked row must match.
	bool PassesFilter(const OutfitBrowser::State& a_state, const CaptureWindow::Request& a_request, std::size_t a_outfit)
	{
		const auto& rows = a_state.filter;
		const auto& categories = a_state.categories[a_outfit];
		for (std::size_t begin = 0, end = 0; begin < rows.size(); begin = end) {
			bool ticked = false;
			bool matched = false;
			for (end = begin; end < rows.size() && rows[end].group == rows[begin].group; ++end) {
				if (a_state.filterTicked[end]) {
					ticked = true;
					matched = matched || MatchesRow(rows[end], categories, a_request);
				}
			}
			if (ticked && !matched) {
				return false;
			}
		}
		return true;
	}

	// One run of rows per run of Request::categories sharing a group, so a group
	// with no category gets no rows, not even its "No" row.
	std::vector<OutfitBrowser::FilterOption> FilterRows(const CaptureWindow::Request& a_request)
	{
		const auto&                              options = a_request.categories;
		std::vector<OutfitBrowser::FilterOption> rows;
		for (std::size_t begin = 0, end = 0; begin < options.size(); begin = end) {
			const auto& group = options[begin].group;
			for (end = begin; end < options.size() && options[end].group == group; ++end) {
				rows.push_back({ group, options[end].name, static_cast<int>(end) });
			}
			rows.push_back({ group, "No " + group, -1 });
		}
		return rows;
	}

	// The sorted `visible` regrouped category by category, in Request::folders' order, then
	// Uncategorized (an outfit in no category, or in one the request does not list), each run
	// keeping its order; `sections` one per category shown. Nothing with no category.
	void GroupByFolder(OutfitBrowser::State& a_state, const CaptureWindow::Request& a_request)
	{
		a_state.sections.clear();
		const auto& folders = a_request.folders;
		if (folders.empty()) {
			return;
		}
		const auto placeOf = [&](int a_outfit) {
			const auto folder = a_request.existingOutfits[static_cast<std::size_t>(a_outfit)].folder;
			const auto found = std::ranges::find(folders, folder, &CaptureWindow::FolderInfo::id);
			return static_cast<std::size_t>(found - folders.begin());  // folders.size() for Uncategorized
		};
		std::ranges::stable_sort(a_state.visible, {}, placeOf);
		const bool  narrowed = OutfitBrowser::IsSearching(a_state) || OutfitBrowser::IsFiltering(a_state);
		std::size_t begin = 0;
		for (std::size_t place = 0; place <= folders.size(); ++place) {
			std::size_t end = begin;
			while (end < a_state.visible.size() && placeOf(a_state.visible[end]) == place) {
				++end;
			}
			// A category with no match is hidden while the list is narrowed, Uncategorized too.
			if (end > begin || !narrowed) {
				a_state.sections.push_back({ .folder = place < folders.size() ? folders[place].id : 0, .begin = begin, .count = end - begin });
			}
			begin = end;
		}
	}

	// The outfits listed under category `a_folder`'s heading (0 for Uncategorized: those in none,
	// or in a category the request does not list), in its custom order (ExistingOutfit::order),
	// the rows the search hides included: their ids.
	std::vector<std::uint32_t> FolderRun(const CaptureWindow::Request& a_request, std::uint32_t a_folder)
	{
		const auto&                                        folders = a_request.folders;
		std::vector<std::pair<std::size_t, std::uint32_t>> placed;
		for (const auto& outfit : a_request.existingOutfits) {
			const bool listed = std::ranges::find(folders, outfit.folder, &CaptureWindow::FolderInfo::id) != folders.end();
			if ((listed ? outfit.folder : 0) == a_folder) {
				placed.emplace_back(outfit.order, outfit.id);
			}
		}
		std::ranges::sort(placed);
		std::vector<std::uint32_t> run;
		for (const auto& [order, id] : placed) {
			run.push_back(id);
		}
		return run;
	}

	// Whether the outfits `a_carried` stand together at `a_place` already, in its category's run
	// `a_run` (FolderRun): a drop there moves nothing.
	bool StandAt(std::span<const std::uint32_t> a_run, const OutfitBrowser::Place& a_place, std::span<const std::uint32_t> a_carried)
	{
		const auto isCarried = [&](std::uint32_t a_id) { return std::ranges::find(a_carried, a_id) != a_carried.end(); };
		const auto anchor = std::ranges::find(a_run, a_place.anchor);
		const auto count = static_cast<std::ptrdiff_t>(a_carried.size());
		if (count == 0 || anchor == a_run.end() || std::ranges::count_if(a_run, isCarried) != count) {
			return false;  // one of them comes from another category
		}
		if (a_place.after) {
			return a_run.end() - anchor > count && std::all_of(anchor + 1, anchor + 1 + count, isCarried);
		}
		return anchor - a_run.begin() >= count && std::all_of(anchor - count, anchor, isCarried);
	}
}

namespace OutfitBrowser
{
	// --- Browser --------------------------------------------------------------

	void Reset(State& a_state, const CaptureWindow::Request& a_request, SortKey a_sort, bool a_descending)
	{
		a_state.search.fill('\0');
		a_state.sort = a_sort;
		a_state.descending = a_descending && a_sort != SortKey::kCustom;
		Rebuild(a_state, a_request);
	}

	void Rebuild(State& a_state, const CaptureWindow::Request& a_request)
	{
		a_state.filter = FilterRows(a_request);
		a_state.filterTicked = std::make_unique<bool[]>(a_state.filter.size());  // all false
		std::erase_if(a_state.collapsed, [&a_request](std::uint32_t a_folder) {
			return a_folder != 0 && std::ranges::find(a_request.folders, a_folder, &CaptureWindow::FolderInfo::id) == a_request.folders.end();
		});

		a_state.categories.clear();
		a_state.situations.clear();
		for (const auto& outfit : a_request.existingOutfits) {
			a_state.categories.push_back(CategoriesOf(outfit, a_request));
			a_state.situations.push_back(SituationsText(outfit, a_request));
		}
		Refresh(a_state, a_request);
	}

	void Refresh(State& a_state, const CaptureWindow::Request& a_request)
	{
		const auto&            outfits = a_request.existingOutfits;
		const std::string_view search = a_state.search.data();
		a_state.visible.clear();
		for (std::size_t i = 0; i < outfits.size(); ++i) {
			if (ExampleMod::ContainsIgnoringCase(outfits[i].name, search) && PassesFilter(a_state, a_request, i)) {
				a_state.visible.push_back(static_cast<int>(i));
			}
		}

		const bool byIcon = a_state.sort == SortKey::kIcon;
		const bool custom = a_state.sort == SortKey::kCustom;
		const auto before = [&](int a, int b) {
			const auto& left = outfits[static_cast<std::size_t>(a)];
			const auto& right = outfits[static_cast<std::size_t>(b)];
			if (custom) {
				return left.order != right.order ? left.order < right.order : a < b;
			}
			auto order = std::weak_ordering::equivalent;
			if (byIcon) {
				order = left.layer <=> right.layer;  // the outfits before the layers
				if (order == 0) {
					order = CompareIcons(left.icon, right.icon);
				}
			}
			if (order == 0) {
				order = CompareNames(left.name, right.name);
			}
			if (order == 0) {
				return a_state.descending ? a > b : a < b;
			}
			return a_state.descending ? order > 0 : order < 0;
		};
		std::ranges::sort(a_state.visible, before);
		GroupByFolder(a_state, a_request);
	}

	void SetSort(State& a_state, const CaptureWindow::Request& a_request, SortKey a_key, bool a_descending)
	{
		a_state.sort = a_key;
		a_state.descending = a_descending && a_key != SortKey::kCustom;
		Refresh(a_state, a_request);
	}

	std::optional<Place> PlaceAt(const State& a_state, const CaptureWindow::Request& a_request, std::size_t a_shown, bool a_below, std::span<const std::uint32_t> a_carried)
	{
		// The run of rows under the heading of the row dropped by; the whole list with none.
		std::size_t   end = a_state.visible.size();
		std::uint32_t folder = 0;
		for (const auto& section : a_state.sections) {
			if (a_shown >= section.begin && a_shown < section.begin + section.count) {
				end = section.begin + section.count;
				folder = section.folder;
				break;
			}
		}
		const auto idAt = [&](std::size_t a_place) { return a_request.existingOutfits[static_cast<std::size_t>(a_state.visible[a_place])].id; };
		// The row the place is taken from: the one right under it, which they go before, or the
		// last one shown under the heading, which they go after.
		const std::size_t under = a_shown + (a_below ? 1 : 0);
		const bool        last = under == end;
		const auto        row = idAt(last ? end - 1 : under);
		Place             place{ .folder = folder, .anchor = row, .after = last };
		const auto        run = FolderRun(a_request, folder);
		const auto        stays = [&](std::uint32_t a_id) { return std::ranges::find(a_carried, a_id) == a_carried.end(); };
		if (!stays(row)) {
			// A carried row keeps its place and the others join it there: next to the nearest
			// outfit of the category that stays, the one before it, else the one after it.
			const auto at = std::ranges::find(run, row);
			const auto before = std::find_if(std::make_reverse_iterator(at), run.rend(), stays);
			const auto after = std::find_if(at, run.end(), stays);
			if (before == run.rend() && after == run.end()) {
				return std::nullopt;
			}
			place.anchor = before != run.rend() ? *before : *after;
			place.after = before != run.rend();
		}
		return StandAt(run, place, a_carried) ? std::nullopt : std::optional{ place };
	}

	std::vector<std::uint32_t> RangeOf(const State& a_state, const CaptureWindow::Request& a_request, std::uint32_t a_from, std::uint32_t a_to)
	{
		// The rows shown, top to bottom: every one with no heading, else those under an open one.
		std::vector<std::uint32_t> shown;
		for (std::size_t place = 0; place < a_state.visible.size(); ++place) {
			const auto section = std::ranges::find_if(a_state.sections, [place](const Section& a_section) { return place >= a_section.begin && place < a_section.begin + a_section.count; });
			if (section == a_state.sections.end() || IsOpen(a_state, section->folder)) {
				shown.push_back(a_request.existingOutfits[static_cast<std::size_t>(a_state.visible[place])].id);
			}
		}
		const auto from = std::ranges::find(shown, a_from);
		const auto to = std::ranges::find(shown, a_to);
		if (from == shown.end() || to == shown.end()) {
			return {};
		}
		const auto [first, last] = std::minmax(from, to);
		return std::vector<std::uint32_t>(first, std::next(last));
	}

	bool IsSearching(const State& a_state)
	{
		return a_state.search[0] != '\0';
	}

	bool IsFiltering(const State& a_state)
	{
		return std::any_of(a_state.filterTicked.get(), a_state.filterTicked.get() + a_state.filter.size(), [](bool a) { return a; });
	}

	void ClearSearch(State& a_state)
	{
		a_state.search.fill('\0');
	}

	void ClearFilter(State& a_state)
	{
		std::fill_n(a_state.filterTicked.get(), a_state.filter.size(), false);
	}

	bool IsOpen(const State& a_state, std::uint32_t a_folder)
	{
		return IsSearching(a_state) || IsFiltering(a_state) || std::ranges::find(a_state.collapsed, a_folder) == a_state.collapsed.end();
	}

	bool Toggle(State& a_state, std::uint32_t a_folder)
	{
		if (IsSearching(a_state) || IsFiltering(a_state)) {
			return false;
		}
		if (std::erase(a_state.collapsed, a_folder) == 0) {
			a_state.collapsed.push_back(a_folder);
		}
		return true;
	}

	bool OpenFolder(State& a_state, std::uint32_t a_folder)
	{
		return std::erase(a_state.collapsed, a_folder) > 0;
	}

	std::string FilterPreview(const State& a_state)
	{
		std::string preview;
		for (std::size_t i = 0; i < a_state.filter.size(); ++i) {
			if (a_state.filterTicked[i]) {
				preview += preview.empty() ? "" : ", ";
				preview += a_state.filter[i].label;
			}
		}
		return preview.empty() ? "Any category" : preview;
	}
}
