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
//   Outfit list drops - an outfit or a category's heading dragged within an outfit list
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
//                  ticks; opened by Add from Chest..., it lists the chests instead
//                  (ChestPages.cpp); opened from the chest editor, Add puts the selection's
//                  items in the chest
//   the Wardrobe page - the tab beside the Dress page: library outfits and the selected
//                  one's icon (Choose icon popup), name and pieces (ticked as Apply would
//                  dress the actor in them, from the row they wear it for or the Default),
//                  edited in place and kept for one outfit at a time (Discard changes / Keep
//                  editing before another is selected); the edited outfit, less its unticked
//                  pieces, on the preview; Save, under the pieces, lists the changes
//                  (Save changes?; Confirm / Cancel, or with unticked items it takes out,
//                  Remove items from the outfit?; Save / Apply to #{Name} / Cancel) and hands
//                  them to onManageUpdate, the ticked pieces becoming the outfit's; Remove at
//                  Save's right names who has the outfit (Remove outfit?) and hands it to
//                  onManageRemove, Duplicate at its left hands the outfit as saved to
//                  onManageDuplicate (Discard changes / Keep editing first with unsaved edits);
//                  Apply to #{Name} changes what the actor wears now: the situation outfit
//                  they wear, when they agree in Apply outfit? (Yes), else the Default (Apply
//                  as Default; Apply outfit? first when it saves edits or replaces a Default),
//                  through onManageApply or onManageUpdate (the popup's body is shared with
//                  the Save page's Create and Apply, ApplySubject); Exit closes the window;
//                  Exit, Escape or another tab with unsaved edits shows the unsaved-changes
//                  alert, whose Save Changes goes through Save's popup; Save, Apply with unsaved
//                  edits and Save Changes on an outfit holding items that are not loaded ask
//                  about them first (Missing items: Remove takes them out, Keep, Back);
//                  such an outfit's line under the count line ends in Clean Up, which with no
//                  unsaved edits asks the same (Remove / Cancel) and writes the outfit as
//                  stored less those items, or with no item loaded opens Remove outfit?
//   Edit page    - the edited pieces as the Dress page's piece list with its own ticks,
//                  Add from Wardrobe... and Live Preview; Use Selected Items makes
//                  them the edited pieces, Back leaves them; nothing is written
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

	// Under the search: an underlined multi-select dropdown with a funnel,
	// its rule in the accent while a row is ticked, narrowed by the clear
	// button beside it so the button keeps clear of the skin's arrow. With
	// nothing ticked it shows a greyed hint and the button is greyed out.
	void DrawFilterField(OutfitBrowser::State& a_browser, BrowserInput& a_input)
	{
		const bool              filtering = OutfitBrowser::IsFiltering(a_browser);
		const Theme::FieldStyle style{ .look = filtering ? Theme::FieldLook::kHighlighted : Theme::FieldLook::kNormal,
			.shape = Theme::FieldShape::kUnderlined,
			.icon = Theme::FieldIcon::kFilter,
			.previewIsHint = !filtering };
		const float             side = Theme::FieldHeight(style);
		const float             gap = ImGui::GetStyle().ItemInnerSpacing.x;
		ImGui::SetNextItemWidth((std::max)(0.0f, ImGui::GetContentRegionAvail().x - side - gap));
		const std::string preview = filtering ? OutfitBrowser::FilterPreview(a_browser) : "Filter by category";
		const bool        open = Theme::BeginCombo("##filter", ImGuiComboFlags_HeightLargest, style);
		if (open) {
			DrawFilterRows(a_browser, a_input);
		}
		Theme::EndCombo(open, preview.c_str(), style);

		ImGui::SameLine(0.0f, gap);
		ImGui::BeginDisabled(!filtering);
		if (Theme::ClearButton("##clearFilter", side)) {
			QueueMenuSound(kFocusSound);
			OutfitBrowser::ClearFilter(a_browser);
			a_input.changed = true;
		}
		ImGui::EndDisabled();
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
		std::uint32_t outfit = 0;  // the outfit dropped; 0 for a heading
		std::uint32_t folder = 0;  // the heading dropped, or the category the outfit goes into (0 for none)
		std::uint32_t anchor = 0;  // the outfit or the category it goes next to; 0 for last
		bool          after = false;
	};

	// The outfit a drag from an outfit list carries, which a drop inside it moves: never Nothing,
	// nor one dragged from a situation, which the Situations page takes off its row; nullptr for
	// none.
	const OutfitPayload* DraggedListOutfit()
	{
		const auto* dragged = DraggedOutfit();
		return dragged && dragged->from < 0 && dragged->outfit != OutfitRows::kNothing ? dragged : nullptr;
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

	// Under Custom, an outfit from the list over row `a_shown` of `visible`, from screen Y `a_top`
	// to `a_bottom`: its upper half puts it right before the row, its lower half where PlaceAt
	// says, the insert line showing where; nothing next to the outfit itself.
	void AcceptRowDrop(const State& a_state, const OutfitBrowser::State& a_browser, std::size_t a_shown, float a_top, float a_bottom,
		std::optional<ListDrop>& a_drop)
	{
		const auto* dragged = DraggedListOutfit();
		if (!dragged) {
			return;
		}
		const bool                   below = ImGui::GetMousePos().y >= (a_top + a_bottom) * 0.5f;
		const auto                   place = OutfitBrowser::PlaceAt(a_browser, a_state.request, a_shown, below);
		std::optional<OutfitPayload> delivered;
		if (place.anchor == dragged->outfit || !AcceptListDrop("rowDrop", kOutfitPayload, ListBand(a_top, a_bottom), delivered)) {
			return;
		}
		DrawInsertLine(below ? a_bottom : a_top);
		if (delivered) {
			a_drop = ListDrop{ .outfit = delivered->outfit, .folder = place.folder, .anchor = place.anchor, .after = place.after };
		}
	}

	// A drag over the block of category `a_folder` (0 for Uncategorized): its heading from screen Y
	// `a_top` to `a_headingBottom`, then its rows shown to `a_bottom`. An outfit from the list goes
	// last into the category, dropped on the heading under Custom (the heading lit) or anywhere on
	// the block under Icon or Name (the block lit), never into its own. A heading goes right before
	// this one over its heading's upper half, else right after it, but always before
	// Uncategorized, the insert line showing where.
	void AcceptFolderDrop(const State& a_state, const OutfitBrowser::State& a_browser, std::uint32_t a_folder, float a_top, float a_headingBottom, float a_bottom,
		std::optional<ListDrop>& a_drop)
	{
		if (const auto* dragged = DraggedListOutfit()) {
			if (ListedFolderOf(a_state, dragged->outfit) == a_folder) {
				return;
			}
			const auto                   band = ListBand(a_top, a_browser.sort == OutfitBrowser::SortKey::kCustom ? a_headingBottom : a_bottom);
			std::optional<OutfitPayload> delivered;
			if (AcceptListDrop("folderDrop", kOutfitPayload, band, delivered)) {
				DrawDropFrame(band.Min, band.Max);
				if (delivered) {
					a_drop = ListDrop{ .outfit = delivered->outfit, .folder = a_folder };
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

	// Hands a drop in an outfit list to onOutfitPlace or onFolderPlace; the lists take no drop
	// until the handler ends with SetOutfits or SetError. Quiet (State::quietSave), as a save made
	// as the page is edited: the page does not grey.
	// Contract: the handlers write outfits.json first and change nothing on a refused or failed
	// write (CLAUDE.md §2.1).
	void RequestListDrop(State& a_state, const ListDrop& a_drop)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.quietSave = true;
		if (a_drop.outfit != 0) {
			SKSE::GetTaskInterface()->AddTask([onPlace = a_state.request.onOutfitPlace, a_drop] { onPlace(a_drop.outfit, a_drop.folder, a_drop.anchor, a_drop.after); });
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
	// Uncategorized's name alone, in the name's colour as a situation's heading is, greyed with
	// no outfit in it (`a_empty`); Edit at its right end with `a_editFolder`, but on
	// Uncategorized. A click elsewhere on it opens or closes it, but while the search narrows the
	// list (Toggle). With `a_movable` a category's heading drags from anywhere on it, a copy of it
	// following the mouse. Returns whether it is open.
	bool DrawFolderHeading(State& a_state, OutfitBrowser::State& a_browser, std::uint32_t a_folder, bool a_empty, std::uint32_t* a_editFolder, bool a_movable)
	{
		const auto& folders = a_state.request.folders;
		const auto  found = std::ranges::find(folders, a_folder, &CaptureWindow::FolderInfo::id);
		const bool  uncategorized = found == folders.end();
		const bool  open = OutfitBrowser::IsOpen(a_browser, a_folder);
		const char* name = uncategorized ? Strings::Get(Text::kUncategorized) : found->name.c_str();
		const bool  grip = a_movable && !uncategorized;
		ImGui::PushID(static_cast<int>(a_folder));
		const auto click = Theme::SituationHeading(name,
			{ .open = open,
				.dim = a_empty,
				.icon = Theme::HeadingIcon::kNone,
				.iconKey = uncategorized ? std::string_view{} : std::string_view{ found->icon },
				.edit = a_editFolder && !uncategorized,
				.grip = grip });
		// Contract: SituationHeading left the part held as the last item (its `grip`).
		if (grip && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
			const FolderPayload payload{ .folder = a_folder };
			ImGui::SetDragDropPayload(kFolderPayload, &payload, sizeof(payload));
			Theme::SituationDragGhost(name);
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

	// How many of the items `a_pieces` puts on, less `a_excluded` (none for nullptr) as dressing
	// leaves them off, the player has (FadesNotCarried).
	Carried CarriedOf(const State& a_state, const std::vector<std::size_t>& a_pieces, const std::vector<std::uint32_t>* a_excluded)
	{
		if (!a_state.request.carriedOnly) {
			return Carried::kNotShown;
		}
		std::vector<std::size_t>        kept;
		const std::vector<std::size_t>* worn = &a_pieces;
		if (a_excluded && !a_excluded->empty()) {
			kept = WornOf(a_state, a_pieces, *a_excluded);
			worn = &kept;
		}
		if (worn->empty()) {
			return Carried::kNotShown;
		}
		const auto missing = std::ranges::count_if(*worn, [&a_state](std::size_t a_piece) { return FadesNotCarried(a_state, a_piece); });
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
	// `a_striped` for every second row; with an item whose plugin is not loaded, a warning mark;
	// with none of its items loaded, the row faded and kNoLoadedPiece on hover.
	// On the Situations and the Wardrobe page, how many of its items the player has (CarriedOf, less `a_excluded`):
	// a green dot for all, a yellow one for some; with none, the row faded as a piece list's rows
	// not carried, its reason on hover anywhere but over another mark.
	bool DrawOutfitRow(const State& a_state, const OutfitBrowser::State& a_browser, int a_index, bool a_selected, bool a_striped, Theme::Grip a_grip,
		bool a_situationMark, const std::vector<std::uint32_t>* a_excluded, Theme::RowChevron a_chevron, bool* a_chevronClicked)
	{
		return DrawOutfitRowOf(a_state, OutfitAt(a_state, a_index), a_browser.situations[static_cast<std::size_t>(a_index)], a_selected, a_striped, a_grip,
			a_situationMark, a_excluded, a_chevron, a_chevronClicked);
	}

	bool DrawOutfitRowOf(const State& a_state, const CaptureWindow::ExistingOutfit& a_outfit, const std::string& a_situations, bool a_selected, bool a_striped,
		Theme::Grip a_grip, bool a_situationMark, const std::vector<std::uint32_t>* a_excluded, Theme::RowChevron a_chevron, bool* a_chevronClicked)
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
		const auto               carried = shownCarried ? CarriedOf(a_state, outfit.pieces, a_excluded) : Carried::kNotShown;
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
			.alpha = faded ? kNotCarriedAlpha : 1.0f,
			.chevron = a_chevron,
			.chevronClicked = a_chevronClicked };
		const auto               icon = RowIconOf(outfit);
		const bool               clicked = Theme::OutfitRow(outfit.name.c_str(), a_selected, marks, a_striped, a_grip, nothing ? nullptr : &icon);  // Nothing has none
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
	// a click, a chevron's too, plays the focus sound. `a_draggable` (the Situations page): each row
	// drags a copy of its outfit onto the Situation List, and has a chevron (OutfitChevron) that
	// `a_chevronClicked` reports, and Nothing comes first, whatever the search and the sort, a row
	// that drags as an outfit does but has no details to show, its chevron's room empty. The count
	// line counts the library's outfits alone. With request.folders, the rows go under their
	// category's heading (DrawFolderHeading), Uncategorized last, a closed one's hidden, the
	// stripes starting again under each heading.
	// While the window moves outfits (MovesOutfits), every row and every category's heading drags
	// and drops within the list (docs/outfit-categories.md §5), and the grip column's label before
	// the others sorts by Custom; the rows have a grip then, and on the Situations page.
	// Names are shown as they are (Theme::SelectRow).
	int DrawOutfitList(State& a_state, OutfitBrowser::State& a_browser, int a_selected, bool a_draggable, int* a_chevronClicked, std::uint32_t* a_editFolder)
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
		// No gap between rows, so every other row's stripe meets the next; the rows hold the gap
		// themselves (Theme::OutfitRow). Popped before EndList, as the piece list's spacing is.
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
		const std::size_t first = a_draggable ? 1 : 0;  // Nothing's row before the library's
		const float       listHeight = OutfitListHeight(a_state, first);
		int               clicked = -1;
		if (a_chevronClicked) {
			*a_chevronClicked = -1;
		}
		if (a_editFolder) {
			*a_editFolder = 0;
		}
		// Drops only while no write runs: each is one (RequestListDrop).
		const bool              drops = movable && a_state.status == Status::kEditing;
		const bool              custom = a_browser.sort == OutfitBrowser::SortKey::kCustom;
		std::optional<ListDrop> drop;
		// Row `a_shown` of `visible`, striped with `a_striped`.
		const auto drawRow = [&](std::size_t a_shown, bool a_striped) {
			const int index = visible[a_shown];
			ImGui::PushID(index);
			const float top = ImGui::GetCursorScreenPos().y;
			const bool  selected = a_selected == index;
			const auto  chevron = a_draggable ? OutfitChevron(a_state, selected) : Theme::RowChevron::kNone;
			bool        chevronClicked = false;
			if (DrawOutfitRow(a_state, a_browser, index, selected, a_striped, grip, true, nullptr, chevron, &chevronClicked)) {
				clicked = index;
			}
			if (chevronClicked && a_chevronClicked) {
				*a_chevronClicked = index;
			}
			if (a_draggable || movable) {
				const auto& outfit = OutfitAt(a_state, index);
				OfferOutfitDrag({ .outfit = outfit.id }, outfit.name.c_str(), grip, &outfit.icon, outfit.layer);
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
				DrawOutfitRowOf(a_state, nothing, {}, false, false, grip, true, nullptr, Theme::RowChevron::kRoom);
				OfferOutfitDrag({ .outfit = nothing.id }, nothing.name.c_str(), grip, nullptr);
				ImGui::PopID();
			}
			if (visible.empty() && a_browser.sections.empty()) {
				Theme::HintRow(Strings::Get(Text::kNoOutfitMatches));
			}
			if (a_browser.sections.empty()) {
				for (std::size_t drawn = 0; drawn < visible.size(); ++drawn) {
					drawRow(drawn, (first + drawn) % 2 == 1);
				}
			}
			// The headings in an ID scope of their own: their ids would meet the rows' indices.
			for (const auto& section : a_browser.sections) {
				const float top = ImGui::GetCursorScreenPos().y;
				ImGui::PushID("folders");
				const bool open = DrawFolderHeading(a_state, a_browser, section.folder, section.count == 0, a_editFolder, movable);
				ImGui::PopID();
				for (std::size_t drawn = 0; open && drawn < section.count; ++drawn) {
					drawRow(section.begin + drawn, drawn % 2 == 1);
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
			Theme::CountText(Strings::Format(Text::kOutfitsInWardrobe, outfits.size()).c_str(), false);
		} else {
			Theme::CountText(Strings::Format(Text::kOutfitsShown, visible.size(), outfits.size()).c_str(), false);
		}
		if (clicked >= 0 || (a_chevronClicked && *a_chevronClicked >= 0)) {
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
		return a_unloaded ? Strings::Format(Text::kItemsCountUnloaded, total, a_unloaded) : Strings::Format(Text::kItemsCount, total);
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

	void DrawPieceNames(const State& a_state, const std::vector<std::size_t>& a_pieces)
	{
		PushListRowSpacing();  // as the outfit list beside it
		const float rowHeight = Theme::SelectRowHeight() + ImGui::GetStyle().ItemSpacing.y;
		if (Theme::BeginList("outfitPieces", ListHeight(a_pieces.size(), rowHeight))) {
			for (const auto index : a_pieces) {
				const auto&          piece = a_state.request.pieces[index];
				const Theme::RowIcon icon{ piece.icon, piece.iconColor };  // the Dress page's
				const bool           faded = FadesNotCarried(a_state, index);
				if (faded) {
					ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * kNotCarriedAlpha);
				}
				Theme::TextRow(piece.name.c_str(), &icon);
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

	// `a_pieces` in the order of State::outfitPieceOrder: by the sorted column (Type in SkyUI's
	// order), the name breaking ties, all of it reversed while descending.
	// Contract: sorts a copy; `a_pieces` keeps its order, which the library write and
	// HasLibraryEdits read.
	void SortOutfitPieces(State& a_state, const std::vector<std::size_t>& a_pieces)
	{
		auto&       order = a_state.outfitPieceOrder;
		const auto& pieces = a_state.request.pieces;
		order.source = a_pieces;
		order.shown = a_pieces;
		std::ranges::sort(order.shown, [&](std::size_t a_left, std::size_t a_right) {
			int compared = CompareColumn(pieces[a_left], pieces[a_right], order.column);
			if (compared == 0) {
				compared = _stricmp(pieces[a_left].name.c_str(), pieces[a_right].name.c_str());
			}
			if (compared == 0) {
				return a_left < a_right;
			}
			return order.descending ? compared > 0 : compared < 0;
		});
	}

	// The Name and Type labels over an outfit's pieces; a click on one sorts by its column, a
	// second one reverses the order. Returns the columns' x, with Type as wide as these pieces'
	// widest. Sorts only when the list or the order changed, never otherwise per frame.
	std::array<float, 2> DrawOutfitPieceLabels(State& a_state, const std::vector<std::size_t>& a_pieces)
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
			SortOutfitPieces(a_state, a_pieces);
			Settings::SetItemSort({ order.column, order.descending });
		} else if (order.source != a_pieces) {
			SortOutfitPieces(a_state, a_pieces);
		}
		return columnX;
	}

	bool DrawPieceChoices(State& a_state, const std::vector<std::size_t>& a_pieces, std::vector<std::uint32_t>* a_excluded, float a_bottom)
	{
		const auto  columnX = DrawOutfitPieceLabels(a_state, a_pieces);
		const auto& pieces = a_state.request.pieces;
		const bool  locked = a_excluded == nullptr;
		const auto  isOff = [&](std::size_t a_index) { return !locked && std::ranges::binary_search(*a_excluded, pieces[a_index].armor); };
		const auto  ticked = std::ranges::count_if(a_pieces, [&](std::size_t a_index) { return !isOff(a_index); });
		bool        changed = false;
		PushListRowSpacing();                                                               // as the outfit list beside it
		const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;  // Theme::TickRow's
		const float room = a_bottom - ImGui::GetCursorScreenPos().y;
		const float listHeight = (std::max)(rowHeight, (std::min)(ListHeight(a_pieces.size(), rowHeight), room));
		if (Theme::BeginList("outfitPieces", listHeight)) {
			for (const auto i : a_state.outfitPieceOrder.shown) {
				bool                             on = !locked && !isOff(i);
				const std::array<const char*, 2> cells{ pieces[i].name.c_str(), pieces[i].type.c_str() };
				ImGui::PushID(static_cast<int>(i));
				// Read only: unticked, so nothing marks it as chosen; it takes no click and shows no hover, yet does not grey (DisabledAlpha 1).
				ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, locked ? 1.0f : ImGui::GetStyle().DisabledAlpha);
				ImGui::BeginDisabled(locked);
				const bool faded = FadesNotCarried(a_state, i);
				if (faded) {
					ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * kNotCarriedAlpha);
				}
				// A Piece::npcOnly one, which the Wardrobe page's edits alone can bring (an outfit never
				// holds one), greys Save (ManageForm::itemProblem).
				const bool refused = pieces[i].npcOnly;
				if (refused) {
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::ErrorColor());
				}
				// TickRow flips `on`; the last ticked piece stays ticked.
				const auto marks = PieceMarksOf(pieces[i]);
				const bool toggled = Theme::TickRow(cells, columnX, &on, { pieces[i].icon, pieces[i].iconColor }, marks.Shown());
				if (refused) {
					ImGui::PopStyleColor();
				}
				if (faded) {
					ImGui::PopStyleVar();
				}
				if (const auto* hint = HoveredMarkText(marks)) {
					Theme::Tooltip(hint->c_str());
				} else if (refused && ImGui::IsItemHovered(locked ? ImGuiHoveredFlags_AllowWhenDisabled : ImGuiHoveredFlags_None)) {
					Theme::Tooltip(Strings::Format(Text::kNpcOnlyItem, pieces[i].name).c_str());
				} else if (faded && ImGui::IsItemHovered(locked ? ImGuiHoveredFlags_AllowWhenDisabled : ImGuiHoveredFlags_None)) {
					Theme::Tooltip(AfterClippedText(kNotCarriedHint).c_str());
				} else {
					ShowClippedTip();
				}
				ImGui::EndDisabled();
				ImGui::PopStyleVar();
				// Read only: the keyboard still reaches the row, so the list scrolls.
				if (locked && FocusStandIn("##row")) {
					if (faded) {
						Theme::Tooltip(AfterClippedText(kNotCarriedHint, true).c_str());
					} else {
						ShowClippedTip(true);
					}
				}
				if (toggled && !locked && (on || ticked > 1)) {
					QueueMenuSound(kFocusSound);
					const auto at = std::ranges::lower_bound(*a_excluded, pieces[i].armor);
					if (on) {
						a_excluded->erase(at);
					} else {
						a_excluded->insert(at, pieces[i].armor);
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
		DrawPieceNames(a_state, a_outfit.pieces);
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

	// The name with no label, as a list of one outfit row with no grip (a click on it does
	// nothing; the outfit list beside it drags the outfit); no situation star, as the field
	// under it names them. Then the situations' label with that star, as the Situation List's
	// headings have it, and `a_situations`; neither while that is empty.
	bool DrawOutfitSummary(State& a_state, int a_index, const std::string& a_situations, float a_bottom, std::vector<std::uint32_t>* a_excluded)
	{
		const auto& outfit = OutfitAt(a_state, a_index);
		Theme::SectionGap();  // as the label beside it opens (Theme::LabelText)
		// No gap under the row, as the outfit list has none (Theme::OutfitRow).
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
		const float rowHeight = Theme::OutfitRowHeight();
		if (Theme::BeginList("outfitName", FittedListHeight(rowHeight, rowHeight))) {
			DrawOutfitRow(a_state, a_state.situationBrowser, a_index, false, false, Theme::Grip::kNone, false);
		}
		ImGui::PopStyleVar();
		Theme::EndList();
		if (!a_situations.empty()) {
			Theme::LabelText(a_state.situationsLabel.c_str(), true, true);
			DrawFieldText(a_situations.c_str());
		}
		Theme::AfterFieldGap();
		// A frame's height holds the count line under the list, in every skin's small font.
		const bool changed = DrawPieceChoices(a_state, outfit.pieces, a_excluded, a_bottom - ImGui::GetFrameHeightWithSpacing());
		DrawCountLine(PieceCountText(outfit.pieces.size(), outfit.unloadedPieces).c_str(), outfit.unloaded, false);
		return changed;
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
	// actor's Dress page, whose list it adds to.
	bool OffersStoredItems(const State& a_state)
	{
		const auto& request = a_state.request;
		return a_state.loadTarget == LoadTarget::kInventory && !LoadsChests(a_state) && !request.groupTarget && !request.saveOnly;
	}

	// Stored Items is selected, so Add lists the stored items.
	bool LoadsStored(const State& a_state)
	{
		return a_state.loadStored && OffersStoredItems(a_state);
	}

	// Why Stored Items cannot be selected or added, shown on hover: the actor's items are not read
	// for an NPC whose 3D is not loaded (no Piece::items), or nothing is stored or on loan; nullptr
	// when it can.
	const char* StoredItemsRefusal(const State& a_state)
	{
		if (a_state.request.unloaded) {
			return Strings::Get(Text::kStoredItemsFarAway);
		}
		return StoredRows(a_state).empty() ? Strings::Get(Text::kNoStoredItems) : nullptr;
	}

	// Stored Items over the outfit list, as an outfit row of its own with the Wardrobe tab's
	// wardrobe and no grip, selected while `loadStored`, greyed with StoredItemsRefusal's reason.
	// Returns true when it is clicked.
	bool DrawStoredItemsEntry(const State& a_state)
	{
		const char* reason = StoredItemsRefusal(a_state);
		// No gap under the row, as the outfit list has none (Theme::OutfitRow).
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
		const float rowHeight = Theme::OutfitRowHeight();
		bool        clicked = false;
		if (Theme::BeginList("storedItems", FittedListHeight(rowHeight, rowHeight))) {
			const Theme::RowIcon icon{ .line = Theme::HeadingIcon::kWardrobe };
			BeginItemDisabled(a_state, reason != nullptr);
			clicked = Theme::OutfitRow(Strings::Get(Text::kStoredItems), LoadsStored(a_state), {}, false, Theme::Grip::kNone, &icon);
			bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
			EndItemDisabled();
			if (reason && FocusStandIn("##storedItems")) {
				hovered = true;
			}
			// After EndDisabled, so the tooltip is not drawn faded.
			if (reason && hovered) {
				Theme::Tooltip(reason);
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
		return clicked && !reason;
	}

	// The right column with Stored Items selected, as an outfit's (DrawOutfitDetails): its name with
	// the entry's icon, the count line and the rows Stored Items lists on the Dress page
	// (StoredRows), read only, with their marks; a row the Dress page cannot tick greyed, with why on
	// hover (PieceItem::unavailable).
	void DrawStoredDetails(const State& a_state)
	{
		Theme::SectionGap();  // as the label beside it opens (Theme::LabelText)
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
		const float nameHeight = Theme::OutfitRowHeight();
		if (Theme::BeginList("storedName", FittedListHeight(nameHeight, nameHeight))) {
			const Theme::RowIcon icon{ .line = Theme::HeadingIcon::kWardrobe };
			Theme::OutfitRow(Strings::Get(Text::kStoredItems), false, {}, false, Theme::Grip::kNone, &icon);
		}
		ImGui::PopStyleVar();
		Theme::EndList();
		Theme::AfterFieldGap();
		const auto rows = StoredRows(a_state);
		DrawCountLine(Strings::Format(Text::kItemsCount, rows.size()).c_str(), {});
		const std::array<float, 1> columnX{ Theme::RowIconRoom() };
		PushListRowSpacing();                                                               // as the outfit list beside it
		const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;  // Theme::TickRow's
		if (Theme::BeginList("storedRows", ListHeight(rows.size(), rowHeight))) {
			for (const auto& row : rows) {
				const auto&                      piece = a_state.request.pieces[row.piece];
				const auto&                      item = piece.items[static_cast<std::size_t>(row.item)];
				const bool                       unavailable = !item.unavailable.empty();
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
				} else if (unavailable && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
					Theme::Tooltip(AfterClippedText(item.unavailable).c_str());
				} else {
					ShowClippedTip();
				}
				ImGui::EndDisabled();
				ImGui::PopStyleVar();
				// The keyboard still reaches the row, so the list scrolls.
				if (FocusStandIn("##row")) {
					if (unavailable) {
						Theme::Tooltip(AfterClippedText(item.unavailable, true).c_str());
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
	LoadAction DrawLoadButtons(const State& a_state, bool a_escapeTaken)
	{
		const char* label = Strings::Get(a_state.loadTarget == LoadTarget::kEdit ? Text::kLoad : Text::kAdd);
		const char* noLoad = LoadsChests(a_state) ? kNeedChest : kNeedOutfit;
		if (LoadsStored(a_state)) {
			noLoad = StoredItemsRefusal(a_state);
		} else if (LoadsChests(a_state) && a_state.previewedChest >= 0) {
			noLoad = ReasonIf(ChestAt(a_state, a_state.previewedChest).pieces.empty(), kNoLoadedPiece);
		} else if (!LoadsChests(a_state) && a_state.previewedOutfit >= 0) {
			noLoad = ReasonIf(OutfitAt(a_state, a_state.previewedOutfit).pieces.empty(), kNoLoadedPiece);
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
	// none (AddInventorySource): Wear on that heading ticks them. The preview goes back to the ticks.
	void LoadOutfit(State& a_state)
	{
		const auto& outfit = OutfitAt(a_state, a_state.previewedOutfit);
		a_state.loadedOutfit = a_state.previewedOutfit;
		AddInventorySource(a_state, { .kind = ShownSource::Kind::kOutfit, .id = outfit.id, .name = outfit.name, .pieces = outfit.pieces });
		a_state.previewedOutfit = -1;
		PreviewOutfitOrTicks(a_state, -1);
	}

	// Lists the chest's items on the Dress page under a heading of its own and ticks none
	// (AddInventorySource).
	void LoadChest(State& a_state, int a_chest)
	{
		const auto& chest = ChestAt(a_state, a_chest);
		AddInventorySource(a_state, { .kind = ShownSource::Kind::kChest, .id = chest.id, .name = chest.name, .pieces = chest.pieces });
	}

	// A load opened from the Edit page adds to that page's ticks or list (Edit page section).
	std::vector<std::size_t> EditPreview(const State& a_state);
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
				AddInventorySource(a_state, { .kind = ShownSource::Kind::kStorage });
			} else {
				LoadOutfit(a_state);
			}
			break;
		case LoadTarget::kEdit:
			if (LoadsChests(a_state)) {
				AddChestToEdit(a_state);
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
	// shows the stored items in the right column; from the Edit page, Load adds to that page's
	// ticks and both go back there; from the chest editor, Add puts the selection's items in the
	// chest. With chests listed (Add from Chest...), selecting one shows its items in the right
	// column, and Add lists them.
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
	// The tab beside the Dress page. The edits belong to the selected outfit and stay
	// until another is selected or the window closes; the preview shows them, or the
	// Dress page's ticks while none is selected. The actor's rows change only by Apply,
	// which dresses them in the outfit now (DrawManageApplyPopup).

	// The selected outfit's library id. Contract: an outfit is selected.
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

	std::uint32_t ManagedOutfitId(const State& a_state)
	{
		return OutfitAt(a_state, a_state.manage.outfit).id;
	}

	std::string ApplyTooltip(const State& a_state);

	// The row whose left-off items the Wardrobe page's piece list starts from for library outfit
	// `a_outfit`: the one the actor wears it for now, which Apply gives it again
	// (DirectApplyRow), else the Default.
	std::size_t SelectionRow(const State& a_state, std::uint32_t a_outfit)
	{
		const bool layer = IsLayerOutfit(a_state, a_outfit);
		return (layer ? a_state.request.wornLayer : a_state.request.wornOutfit) == a_outfit ? DirectApplyRow(a_state, layer) : 0;
	}

	// The items that row has `a_outfit` leave off, among `a_pieces` (ExcludedAmong).
	std::vector<std::uint32_t> StoredExcluded(const State& a_state, std::uint32_t a_outfit, const std::vector<std::size_t>& a_pieces)
	{
		const auto& assigned = a_state.request.assigned;
		const auto  row = SelectionRow(a_state, a_outfit);
		return row < assigned.size() ? ExcludedAmong(a_state, a_pieces, OutfitRows::ExcludedOf(assigned[row].row, a_outfit)) : std::vector<std::uint32_t>{};
	}

	// The selected outfit's pieces as edited, less those unticked: what Apply dresses them in.
	std::vector<std::size_t> ManagedWorn(const State& a_state)
	{
		return WornOf(a_state, a_state.manage.pieces, a_state.manage.excluded);
	}

	// What the preview shows of the selected outfit: ManagedWorn, for a layer over what they
	// wear now (OverWorn), less its own pieces as the library and the edits have them.
	std::vector<std::size_t> ManagedPreview(const State& a_state)
	{
		auto worn = ManagedWorn(a_state);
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
		const auto& outfit = OutfitAt(a_state, a_index);
		form.icon = outfit.icon;
		form.name.fill('\0');
		std::strncpy(form.name.data(), outfit.name.c_str(), kNameCapacity - 1);
		form.pieces = outfit.pieces;
		form.layer = outfit.layer;
		form.keepBeneath = outfit.keepBeneath;
		form.excluded = StoredExcluded(a_state, outfit.id, form.pieces);
		a_state.manageApplyTip = ApplyTooltip(a_state);
	}

	// Starts the edits of outfit `a_index` (-1 for none) and shows it on the preview, or
	// the Dress page's ticks with none selected.
	void SelectManaged(State& a_state, int a_index)
	{
		FillManageForm(a_state, a_index);
		QueuePreview(a_state, a_index >= 0 ? ManagedPreview(a_state) : TickedPieces(a_state));
	}

	// The Keep items beneath flag as the edits would write it: off for no layer (Library::Update).
	bool EditedKeepBeneath(const ManageForm& a_form)
	{
		return a_form.layer && a_form.keepBeneath;
	}

	// The selected outfit's edited icon, trimmed name or layer flags, or `a_pieces`, differ from
	// the library's.
	bool DiffersFromLibrary(const State& a_state, const std::vector<std::size_t>& a_pieces)
	{
		const auto& form = a_state.manage;
		const auto& outfit = OutfitAt(a_state, form.outfit);
		return form.icon != outfit.icon || Trimmed(form.name.data()) != outfit.name || form.layer != outfit.layer || EditedKeepBeneath(form) != outfit.keepBeneath ||
		       a_pieces != outfit.pieces;
	}

	// The selected outfit's edits differ from the library: its icon, trimmed name or loaded pieces.
	// The ticks are no edit: Apply leaves the unticked pieces off on a row (Save and Apply).
	bool HasLibraryEdits(const State& a_state)
	{
		return DiffersFromLibrary(a_state, a_state.manage.pieces);
	}

	// Unsaved edits the unsaved-changes alerts ask about: an outfit is selected and has library edits.
	bool HasManageEdits(const State& a_state)
	{
		return a_state.manage.outfit >= 0 && HasLibraryEdits(a_state);
	}

	// What Save alone writes differs from the library: the edits, or the ticked pieces
	// (ManagedWorn), which become the outfit's pieces. Contract: an outfit is selected.
	bool HasSaveChanges(const State& a_state)
	{
		return DiffersFromLibrary(a_state, ManagedWorn(a_state));
	}

	// The line the unsaved-changes alert starts with; none with no outfit selected.
	void DrawUnsavedLine(const State& a_state)
	{
		if (a_state.manage.outfit < 0) {
			return;
		}
		const auto& outfit = OutfitAt(a_state, a_state.manage.outfit);
		RunLine(Text::kUnsavedChangesTo, { OutfitRun(outfit) });
	}

	// Why Save is greyed, or nullptr: it needs something to write (HasSaveChanges), items an outfit
	// may hold and a name.
	const char* SaveReason(const State& a_state)
	{
		if (a_state.manage.outfit < 0) {
			return kNeedOutfit;
		}
		if (!HasSaveChanges(a_state)) {
			return kNoChanges;
		}
		if (!a_state.manage.itemProblem.empty()) {
			return a_state.manage.itemProblem.c_str();
		}
		if (!a_state.manage.nameProblem.empty()) {
			return a_state.manage.nameProblem.c_str();
		}
		return ReasonIf(Trimmed(a_state.manage.name.data()).empty(), kNeedName);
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
	void RequestOutfitFolder(State& a_state, std::uint32_t a_folder)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		auto onFolder = a_state.request.onOutfitFolder;
		SKSE::GetTaskInterface()->AddTask([onFolder, outfit = ManagedOutfitId(a_state), a_folder] { onFolder(outfit, a_folder); });
	}

	void RequestFolderCreate(State& a_state)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		auto onCreate = a_state.request.onFolderCreate;
		SKSE::GetTaskInterface()->AddTask([onCreate, name = Trimmed(a_state.folderForm.newName.data()), icon = a_state.folderForm.newIcon, outfit = ManagedOutfitId(a_state)] {
			onCreate(name, icon, outfit);
		});
	}

	void RequestFolderRemove(State& a_state)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.autosaveAt = 0.0;  // its edits go with it
		auto onRemove = a_state.request.onFolderRemove;
		SKSE::GetTaskInterface()->AddTask([onRemove, folder = a_state.folderForm.folder] { onRemove(folder); });
	}

	void RefillManageForm(State& a_state, int a_index, bool a_keepEdits, bool a_showFolder)
	{
		auto kept = a_state.manage;
		FillManageForm(a_state, a_index);
		if (a_keepEdits && a_index >= 0 && kept.outfit >= 0) {
			kept.outfit = a_index;
			a_state.manage = std::move(kept);
			a_state.manageApplyTip = ApplyTooltip(a_state);
		}
		if (a_showFolder && a_index >= 0 && OutfitBrowser::OpenFolder(a_state.manageBrowser, OutfitAt(a_state, a_index).folder)) {
			RememberCollapsed(a_state);
		}
	}

	// The Category field under the selected outfit's name: a dropdown of None, the categories in
	// their order, then New Category...; a choice writes at once (RequestOutfitFolder), which is
	// no unsaved edit. Returns true when New Category... was chosen.
	bool DrawCategoryField(State& a_state)
	{
		const auto& request = a_state.request;
		const auto& outfit = OutfitAt(a_state, a_state.manage.outfit);
		const auto* current = FolderOf(a_state, outfit.folder);
		const auto  currentId = current ? current->id : 0;
		Theme::LabelText(Strings::Get(Text::kCategoryLabel));
		const Theme::FieldStyle style{};
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::BeginDisabled(!request.onOutfitFolder);
		const bool open = Theme::BeginCombo("##category", ImGuiComboFlags_HeightLarge, style);
		bool       newFolder = false;
		if (open) {
			const auto offer = [&](const char* a_label, std::uint32_t a_folder, int a_id) {
				bool chosen = a_folder == currentId;
				ImGui::PushID(a_id);
				if (Theme::DropdownRow(a_label, &chosen, false)) {
					QueueMenuSound(kFocusSound);
					ImGui::CloseCurrentPopup();
					if (a_folder != currentId) {
						RequestOutfitFolder(a_state, a_folder);
					}
				}
				ImGui::PopID();
			};
			offer(Strings::Get(Text::kCategoryNone), 0, -1);
			for (std::size_t i = 0; i < request.folders.size(); ++i) {
				offer(request.folders[i].name.c_str(), request.folders[i].id, static_cast<int>(i));
			}
			bool chosen = false;
			ImGui::PushID(-2);
			ImGui::BeginDisabled(!request.onFolderCreate);
			if (Theme::DropdownRow(Strings::Get(Text::kNewCategory), &chosen, false)) {
				ImGui::CloseCurrentPopup();
				newFolder = true;
			}
			ImGui::EndDisabled();
			ImGui::PopID();
		}
		Theme::EndCombo(open, current ? current->name.c_str() : Strings::Get(Text::kCategoryNone), style);
		ImGui::EndDisabled();
		return newFolder;
	}

	// New category: the icon (Choose icon, with no colour, over the popup) and the name, then
	// Create (Enter with a name no category has) / Cancel (Escape). Returns true on Create; the
	// name and the icon are FolderForm::newName and newIcon. Closes with no outfit selected, which
	// the new category is for.
	bool DrawNewFolderPopup(State& a_state)
	{
		if (!BeginModal(kNewFolderPopup)) {
			return false;
		}
		if (a_state.manage.outfit < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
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
		Theme::CountText(Strings::Format(Text::kCategoryOutfitsCount, count).c_str(), false);
		ImGui::BeginDisabled(!a_state.request.onFolderRemove);
		result.remove = Theme::LineLink(Strings::Get(Text::kRemove));
		ImGui::EndDisabled();
		return result;
	}

	enum class ManageFormClick
	{
		kNone,
		kIcon,  // the icon field
		kEdit,
		kSave,
		kDuplicate,
		kRemove,
		kNewFolder,  // the Category field's New Category...
		kCleanUp     // Clean Up on the line of the pieces not loaded
	};

	// The line under the Wardrobe page's count line while the outfit holds pieces that are not
	// loaded: the warning mark and how many (hovered, the pieces under their plugin's name), then
	// Clean Up, greyed while the outfit has unsaved edits, as it writes the outfit as stored, or
	// without the Request handler it needs (onManageUpdate; onManageRemove with no piece loaded, as
	// the outfit itself goes then). Returns true when Clean Up is clicked.
	bool DrawUnloadedLine(const State& a_state, const CaptureWindow::ExistingOutfit& a_outfit)
	{
		const auto count = a_outfit.unloadedPieces;
		if (Theme::WarningCountText(Strings::Format(count == 1 ? Text::kItemNotLoadedOne : Text::kItemsNotLoadedMany, count).c_str())) {
			Theme::BeginTooltip();
			DrawUnloadedPieces(a_outfit.unloaded);
			Theme::EndTooltip();
		}
		const char* reason = HasLibraryEdits(a_state) ? Strings::Get(Text::kSaveOrDiscardFirst) : nullptr;
		const bool  handled = a_outfit.pieces.empty() ? static_cast<bool>(a_state.request.onManageRemove) : static_cast<bool>(a_state.request.onManageUpdate);
		const char* label = Strings::Get(Text::kCleanUp);
		ImGui::BeginDisabled(reason != nullptr || !handled);
		const bool clicked = Theme::InlineLink(label);
		bool       hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
		ImGui::EndDisabled();
		if (reason && FocusStandIn(label)) {
			hovered = true;
		}
		// After EndDisabled, so the tooltip is not drawn faded.
		if (reason && hovered) {
			Theme::Tooltip(reason);
		}
		return clicked && !reason;
	}

	// Right column: the selected outfit's icon and name as edited, its Category field
	// (DrawCategoryField), its Layer ticks under the Options label, then under the Items label
	// its pieces as edited, ticked as Apply would dress the actor in them (a tick puts the preview
	// right), over a count line ending in Edit and, while it holds pieces that are not loaded,
	// DrawUnloadedLine, then Save centred, which needs Request::onManageUpdate
	// (SaveReason), Duplicate at its line's left end and Remove at its right end, links as
	// Restore is, which need their Request handler (onManageDuplicate, onManageRemove). With no
	// outfit selected, a hint alone. Returns what was clicked; the page opens the icon picker and
	// the popups in its own ID scope.
	ManageFormClick DrawManageForm(State& a_state)
	{
		auto& form = a_state.manage;
		if (form.outfit < 0) {
			Theme::LabelText(Strings::Get(Text::kSelectOutfitToEdit));
			return ManageFormClick::kNone;
		}
		bool icon = false;
		DrawNameField(a_state, form.name, &form.icon, &icon, Strings::Get(Text::kOutfitName), form.layer, form.nameProblem);
		Theme::AfterFieldGap();
		const bool newFolder = DrawCategoryField(a_state);
		Theme::AfterFieldGap();
		// The Layer tick is a library edit as a rename is; Apply then gives the outfit as what
		// it is ticked, so its tooltip follows.
		Theme::LabelText(Strings::Get(Text::kOptionsLabel));
		Theme::TickUnderLabelGap();
		float layerLabelX = 0.0f;
		if (DrawLayerTick(form.layer, layerLabelX)) {
			a_state.manageApplyTip = ApplyTooltip(a_state);
			QueuePreview(a_state, ManagedPreview(a_state));
		}
		if (DrawKeepBeneathTick(form.keepBeneath, form.layer, layerLabelX)) {
			QueuePreview(a_state, ManagedPreview(a_state));
		}
		Theme::AfterFieldGap();
		Theme::LabelText(Strings::Get(Text::kItemsLabel));
		Theme::AfterFieldGap();
		// Under the list, its count line, the line of the pieces not loaded while there are any,
		// and Save's button row.
		const auto& outfit = OutfitAt(a_state, form.outfit);
		const bool  hasUnloaded = outfit.unloadedPieces > 0;
		Theme::PushSmallFont();
		const float lines = ImGui::GetTextLineHeightWithSpacing() * (hasUnloaded ? 2.0f : 1.0f);
		Theme::PopSmallFont();
		const float under = lines + ButtonRowGap() + Theme::ButtonHeight() + ImGui::GetStyle().ItemSpacing.y;
		if (DrawPieceChoices(a_state, form.pieces, &form.excluded, ListBottom() - under)) {
			QueuePreview(a_state, ManagedPreview(a_state));
		}
		Theme::CountText(Strings::Format(Text::kItemsSelected, ManagedWorn(a_state).size(), form.pieces.size()).c_str(), false);
		const bool edit = Theme::LabelLink(Strings::Get(Text::kEditItems));
		if (ImGui::IsItemHovered()) {
			Theme::Tooltip(Strings::Get(Text::kEditItemsTip));
		}
		const bool  cleanUp = hasUnloaded && DrawUnloadedLine(a_state, outfit);
		const char* saveLabel = Strings::Get(Text::kSave);
		BeginButtonRow({ { saveLabel, Theme::HeadingIcon::kWardrobe } });
		ImGui::BeginDisabled(!a_state.request.onManageUpdate);
		const bool save = ReasonButton(saveLabel, SaveReason(a_state), nullptr, Theme::HeadingIcon::kWardrobe);
		ImGui::EndDisabled();
		ImGui::BeginDisabled(!a_state.request.onManageRemove);
		const bool remove = Theme::LineLink(Strings::Get(Text::kRemove));
		ImGui::EndDisabled();
		ImGui::BeginDisabled(!a_state.request.onManageDuplicate);
		const bool duplicate = Theme::LeftLineLink(Strings::Get(Text::kDuplicateOutfit));
		ImGui::EndDisabled();
		if (ImGui::IsItemHovered()) {
			Theme::Tooltip(Strings::Get(Text::kDuplicateOutfitTip));
		}
		if (icon) {
			return ManageFormClick::kIcon;
		}
		if (save) {
			return ManageFormClick::kSave;
		}
		if (duplicate) {
			return ManageFormClick::kDuplicate;
		}
		if (remove) {
			return ManageFormClick::kRemove;
		}
		if (newFolder) {
			return ManageFormClick::kNewFolder;
		}
		if (cleanUp) {
			return ManageFormClick::kCleanUp;
		}
		return edit ? ManageFormClick::kEdit : ManageFormClick::kNone;
	}

	enum class ManageAction
	{
		kNone,
		kApply,
		kCancel
	};

	// Discard changes / Keep editing before Duplicate copies the outfit as saved.
	constexpr const char* kDiscardDuplicatePopup = "Discard changes?###discardDuplicate";

	// Apply to #{Name} changes what the actor wears now (docs/outfit-management-ui.md §4): the
	// outfit goes to one row, the situation outfit they wear when the user agrees, else the
	// Default (row 0).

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

	// Apply's tooltip: what it dresses the actor for. Contract: an outfit is selected.
	std::string ApplyTooltip(const State& a_state)
	{
		const auto& name = a_state.request.actorName;
		const bool  layer = a_state.manage.layer;
		if (const auto offered = OfferedRow(a_state, ManagedOutfitId(a_state), layer)) {
			return Strings::Format(Text::kWardrobeApplyOffer, name, RowName(a_state, *offered));
		}
		const auto row = DirectApplyRow(a_state, layer);
		if (row != 0) {
			return Strings::Format(Text::kWardrobeApplyFor, name, RowName(a_state, row));
		}
		// A group's Default dresses nobody here.
		return a_state.request.groupTarget ? Strings::Get(Text::kWardrobeApplyGroup) : Strings::Format(Text::kWardrobeApplyDefault, name);
	}

	// Whether Apply would change nothing: no library edits, and the actor wears the selected
	// outfit now, every piece Livery put on still on them (a piece taken back in the trade menu
	// is not: Apply puts a copy on) and nothing else worn (Apply takes it off), for the Default
	// or a situation not removed, the row Apply would give it again, with the items that row
	// leaves off unticked.
	// Contract: an outfit is selected.
	bool WearsManagedAsIs(const State& a_state)
	{
		const auto& request = a_state.request;
		const auto  id = ManagedOutfitId(a_state);
		const bool  layer = a_state.manage.layer;
		if (HasLibraryEdits(a_state) || WornOfKind(a_state, layer) != id || request.piecesNotWorn > 0 || request.extraWorn > 0) {
			return false;
		}
		if (a_state.manage.excluded != StoredExcluded(a_state, id, a_state.manage.pieces)) {
			return false;
		}
		const auto wornFor = layer ? request.wornLayerFor.value_or(Situations::Situation::kDefault) : request.wornFor;
		return wornFor == Situations::Situation::kDefault || WornSituationRow(a_state, layer).has_value();
	}

	// Why Apply to #{Name} is greyed, or nullptr. It dresses the actor in the outfit as
	// edited: unsaved library edits are saved first, so they need items an outfit may hold and
	// a name no other outfit has.
	const char* ApplyReason(const State& a_state)
	{
		const auto& form = a_state.manage;
		if (form.outfit < 0) {
			return kNeedOutfit;
		}
		if (form.pieces.empty()) {
			return kNoLoadedPiece;
		}
		if (HasLibraryEdits(a_state) && !form.itemProblem.empty()) {
			return form.itemProblem.c_str();
		}
		if (HasLibraryEdits(a_state) && Trimmed(form.name.data()).empty()) {
			return kNeedName;
		}
		if (HasLibraryEdits(a_state) && !form.nameProblem.empty()) {
			return form.nameProblem.c_str();
		}
		return ReasonIf(WearsManagedAsIs(a_state), kWornAlready);
	}

	// While the link just drawn is greyed: its focus stand-in `a_id` (FocusStandIn), and its
	// reason `a_reason` on hover (`a_hovered`, read before EndDisabled) or focus.
	// Contract: right after the link's EndDisabled, before any other item, so the stand-in takes
	// its place and the tooltip is not drawn faded.
	// Apply to #{Name} / Exit centred below a gap. Apply needs Request::onManageApply
	// (ApplyReason), and says what it dresses the actor for on hover.
	// a_escapeTaken: the browser used this frame's Escape, which is otherwise Exit.
	ManageAction DrawManageButtons(const State& a_state, bool a_escapeTaken)
	{
		const char* apply = a_state.manageApplyLabel.c_str();
		BeginButtonRow({ { apply, Theme::HeadingIcon::kDressedForm }, Strings::Get(Text::kExit) });
		ImGui::BeginDisabled(!a_state.request.onManageApply);
		const bool applied = ReasonButton(apply, ApplyReason(a_state), a_state.manageApplyTip.c_str(), Theme::HeadingIcon::kDressedForm);
		ImGui::EndDisabled();
		ImGui::SameLine();
		const bool escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !a_escapeTaken && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
		const bool cancel = Theme::Button(Strings::Get(Text::kExit)) || escape;
		if (applied) {
			return ManageAction::kApply;
		}
		return cancel ? ManageAction::kCancel : ManageAction::kNone;
	}

	enum class UnsavedChoice
	{
		kNone,
		kFirst,
		kSecond
	};

	void DrawLibraryChangeLines(const State& a_state);

	// A popup with `Changes to X will be lost.`, the library changes, and buttons `a_first` and
	// `a_second`; Escape is the second.
	UnsavedChoice DrawUnsavedPopup(const State& a_state, const char* a_id, const char* a_first, const char* a_second)
	{
		if (!BeginModal(a_id)) {
			return UnsavedChoice::kNone;
		}
		if (a_state.manage.outfit < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return UnsavedChoice::kNone;
		}
		const auto& outfit = OutfitAt(a_state, a_state.manage.outfit);
		RunLine(Text::kChangesLost, { OutfitRun(outfit) });
		DrawLibraryChangeLines(a_state);
		BeginButtonRow({ a_first, a_second });
		const bool first = Theme::Button(a_first);
		ImGui::SameLine();
		const bool second = Theme::Button(a_second) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (first || second) {
			QueueMenuSound(first ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return first ? UnsavedChoice::kFirst : (second ? UnsavedChoice::kSecond : UnsavedChoice::kNone);
	}

	void OpenEditPage(State& a_state);

	// What the library write changes when `a_pieces` become the outfit's pieces, one line each:
	// the item count (`Items: 5 to 3`; left out without `a_piecesLine`), a rename, a new icon,
	// the layer flags. The pieces that are not loaded were asked about first (Missing items).
	void DrawChangeLines(const State& a_state, const std::vector<std::size_t>& a_pieces, bool a_piecesLine = true)
	{
		const auto& form = a_state.manage;
		const auto& outfit = OutfitAt(a_state, form.outfit);
		if (a_piecesLine && a_pieces != outfit.pieces) {
			ImGui::TextUnformatted(Strings::Format(Text::kItemsChange, outfit.pieces.size(), a_pieces.size()).c_str());
		}
		if (const auto name = Trimmed(form.name.data()); name != outfit.name) {
			RunLine(Text::kNewName, { OutfitRun(name, form.icon, form.layer) });
		}
		if (form.icon != outfit.icon) {
			ImGui::TextUnformatted(Strings::Get(Text::kIconChanged));
		}
		if (form.layer != outfit.layer) {
			ImGui::TextUnformatted(Strings::Get(form.layer ? Text::kLayerOn : Text::kLayerOff));
		}
		// Layered outfit: off says this one goes off too.
		if (form.layer && EditedKeepBeneath(form) != outfit.keepBeneath) {
			ImGui::TextUnformatted(Strings::Get(form.keepBeneath ? Text::kKeepBeneathOn : Text::kKeepBeneathOff));
		}
	}

	// What the library edits change, which Save and Apply writes (all the edited pieces).
	void DrawLibraryChangeLines(const State& a_state)
	{
		DrawChangeLines(a_state, a_state.manage.pieces);
	}

	// What Save alone changes: the ticked pieces become the outfit's.
	void DrawSaveChangeLines(const State& a_state)
	{
		DrawChangeLines(a_state, ManagedWorn(a_state));
	}

	// The selected outfit's library pieces that Save takes out of it for being unticked; those
	// the Edit page took out are not among them. Contract: an outfit is selected.
	std::vector<std::size_t> UnselectedSavedPieces(const State& a_state)
	{
		const auto&              form = a_state.manage;
		const auto               worn = ManagedWorn(a_state);
		std::vector<std::size_t> unselected;
		for (const auto i : OutfitAt(a_state, form.outfit).pieces) {
			if (std::ranges::find(form.pieces, i) != form.pieces.end() && std::ranges::find(worn, i) == worn.end()) {
				unselected.push_back(i);
			}
		}
		return unselected;
	}

	// Save's popup body when it takes unticked items out of the outfit: a title, those items,
	// the other library changes, then Apply to #{Name} as the way to keep them in the outfit
	// (it leaves them off on one row, and saves the other edits with every item).
	void DrawUnselectedSaveBody(const State& a_state, const std::vector<std::size_t>& a_unselected)
	{
		const auto& form = a_state.manage;
		const auto& outfit = OutfitAt(a_state, form.outfit);
		Theme::PopupTitle(Strings::Get(Text::kRemoveItemsTitle));
		RunLine(Text::kUnselectedRemoved, { OutfitRun(outfit) });
		for (const auto i : a_unselected) {
			ImGui::BulletText("%s", a_state.request.pieces[i].name.c_str());
		}
		DrawChangeLines(a_state, ManagedWorn(a_state), form.pieces != outfit.pieces);
		ImGui::TextUnformatted(Strings::Format(Text::kKeepItemsHint, a_state.manageApplyLabel).c_str());
	}

	enum class SaveChoice
	{
		kNone,
		kSave,
		kApply
	};

	// Save's popup. With unticked items it takes out of the outfit (UnselectedSavedPieces):
	// DrawUnselectedSaveBody, then Save / Apply to #{Name} / Cancel, Apply greyed as the page's
	// (ApplyReason); else `Save your changes to "X"?`, the library changes, Confirm / Cancel.
	// Cancel and Apply also call off the leave the unsaved-changes alert's Save Changes opened
	// it for. Nothing is written here.
	SaveChoice DrawManageConfirmPopup(State& a_state)
	{
		if (!BeginModal(kManageConfirmPopup)) {
			return SaveChoice::kNone;
		}
		const auto& form = a_state.manage;
		if (form.outfit < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return SaveChoice::kNone;
		}
		const auto unselected = UnselectedSavedPieces(a_state);
		bool       save = false;
		bool       apply = false;
		if (unselected.empty()) {
			const auto& outfit = OutfitAt(a_state, form.outfit);
			RunLine(Text::kSaveChangesTo, { OutfitRun(outfit) });
			DrawSaveChangeLines(a_state);
			BeginButtonRow({ Strings::Get(Text::kConfirm), Strings::Get(Text::kCancel) });
			save = Theme::Button(Strings::Get(Text::kConfirm));
		} else {
			DrawUnselectedSaveBody(a_state, unselected);
			const char* applyLabel = a_state.manageApplyLabel.c_str();
			const char* saveLabel = Strings::Get(Text::kSave);
			BeginButtonRow({ { saveLabel, Theme::HeadingIcon::kWardrobe }, { applyLabel, Theme::HeadingIcon::kDressedForm }, Strings::Get(Text::kCancel) });
			save = Theme::Button(Theme::HeadingIcon::kWardrobe, saveLabel);
			ImGui::SameLine();
			ImGui::BeginDisabled(!a_state.request.onManageApply);
			apply = ReasonButton(applyLabel, ApplyReason(a_state), nullptr, Theme::HeadingIcon::kDressedForm);
			ImGui::EndDisabled();
		}
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (save || apply || cancel) {
			QueueMenuSound(cancel ? kCancelSound : kOkSound);
			ImGui::CloseCurrentPopup();
		}
		if (apply || cancel) {
			a_state.leave.reset();
		}
		ImGui::EndPopup();
		return save ? SaveChoice::kSave : (apply ? SaveChoice::kApply : SaveChoice::kNone);
	}

	// Whether Apply needs the popup: library edits (saved first), or ApplyAsksFirst.
	// Contract: an outfit is selected.
	bool ApplyNeedsConfirm(const State& a_state)
	{
		return HasLibraryEdits(a_state) || ApplyAsksFirst(a_state, ManagedOutfitId(a_state), a_state.manage.layer);
	}

	// the Wardrobe page's selected outfit as its Apply popup names it; unsaved library edits are
	// saved first. Contract: an outfit is selected.
	ApplySubject ManagedSubject(const State& a_state)
	{
		const auto& outfit = OutfitAt(a_state, a_state.manage.outfit);
		const bool  edits = HasLibraryEdits(a_state);
		return { .name = outfit.name,
			.icon = outfit.icon,
			.id = outfit.id,
			.applyLabel = Strings::Get(edits ? Text::kSaveAndApply : Text::kApply),
			.saveFirst = edits ? ApplySubject::SaveFirst::kEdits : ApplySubject::SaveFirst::kNothing,
			.saveFirstHelp = edits ? std::string("\n") + Strings::Get(Text::kSavedFirstHelp) : std::string(),
			.drawSaveLines = edits ? &DrawLibraryChangeLines : nullptr,
			.layer = a_state.manage.layer };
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

	// What Apply as Default does, for its "(?)": the outfit becomes the Default, in the place
	// of what the Default holds, and the situation's outfit stays on.
	std::string AsDefaultHelp(const State& a_state, const ApplySubject& a_subject)
	{
		const auto& name = a_state.request.actorName;
		const bool  layer = a_subject.layer;
		const auto  replacing = layer ? Text::kAsDefaultLayerHelpReplacing : Text::kAsDefaultHelpReplacing;
		auto        help = IsTaken(a_state, 0, a_subject.id, layer) ? Strings::Format(replacing, a_subject.name, name, HeldOutfitName(a_state, 0, layer)) :
		                                                              Strings::Format(layer ? Text::kAsDefaultLayerHelp : Text::kAsDefaultHelp, a_subject.name, name);
		return help + a_subject.saveFirstHelp;
	}

	// Apply's popup when it offers row `a_row`, the situation the actor wears another outfit
	// for now: `Lydia is wearing B for Town.` (`Lydia is wearing B, one of their Town outfits.`
	// with random on; the row's items are never one of them; on a group the wearer named is the
	// actor in view its preview dresses), the question (DrawOfferQuestion),
	// the lines of what is saved first, `This replaces items that are not a saved outfit.` when a
	// base takes the row's items' place, then Yes, Apply as Default (its "(?)" says what that
	// does, AsDefaultHelp) and Cancel. Returns `a_row` on Yes, the Default (0) on Apply as Default.
	// Contract: the replaced items are named here, before Yes (CLAUDE.md §2.1).
	std::optional<std::size_t> DrawOfferPopupBody(const State& a_state, const ApplySubject& a_subject, std::size_t a_row)
	{
		const auto& request = a_state.request;
		const auto& row = request.assigned[a_row].row;
		const bool  random = row.random && WornOfKind(a_state, a_subject.layer && request.wornLayer != 0) != 0;
		const auto& wearer = request.groupTarget && !request.actorSummary.previewingOn.empty() ? request.actorSummary.previewingOn : request.actorName;
		RunLine(random ? Text::kWearingOneOf : Text::kWearingFor, { TextRun(wearer.c_str()), WornOutfitRun(a_state, a_subject.layer), RowRun(a_state, a_row) });
		DrawOfferQuestion(a_state, a_subject, a_row);
		if (a_subject.drawSaveLines) {
			a_subject.drawSaveLines(a_state);
		}
		if (!a_subject.layer && !row.pieces.empty()) {
			RunLine(Text::kThisReplaces, { TextRun(Strings::Get(Text::kItemsNotSaved)) });
		}
		const char* asDefaultLabel = Strings::Get(Text::kApplyAsDefault);
		const auto  asDefaultWidth = std::format("{} (?)", asDefaultLabel);  // what the button's width is measured on (Theme::HelpButton)
		BeginButtonRow({ Strings::Get(Text::kYes), asDefaultWidth.c_str(), Strings::Get(Text::kCancel) });
		const bool yes = Theme::Button(Strings::Get(Text::kYes));
		ImGui::SameLine();
		bool       helpHovered = false;
		const bool asDefault = Theme::HelpButton(asDefaultLabel, &helpHovered);
		if (helpHovered) {
			DrawHelpTooltip(AsDefaultHelp(a_state, a_subject));
		}
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (yes || asDefault || cancel) {
			QueueMenuSound(cancel ? kCancelSound : kOkSound);
			ImGui::CloseCurrentPopup();
		}
		if (yes) {
			return a_row;
		}
		return asDefault ? std::optional<std::size_t>(0) : std::nullopt;
	}

	// Apply's popup with no row offered: `Apply A as #{Name}'s Default?` (`... to #{Name} for
	// Town?` when they wear it for that situation now), or with something saved first `Save
	// changes and apply A ...?` (`Create A, then apply it ...?`) and its lines; `This replaces
	// B.` when the Default holds one. Then `a_subject.applyLabel` and Cancel. Returns the row
	// (DirectApplyRow) on the first.
	// Contract: the replaced outfit is named here, before Apply (CLAUDE.md §2.1).
	std::optional<std::size_t> DrawDirectApplyPopupBody(const State& a_state, const ApplySubject& a_subject)
	{
		const auto& name = a_state.request.actorName;
		const auto  row = DirectApplyRow(a_state, a_subject.layer);
		if (a_subject.layer) {
			// A layer goes over the row's outfit: `Wear A over their Default outfit?`
			const auto texts = std::array{ Text::kOfferOver, Text::kOfferOverCreate, Text::kOfferOverEdits };
			RunLine(QuestionFor(a_subject.saveFirst, texts), { OutfitRun(a_subject.name, a_subject.icon, a_subject.layer), RowRun(a_state, row) });
		} else if (a_state.request.groupTarget && row == 0) {
			// `Apply A as this group's Default?`: the title names the group (no possessive of its name).
			const auto texts = std::array{ Text::kApplyAsGroup, Text::kApplyAsGroupCreate, Text::kApplyAsGroupEdits };
			RunLine(QuestionFor(a_subject.saveFirst, texts), { OutfitRun(a_subject.name, a_subject.icon, a_subject.layer), RowRun(a_state, row) });
		} else {
			const auto texts = row == 0 ? std::array{ Text::kApplyAs, Text::kApplyAsCreate, Text::kApplyAsEdits } :
			                              std::array{ Text::kApplyFor, Text::kApplyForCreate, Text::kApplyForEdits };
			RunLine(QuestionFor(a_subject.saveFirst, texts), { OutfitRun(a_subject.name, a_subject.icon, a_subject.layer), TextRun(name.c_str()), RowRun(a_state, row) });
		}
		if (a_subject.drawSaveLines) {
			a_subject.drawSaveLines(a_state);
		}
		if (row == 0 && IsTaken(a_state, 0, a_subject.id, a_subject.layer)) {
			RunLine(Text::kThisReplaces, { HeldOutfitRun(a_state, 0, a_subject.layer) });
		}
		const char* applyLabel = a_subject.applyLabel.c_str();
		BeginButtonRow({ applyLabel, Strings::Get(Text::kCancel) });
		const bool apply = Theme::Button(applyLabel);
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (apply || cancel) {
			QueueMenuSound(apply ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		return apply ? std::optional<std::size_t>(row) : std::nullopt;
	}

	std::optional<std::size_t> DrawApplyPopupBody(const State& a_state, const ApplySubject& a_subject)
	{
		const auto offered = OfferedRow(a_state, a_subject.id, a_subject.layer);
		return offered ? DrawOfferPopupBody(a_state, a_subject, *offered) : DrawDirectApplyPopupBody(a_state, a_subject);
	}

	// Apply's popup (DrawApplyPopupBody). Returns the row the user applies the outfit to, or
	// nullopt.
	std::optional<std::size_t> DrawManageApplyPopup(const State& a_state)
	{
		if (!BeginModal(kManageApplyPopup)) {
			return std::nullopt;
		}
		if (a_state.manage.outfit < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return std::nullopt;
		}
		const auto row = DrawApplyPopupBody(a_state, ManagedSubject(a_state));
		ImGui::EndPopup();
		return row;
	}

	// Hands the edits to onManageUpdate, which writes the library, with `a_applyRow` (Save
	// and Apply) dresses the actor for that row as Apply does, and ends with SetOutfits, or
	// ends with SetError; until then the page is greyed. Save alone changes no row: the ticked
	// pieces become the outfit's, for everyone who has it; Save and Apply writes every edited
	// piece and leaves the unticked ones off on that row only.
	// Contract: the handler writes nothing for a refused name or a failed write, and then
	// assigns nothing (CLAUDE.md §2.1). An outfit with pieces that are not loaded was asked
	// about first (OpenMissingItems), which set State::removeMissing.
	void RequestManageUpdate(State& a_state, std::optional<std::size_t> a_applyRow)
	{
		const auto& form = a_state.manage;
		a_state.status = Status::kSaving;
		a_state.error.clear();
		CaptureWindow::SaveRequest edit{ .outfit = ManagedOutfitId(a_state),
			.name = Trimmed(form.name.data()),
			.pieces = a_applyRow ? form.pieces : ManagedWorn(a_state),
			.icon = form.icon,
			.layer = form.layer,
			.keepBeneath = EditedKeepBeneath(form) };
		edit.applyRow = a_applyRow;
		edit.removeMissing = std::exchange(a_state.removeMissing, false);
		if (a_applyRow) {
			edit.excluded = form.excluded;
		}
		const bool apply = a_applyRow.has_value();
		auto       onUpdate = a_state.request.onManageUpdate;
		SKSE::GetTaskInterface()->AddTask([onUpdate, edit = std::move(edit), apply] { onUpdate(edit, apply); });
	}

	// Clean Up past the Missing items popup's Remove: hands onManageUpdate the selected outfit as
	// stored, its name, icon, layer flags and loaded pieces, with its pieces that are not loaded
	// leaving it (SaveRequest::removeMissing); no row changes. The page is greyed as for a save.
	// Contract: Clean Up is greyed while the outfit has unsaved edits, and the popup listed those
	// pieces under the outfit's name before Remove, the confirmation Library::Update needs
	// (CLAUDE.md §2.1). Clean Up on an outfit with no piece loaded opens the Remove popup
	// instead, so this never writes an empty outfit.
	void RequestCleanUp(State& a_state)
	{
		const auto& outfit = OutfitAt(a_state, a_state.manage.outfit);
		a_state.status = Status::kSaving;
		a_state.error.clear();
		CaptureWindow::SaveRequest edit{ .outfit = outfit.id,
			.name = outfit.name,
			.pieces = outfit.pieces,
			.icon = outfit.icon,
			.layer = outfit.layer,
			.keepBeneath = outfit.keepBeneath };
		edit.removeMissing = std::exchange(a_state.removeMissing, false);
		auto onUpdate = a_state.request.onManageUpdate;
		SKSE::GetTaskInterface()->AddTask([onUpdate, edit = std::move(edit)] { onUpdate(edit, false); });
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
		// Clean Up opens this popup for such an outfit, as nothing would be left in it.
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

	// The items ticked on the Wardrobe page that the player would not get (FadesNotCarried).
	std::vector<std::size_t> ManagedNotCarried(const State& a_state)
	{
		std::vector<std::size_t> missing;
		for (const auto i : ManagedWorn(a_state)) {
			if (FadesNotCarried(a_state, i)) {
				missing.push_back(i);
			}
		}
		return missing;
	}

	// Lists the ticked items the player does not carry, then OK / Back. Returns true on OK;
	// OK is greyed while they carry none of the ticked items, as nothing could go on.
	// Contract: asks before Apply's popup and before any library write, so Back changes nothing.
	bool DrawNotCarriedPopup(const State& a_state)
	{
		if (!BeginModal(kNotCarriedPopup)) {
			return false;
		}
		const auto& form = a_state.manage;
		const auto  missing = form.outfit < 0 ? std::vector<std::size_t>{} : ManagedNotCarried(a_state);
		if (missing.empty()) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return false;
		}
		const auto& outfit = OutfitAt(a_state, form.outfit);
		RunLine(Text::kNotCarriedFrom, { OutfitRun(outfit) });
		for (const auto i : missing) {
			ImGui::BulletText("%s", a_state.request.pieces[i].name.c_str());
		}
		const bool carriesNone = missing.size() == ManagedWorn(a_state).size();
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

	// Hands the outfit to onManageRemove; until the handler ends with SetOutfits or SetError
	// the page is greyed.
	// Contract: the handler changes no assignment for a refused or failed write (CLAUDE.md §2.1).
	void RequestManageRemove(State& a_state)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		auto onRemove = a_state.request.onManageRemove;
		SKSE::GetTaskInterface()->AddTask([onRemove, outfit = ManagedOutfitId(a_state)] { onRemove(outfit); });
	}

	// Hands the selected outfit and its copy's name (CopyName among the library's names, short
	// enough for a name field) to onManageDuplicate; the page is greyed until the handler ends
	// with SetOutfits or SetError.
	// Contract: the outfit has no unsaved edits (they were given up first), so the copy is the
	// outfit as saved; the handler writes the library first and changes nothing for a refused or
	// failed write (CLAUDE.md §2.1).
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

	// Apply with no library edits: hands the outfit, row `a_row` and the unticked items to
	// onManageApply, which dresses the actor and ends with SetOutfits, or ends with SetError;
	// until then the page is greyed. With library edits RequestManageUpdate saves them first.
	void RequestManageApply(State& a_state, std::size_t a_row)
	{
		if (HasLibraryEdits(a_state)) {
			RequestManageUpdate(a_state, a_row);
			return;
		}
		a_state.status = Status::kSaving;
		a_state.error.clear();
		auto onApply = a_state.request.onManageApply;
		SKSE::GetTaskInterface()->AddTask(
			[onApply, id = ManagedOutfitId(a_state), a_row, excluded = a_state.manage.excluded] { onApply(id, a_row, excluded); });
	}

	// Apply past the items-not-carried alert: asks when it has anything to say
	// (ApplyNeedsConfirm), else dresses at once.
	void ContinueManageApply(State& a_state)
	{
		if (ApplyNeedsConfirm(a_state)) {
			ImGui::OpenPopup(kManageApplyPopup);
		} else {
			RequestManageApply(a_state, DirectApplyRow(a_state, a_state.manage.layer));
		}
	}

	// Apply to #{Name}, from the page or from Save's popup: first lists the ticked items the
	// player does not carry (DrawNotCarriedPopup), else goes on as ContinueManageApply.
	void StartManageApply(State& a_state)
	{
		if (!ManagedNotCarried(a_state).empty()) {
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

	// The unsaved-changes alert's Save Changes, past the Missing items popup: saves at once, the
	// leave following once the write took (FinishLeave), or goes through Save's popup when the
	// save takes unticked items out of the outfit.
	// Contract: the alert named the outfit and listed these changes (DrawSaveChangeLines),
	// so Save Changes is the confirmation Library::Update needs (CLAUDE.md §2.1). Unticked
	// items the save takes out of the outfit were not listed: Save's popup asks about them.
	void SaveBeforeLeave(State& a_state)
	{
		if (UnselectedSavedPieces(a_state).empty()) {
			RequestManageUpdate(a_state, std::nullopt);
			a_state.leaveAfterSave = true;  // FinishLeave goes once the write took
		} else {
			ImGui::OpenPopup(kManageConfirmPopup);
		}
	}

	// The save the Missing items popup was opened for (State::missingThen), once Remove or Keep
	// is chosen.
	void ContinueAfterMissing(State& a_state)
	{
		switch (a_state.missingThen) {
		case MissingThen::kSave:
			ImGui::OpenPopup(kManageConfirmPopup);
			break;
		case MissingThen::kApply:
			StartManageApply(a_state);
			break;
		case MissingThen::kSaveAndLeave:
			SaveBeforeLeave(a_state);
			break;
		case MissingThen::kCleanUp:
			RequestCleanUp(a_state);
			break;
		}
	}

	// The page's popups, each opened by the page in its own ID scope. Choose icon's OK makes
	// the choice the edited outfit's icon, an edit as a rename is. The unsaved-changes
	// alert's Save Changes saves, through Save's popup when the save takes unticked items out of
	// the outfit, and the leave follows once the save took (Draw); Discard Changes starts the
	// edits again from the library. A save of an outfit with pieces that are not loaded asks
	// about them first (Missing items), whose Back calls off the alert's leave too.
	void DrawManagePopups(State& a_state)
	{
		// Choose icon is the category editor's while it shows, an edit it saves as any other.
		const bool editingFolder = a_state.folderForm.folder != 0;
		if (const auto icon = DrawIconPopup(a_state, a_state.manage.outfit >= 0 || editingFolder, !editingFolder)) {
			if (editingFolder) {
				a_state.folderForm.icon = icon->key;
				ScheduleAutosave(a_state);
			} else {
				a_state.manage.icon = *icon;
			}
		}
		if (DrawNewFolderPopup(a_state)) {
			RequestFolderCreate(a_state);
		}
		if (DrawRemoveFolderPopup(a_state)) {
			RequestFolderRemove(a_state);
		}
		switch (DrawMissingItemsPopup(a_state, a_state.manage.outfit, a_state.missingThen != MissingThen::kCleanUp)) {
		case MissingChoice::kGoOn:
			ContinueAfterMissing(a_state);
			break;
		case MissingChoice::kBack:
			a_state.leave.reset();
			break;
		case MissingChoice::kNone:
			break;
		}
		switch (DrawManageConfirmPopup(a_state)) {
		case SaveChoice::kSave:
			RequestManageUpdate(a_state, std::nullopt);
			a_state.leaveAfterSave = a_state.leave.has_value();
			break;
		case SaveChoice::kApply:
			StartManageApply(a_state);
			break;
		case SaveChoice::kNone:
			break;
		}
		if (DrawNotCarriedPopup(a_state)) {
			ContinueManageApply(a_state);
		}
		if (const auto row = DrawManageApplyPopup(a_state)) {
			RequestManageApply(a_state, *row);
		}
		if (DrawRemovePopup(a_state)) {
			RequestManageRemove(a_state);
		}
		// A heading's Edit waits for it too: the edits given up, the category editor opens.
		switch (DrawUnsavedPopup(a_state, kDiscardPopup, Strings::Get(Text::kDiscardEdits), Strings::Get(Text::kKeepEditing))) {
		case UnsavedChoice::kFirst:
			SelectManaged(a_state, a_state.discardFor);
			if (const auto folder = std::exchange(a_state.folderForm.editAfterDiscard, 0)) {
				OpenFolderEditor(a_state, folder);
			}
			break;
		case UnsavedChoice::kSecond:
			a_state.folderForm.editAfterDiscard = 0;
			break;
		case UnsavedChoice::kNone:
			break;
		}
		if (DrawUnsavedPopup(a_state, kDiscardDuplicatePopup, Strings::Get(Text::kDiscardEdits), Strings::Get(Text::kKeepEditing)) == UnsavedChoice::kFirst) {
			SelectManaged(a_state, a_state.manage.outfit);  // the edits given up: the outfit as saved
			RequestManageDuplicate(a_state);
		}
		switch (DrawLeavePopup(a_state, DrawUnsavedLine, SaveReason(a_state), DrawSaveChangeLines)) {
		case LeaveChoice::kSave:
			a_state.missingThen = MissingThen::kSaveAndLeave;
			if (!OpenMissingItems(a_state, a_state.manage.outfit)) {
				SaveBeforeLeave(a_state);
			}
			break;
		case LeaveChoice::kDiscard:
			FillManageForm(a_state, a_state.manage.outfit);
			Leave(a_state, *std::exchange(a_state.leave, std::nullopt));
			break;
		case LeaveChoice::kBack:
		case LeaveChoice::kNone:
			break;
		}
	}

	// A heading's Edit opens the category editor in the right column, the selected outfit let go
	// first (asking first while it has unsaved edits); its edits are saved shortly after the last
	// one (never while the name is typed or cannot be kept) and as it is left: an outfit selected,
	// another Edit, the page left.
	void TakeFolderClicks(State& a_state, std::uint32_t a_editFolder, const FolderEditorResult& a_editor, ManageFormClick a_formClick)
	{
		if (a_editFolder != 0) {
			QueueMenuSound(kOkSound);
			if (HasManageEdits(a_state)) {
				a_state.discardFor = -1;
				a_state.folderForm.editAfterDiscard = a_editFolder;
				ImGui::OpenPopup(kDiscardPopup);
			} else {
				if (a_state.manage.outfit >= 0) {
					SelectManaged(a_state, -1);
				}
				OpenFolderEditor(a_state, a_editFolder);
			}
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
		if (a_formClick == ManageFormClick::kNewFolder) {
			QueueMenuSound(kOkSound);
			a_state.folderForm.newName.fill('\0');
			a_state.folderForm.newIcon = OutfitAt(a_state, a_state.manage.outfit).icon.key;  // the outfit's icon, without its colour
			a_state.error.clear();
			a_state.focusNameField = true;
			ImGui::OpenPopup(kNewFolderPopup);
		}
	}

	// Selecting an outfit starts its edits and shows it on the preview; a second click on
	// it deselects it. Either asks first while the selected one has unsaved edits. Apply first
	// lists the ticked items the player does not carry (DrawNotCarriedPopup), then asks when it
	// has anything to say (ApplyNeedsConfirm), else dresses at once. A category's Edit shows its
	// editor in place of the outfit's form (TakeFolderClicks).
	void DrawManagePage(State& a_state)
	{
		if (std::exchange(a_state.openLeave, false)) {
			ImGui::OpenPopup(kLeavePopup);
		}
		auto& form = a_state.manage;
		form.nameProblem = form.outfit >= 0 ? OutfitNameProblem(a_state, form.name, form.outfit) : std::string{};
		form.itemProblem = NpcOnlyProblem(a_state, form.pieces);
		BeginPageDisabled(a_state);
		BrowserControls    controls;
		int                clicked = -1;
		std::uint32_t      editFolder = 0;
		auto               formClick = ManageFormClick::kNone;
		FolderEditorResult folderEditor;
		if (BeginColumns("manage")) {
			NextColumn();
			Theme::LabelText(Strings::Get(Text::kOutfitList));
			controls = DrawBrowserControls(a_state, a_state.manageBrowser, true);
			clicked = DrawOutfitList(a_state, a_state.manageBrowser, a_state.manage.outfit, false, nullptr, &editFolder);
			NextColumn();
			ResetCellBaseline();
			if (a_state.folderForm.folder != 0) {
				folderEditor = DrawFolderEditor(a_state);
			} else {
				formClick = DrawManageForm(a_state);
			}
			EndColumns();
		}
		if (!a_state.error.empty()) {
			DrawError(a_state.error);
		}
		const auto action = DrawManageButtons(a_state, controls.escapeTaken);
		const bool storage = DrawStorageLink(a_state);
		EndButtonRow();
		EndPageDisabled();

		if (storage) {
			OpenStoredItems(a_state);
		}
		if (clicked >= 0) {
			const int target = clicked == a_state.manage.outfit ? -1 : clicked;
			if (HasManageEdits(a_state)) {
				a_state.discardFor = target;
				a_state.folderForm.editAfterDiscard = 0;
				ImGui::OpenPopup(kDiscardPopup);
			} else {
				CloseFolderEditor(a_state);
				SelectManaged(a_state, target);
			}
		}
		TakeFolderClicks(a_state, editFolder, folderEditor, formClick);
		if (formClick == ManageFormClick::kEdit) {
			QueueMenuSound(kOkSound);
			OpenEditPage(a_state);
		} else if (formClick == ManageFormClick::kIcon) {
			QueueMenuSound(kOkSound);
			a_state.iconPicker = { .pick = a_state.manage.icon };
			ImGui::OpenPopup(kIconPopup);
		} else if (formClick == ManageFormClick::kSave) {
			QueueMenuSound(kOkSound);
			a_state.missingThen = MissingThen::kSave;
			if (!OpenMissingItems(a_state, a_state.manage.outfit)) {
				ImGui::OpenPopup(kManageConfirmPopup);
			}
		} else if (formClick == ManageFormClick::kDuplicate) {
			QueueMenuSound(kOkSound);
			if (HasManageEdits(a_state)) {
				ImGui::OpenPopup(kDiscardDuplicatePopup);
			} else {
				RequestManageDuplicate(a_state);
			}
		} else if (formClick == ManageFormClick::kRemove) {
			QueueMenuSound(kOkSound);
			ImGui::OpenPopup(kRemovePopup);
		} else if (formClick == ManageFormClick::kCleanUp) {
			QueueMenuSound(kOkSound);
			// With no piece loaded nothing would be left: the outfit itself goes, after its popup.
			if (OutfitAt(a_state, a_state.manage.outfit).pieces.empty()) {
				ImGui::OpenPopup(kRemovePopup);
			} else {
				a_state.missingThen = MissingThen::kCleanUp;
				OpenMissingItems(a_state, a_state.manage.outfit);
			}
		}
		if (action == ManageAction::kApply) {
			QueueMenuSound(kOkSound);
			// Unsaved edits are saved first, which asks about the pieces that are not loaded.
			a_state.missingThen = MissingThen::kApply;
			if (!HasLibraryEdits(a_state) || !OpenMissingItems(a_state, a_state.manage.outfit)) {
				StartManageApply(a_state);
			}
		} else if (action == ManageAction::kCancel) {
			RequestLeave(a_state, { .exit = true });
		}
		DrawManagePopups(a_state);
		DrawStoragePopups(a_state);
		if (a_state.page == Page::kManage && a_state.folderForm.folder != 0 && !folderEditor.holdsSave && TakeAutosaveDue(a_state)) {
			SaveFolderEdits(a_state);
		}
	}

	// --- Edit page ------------------------------------------------------------

	PieceList EditPieces(const State& a_state)
	{
		return { a_state.editTicked.get(), &a_state.editShown, &a_state.editShownHeading,
			a_state.editShownFromChest ? Theme::HeadingIcon::kChest : Theme::HeadingIcon::kBareForm };
	}

	// "\"A\", \"B\"": over the pieces nobody carries, the outfits they come
	// from (State::editOutfitNames).
	std::string EditShownHeading(const std::vector<std::string>& a_names)
	{
		std::string names;
		for (const auto& name : a_names) {
			names += (names.empty() ? "" : Strings::Get(Text::kListSeparator)) + Strings::Format(Text::kQuotedName, name);
		}
		return names;
	}

	// Ticks `a_ticked` of the Edit page as the preview shows them: as they are, or for a layer
	// over what they wear now (OverWorn), less the outfit's own pieces as the library, the
	// Wardrobe page's edits and the ticks have them.
	std::vector<std::size_t> EditShown(const State& a_state, std::vector<std::size_t> a_ticked)
	{
		const auto& form = a_state.manage;
		if (!form.layer) {
			return a_ticked;
		}
		auto own = OutfitAt(a_state, form.outfit).pieces;
		own.insert(own.end(), form.pieces.begin(), form.pieces.end());
		own.insert(own.end(), a_ticked.begin(), a_ticked.end());
		return OverWorn(a_state, own, a_ticked, form.keepBeneath);
	}

	// The Edit page's ticks as the preview shows them (EditShown).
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
	// preview already shows (EditPreview); its pieces stay listed, and the heading over those
	// nobody carries names it when it brings one. The Dress page's ticks stay as they were.
	// Contract: an outfit is selected on the Load page.
	void AddToEdit(State& a_state)
	{
		const auto& outfit = OutfitAt(a_state, a_state.previewedOutfit);
		const auto  ticked = EditLoadTicks(a_state);
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			a_state.editTicked[i] = std::ranges::binary_search(ticked, i);
		}
		const bool bringsUncarried = std::ranges::any_of(outfit.pieces, [&a_state](std::size_t a_piece) {
			return a_state.request.pieces[a_piece].group == CaptureWindow::PieceGroup::kNotCarried && !std::ranges::binary_search(a_state.editShown, a_piece);
		});

		std::vector<std::size_t> shown;
		std::ranges::set_union(a_state.editShown, outfit.pieces, std::back_inserter(shown));
		a_state.editShown = std::move(shown);
		auto& names = a_state.editOutfitNames;
		if (bringsUncarried && std::ranges::find(names, outfit.name) == names.end()) {
			names.push_back(outfit.name);
			a_state.editShownHeading = EditShownHeading(names);
			a_state.editShownFromChest = false;
		}
	}

	// The Load page's selected chest's items listed on the page, none of them ticked; the
	// heading over those nobody carries names the chest when it brings one.
	// Contract: a chest is selected on the Load page.
	void AddChestToEdit(State& a_state)
	{
		const auto&              chest = ChestAt(a_state, a_state.previewedChest);
		const bool               bringsUncarried = std::ranges::any_of(chest.pieces, [&a_state](std::size_t a_piece) {
			return a_state.request.pieces[a_piece].group == CaptureWindow::PieceGroup::kNotCarried && !std::ranges::binary_search(a_state.editShown, a_piece);
		});
		std::vector<std::size_t> shown;
		std::ranges::set_union(a_state.editShown, chest.pieces, std::back_inserter(shown));
		a_state.editShown = std::move(shown);
		auto& names = a_state.editOutfitNames;
		if (bringsUncarried && std::ranges::find(names, chest.name) == names.end()) {
			names.push_back(chest.name);
			a_state.editShownHeading = EditShownHeading(names);
			a_state.editShownFromChest = true;
		}
	}

	// Ticks exactly the edited pieces, which the preview already shows; they stay listed
	// while the page is open, those nobody carries under the outfit's heading. The
	// Dress page's ticks stay as they were.
	void OpenEditPage(State& a_state)
	{
		const auto& form = a_state.manage;
		const auto& name = OutfitAt(a_state, form.outfit).name;
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			a_state.editTicked[i] = std::ranges::binary_search(form.pieces, i);
		}
		a_state.editShown = form.pieces;
		// The title is the name as entered on the Wardrobe page, saved or not; none entered, the saved one.
		const auto entered = Trimmed(form.name.data());
		a_state.editTitle = entered.empty() ? name : entered;
		a_state.editOutfitNames = { name };
		a_state.editShownHeading = EditShownHeading(a_state.editOutfitNames);
		a_state.editShownFromChest = false;
		GoToPage(a_state, Page::kEdit);
	}

	// Use Selected Items makes the ticks the edited pieces, which the preview already shows;
	// Back and Escape leave them, and the preview shows them again. Nothing is written.
	// Add from Wardrobe... opens the Load page, whose Load adds to the ticks.
	void DrawEditPage(State& a_state)
	{
		ImGui::BeginDisabled(a_state.status != Status::kEditing);
		const auto list = EditPieces(a_state);
		// A layer shows over what they wear, so each tick shows the whole preview anew.
		if (DrawPieceRows(a_state, list, !a_state.manage.layer) && a_state.manage.layer) {
			QueuePreview(a_state, EditPageShown(a_state));
		}
		const auto links = DrawPieceCount(a_state, list, true);
		DrawPreviewToggle(a_state, list, &EditPageShown);
		DrawInViewToggle(a_state, list, &EditPageShown);
		const char* useLabel = Strings::Get(Text::kUseSelectedItems);
		BeginButtonRow({ useLabel, Strings::Get(Text::kBack) });
		const auto ticked = Ticked(a_state, list);
		const bool use = ReasonButton(useLabel, ReasonIf(ticked.empty(), kNeedPiece));
		ImGui::SameLine();
		const bool back = Theme::Button(Strings::Get(Text::kBack)) || (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId));
		EndButtonRow();
		ImGui::EndDisabled();

		if (links.wardrobe || links.chest) {
			QueueMenuSound(kOkSound);
			a_state.previewedOutfit = -1;
			a_state.previewedChest = -1;
			a_state.loadTarget = LoadTarget::kEdit;
			a_state.loadSource = links.chest ? LoadSource::kChests : LoadSource::kOutfits;
			GoToPage(a_state, Page::kLoad);
		} else if (use) {
			QueueMenuSound(kOkSound);
			a_state.manage.pieces = ticked;
			a_state.manage.excluded = ExcludedAmong(a_state, ticked, a_state.manage.excluded);
			if (!a_state.manage.excluded.empty() || a_state.manage.layer) {
				QueuePreview(a_state, ManagedPreview(a_state));  // else the preview shows the ticks already
			}
			GoToPage(a_state, Page::kManage);
		} else if (back) {
			QueueMenuSound(kCancelSound);
			QueuePreview(a_state, ManagedPreview(a_state));
			GoToPage(a_state, Page::kManage);
		}
	}
}
