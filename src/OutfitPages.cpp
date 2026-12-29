// SPDX-License-Identifier: GPL-3.0-or-later
//
// The capture window's outfit pages (see CaptureWindow.cpp for the window and the
// Inventory and Save pages, SituationPage.cpp for the Situations page, CaptureWindowInternal.h
// for the state they share).
//
// FILE MAP
//   Outfit browser - Search (and Filter, hidden by kShowFilter), above an outfit page's
//                  list in its column, in the small font (OutfitBrowser.cpp narrows and
//                  orders it), how many outfits match under it; each page has its own; Escape
//                  first clears the search
//   Outfit list drops - an outfit, the Wardrobe page's multiple selection or a category's
//                  heading dragged within an outfit list
//                  (docs/outfit-categories.md §5): where it goes, the insert line or the lit
//                  category, the scroll at the list's edges, the write (onOutfitPlace,
//                  onFolderPlace)
//   Outfit lists - the library outfit list under its grip (Custom), icon and Name column labels,
//                  which sort it (a second click reverses Icon and Name), its count line below it,
//                  the selected outfit's name (or a hint while none is) and its piece list, and an
//                  outfit read only in the Wardrobe page's order, which the outfit pages and the
//                  Situations page share (there each row also drags a copy of its outfit);
//                  on the Load page and the Save page's Update tab the selected outfit is on
//                  the preview, and a second click on it, or Back, shows the ticks again
//   Load page    - library outfits under Outfit List and the selected one's details; from the
//                  Dress page Stored Items over them too, and Add lists the selection there
//                  under a heading of its own, ticking none, and returns (greyed while none of
//                  its items is loaded); opened from the Edit page, Load adds them to that page's
//                  ticks and lists them there, Stored Items too; opened by Add from Chest..., it
//                  lists the chests instead
//                  (ChestPages.cpp); opened from the chest editor, Add puts the selection's
//                  items in the chest
//   the Wardrobe page - the tab beside the Dress page (docs/wardrobe-edit.md §2): library
//                  outfits, Add Category... on the list's count line (New category), a base and
//                  a layer selectable together (ClickManaged), several outfits by Ctrl or Shift +
//                  click (a multiple selection, docs/memo-outfit-multi-select.md: the right column
//                  then counts them and shows no outfit but their Category field, whose choice
//                  moves them as a drop of them on that category, and Remove, which names them
//                  and who has each (Remove outfits?) and hands them to onManageRemove together;
//                  a drag of one of their rows carries them all), and the one clicked last's icon and name and its pieces under Items for #{Name}, ticked
//                  as the row Wear Now uses (TickRow) leaves them; the outfit as ticked on the
//                  preview, a layer over the selected base; while that row holds the outfit the
//                  ticks are saved on it shortly after the last one, and as another outfit is selected or the page
//                  is left (onSituationsSave), else they are Wear Now's choice, dropped with the
//                  selection; Duplicate hands the outfit as stored to onManageDuplicate, Edit...
//                  opens the Edit page (greyed for an outfit with no item loaded), Remove names
//                  who has the outfit (Remove outfit?) and hands it to onManageRemove; Wear Now (on
//                  a group Apply to #{Name}) gives the outfit, and the one paired with it, the
//                  row in effect: the situation
//                  outfit they wear, when they agree in Apply outfit? (Yes), else the one they wear
//                  it for or the Default (Apply outfit? first when it replaces a Default), through
//                  onManageApply (the popup's body is shared with the Save page's Create and Wear,
//                  ApplySubject), in the page's button row with Manage Stored Items under the
//                  outfit list; Escape closes the window
//   Edit page    - the outfit itself (docs/wardrobe-edit.md §3), a session from Edit... to Done
//                  (onEditBegin, onEditDone): its icon and name, its items
//                  as the Dress page's item rows with the page's own ticks and item choice, its
//                  own heading first, Add from Wardrobe..., the line of the items not loaded
//                  ending in Clean Up (Missing items: Remove / Cancel), the layer flags and Live
//                  Preview; each edit written shortly after the last one (onEditSave); Done hands
//                  the items chosen over, Revert Changes (Revert changes?, onEditRevert) at its
//                  line's right end
#include "PCH.h"

#include "CaptureWindowInternal.h"

#include "OutfitBrowser.h"
#include "Settings.h"
#include "sarrai/Theme.h"

