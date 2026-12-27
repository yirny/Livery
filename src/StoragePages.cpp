// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Wardrobe page's storage popups and a save's storing (docs/wardrobe-storage.md; see
// CaptureWindow.cpp for the window and the Save page, OutfitPages.cpp for the Wardrobe page,
// CaptureWindowInternal.h for the state).
//
// FILE MAP
//   Requests            - a popup's ticked rows handed to Request::onTake / onStore in an SKSE
//                         task; the window waits (Status::kSaving) for SetOutfits or SetError
//   Item tables         - the lists of Manage Stored Items' tabs: Search, Filter and Columns
//                         over a sortable header (StorageBrowser), a tick row per item with its
//                         columns, the marks after its name and its icon cells; a double-click
//                         asks for that row alone
//   Take worn items     - inside Manage Stored Items: before a Take of items NPCs wear, who
//                         wears each and whether a copy goes on in its place / Take, Back
//   Manage Stored Items - two tabs as its heading, each with a subtitle saying what it lists:
//                         Stored Items, the stored items and those on loan (an NPC's greyed while
//                         their 3D is not loaded), Take; Your Inventory, the player's items that
//                         may be stored (a plain one the plain limit refuses greyed with the
//                         reason), Store. Each button greyed with none ticked; Done. It stays open over a
//                         request, greyed while it waits, and shows what a request could not
//                         move.
//   Wardrobe page       - the Manage Stored Items (N) link and what opens the popup
//   A save's storing    - the note of the items a save stores
//   Designated items    - the popup that holds an update while a saved item differs from a piece's
//                         designated one: Original or Current per piece, then Update / Back
//   Last save's items   - the line of the items the last save stored under the Dress, Save and
//                         Wardrobe pages, lit as a save replaces it, and its Retrieve popup (the
//                         player's rows ticked, the NPC's not); the popup that explains the storage
//                         once; a save's note of the player's items it gives an NPC for good
//
// Nothing here moves an item: the handlers do (Plugin.cpp), on the game thread.
#include "PCH.h"

#include "CaptureWindowInternal.h"