#include <imgui.h>
#include <imgui_internal.h>  // BeginDragDropTargetCustom, ImRect

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace CaptureWindow::Internal
{
	// --- Outfit browser -------------------------------------------------------

	struct BrowserInput
	{
		bool changed = false;      // the search, a filter tick or the sort changed: refresh the list
		bool escapeTaken = false;  // Escape cleared the search, so it is not also Back
	};

	// Top of the browser: an underlined field with a magnifying glass, its rule
	// in the accent while text is typed. Escape with text typed clears it, the
	// field active or not (EscapeClearsAll does it while active); with none
	// typed it is Back.
	void DrawSearchField(OutfitBrowser::State& a_browser, BrowserInput& a_input)
	{
		a_input.escapeTaken = OutfitBrowser::IsSearching(a_browser) && ImGui::IsKeyPressed(ImGuiKey_Escape, false) &&
		                      !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);

		const Theme::FieldStyle style{ .look = OutfitBrowser::IsSearching(a_browser) ? Theme::FieldLook::kHighlighted : Theme::FieldLook::kNormal,
			.shape = Theme::FieldShape::kUnderlined,
			.icon = Theme::FieldIcon::kSearch };
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::SetNextItemAllowOverlap();  // the clear button sits on its right end
		a_input.changed |= Theme::InputText("##search", a_browser.search.data(), a_browser.search.size(), ImGuiInputTextFlags_EscapeClearsAll,
			Strings::Get(Text::kSearchOutfits), style);
		bool clear = a_input.escapeTaken;
		if (OutfitBrowser::IsSearching(a_browser)) {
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
			OutfitBrowser::ClearSearch(a_browser);
			a_input.changed = true;
		}
	}

	// The Filter dropdown's rows under a grey heading per group, lined up with
	// the rows' text.
	void DrawFilterRows(OutfitBrowser::State& a_browser, BrowserInput& a_input)
	{
		const auto& style = ImGui::GetStyle();
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.ItemSpacing.x, 0.0f));  // rows carry their own gap
		for (std::size_t i = 0; i < a_browser.filter.size(); ++i) {
			const auto& row = a_browser.filter[i];
			if (i == 0 || row.group != a_browser.filter[i - 1].group) {
				if (i > 0) {
					ImGui::Dummy(ImVec2(0.0f, style.ItemInnerSpacing.y));
				}
				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + style.FramePadding.x);
				ImGui::TextDisabled("%s", row.group.c_str());
			}
			ImGui::PushID(static_cast<int>(i));
			a_input.changed |= DrawCategoryRow(row.label.c_str(), a_browser.filterTicked[i]);
			ImGui::PopID();
		}
		ImGui::PopStyleVar();
	}

	// Under the search: an underlined multi-select dropdown with a funnel, its rule in the accent
	// while a row is ticked, with a clear button inside it right before the arrow then, as the
	// search has. With nothing ticked it shows a greyed hint.
	void DrawFilterField(OutfitBrowser::State& a_browser, BrowserInput& a_input)
	{
		const bool              filtering = OutfitBrowser::IsFiltering(a_browser);
		const Theme::FieldStyle style{ .look = filtering ? Theme::FieldLook::kHighlighted : Theme::FieldLook::kNormal,
			.shape = Theme::FieldShape::kUnderlined,
			.icon = Theme::FieldIcon::kFilter,
			.previewIsHint = !filtering,
			.clearable = filtering };
		ImGui::SetNextItemWidth(-FLT_MIN);
		const std::string preview = filtering ? OutfitBrowser::FilterPreview(a_browser) : "Filter by category";
		const bool        open = Theme::BeginCombo("##filter", ImGuiComboFlags_HeightLargest, style);
		if (open) {
			DrawFilterRows(a_browser, a_input);
		}
		if (Theme::EndCombo(open, preview.c_str(), style)) {
			QueueMenuSound(kFocusSound);
			OutfitBrowser::ClearFilter(a_browser);
			a_input.changed = true;
		}
	}

	// Search over Filter (while kShowFilter), in the small font, with no labels, at the top
	// of the outfit list's column, then how many outfits they leave (DrawSearchFound); refreshes
	// the list only when one of them changed.
	BrowserControls DrawBrowserControls(const State& a_state, OutfitBrowser::State& a_browser, bool a_underLabel)
	{
		constexpr float kGapBelowRow = 4.0f;  // pixels at 1080p, under the row on top of the item spacing

		if (!a_underLabel) {
			Theme::SectionGap();  // the heading leaves its last gap to the page's first field (Theme::HeadingText)
		}
		BrowserInput input;
		ImGui::PushID("browser");
		Theme::PushSmallFont();
		DrawSearchField(a_browser, input);
		if (kShowFilter) {
			DrawFilterField(a_browser, input);
		}
		Theme::PopSmallFont();
		ImGui::PopID();
		if (input.changed) {
			OutfitBrowser::Refresh(a_browser, a_state.request);
		}
		DrawSearchFound(OutfitBrowser::IsSearching(a_browser) || OutfitBrowser::IsFiltering(a_browser), a_browser.visible.size());
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + kGapBelowRow * Theme::Scale());
		return { input.escapeTaken };
	}

	void DrawSearchFound(bool a_searching, std::size_t a_found)
	{
		if (!a_searching) {
			return;
		}
		Theme::PushSmallFont();
		const auto text = Strings::Format(Text::kSearchFound, a_found);
		if (a_found == 0) {
			ImGui::TextDisabled("%s", text.c_str());
		} else {
			// The green of a condition met (the Situations page's): the entries meet the search.
			ImGui::PushStyleColor(ImGuiCol_Text, Theme::PositiveColor());
			ImGui::TextUnformatted(text.c_str());
			ImGui::PopStyleColor();
		}
		Theme::PopSmallFont();
	}

	// --- Outfit list drops (docs/outfit-categories.md §5) ----------------------

	// A drop in an outfit list, handed over once the list is drawn (RequestListDrop).
	struct ListDrop
	{
		std::vector<std::uint32_t> outfits;     // the outfits dropped (CarriedOutfits); none for a heading
		std::uint32_t              folder = 0;  // the heading dropped, or the category the outfits go into (0 for none)
		std::uint32_t              anchor = 0;  // the outfit or the category it goes next to; 0 for last
		bool                       after = false;
	};

	// The outfit a drag from an outfit list carries, which a drop inside it moves: never Nothing,
	// nor one dragged from a situation, which the Situations page takes off its row; nullptr for
	// none.
	const OutfitPayload* DraggedListOutfit()
	{
		const auto* dragged = DraggedOutfit();
		return dragged && dragged->from < 0 && dragged->outfit != OutfitRows::kNothing ? dragged : nullptr;
	}

	// The outfits the drag `a_dragged` from an outfit list carries (library ids): the Wardrobe
	// page's multiple selection for one that stands for it (docs/memo-outfit-multi-select.md §4),
	// else its own outfit.
	// Contract: a copy, as a delivered payload is cleared before it is used (AcceptListDrop).
	std::vector<std::uint32_t> CarriedOutfits(const State& a_state, const OutfitPayload& a_dragged)
	{
		return a_dragged.selection ? a_state.manage.multi : std::vector{ a_dragged.outfit };
	}

	// The category heading the drag on now carries; nullptr for none.
	const FolderPayload* DraggedFolder()
	{
		const auto* payload = ImGui::GetDragDropPayload();
		return payload && payload->IsDataType(kFolderPayload) ? static_cast<const FolderPayload*>(payload->Data) : nullptr;
	}

	// The category whose heading outfit `a_outfit` is listed under: 0 for Uncategorized.
	std::uint32_t ListedFolderOf(const State& a_state, std::uint32_t a_outfit)
	{
		const auto& request = a_state.request;
		const auto  outfit = std::ranges::find(request.existingOutfits, a_outfit, &CaptureWindow::ExistingOutfit::id);
		if (outfit == request.existingOutfits.end()) {
			return 0;
		}
		const bool listed = std::ranges::find(request.folders, outfit->folder, &CaptureWindow::FolderInfo::id) != request.folders.end();
		return listed ? outfit->folder : 0;
	}

	// The current list's band from screen Y `a_top` to `a_bottom`, across it.
	ImRect ListBand(float a_top, float a_bottom)
	{
		const float left = ImGui::GetWindowPos().x;
		return ImRect(ImVec2(left, a_top), ImVec2(left + ImGui::GetWindowWidth(), a_bottom));
	}

	// Opens a drop target `a_id` (in the current ID scope) over `a_band` and accepts the drag of
	// payload type `a_type` (a T) there, then ends it. Returns whether the drag is taken there now;
	// `a_delivered` holds a copy of the payload once it is dropped.
	// Contract: EndDragDropTarget clears a delivered payload (ImGui::ClearDragDrop zeroes its
	// buffer), so it is copied before that and never read through DraggedListOutfit or DraggedFolder after.
	template <class T>
	bool AcceptListDrop(const char* a_id, const char* a_type, const ImRect& a_band, std::optional<T>& a_delivered)
	{
		a_delivered.reset();
		if (!ImGui::BeginDragDropTargetCustom(a_band, ImGui::GetID(a_id))) {
			return false;
		}
		const auto* payload = ImGui::AcceptDragDropPayload(a_type, ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect);
		if (payload && payload->IsDelivery()) {
			a_delivered = *static_cast<const T*>(payload->Data);
		}
		ImGui::EndDragDropTarget();
		return payload != nullptr;
	}

	// Under Custom, the outfits a drag from the list carries (CarriedOutfits) over row `a_shown` of
	// `visible`, from screen Y `a_top` to `a_bottom`: its upper half puts them right before the
	// row, its lower half where PlaceAt says, the insert line showing where; nothing where they
	// stand already. The place is worked out for the row under the mouse alone.
	void AcceptRowDrop(const State& a_state, const OutfitBrowser::State& a_browser, std::size_t a_shown, float a_top, float a_bottom,
		std::optional<ListDrop>& a_drop)
	{
		const auto* dragged = DraggedListOutfit();
		const float mouseY = ImGui::GetMousePos().y;
		if (!dragged || mouseY < a_top || mouseY >= a_bottom) {
			return;
		}
		auto carried = CarriedOutfits(a_state, *dragged);
		if (carried.empty()) {
			return;
		}
		const bool                   below = mouseY >= (a_top + a_bottom) * 0.5f;
		const auto                   place = OutfitBrowser::PlaceAt(a_browser, a_state.request, a_shown, below, carried);
		std::optional<OutfitPayload> delivered;
		if (!place || !AcceptListDrop("rowDrop", kOutfitPayload, ListBand(a_top, a_bottom), delivered)) {
			return;
		}
		DrawInsertLine(below ? a_bottom : a_top);
		if (delivered) {
			a_drop = ListDrop{ .outfits = std::move(carried), .folder = place->folder, .anchor = place->anchor, .after = place->after };
		}
	}

	// A drag over the block of category `a_folder` (0 for Uncategorized): its heading from screen Y
	// `a_top` to `a_headingBottom`, then its rows shown to `a_bottom`. The outfits a drag from the
	// list carries (CarriedOutfits) go into the category, those not in it already last, dropped on
	// the heading under Custom (the heading lit) or anywhere on the block under Icon or Name (the
	// block lit); nothing where every one is in it already. A heading goes right before
	// this one over its heading's upper half, else right after it, but always before
	// Uncategorized, the insert line showing where.
	void AcceptFolderDrop(const State& a_state, const OutfitBrowser::State& a_browser, std::uint32_t a_folder, float a_top, float a_headingBottom, float a_bottom,
		std::optional<ListDrop>& a_drop)
	{
		if (const auto* dragged = DraggedListOutfit()) {
			const auto  band = ListBand(a_top, a_browser.sort == OutfitBrowser::SortKey::kCustom ? a_headingBottom : a_bottom);
			const float mouseY = ImGui::GetMousePos().y;
			if (mouseY < band.Min.y || mouseY >= band.Max.y) {
				return;  // the outfits carried are read for the block under the mouse alone
			}
			auto carried = CarriedOutfits(a_state, *dragged);
			if (std::ranges::all_of(carried, [&](std::uint32_t a_outfit) { return ListedFolderOf(a_state, a_outfit) == a_folder; })) {
				return;
			}
			std::optional<OutfitPayload> delivered;
			if (AcceptListDrop("folderDrop", kOutfitPayload, band, delivered)) {
				DrawDropFrame(band.Min, band.Max);
				if (delivered) {
					a_drop = ListDrop{ .outfits = std::move(carried), .folder = a_folder };
				}
			}
		} else if (const auto* heading = DraggedFolder(); heading && heading->folder != a_folder) {
			const bool                   after = a_folder != 0 && ImGui::GetMousePos().y >= (a_top + a_headingBottom) * 0.5f;
			std::optional<FolderPayload> delivered;
			if (AcceptListDrop("folderDrop", kFolderPayload, ListBand(a_top, a_bottom), delivered)) {
				DrawInsertLine(after ? a_bottom : a_top);
				if (delivered) {
					a_drop = ListDrop{ .folder = delivered->folder, .anchor = a_folder, .after = after };  // before Uncategorized: last
				}
			}
		}
	}

	// While an outfit or a heading from the list is dragged within a row's height of the list's
	// top or bottom edge, the list scrolls that way.
	// Contract: inside the list (Theme::BeginList).
	void ScrollWhileDragging()
	{
		constexpr float kRowsPerSecond = 10.0f;

		if (!DraggedListOutfit() && !DraggedFolder()) {
			return;
		}
		const ImVec2 pos = ImGui::GetWindowPos();
		const ImVec2 size = ImGui::GetWindowSize();
		const ImVec2 mouse = ImGui::GetMousePos();
		const float  band = Theme::OutfitRowHeight();
		if (mouse.x < pos.x || mouse.x > pos.x + size.x || mouse.y < pos.y || mouse.y > pos.y + size.y) {
			return;
		}
		float direction = 0.0f;
		if (mouse.y < pos.y + band) {
			direction = -1.0f;
		} else if (mouse.y > pos.y + size.y - band) {
			direction = 1.0f;
		}
		if (direction != 0.0f) {
			ImGui::SetScrollY(ImGui::GetScrollY() + direction * kRowsPerSecond * band * ImGui::GetIO().DeltaTime);
		}
	}

	// Hands a drop in an outfit list to onOutfitPlace or onFolderPlace, and so the choice of the
	// multiple selection's Category field, a drop of its outfits on that category; the lists take
	// no drop until the handler ends with SetOutfits or SetError. Quiet (State::quietSave), as a
	// save made as the page is edited: the page does not grey.
	// Contract: the handlers write outfits.json first and change nothing on a refused or failed
	// write (CLAUDE.md §2.1).
	void RequestListDrop(State& a_state, const ListDrop& a_drop)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.quietSave = true;
		if (!a_drop.outfits.empty()) {
			SKSE::GetTaskInterface()->AddTask([onPlace = a_state.request.onOutfitPlace, a_drop] { onPlace(a_drop.outfits, a_drop.folder, a_drop.anchor, a_drop.after); });
		} else {
			SKSE::GetTaskInterface()->AddTask([onPlace = a_state.request.onFolderPlace, a_drop] { onPlace(a_drop.folder, a_drop.anchor, a_drop.after); });
		}
	}

	// --- Outfit lists ---------------------------------------------------------

	// Height of the outfit list with every library outfit in view, and `a_extraRows` rows more,
	// with every category's heading and Uncategorized's while there is any category, capped as
	// ListHeight caps it with the count line below it kept in view too, so narrowing the list or
	// closing a heading does not move the buttons.
	// Contract: called with the list's row spacing pushed.
	float OutfitListHeight(const State& a_state, std::size_t a_extraRows)
	{
		Theme::PushSmallFont();
		const float countLine = ImGui::GetTextLineHeightWithSpacing();
		Theme::PopSmallFont();
		const auto& folders = a_state.request.folders;
		const float rowHeight = Theme::OutfitRowHeight();
		const float headings = folders.empty() ? 0.0f : static_cast<float>(folders.size() + 1) * Theme::SituationHeadingHeight();
		const float rows = static_cast<float>(a_state.request.existingOutfits.size() + a_extraRows) * rowHeight + headings;
		return FittedListHeight((std::max)(rows, rowHeight), rowHeight, countLine);
	}

	// Whether the outfit lists' rows and headings move by drag (docs/outfit-categories.md §5): the
	// window has the handlers.
	bool MovesOutfits(const State& a_state)
	{
		return a_state.request.onOutfitPlace && a_state.request.onFolderPlace;
	}

	// The heading of a category's run of the list (OutfitBrowser::Section): its icon and name, or
	// Uncategorized's name alone, in the subheading colour (Theme::SubheadingColor), then the
	// count of its outfits the list shows (`a_count`, those the search finds while it narrows the
	// list); with none, no count and the name at half its opacity, its chevron and rule too, as a
	// situation's heading wearing nothing; Edit at its right end with `a_editFolder`, but on
	// Uncategorized. A click elsewhere on it opens or closes it, but while the search narrows the
	// list (Toggle). With `a_movable` a category's heading drags from anywhere on it, a copy of it
	// in the name's colour following the mouse. Returns whether it is open.
	bool DrawFolderHeading(State& a_state, OutfitBrowser::State& a_browser, std::uint32_t a_folder, std::size_t a_count, std::uint32_t* a_editFolder, bool a_movable)
	{
		constexpr float kEmptyAlpha = 0.5f;  // of the subheading colour's opacity, an empty category's

		const bool  empty = a_count == 0;
		const auto& folders = a_state.request.folders;
		const auto  found = std::ranges::find(folders, a_folder, &CaptureWindow::FolderInfo::id);
		const bool  uncategorized = found == folders.end();
		const bool  open = OutfitBrowser::IsOpen(a_browser, a_folder);
		const char* name = uncategorized ? Strings::Get(Text::kUncategorized) : found->name.c_str();
		const bool  grip = a_movable && !uncategorized;
		unsigned    nameColor = Theme::SubheadingColor();
		if (empty) {
			nameColor = (nameColor & ~IM_COL32_A_MASK) | (static_cast<unsigned>(std::lround((nameColor >> IM_COL32_A_SHIFT) * kEmptyAlpha)) << IM_COL32_A_SHIFT);
		}
		ImGui::PushID(static_cast<int>(a_folder));
		const auto click = Theme::SituationHeading(name,
			{ .count = empty ? -1 : static_cast<int>(a_count),
				.open = open,
				.dim = empty,
				.icon = Theme::HeadingIcon::kNone,
				.iconKey = uncategorized ? std::string_view{} : std::string_view{ found->icon },
				.edit = a_editFolder && !uncategorized,
				.grip = grip,
				.nameColor = nameColor,
				.faint = empty ? kEmptyAlpha : 1.0f });
		// Contract: SituationHeading left the part held as the last item (its `grip`).
		if (grip && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
			const FolderPayload payload{ .folder = a_folder };
			ImGui::SetDragDropPayload(kFolderPayload, &payload, sizeof(payload));
			Theme::SituationDragGhost(name, nameColor);
			ImGui::EndDragDropSource();
		}
		ImGui::PopID();
		if (click == Theme::HeadingClick::kEdit && a_editFolder) {
			*a_editFolder = a_folder;
		} else if ((click == Theme::HeadingClick::kSelect || click == Theme::HeadingClick::kFold) && OutfitBrowser::Toggle(a_browser, a_folder)) {
			QueueMenuSound(kFocusSound);
			RememberCollapsed(a_state);
		}
		return open;
	}

	void RememberCollapsed(const State& a_state)
	{
		Settings::SetCollapsedCategories(Settings::OutfitList::kWardrobe, a_state.manageBrowser.collapsed);
		Settings::SetCollapsedCategories(Settings::OutfitList::kSituations, a_state.situationBrowser.collapsed);
		Settings::SetCollapsedCategories(Settings::OutfitList::kLoad, a_state.loadBrowser.collapsed);
		Settings::SetCollapsedCategories(Settings::OutfitList::kUpdate, a_state.updateBrowser.collapsed);
	}

	// How many of an outfit's items the player has while dressing from their inventory only.
	enum class Carried
	{
		kNotShown,  // they dress otherwise, or nothing would go on
		kAll,
		kSome,
		kNone,
	};

	// How many of the items `a_outfit` puts on, less `a_excluded` (none for nullptr) as dressing
	// leaves them off, the player has (FadesNotCarried).
	Carried CarriedOf(const State& a_state, const CaptureWindow::ExistingOutfit& a_outfit, const std::vector<std::uint32_t>* a_excluded)
	{
		if (!a_state.request.carriedOnly) {
			return Carried::kNotShown;
		}
		std::vector<std::size_t>        kept;
		const std::vector<std::size_t>* worn = &a_outfit.pieces;
		if (a_excluded && !a_excluded->empty()) {
			kept = WornOf(a_state, a_outfit.pieces, *a_excluded);
			worn = &kept;
		}
		if (worn->empty()) {
			return Carried::kNotShown;
		}
		const auto missing = std::ranges::count_if(*worn, [&](std::size_t a_piece) { return FadesNotCarried(a_state, a_piece, a_outfit.id); });
		if (missing == 0) {
			return Carried::kAll;
		}
		return static_cast<std::size_t>(missing) == worn->size() ? Carried::kNone : Carried::kSome;
	}

	// The tooltip that says how many of an outfit's items the player has (CarriedOf).
	const char* CarriedTooltip(Carried a_carried)
	{
		switch (a_carried) {
		case Carried::kAll:
			return Strings::Get(Text::kOutfitAllCarriedHint);
		case Carried::kSome:
			return Strings::Get(Text::kOutfitNotCarriedHint);
		case Carried::kNone:
			return Strings::Get(Text::kOutfitNoneCarriedHint);
		default:
			return nullptr;
		}
	}

	// One outfit of the list: its name, and at its right end the marks of the outfit the actor
	// wears now or has as their Default and of one chosen for a situation (Theme::OutfitMarks), the last with `a_situationMark` only;
	// with an item whose plugin is not loaded, a warning mark;
	// with none of its items loaded, the row faded and kNoLoadedPiece on hover.
	// On the Situations and the Wardrobe page, how many of its items the player has (CarriedOf, less `a_excluded`):
	// a green dot for all, a yellow one for some; with none, the row faded as a piece list's rows
	// not carried, its reason on hover anywhere but over another mark.
	bool DrawOutfitRow(const State& a_state, const OutfitBrowser::State& a_browser, int a_index, bool a_selected, Theme::Grip a_grip, bool a_situationMark,
		const std::vector<std::uint32_t>* a_excluded)
	{
		return DrawOutfitRowOf(a_state, OutfitAt(a_state, a_index), a_browser.situations[static_cast<std::size_t>(a_index)], a_selected, a_grip, a_situationMark,
			a_excluded);
	}

	bool DrawOutfitRowOf(const State& a_state, const CaptureWindow::ExistingOutfit& a_outfit, const std::string& a_situations, bool a_selected, Theme::Grip a_grip, bool a_situationMark, const std::vector<std::uint32_t>* a_excluded)
	{
		const auto& outfit = a_outfit;
		const bool  nothing = outfit.id == OutfitRows::kNothing;  // no items: what it does on hover
		// On the Situations page the Default and situation marks follow the page's unsaved rows
		// and names; the current mark is what the actor wears, so it stays the request's.
		const auto&        entries = a_state.situationForm.entries;
		const bool         edited = a_state.page == Page::kSituations && !entries.empty();
		std::string        editedSituations;
		const std::string* situations = &a_situations;
		if (edited && a_situationMark) {
			editedSituations = EditedSituationsText(a_state, outfit.id);
			situations = &editedSituations;
		}
		const bool               shownCarried = a_state.page == Page::kSituations || a_state.page == Page::kManage;
		const auto               carried = shownCarried ? CarriedOf(a_state, outfit, a_excluded) : Carried::kNotShown;
		const bool               noneLoaded = !nothing && outfit.pieces.empty();  // puts nothing on (kNoLoadedPiece on hover, below)
		const bool               faded = carried == Carried::kNone || noneLoaded;
		const char*              carriedTooltip = CarriedTooltip(carried);
		const Theme::OutfitMarks marks{ .current = outfit.id != 0 && (outfit.id == a_state.request.wornOutfit || outfit.id == a_state.request.wornLayer),
			.defaultOutfit = edited ? OutfitRows::Holds(entries[0].row, outfit.id) : HoldsOutfit(a_state, 0, outfit.id),
			.situations = a_situationMark && !situations->empty() ? situations->c_str() : nullptr,
			.dot = carried == Carried::kAll ? Theme::MarkDot::kGood : carried == Carried::kSome ? Theme::MarkDot::kCaution :
			                                                                                      Theme::MarkDot::kNone,
			.dotTooltip = faded ? nullptr : carriedTooltip,
			.warning = outfit.unloadedPieces > 0,
			.warningTooltip = noneLoaded ? nullptr : Strings::Get(Text::kSomeItemsNotLoaded),  // none loaded: the row's own, below
			.rowTooltip = faded ? carriedTooltip : nullptr,
			.alpha = faded ? kNotCarriedAlpha : 1.0f };
		const auto               icon = RowIconOf(outfit);
		const bool               clicked = Theme::OutfitRow(outfit.name.c_str(), a_selected, marks, a_grip, nothing ? nullptr : &icon);  // Nothing has none
		// An outfit none of whose items is loaded stays on its rows and drags as any other; its
		// row says why it puts nothing on, after its name when that is cut short, and Nothing's
		// what it does. Theme::BeginTooltip appends to a mark's tooltip.
		if (outfit.pieces.empty() && ImGui::IsItemHovered()) {
			Theme::BeginTooltip();
			ImGui::TextUnformatted(nothing ? Strings::Get(Text::kNothingTip) : AfterClippedText(kNoLoadedPiece).c_str());
			Theme::EndTooltip();
		} else {
			ShowClippedTip();
		}
		return clicked;
	}

	// Left column of the outfit pages: the wardrobe's outfits that pass the
	// browser, in its order, `a_selected` highlighted, under the icon and Name column labels
	// and over the count line. A click on a label sorts by its column, a second one reverses
	// the order, as the piece list's labels do. The list stays as tall as the whole wardrobe,
	// so narrowing it does not move the buttons; `a_reserved` is the browser's height (ListHeight).
	// Returns the index into request.existingOutfits of the one clicked, or -1;
	// a click plays the focus sound. `a_draggable` (the Situations page): each row drags a copy of
	// its outfit onto the Situation List, and Nothing comes first, whatever the search and the
	// sort, a row that drags as an outfit does but has no preview. The outfits of `a_alsoSelected`
	// (library ids) are highlighted too; with `a_dragTogether` (the Wardrobe page's multiple
	// selection) a drag of one of their rows carries them all, its copy reading `N outfits`. The count
	// line counts the library's outfits alone. With request.folders, the rows go under their
	// category's heading (DrawFolderHeading), Uncategorized last, a closed one's hidden.
	// While the window moves outfits (MovesOutfits), every row and every category's heading drags
	// and drops within the list (docs/outfit-categories.md §5), and the grip column's label before
	// the others sorts by Custom; the rows have a grip then, and on the Situations page.
	// Names are shown as they are (Theme::SelectRow).
	int DrawOutfitList(State& a_state, OutfitBrowser::State& a_browser, int a_selected, bool a_draggable, std::uint32_t* a_editFolder,
		std::span<const std::uint32_t> a_alsoSelected, bool a_dragTogether)
	{
		const std::array<const char*, 2> labels{ "##iconColumn", Strings::Get(Text::kColumnName) };  // in OutfitBrowser::SortKey's order, Custom's the grip column

		const auto& outfits = a_state.request.existingOutfits;
		const auto& visible = a_browser.visible;
		const bool  movable = MovesOutfits(a_state);
		const auto  grip = a_draggable || movable ? Theme::Grip::kName : Theme::Grip::kNone;
		const auto  columns = Theme::OutfitColumns(grip);
		const int   sorted = static_cast<int>(a_browser.sort);
		// Own ID scope: the piece list's labels beside it (the same table, no scope per column)
		// have a Name label too, and the two would share one ImGui ID.
		ImGui::PushID("outfitList");
		const int column = Theme::HeaderRow(labels, columns, sorted, a_browser.descending, Strings::Get(Text::kSortByIcon),
			{ .grip = grip, .tip = Strings::Get(Text::kSortByCustomOrder) });
		ImGui::PopID();
		if (column >= 0) {
			QueueMenuSound(kFocusSound);
			OutfitBrowser::SetSort(a_browser, a_state.request, static_cast<OutfitBrowser::SortKey>(column), column == sorted && !a_browser.descending);
			Settings::SetOutfitSort({ static_cast<int>(a_browser.sort), a_browser.descending });
		}
		// No gap between rows: the rows hold the gap themselves (Theme::OutfitRow). Popped before
		// EndList, as the piece list's spacing is.
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
		const std::size_t first = a_draggable ? 1 : 0;  // Nothing's row before the library's
		const float       listHeight = OutfitListHeight(a_state, first);
		int               clicked = -1;
		if (a_editFolder) {
			*a_editFolder = 0;
		}
		// Drops only while no write runs: each is one (RequestListDrop).
		const bool              drops = movable && a_state.status == Status::kEditing;
		const bool              custom = a_browser.sort == OutfitBrowser::SortKey::kCustom;
		std::optional<ListDrop> drop;
		const std::string       togetherLabel = a_dragTogether ? Strings::Format(Text::kCategoryOutfitsCount, a_alsoSelected.size()) : std::string{};
		// Row `a_shown` of `visible`.
		const auto drawRow = [&](std::size_t a_shown) {
			const int index = visible[a_shown];
			ImGui::PushID(index);
			const float top = ImGui::GetCursorScreenPos().y;
			const bool  also = std::ranges::find(a_alsoSelected, OutfitAt(a_state, index).id) != a_alsoSelected.end();
			if (DrawOutfitRow(a_state, a_browser, index, a_selected == index || also, grip)) {
				clicked = index;
			}
			if (a_draggable || movable) {
				const auto& outfit = OutfitAt(a_state, index);
				if (a_dragTogether && also) {
					OfferOutfitDrag({ .outfit = outfit.id, .selection = true }, togetherLabel.c_str(), grip, nullptr);
				} else {
					OfferOutfitDrag({ .outfit = outfit.id }, outfit.name.c_str(), grip, &outfit.icon, outfit.layer);
				}
			}
			if (drops && custom) {
				AcceptRowDrop(a_state, a_browser, a_shown, top, top + Theme::OutfitRowHeight(), drop);
			}
			ImGui::PopID();
		};
		if (Theme::BeginList("outfits", listHeight)) {
			ScrollWhileDragging();
			if (a_draggable) {
				const auto& nothing = NothingOutfit();
				ImGui::PushID("nothing");
				DrawOutfitRowOf(a_state, nothing, {}, false, grip);
				OfferOutfitDrag({ .outfit = nothing.id }, nothing.name.c_str(), grip, nullptr);
				ImGui::PopID();
			}
			if (visible.empty() && a_browser.sections.empty()) {
				Theme::HintRow(Strings::Get(Text::kNoOutfitMatches));
			}
			if (a_browser.sections.empty()) {
				for (std::size_t drawn = 0; drawn < visible.size(); ++drawn) {
					drawRow(drawn);
				}
			}
			// The headings in an ID scope of their own: their ids would meet the rows' indices.
			for (const auto& section : a_browser.sections) {
				const float top = ImGui::GetCursorScreenPos().y;
				ImGui::PushID("folders");
				const bool open = DrawFolderHeading(a_state, a_browser, section.folder, section.count, a_editFolder, movable);
				ImGui::PopID();
				for (std::size_t drawn = 0; open && drawn < section.count; ++drawn) {
					drawRow(section.begin + drawn);
				}
				if (drops) {
					ImGui::PushID("folderDrops");
					ImGui::PushID(static_cast<int>(section.folder));
					AcceptFolderDrop(a_state, a_browser, section.folder, top, top + Theme::SituationHeadingHeight(), ImGui::GetCursorScreenPos().y, drop);
					ImGui::PopID();
					ImGui::PopID();
				}
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
		if (drop) {
			RequestListDrop(a_state, *drop);
		}
		if (visible.size() == outfits.size()) {
			Theme::CountText(Strings::Format(outfits.size() == 1 ? Text::kOutfitsInWardrobeOne : Text::kOutfitsInWardrobe, outfits.size()).c_str(), false);
		} else {
			Theme::CountText(Strings::Format(Text::kOutfitsShown, visible.size(), outfits.size()).c_str(), false);
		}
		if (clicked >= 0) {
			QueueMenuSound(kFocusSound);
		}
		return clicked;
	}

	// Top of the right column, level with the search field: the selected
	// outfit's icon and name, so the selection stays named while the browser hides it
	// from the list. With none selected it shows `a_hint` as a field label and
	// returns false.
	bool DrawSelectedName(const State& a_state, int a_selected, const char* a_hint)
	{
		if (a_selected < 0) {
			Theme::LabelText(a_hint);
			return false;
		}
		Theme::SectionGap();  // as the label beside it opens (Theme::LabelText)
		const auto& outfit = OutfitAt(a_state, a_selected);
		Theme::OutfitNameText(outfit.name.c_str(), RowIconOf(outfit));
		return true;
	}

	// The pieces whose plugin is not loaded stay in the outfit but have no row.
	std::string PieceCountText(std::size_t a_loaded, std::size_t a_unloaded)
	{
		const auto total = a_loaded + a_unloaded;
		return a_unloaded ? Strings::Format(Text::kItemsCountUnloaded, total, a_unloaded) : Strings::Format(total == 1 ? Text::kItemsCountOne : Text::kItemsCount, total);
	}

	// The pieces that are not loaded, each plugin's name over its pieces: the count line's
	// tooltip and the Missing items popup.
	void DrawUnloadedPieces(const std::vector<CaptureWindow::UnloadedPiece>& a_unloaded)
	{
		const std::string* plugin = nullptr;
		for (const auto& piece : a_unloaded) {
			// UnloadedPieces sorted them by plugin, so each plugin's pieces follow its heading.
			if (!plugin || _stricmp(plugin->c_str(), piece.plugin.c_str()) != 0) {
				if (plugin) {
					ImGui::Spacing();
				}
				plugin = &piece.plugin;
				ImGui::TextDisabled("%s", plugin->c_str());
			}
			ImGui::Indent();
			ImGui::TextUnformatted(piece.name.c_str());
			ImGui::Unindent();
		}
	}

	void DrawCountLine(const char* a_text, const std::vector<CaptureWindow::UnloadedPiece>& a_unloaded, bool a_opensField)
	{
		Theme::CountText(a_text, a_opensField);
		if (a_unloaded.empty() || !ImGui::IsItemHovered()) {
			return;
		}
		Theme::BeginTooltip();
		DrawUnloadedPieces(a_unloaded);
		Theme::EndTooltip();
	}

	bool OpenMissingItems(const State& a_state, int a_outfit)
	{
		if (a_outfit < 0 || OutfitAt(a_state, a_outfit).unloaded.empty()) {
			return false;
		}
		ImGui::OpenPopup(kMissingItemsPopup);
		return true;
	}

	MissingChoice DrawMissingItemsPopup(State& a_state, int a_outfit, bool a_keep)
	{
		if (!BeginModal(kMissingItemsPopup)) {
			return MissingChoice::kNone;
		}
		if (a_outfit < 0 || OutfitAt(a_state, a_outfit).unloaded.empty()) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return MissingChoice::kNone;
		}
		const auto& outfit = OutfitAt(a_state, a_outfit);
		Theme::PopupTitle(Strings::Get(Text::kMissingItemsTitle));
		ImGui::TextUnformatted(Strings::Get(Text::kMissingItemsBody));
		DrawUnloadedPieces(outfit.unloaded);
		const char* removeLabel = Strings::Get(Text::kRemove);
		const char* keepLabel = Strings::Get(Text::kKeep);
		const char* backLabel = Strings::Get(a_keep ? Text::kBack : Text::kCancel);
		if (a_keep) {
			BeginButtonRow({ removeLabel, keepLabel, backLabel });
		} else {
			BeginButtonRow({ removeLabel, backLabel });
		}
		const bool remove = Theme::Button(removeLabel);
		if (ImGui::IsItemHovered()) {
			Theme::Tooltip(Strings::Format(Text::kRemoveMissingTip, outfit.name).c_str());
		}
		ImGui::SameLine();
		bool keep = false;
		if (a_keep) {
			keep = Theme::Button(keepLabel);
			if (ImGui::IsItemHovered()) {
				Theme::Tooltip(Strings::Format(Text::kKeepMissingTip, outfit.name).c_str());
			}
			ImGui::SameLine();
		}
		const bool back = Theme::Button(backLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		auto choice = MissingChoice::kNone;
		if (remove || keep) {
			a_state.removeMissing = remove;
			choice = MissingChoice::kGoOn;
		} else if (back) {
			choice = MissingChoice::kBack;
		}
		if (choice != MissingChoice::kNone) {
			QueueMenuSound(choice == MissingChoice::kBack ? kCancelSound : kOkSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return choice;
	}

	void DrawPieceNames(const State& a_state, const std::vector<std::size_t>& a_pieces, std::uint32_t a_outfit)
	{
		// Faded as the Dress page would list them loaded (NothingWearable): a row there on a real
		// item, one the outfit does not designate too, can be ticked.
		const ShownSource source{ .kind = ShownSource::Kind::kOutfit, .id = a_outfit };
		PushListRowSpacing();  // as the outfit list beside it
		const float rowHeight = Theme::SelectRowHeight() + ImGui::GetStyle().ItemSpacing.y;
		if (Theme::BeginList("outfitPieces", ListHeight(a_pieces.size(), rowHeight))) {
			for (const auto index : a_pieces) {
				const auto&          piece = a_state.request.pieces[index];
				const Theme::RowIcon icon{ piece.icon, piece.iconColor };  // the Dress page's
				const bool           faded = FadesNotCarried(a_state, index) && (a_outfit == 0 || SourceItemOf(a_state, source, index) < 0);
				if (faded) {
					ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * kNotCarriedAlpha);
				}
				Theme::TextRow(DesignatedName(a_state, a_outfit, index).c_str(), &icon);
				const bool hovered = ImGui::IsItemHovered();
				// Read only: the keyboard still reaches the row, so the list scrolls.
				ImGui::PushID(static_cast<int>(index));
				const bool focused = FocusStandIn("##row");
				ImGui::PopID();
				if (faded) {
					ImGui::PopStyleVar();
					if (hovered || focused) {
						Theme::Tooltip(AfterClippedText(kNotCarriedHint, focused).c_str());
					}
				} else {
					ShowClippedTip(focused);
				}
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
	}

	// What a row of an outfit's details stands for (DrawPieceChoices).
	struct ChoiceRow
	{
		const CaptureWindow::PieceItem* item = nullptr;  // nullptr for a copy, or the armor alone
		const std::string*              name = nullptr;  // as the row shows it (ItemName)
	};

	// The rows of `a_pieces`, index for index, for library outfit `a_outfit` (0 for none): the item
	// the target wears for each while they wear the outfit, else the one that wearing it puts on
	// (docs/wardrobe-edit.md §2.2).
	// Contract: they point into request.pieces, so they last for the frame only.
	std::vector<ChoiceRow> ChoiceRowsOf(const State& a_state, const std::vector<std::size_t>& a_pieces, std::uint32_t a_outfit)
	{
		const auto&            request = a_state.request;
		const bool             named = a_outfit != 0 && ListsRealItems(a_state);
		const bool             wears = named && (a_outfit == request.wornOutfit || a_outfit == request.wornLayer);
		std::vector<ChoiceRow> rows;
		rows.reserve(a_pieces.size());
		for (const auto index : a_pieces) {
			const auto& piece = request.pieces[index];
			auto        found = wears ? std::ranges::find_if(piece.items, &CaptureWindow::PieceItem::worn) : piece.items.end();
			if (found == piece.items.end() && named) {
				if (const int row = WornItemOf(a_state, index, a_outfit); row >= 0) {
					found = piece.items.begin() + row;
				}
			}
			const auto* item = found != piece.items.end() ? &*found : nullptr;
			rows.push_back({ .item = item, .name = &ItemName(piece, item) });
		}
		return rows;
	}

	// `a_pieces` in the order of State::outfitPieceOrder: by the sorted column (Type in SkyUI's
	// order), the name its row shows (`a_rows`) breaking ties, all of it reversed while descending.
	// Contract: sorts indices; `a_pieces` keeps its order, which the library write reads.
	void SortOutfitPieces(State& a_state, const std::vector<std::size_t>& a_pieces, const std::vector<ChoiceRow>& a_rows)
	{
		auto&       order = a_state.outfitPieceOrder;
		const auto& pieces = a_state.request.pieces;
		order.source = a_pieces;
		order.names.clear();
		order.shown.clear();
		for (std::size_t i = 0; i < a_rows.size(); ++i) {
			order.names.push_back(*a_rows[i].name);
			order.shown.push_back(i);
		}
		std::ranges::sort(order.shown, [&](std::size_t a_left, std::size_t a_right) {
			int compared = CompareColumn(pieces[a_pieces[a_left]], pieces[a_pieces[a_right]], order.column);
			if (compared == 0) {
				compared = _stricmp(order.names[a_left].c_str(), order.names[a_right].c_str());
			}
			if (compared == 0) {
				return a_left < a_right;
			}
			return order.descending ? compared > 0 : compared < 0;
		});
	}

	// The Name and Type labels over an outfit's pieces; a click on one sorts by its column, a
	// second one reverses the order. Returns the columns' x, with Type as wide as these pieces'
	// widest. Sorts only when the list, a name in it or the order changed, never otherwise per frame.
	std::array<float, 2> DrawOutfitPieceLabels(State& a_state, const std::vector<std::size_t>& a_pieces, const std::vector<ChoiceRow>& a_rows)
	{
		auto&       order = a_state.outfitPieceOrder;
		const auto& pieces = a_state.request.pieces;
		float       typeWidth = ImGui::CalcTextSize(Strings::Get(Text::kColumnType)).x + ImGui::GetFontSize();  // the small-font label's arrow and its gap fit in a body-font em
		for (const auto i : a_pieces) {
			typeWidth = (std::max)(typeWidth, ImGui::CalcTextSize(pieces[i].type.c_str()).x);
		}
		const float                nameX = Theme::RowIconRoom();
		const std::array<float, 2> columnX{ nameX, (std::max)(nameX, Theme::ColumnsWidth() - typeWidth) };
		const auto                 columnLabels = ColumnLabels();
		const auto                 labels = std::span(columnLabels).first<2>();
		if (const int clicked = Theme::HeaderRow(labels, columnX, order.column, order.descending); clicked >= 0) {
			QueueMenuSound(kFocusSound);
			order.descending = clicked == order.column && !order.descending;
			order.column = clicked;
			SortOutfitPieces(a_state, a_pieces, a_rows);
			Settings::SetItemSort({ order.column, order.descending });
		} else if (order.source != a_pieces || !std::ranges::equal(order.names, a_rows, {}, {}, [](const ChoiceRow& a_row) -> const std::string& { return *a_row.name; })) {
			SortOutfitPieces(a_state, a_pieces, a_rows);
		}
		return columnX;
	}

	bool DrawPieceChoices(State& a_state, const std::vector<std::size_t>& a_pieces, std::vector<std::uint32_t>& a_excluded, float a_bottom, std::uint32_t a_outfit)
	{
		const auto  rows = ChoiceRowsOf(a_state, a_pieces, a_outfit);
		const auto  columnX = DrawOutfitPieceLabels(a_state, a_pieces, rows);
		const auto& request = a_state.request;
		const auto& pieces = request.pieces;
		// A row has its item's marks (ChoiceRow); with none, a copy's: the armor's own enchantment
		// alone. Where no real items are listed, the marks of the copy the target has (Piece's).
		const bool        named = a_outfit != 0 && ListsRealItems(a_state);
		const std::string none;
		const auto        isOff = [&](std::size_t a_index) { return std::ranges::binary_search(a_excluded, pieces[a_index].armor); };
		const auto        ticked = std::ranges::count_if(a_pieces, [&](std::size_t a_index) { return !isOff(a_index); });
		bool              changed = false;
		PushListRowSpacing();                                                               // as the outfit list beside it
		const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;  // Theme::TickRow's
		const float room = a_bottom - ImGui::GetCursorScreenPos().y;
		const float listHeight = (std::max)(rowHeight, (std::min)(ListHeight(a_pieces.size(), rowHeight), room));
		if (Theme::BeginList("outfitPieces", listHeight)) {
			for (const auto shown : a_state.outfitPieceOrder.shown) {
				const auto                       i = a_pieces[shown];
				const auto*                      item = rows[shown].item;
				bool                             on = !isOff(i);
				const std::array<const char*, 2> cells{ rows[shown].name->c_str(), pieces[i].type.c_str() };
				ImGui::PushID(static_cast<int>(i));
				const bool faded = FadesNotCarried(a_state, i, a_outfit);
				if (faded) {
					ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * kNotCarriedAlpha);
				}
				// A Piece::npcOnly one, which an outfit never holds, in red, should a list bring one.
				const bool refused = pieces[i].npcOnly;
				if (refused) {
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::ErrorColor());
				}
				// TickRow flips `on`; the last ticked piece stays ticked.
				const auto marks = item  ? EnchantMarks(item->enchantment, item->temper, item->item.enchantment != 0) :
				                   named ? EnchantMarks(pieces[i].playerEnchanted ? none : pieces[i].enchantment, none, false) :
				                           PieceMarksOf(pieces[i]);
				const bool toggled = Theme::TickRow(cells, columnX, &on, { pieces[i].icon, pieces[i].iconColor }, marks.Shown());
				if (refused) {
					ImGui::PopStyleColor();
				}
				if (faded) {
					ImGui::PopStyleVar();
				}
				if (const auto* hint = HoveredMarkText(marks)) {
					Theme::Tooltip(hint->c_str());
				} else if (refused && ImGui::IsItemHovered()) {
					Theme::Tooltip(Strings::Format(Text::kNpcOnlyItem, pieces[i].name).c_str());
				} else if (faded && ImGui::IsItemHovered()) {
					Theme::Tooltip(AfterClippedText(kNotCarriedHint).c_str());
				} else {
					ShowClippedTip();
				}
				if (toggled && (on || ticked > 1)) {
					QueueMenuSound(kFocusSound);
					const auto at = std::ranges::lower_bound(a_excluded, pieces[i].armor);
					if (on) {
						a_excluded.erase(at);
					} else {
						a_excluded.insert(at, pieces[i].armor);
					}
					changed = true;
				}
				ImGui::PopID();
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
		return changed;
	}

	std::vector<std::size_t> WornOf(const State& a_state, const std::vector<std::size_t>& a_pieces, const std::vector<std::uint32_t>& a_excluded)
	{
		return OutfitRows::WornPieces(a_pieces, a_excluded, [&a_state](std::size_t a_index) { return a_state.request.pieces[a_index].armor; });
	}

	std::vector<std::uint32_t> ExcludedAmong(const State& a_state, const std::vector<std::size_t>& a_pieces, std::vector<std::uint32_t> a_excluded)
	{
		const auto& pieces = a_state.request.pieces;
		const auto  names = [&](std::uint32_t a_armor) {
			return std::ranges::any_of(a_pieces, [&](std::size_t a_index) { return pieces[a_index].armor == a_armor; });
		};
		std::erase_if(a_excluded, [&](std::uint32_t a_armor) { return !names(a_armor); });
		const bool every = std::ranges::all_of(a_pieces, [&](std::size_t a_index) { return std::ranges::find(a_excluded, pieces[a_index].armor) != a_excluded.end(); });
		if (every) {
			a_excluded.clear();
		}
		return a_excluded;
	}

	// The outfit's pieces as the library had them when the window opened (DrawPieceNames).
	void DrawOutfitPieces(const State& a_state, const CaptureWindow::ExistingOutfit& a_outfit)
	{
		DrawCountLine(PieceCountText(a_outfit.pieces.size(), a_outfit.unloadedPieces).c_str(), a_outfit.unloaded);
		DrawPieceNames(a_state, a_outfit.pieces, a_outfit.id);
	}

	// Right column of the Load page: the selected outfit's name and pieces, read
	// only; `a_hint` while none is selected.
	void DrawOutfitDetails(const State& a_state, int a_selected, const char* a_hint)
	{
		if (!DrawSelectedName(a_state, a_selected, a_hint)) {
			return;
		}
		const auto& outfit = OutfitAt(a_state, a_selected);
		Theme::AfterFieldGap();
		DrawOutfitPieces(a_state, outfit);
	}

	// --- Load page ------------------------------------------------------------

	enum class LoadAction
	{
		kNone,
		kLoad,
		kBack
	};

	// Load / Back centred below a gap. a_escapeTaken: the browser used this
	// frame's Escape. An outfit with no loaded piece would tick nothing.
	// The page lists chests in place of outfits (State::loadSource).
	bool LoadsChests(const State& a_state)
	{
		return a_state.loadSource == LoadSource::kChests;
	}

	// The page lists Stored Items over the outfits (docs/wardrobe-storage.md §8.4): opened from an
	// actor's Dress page or Edit page, whose list it adds to.
	bool OffersStoredItems(const State& a_state)
	{
		const auto& request = a_state.request;
		return a_state.loadTarget != LoadTarget::kChest && !LoadsChests(a_state) && !request.groupTarget && !request.saveOnly;
	}

	// Stored Items is selected, so Add lists the stored items.
	bool LoadsStored(const State& a_state)
	{
		return a_state.loadStored && OffersStoredItems(a_state);
	}

	// Why Stored Items cannot be selected or added, shown on hover: the actor's items are not read
	// for an NPC whose 3D is not loaded (no Piece::items), or nothing is stored or on loan; empty
	// when it can.
	std::string StoredItemsRefusal(const State& a_state)
	{
		if (a_state.request.unloaded) {
			return Strings::Format(Text::kStoredItemsFarAway, a_state.request.actorName);
		}
		return StoredRows(a_state).empty() ? std::string{ Strings::Get(Text::kNoStoredItems) } : std::string{};
	}

	// Stored Items over the outfit list, as an outfit row of its own with the Wardrobe tab's
	// wardrobe and no grip, selected while `loadStored`, greyed with StoredItemsRefusal's reason.
	// Returns true when it is clicked.
	bool DrawStoredItemsEntry(const State& a_state)
	{
		const auto reason = StoredItemsRefusal(a_state);
		// No gap under the row, as the outfit list has none (Theme::OutfitRow).
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
		const float rowHeight = Theme::OutfitRowHeight();
		bool        clicked = false;
		if (Theme::BeginList("storedItems", FittedListHeight(rowHeight, rowHeight))) {
			const Theme::RowIcon icon{ .line = Theme::HeadingIcon::kWardrobe };
			BeginItemDisabled(a_state, !reason.empty());
			clicked = Theme::OutfitRow(Strings::Get(Text::kStoredItems), LoadsStored(a_state), {}, Theme::Grip::kNone, &icon);
			bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
			EndItemDisabled();
			if (!reason.empty() && FocusStandIn("##storedItems")) {
				hovered = true;
			}
			// After EndDisabled, so the tooltip is not drawn faded.
			if (!reason.empty() && hovered) {
				Theme::Tooltip(reason.c_str());
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
		return clicked && reason.empty();
	}

	// The right column with Stored Items selected, as an outfit's (DrawOutfitDetails): its name with
	// the entry's icon (DrawSelectedName), the count line and the rows Stored Items lists on the Dress page
	// (StoredRows), read only, with their marks; a row the Dress page cannot tick greyed, with why on
	// hover (PieceItem::unavailable).
	void DrawStoredDetails(const State& a_state)
	{
		Theme::SectionGap();  // as the label beside it opens (Theme::LabelText)
		Theme::OutfitNameText(Strings::Get(Text::kStoredItems), { .line = Theme::HeadingIcon::kWardrobe });
		Theme::AfterFieldGap();
		const auto rows = StoredRows(a_state);
		DrawCountLine(Strings::Format(rows.size() == 1 ? Text::kItemsCountOne : Text::kItemsCount, rows.size()).c_str(), {});
		const std::array<float, 1> columnX{ Theme::RowIconRoom() };
		PushListRowSpacing();                                                               // as the outfit list beside it
		const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;  // Theme::TickRow's
		if (Theme::BeginList("storedRows", ListHeight(rows.size(), rowHeight))) {
			for (const auto& row : rows) {
				const auto&                      piece = a_state.request.pieces[row.piece];
				const auto&                      item = piece.items[static_cast<std::size_t>(row.item)];
				const bool                       unavailable = !item.unavailable.empty() && !CopyOfHeld(item);  // as the Dress page greys it
				const std::array<const char*, 1> cells{ item.name.c_str() };
				bool                             ticked = false;
				ImGui::PushID(static_cast<int>(row.piece));
				ImGui::PushID(row.item);
				// Read only: it takes no click and shows no hover, and greys only as the Dress page does (DisabledAlpha 1).
				ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, unavailable ? ImGui::GetStyle().DisabledAlpha : 1.0f);
				ImGui::BeginDisabled();
				const auto marks = ItemMarksOf(item);
				Theme::TickRow(cells, columnX, &ticked, { piece.icon, piece.iconColor }, marks.Shown());
				if (const auto* hint = HoveredMarkText(marks)) {
					Theme::Tooltip(hint->c_str());
				} else if ((unavailable || !item.copyOnly.empty()) && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
					Theme::Tooltip(AfterClippedText(unavailable ? item.unavailable : item.copyOnly).c_str());
				} else {
					ShowClippedTip();
				}
				ImGui::EndDisabled();
				ImGui::PopStyleVar();
				// The keyboard still reaches the row, so the list scrolls.
				if (FocusStandIn("##row")) {
					if (unavailable || !item.copyOnly.empty()) {
						Theme::Tooltip(AfterClippedText(unavailable ? item.unavailable : item.copyOnly, true).c_str());
					} else {
						ShowClippedTip(true);
					}
				}
				ImGui::PopID();
				ImGui::PopID();
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
	}

	// Load (Add from the Dress page and the chest editor) and Back. Load is greyed while nothing is
	// selected or none of the selection's items is loaded.
	// Whether the Dress page could fill none of `a_source`'s rows with a real item: each is the
	// piece's own row, faded for one who gets no copies (FadesNotCarried; docs/wardrobe-storage.md
	// §8.4).
	bool NothingWearable(const State& a_state, const ShownSource& a_source)
	{
		return !a_source.pieces.empty() &&
		       std::ranges::all_of(a_source.pieces, [&](std::size_t a_piece) { return SourceItemOf(a_state, a_source, a_piece) < 0 && FadesNotCarried(a_state, a_piece); });
	}

	LoadAction DrawLoadButtons(const State& a_state, bool a_escapeTaken)
	{
		const char* label = Strings::Get(a_state.loadTarget == LoadTarget::kEdit ? Text::kLoad : Text::kAdd);
		const char* noLoad = LoadsChests(a_state) ? kNeedChest : kNeedOutfit;
		const bool  toDress = a_state.loadTarget == LoadTarget::kInventory;
		std::string storedRefusal;  // outlives noLoad
		if (LoadsStored(a_state)) {
			storedRefusal = StoredItemsRefusal(a_state);
			noLoad = storedRefusal.empty() ? nullptr : storedRefusal.c_str();
		} else if (LoadsChests(a_state) && a_state.previewedChest >= 0) {
			const auto& chest = ChestAt(a_state, a_state.previewedChest);
			noLoad = ReasonIf(chest.pieces.empty(), kNoLoadedPiece);
			if (!noLoad && toDress && NothingWearable(a_state, { .kind = ShownSource::Kind::kChest, .id = chest.id, .pieces = chest.pieces })) {
				noLoad = Strings::Get(Text::kNoneAvailable);
			}
		} else if (!LoadsChests(a_state) && a_state.previewedOutfit >= 0) {
			const auto& outfit = OutfitAt(a_state, a_state.previewedOutfit);
			noLoad = ReasonIf(outfit.pieces.empty(), kNoLoadedPiece);
			if (!noLoad && toDress && NothingWearable(a_state, { .kind = ShownSource::Kind::kOutfit, .id = outfit.id, .pieces = outfit.pieces })) {
				noLoad = Strings::Get(Text::kNoneAvailable);
			}
		}
		BeginButtonRow({ label, Strings::Get(Text::kBack) });
		const bool load = ReasonButton(label, noLoad);
		ImGui::SameLine();
		const bool back = Theme::Button(Strings::Get(Text::kBack)) || (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !a_escapeTaken);

		if (load) {
			return LoadAction::kLoad;
		}
		return back ? LoadAction::kBack : LoadAction::kNone;
	}

	// Lists the previewed outfit's items on the Dress page under a heading of its own and ticks
	// none (AddListSource): Wear on that heading ticks them. The preview goes back to the ticks.
	void LoadOutfit(State& a_state)
	{
		const auto& outfit = OutfitAt(a_state, a_state.previewedOutfit);
		a_state.loadedOutfit = a_state.previewedOutfit;
		AddListSource(a_state, InventoryPieces(a_state), { .kind = ShownSource::Kind::kOutfit, .id = outfit.id, .name = outfit.name, .pieces = outfit.pieces });
		a_state.previewedOutfit = -1;
		PreviewOutfitOrTicks(a_state, -1);
	}

	// Lists the chest's items on the Dress page under a heading of its own and ticks none
	// (AddListSource).
	void LoadChest(State& a_state, int a_chest)
	{
		const auto& chest = ChestAt(a_state, a_chest);
		AddListSource(a_state, InventoryPieces(a_state), { .kind = ShownSource::Kind::kChest, .id = chest.id, .name = chest.name, .pieces = chest.pieces });
	}

	// A load opened from the Edit page adds to that page's ticks or list (Edit page section).
	std::vector<std::size_t> EditPreview(const State& a_state);
	PieceList                EditPieces(const State& a_state);
	void                     AddToEdit(State& a_state);
	void                     AddChestToEdit(State& a_state);

	// The Load page's preview, with outfits listed: the selected outfit, or with none the ticks
	// it goes back to; opened from the Edit page, that page's ticks with the selected outfit
	// added. Chests, and the chest editor's loads, change nothing on the preview.
	void PreviewLoad(const State& a_state)
	{
		if (LoadsChests(a_state) || a_state.loadTarget == LoadTarget::kChest) {
			return;
		}
		if (a_state.loadTarget == LoadTarget::kEdit) {
			QueuePreview(a_state, EditPreview(a_state));
		} else {
			PreviewOutfitOrTicks(a_state, a_state.previewedOutfit);
		}
	}

	// What Load does with the selection, by the page it returns to (State::loadTarget) and what
	// the page lists.
	void LoadSelection(State& a_state)
	{
		switch (a_state.loadTarget) {
		case LoadTarget::kInventory:
			if (LoadsChests(a_state)) {
				LoadChest(a_state, a_state.previewedChest);
			} else if (LoadsStored(a_state)) {
				AddListSource(a_state, InventoryPieces(a_state), { .kind = ShownSource::Kind::kStorage });
			} else {
				LoadOutfit(a_state);
			}
			break;
		case LoadTarget::kEdit:
			if (LoadsChests(a_state)) {
				AddChestToEdit(a_state);
			} else if (LoadsStored(a_state)) {
				AddListSource(a_state, EditPieces(a_state), { .kind = ShownSource::Kind::kStorage });
			} else {
				AddToEdit(a_state);
			}
			break;
		case LoadTarget::kChest:
			AddToChest(a_state, LoadsChests(a_state) ? ChestAt(a_state, a_state.previewedChest).pieces : OutfitAt(a_state, a_state.previewedOutfit).pieces);
			break;
		}
	}

	// Selecting an outfit shows it on the preview; a second click on it, or Back,
	// shows the ticks again. Nothing here changes the ticks. Opened from the Dress page, Add lists
	// the selection there under a heading of its own, Stored Items too (OffersStoredItems), which
	// shows the stored items in the right column; from the Edit page, Load ticks an outfit's items
	// there and lists them under a heading of its own, or lists the stored items there, and Load and
	// Back go back there; from the chest editor, Add puts the selection's items in the chest.
	// With chests listed (Add from Chest...), selecting one shows its items in the right column,
	// and Add lists them.
	void DrawLoadPage(State& a_state)
	{
		const bool      chests = LoadsChests(a_state);
		BrowserControls controls;
		int             clicked = -1;
		bool            storedClicked = false;
		if (BeginColumns("outfits")) {
			NextColumn();
			if (chests) {
				// The chest being edited is left out of its own Add from Chest... list.
				const int except = a_state.loadTarget == LoadTarget::kChest ? a_state.chest.chest : -1;
				clicked = DrawChestList(a_state, a_state.previewedChest, except, 0.0f, Theme::Grip::kNone);
			} else {
				storedClicked = OffersStoredItems(a_state) && DrawStoredItemsEntry(a_state);
				Theme::LabelText(Strings::Get(Text::kOutfitList));
				controls = DrawBrowserControls(a_state, a_state.loadBrowser);
				clicked = DrawOutfitList(a_state, a_state.loadBrowser, a_state.previewedOutfit);
			}
			NextColumn();
			ResetCellBaseline();
			if (chests) {
				DrawChestDetails(a_state, a_state.previewedChest, Strings::Get(Text::kSelectChest));
			} else if (LoadsStored(a_state)) {
				DrawStoredDetails(a_state);
			} else {
				DrawOutfitDetails(a_state, a_state.previewedOutfit, Strings::Get(Text::kSelectOutfitToLoad));
			}
			EndColumns();
		}
		if (!a_state.error.empty()) {
			DrawError(a_state.error);  // a drop in the list that did not take
		}
		if (clicked >= 0 && chests) {
			a_state.previewedChest = clicked == a_state.previewedChest ? -1 : clicked;
		} else if (clicked >= 0) {
			a_state.loadStored = false;
			a_state.previewedOutfit = clicked == a_state.previewedOutfit ? -1 : clicked;
			PreviewLoad(a_state);
		} else if (storedClicked) {
			QueueMenuSound(kFocusSound);  // as a click on an outfit row (DrawOutfitList)
			a_state.loadStored = !a_state.loadStored;
			if (a_state.previewedOutfit >= 0) {
				a_state.previewedOutfit = -1;
				PreviewLoad(a_state);  // the ticks, which Stored Items leaves as they are
			}
		}

		const auto action = DrawLoadButtons(a_state, controls.escapeTaken);
		EndButtonRow();
		Page from = Page::kCapture;
		if (a_state.loadTarget == LoadTarget::kEdit) {
			from = Page::kEdit;
		} else if (a_state.loadTarget == LoadTarget::kChest) {
			from = Page::kChestEdit;
		}
		switch (action) {
		case LoadAction::kLoad:
			QueueMenuSound(kOkSound);
			LoadSelection(a_state);
			a_state.loadStored = false;
			GoToPage(a_state, from);
			break;
		case LoadAction::kBack:
			QueueMenuSound(kCancelSound);
			if (!chests && a_state.previewedOutfit >= 0) {
				a_state.previewedOutfit = -1;
				PreviewLoad(a_state);  // the ticks it goes back to
			}
			a_state.loadStored = false;
			GoToPage(a_state, from);
			break;
		case LoadAction::kNone:
			break;
		}
	}

	// --- Wardrobe page ------------------------------------------------------
	//
	// The tab beside the Dress page (docs/wardrobe-edit.md §2): the target's own settings for the
	// selected outfit, which never changes here. Its item ticks are saved on the row Wear Now uses
	// while the outfit is on it (SaveManageTicks), else kept for Wear Now, which gives the outfit that
	// row and dresses them (DrawManageApplyPopup). The preview shows the outfit as ticked, or the
	// Dress page's ticks while none is selected.

	bool DrawLayerTick(bool& a_layer, float& a_labelX)
	{
		const char* label = Strings::Get(Text::kLayerTick);
		const bool  changed = Theme::Checkbox(label, &a_layer);
		// Every skin's tick is its box, ItemInnerSpacing and the label, so the label ends the item.
		a_labelX = ImGui::GetItemRectMax().x - ImGui::CalcTextSize(label).x;
		if (changed) {
			QueueMenuSound(kFocusSound);
		}
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");
		const bool helpHovered = ImGui::IsItemHovered();
		if (FocusStandIn("##layerHelp") || helpHovered) {
			DrawHelpTooltip(Strings::Get(Text::kLayerTickHelp));
		}
		return changed;
	}

	bool DrawKeepBeneathTick(bool& a_keepBeneath, bool a_layer, float a_x)
	{
		if (!a_layer) {
			return false;
		}
		ImGui::SetCursorScreenPos(ImVec2(a_x, ImGui::GetCursorScreenPos().y));
		const bool changed = Theme::Checkbox(Strings::Get(Text::kKeepBeneathTick), &a_keepBeneath);
		if (changed) {
			QueueMenuSound(kFocusSound);
		}
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");
		const bool helpHovered = ImGui::IsItemHovered();
		if (FocusStandIn("##keepBeneathHelp") || helpHovered) {
			DrawHelpTooltip(Strings::Get(Text::kKeepBeneathTickHelp));
		}
		return changed;
	}

	OutfitRows::Layered<std::size_t> LayerPieces(const State& a_state, const std::vector<std::size_t>& a_base, const std::vector<std::size_t>& a_layer, bool a_keepBeneath)
	{
		constexpr auto kBody = std::to_underlying(RE::BIPED_MODEL::BipedObjectSlot::kBody);
		const auto&    pieces = a_state.request.pieces;
		return OutfitRows::LayerOver(a_base, a_layer, a_keepBeneath, kBody, [&pieces](std::size_t a_piece) { return pieces[a_piece].slots; });
	}

	std::vector<std::size_t> LayeredOver(const State& a_state, const std::vector<std::size_t>& a_base, const std::vector<std::size_t>& a_layer, bool a_keepBeneath)
	{
		auto layered = LayerPieces(a_state, a_base, a_layer, a_keepBeneath);
		auto worn = std::move(layered.base);
		worn.insert(worn.end(), layered.layer.begin(), layered.layer.end());
		std::ranges::sort(worn);
		const auto repeats = std::ranges::unique(worn);
		worn.erase(repeats.begin(), repeats.end());
		return worn;
	}

	std::vector<std::size_t> OverWorn(const State& a_state, const std::vector<std::size_t>& a_own, const std::vector<std::size_t>& a_worn, bool a_keepBeneath)
	{
		auto base = TickedPieces(a_state);
		std::erase_if(base, [&a_own](std::size_t a_piece) { return std::ranges::find(a_own, a_piece) != a_own.end(); });
		return LayeredOver(a_state, base, a_worn, a_keepBeneath);
	}

	// The selected outfit's library id. Contract: an outfit is selected.
	std::uint32_t ManagedOutfitId(const State& a_state)
	{
		return OutfitAt(a_state, a_state.manage.outfit).id;
	}

	std::string ApplyTooltip(const State& a_state);

	// The row the Wardrobe page's ticks are for with library outfit `a_outfit`: the one Wear Now
	// gives it (DirectApplyRow), the situation the target wears an outfit for now, else the Default.
	std::size_t TickRow(const State& a_state, std::uint32_t a_outfit)
	{
		return DirectApplyRow(a_state, IsLayerOutfit(a_state, a_outfit));
	}

	// Whether the target is a group's member who wears library outfit `a_outfit` now as the base
	// or the layer (Request::member): its ticks dress them for now (docs/npc-groups.md §6).
	bool MemberWears(const State& a_state, std::uint32_t a_outfit)
	{
		const auto& member = a_state.request.member;
		return member && a_outfit != 0 && (member->base == a_outfit || member->layer == a_outfit);
	}

	// The items that row has `a_outfit` leave off, among `a_pieces` (ExcludedAmong); none, every
	// item ticked, for an outfit the row does not hold. For a group's member who wears it, those
	// they leave off now (MemberWears).
	std::vector<std::uint32_t> StoredExcluded(const State& a_state, std::uint32_t a_outfit, const std::vector<std::size_t>& a_pieces)
	{
		if (MemberWears(a_state, a_outfit)) {
			return ExcludedAmong(a_state, a_pieces, a_state.request.member->excluded);
		}
		const auto& assigned = a_state.request.assigned;
		const auto  row = TickRow(a_state, a_outfit);
		return row < assigned.size() ? ExcludedAmong(a_state, a_pieces, OutfitRows::ExcludedOf(assigned[row].row, a_outfit)) : std::vector<std::uint32_t>{};
	}

	// Whether the ticks of library outfit `a_id` are saved as they change: the row they are for
	// holds it (OutfitRows::Holds), and the window can write rows (Request::onSituationsSave); for
	// a group's member, only those of an outfit they wear now (MemberWears), which dress them for
	// now and write no row. Otherwise they are Wear Now's choice alone.
	bool SavesTicksOf(const State& a_state, std::uint32_t a_id)
	{
		const auto& assigned = a_state.request.assigned;
		if (a_state.request.member) {
			return a_state.request.onSituationsSave && MemberWears(a_state, a_id);
		}
		const auto row = TickRow(a_state, a_id);
		return a_state.request.onSituationsSave && row < assigned.size() && OutfitRows::Holds(assigned[row].row, a_id);
	}

	// SavesTicksOf the selected outfit. Contract: an outfit is selected.
	bool SavesManageTicks(const State& a_state)
	{
		return SavesTicksOf(a_state, ManagedOutfitId(a_state));
	}

	// The ticks of library outfit `a_id`, its loaded pieces `a_pieces`, after a SetOutfits: those
	// of the row they are for while it holds the outfit (StoredExcluded), else Wear Now's choice
	// `a_choice` as far as `a_pieces` name them.
	std::vector<std::uint32_t> KeptTicks(const State& a_state, std::uint32_t a_id, const std::vector<std::size_t>& a_pieces, std::vector<std::uint32_t> a_choice)
	{
		return SavesTicksOf(a_state, a_id) ? StoredExcluded(a_state, a_id, a_pieces) : ExcludedAmong(a_state, a_pieces, std::move(a_choice));
	}

	// The selected outfit's pieces as edited, less those unticked: what Apply dresses them in.
	std::vector<std::size_t> ManagedWorn(const State& a_state)
	{
		return WornOf(a_state, a_state.manage.pieces, a_state.manage.excluded);
	}

	// The paired outfit (ManageForm::paired) as an index into request.existingOutfits: -1 for none,
	// or one gone from the library.
	int PairedIndex(const State& a_state)
	{
		const auto id = a_state.manage.paired.id;
		return id != 0 ? IndexOfOutfit(a_state, id) : -1;
	}

	// The outfits Wear Now gives (indices into request.existingOutfits): the selected one, and the
	// one paired with it, the base first. Contract: an outfit is selected.
	std::vector<int> ApplyIndices(const State& a_state)
	{
		const int shown = a_state.manage.outfit;
		const int paired = PairedIndex(a_state);
		if (paired < 0) {
			return { shown };
		}
		return a_state.manage.layer ? std::vector{ paired, shown } : std::vector{ shown, paired };
	}

	// The unticked armor of ApplyIndices' outfit `a_index`, the selected one's or the paired one's.
	const std::vector<std::uint32_t>& ExcludedAt(const State& a_state, int a_index)
	{
		return a_index == a_state.manage.outfit ? a_state.manage.excluded : a_state.manage.paired.excluded;
	}

	// ApplyIndices' outfit `a_index`'s loaded pieces less those unticked.
	std::vector<std::size_t> WornAt(const State& a_state, int a_index)
	{
		return a_index == a_state.manage.outfit ? ManagedWorn(a_state) : WornOf(a_state, OutfitAt(a_state, a_index).pieces, ExcludedAt(a_state, a_index));
	}

	// What the preview shows of the selected outfit: ManagedWorn; with an outfit paired, the base
	// under the layer (LayeredOver); for a layer alone over what they wear now (OverWorn), less its
	// own pieces as the library and the edits have them.
	std::vector<std::size_t> ManagedPreview(const State& a_state)
	{
		auto worn = ManagedWorn(a_state);
		if (const int paired = PairedIndex(a_state); paired >= 0) {
			const auto  other = WornAt(a_state, paired);
			const auto& form = a_state.manage;
			return form.layer ? LayeredOver(a_state, other, worn, form.keepBeneath) : LayeredOver(a_state, worn, other, OutfitAt(a_state, paired).keepBeneath);
		}
		if (!a_state.manage.layer) {
			return worn;
		}
		auto own = OutfitAt(a_state, a_state.manage.outfit).pieces;
		own.insert(own.end(), a_state.manage.pieces.begin(), a_state.manage.pieces.end());
		return OverWorn(a_state, own, worn, a_state.manage.keepBeneath);
	}

	void FillManageForm(State& a_state, int a_index)
	{
		auto& form = a_state.manage;
		form.outfit = a_index;
		a_state.error.clear();
		if (a_index < 0) {
			form.pieces.clear();
			form.excluded.clear();
			a_state.manageApplyTip.clear();
			return;
		}
		form.multi.clear();  // Contract (ManageForm::multi): an outfit shown ends a multiple selection
		const auto& outfit = OutfitAt(a_state, a_index);
		form.pieces = outfit.pieces;
		form.layer = outfit.layer;
		form.keepBeneath = outfit.keepBeneath;
		form.excluded = StoredExcluded(a_state, outfit.id, form.pieces);
		a_state.manageApplyTip = ApplyTooltip(a_state);
	}

	// The save of the selected outfit's ticks on the row they are for (SavesManageTicks), as the
	// Situations page hands a row over: that row as the window has it, the outfit leaving the
	// unticked items off there; nullopt with none selected, or nothing to save.
	std::optional<CaptureWindow::SituationSave> ManageTicksSave(const State& a_state)
	{
		const auto& form = a_state.manage;
		if (form.outfit < 0 || !SavesManageTicks(a_state)) {
			return std::nullopt;
		}
		const auto id = ManagedOutfitId(a_state);
		if (form.excluded == StoredExcluded(a_state, id, form.pieces)) {
			return std::nullopt;
		}
		if (a_state.request.member) {
			CaptureWindow::SituationSave save;
			save.memberTicks = CaptureWindow::SituationSave::MemberTicks{ .outfit = id, .excluded = form.excluded };
			return save;
		}
		const auto row = TickRow(a_state, id);
		auto       edited = a_state.request.assigned[row].row;
		OutfitRows::SetExcluded(edited, id, form.excluded);  // Contract: the row holds it (SavesManageTicks)
		CaptureWindow::SituationSave save;
		save.rows.push_back({ .situation = a_state.request.situations[row].situation, .row = std::move(edited) });
		return save;
	}

	// Hands `a_save` (ManageTicksSave) to onSituationsSave, the page keeping its look (quietSave);
	// `a_preview` is what the preview shows after the redress. Until the handler ends with
	// SetOutfits or SetError the page takes no input.
	// Contract: the handler writes the row first (the actor's rows, or group-rows.json) and changes
	// nothing for a refused or failed write; no other row and no library outfit changes (CLAUDE.md §2.1).
	void HandTicksSave(State& a_state, CaptureWindow::SituationSave a_save, std::vector<std::size_t> a_preview)
	{
		a_save.previewPieces = std::move(a_preview);
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.autosaveAt = 0.0;
		a_state.quietSave = true;
		auto onSave = a_state.request.onSituationsSave;
		SKSE::GetTaskInterface()->AddTask([onSave, save = std::move(a_save)] { onSave(save); });
	}

	bool SaveManageTicks(State& a_state)
	{
		auto save = ManageTicksSave(a_state);
		if (!save) {
			return false;
		}
		HandTicksSave(a_state, std::move(*save), ManagedPreview(a_state));
		return true;
	}

	// Shows outfit `a_index` in the right column (-1 for none) with `a_paired` selected beside it,
	// the ticks of the one shown before saved first (ManageTicksSave), the preview then showing the
	// new selection. Its ticks are `*a_excluded` as far as its pieces name them (Wear Now's choice
	// kept as it moves between the two), or with none those of the row they are for.
	void ShowManaged(State& a_state, int a_index, ManageForm::Paired a_paired, const std::vector<std::uint32_t>* a_excluded = nullptr)
	{
		auto save = ManageTicksSave(a_state);
		a_state.manage.paired = std::move(a_paired);
		FillManageForm(a_state, a_index);
		if (a_excluded && a_index >= 0) {
			a_state.manage.excluded = ExcludedAmong(a_state, a_state.manage.pieces, *a_excluded);
		}
		auto preview = a_index >= 0 ? ManagedPreview(a_state) : TickedPieces(a_state);
		a_state.autosaveAt = 0.0;
		if (save) {
			HandTicksSave(a_state, std::move(*save), std::move(preview));
		} else {
			QueuePreview(a_state, std::move(preview));
		}
	}

	// A click on outfit `a_index` in the Wardrobe page's list (docs/wardrobe-edit.md §2.1): on the
	// one the right column shows, it is let go and the paired one, if any, shown in its place; on
	// the paired one, the right column shows it, the one shown before staying selected; on any
	// other, it is selected in place of the selected one of its kind (a base or a layer), and
	// shown, the other kind's staying selected.
	void ClickManaged(State& a_state, int a_index)
	{
		a_state.manage.anchor = OutfitAt(a_state, a_index).id;
		const auto& form = a_state.manage;
		const int   paired = PairedIndex(a_state);
		if (a_index == form.outfit) {
			auto excluded = form.paired.excluded;
			ShowManaged(a_state, paired, {}, &excluded);
			return;
		}
		ManageForm::Paired shown;
		if (form.outfit >= 0) {
			shown = { ManagedOutfitId(a_state), form.excluded };
		}
		if (a_index == paired) {
			auto excluded = form.paired.excluded;
			ShowManaged(a_state, a_index, std::move(shown), &excluded);
		} else if (form.outfit >= 0 && OutfitAt(a_state, a_index).layer != form.layer) {
			ShowManaged(a_state, a_index, std::move(shown));
		} else {
			ShowManaged(a_state, a_index, form.paired);
		}
	}

	// A multiple selection (docs/memo-outfit-multi-select.md §2): Ctrl and Shift + click select
	// several outfits, as Windows lists do, and the right column then shows no outfit.

	// The outfits highlighted beside the one the right column shows (library ids): the multiple
	// selection, else the paired outfit.
	std::span<const std::uint32_t> AlsoSelected(const State& a_state)
	{
		const auto& form = a_state.manage;
		if (!form.multi.empty()) {
			return form.multi;
		}
		return form.paired.id != 0 ? std::span<const std::uint32_t>{ &form.paired.id, 1 } : std::span<const std::uint32_t>{};
	}

	// Every outfit the list shows selected (library ids): the multiple selection's, else the one
	// the right column shows and the one paired with it.
	std::vector<std::uint32_t> SelectedOutfits(const State& a_state)
	{
		const auto& form = a_state.manage;
		if (!form.multi.empty()) {
			return form.multi;
		}
		std::vector<std::uint32_t> ids;
		if (form.outfit >= 0) {
			ids.push_back(ManagedOutfitId(a_state));
		}
		if (PairedIndex(a_state) >= 0) {
			ids.push_back(form.paired.id);
		}
		return ids;
	}

	// Lets the paired outfit go, the one shown staying as ticked.
	// Contract: an outfit is shown.
	void DropPaired(State& a_state)
	{
		a_state.manage.paired = {};
		a_state.manageApplyTip = ApplyTooltip(a_state);
		QueuePreview(a_state, ManagedPreview(a_state));
	}

	// Selects the outfits `a_ids` (library ids, each once). Two or more are a multiple selection:
	// the outfit shown is let go, its ticks saved first, and the preview shows what the actor wears
	// (ShowManaged). One is a plain selection of it alone, left as ticked when it is the one shown
	// already. None lets every outfit go.
	void SelectOutfits(State& a_state, std::vector<std::uint32_t> a_ids)
	{
		auto& form = a_state.manage;
		if (a_ids.size() >= 2) {
			if (form.outfit >= 0) {
				ShowManaged(a_state, -1, {});
			}
			form.multi = std::move(a_ids);
			return;
		}
		const int index = a_ids.empty() ? -1 : IndexOfOutfit(a_state, a_ids.front());
		if (index >= 0 && index == form.outfit) {
			if (form.paired.id != 0) {
				DropPaired(a_state);
			}
			return;
		}
		form.multi.clear();
		if (index >= 0 || form.outfit >= 0) {
			ShowManaged(a_state, index, {});
		}
	}

	// Ctrl + click on outfit `a_index`: it joins the outfits selected, or leaves them. On the one
	// the right column shows it is a plain click, which lets that one go.
	void CtrlClickManaged(State& a_state, int a_index)
	{
		if (a_index == a_state.manage.outfit) {
			ClickManaged(a_state, a_index);
			return;
		}
		const auto id = OutfitAt(a_state, a_index).id;
		a_state.manage.anchor = id;
		auto ids = SelectedOutfits(a_state);
		if (std::erase(ids, id) == 0) {
			ids.push_back(id);
		}
		SelectOutfits(a_state, std::move(ids));
	}

	// Shift + click on outfit `a_index`: the rows shown from the outfit clicked last
	// (ManageForm::anchor) to it are selected in place of the selection; with no such row shown,
	// it alone.
	void ShiftClickManaged(State& a_state, int a_index)
	{
		auto&      form = a_state.manage;
		const auto id = OutfitAt(a_state, a_index).id;
		auto       ids = OutfitBrowser::RangeOf(a_state.manageBrowser, a_state.request, form.anchor, id);
		if (ids.empty()) {
			form.anchor = id;
			ids.push_back(id);
		}
		SelectOutfits(a_state, std::move(ids));
	}

	void RefillManageTicks(State& a_state)
	{
		auto& paired = a_state.manage.paired;
		if (const int index = PairedIndex(a_state); index >= 0) {
			paired.excluded = StoredExcluded(a_state, paired.id, OutfitAt(a_state, index).pieces);
		}
		FillManageForm(a_state, a_state.manage.outfit);
	}

	// --- Wardrobe categories (docs/outfit-categories.md §6) ----------------------

	constexpr const char* kNewFolderPopup = "New category";
	constexpr const char* kRemoveFolderPopup = "Remove category?";

	// Category `a_folder` as the request has it; nullptr for none (0) or one gone.
	const CaptureWindow::FolderInfo* FolderOf(const State& a_state, std::uint32_t a_folder)
	{
		const auto& folders = a_state.request.folders;
		const auto  found = std::ranges::find(folders, a_folder, &CaptureWindow::FolderInfo::id);
		return a_folder != 0 && found != folders.end() ? &*found : nullptr;
	}

	// Why the trimmed name `a_name` cannot be category `a_self`'s (0 for a new one), or empty:
	// another category has it (ASCII case ignored), or it is None or Uncategorized as shown, as
	// Library refuses it. Empty for an empty name, which the field's hint asks for.
	std::string FolderNameProblem(const State& a_state, std::string_view a_name, std::uint32_t a_self)
	{
		if (a_name.empty()) {
			return {};
		}
		for (const auto& folder : a_state.request.folders) {
			if (folder.id != a_self && ExampleMod::CaseInsensitiveEqual(folder.name, a_name)) {
				return Strings::Format(Text::kCategoryNameTaken, a_name);
			}
		}
		for (const auto reserved : { Text::kCategoryNone, Text::kUncategorized }) {
			if (ExampleMod::CaseInsensitiveEqual(Strings::Get(reserved), a_name)) {
				return Strings::Format(Text::kCategoryNameReserved, a_name);
			}
		}
		return {};
	}

	// Whether the category editor's name can be kept: not empty, and no FolderNameProblem.
	bool FolderNameKeeps(const State& a_state)
	{
		const auto name = Trimmed(a_state.folderForm.name.data());
		return !name.empty() && FolderNameProblem(a_state, name, a_state.folderForm.folder).empty();
	}

	void SetFolderName(State& a_state, const std::string& a_name)
	{
		auto& name = a_state.folderForm.name;
		name.fill('\0');
		std::strncpy(name.data(), a_name.c_str(), kNameCapacity - 1);
	}

	void FillFolderForm(State& a_state, std::uint32_t a_folder)
	{
		auto&       form = a_state.folderForm;
		const auto* folder = FolderOf(a_state, a_folder);
		form.folder = folder ? a_folder : 0;
		SetFolderName(a_state, folder ? folder->name : std::string{});
		form.icon = folder ? folder->icon : std::string{ OutfitIcons::kDefaultKey };
	}

	void RefreshFolderForm(State& a_state, const std::vector<CaptureWindow::FolderInfo>& a_before)
	{
		const auto  folder = a_state.folderForm.folder;
		const auto* now = FolderOf(a_state, folder);
		const auto  before = std::ranges::find(a_before, folder, &CaptureWindow::FolderInfo::id);
		if (!now || before == a_before.end() || before->name != now->name || before->icon != now->icon) {
			FillFolderForm(a_state, folder);
		}
	}

	// A name typed that cannot be kept (empty, another category's, None or Uncategorized) gives
	// way to the category's own, with no message: as the editor is left.
	void SettleFolderName(State& a_state)
	{
		if (const auto* folder = FolderOf(a_state, a_state.folderForm.folder); folder && !FolderNameKeeps(a_state)) {
			SetFolderName(a_state, folder->name);
		}
	}

	// What the editor has to save: the name as typed, or the category's own while that cannot be
	// kept, and the icon; nullopt when neither changed or no category is edited.
	std::optional<CaptureWindow::FolderEdit> FolderEditOf(const State& a_state)
	{
		const auto& form = a_state.folderForm;
		const auto* folder = FolderOf(a_state, form.folder);
		if (!folder) {
			return std::nullopt;
		}
		auto name = FolderNameKeeps(a_state) ? Trimmed(form.name.data()) : folder->name;
		if (name == folder->name && form.icon == folder->icon) {
			return std::nullopt;
		}
		return CaptureWindow::FolderEdit{ .folder = form.folder, .name = std::move(name), .icon = form.icon };
	}

	// Contract: the handler writes outfits.json first and changes nothing on a refused or failed
	// write (CLAUDE.md §2.1).
	bool SaveFolderEdits(State& a_state)
	{
		if (!a_state.request.onFolderUpdate) {
			return false;
		}
		SettleFolderName(a_state);
		auto edit = FolderEditOf(a_state);
		if (!edit) {
			return false;
		}
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.autosaveAt = 0.0;
		a_state.quietSave = true;
		auto onUpdate = a_state.request.onFolderUpdate;
		SKSE::GetTaskInterface()->AddTask([onUpdate, edit = std::move(*edit)] { onUpdate(edit); });
		return true;
	}

	// Leaves the category editor, its edits saved first; the right column shows an outfit's form
	// again.
	void CloseFolderEditor(State& a_state)
	{
		if (a_state.folderForm.folder == 0) {
			return;
		}
		SaveFolderEdits(a_state);
		a_state.autosaveAt = 0.0;
		FillFolderForm(a_state, 0);
	}

	// Opens the category editor on `a_folder`, the one open before saved and left first.
	// Contract: no outfit is selected: its edits were saved or given up first.
	void OpenFolderEditor(State& a_state, std::uint32_t a_folder)
	{
		if (a_state.folderForm.folder == a_folder) {
			return;
		}
		CloseFolderEditor(a_state);
		FillFolderForm(a_state, a_folder);
	}

	// Each hands its write to the Request's handler; until the handler ends with SetOutfits or
	// SetError the page is greyed.
	// Contract: the handlers write outfits.json first and change nothing on a refused or failed
	// write (CLAUDE.md §2.1).
	void RequestFolderCreate(State& a_state)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		auto onCreate = a_state.request.onFolderCreate;
		SKSE::GetTaskInterface()->AddTask([onCreate, name = Trimmed(a_state.folderForm.newName.data()), icon = a_state.folderForm.newIcon] { onCreate(name, icon); });
	}

	void RequestFolderRemove(State& a_state)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.autosaveAt = 0.0;  // its edits go with it
		auto onRemove = a_state.request.onFolderRemove;
		SKSE::GetTaskInterface()->AddTask([onRemove, folder = a_state.folderForm.folder] { onRemove(folder); });
	}

	// RefillManageForm's paired outfit: it stays while it is in the library and of the other kind
	// than the selected one, its ticks as KeptTicks has them; with none selected now (it was
	// removed) the right column shows it.
	void RefillPaired(State& a_state)
	{
		auto&      form = a_state.manage;
		const int  index = PairedIndex(a_state);
		const auto paired = std::exchange(form.paired, {});
		if (index < 0 || (form.outfit >= 0 && OutfitAt(a_state, index).layer == form.layer)) {
			return;
		}
		const auto& pieces = OutfitAt(a_state, index).pieces;
		auto        excluded = KeptTicks(a_state, paired.id, pieces, paired.excluded);
		if (form.outfit >= 0) {
			form.paired = { paired.id, std::move(excluded) };
			return;
		}
		FillManageForm(a_state, index);
		form.excluded = std::move(excluded);
	}

	void RefillManageForm(State& a_state, int a_index, bool a_keepEdits, bool a_showFolder, bool a_sameOutfit)
	{
		auto kept = a_state.manage;
		FillManageForm(a_state, a_index);
		if (a_keepEdits && a_index >= 0 && kept.outfit >= 0) {
			kept.outfit = a_index;
			a_state.manage = std::move(kept);
		} else {
			auto& form = a_state.manage;
			if (a_sameOutfit && a_index >= 0 && kept.outfit >= 0) {
				form.excluded = KeptTicks(a_state, ManagedOutfitId(a_state), form.pieces, std::move(kept.excluded));
			}
			RefillPaired(a_state);
		}
		if (a_state.manage.outfit >= 0) {
			a_state.manageApplyTip = ApplyTooltip(a_state);  // the pair as it is now
		}
		if (a_showFolder && a_index >= 0 && OutfitBrowser::OpenFolder(a_state.manageBrowser, OutfitAt(a_state, a_index).folder)) {
			RememberCollapsed(a_state);
		}
		// A multiple selection keeps the outfits still in the library, and ends with fewer than two.
		auto& multi = a_state.manage.multi;
		std::erase_if(multi, [&a_state](std::uint32_t a_id) { return IndexOfOutfit(a_state, a_id) < 0; });
		if (multi.size() < 2) {
			multi.clear();
		}
	}

	// New category: the icon (Choose icon, with no colour, over the popup) and the name, then
	// Create (Enter with a name no category has) / Cancel (Escape). Returns true on Create; the
	// name and the icon are FolderForm::newName and newIcon.
	bool DrawNewFolderPopup(State& a_state)
	{
		if (!BeginModal(kNewFolderPopup)) {
			return false;
		}
		auto& form = a_state.folderForm;
		auto& name = form.newName;
		ImGui::TextUnformatted(Strings::Get(Text::kNameNewCategory));
		const auto              problem = FolderNameProblem(a_state, Trimmed(name.data()), 0);
		const OutfitIcons::Icon icon{ .key = form.newIcon };
		bool                    iconClicked = false;
		const bool              enter = DrawNameField(a_state, name, &icon, &iconClicked, Strings::Get(Text::kCategoryNameHint), false, problem, Strings::Get(Text::kCategoryIcon), true);
		// Escape over Choose icon closes that alone (DrawIconPopup), not this popup too.
		const bool picking = ImGui::IsPopupOpen(kIconPopup);
		BeginButtonRow({ Strings::Get(Text::kCreate), Strings::Get(Text::kCancel) });
		const bool  typed = !Trimmed(name.data()).empty();
		const char* reason = problem.empty() ? nullptr : problem.c_str();
		const bool  create = ReasonButton(Strings::Get(Text::kCreate), typed ? reason : kNeedName) || enter;
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || (!picking && ImGui::IsKeyPressed(ImGuiKey_Escape, false));
		EndButtonRow();
		if (create || cancel) {
			QueueMenuSound(create ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		if (iconClicked) {
			QueueMenuSound(kOkSound);
			a_state.iconPicker = { .pick = icon };
			ImGui::OpenPopup(kIconPopup);
		}
		if (const auto picked = DrawIconPopup(a_state, true, false)) {
			form.newIcon = picked->key;
		}
		ImGui::EndPopup();
		return create;
	}

	// `Remove Guards?` (the name after its icon), `Its outfits become uncategorized.`; Remove /
	// Cancel (Escape). Returns true on Remove.
	bool DrawRemoveFolderPopup(const State& a_state)
	{
		if (!BeginModal(kRemoveFolderPopup)) {
			return false;
		}
		const auto* folder = FolderOf(a_state, a_state.folderForm.folder);
		if (!folder) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return false;
		}
		RunLine(Text::kRemoveCategoryQuestion, { { .text = folder->name.c_str(), .rowIconKey = folder->icon, .isName = true } });
		ImGui::TextUnformatted(Strings::Get(Text::kCategoryOutfitsUncategorized));
		BeginButtonRow({ Strings::Get(Text::kRemove), Strings::Get(Text::kCancel) });
		const bool remove = Theme::Button(Strings::Get(Text::kRemove));
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (remove || cancel) {
			QueueMenuSound(remove ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return remove;
	}

	// What the category editor's frame left for the page.
	struct FolderEditorResult
	{
		bool changed = false;    // its name or icon was edited: a save is due (ScheduleAutosave)
		bool holdsSave = false;  // the name is being typed, or cannot be kept: no save now
		bool icon = false;       // the icon field was clicked (Choose icon)
		bool remove = false;     // Remove was clicked
	};

	// The page's right column while a category is edited: its icon (Choose icon, in the text
	// colour) and name, red with the reason under it while the name cannot be kept, then its count
	// line with Remove at its right end.
	FolderEditorResult DrawFolderEditor(State& a_state)
	{
		FolderEditorResult      result;
		auto&                   form = a_state.folderForm;
		const auto              before = form.name;
		const auto              problem = FolderNameProblem(a_state, Trimmed(form.name.data()), form.folder);
		const OutfitIcons::Icon icon{ .key = form.icon };
		DrawNameField(a_state, form.name, &icon, &result.icon, Strings::Get(Text::kCategoryNameHint), false, problem, Strings::Get(Text::kCategoryIcon), true);
		// With no problem shown, the field is the last item.
		result.holdsSave = !FolderNameKeeps(a_state) || (problem.empty() && ImGui::IsItemActive());
		result.changed = form.name != before;
		Theme::AfterFieldGap();
		const auto count = std::ranges::count(a_state.request.existingOutfits, form.folder, &CaptureWindow::ExistingOutfit::folder);
		Theme::CountText(Strings::Format(count == 1 ? Text::kCategoryOutfitsCountOne : Text::kCategoryOutfitsCount, count).c_str(), false);
		ImGui::BeginDisabled(!a_state.request.onFolderRemove);
		result.remove = Theme::LineLink(Theme::LinkIcon::kMinus, Strings::Get(Text::kRemove));
		ImGui::EndDisabled();
		return result;
	}

	enum class ManageFormClick
	{
		kNone,
		kEdit,
		kDuplicate,
		kRemove
	};

	// The Edit page's line under its links while the outfit holds pieces that are not loaded: the
	// warning mark and how many (hovered, the pieces under their plugin's name), then Clean Up,
	// greyed without Request::onEditSave. Returns true when Clean Up is clicked.
	bool DrawUnloadedLine(const State& a_state, const CaptureWindow::ExistingOutfit& a_outfit)
	{
		const auto count = a_outfit.unloadedPieces;
		if (Theme::WarningCountText(Strings::Format(count == 1 ? Text::kItemNotLoadedOne : Text::kItemsNotLoadedMany, count).c_str())) {
			Theme::BeginTooltip();
			DrawUnloadedPieces(a_outfit.unloaded);
			Theme::EndTooltip();
		}
		ImGui::BeginDisabled(!a_state.request.onEditSave);
		const bool clicked = Theme::InlineLink(Strings::Get(Text::kCleanUp));
		ImGui::EndDisabled();
		return clicked;
	}

	const char* ApplyReason(const State& a_state);
	TextRuns    ManageApplyRuns(const State& a_state);

	// The help of the Items for label: what the ticks choose, and whom they change, or while the
	// row they are for does not hold the outfit (SavesManageTicks) that Wear Now (on a group Apply
	// to #{Name}) sets them. Contract: an outfit is selected.
	std::string ManageTicksHelp(const State& a_state)
	{
		const auto& name = a_state.request.actorName;
		const bool  group = a_state.request.groupTarget;
		if (SavesManageTicks(a_state)) {
			if (a_state.request.member) {
				return Strings::Format(Text::kItemsForHelpMember, name);  // for now: they stay the group's
			}
			return group ? std::string{ Strings::Get(Text::kItemsForHelpGroup) } : Strings::Format(Text::kItemsForHelp, name);
		}
		return Strings::Format(group ? Text::kItemsForHelpApply : Text::kItemsForHelpWearNow, name);
	}

	// Edit... centred, Duplicate at that line's left end and Remove at its right end, as the Groups
	// page's, each needing its Request handler (onEditSave, onManageDuplicate, onManageRemove);
	// Edit... is greyed too, with why on hover, for an outfit with no item loaded, which has
	// nothing the Edit page could list. Returns what was clicked.
	ManageFormClick DrawManageFormButtons(const State& a_state)
	{
		const char* editLabel = Strings::Get(Text::kEditOutfit);
		BeginButtonRow({ editLabel });
		const bool noneLoaded = OutfitAt(a_state, a_state.manage.outfit).pieces.empty();
		ImGui::BeginDisabled(!a_state.request.onEditSave);
		const bool edit = ReasonButton(editLabel, ReasonIf(noneLoaded, Strings::Get(Text::kEditNoneLoaded)), Strings::Get(Text::kEditOutfitTip));
		ImGui::EndDisabled();
		ImGui::BeginDisabled(!a_state.request.onManageRemove);
		const bool remove = Theme::LineLink(Theme::LinkIcon::kMinus, Strings::Get(Text::kRemove));
		ImGui::EndDisabled();
		ImGui::BeginDisabled(!a_state.request.onManageDuplicate);
		const bool duplicate = Theme::LeftLineLink(Theme::LinkIcon::kCopy, Strings::Get(Text::kDuplicateOutfit));
		ImGui::EndDisabled();
		if (ImGui::IsItemHovered()) {
			Theme::Tooltip(Strings::Get(Text::kDuplicateOutfitTip));
		}
		if (duplicate) {
			return ManageFormClick::kDuplicate;
		}
		if (remove) {
			return ManageFormClick::kRemove;
		}
		return edit ? ManageFormClick::kEdit : ManageFormClick::kNone;
	}

	// Right column (docs/wardrobe-edit.md §2.1): the selected outfit's icon and name, then under
	// `Items for #{Name}` its pieces, ticked as the row they are for leaves them (a tick puts the
	// preview right, and is saved shortly after the last one while that row holds the outfit,
	// SaveManageTicks), over the count line; then DrawManageFormButtons. Wear Now goes under it, in
	// the page's button row (DrawWearNowButton). With no outfit selected, a hint alone. Returns
	// what was clicked; the page opens the popups in its own ID scope.
	ManageFormClick DrawManageForm(State& a_state)
	{
		auto& form = a_state.manage;
		if (!DrawSelectedName(a_state, form.outfit, kNeedOutfit)) {
			return ManageFormClick::kNone;
		}
		Theme::AfterFieldGap();
		Theme::LabelText(Strings::Format(Text::kItemsForLabel, a_state.request.actorName).c_str());
		const bool helpHovered = Theme::LabelHelpMark();
		if (FocusStandIn("##itemsHelp") || helpHovered) {
			DrawHelpTooltip(ManageTicksHelp(a_state).c_str());
		}
		// Under the list, its count line and the buttons' row; ListBottom keeps room for the page's
		// button row, Wear Now's.
		Theme::PushSmallFont();
		const float lines = ImGui::GetTextLineHeightWithSpacing();
		Theme::PopSmallFont();
		const float under = lines + ButtonRowGap() + Theme::ButtonHeight() + ImGui::GetStyle().ItemSpacing.y;
		if (DrawPieceChoices(a_state, form.pieces, form.excluded, ListBottom() - under, ManagedOutfitId(a_state))) {
			QueuePreview(a_state, ManagedPreview(a_state));
			if (SavesManageTicks(a_state)) {
				ScheduleAutosave(a_state);
			}
		}
		Theme::CountText(Strings::Format(Text::kItemsSelected, ManagedWorn(a_state).size(), form.pieces.size()).c_str(), false);
		return DrawManageFormButtons(a_state);
	}

	// What the multiple selection's form left for the page.
	struct SeveralFormResult
	{
		std::optional<std::uint32_t> folder;          // the Category field's choice, another than the one they are all in: Request::folders' id, 0 for Uncategorized
		bool                         remove = false;  // Remove was clicked
	};

	// The multiple selection's Category field (docs/memo-outfit-multi-select.md §4), only while
	// there is a category: the one every selected outfit is listed in, or (Mixed) while they
	// differ; its choices the categories in their order, then Uncategorized. Returns the choice of
	// another category than the one they are all in. Greyed without Request::onOutfitPlace.
	std::optional<std::uint32_t> DrawSeveralCategory(const State& a_state)
	{
		const auto& multi = a_state.manage.multi;
		const auto& folders = a_state.request.folders;
		if (folders.empty() || multi.empty()) {
			return std::nullopt;
		}
		std::optional<std::uint32_t> common = ListedFolderOf(a_state, multi.front());
		if (std::ranges::any_of(multi, [&](std::uint32_t a_outfit) { return ListedFolderOf(a_state, a_outfit) != *common; })) {
			common.reset();
		}
		const auto nameOf = [&](std::uint32_t a_folder) {
			const auto* folder = FolderOf(a_state, a_folder);
			return folder ? folder->name.c_str() : Strings::Get(Text::kUncategorized);
		};
		std::optional<std::uint32_t> choice;
		const auto                   row = [&](std::uint32_t a_folder) {
			bool chosen = common == a_folder;
			ImGui::PushID(static_cast<int>(a_folder));
			if (Theme::DropdownRow(nameOf(a_folder), &chosen, false)) {
				QueueMenuSound(kFocusSound);
				if (common != a_folder) {
					choice = a_folder;
				}
				ImGui::CloseCurrentPopup();
			}
			ImGui::PopID();
		};
		const Theme::FieldStyle style{};
		Theme::LabelText(Strings::Get(Text::kCategoryField));
		ImGui::BeginDisabled(!a_state.request.onOutfitPlace);
		ImGui::SetNextItemWidth(-FLT_MIN);
		const bool open = Theme::BeginCombo("##severalCategory", ImGuiComboFlags_HeightLarge, style);
		if (open) {
			for (const auto& folder : folders) {
				row(folder.id);
			}
			row(0);
		}
		Theme::EndCombo(open, common ? nameOf(*common) : Strings::Get(Text::kCategoryMixed), style);
		ImGui::EndDisabled();
		return choice;
	}

	// The right column for a multiple selection, in place of an outfit's form
	// (docs/memo-outfit-multi-select.md §3): how many outfits are selected, with Remove at that
	// line's right end (greyed without Request::onManageRemove), then the Category field.
	SeveralFormResult DrawSeveralForm(const State& a_state)
	{
		SeveralFormResult result;
		Theme::LabelText(Strings::Format(Text::kOutfitsSelected, a_state.manage.multi.size()).c_str());
		ImGui::BeginDisabled(!a_state.request.onManageRemove);
		result.remove = Theme::LabelLineLink(Theme::LinkIcon::kMinus, Strings::Get(Text::kRemove));
		ImGui::EndDisabled();
		result.folder = DrawSeveralCategory(a_state);
		return result;
	}

	// The Category field's choice: the selected outfits go into category `a_folder` (0 for none),
	// those not there already last, as a drop of them on it (RequestListDrop), written at once.
	void RequestSeveralFolder(State& a_state, std::uint32_t a_folder)
	{
		if (a_state.status != Status::kEditing || !a_state.request.onOutfitPlace || a_state.manage.multi.empty()) {
			return;
		}
		RequestListDrop(a_state, ListDrop{ .outfits = a_state.manage.multi, .folder = a_folder });
	}

	// Wear Now (on a group Apply to #{Name}, ManageApplyRuns) as wide as its cell, while an outfit
	// is selected and its form shown, which needs Request::onManageApply (ApplyReason). Returns
	// true when clicked.
	bool DrawWearNowButton(State& a_state)
	{
		if (a_state.manage.outfit < 0 || a_state.folderForm.folder != 0) {
			return false;
		}
		const auto runs = ManageApplyRuns(a_state);
		ImGui::BeginDisabled(!a_state.request.onManageApply);
		Theme::SetNextButtonWidth(ImGui::GetContentRegionAvail().x);
		const bool wear = ReasonButton(a_state.manageApplyLabel.c_str(), ApplyReason(a_state), a_state.manageApplyTip.c_str(), Theme::HeadingIcon::kDressedForm, nullptr,
			runs.Parts());
		ImGui::EndDisabled();
		return wear;
	}

	// Wear Now (on a group Apply to #{Name}) changes what the actor wears now
	// (docs/wardrobe-edit.md §2.3): the outfit goes to one row, the situation outfit they wear when
	// the user agrees, else the Default (row 0).

	// The library outfit of one kind the actor wears now: their outfit (Request::wornOutfit), or
	// with `a_layer` the layer over it (Request::wornLayer); 0 for none.
	std::uint32_t WornOfKind(const State& a_state, bool a_layer)
	{
		return a_layer ? a_state.request.wornLayer : a_state.request.wornOutfit;
	}

	// The row of the situation the actor wears a library outfit, Nothing or a row's items for now
	// (Request::wornFor), or nullopt: they wear the Default, nothing of Livery's, or a situation
	// removed since. With `a_layer`, the situation their layer is from (Request::wornLayerFor),
	// or while they wear no layer, the one their outfit is worn for: a layer given there goes
	// over it. On a group it is the row its preview wears on the actor in view.
	std::optional<std::size_t> WornSituationRow(const State& a_state, bool a_layer)
	{
		const auto& request = a_state.request;
		auto        situation = request.wornFor;
		if (a_layer && request.wornLayer != 0 && request.wornLayerFor) {
			situation = *request.wornLayerFor;
		}
		if (situation == Situations::Situation::kDefault) {
			return std::nullopt;
		}
		const auto found = std::ranges::find(request.situations, situation, &CaptureWindow::SituationInfo::situation);
		if (found == request.situations.end()) {
			return std::nullopt;
		}
		return static_cast<std::size_t>(found - request.situations.begin());
	}

	std::optional<std::size_t> OfferedRow(const State& a_state, std::uint32_t a_outfit, bool a_layer)
	{
		const auto row = WornSituationRow(a_state, a_layer);
		// A new outfit (0) is never the one worn, though a row's items read as 0 too (WornOfKind).
		return row && (a_outfit == 0 || WornOfKind(a_state, a_layer) != a_outfit) ? row : std::nullopt;
	}

	std::size_t DirectApplyRow(const State& a_state, bool a_layer)
	{
		return WornSituationRow(a_state, a_layer).value_or(0);
	}

	bool ApplyAsksFirst(const State& a_state, std::uint32_t a_outfit, bool a_layer)
	{
		return OfferedRow(a_state, a_outfit, a_layer) || (DirectApplyRow(a_state, a_layer) == 0 && IsTaken(a_state, 0, a_outfit, a_layer));
	}

	// Apply's tooltip: Wear Now's `Have A wear B now.` (an NPC whose 3D is not loaded: they
	// change into it when next met), or on a group the row it gives the outfit, which dresses
	// nobody here; with an outfit paired, `Have A wear B with C over it now.` (on a group that it
	// gives both, the popup naming the rows). Contract: an outfit is selected.
	std::string ApplyTooltip(const State& a_state)
	{
		const auto& request = a_state.request;
		const auto& name = request.actorName;
		const auto& outfit = OutfitAt(a_state, a_state.manage.outfit).name;
		if (const int paired = PairedIndex(a_state); paired >= 0) {
			if (request.groupTarget) {
				return Strings::Format(Text::kWardrobeApplyBoth, name);
			}
			const auto& other = OutfitAt(a_state, paired).name;
			const bool  layer = a_state.manage.layer;
			return Strings::Format(request.unloaded ? Text::kWearNowBothAwayTip : Text::kWearNowBothTip, name, layer ? other : outfit, layer ? outfit : other);
		}
		if (!request.groupTarget) {
			return Strings::Format(request.unloaded ? Text::kWearNowAwayTip : Text::kWearNowTip, name, outfit);
		}
		const bool layer = a_state.manage.layer;
		const auto row = OfferedRow(a_state, ManagedOutfitId(a_state), layer).value_or(DirectApplyRow(a_state, layer));
		return row != 0 ? Strings::Format(Text::kWardrobeApplyFor, name, RowName(a_state, row)) : Strings::Format(Text::kWardrobeApplyGroup, name);
	}

	// Whether Apply would change nothing for ApplyIndices' outfit `a_index`: the actor wears it
	// now, every piece Livery put on still on them (a piece taken back in the trade menu is not:
	// Apply puts a copy on) and nothing else worn (Apply takes it off), for the Default or a
	// situation not removed, the row Apply would give it again, with the items that row leaves
	// off unticked. Never while the Dress page's ticks left them with nothing on for now
	// (Request::undressedForNow): Apply puts the outfit on again.
	bool WearsAsIs(const State& a_state, int a_index)
	{
		const auto& request = a_state.request;
		const auto& outfit = OutfitAt(a_state, a_index);
		const bool  layer = outfit.layer;
		if (WornOfKind(a_state, layer) != outfit.id || request.piecesNotWorn > 0 || request.extraWorn > 0 || request.undressedForNow) {
			return false;
		}
		const auto& pieces = a_index == a_state.manage.outfit ? a_state.manage.pieces : outfit.pieces;
		if (ExcludedAt(a_state, a_index) != StoredExcluded(a_state, outfit.id, pieces)) {
			return false;
		}
		const auto wornFor = layer ? request.wornLayerFor.value_or(Situations::Situation::kDefault) : request.wornFor;
		return wornFor == Situations::Situation::kDefault || WornSituationRow(a_state, layer).has_value();
	}

	// WearsAsIs every outfit Wear Now gives. Contract: an outfit is selected.
	bool WearsManagedAsIs(const State& a_state)
	{
		return std::ranges::all_of(ApplyIndices(a_state), [&a_state](int a_index) { return WearsAsIs(a_state, a_index); });
	}

	// Why Wear Now (on a group Apply to #{Name}) is greyed, or nullptr: it needs an outfit, and the
	// one paired with it, with a piece loaded that the actor does not both wear as ticked already.
	const char* ApplyReason(const State& a_state)
	{
		const auto& form = a_state.manage;
		if (form.outfit < 0) {
			return kNeedOutfit;
		}
		const int paired = PairedIndex(a_state);
		if (form.pieces.empty() || (paired >= 0 && OutfitAt(a_state, paired).pieces.empty())) {
			return kNoLoadedPiece;
		}
		return ReasonIf(WearsManagedAsIs(a_state), kWornAlready);
	}

	// While the link just drawn is greyed: its focus stand-in `a_id` (FocusStandIn), and its
	// reason `a_reason` on hover (`a_hovered`, read before EndDisabled) or focus.
	// Contract: right after the link's EndDisabled, before any other item, so the stand-in takes
	// its place and the tooltip is not drawn faded.
	// Apply to #{Group}'s label as a button draws it (Theme::Button(id, parts)): the group's name
	// after the Groups tab's people, as the window names a group elsewhere, and no dressed form,
	// since it dresses nobody; no parts for Wear Now, drawn as its label after the dressed form.
	TextRuns ManageApplyRuns(const State& a_state)
	{
		if (!a_state.request.groupTarget) {
			return {};
		}
		return RunsOf(Text::kApplyToActor, { GroupRun(a_state.request.actorName, a_state.request.groupColor) });
	}

	void OpenEditPage(State& a_state);

	// A Wardrobe page outfit Wear Now gives (ApplyIndices' `a_index`) as its Apply popup names it.
	ApplySubject SubjectAt(const State& a_state, int a_index)
	{
		const auto& outfit = OutfitAt(a_state, a_index);
		// On a group it gives a row and dresses nobody, so it keeps Apply.
		return { .name = outfit.name,
			.icon = outfit.icon,
			.id = outfit.id,
			.applyLabel = Strings::Get(a_state.request.groupTarget ? Text::kApply : Text::kWearNow),
			.layer = outfit.layer };
	}

	// An Apply question's text by what is saved first: `a_texts` holds the forms with nothing,
	// the outfit (`Create A, then ...?`) and the changes (`Save changes and ...?`) saved first.
	Text QuestionFor(ApplySubject::SaveFirst a_first, const std::array<Text, 3>& a_texts)
	{
		switch (a_first) {
		case ApplySubject::SaveFirst::kCreate:
			return a_texts[1];
		case ApplySubject::SaveFirst::kEdits:
			return a_texts[2];
		case ApplySubject::SaveFirst::kNothing:
			break;
		}
		return a_texts[0];
	}

	// The question of Apply's popup for offered row `a_row`: random off `Make A their new
	// Town outfit?` (B leaves the row), random on `Add A to their Town outfits and dress them
	// in it?`, or with A on that list already `Switch to A for Town?`; with something saved
	// first `Save changes and make A ...?` (`Create A, then make it ...?`). Adding and dressing
	// are two steps, so with something saved first the three read as a list.
	void DrawOfferQuestion(const State& a_state, const ApplySubject& a_subject, std::size_t a_row)
	{
		const auto& row = a_state.request.assigned[a_row].row;
		auto        texts = std::array{ Text::kOfferAdd, Text::kOfferAddCreate, Text::kOfferAddEdits };
		if (!row.random && !a_subject.layer) {
			texts = { Text::kOfferMake, Text::kOfferMakeCreate, Text::kOfferMakeEdits };
		} else if (!row.random) {
			// A layer takes the place of the row's layer, or goes over its outfit with none.
			texts = IsTaken(a_state, a_row, a_subject.id, true) ? std::array{ Text::kOfferLayer, Text::kOfferLayerCreate, Text::kOfferLayerEdits } :
			                                                      std::array{ Text::kOfferOver, Text::kOfferOverCreate, Text::kOfferOverEdits };
		} else if (OutfitRows::Holds(row, a_subject.id)) {
			texts = { Text::kOfferSwitch, Text::kOfferSwitchCreate, Text::kOfferSwitchEdits };
		}
		RunLine(QuestionFor(a_subject.saveFirst, texts), { OutfitRun(a_subject.name, a_subject.icon, a_subject.layer), RowRun(a_state, a_row) });
	}

	bool DrawApplyPopupButtons(const char* a_label)
	{
		BeginButtonRow({ a_label, Strings::Get(Text::kCancel) });
		const bool apply = Theme::Button(a_label);
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (apply || cancel) {
			QueueMenuSound(apply ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		return apply;
	}

	void DrawWearingLine(const State& a_state, const ApplySubject& a_subject, std::size_t a_row)
	{
		const auto& request = a_state.request;
		const bool  random = request.assigned[a_row].row.random && WornOfKind(a_state, a_subject.layer && request.wornLayer != 0) != 0;
		const auto& wearer = request.groupTarget && !request.actorSummary.previewingOn.empty() ? request.actorSummary.previewingOn : request.actorName;
		RunLine(random ? Text::kWearingOneOf : Text::kWearingFor, { TextRun(wearer.c_str()), WornOutfitRun(a_state, a_subject.layer), RowRun(a_state, a_row) });
	}

	// The lines of Apply's popup when it offers row `a_row`, the situation the actor wears another
	// outfit for now: the wearer's line (DrawWearingLine), the question (DrawOfferQuestion), the
	// lines of what is saved first, `This replaces items that are not a saved outfit.` when a base
	// takes the row's items' place. The Default is set from here only while it is in effect; the
	// Situations page sets it otherwise.
	// Contract: the replaced items are named here, before Yes (CLAUDE.md §2.1).
	void DrawOfferLines(const State& a_state, const ApplySubject& a_subject, std::size_t a_row)
	{
		const auto& row = a_state.request.assigned[a_row].row;
		DrawWearingLine(a_state, a_subject, a_row);
		DrawOfferQuestion(a_state, a_subject, a_row);
		if (a_subject.drawSaveLines) {
			a_subject.drawSaveLines(a_state);
		}
		if (!a_subject.layer && !row.pieces.empty()) {
			RunLine(Text::kThisReplaces, { TextRun(Strings::Get(Text::kItemsNotSaved)) });
		}
	}

	// Apply's popup when it offers row `a_row` (DrawOfferLines), then Yes and Cancel. Returns
	// `a_row` on Yes.
	std::optional<std::size_t> DrawOfferPopupBody(const State& a_state, const ApplySubject& a_subject, std::size_t a_row)
	{
		DrawOfferLines(a_state, a_subject, a_row);
		return DrawApplyPopupButtons(Strings::Get(Text::kYes)) ? std::optional<std::size_t>(a_row) : std::nullopt;
	}

	// The lines of Apply's popup with no row offered: `Set A as #{Name}'s Default?`, or with
	// something saved first `Save changes and set A ...?` (`Create A, then set it ...?`) and its
	// lines; `This replaces B.` when the Default holds one. Only a replaced Default opens it for a
	// base (ApplyAsksFirst), so the row is the Default but for a layer.
	// Contract: the replaced outfit is named here, before Apply (CLAUDE.md §2.1).
	void DrawDirectLines(const State& a_state, const ApplySubject& a_subject)
	{
		const auto& name = a_state.request.actorName;
		const auto  row = DirectApplyRow(a_state, a_subject.layer);
		if (a_subject.layer) {
			// A layer goes over the row's outfit: `Wear A over their Default outfit?`
			const auto texts = std::array{ Text::kOfferOver, Text::kOfferOverCreate, Text::kOfferOverEdits };
			RunLine(QuestionFor(a_subject.saveFirst, texts), { OutfitRun(a_subject.name, a_subject.icon, a_subject.layer), RowRun(a_state, row) });
		} else if (a_state.request.groupTarget) {
			// `Set A as the Default outfit for Bandits?`, for any row: no possessive of a group's name.
			const auto texts = std::array{ Text::kApplyAsGroup, Text::kApplyAsGroupCreate, Text::kApplyAsGroupEdits };
			RunLine(QuestionFor(a_subject.saveFirst, texts), { OutfitRun(a_subject.name, a_subject.icon, a_subject.layer), RowRun(a_state, row), TextRun(name.c_str()) });
		} else {
			const auto texts = std::array{ Text::kApplyAs, Text::kApplyAsCreate, Text::kApplyAsEdits };
			RunLine(QuestionFor(a_subject.saveFirst, texts), { OutfitRun(a_subject.name, a_subject.icon, a_subject.layer), TextRun(name.c_str()), RowRun(a_state, row) });
		}
		if (a_subject.drawSaveLines) {
			a_subject.drawSaveLines(a_state);
		}
		if (row == 0 && IsTaken(a_state, 0, a_subject.id, a_subject.layer)) {
			RunLine(Text::kThisReplaces, { HeldOutfitRun(a_state, 0, a_subject.layer) });
		}
	}

	// Apply's popup with no row offered (DrawDirectLines), then `a_subject.applyLabel` and Cancel.
	// Returns the row (DirectApplyRow) on the first.
	std::optional<std::size_t> DrawDirectApplyPopupBody(const State& a_state, const ApplySubject& a_subject)
	{
		DrawDirectLines(a_state, a_subject);
		const auto row = DirectApplyRow(a_state, a_subject.layer);
		return DrawApplyPopupButtons(a_subject.applyLabel.c_str()) ? std::optional<std::size_t>(row) : std::nullopt;
	}

	std::optional<std::size_t> DrawApplyPopupBody(const State& a_state, const ApplySubject& a_subject)
	{
		const auto offered = OfferedRow(a_state, a_subject.id, a_subject.layer);
		return offered ? DrawOfferPopupBody(a_state, a_subject, *offered) : DrawDirectApplyPopupBody(a_state, a_subject);
	}

	void DrawApplyLines(const State& a_state, const ApplySubject& a_subject)
	{
		if (const auto offered = OfferedRow(a_state, a_subject.id, a_subject.layer)) {
			DrawOfferLines(a_state, a_subject, *offered);
		} else {
			DrawDirectLines(a_state, a_subject);
		}
	}

	void DrawKeptRowLines(const State& a_state, const ApplySubject& a_subject)
	{
		const auto& request = a_state.request;
		const auto  offered = OfferedRow(a_state, a_subject.id, a_subject.layer);
		const auto  row = offered.value_or(DirectApplyRow(a_state, a_subject.layer));
		if (a_subject.drawSaveLines) {
			a_subject.drawSaveLines(a_state);
		}
		if (offered) {
			DrawWearingLine(a_state, a_subject, row);
		}
		const auto& name = request.actorName;
		if (request.groupTarget) {
			// No possessive of a group's name, as kApplyAsGroup.
			RunLine(Text::kGroupOutfitUnchanged, { RowRun(a_state, row), TextRun(name.c_str()) });
		} else {
			RunLine(Text::kOutfitUnchanged, { TextRun(name.c_str()), RowRun(a_state, row) });
		}
	}

	// The row Wear Now gives library outfit `a_outfit` (a layer with `a_layer`): the one its popup
	// offers, else DirectApplyRow, as DrawApplyPopupBody returns it.
	std::size_t ApplyRowOf(const State& a_state, std::uint32_t a_outfit, bool a_layer)
	{
		return OfferedRow(a_state, a_outfit, a_layer).value_or(DirectApplyRow(a_state, a_layer));
	}

	// Whether Wear Now asks first for any outfit it gives (ApplyIndices, ApplyAsksFirst).
	bool ManageApplyAsks(const State& a_state)
	{
		return std::ranges::any_of(ApplyIndices(a_state), [&a_state](int a_index) {
			const auto& outfit = OutfitAt(a_state, a_index);
			return ApplyAsksFirst(a_state, outfit.id, outfit.layer);
		});
	}

	// Wear Now's popup for a base and a layer selected together (`a_indices`, the base first): the
	// lines of each that asks (ApplyAsksFirst), as its own popup has them, a gap between, then
	// Wear Now (on a group Apply) and Cancel. Returns true on the first.
	// Contract: each outfit or item replaced is named here, before Wear Now (CLAUDE.md §2.1).
	bool DrawPairApplyPopupBody(const State& a_state, const std::vector<int>& a_indices)
	{
		bool first = true;
		for (const int index : a_indices) {
			const auto subject = SubjectAt(a_state, index);
			if (!ApplyAsksFirst(a_state, subject.id, subject.layer)) {
				continue;
			}
			if (!first) {
				Theme::SectionGap();
			}
			first = false;
			DrawApplyLines(a_state, subject);
		}
		return DrawApplyPopupButtons(SubjectAt(a_state, a_indices.front()).applyLabel.c_str());
	}

	// Apply's popup (DrawApplyPopupBody), or for an outfit paired with the selected one
	// DrawPairApplyPopupBody. Returns true when the user goes on: each outfit goes to its
	// ApplyRowOf.
	bool DrawManageApplyPopup(const State& a_state)
	{
		if (!BeginModal(kManageApplyPopup)) {
			return false;
		}
		if (a_state.manage.outfit < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return false;
		}
		const auto indices = ApplyIndices(a_state);
		const bool apply = indices.size() == 1 ? DrawApplyPopupBody(a_state, SubjectAt(a_state, indices.front())).has_value() : DrawPairApplyPopupBody(a_state, indices);
		ImGui::EndPopup();
		return apply;
	}

	// Names the outfit and who has it among Livery's assignments in this save, then Remove /
	// Cancel. Returns true on Remove.
	bool DrawRemovePopup(const State& a_state)
	{
		if (!BeginModal(kRemovePopup)) {
			return false;
		}
		const auto& form = a_state.manage;
		if (form.outfit < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return false;
		}
		const auto& outfit = OutfitAt(a_state, form.outfit);
		RunLine(Text::kRemoveFromWardrobe, { OutfitRun(outfit) });
		// Such an outfit cannot be edited (Edit... is greyed): Remove is the way to tidy it.
		if (outfit.pieces.empty() && outfit.unloadedPieces > 0) {
			ImGui::TextUnformatted(Strings::Get(Text::kNoLoadedPiece));
		}
		if (!outfit.users.empty()) {
			ImGui::TextUnformatted(Strings::Get(Text::kUsedBy));
			for (const auto& user : outfit.users) {
				ImGui::BulletText("%s", user.c_str());
			}
			ImGui::TextDisabled("%s", Strings::Get(Text::kRemoveFallback));
		}
		BeginButtonRow({ Strings::Get(Text::kRemove), Strings::Get(Text::kCancel) });
		const bool remove = Theme::Button(Strings::Get(Text::kRemove));
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (remove || cancel) {
			QueueMenuSound(remove ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return remove;
	}

	// The multiple selection's Remove (docs/memo-outfit-multi-select.md §5): how many outfits, then
	// each one's name, in name order (Request::existingOutfits'), over who has it among Livery's
	// assignments in this save, in an area that scrolls to keep the popup within the screen; under
	// it, while anyone has one, what becomes of them; then Remove / Cancel. Returns true on Remove.
	bool DrawRemoveSeveralPopup(const State& a_state)
	{
		constexpr float kWidthInFonts = 28.0f;  // the popup's content width, in font sizes

		// Set before the popup begins: the area's scroll bar goes into the window's padding, which a
		// popup fitted to its content would grow by each frame (Theme::BeginScrollArea).
		const float width = ImGui::GetFontSize() * kWidthInFonts + ImGui::GetStyle().WindowPadding.x * 2.0f;
		ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, FLT_MAX));
		if (!BeginModal(kRemoveSeveralPopup)) {
			return false;
		}
		const auto& multi = a_state.manage.multi;
		if (multi.empty()) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return false;
		}
		const auto& outfits = a_state.request.existingOutfits;
		const auto  selected = [&multi](const CaptureWindow::ExistingOutfit& a_outfit) { return std::ranges::find(multi, a_outfit.id) != multi.end(); };
		const bool  used = std::ranges::any_of(outfits, [&selected](const CaptureWindow::ExistingOutfit& a_outfit) { return selected(a_outfit) && !a_outfit.users.empty(); });
		ImGui::TextUnformatted(Strings::Format(Text::kRemoveSeveralFromWardrobe, multi.size()).c_str());
		// Under the area: what becomes of those who have one, wrapped to the popup's width.
		const char* fallback = Strings::Get(Text::kRemoveSeveralFallback);
		const float under = used ? ImGui::CalcTextSize(fallback, nullptr, false, ImGui::GetContentRegionAvail().x).y + ImGui::GetStyle().ItemSpacing.y : 0.0f;
		const float cap = ListBottom() - ImGui::GetCursorScreenPos().y - under;
		if (Theme::BeginScrollArea("removed", (std::max)(ImGui::GetTextLineHeight(), cap))) {
			for (const auto& outfit : outfits) {
				if (!selected(outfit)) {
					continue;
				}
				const Theme::SubtitleRun name[] = { OutfitRun(outfit) };
				Theme::RunTextWrapped(name);
				for (const auto& user : outfit.users) {
					ImGui::Bullet();
					ImGui::TextWrapped("%s", user.c_str());
				}
			}
		}
		Theme::EndScrollArea();
		if (used) {
			ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
			ImGui::TextWrapped("%s", fallback);
			ImGui::PopStyleColor();
		}
		BeginButtonRow({ Strings::Get(Text::kRemove), Strings::Get(Text::kCancel) });
		const bool remove = Theme::Button(Strings::Get(Text::kRemove));
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (remove || cancel) {
			QueueMenuSound(remove ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return remove;
	}

	// The items ticked on the Wardrobe page that the player would not get (FadesNotCarried), of
	// each outfit Wear Now gives (ApplyIndices) in its order; nothing with none selected.
	std::vector<std::vector<std::size_t>> ManagedNotCarried(const State& a_state)
	{
		std::vector<std::vector<std::size_t>> missing;
		if (a_state.manage.outfit < 0) {
			return missing;
		}
		for (const int index : ApplyIndices(a_state)) {
			auto& outfit = missing.emplace_back();
			for (const auto i : WornAt(a_state, index)) {
				if (FadesNotCarried(a_state, i, OutfitAt(a_state, index).id)) {
					outfit.push_back(i);
				}
			}
		}
		return missing;
	}

	// Lists the ticked items the player does not carry, under the name of each outfit Wear Now
	// gives that has any, then OK / Back. Returns true on OK; OK is greyed while they carry none of
	// the ticked items, as nothing could go on.
	// Contract: asks before Apply's popup and before any library write, so Back changes nothing.
	bool DrawNotCarriedPopup(const State& a_state)
	{
		if (!BeginModal(kNotCarriedPopup)) {
			return false;
		}
		const auto  missing = ManagedNotCarried(a_state);
		std::size_t missingCount = 0;
		for (const auto& outfit : missing) {
			missingCount += outfit.size();
		}
		if (missingCount == 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return false;
		}
		const auto  indices = ApplyIndices(a_state);
		std::size_t wornCount = 0;
		bool        first = true;
		for (std::size_t k = 0; k < indices.size(); ++k) {
			wornCount += WornAt(a_state, indices[k]).size();
			if (missing[k].empty()) {
				continue;
			}
			if (!first) {
				Theme::SectionGap();
			}
			first = false;
			RunLine(Text::kNotCarriedFrom, { OutfitRun(OutfitAt(a_state, indices[k])) });
			for (const auto i : missing[k]) {
				ImGui::BulletText("%s", a_state.request.pieces[i].name.c_str());
			}
		}
		const bool carriesNone = missingCount == wornCount;
		if (!carriesNone) {
			ImGui::TextUnformatted(Strings::Get(Text::kOnlyCarriedEquipped));
		}
		BeginButtonRow({ Strings::Get(Text::kOk), Strings::Get(Text::kBack) });
		const bool ok = ReasonButton(Strings::Get(Text::kOk), ReasonIf(carriesNone, Strings::Get(Text::kCarryNone)));
		ImGui::SameLine();
		const bool back = Theme::Button(Strings::Get(Text::kBack)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (ok || back) {
			QueueMenuSound(ok ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return ok;
	}

	// Hands `a_outfits` (the selected outfit, or the multiple selection) to onManageRemove; until
	// the handler ends with SetOutfits or SetError the page is greyed.
	// Contract: the handler takes them all out in one library write, and changes no assignment for
	// a refused or failed one (CLAUDE.md §2.1).
	void RequestManageRemove(State& a_state, std::vector<std::uint32_t> a_outfits)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		auto onRemove = a_state.request.onManageRemove;
		SKSE::GetTaskInterface()->AddTask([onRemove, outfits = std::move(a_outfits)] { onRemove(outfits); });
	}

	// Hands the selected outfit and its copy's name (CopyName among the library's names, short
	// enough for a name field) to onManageDuplicate; the page is greyed until the handler ends
	// with SetOutfits or SetError.
	// Contract: the copy is the outfit as the library has it (Library::Duplicate), the ticks no part
	// of it; the handler writes the library first and changes nothing for a refused or failed write
	// (CLAUDE.md §2.1).
	void RequestManageDuplicate(State& a_state)
	{
		const auto& outfits = a_state.request.existingOutfits;
		const auto  taken = [&outfits](const std::string& a_name) {
			return std::ranges::any_of(outfits, [&a_name](const ExistingOutfit& a_outfit) { return ExampleMod::CaseInsensitiveEqual(a_outfit.name, a_name); });
		};
		auto name = ExampleMod::CopyName(OutfitAt(a_state, a_state.manage.outfit).name, kNameCapacity - 1, Strings::Get(Text::kCopyName),
			Strings::Get(Text::kCopyNameNumbered), taken);
		a_state.status = Status::kSaving;
		a_state.error.clear();
		auto onDuplicate = a_state.request.onManageDuplicate;
		SKSE::GetTaskInterface()->AddTask([onDuplicate, outfit = ManagedOutfitId(a_state), name = std::move(name)] { onDuplicate(outfit, name); });
	}

	// Hands each outfit Wear Now gives (ApplyIndices), the row it goes to (ApplyRowOf, the one its
	// popup offered) and its unticked items to onManageApply, which dresses the actor once and ends
	// with SetOutfits, or ends with SetError; until then the page is greyed. The ticks' own save
	// waiting is called off: this one writes them on the row.
	void RequestManageApply(State& a_state)
	{
		std::vector<CaptureWindow::ManageApply> applies;
		for (const int index : ApplyIndices(a_state)) {
			const auto& outfit = OutfitAt(a_state, index);
			applies.push_back({ .outfit = outfit.id, .row = ApplyRowOf(a_state, outfit.id, outfit.layer), .excluded = ExcludedAt(a_state, index) });
		}
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.autosaveAt = 0.0;
		auto onApply = a_state.request.onManageApply;
		SKSE::GetTaskInterface()->AddTask([onApply, applies = std::move(applies)] { onApply(applies); });
	}

	// Wear Now past the items-not-carried alert: asks when it has anything to say for an outfit
	// it gives (ManageApplyAsks), else dresses at once.
	void ContinueManageApply(State& a_state)
	{
		if (ManageApplyAsks(a_state)) {
			ImGui::OpenPopup(kManageApplyPopup);
		} else {
			RequestManageApply(a_state);
		}
	}

	// Wear Now: first lists the ticked items the player does not carry (DrawNotCarriedPopup), else
	// goes on as ContinueManageApply.
	void StartManageApply(State& a_state)
	{
		const auto missing = ManagedNotCarried(a_state);
		if (std::ranges::any_of(missing, [](const std::vector<std::size_t>& a_outfit) { return !a_outfit.empty(); })) {
			ImGui::OpenPopup(kNotCarriedPopup);
		} else {
			ContinueManageApply(a_state);
		}
	}

	// Choose icon: the icons whose PNG is loaded, in OutfitIcons' order, the chosen one marked;
	// under them, with `a_colors`, the colours, the chosen one marked, each naming itself on hover; then OK /
	// Cancel. A click on an icon or a colour chooses it; while the mouse is over a colour every
	// icon shows in it. OK hands the choice back, Cancel (or Escape) nothing. Nothing is
	// written here.
	std::optional<OutfitIcons::Icon> DrawIconPopup(State& a_state, bool a_keepOpen, bool a_colors)
	{
		constexpr int   kColumns = 10;               // icons per row: SkyUI's armor icons fill the first two
		constexpr float kTileGap = 2.0f;             // pixels at 1080p, between the icons and between the colours
		constexpr float kSwatchHeightRatio = 0.75f;  // of the frame height
		constexpr int   kColorColumns = 10;          // colours per row: white or grey and nine hues (OutfitIcons::kColors)
		static_assert(OutfitIcons::kColors.size() % kColorColumns == 0);

		if (!BeginModal(kIconPopup)) {
			return std::nullopt;
		}
		if (!a_keepOpen) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return std::nullopt;
		}
		auto&       pick = a_state.iconPicker.pick;
		const float gap = kTileGap * Theme::Scale();
		const auto  shown = a_colors ? a_state.iconPicker.hoverColor.value_or(OutfitIcons::ColorOf(pick.color).rgb) : TextRgb();
		int         drawn = 0;
		for (const auto key : OutfitIcons::kKeys) {
			if (!Theme::HasOutfitIcon(key)) {
				continue;
			}
			if (drawn % kColumns != 0) {
				ImGui::SameLine(0.0f, gap);
			} else if (drawn > 0) {
				ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y + gap);
			}
			ImGui::PushID(drawn++);
			if (Theme::IconTile("##icon", { key, shown }, pick.key == key)) {
				QueueMenuSound(kFocusSound);
				pick.key = key;
			}
			ImGui::PopID();
		}

		// The swatches touch, each padded by half the gap inside its button, so the mouse moving
		// across them is always over one and the icons never flick back to the chosen colour.
		// The row reaches out by the padding on either side, so the colours line up with the icons.
		std::optional<std::uint32_t> hovered;
		const auto                   colors = a_colors ? OutfitIcons::kColors.size() : 0;
		const float                  padding = gap * 0.5f;
		const float                  width = static_cast<float>(kColumns) * Theme::IconTileSide() + static_cast<float>(kColumns - 1) * gap;
		const float                  swatch = (width + gap) / static_cast<float>(kColorColumns);
		const float                  swatchHeight = ImGui::GetFrameHeight() * kSwatchHeightRatio + gap;
		if (a_colors) {
			Theme::SectionGap();
		}
		const float rowX = ImGui::GetCursorPosX() - padding;
		for (std::size_t i = 0; i < colors; ++i) {
			if (i % kColorColumns != 0) {
				ImGui::SameLine(0.0f, 0.0f);
			} else {
				if (i > 0) {
					ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y);
				}
				ImGui::SetCursorPosX(rowX);
			}
			const auto& color = OutfitIcons::kColors[i];
			ImGui::PushID(static_cast<int>(i));
			if (Theme::ColorSwatch("##color", color.rgb, pick.color == color.key, swatch, swatchHeight, padding)) {
				QueueMenuSound(kFocusSound);
				pick.color = color.key;
			}
			if (ImGui::IsItemHovered()) {
				hovered = color.rgb;
				Theme::Tooltip(Strings::Get(color.name));
			}
			ImGui::PopID();
		}
		a_state.iconPicker.hoverColor = hovered;

		BeginButtonRow({ Strings::Get(Text::kOk), Strings::Get(Text::kCancel) });
		const bool ok = Theme::Button(Strings::Get(Text::kOk));
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (ok || cancel) {
			QueueMenuSound(ok ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return ok ? std::optional{ pick } : std::nullopt;
	}

	// The page's popups, each opened by the page in its own ID scope. Choose icon is the category
	// editor's, an edit it saves as any other. Remove calls the ticks waiting off, as they go with
	// the outfit.
	void DrawManagePopups(State& a_state)
	{
		if (const auto icon = DrawIconPopup(a_state, a_state.folderForm.folder != 0, false)) {
			a_state.folderForm.icon = icon->key;
			ScheduleAutosave(a_state);
		}
		if (DrawNewFolderPopup(a_state)) {
			RequestFolderCreate(a_state);
		}
		if (DrawRemoveFolderPopup(a_state)) {
			RequestFolderRemove(a_state);
		}
		if (DrawNotCarriedPopup(a_state)) {
			ContinueManageApply(a_state);
		}
		if (DrawManageApplyPopup(a_state)) {
			RequestManageApply(a_state);
		}
		if (DrawRemovePopup(a_state)) {
			a_state.autosaveAt = 0.0;
			RequestManageRemove(a_state, { ManagedOutfitId(a_state) });
		}
		// No ticks wait during a multiple selection: they were saved as it began.
		if (DrawRemoveSeveralPopup(a_state)) {
			RequestManageRemove(a_state, a_state.manage.multi);
		}
	}

	// A heading's Edit opens the category editor in the right column, the selected outfits let go
	// first, the ticks shown saved (ShowManaged); the editor's edits are saved shortly after the last
	// one (never while the name is typed or cannot be kept) and as it is left: an outfit selected,
	// another Edit, the page left. Add Category... (`a_addFolder`) opens the New category popup,
	// its icon the icon list's first.
	void TakeFolderClicks(State& a_state, std::uint32_t a_editFolder, const FolderEditorResult& a_editor, bool a_addFolder)
	{
		if (a_editFolder != 0) {
			QueueMenuSound(kOkSound);
			if (a_state.manage.outfit >= 0) {
				ShowManaged(a_state, -1, {});
			}
			a_state.manage.multi.clear();
			OpenFolderEditor(a_state, a_editFolder);
		}
		if (a_editor.changed) {
			ScheduleAutosave(a_state);
		}
		if (a_editor.icon) {
			QueueMenuSound(kOkSound);
			a_state.iconPicker = { .pick = { .key = a_state.folderForm.icon } };
			ImGui::OpenPopup(kIconPopup);
		}
		if (a_editor.remove) {
			QueueMenuSound(kOkSound);
			ImGui::OpenPopup(kRemoveFolderPopup);
		}
		if (a_addFolder) {
			QueueMenuSound(kOkSound);
			auto& form = a_state.folderForm;
			form.newName.fill('\0');
			form.newIcon = std::string{ OutfitIcons::kKeys.front() };
			a_state.error.clear();
			a_state.focusNameField = true;
			ImGui::OpenPopup(kNewFolderPopup);
		}
	}

	// What the right column's Duplicate, Edit... and Remove do. Duplicate writes the library and
	// Edit... leaves the page, so the ticks waiting are saved first.
	void TakeManageFormClick(State& a_state, ManageFormClick a_click)
	{
		switch (a_click) {
		case ManageFormClick::kEdit:
			QueueMenuSound(kOkSound);
			SaveManageTicks(a_state);
			OpenEditPage(a_state);
			break;
		case ManageFormClick::kDuplicate:
			QueueMenuSound(kOkSound);
			SaveManageTicks(a_state);
			RequestManageDuplicate(a_state);
			break;
		case ManageFormClick::kRemove:
			QueueMenuSound(kOkSound);
			ImGui::OpenPopup(kRemovePopup);
			break;
		case ManageFormClick::kNone:
			break;
		}
	}

	// Selecting an outfit shows it on the preview, ticked as the row they are for leaves it; a base
	// and a layer may be selected together, the layer over the base (ClickManaged); a click on the
	// one shown deselects it; each change saves the ticks of the one shown before first
	// (ShowManaged). Wear Now first lists the ticked items the player does not carry
	// (DrawNotCarriedPopup), then asks when it has anything to say (ApplyAsksFirst), else dresses
	// at once. A category's Edit shows its editor in place of the outfit's form (TakeFolderClicks).
	// The ticks, or the category editor's edits, are saved shortly after the last change.
	void DrawManagePage(State& a_state)
	{
		constexpr float kPageRowGap = 24.0f;  // pixels at 1080p, above the page's button row, from the taller column's last item

		BeginPageDisabled(a_state);
		BrowserControls    controls;
		int                clicked = -1;
		std::uint32_t      editFolder = 0;
		bool               addFolder = false;
		bool               storage = false;
		bool               wear = false;
		auto               formClick = ManageFormClick::kNone;
		FolderEditorResult folderEditor;
		SeveralFormResult  several;
		if (BeginColumns("manage")) {
			NextColumn();
			controls = DrawBrowserControls(a_state, a_state.manageBrowser);
			clicked = DrawOutfitList(a_state, a_state.manageBrowser, a_state.manage.outfit, false, &editFolder, AlsoSelected(a_state), !a_state.manage.multi.empty());
			// On the list's count line, so it stays put as the list scrolls.
			ImGui::BeginDisabled(!a_state.request.onFolderCreate);
			addFolder = Theme::LabelLink(Strings::Get(Text::kAddCategory));
			ImGui::EndDisabled();
			NextColumn();
			ResetCellBaseline();
			if (a_state.folderForm.folder != 0) {
				folderEditor = DrawFolderEditor(a_state);
			} else if (!a_state.manage.multi.empty()) {
				several = DrawSeveralForm(a_state);
			} else {
				formClick = DrawManageForm(a_state);
			}
			// The page's button row, in a row of the columns of its own, so the two line up
			// whichever column is taller. The cells' padding under the row above and over this one
			// counts toward its gap; ListBottom keeps room for a button row's. The gap goes only over a
			// button drawn: a cell left with the cursor moved and no item trips ImGui's boundary check.
			const float gap = (std::max)(0.0f, kPageRowGap * Theme::Scale() - ImGui::GetStyle().CellPadding.y * 2.0f);
			NextColumn();
			if (a_state.request.offersStorage) {
				ImGui::SetCursorPosY(ImGui::GetCursorPosY() + gap);
				storage = DrawStorageButton(a_state);
			}
			NextColumn();
			if (a_state.manage.outfit >= 0 && a_state.folderForm.folder == 0) {
				ImGui::SetCursorPosY(ImGui::GetCursorPosY() + gap);
				wear = DrawWearNowButton(a_state);
			}
			EndColumns();
		}
		if (!a_state.error.empty()) {
			DrawError(a_state.error);
		}
		const bool exit = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !controls.escapeTaken && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
		EndButtonRow();
		EndPageDisabled();

		if (storage) {
			OpenStoredItems(a_state);
		}
		if (clicked >= 0) {
			CloseFolderEditor(a_state);
			// Ctrl and Shift as the click is made; a controller's press is always a plain click.
			if (ImGui::GetIO().KeyShift) {
				ShiftClickManaged(a_state, clicked);
			} else if (ImGui::GetIO().KeyCtrl) {
				CtrlClickManaged(a_state, clicked);
			} else {
				ClickManaged(a_state, clicked);
			}
		}
		TakeFolderClicks(a_state, editFolder, folderEditor, addFolder);
		TakeManageFormClick(a_state, formClick);
		if (several.folder) {
			RequestSeveralFolder(a_state, *several.folder);
		}
		if (several.remove) {
			QueueMenuSound(kOkSound);
			ImGui::OpenPopup(kRemoveSeveralPopup);
		}
		if (wear) {
			QueueMenuSound(kOkSound);
			StartManageApply(a_state);
		} else if (exit) {
			RequestLeave(a_state, { .exit = true });
		}
		DrawManagePopups(a_state);
		DrawStoragePopups(a_state);
		if (a_state.page != Page::kManage) {
			return;
		}
		if (a_state.folderForm.folder != 0) {
			if (!folderEditor.holdsSave && TakeAutosaveDue(a_state)) {
				SaveFolderEdits(a_state);
			}
		} else if (TakeAutosaveDue(a_state)) {
			SaveManageTicks(a_state);
		}
	}

	// --- Edit page ------------------------------------------------------------
	//
	// The outfit itself (docs/wardrobe-edit.md §3), for everyone who wears it: its name and icon,
	// items and layer flags. Each edit is written shortly after the last one
	// (Request::onEditSave); nobody is dressed and no row changes until Done or Escape ends the
	// session (onEditDone, §4). The Wardrobe page's selected outfit (ManageForm::outfit) is the one
	// edited while the page is open.

	// The page's list (docs/wardrobe-edit.md §3.2): its ticks and item rows (State::editTicked,
	// editItem), the edited outfit's heading first, then the actor's and what its Load listed
	// (State::editSources).
	PieceList EditPieces(const State& a_state)
	{
		return { .ticked = a_state.editTicked.get(), .edit = true };
	}

	// Ticks `a_ticked` of the Edit page as the preview shows them: as they are, or for a layer
	// over what they wear now (OverWorn), less the outfit's own pieces as the library has them, as
	// the session began and as ticked.
	std::vector<std::size_t> EditShown(const State& a_state, std::vector<std::size_t> a_ticked)
	{
		const auto& edit = a_state.edit;
		if (!edit.layer) {
			return a_ticked;
		}
		auto own = edit.start.pieces;
		if (a_state.manage.outfit >= 0) {
			const auto& stored = OutfitAt(a_state, a_state.manage.outfit).pieces;
			own.insert(own.end(), stored.begin(), stored.end());
		}
		own.insert(own.end(), a_ticked.begin(), a_ticked.end());
		return OverWorn(a_state, own, a_ticked, edit.keepBeneath);
	}

	std::vector<std::size_t> EditPageShown(const State& a_state)
	{
		return EditShown(a_state, Ticked(a_state, EditPieces(a_state)));
	}

	// The page's ticks with the Load page's selected outfit added, when one is: its pieces
	// ticked, and a ticked piece sharing a body slot with one of them unticked, as ticking that
	// piece would untick it (UntickSharingSlots).
	std::vector<std::size_t> EditLoadTicks(const State& a_state)
	{
		if (a_state.previewedOutfit < 0) {
			return Ticked(a_state, EditPieces(a_state));
		}
		const auto&   outfit = OutfitAt(a_state, a_state.previewedOutfit);
		const auto&   pieces = a_state.request.pieces;
		std::uint32_t slots = 0;  // the body slots the outfit's pieces take
		for (const auto piece : outfit.pieces) {
			slots |= pieces[piece].slots;
		}
		std::vector<std::size_t> ticked;
		for (std::size_t i = 0; i < pieces.size(); ++i) {
			if (HasPiece(outfit, i) || (a_state.editTicked[i] && (pieces[i].slots & slots) == 0)) {
				ticked.push_back(i);
			}
		}
		return ticked;
	}

	std::vector<std::size_t> EditPreview(const State& a_state)
	{
		return EditShown(a_state, EditLoadTicks(a_state));
	}

	// The Load page's selected outfit added to the page's ticks (EditLoadTicks), which the
	// preview already shows (EditPreview), each of its pieces on the item its heading lists
	// (EditItemOf), and written shortly after as any edit is; its items stay listed under a heading
	// of its own (AddListSource), but the edited outfit's, which has its own. The Dress page's ticks
	// stay as they were.
	// Contract: an outfit is selected on the Load page.
	void AddToEdit(State& a_state)
	{
		const auto& outfit = OutfitAt(a_state, a_state.previewedOutfit);
		const auto  ticked = EditLoadTicks(a_state);
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			a_state.editTicked[i] = std::ranges::binary_search(ticked, i);
		}
		for (const auto piece : outfit.pieces) {
			a_state.editItem[piece] = EditItemOf(a_state, outfit.id, piece);
		}
		ScheduleAutosave(a_state);
		if (outfit.id != a_state.edit.start.id) {
			AddListSource(a_state, EditPieces(a_state), { .kind = ShownSource::Kind::kOutfit, .id = outfit.id, .name = outfit.name, .pieces = outfit.pieces });
		}
	}

	// The Load page's selected chest's items listed on the page under a heading of its own, none
	// of them ticked.
	// Contract: a chest is selected on the Load page.
	void AddChestToEdit(State& a_state)
	{
		const auto& chest = ChestAt(a_state, a_state.previewedChest);
		AddListSource(a_state, EditPieces(a_state), { .kind = ShownSource::Kind::kChest, .id = chest.id, .name = chest.name, .pieces = chest.pieces });
	}

	void SetEditName(State& a_state, const std::string& a_name)
	{
		auto& name = a_state.edit.name;
		name.fill('\0');
		std::strncpy(name.data(), a_name.c_str(), kNameCapacity - 1);
	}

	// The name the page writes: the one typed, trimmed, or the outfit's own while that cannot be
	// kept (empty, or another outfit's: OutfitNameProblem) or the field holds it as SetEditName
	// filled it (cut to the field's capacity, untrimmed), so an untouched name is never rewritten.
	// Contract: the edited outfit is in the library (ManageForm::outfit set).
	std::string EditNameToWrite(const State& a_state)
	{
		const auto& own = OutfitAt(a_state, a_state.manage.outfit).name;
		if (std::string_view{ a_state.edit.name.data() } == std::string_view{ own }.substr(0, kNameCapacity - 1)) {
			return own;
		}
		const auto typed = Trimmed(a_state.edit.name.data());
		if (typed.empty() || !OutfitNameProblem(a_state, a_state.edit.name, a_state.manage.outfit).empty()) {
			return OutfitAt(a_state, a_state.manage.outfit).name;
		}
		return typed;
	}

	// The page's ticks less the items an outfit cannot hold (Piece::npcOnly), which
	// NpcOnlyProblem names under the list: what the page writes as the outfit's loaded pieces.
	std::vector<std::size_t> EditPiecesToWrite(const State& a_state)
	{
		auto pieces = Ticked(a_state, EditPieces(a_state));
		std::erase_if(pieces, [&a_state](std::size_t a_piece) { return a_state.request.pieces[a_piece].npcOnly; });
		return pieces;
	}

	// The outfit as the page shows it, when that differs from the library's: what a save writes;
	// nullopt for nothing to write, or while no item ticked is one the outfit can hold.
	std::optional<CaptureWindow::EditSave> EditSaveOf(const State& a_state)
	{
		if (a_state.manage.outfit < 0) {
			return std::nullopt;
		}
		const auto&             edit = a_state.edit;
		const auto&             outfit = OutfitAt(a_state, a_state.manage.outfit);
		CaptureWindow::EditSave save{ .outfit = outfit.id,
			.name = EditNameToWrite(a_state),
			.pieces = EditPiecesToWrite(a_state),
			.icon = edit.icon,
			.layer = edit.layer,
			.keepBeneath = edit.layer && edit.keepBeneath };
		if (save.pieces.empty()) {
			return std::nullopt;
		}
		// The outfit's items no outfit can hold (a hand edit, a plugin that made one non-playable)
		// are never written (EditPiecesToWrite): they make no difference alone, so an untouched
		// outfit is not written without them.
		auto writable = outfit.pieces;
		std::erase_if(writable, [&a_state](std::size_t a_piece) { return a_state.request.pieces[a_piece].npcOnly; });
		const bool same = save.name == outfit.name && save.pieces == writable && save.icon == outfit.icon && save.layer == outfit.layer &&
		                  save.keepBeneath == (outfit.layer && outfit.keepBeneath);
		return same ? std::nullopt : std::optional{ std::move(save) };
	}

	// The page's fields and ticks as the edited outfit is written now: its name, icon, layer
	// flags and loaded pieces, each on the item it had as the page opened (State::editItemStart).
	void FillEditForm(State& a_state)
	{
		auto&       edit = a_state.edit;
		const auto& outfit = OutfitAt(a_state, a_state.manage.outfit);
		SetEditName(a_state, outfit.name);
		edit.icon = outfit.icon;
		edit.layer = outfit.layer;
		edit.keepBeneath = outfit.keepBeneath;
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			a_state.editTicked[i] = std::ranges::binary_search(outfit.pieces, i);
		}
		a_state.editItem = a_state.editItemStart;
	}

	// Whether a ticked piece is on another item than it had as the page opened
	// (State::editItemStart): Done designates it anew (docs/wardrobe-edit.md §4 point 3).
	bool EditItemsChanged(const State& a_state)
	{
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			if (a_state.editTicked[i] && a_state.editItem[i] != a_state.editItemStart[i]) {
				return true;
			}
		}
		return false;
	}

	// Whether the outfit has edits Revert Changes writes back: edits waiting to be written, or the
	// outfit as written not as the session began, its category and place in the order included.
	bool HasOutfitChanges(const State& a_state)
	{
		if (a_state.manage.outfit < 0) {
			return false;
		}
		const auto& start = a_state.edit.start;
		const auto& now = OutfitAt(a_state, a_state.manage.outfit);
		return EditSaveOf(a_state).has_value() || now.name != start.name || now.icon != start.icon || now.pieces != start.pieces ||
		       now.unloadedPieces != start.unloadedPieces || now.layer != start.layer || now.keepBeneath != start.keepBeneath || now.folder != start.folder ||
		       now.order != start.order;
	}

	// Whether Revert Changes has anything to undo: the outfit's edits (HasOutfitChanges), or an
	// item chosen anew (EditItemsChanged).
	bool HasEditChanges(const State& a_state)
	{
		return a_state.manage.outfit >= 0 && (HasOutfitChanges(a_state) || EditItemsChanged(a_state));
	}

	// Edit... on the Wardrobe page: the session begins on its selected outfit as written
	// (Request::onEditBegin), the page's ticks its loaded pieces, which the preview shows, each on
	// the item its heading lists (EditItemOf); they stay listed under that heading while the page is
	// open (State::editSources). The Dress page's ticks stay as they were.
	void OpenEditPage(State& a_state)
	{
		auto&       edit = a_state.edit;
		const auto& outfit = OutfitAt(a_state, a_state.manage.outfit);
		const auto& pieces = a_state.request.pieces;
		edit.open = true;
		edit.start = outfit;
		for (std::size_t i = 0; i < pieces.size(); ++i) {
			a_state.editItemStart[i] = HasPiece(outfit, i) ? EditItemOf(a_state, outfit.id, i) : DefaultItemOf(pieces[i]);
		}
		FillEditForm(a_state);
		a_state.editSources.clear();
		AddListSource(a_state, EditPieces(a_state), { .kind = ShownSource::Kind::kOutfit, .id = outfit.id, .name = outfit.name, .pieces = outfit.pieces });
		a_state.scrollToSource.reset();  // the list opens at its top
		if (auto onBegin = a_state.request.onEditBegin) {
			SKSE::GetTaskInterface()->AddTask([onBegin, id = outfit.id] { onBegin(id); });
		}
		GoToPage(a_state, Page::kEdit);
		QueuePreview(a_state, EditPageShown(a_state));
	}

	// Hands `a_save` to onEditSave, the page keeping its look (quietSave); until the handler ends
	// with SetOutfits or SetError the page takes no input.
	// Contract: the handler writes outfits.json first and changes nothing else: no row, and nobody
	// is dressed (CLAUDE.md §2.1).
	void RequestEditSave(State& a_state, CaptureWindow::EditSave a_save)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.autosaveAt = 0.0;
		a_state.quietSave = true;
		auto onSave = a_state.request.onEditSave;
		SKSE::GetTaskInterface()->AddTask([onSave, save = std::move(a_save)] { onSave(save); });
	}

	void SaveEdits(State& a_state)
	{
		if (auto save = a_state.request.onEditSave ? EditSaveOf(a_state) : std::nullopt) {
			RequestEditSave(a_state, std::move(*save));
		}
	}

	// Clean Up past the Missing items popup's Remove: the outfit as the page shows it, its pieces
	// that are not loaded leaving it, in one write.
	// Contract: the popup listed those pieces under the outfit's name before Remove, the
	// confirmation CLAUDE.md §2.1 asks for. The page never leaves the outfit with no item ticked
	// (the last tick stays) and Edit... is greyed for one with none loaded, so this never writes
	// an empty outfit.
	void RequestEditCleanUp(State& a_state)
	{
		const auto&             edit = a_state.edit;
		const auto&             outfit = OutfitAt(a_state, a_state.manage.outfit);
		auto                    pieces = EditPiecesToWrite(a_state);
		CaptureWindow::EditSave save{ .outfit = outfit.id,
			.name = EditNameToWrite(a_state),
			.pieces = pieces.empty() ? outfit.pieces : std::move(pieces),
			.icon = edit.icon,
			.layer = edit.layer,
			.keepBeneath = edit.layer && edit.keepBeneath,
			.removeMissing = true };
		a_state.removeMissing = false;
		RequestEditSave(a_state, std::move(save));
	}

	// Revert Changes past its popup: the outfit goes back to how it was as the session began
	// (onEditRevert); the edits waiting go with it, and each piece goes back to the item it had as
	// the page opened (FillEditForm). With only an item chosen anew, nothing is written: the items
	// go back here.
	void RequestEditRevert(State& a_state)
	{
		if (!HasOutfitChanges(a_state)) {
			a_state.editItem = a_state.editItemStart;
			return;
		}
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.autosaveAt = 0.0;
		auto onRevert = a_state.request.onEditRevert;
		SKSE::GetTaskInterface()->AddTask([onRevert, outfit = a_state.edit.start.id] { onRevert(outfit); });
	}

	// The real items the page chose for the pieces it writes (State::editItem), as
	// SaveRequest::items hands them over.
	std::vector<CaptureWindow::TickedItem> EditTickedItems(const State& a_state)
	{
		std::vector<CaptureWindow::TickedItem> items;
		const auto&                            pieces = a_state.request.pieces;
		for (const auto piece : EditPiecesToWrite(a_state)) {
			const int item = a_state.editItem[piece];
			if (item >= 0 && static_cast<std::size_t>(item) < pieces[piece].items.size()) {
				const auto& chosen = pieces[piece].items[static_cast<std::size_t>(item)];
				items.push_back({ .piece = piece, .item = chosen.item, .place = chosen.place, .lentTo = chosen.lentTo, .worn = chosen.worn });
			}
		}
		return items;
	}

	// The armor (FormIDs) of the pieces the outfit held as the page opened, still ticked, whose
	// item changed (EditItemsChanged): Done designates them anew (docs/wardrobe-edit.md §4 point 3).
	std::vector<std::uint32_t> EditRedesignated(const State& a_state)
	{
		std::vector<std::uint32_t> armor;
		for (const auto piece : a_state.edit.start.pieces) {
			if (a_state.editTicked[piece] && a_state.editItem[piece] != a_state.editItemStart[piece]) {
				armor.push_back(a_state.request.pieces[piece].armor);
			}
		}
		return armor;
	}

	// Done or Escape: the edits not written yet go with the session's end (onEditDone), a name
	// that cannot be kept giving way to the outfit's own first, with the items chosen. After a
	// refused write with nothing edited since they are given up, so a write that keeps failing
	// cannot hold the page open.
	void RequestEditDone(State& a_state)
	{
		SetEditName(a_state, EditNameToWrite(a_state));
		const bool              gaveUp = !a_state.error.empty() && a_state.autosaveAt <= 0.0;
		CaptureWindow::EditDone done{ .save = gaveUp ? std::nullopt : EditSaveOf(a_state), .items = EditTickedItems(a_state), .redesignate = EditRedesignated(a_state) };
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.autosaveAt = 0.0;
		auto onDone = a_state.request.onEditDone;
		SKSE::GetTaskInterface()->AddTask([onDone, done = std::move(done)] { onDone(done); });
	}

	// Revert Changes at the right end of Done's line, where the Wardrobe page has Remove: greyed
	// while there is nothing to undo (HasEditChanges). Returns true when clicked.
	// Contract: right after the Done button, on its line.
	bool DrawRevertLink(const State& a_state)
	{
		BeginItemDisabled(a_state, !a_state.request.onEditRevert || !HasEditChanges(a_state));
		const bool clicked = Theme::LineLink(Theme::LinkIcon::kTurnBack, Strings::Get(Text::kRevertChanges));
		const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
		EndItemDisabled();
		// After EndDisabled, so the tooltip is not drawn faded.
		if (hovered) {
			Theme::Tooltip(Strings::Get(Text::kRevertChangesTip));
		}
		return clicked;
	}

	// `Revert changes?` over a line naming the outfit as it goes back to; Revert / Cancel
	// (Escape). Returns true on Revert.
	bool DrawRevertPopup(const State& a_state)
	{
		if (!BeginModal(kRevertPopup)) {
			return false;
		}
		Theme::PopupTitle(Strings::Get(Text::kRevertChangesTitle));
		RunLine(Text::kRevertChangesBody, { OutfitRun(a_state.edit.start) });
		const char* revertLabel = Strings::Get(Text::kRevert);
		BeginButtonRow({ revertLabel, Strings::Get(Text::kCancel) });
		const bool revert = Theme::Button(revertLabel);
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (revert || cancel) {
			QueueMenuSound(revert ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return revert;
	}

	// What the page's frame left for it to act on (DrawEditFields).
	struct EditClicks
	{
		bool       changed = false;    // an edit the page writes: a save is due (ScheduleAutosave)
		bool       holdsSave = false;  // the name is being typed: no save now
		bool       icon = false;       // the icon field (Choose icon)
		bool       cleanUp = false;
		bool       revert = false;
		bool       done = false;  // Done, or Escape
		CountLinks links;
	};

	// The page's fields, top to bottom: the icon and name (no label), the items (the last ticked one stays
	// ticked), their count line with the Add from links, the line of the pieces not loaded while
	// there are any, the layer flags, Live Preview, then why an item ticked cannot go in an outfit
	// and the last write's refusal, and Done with Revert Changes at its line's right end.
	EditClicks DrawEditFields(State& a_state)
	{
		EditClicks  clicks;
		auto&       edit = a_state.edit;
		const auto& outfit = OutfitAt(a_state, a_state.manage.outfit);
		const auto  nameBefore = edit.name;
		const auto  problem = OutfitNameProblem(a_state, edit.name, a_state.manage.outfit);
		DrawNameField(a_state, edit.name, &edit.icon, &clicks.icon, Strings::Get(Text::kOutfitName), edit.layer, problem, Strings::Get(Text::kOutfitIcon));
		// With no problem shown, the field is the last item; a name that cannot be kept is never written.
		clicks.holdsSave = problem.empty() && ImGui::IsItemActive();
		clicks.changed = edit.name != nameBefore;
		Theme::AfterFieldGap();

		constexpr float kLayerLines = 1.5f;  // frame heights: the Layer tick and the gap over it
		auto            list = EditPieces(a_state);
		list.extraLinesUnder = kLayerLines + (edit.layer ? 1.0f : 0.0f) + (outfit.unloadedPieces > 0 ? 1.0f : 0.0f);
		const auto ticksBefore = Ticked(a_state, list);
		// A layer shows over what they wear, so each tick shows the whole preview anew.
		if (DrawPieceRows(a_state, list, !edit.layer)) {
			clicks.changed = true;
			const bool none = Ticked(a_state, list).empty();
			for (const auto piece : none ? ticksBefore : std::vector<std::size_t>{}) {
				a_state.editTicked[piece] = true;  // the last ticked item stays ticked
			}
			if (none || edit.layer) {
				QueuePreview(a_state, EditPageShown(a_state));
			}
		}
		clicks.links = DrawPieceCount(a_state, list, true);
		clicks.cleanUp = outfit.unloadedPieces > 0 && DrawUnloadedLine(a_state, outfit);
		Theme::SectionGap();
		float layerX = 0.0f;
		bool  flags = DrawLayerTick(edit.layer, layerX);
		flags = DrawKeepBeneathTick(edit.keepBeneath, edit.layer, layerX) || flags;
		if (flags) {
			clicks.changed = true;
			QueuePreview(a_state, EditPageShown(a_state));
		}
		DrawPreviewToggle(a_state, list, &EditPageShown, true);
		DrawInViewToggle(a_state, list, &EditPageShown);
		if (const auto npcOnly = NpcOnlyProblem(a_state, Ticked(a_state, list)); !npcOnly.empty()) {
			DrawError(npcOnly);
		}
		if (!a_state.error.empty()) {
			DrawError(a_state.error);
		}
		BeginButtonRow({ Strings::Get(Text::kDone) });
		clicks.done = Theme::Button(Strings::Get(Text::kDone)) || (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId));
		clicks.revert = DrawRevertLink(a_state);
		EndButtonRow();
		return clicks;
	}

	// The page's popups, each opened by the page in its own ID scope: Choose icon (an edit written
	// as any other), Clean Up's Missing items and Revert Changes'.
	void DrawEditPopups(State& a_state)
	{
		if (const auto icon = DrawIconPopup(a_state, true)) {
			a_state.edit.icon = *icon;
			ScheduleAutosave(a_state);
		}
		if (DrawMissingItemsPopup(a_state, a_state.manage.outfit, false) == MissingChoice::kGoOn) {
			RequestEditCleanUp(a_state);
		}
		if (DrawRevertPopup(a_state)) {
			RequestEditRevert(a_state);
		}
	}

	// Each edit is written shortly after the last one, never while the name is typed; Add from
	// Wardrobe... and Add from Chest... open the Load page, whose Load adds to the ticks or the
	// list, and the write waits for the page's return. Done or Escape ends the session.
	void DrawEditPage(State& a_state)
	{
		if (a_state.manage.outfit < 0) {
			return;  // gone: SetOutfits sends the window back to the Wardrobe page
		}
		BeginPageDisabled(a_state);
		const auto clicks = DrawEditFields(a_state);
		EndPageDisabled();
		// While a write runs only Escape gets past BeginDisabled; it does nothing then, as the
		// greyed buttons do nothing.
		if (a_state.status != Status::kEditing) {
			return;
		}

		if (clicks.changed) {
			ScheduleAutosave(a_state);
		}
		if (clicks.icon) {
			QueueMenuSound(kOkSound);
			a_state.iconPicker = { .pick = a_state.edit.icon };
			ImGui::OpenPopup(kIconPopup);
		}
		if (clicks.cleanUp) {
			QueueMenuSound(kOkSound);
			OpenMissingItems(a_state, a_state.manage.outfit);
		}
		if (clicks.revert) {
			QueueMenuSound(kOkSound);
			ImGui::OpenPopup(kRevertPopup);
		}
		if (clicks.links.wardrobe || clicks.links.chest) {
			QueueMenuSound(kOkSound);
			a_state.previewedOutfit = -1;
			a_state.previewedChest = -1;
			a_state.loadTarget = LoadTarget::kEdit;
			a_state.loadSource = clicks.links.chest ? LoadSource::kChests : LoadSource::kOutfits;
			GoToPage(a_state, Page::kLoad);
		} else if (clicks.done) {
			QueueMenuSound(kOkSound);
			RequestEditDone(a_state);
		}
		DrawEditPopups(a_state);
		if (a_state.page == Page::kEdit && !clicks.holdsSave && TakeAutosaveDue(a_state)) {
			SaveEdits(a_state);
		}
	}
}