#include "Settings.h"
#include "sarrai/Theme.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace CaptureWindow::Internal
{
	namespace
	{
		constexpr float kWidthInFonts = 24.0f;       // a storage popup's content width, in font sizes
		constexpr float kRowsTall = 10.0f;           // a storage list's height in rows, whatever it holds
		constexpr float kTableWidthInFonts = 44.0f;  // Manage Stored Items' width, in font sizes: room for its tables' columns
		constexpr float kTableRowsTall = 14.0f;      // their lists' height in rows

		using MoveHandler = std::function<void(const std::vector<std::size_t>&)>;

		// --- Requests ---------------------------------------------------------

		// Contract: the ticks are one per row of their list. SetOutfits sizes them with the lists;
		// this keeps a frame between the two from reading past either.
		void FitTicks(std::vector<bool>& a_ticks, std::size_t a_rows)
		{
			if (a_ticks.size() != a_rows) {
				a_ticks.assign(a_rows, false);
			}
		}

		std::vector<std::size_t> TickedRows(const std::vector<bool>& a_ticks)
		{
			std::vector<std::size_t> rows;
			for (std::size_t i = 0; i < a_ticks.size(); ++i) {
				if (a_ticks[i]) {
					rows.push_back(i);
				}
			}
			return rows;
		}

		// Contract: the handler ends with SetOutfits or SetError (Request::onStore), which ends
		// the wait this starts.
		void RequestMove(State& a_state, const MoveHandler& a_handler, std::vector<std::size_t> a_rows)
		{
			if (!a_handler || a_rows.empty()) {
				return;
			}
			a_state.status = Status::kSaving;
			a_state.error.clear();
			SKSE::GetTaskInterface()->AddTask([handler = a_handler, rows = std::move(a_rows)] { handler(rows); });
		}

		// --- Lists ------------------------------------------------------------

		void SetPopupWidth(float a_fonts = kWidthInFonts)
		{
			// Set before the popup begins: the list runs past the content into the window's
			// padding in some skins, which a popup fitted to its content would grow by each frame.
			const float width = ImGui::GetFontSize() * a_fonts + ImGui::GetStyle().WindowPadding.x * 2.0f;
			ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, FLT_MAX));
		}

		float StorageListHeight(float a_rows = kRowsTall)
		{
			const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;  // Theme::TickRow's
			return FittedListHeight(rowHeight * a_rows, rowHeight);
		}

		void DrawListHint(const char* a_hint)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
			Theme::TextRow(a_hint);
			ImGui::PopStyleColor();
		}

		// A tick row for a stored or storable item, with the Dress page's icon and marks. True
		// when its tick changed.
		bool DrawItemRow(const CaptureWindow::StorageItem& a_item, bool& a_ticked, std::span<const float> a_columnX)
		{
			const auto& piece = a_item.piece;
			const char* cells[] = { piece.name.c_str() };
			const auto  marks = PieceMarksOf(piece);
			const bool  toggled = Theme::TickRow(cells, a_columnX, &a_ticked, { piece.icon, piece.iconColor }, marks.Shown());
			if (const auto* hint = HoveredMarkText(marks)) {
				Theme::Tooltip(hint->c_str());
			} else {
				ShowClippedTip();
			}
			return toggled;
		}

		// --- Item tables ----------------------------------------------------------

		using Column = StorageBrowser::Column;

		// The columns shown, in their order: Name, then those the player chose
		// (Settings::StoredItemView); Collections only while the window offers collections.
		std::vector<Column> ShownColumns(const State& a_state)
		{
			const auto          chosen = Settings::StoredItemView().columns;
			std::vector<Column> shown{ Column::kName };
			for (std::size_t i = 1; i < StorageBrowser::kColumnCount; ++i) {
				const auto column = static_cast<Column>(i);
				if ((chosen & (1u << i)) != 0 && (column != Column::kCollections || a_state.request.offersChests)) {
					shown.push_back(column);
				}
			}
			return shown;
		}

		const char* ColumnLabel(Column a_column)
		{
			switch (a_column) {
			case Column::kName:
				return Strings::Get(Text::kColumnName);
			case Column::kEnchantment:
				return Strings::Get(Text::kColumnEnchantment);
			case Column::kImprovement:
				return Strings::Get(Text::kColumnImprovement);
			case Column::kClass:
				return Strings::Get(Text::kColumnClass);
			case Column::kType:
				return Strings::Get(Text::kColumnType);
			case Column::kSlot:
				return Strings::Get(Text::kColumnSlot);
			case Column::kOutfits:
				return Strings::Get(Text::kColumnOutfits);
			case Column::kCollections:
				return Strings::Get(Text::kPageChests);
			}
			return "";
		}

		// The mark an icon column's label and cells show; kNone for a column of text.
		Theme::HeadingIcon ColumnIcon(Column a_column)
		{
			switch (a_column) {
			case Column::kEnchantment:
				return Theme::HeadingIcon::kLightning;
			case Column::kImprovement:
				return Theme::HeadingIcon::kHammer;
			default:
				return Theme::HeadingIcon::kNone;
			}
		}

		// Each shown column's x from where the rows' text starts (TickRow's columnX): Name after the
		// row icon, the others from the list's right end leftwards, each as wide as its label with
		// the sort arrow or its widest cell, and the gap; Name takes what is left.
		// Contract: outside BeginList, at the list's indent (Theme::ColumnsWidth).
		std::vector<float> ColumnPositions(std::span<const Column> a_columns, std::span<const CaptureWindow::StorageItem> a_items)
		{
			constexpr float kArrowWidth = 8.0f;       // HeaderRow's sort arrow, pixels at 1080p
			constexpr float kOutfitIcons = 4.0f;      // the icons the Outfits column holds before "+N"
			constexpr float kCollectionFonts = 8.0f;  // the Collections column's width, in font sizes

			const float arrow = ImGui::GetStyle().ItemInnerSpacing.x + kArrowWidth * Theme::Scale();
			const auto  widest = [&a_items](auto a_text) {
				float width = 0.0f;
				for (const auto& item : a_items) {
					width = (std::max)(width, ImGui::CalcTextSize(a_text(item).c_str()).x);
				}
				return width;
			};
			const auto widthOf = [&](Column a_column) {
				const bool  icon = ColumnIcon(a_column) != Theme::HeadingIcon::kNone;
				const float label = (icon ? ImGui::GetFontSize() : ImGui::CalcTextSize(ColumnLabel(a_column)).x) + arrow;
				float       cells = 0.0f;
				switch (a_column) {
				case Column::kClass:
					cells = widest([](const CaptureWindow::StorageItem& a_item) -> const std::string& { return a_item.className; });
					break;
				case Column::kType:
					cells = widest([](const CaptureWindow::StorageItem& a_item) -> const std::string& { return a_item.piece.type; });
					break;
				case Column::kSlot:
					cells = widest([](const CaptureWindow::StorageItem& a_item) -> const std::string& { return a_item.piece.slotText; });
					break;
				case Column::kOutfits:
					cells = kOutfitIcons * Theme::RowCellIconStep();
					break;
				case Column::kCollections:
					cells = kCollectionFonts * ImGui::GetFontSize();
					break;
				default:
					break;
				}
				return (std::max)(label, cells) + Theme::ColumnGap();
			};
			std::vector<float> x(a_columns.size(), Theme::RowIconRoom());
			float              right = Theme::ColumnsWidth();
			for (std::size_t i = a_columns.size(); i-- > 1;) {
				right -= widthOf(a_columns[i]);
				x[i] = right;
			}
			return x;
		}

		// The outfits that use `a_item`, by index into Request::existingOutfits, in the Wardrobe's
		// own order (`a_places`, StorageBrowser::WardrobePlaces).
		std::vector<std::size_t> OutfitsOf(const State& a_state, const CaptureWindow::StorageItem& a_item, const std::vector<std::size_t>& a_places)
		{
			const auto&              outfits = a_state.request.existingOutfits;
			std::vector<std::size_t> found;
			for (std::size_t i = 0; i < outfits.size(); ++i) {
				if (std::ranges::find(a_item.outfits, outfits[i].id) != a_item.outfits.end()) {
					found.push_back(i);
				}
			}
			std::ranges::sort(found, {}, [&a_places](std::size_t a_index) { return a_index < a_places.size() ? a_places[a_index] : a_index; });
			return found;
		}

		// The Outfits cell: the outfits' icons, as many as the column holds, the last place given to
		// "+N" when they do not all fit. Returns the tooltip, the outfits' names one per line, while
		// the mouse is over them; "" otherwise.
		// Contract: right after the item's TickRow.
		std::string DrawOutfitsCell(const State& a_state, const std::vector<std::size_t>& a_outfits, float a_columnX, float a_width)
		{
			if (a_outfits.empty()) {
				return {};
			}
			const auto&                 outfits = a_state.request.existingOutfits;
			const float                 step = Theme::RowCellIconStep();
			const auto                  room = static_cast<std::size_t>((std::max)(1.0f, std::floor((a_width - Theme::ColumnGap()) / step)));  // the icons that fit before the next column's gap
			const auto                  shown = a_outfits.size() <= room ? a_outfits.size() : room - 1;
			std::vector<Theme::RowIcon> icons;
			for (std::size_t i = 0; i < shown; ++i) {
				icons.push_back(RowIconOf(outfits[a_outfits[i]]));
			}
			const auto more = shown < a_outfits.size() ? Strings::Format(Text::kMoreIcons, a_outfits.size() - shown) : std::string{};
			if (Theme::RowCellIcons(a_columnX, icons, more.empty() ? nullptr : more.c_str()) < 0) {
				return {};
			}
			std::string names;
			for (const auto index : a_outfits) {
				names += (names.empty() ? "" : "\n") + outfits[index].name;
			}
			return names;
		}

		// The Collections cell: their names, in Request::chests' order.
		std::string CollectionsText(const State& a_state, const CaptureWindow::StorageItem& a_item)
		{
			std::string names;
			for (const auto& chest : a_state.request.chests) {
				if (std::ranges::find(a_item.collections, chest.id) != a_item.collections.end()) {
					names += (names.empty() ? "" : Strings::Get(Text::kListSeparator)) + chest.name;
				}
			}
			return names;
		}

		// What a table's row asked for this frame.
		struct RowInput
		{
			bool toggled = false;
			bool doubleClicked = false;
		};

		// A row of a storage table: its tick and its cells; after its name a person on one on loan
		// (StorageItem::holder) and a broken link on one no outfit uses (`Not used in any outfit.`);
		// in its icon cells the enchantment's and the tempering's marks and the outfits' icons. Each
		// mark and icon shows its tooltip; elsewhere the cell cut short, and on a row greyed for a
		// refusal (StorageItem::refusal) the reason after it. `a_rowEnd`: where the last column
		// ends, as a column's x (Theme::ColumnsWidth, read outside the list).
		RowInput DrawTableRow(const State& a_state, const CaptureWindow::StorageItem& a_item, bool& a_ticked, std::span<const Column> a_columns,
			std::span<const float> a_columnX, float a_rowEnd, const std::vector<std::size_t>& a_places)
		{
			const auto&                                           piece = a_item.piece;
			std::string                                           collections;  // built only where its column shows
			if (std::ranges::find(a_columns, Column::kCollections) != a_columns.end()) {
				collections = CollectionsText(a_state, a_item);
			}
			std::array<const char*, StorageBrowser::kColumnCount> cells{};
			for (std::size_t i = 0; i < a_columns.size(); ++i) {
				switch (a_columns[i]) {
				case Column::kName:
					cells[i] = piece.name.c_str();
					break;
				case Column::kClass:
					cells[i] = a_item.className.c_str();
					break;
				case Column::kType:
					cells[i] = piece.type.c_str();
					break;
				case Column::kSlot:
					cells[i] = piece.slotText.c_str();
					break;
				case Column::kCollections:
					cells[i] = collections.c_str();
					break;
				default:
					cells[i] = "";  // an icon cell
					break;
				}
			}
			std::string unused;  // the broken link's text, for a row that shows it
			if (a_item.outfits.empty()) {
				unused = Strings::Get(Text::kNotUsedInOutfit);
			}
			PieceMarks marks;
			const auto add = [&marks](Theme::HeadingIcon a_icon, const std::string* a_text) {
				marks.marks[marks.count] = { a_icon, TextRgb() };
				marks.texts[marks.count] = a_text;
				++marks.count;
			};
			if (!a_item.holder.empty()) {
				add(Theme::HeadingIcon::kPerson, &a_item.holder);
			}
			if (a_item.outfits.empty()) {
				add(Theme::HeadingIcon::kUnlink, &unused);
			}

			RowInput input;
			bool     on = a_ticked;
			input.toggled = Theme::TickRow(std::span(cells).first(a_columns.size()), a_columnX, &on, { piece.icon, piece.iconColor }, marks.Shown());
			if (input.toggled) {
				a_ticked = on;
			}
			input.doubleClicked = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);

			const std::string* tip = HoveredMarkText(marks);
			std::string        outfitNames;
			const auto         itemMarks = PieceMarksOf(piece);  // the enchantment's first, then the tempering's
			for (std::size_t i = 0; i < a_columns.size(); ++i) {
				switch (a_columns[i]) {
				case Column::kEnchantment:
					if (!piece.enchantment.empty() && Theme::RowCellMark(a_columnX[i], itemMarks.marks[0])) {
						tip = &piece.enchantment;
					}
					break;
				case Column::kImprovement:
					if (!piece.temper.empty() && Theme::RowCellMark(a_columnX[i], itemMarks.marks[itemMarks.count - 1])) {
						tip = &piece.temper;
					}
					break;
				case Column::kOutfits:
					{
						const float width = (i + 1 < a_columns.size() ? a_columnX[i + 1] : a_rowEnd) - a_columnX[i];
						outfitNames = DrawOutfitsCell(a_state, OutfitsOf(a_state, a_item, a_places), a_columnX[i], width);
						if (!outfitNames.empty()) {
							tip = &outfitNames;
						}
						break;
					}
				default:
					break;
				}
			}
			if (tip) {
				Theme::Tooltip(tip->c_str());
			} else if (!a_item.refusal.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
				Theme::Tooltip(AfterClippedText(a_item.refusal).c_str());
			} else {
				ShowClippedTip();
			}
			return input;
		}

		// The list of the tab shown, and the other tab's.
		std::span<const CaptureWindow::StorageItem> TabItems(const State& a_state, bool a_inventory)
		{
			const auto& storage = a_state.request.storage;
			return a_inventory ? storage.storable : storage.stored;
		}

		// Refreshes the view, as the request, the tab or the sort changed (StorageForm::refresh),
		// with the sort the player chose last (Settings::StoredItemView); the filter offers what
		// both tabs' lists call for, so a change of tab keeps it.
		void RefreshView(State& a_state)
		{
			auto& form = a_state.storage;
			if (!std::exchange(form.refresh, false)) {
				return;
			}
			const auto                           view = Settings::StoredItemView();
			std::vector<StorageBrowser::SortKey> keys;
			for (std::size_t i = 0; i < view.sortKeys && i < view.sort.size(); ++i) {
				keys.push_back({ .column = static_cast<Column>(view.sort[i].column), .descending = view.sort[i].descending });
			}
			StorageBrowser::SetSort(form.view, keys);
			StorageBrowser::Refresh(form.view, a_state.request, TabItems(a_state, form.inventoryTab), TabItems(a_state, !form.inventoryTab));
		}

		// The player's columns and `a_sort` as the view to keep (Settings::SetStoredItemView).
		void KeepView(std::uint32_t a_columns, std::span<const StorageBrowser::SortKey> a_sort)
		{
			Settings::ItemTableView view{ .columns = a_columns, .sortKeys = (std::min)(a_sort.size(), std::size_t{ 3 }) };
			for (std::size_t i = 0; i < view.sortKeys; ++i) {
				view.sort[i] = { static_cast<int>(a_sort[i].column), a_sort[i].descending };
			}
			Settings::SetStoredItemView(view);
		}

		// A Filter row's label: the outfit's or the collection's name, or `No outfit`.
		std::string FilterLabel(const State& a_state, const StorageBrowser::FilterOption& a_option)
		{
			using Kind = StorageBrowser::FilterOption::Kind;
			const auto& request = a_state.request;
			switch (a_option.kind) {
			case Kind::kOutfit:
				if (const auto found = std::ranges::find(request.existingOutfits, a_option.id, &CaptureWindow::ExistingOutfit::id); found != request.existingOutfits.end()) {
					return found->name;
				}
				break;
			case Kind::kNoOutfit:
				return Strings::Get(Text::kNoOutfit);
			case Kind::kCollection:
				if (const auto found = std::ranges::find(request.chests, a_option.id, &CaptureWindow::ChestInfo::id); found != request.chests.end()) {
					return found->name;
				}
				break;
			}
			return {};
		}

		// The ticked rows' labels joined, for the dropdown's closed frame.
		std::string FilterPreview(const State& a_state, const StorageBrowser::State& a_view)
		{
			std::string preview;
			for (std::size_t i = 0; i < a_view.options.size(); ++i) {
				if (a_view.ticked[i] != 0) {
					preview += (preview.empty() ? "" : Strings::Get(Text::kListSeparator)) + FilterLabel(a_state, a_view.options[i]);
				}
			}
			return preview;
		}

		// The Filter dropdown's rows: Outfits, then Collections, each under a grey heading, a tick
		// row each. Returns whether a tick changed.
		bool DrawFilterRows(const State& a_state, StorageBrowser::State& a_view)
		{
			using Kind = StorageBrowser::FilterOption::Kind;
			const auto& style = ImGui::GetStyle();
			bool        changed = false;
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.ItemSpacing.x, 0.0f));  // rows carry their own gap
			for (std::size_t i = 0; i < a_view.options.size(); ++i) {
				const auto& option = a_view.options[i];
				const bool  collection = option.kind == Kind::kCollection;
				if (i == 0 || collection != (a_view.options[i - 1].kind == Kind::kCollection)) {
					if (i > 0) {
						ImGui::Dummy(ImVec2(0.0f, style.ItemInnerSpacing.y));
					}
					ImGui::SetCursorPosX(ImGui::GetCursorPosX() + style.FramePadding.x);
					ImGui::TextDisabled("%s", collection ? Strings::Get(Text::kPageChests) : Strings::Get(Text::kColumnOutfits));
				}
				bool on = a_view.ticked[i] != 0;
				ImGui::PushID(static_cast<int>(i));
				if (DrawCategoryRow(FilterLabel(a_state, option).c_str(), on)) {
					a_view.ticked[i] = on ? 1 : 0;
					changed = true;
				}
				ImGui::PopID();
			}
			ImGui::PopStyleVar();
			return changed;
		}

		// Over a storage table, in the small font, on one line: Search (Escape with text typed clears
		// it, while no dropdown is open), Filter with its clear button inside it while a row is
		// ticked, and Columns.
		void DrawTableControls(State& a_state, StorageBrowser::State& a_view)
		{
			constexpr float kSearchShare = 0.4f;  // of the line's width; Filter takes as much less Columns' share
			constexpr float kColumnsShare = 0.25f;

			auto&      form = a_state.storage;
			const bool escapeTaken = StorageBrowser::IsSearching(a_view) && ImGui::IsKeyPressed(ImGuiKey_Escape, false) &&
			                         !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
			ImGui::PushID("controls");
			Theme::PushSmallFont();
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			const float width = ImGui::GetContentRegionAvail().x - gap * 2.0f;

			// Search
			const Theme::FieldStyle searchStyle{ .look = StorageBrowser::IsSearching(a_view) ? Theme::FieldLook::kHighlighted : Theme::FieldLook::kNormal,
				.shape = Theme::FieldShape::kUnderlined,
				.icon = Theme::FieldIcon::kSearch };
			ImGui::SetNextItemWidth(width * kSearchShare);
			ImGui::SetNextItemAllowOverlap();  // the clear button sits on its right end
			bool changed = Theme::InputText("##search", a_view.search.data(), a_view.search.size(), ImGuiInputTextFlags_EscapeClearsAll, Strings::Get(Text::kSearchByName),
				searchStyle);
			bool clear = escapeTaken;
			if (StorageBrowser::IsSearching(a_view)) {
				const ImVec2 fieldMin = ImGui::GetItemRectMin();
				const ImVec2 fieldMax = ImGui::GetItemRectMax();
				const float  side = fieldMax.y - fieldMin.y;
				ImGui::SetCursorScreenPos(ImVec2(fieldMax.x - side, fieldMin.y));
				if (Theme::ClearButton("##clearSearch", side)) {
					QueueMenuSound(kFocusSound);
					clear = true;
				}
			}
			if (clear) {
				StorageBrowser::ClearSearch(a_view);
				changed = true;
			}

			// Filter
			ImGui::SameLine(0.0f, gap);
			const bool              filtering = StorageBrowser::IsFiltering(a_view);
			const Theme::FieldStyle filterStyle{ .look = filtering ? Theme::FieldLook::kHighlighted : Theme::FieldLook::kNormal,
				.shape = Theme::FieldShape::kUnderlined,
				.icon = Theme::FieldIcon::kFilter,
				.previewIsHint = !filtering,
				.clearable = filtering };
			ImGui::SetNextItemWidth(width * (1.0f - kSearchShare - kColumnsShare));
			const bool open = Theme::BeginCombo("##filter", ImGuiComboFlags_HeightLargest, filterStyle);
			if (open) {
				changed = DrawFilterRows(a_state, a_view) || changed;
			}
			if (Theme::EndCombo(open, filtering ? FilterPreview(a_state, a_view).c_str() : Strings::Get(Text::kFilterByOutfit), filterStyle)) {
				QueueMenuSound(kFocusSound);
				StorageBrowser::ClearFilter(a_view);
				changed = true;
			}

			// Columns
			ImGui::SameLine(0.0f, gap);
			const Theme::FieldStyle columnsStyle{ .shape = Theme::FieldShape::kUnderlined, .previewIsHint = true };
			ImGui::SetNextItemWidth(-FLT_MIN);
			const bool columnsOpen = Theme::BeginCombo("##columns", ImGuiComboFlags_HeightLargest, columnsStyle);
			if (columnsOpen) {
				const auto view = Settings::StoredItemView();
				auto       columns = view.columns;
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
				for (std::size_t i = 1; i < StorageBrowser::kColumnCount; ++i) {
					if (static_cast<Column>(i) == Column::kCollections && !a_state.request.offersChests) {
						continue;
					}
					bool on = (columns & (1u << i)) != 0;
					ImGui::PushID(static_cast<int>(i));
					if (DrawCategoryRow(ColumnLabel(static_cast<Column>(i)), on)) {
						columns = on ? columns | (1u << i) : columns & ~(1u << i);
					}
					ImGui::PopID();
				}
				ImGui::PopStyleVar();
				if (columns != view.columns) {
					KeepView(columns, a_view.sort);
				}
			}
			Theme::EndCombo(columnsOpen, Strings::Get(Text::kStorageColumns), columnsStyle);
			Theme::PopSmallFont();
			ImGui::PopID();
			if (changed) {
				form.refresh = true;
			}
		}

		// `{0} selected`, or `{0} selected ({1} hidden)` while the search or the filter hides some.
		void DrawTickedCount(const StorageBrowser::State& a_view, const std::vector<bool>& a_ticks)
		{
			const auto ticked = StorageBrowser::CountTicked(a_view, a_ticks);
			const auto text = ticked.hidden > 0 ? Strings::Format(Text::kStorageSelectedHidden, ticked.count, ticked.hidden) : Strings::Format(Text::kStorageSelected, ticked.count);
			Theme::CountText(text.c_str());
		}

		// A storage table: the column labels (a click sorts, StorageBrowser::Click, for both tabs),
		// then the rows `a_view` shows, a tick each, an item its tab's button may not move greyed.
		// Returns the row double-clicked, an index into `a_items`; nullopt for none.
		std::optional<std::size_t> DrawTable(State& a_state, StorageBrowser::State& a_view, std::span<const CaptureWindow::StorageItem> a_items, std::vector<bool>& a_ticks,
			const char* a_id, const char* a_emptyHint)
		{
			const auto                     columns = ShownColumns(a_state);
			const auto                     columnX = ColumnPositions(columns, a_items);
			const float                    rowEnd = Theme::ColumnsWidth();
			std::vector<const char*>       labels;
			std::vector<Theme::HeaderIcon> icons;
			for (const auto column : columns) {
				const auto icon = ColumnIcon(column);
				labels.push_back(ColumnLabel(column));
				icons.push_back({ .icon = icon, .tip = icon != Theme::HeadingIcon::kNone ? ColumnLabel(column) : nullptr });
			}
			const auto& first = a_view.sort.front();
			const auto  sorted = std::ranges::find(columns, first.column);
			const int   sortedIndex = sorted != columns.end() ? static_cast<int>(sorted - columns.begin()) : -1;
			if (const int clicked = Theme::HeaderRow(labels, columnX, sortedIndex, first.descending, icons); clicked >= 0) {
				QueueMenuSound(kFocusSound);
				StorageBrowser::Click(a_view, columns[static_cast<std::size_t>(clicked)]);
				KeepView(Settings::StoredItemView().columns, a_view.sort);
				a_state.storage.refresh = true;
			}

			const auto                 places = StorageBrowser::WardrobePlaces(a_state.request);
			std::optional<std::size_t> doubleClicked;
			// The release of a double-click's second click, whose press moved its row (below): it
			// ticks nothing, though the list may have changed under it since.
			const auto& io = ImGui::GetIO();
			const bool  secondRelease = io.MouseReleased[ImGuiMouseButton_Left] && io.MouseClickedLastCount[ImGuiMouseButton_Left] >= 2;
			PushListRowSpacing();
			if (Theme::BeginList(a_id, StorageListHeight(kTableRowsTall))) {
				if (a_items.empty() && a_emptyHint) {
					DrawListHint(a_emptyHint);
				}
				for (const auto i : a_view.visible) {
					const auto& item = a_items[i];
					ImGui::PushID(static_cast<int>(i));
					ImGui::BeginDisabled(!item.takeable);
					bool       ticked = a_ticks[i];
					const auto input = DrawTableRow(a_state, item, ticked, columns, columnX, rowEnd, places);
					ImGui::EndDisabled();
					if (input.toggled && !secondRelease) {
						a_ticks[i] = ticked;
						QueueMenuSound(kFocusSound);
					}
					// The first click of the two ticked or unticked the row: its tick is as it was again.
					if (input.doubleClicked) {
						a_ticks[i] = !a_ticks[i];
						doubleClicked = i;
					}
					ImGui::PopID();
				}
			}
			ImGui::PopStyleVar();
			Theme::EndList();
			return doubleClicked;
		}

		// --- Take worn items ----------------------------------------------------

		// Inside Manage Stored Items, before a Take of items NPCs wear (StorageItem::borrower): a
		// line for each, `Take <item> from X?`, the item after its icon, then Take and Back
		// (Escape). Returns the rows to take, the frame Take is pressed; empty otherwise.
		// Contract: between Manage Stored Items' BeginModal and EndPopup, every frame.
		std::vector<std::size_t> DrawTakeWornPopup(State& a_state)
		{
			SetPopupWidth();
			if (!BeginModal(kTakeWornPopup)) {
				return {};
			}
			auto&       form = a_state.storage;
			const auto& items = a_state.request.storage.stored;
			// The list changed under the popup (SetOutfits): its rows name other items now.
			if (form.takeAsked.empty()) {
				ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
				return {};
			}
			for (const auto row : form.takeAsked) {
				if (row < items.size() && !items[row].borrower.empty()) {
					const auto& item = items[row];
					RunLine(Text::kTakeItemFrom, { ItemRun(item.piece, item.piece.name), Theme::SubtitleRun{ .text = item.borrower.c_str(), .isName = true } });
				}
			}
			const char* takeLabel = Strings::Get(Text::kTakeFromNpc);
			const char* backLabel = Strings::Get(Text::kBack);
			BeginButtonRow({ takeLabel, backLabel });
			const bool take = Theme::Button(takeLabel);
			ImGui::SameLine();
			const bool back = Theme::Button(backLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
			EndButtonRow();
			std::vector<std::size_t> rows;
			if (take || back) {
				QueueMenuSound(take ? kOkSound : kCancelSound);
				if (take) {
					rows = std::move(form.takeAsked);
				}
				form.takeAsked.clear();
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
			return rows;
		}

		// --- Manage Stored Items ------------------------------------------------

		// Take's rows: asked for first (kTakeWornPopup) when one is an item an NPC wears.
		// Contract: inside Manage Stored Items' popup, so the one it opens is inside it.
		void TakeOrAsk(State& a_state, std::vector<std::size_t> a_rows)
		{
			const auto& items = a_state.request.storage.stored;
			if (std::ranges::any_of(a_rows, [&items](std::size_t a_row) { return a_row < items.size() && !items[a_row].borrower.empty(); })) {
				a_state.storage.takeAsked = std::move(a_rows);
				ImGui::OpenPopup(kTakeWornPopup);
				return;
			}
			RequestMove(a_state, a_state.request.onTake, std::move(a_rows));
		}

		// The tabs as the popup's heading, as the Save page's (DrawSaveTabs) with an icon before
		// each, and a subtitle saying what the tab lists. A change of tab keeps the search and the
		// filter (RefreshView) and clears every tick, so a button never moves a row of the tab left,
		// and the error line, which tells of that tab's requests.
		void DrawStorageTabs(State& a_state)
		{
			auto&                                  form = a_state.storage;
			const std::array<Theme::HeadingTab, 2> tabs{ { { Theme::HeadingIcon::kWardrobe, Strings::Get(Text::kStoredItems) },
				{ Theme::HeadingIcon::kBackpack, Strings::Get(Text::kYourInventory) } } };
			Theme::BeginHeadingTabs(tabs);
			int clicked = Theme::TextTab(tabs[0].icon, tabs[0].label, !form.inventoryTab) ? 0 : -1;
			Theme::HeadingTabSeparator();
			if (Theme::TextTab(tabs[1].icon, tabs[1].label, form.inventoryTab)) {
				clicked = 1;
			}
			Theme::EndHeadingTabs(Strings::Get(form.inventoryTab ? Text::kStorableItemsHelp : Text::kStoredItemsTabHelp));
			if (clicked < 0 || (clicked == 1) == form.inventoryTab) {
				return;
			}
			QueueMenuSound(kFocusSound);
			form.inventoryTab = clicked == 1;
			form.takeTicks.assign(form.takeTicks.size(), false);
			form.storeTicks.assign(form.storeTicks.size(), false);
			form.refresh = true;
			a_state.error.clear();
		}

		void DrawStoredItemsPopup(State& a_state)
		{
			SetPopupWidth(kTableWidthInFonts);
			if (!BeginModal(kStoredItemsPopup)) {
				return;
			}
			auto&       form = a_state.storage;
			const auto& request = a_state.request;
			FitTicks(form.takeTicks, request.storage.stored.size());
			FitTicks(form.storeTicks, request.storage.storable.size());
			RefreshView(a_state);

			// Before anything is drawn: the Escape that closes a dropdown inside is not Done's too, nor
			// one that clears the search (DrawTableControls). Not while a request is waited for.
			const bool escape = a_state.status == Status::kEditing && ImGui::IsKeyPressed(ImGuiKey_Escape, false) &&
			                    !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) && !StorageBrowser::IsSearching(form.view);

			ImGui::BeginDisabled(a_state.status != Status::kEditing);
			DrawStorageTabs(a_state);
			const bool inventory = form.inventoryTab;
			auto&      ticks = inventory ? form.storeTicks : form.takeTicks;
			DrawTableControls(a_state, form.view);
			RefreshView(a_state);
			const auto rows = TickedRows(ticks);
			DrawTickedCount(form.view, ticks);
			const auto doubleClicked = DrawTable(a_state, form.view, TabItems(a_state, inventory), ticks, inventory ? "storable" : "stored",
				Strings::Get(inventory ? Text::kNoStorableItems : Text::kNoStoredItems));
			if (!a_state.error.empty()) {
				DrawError(a_state.error);
			}

			const char* moveLabel = Strings::Get(inventory ? Text::kStore : Text::kTake);
			const char* doneLabel = Strings::Get(Text::kDone);
			BeginButtonRow({ moveLabel, doneLabel });
			ImGui::BeginDisabled(!(inventory ? request.onStore : request.onTake));
			const bool move = ReasonButton(moveLabel, ReasonIf(rows.empty(), kNeedPiece), inventory ? nullptr : Strings::Get(Text::kTakeTip));
			ImGui::EndDisabled();
			ImGui::SameLine();
			const bool done = Theme::Button(doneLabel) || escape;
			EndButtonRow();
			ImGui::EndDisabled();

			if (move || doubleClicked) {
				QueueMenuSound(kOkSound);
				auto asked = move ? rows : std::vector<std::size_t>{ *doubleClicked };  // a double-click's row alone, the ticks as they are
				if (inventory) {
					RequestMove(a_state, request.onStore, std::move(asked));
				} else {
					TakeOrAsk(a_state, std::move(asked));
				}
			}
			if (auto toTake = DrawTakeWornPopup(a_state); !toTake.empty()) {
				RequestMove(a_state, request.onTake, std::move(toTake));
			}
			if (done) {
				QueueMenuSound(kOkSound);
				a_state.error.clear();  // a move's: the Wardrobe page under it has nothing to say of it
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
	}

	// --- Wardrobe page --------------------------------------------------------

	bool DrawStorageButton(const State& a_state)
	{
		const auto& request = a_state.request;
		if (!request.offersStorage) {
			return false;
		}
		std::size_t stored = 0;  // the items: a row stands for those alike
		for (const auto& item : request.storage.stored) {
			stored += item.count;
		}
		ImGui::BeginDisabled(!request.onStorageList);
		Theme::SetNextButtonWidth(ImGui::GetContentRegionAvail().x);
		const bool clicked = Theme::Button(Strings::Format(Text::kManageStoredItems, stored).c_str());
		ImGui::EndDisabled();
		if (ImGui::IsItemHovered()) {
			Theme::Tooltip(Strings::Get(Text::kManageStoredItemsTip));
		}
		return clicked;
	}

	void OpenStoredItems(State& a_state)
	{
		auto onList = a_state.request.onStorageList;
		if (!onList) {
			return;
		}
		QueueMenuSound(kOkSound);
		ImGui::OpenPopup(kStoredItemsPopup);
		// On Stored Items with no filter; the search is kept while the window stays on the target.
		auto& form = a_state.storage;
		form.inventoryTab = false;
		StorageBrowser::ClearFilter(form.view);
		form.refresh = true;
		// The lists as the game has them now; the popup is greyed until they come (SetOutfits).
		a_state.status = Status::kSaving;
		a_state.error.clear();
		SKSE::GetTaskInterface()->AddTask([onList = std::move(onList)] { onList(); });
	}

	void DrawStoragePopups(State& a_state)
	{
		DrawStoredItemsPopup(a_state);
	}

	// --- A save's storing -----------------------------------------------------

	std::vector<std::size_t> StoringPieces(const State& a_state, int a_outfit, const std::vector<std::size_t>& a_pieces)
	{
		if (a_outfit < 0) {
			return a_pieces;
		}
		const auto& held = OutfitAt(a_state, a_outfit).pieces;
		const auto& request = a_state.request;
		auto        pieces = a_pieces;
		std::erase_if(pieces, [&](std::size_t a_piece) {
			const bool chosen = a_state.redesignate && std::ranges::find(*a_state.redesignate, request.pieces[a_piece].armor) != a_state.redesignate->end();
			return !chosen && std::ranges::find(held, a_piece) != held.end();
		});
		return pieces;
	}

	// Each piece stands for the item the Dress page ticked for it, else its own row's
	// (ChosenStorage; docs/wardrobe-storage.md §8.3).
	bool KeepsItems(const State& a_state, const std::vector<std::size_t>& a_pieces)
	{
		return std::ranges::any_of(a_pieces, [&a_state](std::size_t a_piece) {
			const auto& storage = ChosenStorage(a_state, a_piece);
			return storage.stores || (storage.item && storage.item->enchantment != 0);
		});
	}

	namespace
	{
		// The items the save puts into the storage, as its HUD message will count them: none of
		// those it gives an NPC who is no follower (GiftPieces).
		std::size_t StoredCount(const State& a_state, const std::vector<std::size_t>& a_pieces, bool a_dresses)
		{
			const bool npc = !a_state.request.actorIsPlayer;
			const auto gifts = a_dresses ? GiftPieces(a_state, a_pieces) : std::vector<std::size_t>{};
			return static_cast<std::size_t>(std::ranges::count_if(a_pieces, [&](std::size_t a_piece) {
				const auto& storage = ChosenStorage(a_state, a_piece);
				return storage.item && std::ranges::find(gifts, a_piece) == gifts.end() && StorageRules::GoesIntoStorage(*storage.item, storage.move, a_dresses, npc);
			}));
		}

		// A note line with the way to take items back on hover (keyboard focus too).
		void DrawStoreNoteLine(const std::string& a_text, const char* a_focusId)
		{
			ImGui::TextUnformatted(a_text.c_str());
			const bool hovered = ImGui::IsItemHovered();
			if (FocusStandIn(a_focusId) || hovered) {
				Theme::Tooltip(Strings::Get(Text::kItemsWillBeStoredTip));
			}
		}
	}

	void DrawStoreNote(const State& a_state, const std::vector<std::size_t>& a_pieces, bool a_dresses)
	{
		if (const auto count = StoredCount(a_state, a_pieces, a_dresses); count > 0) {
			DrawStoreNoteLine(Strings::Format(count == 1 ? Text::kItemsWillBeStoredOne : Text::kItemsWillBeStored, count), "##storeNote");
		}
	}

	void DrawGiveNote(const State& a_state, const std::vector<std::size_t>& a_pieces, bool a_dresses)
	{
		if (!a_dresses) {
			return;
		}
		// They stay the NPC's: a save keeps nothing of an NPC who is no follower in the Wardrobe
		// (docs/wardrobe-storage.md §4.1). A save that dresses puts the Dress page's ticks on
		// first, so the items those hand over (LeaveGifts) are given too.
		auto gifts = GiftPieces(a_state, a_pieces);
		for (const auto piece : LeaveGifts(a_state)) {
			if (std::ranges::find(gifts, piece) == gifts.end()) {
				gifts.push_back(piece);
			}
		}
		if (gifts.empty()) {
			return;
		}
		const auto&       name = a_state.request.actorName;
		const std::string count = std::to_string(gifts.size());
		ImGui::BeginGroup();
		RunLine(Text::kItemsWillBeGiven, { TextRun(count.c_str()), Theme::SubtitleRun{ .text = name.c_str(), .isName = true } });
		ImGui::EndGroup();
		const bool hovered = ImGui::IsItemHovered();
		if (FocusStandIn("##giveNote") || hovered) {
			Theme::Tooltip(Strings::Format(Text::kGiveItemsNotFollower, name).c_str());
		}
	}

	// --- The last save's stored items -------------------------------------------

	namespace
	{
		// The Retrieve popup's rows: the player's, then under headings the NPC's when there are any
		// (StoreLog::npcName), each a tick row as Manage Stored Items' are.
		void DrawRetrieveList(State& a_state)
		{
			using Group = CaptureWindow::PieceGroup;
			const auto& log = a_state.request.storeLog;
			auto&       ticks = a_state.storage.retrieveTicks;
			const bool  headings = !log.npcName.empty();
			const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;  // Theme::TickRow's
			const auto  rows = static_cast<float>(log.items.size() + (headings ? 2 : 0));
			PushListRowSpacing();
			if (Theme::BeginList("retrieve", FittedListHeight(rowHeight * (std::min)(rows, kRowsTall), rowHeight))) {
				const float columnX[] = { Theme::RowIconRoom() };
				for (std::size_t i = 0; i < log.items.size(); ++i) {
					const bool fromPlayer = log.items[i].fromPlayer;
					if (headings && (i == 0 || fromPlayer != log.items[i - 1].fromPlayer)) {
						const auto heading = fromPlayer ? std::string{ Strings::Get(Text::kRetrieveYourItems) } : Strings::Format(Text::kRetrieveNpcItems, log.npcName);
						Theme::ListHeading(heading.c_str(), GroupIcon(fromPlayer ? Group::kPlayer : Group::kCarried));
					}
					ImGui::PushID(static_cast<int>(i));
					bool on = ticks[i];
					if (DrawItemRow(log.items[i], on, columnX)) {
						ticks[i] = on;
						QueueMenuSound(kFocusSound);
					}
					ImGui::PopID();
				}
			}
			ImGui::PopStyleVar();
			Theme::EndList();
		}

		// Retrieve's popup: its help, the count of ticked rows, the rows, then Retrieve (greyed
		// with none ticked), which closes it and hands the rows to Request::onRetrieve, and Back.
		void DrawRetrievePopup(State& a_state)
		{
			SetPopupWidth();
			if (!BeginModal(kRetrievePopup)) {
				return;
			}
			const auto& request = a_state.request;
			auto&       ticks = a_state.storage.retrieveTicks;
			FitTicks(ticks, request.storeLog.items.size());
			Theme::PopupTitle(Strings::Get(Text::kRetrieveTitle));
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextUnformatted(Strings::Get(Text::kRetrieveHelp));
			ImGui::PopTextWrapPos();
			const auto rows = TickedRows(ticks);
			Theme::CountText(Strings::Format(Text::kStorageSelected, rows.size()).c_str());
			DrawRetrieveList(a_state);

			const char* retrieveLabel = Strings::Get(Text::kRetrieve);
			const char* backLabel = Strings::Get(Text::kBack);
			BeginButtonRow({ retrieveLabel, backLabel });
			const bool retrieve = ReasonButton(retrieveLabel, ReasonIf(rows.empty(), kNeedPiece));
			ImGui::SameLine();
			const bool back = Theme::Button(backLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
			EndButtonRow();
			if (retrieve || back) {
				QueueMenuSound(retrieve ? kOkSound : kCancelSound);
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
			if (retrieve) {
				RequestMove(a_state, request.onRetrieve, rows);
			}
		}

		// The popup that explains the storage once (OutfitList::explainStorage), then OK.
		void DrawStorageIntroPopup(State& a_state)
		{
			if (std::exchange(a_state.storage.openIntro, false)) {
				ImGui::OpenPopup(kStorageIntroPopup);
			}
			SetPopupWidth();
			if (!BeginModal(kStorageIntroPopup)) {
				return;
			}
			Theme::PopupTitle(Strings::Get(Text::kStorageIntroTitle));
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextUnformatted(Strings::Get(Text::kStorageIntroBody));
			if (Settings::PlayerEquipmentMode() == Settings::PlayerEquipment::kInventoryOnly) {
				ImGui::TextUnformatted(Strings::Get(Text::kStorageIntroInventoryOnly));
			}
			ImGui::PopTextWrapPos();
			const char* okLabel = Strings::Get(Text::kOk);
			BeginButtonRow({ okLabel });
			const bool ok = Theme::Button(okLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_Enter, false);
			EndButtonRow();
			if (ok) {
				QueueMenuSound(kOkSound);
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		// The line's fill, under where its text was drawn last, fading out kLightSeconds after it
		// lit (as a condition opened from the Applies text lights).
		void LightStoreLog(const StorageForm& a_form, ImVec2 a_top, float a_width)
		{
			const double lit = 1.0 - (ImGui::GetTime() - a_form.logLitAt) / kLightSeconds;
			if (a_form.logLitAt < 0.0 || lit <= 0.0 || a_form.logHeight <= 0.0f) {
				return;
			}
			ImVec4 fill = ImGui::GetStyleColorVec4(ImGuiCol_Header);  // a selected row's
			fill.w *= static_cast<float>(lit);
			const ImVec2 corner{ a_top.x, a_top.y + a_form.logOffset };
			ImGui::GetWindowDrawList()->AddRectFilled(corner, ImVec2(a_top.x + a_width, corner.y + a_form.logHeight), ImGui::GetColorU32(fill), ImGui::GetStyle().FrameRounding);
		}
	}

	void DrawStoreLog(State& a_state)
	{
		auto& form = a_state.storage;
		if (std::exchange(form.lightLog, false)) {
			form.logLitAt = ImGui::GetTime();
		}
		const auto& request = a_state.request;
		const auto& items = request.storeLog.items;
		const bool  page = a_state.page == Page::kCapture || a_state.page == Page::kSave || a_state.page == Page::kManage;
		if (page && request.offersStorage && !items.empty()) {
			std::size_t count = 0;  // the items: a row stands for those alike
			for (const auto& item : items) {
				count += item.count;
			}
			const ImVec2 top = ImGui::GetCursorScreenPos();
			LightStoreLog(form, top, ImGui::GetContentRegionAvail().x);
			ImGui::BeginDisabled(a_state.status != Status::kEditing);
			Theme::CountText(Strings::Format(count == 1 ? Text::kStoreLogOne : Text::kStoreLog, count).c_str(), false);
			const float textTop = ImGui::GetItemRectMin().y;
			const bool  hovered = ImGui::IsItemHovered();
			const bool  retrieve = Theme::InlineLink(Theme::LinkIcon::kDownload, Strings::Get(Text::kRetrieve)) && request.onRetrieve;
			ImGui::EndDisabled();
			form.logOffset = textTop - top.y;
			form.logHeight = ImGui::GetItemRectMax().y - textTop;
			if (hovered) {
				Theme::BeginTooltip();
				for (const auto& item : items) {
					Theme::IconText(item.piece.name.c_str(), { item.piece.icon, item.piece.iconColor });
				}
				ImGui::TextUnformatted(Strings::Get(Text::kStoreLogTip));
				Theme::EndTooltip();
			}
			if (retrieve) {
				QueueMenuSound(kOkSound);
				// The player's ticked, the NPC's not: they are theirs to get back at a release.
				form.retrieveTicks.assign(items.size(), false);
				for (std::size_t i = 0; i < items.size(); ++i) {
					form.retrieveTicks[i] = items[i].fromPlayer;
				}
				ImGui::OpenPopup(kRetrievePopup);
			}
		} else if (page && request.offersStorage && !request.storeLog.kept.empty()) {
			// The items the plain limit kept, in the log's place (§3): the HUD is hidden under the window.
			const ImVec2 top = ImGui::GetCursorScreenPos();
			LightStoreLog(form, top, ImGui::GetContentRegionAvail().x);
			ImGui::BeginDisabled(a_state.status != Status::kEditing);
			const auto kept = request.storeLog.keptCount;
			Theme::CountText(Strings::Format(kept == 1 ? Text::kKeptLogOne : Text::kKeptLog, kept).c_str(), false);
			const bool hovered = ImGui::IsItemHovered();
			ImGui::EndDisabled();
			form.logOffset = ImGui::GetItemRectMin().y - top.y;
			form.logHeight = ImGui::GetItemRectSize().y;
			if (hovered) {
				Theme::BeginTooltip();
				for (const auto& name : request.storeLog.kept) {
					ImGui::TextUnformatted(name.c_str());
				}
				// One item reads as the Your Inventory row it would be.
				ImGui::TextUnformatted(Strings::Get(kept == 1 ? Text::kPlainInWardrobe : Text::kKeptLogTip));
				Theme::EndTooltip();
			}
		}
		DrawRetrievePopup(a_state);
		DrawStorageIntroPopup(a_state);
	}

	// --- Designated items -----------------------------------------------------

	namespace
	{
		// The index of the item `a_outfit` designates for armor `a_armor` in its `designated`;
		// nullopt for none.
		std::optional<std::size_t> DesignatedIndex(const CaptureWindow::ExistingOutfit& a_outfit, std::uint32_t a_armor)
		{
			const auto& designated = a_outfit.designated;
			const auto  found = std::ranges::find(designated, a_armor, [](const CaptureWindow::DesignatedItem& a_item) { return a_item.item.item; });
			return found != designated.end() ? std::optional{ static_cast<std::size_t>(found - designated.begin()) } : std::nullopt;
		}

		// The rows of the popup: of `a_pieces`, those whose item changes what outfit `a_outfit` has
		// for them (ItemChangeOf). Current is chosen at first for an item only the user's act puts
		// there, Original for one that may be no more than the designated item's substitute.
		std::vector<DesignationRow> DesignationConflicts(const State& a_state, int a_outfit, const std::vector<std::size_t>& a_pieces)
		{
			std::vector<DesignationRow> rows;
			const auto&                 outfit = OutfitAt(a_state, a_outfit);
			for (const auto index : a_pieces) {
				const auto change = ItemChangeOf(a_state, outfit, index);
				if (change != StorageRules::ItemChange::kNone) {
					rows.push_back({ .piece = index,
						.designated = DesignatedIndex(outfit, a_state.request.pieces[index].armor),
						.current = change == StorageRules::ItemChange::kPlayerChosen });
				}
			}
			return rows;
		}

		// The Original line's item: the outfit's designated one, else the armor with no marks, as
		// the outfit names no item for the piece.
		CaptureWindow::Piece OriginalPiece(const State& a_state, const CaptureWindow::ExistingOutfit& a_outfit, const DesignationRow& a_row)
		{
			if (a_row.designated) {
				return a_outfit.designated[*a_row.designated].piece;
			}
			const auto& piece = a_state.request.pieces[a_row.piece];
			return { .name = piece.name, .icon = piece.icon, .iconColor = piece.iconColor };
		}

		// The Current line's item: the piece's icon with the name and marks of the item the Dress
		// page ticked for it (ChosenItem), else its own; what DrawDesignationChoice reads.
		CaptureWindow::Piece CurrentPiece(const State& a_state, std::size_t a_piece)
		{
			const auto& piece = a_state.request.pieces[a_piece];
			const auto* item = ChosenItem(a_state, a_piece);
			return { .name = item ? item->name : piece.name,
				.icon = piece.icon,
				.iconColor = piece.iconColor,
				.enchantment = item ? item->enchantment : piece.enchantment,
				.playerEnchanted = item ? item->item.enchantment != 0 : piece.playerEnchanted,  // as ItemMarksOf
				.temper = item ? item->temper : piece.temper };
		}

		// A row's Original or Current line: a tick row with the item's icon, the choice's label
		// with the item's marks after it, then its name; the chosen one in the green of what is
		// met. Returns true when it was chosen now.
		bool DrawDesignationChoice(const CaptureWindow::Piece& a_piece, Text a_label, bool a_chosen, std::span<const float> a_columnX)
		{
			const char* cells[] = { Strings::Get(a_label), a_piece.name.c_str() };
			const auto  marks = PieceMarksOf(a_piece);
			bool        on = a_chosen;
			if (a_chosen) {
				ImGui::PushStyleColor(ImGuiCol_Text, Theme::PositiveColor());
			}
			const bool toggled = Theme::TickRow(cells, a_columnX, &on, { a_piece.icon, a_piece.iconColor }, marks.Shown());
			if (a_chosen) {
				ImGui::PopStyleColor();
			}
			if (const auto* hint = HoveredMarkText(marks)) {
				Theme::Tooltip(hint->c_str());
			} else {
				ShowClippedTip();
			}
			return toggled && on;  // the chosen line stays chosen
		}

		// The rows, three lines each: the piece's name as a heading, then Original (what the outfit
		// has for it, OriginalPiece) and Current (the item saved now), one of them chosen.
		void DrawDesignationRows(State& a_state, const CaptureWindow::ExistingOutfit& a_outfit)
		{
			const auto& request = a_state.request;
			const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;  // Theme::TickRow's
			const float rowsHeight = static_cast<float>(a_state.designationRows.size()) * (Theme::ListHeadingHeight() + ImGui::GetStyle().ItemSpacing.y + 2.0f * rowHeight);
			PushListRowSpacing();
			if (Theme::BeginList("designations", FittedListHeight((std::min)(rowsHeight, rowHeight * kRowsTall), rowHeight))) {
				// The label column holds the longer label, then room for both marks (0.8 of the font
				// square and 6px each, as TickRow lays them out) and a gap.
				const float labelWidth = (std::max)(ImGui::CalcTextSize(Strings::Get(Text::kOriginalItem)).x, ImGui::CalcTextSize(Strings::Get(Text::kCurrentItem)).x);
				const float marksRoom = 2.0f * (ImGui::GetFontSize() * 0.8f + 6.0f * Theme::Scale());
				const float columnX[] = { Theme::RowIconRoom(), Theme::RowIconRoom() + labelWidth + marksRoom + ImGui::GetStyle().ItemSpacing.x };
				for (std::size_t i = 0; i < a_state.designationRows.size(); ++i) {
					auto& row = a_state.designationRows[i];
					if (row.piece >= request.pieces.size() || (row.designated && *row.designated >= a_outfit.designated.size())) {
						continue;  // the lists changed under the popup
					}
					const auto original = OriginalPiece(a_state, a_outfit, row);
					const auto current = CurrentPiece(a_state, row.piece);
					ImGui::PushID(static_cast<int>(i));
					Theme::ListHeading(request.pieces[row.piece].name.c_str(), Theme::HeadingIcon::kNone);
					if (DrawDesignationChoice(original, Text::kOriginalItem, !row.current, columnX)) {
						row.current = false;
						QueueMenuSound(kFocusSound);
					}
					if (DrawDesignationChoice(current, Text::kCurrentItem, row.current, columnX)) {
						row.current = true;
						QueueMenuSound(kFocusSound);
					}
					ImGui::PopID();
				}
			}
			ImGui::PopStyleVar();
			Theme::EndList();
		}

		// The notes of the `Update X?` popup for an update that skips it (HeldSave::itemsOnly): the
		// items of the rows on Current go into the storage, the ticks' gifts to the NPC.
		void DrawItemsOnlyNotes(const State& a_state)
		{
			std::vector<std::size_t> stored;
			for (const auto& row : a_state.designationRows) {
				if (row.current && row.piece < a_state.request.pieces.size()) {
					stored.push_back(row.piece);
				}
			}
			DrawStoreNote(a_state, stored, true);
			DrawGiveNote(a_state, {}, true);  // every tick that hands an item over
		}
	}

	StorageRules::ItemChange ItemChangeOf(const State& a_state, const CaptureWindow::ExistingOutfit& a_outfit, std::size_t a_piece)
	{
		const auto& item = ChosenStorage(a_state, a_piece).item;
		if (!item || !std::ranges::binary_search(a_outfit.pieces, a_piece)) {
			return StorageRules::ItemChange::kNone;
		}
		const auto designated = DesignatedIndex(a_outfit, a_state.request.pieces[a_piece].armor);
		return StorageRules::ChangeOf(*item, designated ? &a_outfit.designated[*designated].item : nullptr);
	}

	bool AsksDesignations(State& a_state, int a_outfit, const std::vector<std::size_t>& a_pieces, HeldSave a_then)
	{
		if (a_state.redesignate || a_outfit < 0) {
			return false;
		}
		auto rows = DesignationConflicts(a_state, a_outfit, a_pieces);
		if (rows.empty()) {
			return false;
		}
		a_state.designationRows = std::move(rows);
		a_state.heldSave = a_then;
		ImGui::OpenPopup(kDesignationPopup);
		return true;
	}

	std::optional<HeldSave> DrawDesignationPopup(State& a_state)
	{
		SetPopupWidth();
		if (!BeginModal(kDesignationPopup)) {
			return std::nullopt;
		}
		// The outfit the held save updates: the Dress page's worn one, or the Update tab's.
		const int outfit = a_state.heldSave && a_state.heldSave->updateWorn ? WornOutfitIndex(a_state) : a_state.chosenOutfit;
		if (!a_state.heldSave || outfit < 0) {
			a_state.heldSave.reset();
			a_state.designationRows.clear();
			ImGui::CloseCurrentPopup();  // the outfit left the library under the popup
			ImGui::EndPopup();
			return std::nullopt;
		}
		Theme::PopupTitle(Strings::Get(Text::kDesignationTitle));
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextUnformatted(Strings::Get(Text::kDesignationBody));
		ImGui::PopTextWrapPos();
		DrawDesignationRows(a_state, OutfitAt(a_state, outfit));
		if (a_state.heldSave->itemsOnly) {
			DrawItemsOnlyNotes(a_state);
		}

		const char* updateLabel = Strings::Get(Text::kUpdate);
		const char* backLabel = Strings::Get(Text::kBack);
		BeginButtonRow({ updateLabel, backLabel });
		const bool update = Theme::Button(updateLabel);
		ImGui::SameLine();
		const bool back = Theme::Button(backLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		std::optional<HeldSave> then;
		if (update) {
			QueueMenuSound(kOkSound);
			std::vector<std::uint32_t> redesignate;
			for (const auto& row : a_state.designationRows) {
				if (row.current && row.piece < a_state.request.pieces.size()) {
					redesignate.push_back(a_state.request.pieces[row.piece].armor);
				}
			}
			a_state.redesignate = std::move(redesignate);
			a_state.designationRows.clear();
			then = std::exchange(a_state.heldSave, std::nullopt);
			ImGui::CloseCurrentPopup();
		} else if (back) {
			QueueMenuSound(kCancelSound);
			a_state.heldSave.reset();
			a_state.designationRows.clear();
			a_state.removeMissing = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return then;
	}
}
