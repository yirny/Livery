// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The capture window's constants, state and shared helpers, private to CaptureWindow.cpp
// (the window and its tab column, the Dress and Save pages), OutfitPages.cpp (the
// outfit browser and lists, the Load, the Wardrobe page and Edit pages),
// SituationPage.cpp (the Situations page), ChestPages.cpp (the Chests page and the chest
// editor), StoragePages.cpp (the Wardrobe page's storage popups), GroupPages.cpp (the Groups
// page) and GroupEditor.cpp (its group editor). The
// helpers are defined in CaptureWindow.cpp, the pages in their own files; each definition
// carries its comment.
//
// Contract: included after PCH.h. The functions that take a State run with State::mutex
// held: the draw functions in the capture menu's PostDisplay, as CaptureWindow.h describes.

#include "CaptureWindow.h"
#include "CollectionIcon.h"
#include "GroupIcon.h"
#include "SituationIcon.h"
#include "OutfitBrowser.h"
#include "StorageBrowser.h"
#include "Strings.h"
#include "VariationRules.h"
#include "sarrai/Theme.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace CaptureWindow::Internal
{
	using Text = Strings::Text;  // the player-facing texts, in the chosen language (Strings::Get)

	constexpr std::size_t kNameCapacity = 64;                // bytes, UTF-8, including the terminator
	constexpr float       kMaxWindowHeightRatio = 0.9f;      // of the screen height: the window, or a popup, its lists scroll to keep within
	constexpr const char* kConfirmPopup = "Replace items?";  // IDs shared by OpenPopup and BeginPopupModal
	constexpr const char* kCreateApplyPopup = "Apply outfit?###createAndApply";
	// Before a save that updates an outfit with pieces whose form is not found (DrawMissingItemsPopup).
	constexpr const char* kMissingItemsPopup = "Missing items";
	// the Wardrobe page's popups.
	constexpr const char* kManageApplyPopup = "Apply outfit?";
	constexpr const char* kRemovePopup = "Remove outfit?";
	constexpr const char* kNotCarriedPopup = "Items not carried";
	constexpr const char* kIconPopup = "Choose icon";
	constexpr const char* kRestorePopup = "Restore original outfit?";
	constexpr const char* kRevertPopup = "Revert changes?";  // the Edit page's Revert Changes
	// Clear Group Outfits, the Dress page's on a group target and the Groups page's
	// (DrawClearGroupPopup).
	constexpr const char* kClearGroupPopup = "Clear group outfits?";
	// The Dress page's alert when the window's close or a switch of the target, from any page,
	// would drop a group target's changed ticks (HasUnappliedTicks).
	constexpr const char* kApplyChangesPopup = "Apply changes?";
	// The Dress page's Update: `Update X?` over what it removes from and adds to the outfit (DrawUpdateWornPopup).
	constexpr const char* kUpdateWornPopup = "Update outfit?";
	// Reasons a button is greyed out, shown on hover (and in the empty name field).
	constexpr Strings::Ref kNeedName{ Strings::Text::kNeedName };
	constexpr Strings::Ref kNeedPiece{ Strings::Text::kNeedPiece };
	constexpr Strings::Ref kNeedOutfit{ Strings::Text::kNeedOutfit };
	constexpr Strings::Ref kAddFrom{ Strings::Text::kAddFrom };  // the words of the links under a piece list, before their icon (DrawCountLink)
	constexpr float        kLinkRowGap = 4.0f;                   // pixels at 1080p, between those two links, on top of a next line's own gap
	constexpr Strings::Ref kNoOutfits{ Strings::Text::kNoOutfits };
	constexpr Strings::Ref kNoLoadedPiece{ Strings::Text::kNoLoadedPiece };
	// Manage Stored Items, with its Stored Items and Your Inventory tabs (StoragePages.cpp,
	// docs/wardrobe-storage.md).
	constexpr const char* kStoredItemsPopup = "Stored items";
	// Inside Manage Stored Items, before a Take of items NPCs wear (DrawTakeWornPopup).
	constexpr const char* kTakeWornPopup = "Take worn items";
	// Before an update whose saved item differs from a piece's designated one (DrawDesignationPopup).
	constexpr const char* kDesignationPopup = "Designated items";
	// The last save's stored items (DrawStoreLog): Retrieve's popup, and the one that explains the
	// storage after the first save that stored an item.
	constexpr const char* kRetrievePopup = "Retrieve items";
	constexpr const char* kStorageIntroPopup = "Wardrobe storage";
	// The Dress page's alert when the window's close or a switch of the target, from any page,
	// would give the player's items to an NPC who is not their follower (GiftPieces).
	constexpr const char* kGivePopup = "Give items?";
	// The Dress page's word before a tick takes an item from an NPC it is on loan to (LentAsk).
	constexpr const char* kTakeLentPopup = "Take item";
	// The item dropdown (ItemDropdown.cpp, docs/wardrobe-storage.md §8.7), and inside it the
	// question of its Store when the player has several items of the kind.
	constexpr const char* kItemDropdown = "##itemDropdown";
	constexpr const char* kStoreWhichPopup = "Store which item";
	// Seconds from a line's lighting to its fill gone: a condition opened from the Applies text,
	// the line of a save's stored items.
	constexpr double kLightSeconds = 1.5;
	// The Chests page's and the chest editor's (docs/chest-ui.md).
	constexpr const char*  kChestCreatePopup = "New chest";
	constexpr const char*  kChestRemovePopup = "Remove chest?";
	constexpr const char*  kChestColorPopup = "Collection color";  // the colour picker; its title is not shown
	constexpr Strings::Ref kNeedChest{ Strings::Text::kNeedChest };
	constexpr Strings::Ref kNoChests{ Strings::Text::kNoChests };
	constexpr Strings::Ref kNoChanges{ Strings::Text::kNoChanges };
	// Seconds after the last edit before the Situations page and the chest editor save (ScheduleAutosave).
	constexpr double       kAutosaveDelay = 0.5;
	constexpr Strings::Ref kWornAlready{ Strings::Text::kWornAlready };
	// A piece list row of an item the player would not get (Request::carriedOnly): its opacity
	// and its hover text. Shared by the piece lists of CaptureWindow.cpp and OutfitPages.cpp.
	constexpr float        kNotCarriedAlpha = 0.5f;
	constexpr Strings::Ref kNotCarriedHint{ Strings::Text::kNotCarriedHint };
	// A layer's name, 0xRRGGBB, wherever its icon carries the badge (RowIconOf, OutfitRun and the
	// summary line).
	constexpr std::uint32_t kLayerNameRgb = 0xA4C4EA;

	// A greyed button's reason (one of the texts above) while `a_when`, else nullptr.
	inline const char* ReasonIf(bool a_when, const char* a_reason)
	{
		return a_when ? a_reason : nullptr;
	}
	// Frames the window's place is pinned after Open or a page change: an
	// auto-resized window fits new content a frame late, and PlaceWindow sees
	// the fitted height a frame after that.
	constexpr int kRecentreFrames = 3;
	// One heading per CaptureWindow::PieceGroup.
	constexpr std::size_t kPieceGroupCount = static_cast<std::size_t>(CaptureWindow::PieceGroup::kNotCarried) + 1;
	using GroupHeadings = std::array<std::string, kPieceGroupCount>;

	// The outfit browser's Filter dropdown, hidden for now; its code stays, as it is likely
	// to return (docs/outfit-management-ui.md §1).
	constexpr bool kShowFilter = false;

	// The piece list's columns, in their order (State::sortColumn).
	constexpr int                     kNameColumn = 0;
	constexpr int                     kTypeColumn = 1;
	constexpr int                     kSlotColumn = 2;
	inline std::array<const char*, 3> ColumnLabels()
	{
		return { Strings::Get(Strings::Text::kColumnName), Strings::Get(Strings::Text::kColumnType), Strings::Get(Strings::Text::kColumnSlot) };
	}

	// What an outfit row carries while it is dragged (OfferOutfitDrag), and a category's heading in
	// an outfit list (FolderPayload).
	constexpr const char* kOutfitPayload = "LiveryOutfit";
	constexpr const char* kFolderPayload = "LiveryFolder";
	// A button of a centred row: its label and the icon before it, if any (Theme::Button), or an
	// outfit's icon after it (`after`, Theme::Button(label, icon)); with `parts`, those drawn in
	// place of both, the label its ID (Theme::Button(id, parts)).
	struct RowButton
	{
		RowButton(const char* a_label, Theme::HeadingIcon a_icon = Theme::HeadingIcon::kNone, std::span<const Theme::SubtitleRun> a_parts = {}) :
			label(a_label), icon(a_icon), parts(a_parts) {}
		RowButton(const char* a_label, const Theme::RowIcon* a_after) :
			label(a_label), after(a_after) {}

		const char*                         label;
		Theme::HeadingIcon                  icon = Theme::HeadingIcon::kNone;
		const Theme::RowIcon*               after = nullptr;
		std::span<const Theme::SubtitleRun> parts;
	};

	// A row of the Dress page's list: a piece's own row (`item` -1), or one of its real items
	// (an index into Piece::items, docs/wardrobe-storage.md §8.3).
	struct PieceRow
	{
		std::size_t piece = 0;
		int         item = -1;
		// Under a loaded outfit's heading: the library id of the outfit whose designated item for
		// the piece cannot be ticked (StandInFor, §8.4); 0 for none. The tick stays the row's own:
		// the Dress page's row shows its own item with a warning that names the designated one,
		// the Edit page's the designated item with a warning.
		std::uint32_t standIn = 0;
	};

	// The marks after a piece's name in a tick row (PieceMarksOf, ItemMarksOf), in order, with the
	// hover text of each: enchanted, tempered, a favorite, on loan, a copy, on loan to an NPC, a
	// stand-in's warning (StandInMarksOf).
	struct PieceMarks
	{
		std::array<Theme::RowMark, 7>     marks{};
		std::array<const std::string*, 7> texts{};  // into the piece's or the item's fields; nullptr for a mark with none
		std::size_t                       count = 0;

		std::span<const Theme::RowMark> Shown() const { return std::span(marks).first(count); }
	};

	// How an outfit's details list its pieces (the Wardrobe page's, the Situations page's). Only
	// the display order: the outfit's own list keeps its order, which goes into the library and
	// decides what counts as an unsaved edit.
	struct OutfitPieceOrder
	{
		int                      column = kNameColumn;  // kNameColumn or kTypeColumn
		bool                     descending = false;
		std::vector<std::size_t> source;  // the list last sorted
		std::vector<std::size_t> shown;   // `source` as the rows show it
	};

	struct OutfitPayload
	{
		int           from = -1;   // the situation it is dragged from: index into request.situations; -1 for the outfit list
		std::uint32_t outfit = 0;  // its library id
	};

	// The outfit the drag on now carries; nullptr for none.
	inline const OutfitPayload* DraggedOutfit()
	{
		const auto* payload = ImGui::GetDragDropPayload();
		return payload && payload->IsDataType(kOutfitPayload) ? static_cast<const OutfitPayload*>(payload->Data) : nullptr;
	}

	struct FolderPayload
	{
		std::uint32_t folder = 0;  // Request::folders' id
	};

	// Sound descriptors in Skyrim.esm, whose load index is always 00.
	constexpr RE::FormID kOpenSound = 0x0003F2BD;    // UIMenuBladeOpenSD
	constexpr RE::FormID kOkSound = 0x0003C751;      // UIMenuOKSD
	constexpr RE::FormID kCancelSound = 0x0003C752;  // UIMenuCancelSD
	constexpr RE::FormID kFocusSound = 0x0003C759;   // UIMenuFocus

	enum class Status
	{
		kClosed,
		kEditing,
		kSaving  // Create, Confirm, Apply or Restore pressed; waiting for the handler to Close(), SetOutfits() or SetError()
	};

	enum class Page
	{
		kCapture,  // the Dress page
		kSave,
		kLoad,
		kManage,      // the Wardrobe page
		kEdit,        // the Wardrobe page's piece editor
		kSituations,  // the Situations page
		kGroups,      // the Groups page (docs/npc-groups.md §9)
		kChests,      // the Chests page (docs/chest-ui.md)
		kChestEdit,   // the chest editor, reached from the Chests page
		kAppearance   // the window's skin and menu sounds (Settings)
	};

	// Where the Load page's Load goes, and what its list offers.
	enum class LoadTarget
	{
		kInventory,  // the Dress page: what it loads is listed under a heading of its own (ShownSource)
		kEdit,       // the Edit page: an outfit's items join the ticks, a chest's are listed
		kChest       // the chest editor: the items join the chest's
	};

	enum class LoadSource
	{
		kOutfits,
		kChests
	};

	struct InputRecord
	{
		enum class Kind
		{
			kKey,
			kMouseButton,
			kMouseWheel,
			kChar
		};
		Kind  kind;
		int   code;  // ImGuiKey / mouse button / UTF-16 code unit
		bool  down;
		float wheel;  // wheel steps
	};

	// --- State ----------------------------------------------------------------

	// the Wardrobe page's selected outfit, as the library has it, and its ticks (docs/wardrobe-edit.md
	// §2.2); selecting another outfit, or SetOutfits, starts them again from the library and the rows.
	struct ManageForm
	{
		int                      outfit = -1;          // index into request.existingOutfits; -1 for none selected
		std::vector<std::size_t> pieces;               // its loaded pieces: indices into request.pieces, ascending
		bool                     layer = false;        // its layer flag
		bool                     keepBeneath = false;  // its Keep items beneath flag, which counts only with `layer`
		// The armor (FormIDs, ascending) of `pieces` unticked in its piece list, which the row the
		// ticks are for (TickRow) has the outfit leave off; never every one of `pieces`. Saved there
		// as they change while that row holds the outfit (SavesManageTicks), else Wear Now's choice.
		std::vector<std::uint32_t> excluded;
		// The outfit of the other kind selected with it (a layer with a base, or a base with a
		// layer; docs/wardrobe-edit.md §2.1), which the right column does not show: its library id
		// (0 for none) and its ticks as `excluded`, kept as they were while it was shown.
		struct Paired
		{
			std::uint32_t              id = 0;
			std::vector<std::uint32_t> excluded;
		};
		Paired paired;
	};

	// The Wardrobe page's categories (docs/outfit-categories.md §6): the category editor, shown in
	// the page's right column in place of an outfit's form while `folder` is set, its edits saved
	// as they are made (ScheduleAutosave), and the New category popup's field.
	struct FolderForm
	{
		std::uint32_t                   folder = 0;              // the category the editor edits: Request::folders' id; 0 for none
		std::array<char, kNameCapacity> name{};                  // its name as edited
		std::string                     icon;                    // its icon as edited (FolderInfo::icon)
		std::array<char, kNameCapacity> newName{};               // the New category popup's name field
		std::string                     newIcon;                 // and its icon: as it opens, the selected outfit's, or from Add Category... the icon list's first
		bool                            newMovesOutfit = false;  // the popup puts the selected outfit in the new category (the Category field's New Category...)
	};

	// The Edit page's session (docs/wardrobe-edit.md §3): the Wardrobe page's selected outfit
	// (ManageForm::outfit, which stays it while the page is open) as edited, its items being the
	// page's ticks (State::editTicked). Each edit is written shortly after the last one
	// (ScheduleAutosave); the fields keep what the user left in them across the writes.
	struct EditForm
	{
		bool                            open = false;  // from Edit... to the end of the session (Done, or a close)
		std::array<char, kNameCapacity> name{};        // as typed; one that cannot be kept is written as the outfit's own
		OutfitIcons::Icon               icon;
		bool                            layer = false;
		bool                            keepBeneath = false;  // kept while `layer` is off, written only with it
		// The outfit as the session began, which Revert Changes writes back (Request::onEditRevert):
		// greyed while the outfit is so and nothing waits to be written.
		CaptureWindow::ExistingOutfit start;
	};

	// The Choose icon popup (the Wardrobe page's and the Save page's Create tab's) while it is open.
	struct IconPicker
	{
		OutfitIcons::Icon            pick;        // the choice, from the edited icon as it opens; OK hands it back
		std::optional<std::uint32_t> hoverColor;  // the colour the mouse was over last frame, which every icon shows
	};

	// A picker popup (DrawFormPicker) while it is open: its search, the entries it lists (indices
	// into its source's entries) and its options' row as last drawn (px; 0 before). The source
	// keeps the ticked ones.
	struct FormPickerState
	{
		std::array<char, OutfitBrowser::kSearchCapacity> search{};
		std::vector<std::size_t>                         shown;
		float                                            optionsWidth = 0.0f;
	};

	// One situation of the Situations page as edited, in request.situations' order.
	struct SituationEntry
	{
		std::array<char, kNameCapacity> name{};
		std::string                     nameBefore;      // its name as its field's edit began, put back for an empty or taken one
		OutfitRows::Row                 row;             // the actor's row for it
		bool                            folded = false;  // its heading in the Situation List is folded
		SituationRules::Rules           rules;           // its conditions as edited; none for the Default
		std::string                     color;           // its palette key; "" for the Default
	};

	// the Situations page's edits, kept while the window is open; a change a handler made
	// (SetOutfits) and Discard Changes start them again from the request.
	struct SituationForm
	{
		std::vector<SituationEntry> entries;
		// The entries after the Default as the Situation List shows them, top to bottom: indices
		// into entries, in request.situations' order until the user drags one.
		std::vector<std::size_t> order;
		// Per entry, the entries lower in the list that apply whenever it does, so it is never
		// worn (SituationRules::CoveredBy), nearest first; empty for none. Worked out again before
		// the page draws after `neverWornStale` was set: the form refilled, a condition or the
		// order edited.
		std::vector<std::vector<std::size_t>> neverWornBy;
		bool                                  neverWornStale = true;
		int                                   selected = -1;               // the one the Edit situation popup and Remove's popup are for: index into entries; -1 for none
		bool                                  editing = false;             // the Edit situation popup is open, as the page's frame began
		bool                                  duplicateAfterSave = false;  // the selected one is duplicated once the running save took
		std::uint32_t                         viewedOutfit = 0;            // the library outfit selected in either list, on the preview and in the third column while that is open; 0 for none
		bool                                  detailsOpen = false;         // the third column is open (a row's chevron): it shows `viewedOutfit`'s details
		bool                                  detailsShown = false;        // that column is drawn this frame: set by Draw, which widens the window for it and keeps its left edge as it opens or closes
		int                                   viewedRow = -1;              // the entry under whose heading it was selected, whose row its piece list's ticks edit; -1 for the outfit list's (read only)
		bool                                  scrollToSelected = false;    // the Situation List scrolls to the selected heading on its next draw
		int                                   nameEditing = -1;            // the entry whose name field is active: index into entries; -1 for none
		ImGuiID                               nameField = 0;               // that field's ImGui ID
		int                                   dragHover = -1;              // the folded heading a drag hovers: index into entries; -1 for none
		int                                   warningHovered = -1;         // the heading whose never-worn mark is hovered, this frame so far: index into entries; -1 for none
		double                                dragHoverSince = 0.0;        // since when, ImGui::GetTime() seconds
		float                                 outfitPaneHeight = 0.0f;     // the right pane's height with the outfit list, last drawn; the Situation List keeps it
		std::array<char, kNameCapacity>       newName{};                   // the New situation popup's field
		std::string                           colorPick;                   // the Edit situation popup's colour popup: the choice
		std::string                           colorHover;                  // the swatch under the mouse last frame; "" for none
		// A base dropped on the Default while it has items not in the Wardrobe, held until the
		// popup that asks is answered, and where on the row it goes (DropOnSituation's index).
		std::optional<OutfitPayload> heldDrop;
		std::size_t                  heldDropIndex = 0;
		// The Place or Spell row the Add place or Add spell popup adds to: index into the selected
		// entry's rules.rows; or, with `formNewKind`, the kind Add Condition... chose, whose row the
		// popup's Add puts last, with what it adds (nothing while it is not open).
		int                                 formRow = -1;
		std::optional<SituationRules::Kind> formNewKind;
		// The Edit situation popup: the width of a column of the page and the gap between two,
		// last drawn, which its columns take; the condition clicked in its Applies text
		// (index into the selected entry's rules.rows; -1 for none), lit from `editorFocusFrom`
		// (ImGui::GetTime() seconds) and scrolled to while `editorScroll` frames remain, its
		// height as last drawn; whether a popup was open over it at the end of the last frame (its
		// Escape closed that, not the editor); whether it is still centred on the screen
		// (BeginModal), not yet dragged; its height under its columns' content (the button row and
		// the padding), as last drawn, which its scroll areas leave room for (EditorAreaCap);
		// the width its Random Outfit (for #{Name}) line with its (?) took, as last drawn, which
		// widens its settings' column past a column of the page for a long name.
		float  paneWidth = 0.0f;
		float  columnGap = 0.0f;
		float  randomLineWidth = 0.0f;
		int    editorFocus = -1;
		double editorFocusFrom = 0.0;
		int    editorScroll = 0;
		float  editorFocusHeight = 0.0f;
		bool   editorPopupAbove = false;
		bool   editorCentred = true;
		float  editorBelow = 0.0f;
		// The outfit whose slider is open under its row in the Edit situation popup's Selection
		// Chances list; 0 for none.
		std::uint32_t chancesOpen = 0;
		// The Add place popup's choice, in the order it shows them (request.places.At).
		int placePick = 0;
		// The Add spell popup: its picker (its shown entries index the list OfferedSpells picks),
		// Show all spells, Show player spells, and the spells ticked, in the order they were
		// ticked: copies, which stay as the search or the checkboxes change what is listed.
		FormPickerState                    spellPicker;
		bool                               spellShowAll = false;
		bool                               spellShowPlayer = false;
		std::vector<SituationRules::Spell> spellPicks;
		// The Edit situation popup's conditions as last handed to Request::onCheckConditions, at
		// `checkedAt` (ImGui::GetTime() seconds), with the ask's number and whether it was
		// answered (SetConditionsHeld); the last answer taken: whether each condition is met now,
		// one per row of the rules it was asked for, kept while the same rows are asked again;
		// empty for none yet, and again once other rows are asked.
		std::vector<SituationRules::Row> checkedRows;
		double                           checkedAt = 0.0;
		std::uint32_t                    checkAsk = 0;
		bool                             checkAnswered = false;
		std::vector<bool>                conditionsHeld;
		// The Situation List's ask what applies now (Request::onCheckSituations), as checkedRows'
		// ask: its number, when it was made, whether it was answered (SetSituationsNow); the last
		// answer taken, the situation worn first, kept while the next ask waits, and whether one
		// was taken since the window opened.
		std::uint32_t          situationsAsk = 0;
		double                 situationsAskedAt = 0.0;
		bool                   situationsAnswered = false;
		bool                   situationsKnown = false;
		Situations::Applicable situationsNow;
	};

	// The chest editor's edits of the chest it opened on (docs/chest-ui.md), saved as they are
	// made (ScheduleAutosave); a change the handler made (SetOutfits) starts them again from
	// the chest.
	struct ChestForm
	{
		int                             chest = -1;  // index into request.chests; -1 for none
		std::array<char, kNameCapacity> name{};
		std::string                     titleName;  // the page's title: the name as last entered, not while it is typed nor when left empty
		std::vector<std::size_t>        pieces;     // its items as edited: indices into request.pieces, ascending
		std::vector<std::size_t>        takenOut;   // items taken out that nobody carries, listed left under their own heading until the page is left; ascending
		std::array<char, kNameCapacity> newName{};  // the New chest popup's field
		// The editor's visit (docs/wardrobe-storage.md §8.8), from its opening on the Chests page to
		// the page's leave: the chest's id (0 for none), its items as the visit began, and those
		// whose kind it chose; a leave the user asked for stores an item of the armor added and
		// chosen (RequestChestStore).
		std::uint32_t            visitChest = 0;
		std::vector<std::size_t> visitPieces;
		std::vector<std::size_t> chosen;
		// The editor's colour and the New chest popup's, each an OutfitIcons::kColors key.
		// `colorPick` is the colour popup's choice until OK; `colorHover` (empty for none) is the
		// swatch under the mouse last frame, shown in its place. `colorForNew` says OK writes `newColor`.
		std::string color{ std::string{ OutfitIcons::kDefaultColor } };
		std::string newColor{ std::string{ OutfitIcons::kDefaultColor } };
		std::string colorPick{ std::string{ OutfitIcons::kDefaultColor } };
		std::string colorHover;
		bool        colorForNew = false;
	};

	// Manage Stored Items' ticks (docs/wardrobe-storage.md §6), one per row of request.storage's
	// lists, its tab, and how the tab's list is searched, filtered and sorted; a change a handler
	// made (SetOutfits with the lists) unticks them all.
	struct StorageForm
	{
		bool                  inventoryTab = false;  // Your Inventory shown, not Stored Items
		std::vector<bool>     takeTicks;             // Stored Items': one per request.storage.stored
		std::vector<bool>     storeTicks;            // Your Inventory's: one per request.storage.storable
		StorageBrowser::State view;                  // the tab's search, filter and order: the search and the filter are both tabs'

		std::vector<std::size_t> takeAsked;  // the rows of request.storage.stored the open kTakeWornPopup would take
		// The lists, the tab or the request's outfits and collections changed (SetOutfits): the
		// view is refreshed before it is drawn next.
		bool refresh = true;
		// Retrieve's: one per request.storeLog.items, the player's ticked as it opens.
		std::vector<bool> retrieveTicks;
		bool              lightLog = false;   // a save just replaced the log: its line lights from the next frame
		double            logLitAt = -1.0;    // ImGui::GetTime() seconds it lit; below 0 for never
		bool              openIntro = false;  // open kStorageIntroPopup on the next frame
		float             logOffset = 0.0f;   // pixels from where the line began to its text's top, as drawn last
		float             logHeight = 0.0f;   // pixels, the line's height as drawn last; 0 before it is drawn
	};

	// One condition of the Groups page's editor as edited, with the label each of its forms shows
	// (GroupFormChoice::label), found as the edits are filled or as a form is added.
	struct GroupCondition
	{
		GroupRules::Row          row;
		std::vector<std::string> labels;  // one per row.forms
	};

	// The Groups page's order as dragged and the selected group as its editor left it, saved as
	// they are edited (ScheduleAutosave), and the selection; a change a handler made (SetOutfits)
	// takes the order from the request unless it lists the same groups, and the editor's edits
	// unless it left the selected group as it was (FillGroupForm).
	struct GroupForm
	{
		std::vector<std::size_t>        order;      // indices into request.groups, top to bottom as shown
		std::string                     selected;   // the selected group's key, which the editor and Remove are for; "" for none
		std::array<char, kNameCapacity> newName{};  // the New group popup's field
		// The editor (the page's right column): the selected group's name and conditions as
		// edited, filled from the request as the group is selected (FillGroupEdits).
		std::array<char, kNameCapacity> editName{};
		std::vector<GroupCondition>     conditions;
		// The editor's colour and the New group popup's, each an OutfitIcons palette key.
		// `colorPick` is the colour popup's choice until OK; `colorHover` (empty for none) is the
		// swatch under the mouse last frame. `colorForNew` says OK writes `newColor`.
		std::string color{ std::string{ OutfitIcons::kDefaultColor } };
		std::string newColor{ std::string{ OutfitIcons::kDefaultColor } };
		std::string colorPick{ std::string{ OutfitIcons::kDefaultColor } };
		std::string colorHover;
		bool        colorForNew = false;
		// The group to select once the running save of the edits took (its key; "" lets the
		// selection go); nullopt for none.
		std::optional<std::string> selectAfterSave;
		bool                       duplicateAfterSave = false;  // the selected group is duplicated once the running save took
		// The Add faction or Add race popup: the condition it adds to (index into
		// `conditions`; -1 for none), or with `pickerNewKind` the kind Add Condition... chose,
		// whose condition the popup's Add puts last with the choices ticked (nothing while it is
		// not open); its picker, the entries it lists (indices into request.groupFactions or
		// groupRaces, the ones offered) and those ticked, in the order they were ticked.
		int                             pickerRow = -1;
		std::optional<GroupRules::Kind> pickerNewKind;
		FormPickerState                 picker;
		std::vector<std::size_t>        pickerEntries;
		std::vector<std::size_t>        picks;
	};

	// What the Dress page's or the Edit page's Load listed under a heading of its own
	// (docs/wardrobe-storage.md §8.4; the Edit page's edited outfit too, docs/wardrobe-edit.md §3.2):
	// a library outfit or a chest, found again by id at SetOutfits, so the list follows a rename,
	// an edit or a removal made with the window open; or the Wardrobe's stored items.
	struct ShownSource
	{
		enum class Kind
		{
			kOutfit,
			kChest,
			kStorage  // the item rows in the Wardrobe's storage or on loan from it (PieceItem::place)
		};
		Kind                     kind = Kind::kOutfit;
		std::uint32_t            id = 0;  // the outfit's or the chest's; 0 for the stored items
		std::string              name;
		std::string              heading;         // over its rows: "\"#{Name}\"", or Stored Items (AddListSource)
		std::vector<std::size_t> pieces;          // an outfit's or a chest's: indices into request.pieces, ascending
		bool                     folded = false;  // its heading is closed (Theme::FoldListHeading); a Load of it lists it open
	};

	// The Dress page's Variations (docs/wardrobe-storage.md §8.6): the rows related to what was
	// ticked as it was made, kept while the user ticks its own rows (RefreshVariations).
	struct VariationList
	{
		// A row ticked as it was made, its related rows listed after it.
		struct Base
		{
			PieceRow row;
			bool     alone = false;  // listed with nothing related to it: no other heading listed it then (a row ticked here)
		};
		std::vector<Base>                  bases;
		std::vector<PieceRow>              ticks;           // the Dress page's ticks it last saw, by piece: a change it did not make makes it again
		std::vector<PieceRow>              rows;            // what it lists, in order (VariationRows)
		std::vector<VariationRules::Names> names;           // VariationRules::ReadNames of each request.pieces' look
		bool                               stale = true;    // made again at the next refresh: the request began, or the items were read again
		bool                               dirty = true;    // its rows found again at the next refresh: the outfits, the collections or the list's order changed
		bool                               picked = false;  // the ticks changed by a click on its own rows since the last refresh
	};

	// Where leaving a page with unsaved edits goes once they are saved or dropped: the
	// window's close (Escape), or a tab's page; the Wardrobe page with `manageOutfit`, the
	// library outfit to select there (the Situations page's Edit; 0 keeps its selection); the
	// Dress page with `loadChest`, the chest to load there (the chest editor's Dress with this
	// chest...; 0 for none); or the actor or group `switchTo` picked in the target dropdown
	// (RequestSwitch; nullopt for none), `page` then unused: the window keeps its page, or with
	// `pageAfterSwitch` shows that one once the switch took (the Groups page's Dress and Set
	// Situations).
	struct PendingLeave
	{
		bool                                       exit = false;
		Page                                       page = Page::kCapture;
		std::uint32_t                              manageOutfit = 0;
		std::uint32_t                              loadChest = 0;
		std::optional<CaptureWindow::TargetChoice> switchTo;
		std::optional<Page>                        pageAfterSwitch;
	};

	// A save a popup holds until it is answered (AsksDesignations): the Dress page's
	// Update, or the Save page's save with the row Create and Apply gives it.
	struct HeldSave
	{
		bool                       updateWorn = false;
		std::optional<std::size_t> applyRow;
	};

	// The Dress page's click that would tick an item on loan to an NPC (PieceItem::lentTo,
	// docs/wardrobe-storage.md §8.3), held for kTakeLentPopup: its piece and its row's values and
	// borrower, read again as the popup draws (a dressing may list the items anew).
	struct LentAsk
	{
		std::size_t            piece = 0;
		StorageRules::Identity item;
		std::uint32_t          lentTo = 0;
		bool                   variation = false;  // a click on a Variations row, whose tick keeps Variations as it is (VariationList::picked)
		// The item dropdown's choice of a kind only that NPC has (docs/wardrobe-storage.md §8.7),
		// which Take makes: on the Dress page the tick and the row's choice, on the Wardrobe page
		// (`wardrobe`) the row's choice with the item taken back at once; nullopt for a tick.
		std::optional<CaptureWindow::ItemDesignation> designate;
		bool                                          wardrobe = false;
	};

	// Where an item dropdown is (docs/wardrobe-storage.md §8.7): its piece (an index into
	// request.pieces), the library outfit the target wears it in, the row of request.assigned that
	// outfit is worn for, and its page: the Dress page's row, or the Wardrobe page's details column
	// (`wardrobe`). `min` and `max`: the row's screen rect as its arrow was clicked, which it opens
	// under.
	struct ItemDropdownAt
	{
		std::size_t   piece = 0;
		std::uint32_t outfit = 0;
		std::size_t   row = 0;
		bool          wardrobe = false;
		ImVec2        min{};
		ImVec2        max{};
		// A collection's row (§8.8) in place of an outfit's: its id (0 for none), and whether it is
		// the collection editor's, whose choice is the collection's kind, else the Dress page's,
		// whose choice is a tick for that wearing.
		std::uint32_t chest = 0;
		bool          editor = false;
	};

	// The item dropdown's Store of a kind of which the player has several items told apart (its
	// tempering, a favorite): the values of the player's items the popup offers, found among the
	// piece's items (Piece::items) as it is drawn, since a reply reads those again, and the one chosen.
	struct StoreWhich
	{
		std::size_t                         piece = 0;
		std::vector<StorageRules::Identity> items;
		std::size_t                         chosen = 0;
	};

	// One row of the Designated items popup (DrawDesignationPopup): a piece the update saves whose
	// item differs from the outfit's designated one; `current` once the user chose the saved item
	// over it.
	struct DesignationRow
	{
		std::size_t piece = 0;       // index into request.pieces
		std::size_t designated = 0;  // index into the outfit's ExistingOutfit::designated
		bool        current = false;
	};

	struct State
	{
		std::mutex              mutex;
		Status                  status = Status::kClosed;
		CaptureWindow::Request  request;
		std::unique_ptr<bool[]> pieceTicked;  // one per request.pieces; bool[] because Theme::TickRow needs bool*
		// One per request.pieces: the Dress page's item row ticked for it (docs/wardrobe-storage.md
		// §8.3), an index into Piece::items, -1 for the piece's own row; read while it is ticked.
		// As the window opens or a dressing leaves them, the item they wear, else the first one
		// when `primary` (DefaultItemOf).
		std::vector<int>         pieceItem;
		std::vector<std::size_t> wornPieces;  // the pieces they wear, as the window opened or their last dressing left them: indices into request.pieces, ascending
		// The Dress page's ticks as the window opened or as their last dressing left them (indices,
		// ascending): HasUnappliedTicks compares with them.
		std::vector<std::size_t> appliedTicks;
		// The Dress page's ticks last handed to Request::onDressTicks (indices, ascending), so each
		// change goes once (HandOverTicks); wornPieces as a request starts. `handedItems`: the item
		// row of each (State::pieceItem).
		std::vector<std::size_t> handedTicks;
		std::vector<int>         handedItems;
		// The save handed over gives the Dress page's ticks back to what they wear once it took
		// (RequestSave): Create, or an update of an outfit they do not wear, without Apply Now.
		bool                     ticksBackAfterSave = false;
		bool                     updateTab = false;  // the Save page shows the Update tab
		int                      chosenOutfit = -1;  // the Update tab's outfit: index into request.existingOutfits, -1 for none
		std::string              situationsLabel;    // "SITUATIONS (#{Name})", over the Situations page's outfit details
		std::string              error;
		bool                     focusNameField = false;
		std::vector<InputRecord> pending;
		bool                     resetImGui = false;  // set by Open, handled on the next frame
		Page                     page = Page::kCapture;
		GroupHeadings            headings;           // over each group's pieces (CaptureWindow::PieceGroup)
		std::vector<std::size_t> pieceOrder;         // indices into request.pieces as the list shows them (SortPieces)
		std::vector<PieceRow>    rowOrder;           // the Dress page's rows, item rows included, as its list shows them (SortPieces)
		int                      sortColumn = 0;     // the piece list's sorted column: Name, Type or Slot
		bool                     showSlots = false;  // the piece list has the Slot column (Settings::ShowSlotColumn at Open)
		bool                     sortDescending = false;
		OutfitPieceOrder         outfitPieceOrder;                     // kept until the window closes; set again at Open
		int                      previewedOutfit = -1;                 // on the Load page: index into request.existingOutfits, -1 for none
		int                      previewedChest = -1;                  // on the Load page with LoadSource::kChests: index into request.chests, -1 for none
		LoadTarget               loadTarget = LoadTarget::kInventory;  // the page the Load page was opened from, which its Load returns to
		LoadSource               loadSource = LoadSource::kOutfits;
		int                      loadedOutfit = -1;   // the last one loaded: index into request.existingOutfits, -1 for none
		bool                     loadStored = false;  // the Load page's Stored Items entry is selected (LoadsStored)
		// What the Dress page has loaded, in load order, each under a heading of its own after the
		// actor's (ListSections) until the window leaves the target.
		std::vector<ShownSource> inventorySources;
		OutfitBrowser::State     loadBrowser;    // search, filter and sort of the Load page's outfit list
		OutfitBrowser::State     updateBrowser;  // the Save page's Update tab's
		OutfitBrowser::State     manageBrowser;  // the Wardrobe page's
		ManageForm               manage;
		FolderForm               folderForm;
		ChestForm                chest;
		StorageForm              storage;
		GroupForm                groupForm;
		IconPicker               iconPicker;
		// The Missing items popup's Remove (true) or Keep (false), which the save it goes on to
		// takes and clears (SaveRequest::removeMissing).
		bool                    removeMissing = false;
		std::optional<HeldSave> heldSave;  // the save the Designated items popup holds
		// The Designated items popup's rows, and its answer (SaveRequest::redesignate), which the save
		// it goes on to takes and clears; nullopt while it was not asked.
		std::vector<DesignationRow>               designationRows;
		std::optional<std::vector<std::uint32_t>> redesignate;
		std::string                               manageApplyLabel;            // "Wear Now", on a group "Apply to #{Name}"
		std::string                               manageApplyTip;              // its tooltip, what it dresses them for (FillManageForm); "" with no outfit selected
		EditForm                                  edit;                        // the Edit page's session
		std::unique_ptr<bool[]>                   editTicked;                  // the Edit page's ticks, one per request.pieces: the edited outfit's loaded pieces
		// One per request.pieces: the Edit page's item row ticked for it (docs/wardrobe-edit.md
		// §3.2), as State::pieceItem; read while it is ticked. `editItemStart`: each as the page
		// opened, the edited outfit's pieces on the item it designates (EditItemOf), the others on
		// DefaultItemOf's; Done designates anew the pieces whose item changed.
		std::vector<int> editItem;
		std::vector<int> editItemStart;
		// The Edit page's headings of their own: the edited outfit with its loaded pieces as the page
		// opened first, then what its Load listed, in load order (ListSections).
		std::vector<ShownSource>                  editSources;
		std::unique_ptr<bool[]>                   saveTicked;        // the Save page's ticks, one per request.pieces: what Create and Update save (SavePieces)
		std::vector<std::size_t>                  saveShown;         // the pieces the Save page lists: the Dress page's ticks as it opened, ascending
		OutfitBrowser::State                      situationBrowser;  // the Situations page's outfit list
		SituationForm                             situationForm;
		std::string                               situationsTitle;  // "Situational Outfits for #{Name}"
		std::string                               dressTitle;       // "Dress for #{Name}"
		// Set while the Dress page's alert is open, and while a save a leave waits for runs.
		std::optional<PendingLeave> leave;
		bool                        leaveAfterSave = false;    // a save is running: the leave follows a save that took
		bool                        openLeave = false;         // open the alert on the next frame, in the page's ID scope
		std::optional<LentAsk>      lentAsk;                   // the click kTakeLentPopup asks about
		bool                        openLentAsk = false;       // open kTakeLentPopup on the next frame, in the page's ID scope (the Dress page's, the Wardrobe page's)
		// The item dropdown open, or opening (`openItemDropdown`: OpenRowDropdown in this frame's
		// page scope); nullopt once it closed. `storeWhich`: its Store's question, open with it.
		std::optional<ItemDropdownAt> itemDropdown;
		bool                          openItemDropdown = false;
		// The dropdown a press closed as it began (a click outside it, on its own arrow too), so the
		// arrow's click that ends that press leaves it closed; nullopt once the press ended.
		std::optional<ItemDropdownAt> itemDropdownClosedByPress;
		std::optional<StoreWhich>     storeWhich;
		bool                          openStoreWhich = false;
		// Whether each item dropdown a row asked about opens, by its place (OpensNow), as the request
		// was then: the rows ask every frame. Cleared as the request changes (StartRequest,
		// ShowOutfitList), the only writes of what a dropdown's entries read.
		mutable std::vector<std::pair<ItemDropdownAt, bool>> dropdownOpens;
		std::optional<Page>         pageAfterSwitch;           // the page to show once the running switch of the target took (PendingLeave::pageAfterSwitch); a refused one (SetError) forgets it
		std::optional<std::size_t>  scrollToSource;            // the loaded source (inventorySources, or editSources) whose heading the list the Load returns to scrolls to as it is drawn next (AddListSource)
		double                      autosaveAt = 0.0;          // ImGui::GetTime() seconds when the Situations page, the Groups page, the chest editor, the category editor or the Wardrobe page's ticks save; 0 for no save waiting
		bool                        quietSave = false;         // the running write is a save made as the page is edited: the page keeps its look (BeginPageDisabled)
		const char*                 popupAfterSave = nullptr;  // the Situations or Groups page's popup to open once the running save took; nullptr for none
		int                         recentreFrames = 0;        // frames left to pin the window to its place
		std::optional<ImVec2>       placeCentre;               // where a pinned window's centre goes; none for the start place
		bool                        placedMiddle = false;      // the start place is the screen's middle: a far target with no preview (PlaceWindow)
		bool                        movedByUser = false;       // the user dragged the window since it opened: a new start place leaves it there
		ImVec2                      windowPos{};               // of the window in the last frame drawn
		ImVec2                      windowSize{};
		unsigned                    session = 0;          // counts Opens, so a Live Preview task queued before a close does nothing
		bool                        previewOn = false;    // Live Preview is on
		bool                        previewBusy = false;  // a Live Preview tick waits for its SKSE task
		bool                        frozeGame = false;    // the window froze the game (Live Preview off), so Close unfreezes it
		int                         viewDragButton = -1;  // ImGui mouse button held since a press over the game; -1 for none
		float                       viewDragX = 0.0f;     // mouse movement since the last frame while viewDragButton is held
		float                       viewDragY = 0.0f;
		bool                        padNav = false;       // the D-pad moved the focus since the right stick or the mouse last moved the cursor: A presses the focused item
		bool                        padClicks = false;    // the held A clicks under the cursor, not on the focused item (RecordPadButton)
		int                         popupsBefore = 0;     // ImGui's open popups before this frame's NewFrame (HoldNavEscape)
		bool                        navShown = false;     // ImGui's focus frame shown before this frame's NewFrame (KeepFocusFrameHidden)
		bool                        navMoveWide = false;  // a Left or Right move that found nothing goes again this frame, widened (WidenNavMove)
		std::array<char, 4>         charBytes{};          // the ANSI bytes of a character not yet whole (RecordChar)
		std::int32_t                charByteCount = 0;    // how many of charBytes are held
		// A far target's Preview on #{Name} tick (DrawInViewToggle): its label and tooltip, made as
		// the request starts, and why the preview cannot be on, "" when it can.
		std::string inViewLabel;
		std::string inViewTip;
		std::string inViewNote;
		// Cursor diagnostics, logged as the window closes (LogCursorState): whether the mouse
		// moves reached the Cursor Menu, which moves the game's cursor the window reads.
		std::uint32_t cursorMoves = 0;      // mouse moves meant for the Cursor Menu since Open
		std::uint32_t cursorMovesLost = 0;  // of them, dropped because the Cursor Menu was not open
		float         cursorOpenX = 0.0f;   // MenuCursor's position as the window opened
		float         cursorOpenY = 0.0f;
		// The Save page's tabs' names, each kept while the window is open; a Create starts the
		// Create tab's again (SetOutfits).
		std::array<char, kNameCapacity> createName{};
		std::array<char, kNameCapacity> updateName{};
		// The Create tab's icon as chosen in Choose icon; nullopt follows the ticks (CreateIcon).
		std::optional<OutfitIcons::Icon> createIcon;
		bool                             createLayer = false;        // the Create tab's Layer tick; a Create unticks it
		bool                             createKeepBeneath = false;  // the Create tab's Keep items beneath tick, as createLayer
		// The Create tab's Apply Now tick (CreateApplies): kept while the window is open, a Switch
		// included, on again at Open.
		bool createApplyNow = true;
		// The Update tab's Apply Now tick (UpdateApplies), as createApplyNow but off at Open; it
		// shows ticked and greyed while the outfit chosen is one they wear.
		bool updateApplyNow = false;
		// The Dress page's target dropdown (DrawTargetTitle): the actors offered, as the answer to
		// the ask made when it last opened (Request::onListTargets), and whether it was open.
		std::vector<CaptureWindow::TargetChoice> targets;
		std::uint32_t                            targetsAsk = 0;
		bool                                     targetsAnswered = false;
		bool                                     targetsOpen = false;

		// The Dress page's headings closed (Theme::FoldListHeading; docs/wardrobe-storage.md §8.4):
		// the actor's groups', kept until the game closes; Recently Saved's, closed at Open and
		// opened by a save while the window is open, until the user opens or closes it (§8.5).
		std::array<bool, kPieceGroupCount> foldedGroups{};
		bool                               recentOpen = false;
		bool                               recentChosen = false;  // the user opened or closed Recently Saved since Open
		// Variations (§8.6), made anew for each request; its heading's fold kept as the groups'.
		VariationList variations;
		bool          variationsFolded = false;
	};

	// The piece list a page shows (DrawPieceRows): the Dress page's, or the Edit page's (`edit`;
	// docs/wardrobe-edit.md §3.2), each with its own ticks, item rows ticked (ItemChoices) and
	// headings of what its Load listed (ListSources). A row per real item (Piece::items;
	// docs/wardrobe-storage.md §8.3), a piece's own row where none stands for it. Pieces someone
	// carries are always listed.
	struct PieceList
	{
		bool* ticked;  // one per request.pieces (bool* for Theme::TickRow)
		// The Edit page's: its edited outfit's heading first, and no Reset, Wear, Recently Saved or
		// word before a tick takes an item from an NPC (the page only chooses the outfit's items).
		bool edit = false;
		// Lines the page draws under the list beyond the count line, the links' line and Live
		// Preview's, in frame heights: the list leaves room for them (the Edit page's layer flags).
		float extraLinesUnder = 0.0f;
	};

	// The item row ticked for each piece of `a_list`, one per request.pieces (State::pieceItem,
	// editItem), and the sources its Load listed (State::inventorySources, editSources).
	inline const std::vector<int>& ItemChoices(const State& a_state, const PieceList& a_list)
	{
		return a_list.edit ? a_state.editItem : a_state.pieceItem;
	}
	inline std::vector<int>& ItemChoices(State& a_state, const PieceList& a_list)
	{
		return a_list.edit ? a_state.editItem : a_state.pieceItem;
	}
	inline const std::vector<ShownSource>& ListSources(const State& a_state, const PieceList& a_list)
	{
		return a_list.edit ? a_state.editSources : a_state.inventorySources;
	}
	inline std::vector<ShownSource>& ListSources(State& a_state, const PieceList& a_list)
	{
		return a_list.edit ? a_state.editSources : a_state.inventorySources;
	}

	// --- Shared helpers (CaptureWindow.cpp) -----------------------------------

	// The links under a piece list, which open the Load page: Add from Wardrobe...
	// (Request::offersWardrobe) and Add from Chest... (with Request::offersChests too); and on the
	// Dress page Unequip All, which unticks every item. Each is true the frame it is clicked.
	struct CountLinks
	{
		bool wardrobe = false;
		bool chest = false;
		bool unequipAll = false;
	};

	PieceList InventoryPieces(const State& a_state);
	// A Load (OutfitPages.cpp, LoadChest), or the Edit page as it opens: `a_source` listed in
	// `a_list` under a heading of its own after the others, or in its own place when it is listed
	// already, the list scrolling to that heading as it is drawn next (State::scrollToSource). Its
	// heading is set here.
	void AddListSource(State& a_state, const PieceList& a_list, ShownSource a_source);
	// The item row the Edit page lists piece `a_piece` on under library outfit `a_outfit`'s heading
	// (docs/wardrobe-edit.md §3.2; 0 for a chest's or none): the item it designates while that can
	// be ticked, on loan to an NPC too, else DefaultItemOf's.
	int EditItemOf(const State& a_state, std::uint32_t a_outfit, std::size_t a_piece);
	// The Dress page's rows of the items in the Wardrobe's storage and on loan from it
	// (PieceItem::place), in its order (State::rowOrder): what Stored Items lists.
	std::vector<PieceRow>    StoredRows(const State& a_state);
	std::vector<std::size_t> Ticked(const State& a_state, const PieceList& a_list);
	// The item a piece's row stands for as the Dress page opens or follows a dressing: the one they
	// wear, else the first when it is `primary`; -1 for the piece's own row (State::pieceItem).
	int DefaultItemOf(const CaptureWindow::Piece& a_piece);
	// The real item the Dress page ticked for piece `a_piece` (State::pieceItem); nullptr for its
	// own row.
	const CaptureWindow::PieceItem* ChosenItem(const State& a_state, std::size_t a_piece);
	// What a save does with what piece `a_piece` stands for: the ticked item's, else the piece's.
	const CaptureWindow::PieceStorage& ChosenStorage(const State& a_state, std::size_t a_piece);
	// Returns whether a tick toggled. With `a_eachPiece` off, a tick goes to no
	// onPieceToggled: the caller shows the whole preview anew.
	bool       DrawPieceRows(State& a_state, const PieceList& a_list, bool a_eachPiece = true);
	CountLinks DrawPieceCount(const State& a_state, const PieceList& a_list, bool a_withLinks = false, bool a_unequipAll = false);
	// A link under a list (Theme::LabelLink), greyed with `a_reason` (its hover text), else with
	// `a_tip` on hover: "[+] Add from <a_icon> <a_name>", with the Wardrobe tab's wardrobe or the
	// Chests tab's chest; `a_label` in place of "Add from" (nullptr keeps it).
	bool DrawCountLink(const State& a_state, const char* a_name, const char* a_reason, const char* a_tip, Theme::HeadingIcon a_icon,
		Theme::LinkLine a_line = Theme::LinkLine::kSame, const char* a_label = nullptr);
	// With `a_shown`, turning it on shows what that returns in place of the list's ticks.
	void DrawPreviewToggle(State& a_state, const PieceList& a_list, std::vector<std::size_t> (*a_shown)(const State&) = nullptr);
	// On a far target, the line under Live Preview's: `Preview on #{Name}` (Request::inViewName),
	// as DrawPreviewToggle takes `a_shown`. Nothing on another target.
	// Contract: on a line of its own, after what the page puts on Live Preview's line.
	void        DrawInViewToggle(State& a_state, const PieceList& a_list, std::vector<std::size_t> (*a_shown)(const State&) = nullptr);
	std::string Trimmed(const char* a_text);
	void        DrawError(std::string_view a_message);
	void        RequestCancel();
	// `a_iconTip` is the icon field's tooltip while it opens Choose icon; nullptr for none. With
	// `a_plainIcon` the icon is drawn in the text colour, not its own (a category's, FolderRowIcon).
	// `a_customIcon` is drawn in place of `a_icon` (a collection's cards).
	// `a_edited` and `a_active` (null for neither) are the name field's, read before the reason under
	// it is drawn, so they stay the field's when that line is the item last drawn.
	bool DrawNameField(State& a_state, std::array<char, kNameCapacity>& a_name, const OutfitIcons::Icon* a_icon = nullptr,
		bool* a_iconClicked = nullptr, const char* a_hint = Strings::Ref{ Strings::Text::kOutfitName }, bool a_layer = false, std::string_view a_problem = {},
		const char* a_iconTip = Strings::Ref{ Strings::Text::kOutfitIcon }, bool a_plainIcon = false, const Theme::RowIcon* a_customIcon = nullptr,
		bool* a_edited = nullptr, bool* a_active = nullptr);
	// Why the outfit name typed in `a_name` cannot be saved, for DrawNameField and the buttons that
	// save it: another outfit than `a_self` (index into request.existingOutfits, -1 for none) has
	// it, trimmed and ASCII case ignored, as Library refuses it. Empty when none does.
	std::string OutfitNameProblem(const State& a_state, const std::array<char, kNameCapacity>& a_name, int a_self);
	// Why `a_pieces` (indices into request.pieces) cannot be saved, for the buttons that save
	// them: the first that is Piece::npcOnly, which PieceFile::ToPieces refuses, named in the
	// refusal's words. Empty when none is. Such a row is drawn in Theme::ErrorColor.
	std::string NpcOnlyProblem(const State& a_state, const std::vector<std::size_t>& a_pieces);
	bool        BeginModal(const char* a_id, bool* a_centred = nullptr);
	void        SetGroupHeadings(State& a_state);

	// Choose icon (OutfitPages.cpp), opened as kIconPopup with State::iconPicker set: returns
	// the choice on OK, else nullopt. `a_keepOpen` false closes it (its outfit is gone). With
	// `a_colors` off (a category's icon) it offers no colour and shows the icons in the text
	// colour; the choice keeps the colour it opened with.
	std::optional<OutfitIcons::Icon> DrawIconPopup(State& a_state, bool a_keepOpen, bool a_colors = true);

	void                                 QueueMenuSound(RE::FormID a_sound);
	void                                 GoToPage(State& a_state, Page a_page);
	std::vector<std::size_t>             TickedPieces(const State& a_state);
	const CaptureWindow::ExistingOutfit& OutfitAt(const State& a_state, int a_index);
	int                                  IndexOfOutfit(const State& a_state, std::uint32_t a_id);
	int                                  WornOutfitIndex(const State& a_state);                    // the library outfit Livery has on the actor (request.wornOutfit); -1 for none
	bool                                 IsLayerOutfit(const State& a_state, std::uint32_t a_id);  // OutfitRows' `a_isLayer`
	// Nothing (OutfitRows::kNothing) as the window names and draws it: no library outfit, so on no
	// list of request.existingOutfits. KnownOutfit: library outfit `a_id` as that list has it, or
	// Nothing; nullptr for neither.
	const CaptureWindow::ExistingOutfit& NothingOutfit();
	const CaptureWindow::ExistingOutfit* KnownOutfit(const State& a_state, std::uint32_t a_id);
	bool                                 HasPiece(const CaptureWindow::ExistingOutfit& a_outfit, std::size_t a_piece);
	void                                 QueuePreview(const State& a_state, std::vector<std::size_t> a_pieces);
	void                                 PreviewOutfitOrTicks(const State& a_state, int a_outfit);
	float                                FittedListHeight(float a_rowsHeight, float a_minHeight, float a_reserved = 0.0f);
	float                                ListHeight(std::size_t a_rows, float a_rowHeight, float a_reserved = 0.0f);
	float                                ListBottom();
	void                                 PushListRowSpacing();
	bool                                 FocusStandIn(const char* a_id);                                      // a keyboard focus stop over the last item, for a greyed one or text
	void                                 ShowClippedTip(bool a_standIn = false);                              // the list row's text cut short, as a tooltip of its own
	std::string                          AfterClippedText(const std::string& a_tip, bool a_standIn = false);  // `a_tip` after the row's text cut short
	std::string                          AfterClippedText(const char* a_tip, bool a_standIn = false);         // for a text constant (Strings::Ref)
	bool                                 ReasonButton(const char* a_label, const char* a_reason, const char* a_tooltip = nullptr, Theme::HeadingIcon a_icon = Theme::HeadingIcon::kNone, const Theme::RowIcon* a_after = nullptr,
		std::span<const Theme::SubtitleRun> a_parts = {});
	float                                ButtonRowWidth(std::initializer_list<RowButton> a_buttons);
	void                                 CentreButtonRow(std::initializer_list<RowButton> a_buttons);
	float                                ButtonRowGap();
	void                                 BeginButtonRow(std::initializer_list<RowButton> a_buttons);
	void                                 DrawFieldText(const char* a_text);
	int                                  CompareColumn(const CaptureWindow::Piece& a_left, const CaptureWindow::Piece& a_right, int a_column);
	void                                 EndButtonRow();
	void                                 ResetCellBaseline();
	bool                                 BeginColumns(const char* a_id, int a_count = 2, float a_firstWidth = 0.0f);
	float                                GroupListWidth();
	void                                 NextColumn();  // in place of ImGui::TableNextColumn in BeginColumns
	void                                 EndColumns(int a_count = 2);
	std::size_t                          GroupIndex(CaptureWindow::PieceGroup a_group);
	Theme::HeadingIcon                   GroupIcon(CaptureWindow::PieceGroup a_group);  // the icon of a group's heading
	bool                                 FadesNotCarried(const State& a_state, std::size_t a_piece);
	PieceMarks                           PieceMarksOf(const CaptureWindow::Piece& a_piece);
	PieceMarks                           ItemMarksOf(const CaptureWindow::PieceItem& a_item, bool a_wardrobeMarks = true);
	const std::string*                   HoveredMarkText(const PieceMarks& a_marks);  // of the mark the mouse is over (Theme::RowMarkHovered); nullptr for none
	bool                                 DrawCategoryRow(const char* a_label, bool& a_ticked, bool a_showMark = true);
	void                                 DrawHelpTooltip(const std::string& a_text);
	void                                 BeginHelpTooltip();  // DrawHelpTooltip's tooltip, for other content; EndHelpTooltip after it
	void                                 EndHelpTooltip();
	std::size_t                          RowCount(const State& a_state);
	const char*                          RowName(const State& a_state, std::size_t a_row);
	bool                                 HoldsOutfit(const State& a_state, std::size_t a_row, std::uint32_t a_outfit);
	// Whether giving row `a_row` library outfit `a_outfit` (0 for one not saved yet), a layer
	// with `a_layer`, replaces what it wears of that kind: the row's pieces, random on or off;
	// else random off and another of its kind chosen (a layer goes over the pieces).
	bool IsTaken(const State& a_state, std::size_t a_row, std::uint32_t a_outfit, bool a_layer);
	// The `Layered outfit` tick with its "(?)" (docs/outfit-management-ui.md §4).
	// Returns whether `a_layer` changed; `a_labelX` gets the screen x its label starts at.
	bool DrawLayerTick(bool& a_layer, float& a_labelX);
	// The `Keep items beneath` tick with its "(?)", on the next line with its box at `a_x` (the
	// Layer tick's label, DrawLayerTick), drawn only while `a_layer` is on; `a_keepBeneath` keeps
	// its value while it is hidden. Returns whether `a_keepBeneath` changed.
	bool DrawKeepBeneathTick(bool& a_keepBeneath, bool a_layer, float a_x);
	// The pieces of layer `a_layer` and of `a_base` beneath it that are worn together
	// (OutfitRows::LayerOver, indices into request.pieces), the layer keeping the items beneath
	// with `a_keepBeneath`.
	OutfitRows::Layered<std::size_t> LayerPieces(const State& a_state, const std::vector<std::size_t>& a_base, const std::vector<std::size_t>& a_layer, bool a_keepBeneath);
	// The pieces of LayerPieces in one list, ascending, as the preview shows a layer over the
	// outfit beneath.
	std::vector<std::size_t> LayeredOver(const State& a_state, const std::vector<std::size_t>& a_base, const std::vector<std::size_t>& a_layer, bool a_keepBeneath);
	// A layer on the preview: its pieces `a_worn` over the Dress page's ticks, what the actor
	// wears now, less the layer's own pieces `a_own` among them (LayeredOver).
	std::vector<std::size_t> OverWorn(const State& a_state, const std::vector<std::size_t>& a_own, const std::vector<std::size_t>& a_worn, bool a_keepBeneath);

	// Leaving a page: Escape, which closes the window, a tab or a pick in the target dropdown. On a
	// close or a switch of the target with ticks not applied (HasUnappliedTicks) the Dress page first shows its alert
	// (kApplyChangesPopup), and with ticks that would give the player's items to an NPC who is not
	// their follower its other one (kGivePopup). The Situations page, the Groups page, the chest
	// editor, the category editor and the Wardrobe page's ticks (SaveManageTicks) save theirs and go
	// once the write took; after a refused write (State::error) they drop them and go, so a write
	// that keeps failing cannot hold the window open. Else it goes.
	void RequestLeave(State& a_state, PendingLeave a_leave);
	// Goes with the page's own edits settled: from another page than the Dress page, a close or a
	// switch of the target with ticks not applied first turns to the Dress page and opens its alert
	// (kApplyChangesPopup). Else it closes the window, turns it to `switchTo` (RequestSwitch), or switches
	// to the tab's page, which keeps every page's ticks and edits but the Situations page's
	// outfit details, which close, and the Wardrobe page's ticks that are Wear Now's choice, which
	// go; with `manageOutfit`, the Wardrobe page first selects it; with `loadChest`, the Dress page
	// first loads it as its Load does (LoadChest). The preview shows the Wardrobe page's selected
	// outfit as ticked there, the Dress page's ticks on the other tabs.
	void Leave(State& a_state, const PendingLeave& a_leave);

	// Of `a_pieces`, those listed under Player's Inventory (DressTicks::fromPlayer) that would move
	// from the player to an NPC who is not their follower now (Request::follower): none for the
	// player, a group, an NPC whose 3D is not loaded, or a window whose ticks dress nobody.
	std::vector<std::size_t> GiftPieces(const State& a_state, const std::vector<std::size_t>& a_pieces);
	std::vector<std::size_t> LeaveGifts(const State& a_state);

	// The Dress page's alert's answer (kApplyChangesPopup).
	enum class LeaveChoice
	{
		kNone,
		kDiscard,
		kBack
	};

	// An edit on the Situations page, the Groups page, in the chest editor, the category editor
	// or of the Wardrobe page's ticks: the page saves kAutosaveDelay after the last one, so a burst
	// of drops or clicks writes and redresses once.
	inline void ScheduleAutosave(State& a_state)
	{
		a_state.autosaveAt = ImGui::GetTime() + kAutosaveDelay;
	}

	// The page takes no input while a write runs, and greys, but for a save made as it is edited
	// (State::quietSave), which runs after each edit and would make it flicker.
	inline void BeginPageDisabled(const State& a_state)
	{
		const float alpha = ImGui::GetStyle().Alpha;
		ImGui::BeginDisabled(a_state.status != Status::kEditing);
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, a_state.quietSave ? alpha : ImGui::GetStyle().Alpha);
	}

	inline void EndPageDisabled()
	{
		ImGui::PopStyleVar();
		ImGui::EndDisabled();
	}

	// BeginDisabled for an item greyed on its own inside BeginPageDisabled.
	// Contract: BeginDisabled nested in a disabled block fades nothing, so under a quiet save
	// the item fades here, or it would light up for as long as the save runs.
	inline void BeginItemDisabled(const State& a_state, bool a_disabled)
	{
		const auto& style = ImGui::GetStyle();
		const float alpha = a_state.quietSave && a_disabled ? style.Alpha * style.DisabledAlpha : style.Alpha;
		ImGui::BeginDisabled(a_disabled);
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, a_state.quietSave ? alpha : style.Alpha);
	}

	inline void EndItemDisabled()
	{
		ImGui::PopStyleVar();
		ImGui::EndDisabled();
	}

	// Whether the wait for a save is over, which ends it. A drag or an open popup holds it: a
	// save blocks the page and starts its edits again from the request.
	inline bool TakeAutosaveDue(State& a_state)
	{
		if (a_state.autosaveAt <= 0.0 || a_state.status != Status::kEditing || ImGui::GetTime() < a_state.autosaveAt) {
			return false;
		}
		if (ImGui::GetDragDropPayload() || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
			return false;
		}
		a_state.autosaveAt = 0.0;
		return true;
	}

	// --- Pages (OutfitPages.cpp) ----------------------------------------------

	void DrawLoadPage(State& a_state);
	void DrawManagePage(State& a_state);
	void DrawEditPage(State& a_state);

	// The Edit page's ticks as the preview shows them: as they are, or a layer over what the actor
	// wears now.
	std::vector<std::size_t> EditPageShown(const State& a_state);

	// As the Edit page opens, and after Revert Changes (OutfitList::editReverted): its fields and
	// ticks start again from its outfit as written, each piece on the item it had as the page
	// opened; what the page listed stays listed.
	// Contract: the edited outfit is in the library (ManageForm::outfit set).
	void FillEditForm(State& a_state);

	// --- Chest pages (ChestPages.cpp, docs/chest-ui.md) -----------------------

	void DrawChestsPage(State& a_state);
	void DrawChestEditPage(State& a_state);

	const CaptureWindow::ChestInfo& ChestAt(const State& a_state, int a_index);
	int                             IndexOfChest(const State& a_state, std::uint32_t a_id);  // -1 for none or 0

	// The chest editor's name or items differ from the chest.
	bool HasChestEdits(const State& a_state);

	// Saves the chest editor's edits now, an unusable name given up first. Returns whether a
	// save is on its way; the page takes no input until it ends.
	bool SaveChestEdits(State& a_state);

	// Starts the editor's edits of chest `a_index` (-1 for none) from the chest; the items
	// taken out are forgotten.
	void FillChestForm(State& a_state, int a_index);

	// The Load page's Add for the chest editor: `a_pieces` (indices into request.pieces,
	// ascending) join the chest's items.
	void AddToChest(State& a_state, const std::vector<std::size_t>& a_pieces);

	// The Load page's Load of chest `a_chest` (an index into request.chests) for the Dress page
	// (OutfitPages.cpp): lists its items there, ticking none.
	void LoadChest(State& a_state, int a_chest);

	// The chest list (the Chests page's, the Load page's with LoadSource::kChests): every chest
	// but `a_except` (an index into request.chests; -1 for none), `a_selected` highlighted, over
	// its count line. Returns the index into request.chests of the one clicked, or -1.
	int DrawChestList(const State& a_state, int a_selected, int a_except, float a_reserved, Theme::Grip a_grip);

	// The chest's name and its items, read only, as the Load page's right column; `a_hint` as a
	// field label while `a_index` is -1.
	void DrawChestDetails(const State& a_state, int a_index, const char* a_hint);

	// Height of a list of `a_rows` outfit rows (one at least) with no gap between them, exactly
	// as tall as its rows, capped as FittedListHeight caps it with `a_reserved` pixels and the
	// count line under it counted in.
	float RowListHeight(std::size_t a_rows, float a_reserved);

	// --- Storage popups (StoragePages.cpp, docs/wardrobe-storage.md) ----------

	// The Wardrobe page's Manage Stored Items, a button as wide as the cell it is in: true the
	// frame it is clicked. Nothing without Request::offersStorage.
	bool DrawStorageButton(const State& a_state);

	// Opens Manage Stored Items and asks for its lists (Request::onStorageList).
	// Contract: in the Wardrobe page's ID scope, as DrawStoragePopups.
	void OpenStoredItems(State& a_state);

	// Manage Stored Items (kStoredItemsPopup), its Stored Items tab's Take to Request::onTake and
	// its Your Inventory tab's Store to onStore; the popup stays open over the wait.
	// Contract: drawn each frame by the Wardrobe page.
	void DrawStoragePopups(State& a_state);

	// A save's storing (docs/wardrobe-storage.md §4), on the Save page and the Dress page's Update,
	// for `a_pieces`, the pieces it saves (indices into request.pieces).

	// The pieces of `a_pieces` a save stores and designates (docs/wardrobe-storage.md §4.1): every
	// one for a Create (`a_outfit` below 0); for an update of the outfit at index `a_outfit`, those
	// whose armor it does not hold yet and those whose item the Update Outfit popup chose again
	// (State::redesignate), as the Edit page's Done.
	std::vector<std::size_t> StoringPieces(const State& a_state, int a_outfit, const std::vector<std::size_t>& a_pieces);

	// Whether the save changes the storage (SaveRequest::keepsItems), for `a_pieces` as
	// StoringPieces gives them.
	bool KeepsItems(const State& a_state, const std::vector<std::size_t>& a_pieces);

	// `{0} items will be stored in the Wardrobe.` with its tooltip, while an item of `a_pieces` (as
	// StoringPieces gives them) goes into the storage at the save (Piece::storage,
	// StorageRules::GoesIntoStorage; `a_dresses`: the save dresses the outfit); nothing otherwise.
	void DrawStoreNote(const State& a_state, const std::vector<std::size_t>& a_pieces, bool a_dresses);

	// `{0} of your items will be given to {1}.`, with why on hover, for a save that dresses the NPC
	// (`a_dresses`) in pieces of `a_pieces` the player hands over, while the NPC is not the player's
	// follower (GiftPieces); nothing otherwise.
	void DrawGiveNote(const State& a_state, const std::vector<std::size_t>& a_pieces, bool a_dresses);

	// The last save's stored items (docs/wardrobe-storage.md §6.2) under the Dress, Save and
	// Wardrobe pages' button rows, with Request::offersStorage: `{0} items stored in the
	// Wardrobe.`, lit as a save replaces them, its items on hover, then Retrieve, which opens its
	// popup (kRetrievePopup; Retrieve goes to Request::onRetrieve). Also the popup that explains
	// the storage once (kStorageIntroPopup, OutfitList::explainStorage), on any page.
	// Contract: drawn each frame by the window after the page, in the page's group.
	void DrawStoreLog(State& a_state);

	// Whether an update of outfit `a_outfit` (index into request.existingOutfits, -1 for none) waits
	// for the Designated items popup: no answer yet (State::redesignate), and a piece of
	// `a_pieces` whose item (Piece::storage) is not the outfit's designated one for its armor
	// (docs/wardrobe-storage.md §4.1). Opens it then, holding `a_then` (State::heldSave).
	// Contract: in the page's ID scope, as DrawDesignationPopup.
	bool AsksDesignations(State& a_state, int a_outfit, const std::vector<std::size_t>& a_pieces, HeldSave a_then);

	// The popup: Update sets State::redesignate to the armor of the rows the user chose Current on
	// and returns the save it held, to hand over now; Back and Escape drop it (and the Missing items
	// popup's answer) and return nullopt.
	// Contract: drawn each frame by the Save page and the Dress page.
	std::optional<HeldSave> DrawDesignationPopup(State& a_state);

	// --- Groups page (GroupPages.cpp, docs/npc-groups.md §9) ------------------

	void DrawGroupsPage(State& a_state);

	// Clear Group Outfits' popup (kClearGroupPopup), the Dress page's on a group target and the
	// Groups page's on the selected group: `Clear outfits of #{Group}?` (`a_name`), what it takes
	// off and what becomes of the members, then Clear / Cancel (Escape). Returns true on Clear.
	bool DrawClearGroupPopup(const std::string& a_name, std::string_view a_color);

	// Hands group `a_key` to Request::onClearGroup after that popup; until SetOutfits or SetError
	// the page is greyed.
	void RequestClearGroup(State& a_state, std::string a_key);

	// Starts the page's order and the editor's edits from the request, keeping the order as
	// dragged when the request lists the groups `a_before` listed, and the edits when the selected
	// group is in it as `a_before` had it (a change that left them as they were, such as another
	// page's save); the selection stays while its group does.
	void FillGroupForm(State& a_state, const std::vector<CaptureWindow::GroupInfo>& a_before);

	// Saves the page's edits now, the order and the selected group's, in one write
	// (Request::onGroupsSave); a name that cannot be kept gives way first (SettleGroupName).
	// Returns whether a save is on its way; the page takes no input until it ends.
	bool SaveGroupEdits(State& a_state);

	// Opens the group's colour popup on the New group popup (`a_forNew`) or the editor.
	// Contract: called in the ID scope DrawGroupColorPopup is drawn in (the New group popup's, or
	// the page's outside the columns); ImGui finds a popup by the ID stack it was opened under.
	void OpenGroupColor(State& a_state, bool a_forNew);
	// The colour popup: the figures in the colour under the mouse, then the outfit colours, then
	// OK / Cancel. OK on the editor saves as any edit does. Hover writes nothing.
	void DrawGroupColorPopup(State& a_state);

	// Why the trimmed name `a_name` cannot be given to the group with key `a_self` ("" for a new
	// group), or empty: another group listed has it (ASCII case ignored), or it is another
	// preset's name as installed (GroupTable::IsReservedName). As GroupStore refuses it; for the
	// field as it is typed.
	std::string GroupNameProblem(const State& a_state, std::string_view a_name, std::string_view a_self = {});

	// --- Group editor (GroupEditor.cpp, docs/npc-groups.md §9) ----------------

	// The editor's edits from the selected group as the request has it; none with no selection.
	void FillGroupEdits(State& a_state);

	// A name typed that cannot be kept (empty, another group's, a preset's as installed) gives
	// way to the group's own, with no message: as the selection changes, the page is left or a
	// popup opens.
	void SettleGroupName(State& a_state);

	// What the editor has to save: the name as typed, or the group's own while that cannot be
	// kept, and the conditions when they changed; nullopt when neither changed or with no
	// selection.
	std::optional<CaptureWindow::GroupEdit> GroupEditOf(const State& a_state);

	// What the editor's frame left for the page.
	struct GroupEditorResult
	{
		bool                changed = false;    // an edit was made: a save is due (ScheduleAutosave)
		bool                holdsSave = false;  // the name is being typed, or cannot be kept: no save now
		bool                addForm = false;    // a picker is asked for (GroupForm::pickerRow)
		bool                color = false;      // the figures were clicked: the colour popup is asked for
		std::optional<Page> go;               // Dress (Page::kCapture) or Set Situations (Page::kSituations) was pressed
		bool                clear = false;      // Clear Group Outfits was pressed
		bool                duplicate = false;  // Duplicate was pressed
		bool                remove = false;     // Remove was pressed
	};

	// The page's right column: the selected group's name, its conditions, Clear Group Outfits,
	// then Dress and Set Situations with Duplicate and Remove at the line's ends; a hint with no
	// group selected.
	// Contract: inside the page's second column (BeginColumns).
	GroupEditorResult DrawGroupEditor(State& a_state);

	// The Add faction or Add race picker of the condition GroupForm::pickerRow names, opened
	// first with `a_open`. Returns true when it added forms to the condition.
	// Contract: drawn every frame on the Groups page while it takes input, in the page's own ID
	// scope (BeginModal), outside its columns.
	bool DrawGroupPicker(State& a_state, bool a_open);

	// Selects outfit `a_index` (-1 for none) on the Wardrobe page as the library has it, its ticks
	// from the row they are for (TickRow), without touching the preview, and words Apply's tooltip
	// for it and the outfit paired with it (ManageForm::paired, which it leaves as it is). Wear
	// Now's choice of ticks for the one selected before goes.
	// Contract: every change of the selection, or of what the actor wears (SetOutfits), comes
	// through here, so State::manageApplyTip stays current.
	void FillManageForm(State& a_state, int a_index);

	// The Wardrobe page's ticks of its selected outfits as the rows they are for have them, as the
	// page is left: Wear Now's choice of them goes.
	void RefillManageTicks(State& a_state);

	// Saves the Wardrobe page's ticks of the selected outfit now, on the row they are for, when
	// that row holds it and they changed (docs/wardrobe-edit.md §2.2). Returns whether a save is on
	// its way; the page takes no input until it ends.
	bool SaveManageTicks(State& a_state);

	struct BrowserControls
	{
		bool escapeTaken = false;  // Escape cleared the search, so it is not also Back
	};

	// The outfit list's search (and Filter, while kShowFilter) at the top of its column; with
	// `a_underLabel`, under a label that opened the column's field (Theme::LabelText).
	BrowserControls DrawBrowserControls(const State& a_state, OutfitBrowser::State& a_browser, bool a_underLabel = false);

	// The line under a search field, in the small font, only while `a_searching`: how many
	// entries match (`a_found`), in the green of a condition met (Theme::PositiveColor; grey for
	// none).
	void DrawSearchFound(bool a_searching, std::size_t a_found);

	// The outfit list under the browser. Returns the index into request.existingOutfits of the
	// outfit clicked, or -1. `a_draggable`: the Situations page's list, whose rows have a grip
	// and drag a copy of their outfit, and a chevron (OutfitChevron) whose click sets
	// `*a_chevronClicked` to that index (-1 for none; null to ignore). With request.folders, a
	// heading per category; with `a_editFolder` (the Wardrobe page) each has Edit, whose click sets
	// `*a_editFolder` to its id (0 for none). With Request::onOutfitPlace and onFolderPlace, the
	// rows and the categories' headings drag and drop within the list, written at once
	// (docs/outfit-categories.md §5). `a_alsoSelected` is highlighted as `a_selected` is (the
	// Wardrobe page's paired outfit; -1 for none).
	int DrawOutfitList(State& a_state, OutfitBrowser::State& a_browser, int a_selected, bool a_draggable = false, int* a_chevronClicked = nullptr,
		std::uint32_t* a_editFolder = nullptr, int a_alsoSelected = -1);

	// Hands each outfit list's closed headings (OutfitBrowser::State::collapsed) to Settings, which
	// writes them as the window closes. Not per frame: after a change of them only.
	void RememberCollapsed(const State& a_state);

	// The category editor's edits from category `a_folder` as the request has it (0 closes the
	// editor); with `a_before`, the categories before a SetOutfits, only when its category changed
	// or is gone since, so a save made elsewhere leaves them.
	void FillFolderForm(State& a_state, std::uint32_t a_folder);
	void RefreshFolderForm(State& a_state, const std::vector<CaptureWindow::FolderInfo>& a_before);

	// Saves the category editor's edits now, a name that cannot be kept giving way to the
	// category's own first. Returns whether a save is on its way; the page takes no input until
	// it ends.
	bool SaveFolderEdits(State& a_state);

	// After a SetOutfits: the Wardrobe page's selected outfit as ticked stays, with `a_keepEdits`
	// (a category write, which changes no outfit and no row), else starts again from the library
	// and the rows (FillManageForm), but for Wear Now's choice of ticks, which stays while the row
	// they are for does not hold the outfit and it is the one selected before (`a_sameOutfit`);
	// with `a_showFolder`, its category's heading is opened. The paired outfit
	// (ManageForm::paired) stays likewise while it is in the library and of the other kind, and
	// takes the right column when the selected one is gone.
	void RefillManageForm(State& a_state, int a_index, bool a_keepEdits, bool a_showFolder, bool a_sameOutfit = false);

	// The chevron of a Situations page outfit row (Theme::OutfitMarks::chevron): pointing left on
	// the selected row (`a_selected`) while its details are open, which it closes; else right.
	Theme::RowChevron OutfitChevron(const State& a_state, bool a_selected);

	// One outfit of a list, `a_index` into request.existingOutfits, with its marks (the star of
	// one chosen for a situation only with `a_situationMark`; on the Situations page the dot of how
	// many of its items the player has, less `a_excluded`, the row's left off); `a_grip` places the
	// drag grip, `a_chevron` the chevron after the marks, whose click sets `*a_chevronClicked`.
	// Returns true when clicked.
	bool DrawOutfitRow(const State& a_state, const OutfitBrowser::State& a_browser, int a_index, bool a_selected, Theme::Grip a_grip = Theme::Grip::kNone, bool a_situationMark = true, const std::vector<std::uint32_t>* a_excluded = nullptr,
		Theme::RowChevron a_chevron = Theme::RowChevron::kNone, bool* a_chevronClicked = nullptr);
	// DrawOutfitRow of `a_outfit`, Nothing (NothingOutfit) too, its situations as the browser
	// words them `a_situations` (read only off the Situations page).
	bool DrawOutfitRowOf(const State& a_state, const CaptureWindow::ExistingOutfit& a_outfit, const std::string& a_situations, bool a_selected,
		Theme::Grip a_grip = Theme::Grip::kNone, bool a_situationMark = true, const std::vector<std::uint32_t>* a_excluded = nullptr,
		Theme::RowChevron a_chevron = Theme::RowChevron::kNone, bool* a_chevronClicked = nullptr);

	// Outfit `a_index` (into request.existingOutfits) in the Wardrobe page's order: its name as
	// a one-row list with no grip (the Situations page only), `a_situations` under the "SITUATIONS (#{Name})" label (neither when it is ""), then its pieces (DrawPieceChoices)
	// over their count line, which ends by screen Y `a_bottom`; the list scrolls when it needs
	// more (one row shows at least); `a_row`, the row they are of (DrawPieceChoices). Returns true
	// when `a_excluded` changed.
	bool DrawOutfitSummary(State& a_state, int a_index, const std::string& a_situations, float a_bottom,
		std::vector<std::uint32_t>* a_excluded = nullptr, const OutfitRows::Row* a_row = nullptr);

	// An outfit's piece count line, the pieces whose plugin is not loaded included.
	std::string PieceCountText(std::size_t a_loaded, std::size_t a_unloaded);

	// A count line (Theme::CountText) whose hover lists `a_unloaded`, the pieces that are not
	// loaded, under their plugin's name; no tooltip while that is empty.
	void DrawCountLine(const char* a_text, const std::vector<CaptureWindow::UnloadedPiece>& a_unloaded, bool a_opensField = true);

	enum class MissingChoice
	{
		kNone,
		kGoOn,  // Remove or Keep: the save goes on to its own confirmation
		kBack
	};

	// Opens the Missing items popup when outfit `a_outfit` (index into request.existingOutfits;
	// -1 for none) has pieces whose form is not found, which a save that updates it asks about
	// first. Returns whether it opened.
	// Contract: in the ID scope DrawMissingItemsPopup is drawn in.
	bool OpenMissingItems(const State& a_state, int a_outfit);

	// Missing items: outfit `a_outfit`'s pieces whose form is not found, under their plugin's
	// name, then Remove (State::removeMissing true), Keep (false) and Back; Escape is Back.
	// Without `a_keep` (the Wardrobe page's Clean Up) only Remove and Cancel, Cancel as Back.
	// Nothing is written here.
	MissingChoice DrawMissingItemsPopup(State& a_state, int a_outfit, bool a_keep = true);

	// Pieces' names (indices into request.pieces) in read-only rows laid out as the outfit
	// list's.
	void DrawPieceNames(const State& a_state, const std::vector<std::size_t>& a_pieces);

	// An outfit's pieces (indices into request.pieces) under Name and Type labels that sort them
	// (OutfitPieceOrder), as the Dress page's tick rows, with their icons: a ticked one is worn
	// with the outfit, an unticked one left off, its armor in `a_excluded` (FormIDs, ascending).
	// A click ticks or unticks one, but the last ticked one stays ticked. With no `a_excluded`
	// every row is unticked and takes no click. The list ends by screen Y `a_bottom` and scrolls
	// when it needs more; one row shows at least. With `a_dropdownOutfit`, the library outfit the
	// rows are of, a row of an outfit the target wears ends in the item dropdown's arrow
	// (ItemDropdownFor); the caller draws the dropdown (DrawItemDropdown). With `a_outfit`, the
	// library outfit the rows are of, worn on row `a_row` (nullptr: by what the outfit designates),
	// a row of an outfit the target does not wear names the item that wearing it puts on, with its
	// marks (WornItemOf). Returns true when `a_excluded` changed.
	bool DrawPieceChoices(State& a_state, const std::vector<std::size_t>& a_pieces, std::vector<std::uint32_t>* a_excluded, float a_bottom = FLT_MAX,
		std::uint32_t a_dropdownOutfit = 0, std::uint32_t a_outfit = 0, const OutfitRows::Row* a_row = nullptr);

	// `a_pieces` less those whose armor `a_excluded` names, or all of them when that leaves
	// none, as dressing wears them (OutfitRows::WornPieces).
	std::vector<std::size_t> WornOf(const State& a_state, const std::vector<std::size_t>& a_pieces, const std::vector<std::uint32_t>& a_excluded);

	// Those of `a_excluded` that name one of `a_pieces`; none when they name every one, as
	// dressing then wears them all.
	std::vector<std::uint32_t> ExcludedAmong(const State& a_state, const std::vector<std::size_t>& a_pieces, std::vector<std::uint32_t> a_excluded);

	// What an Apply popup dresses the actor in (docs/outfit-management-ui.md §4): the Wardrobe
	// page's selected outfit, or the outfit the Save page's Create and Wear creates or its Update tab
	// updates.
	struct ApplySubject
	{
		std::string       name;        // as the library has it, or as it is created
		OutfitIcons::Icon icon;        // likewise
		std::uint32_t     id = 0;      // its library id; 0 for one not created yet
		std::string       applyLabel;  // the button of the popup that offers no situation: "Wear Now", "Save and Wear", "Create and Wear" (on a group "Apply", ...)
		// What is saved first, which the question says before what Apply does (`Create A,
		// then ...?`, `Save changes and ...?`).
		enum class SaveFirst
		{
			kNothing,
			kCreate,  // the outfit itself, by Create and Wear
			kEdits    // the Save page's Update tab's changes
		};
		SaveFirst saveFirst = SaveFirst::kNothing;
		void (*drawSaveLines)(const State&) = nullptr;  // the lines under the question saying what is saved; nullptr for none
		// It is a layer, as it will be once saved: Apply gives it to a row as its layer, over the
		// row's base, and compares it with the layer the actor wears.
		bool layer = false;
	};

	// The situation row Apply offers to give library outfit `a_outfit` (0 for one not created
	// yet) beside the Default: the one the actor wears another outfit for now. nullopt when
	// they wear the Default, nothing of Livery's or that outfit itself. For a layer (`a_layer`):
	// the situation they wear another layer for, or with no layer on, the one their outfit is
	// worn for.
	std::optional<std::size_t> OfferedRow(const State& a_state, std::uint32_t a_outfit, bool a_layer);

	// The row Apply gives the outfit when no row is offered (OfferedRow): the situation the
	// actor wears it for now, which it is dressed again for, else the Default.
	std::size_t DirectApplyRow(const State& a_state, bool a_layer);

	// Whether Apply of library outfit `a_outfit` (0 for one not created yet) asks first,
	// library edits aside: a situation row is offered, or the Default's worn outfit of its kind
	// would be replaced.
	bool ApplyAsksFirst(const State& a_state, std::uint32_t a_outfit, bool a_layer);

	// The body of an Apply popup, inside BeginModal: with a row offered (OfferedRow) Yes and
	// Cancel, else `a_subject.applyLabel` and Cancel. Returns the row the user applies the outfit
	// to, or nullopt.
	std::optional<std::size_t> DrawApplyPopupBody(const State& a_state, const ApplySubject& a_subject);

	// The parts of an Apply popup, as DrawApplyPopupBody draws them, for a popup that sets them
	// out itself (the Save page's, DrawSaveApplyPopup).
	// The lines of an Apply popup above its buttons: with a row offered (OfferedRow) the offer's,
	// else the direct question's.
	void DrawApplyLines(const State& a_state, const ApplySubject& a_subject);
	// `Lydia is wearing B for Town.` for offered row `a_row` (`Lydia is wearing B, one of their
	// Town outfits.` with random on; the row's items are never one of them; on a group the wearer
	// named is the actor in view its preview dresses).
	void DrawWearingLine(const State& a_state, const ApplySubject& a_subject, std::size_t a_row);
	// In place of DrawApplyLines when the save gives no row: the lines of what is saved, the
	// wearer's line with a row offered (DrawWearingLine), then `Lydia's Town outfit will remain
	// unchanged.` for the row Apply would give (`... outfits ...` with random on; on a group `The
	// Town outfit for Bandits ...`).
	void DrawKeptRowLines(const State& a_state, const ApplySubject& a_subject);
	// `a_label` (Yes, or the subject's apply label) and Cancel, either closing the popup. Returns
	// true on the first.
	bool DrawApplyPopupButtons(const char* a_label);

	// --- Condition editor parts (ConditionParts.cpp) --------------------------
	//
	// What a condition editor draws its rows with, knowing no kind of condition: the Situations
	// page's, and the Groups page's (docs/npc-groups.md §9).

	// The widest of `a_labels` as a dropdown's preview and row (Theme::DropdownWidth).
	float WidestDropdown(std::initializer_list<const char*> a_labels);

	// A row's operator: `a_positive` while `a_negated` is off, `a_negative` on. Returns true when
	// switched; `a_hovered` tells the caller to show the kind's help (never while open).
	bool DrawNegationDropdown(const char* a_id, const char* a_positive, const char* a_negative, float a_width, bool& a_negated, bool& a_hovered);

	// A value a values dropdown offers: its label, its bit of the row's values, a rule above it
	// ending a group of values, its tip on hover (nullptr for none).
	struct ValueOption
	{
		const char*   label = nullptr;
		std::uint32_t bit = 0;
		bool          ruleAbove = false;
		const char*   tip = nullptr;
	};

	// `a_options` as a multi-choice dropdown over `a_values`' bits, `a_width` the room it takes.
	// Returns true when one was ticked or unticked.
	bool DrawValuesDropdown(std::span<const ValueOption> a_options, std::uint32_t& a_values, float a_width);

	// The widths a values dropdown asks for: the least that shows its widest value, and the most
	// it needs, every value ticked.
	struct ValuesWidth
	{
		float least;
		float most;
	};

	ValuesWidth ValuesDropdownWidth(std::span<const ValueOption> a_options);

	// A condition's line's plain text level with its dropdowns' text.
	void AlignTextToField();

	// A row's forms as a list inside its box (Theme::BeginList), as tall as its `a_rows` rows, a
	// Theme::RemovableRow each. Returns whether to draw them; EndFormList follows either way.
	bool BeginFormList(std::size_t a_rows);
	void EndFormList();

	// A condition's box: a 1px rule-coloured line with round corners around what is drawn between
	// BeginConditionBox and EndConditionBox, padded inside, a gap under it. `a_right` is its
	// right edge (screen x); the content's right edge is that less the padding.
	// Contract: inside a scroll area, a child window with no table (its content region is
	// narrowed by the padding until EndConditionBox).
	struct ConditionBox
	{
		ImVec2 topLeft;   // screen, whole pixels
		float  right;     // screen x
		ImVec2 padding;   // inside, whole pixels at the window's scale
		float  rounding;  // its corners' radius at the window's scale
	};

	ConditionBox BeginConditionBox(float a_right);
	// Draws the box and leaves the cursor under it past the gap. Returns its height.
	float EndConditionBox(const ConditionBox& a_box);
	// The width of a box whose content is `a_content` wide.
	float ConditionBoxWidth(float a_content);

	// A condition's phrase in an Applies sentence (AppliesSentenceRuns): its text, whether the
	// condition is left out (nothing selected), and its colour otherwise (0 for the text's).
	struct AppliesPhrase
	{
		std::string text;
		bool        leftOut = false;
		unsigned    color = 0;
	};

	// An Applies sentence for Theme::RunLinks: `a_phrases` in order, an ASCII first letter in upper
	// case (SituationRules::CapitalizeFirst), joined by the list separator and ended by AppliesEnd,
	// so run / 2 is the phrase; each a link while `a_links`, one left out greyed after a warning
	// mark.
	// Contract: `a_phrases` is not empty; the runs point into it and are valid while it is unchanged.
	std::vector<Theme::LinkRun> AppliesSentenceRuns(std::vector<AppliesPhrase>& a_phrases, bool a_links);

	// --- Form picker (FormPicker.cpp) -----------------------------------------
	//
	// A popup that picks forms for a condition's row from a list (the Add spell popup): a line
	// saying what it adds, a search, the source's options, the entries that match, each with a
	// tick, how many are ticked with Clear All; Add, greyed with none ticked, / Cancel.

	// An entry as a picker's list draws it.
	struct PickerRow
	{
		const char*    name = "";       // a view into the source's entry
		Theme::RowIcon icon;            // before its name; no key for none
		bool           held = false;    // the row it adds to has it already: ticked, greyed, no click
		bool           ticked = false;  // picked
	};

	// What a picker lists and picks: its entries, and the ones ticked, which it keeps across
	// searches.
	class FormPickerSource
	{
	public:
		virtual ~FormPickerSource() = default;

		virtual std::size_t      Count() const = 0;
		virtual std::string_view Name(std::size_t a_entry) const = 0;  // what the search matches
		virtual PickerRow        Row(std::size_t a_entry) const = 0;
		virtual std::string      Tip(std::size_t a_entry) const = 0;  // on hover
		virtual void             Toggle(std::size_t a_entry, bool a_ticked) = 0;
		virtual std::size_t      Picked() const = 0;  // how many are ticked, those the search hides too
		virtual void             ClearPicks() = 0;

		// The options under the search, which change the entries: the width their row needs
		// before it is drawn once (0 when it does not widen the popup), and their row. DrawOptions
		// returns true when the entries changed.
		virtual float OptionsWidthGuess() const { return 0.0f; }
		virtual bool  DrawOptions() { return false; }
		// Whether nothing is listed until something is typed.
		virtual bool NeedsSearch() const { return false; }
		// Whether its entries have icons (PickerRow::icon): their names then start past an
		// icon's room, those without one too, so the names line up.
		virtual bool HasIcons() const { return false; }
		// Whether the entry is one of those listed first, a line under the last of them shown.
		// Contract: those entries come before every other.
		virtual bool ListedFirst(std::size_t) const { return false; }
		// The entry's section: with nothing typed, a gap parts two sections among the entries not
		// listed first.
		// Contract: those entries come section by section.
		virtual int Section(std::size_t) const { return 0; }
	};

	// The texts of a picker: its popup's ID, the line over the search, the count line's wording
	// for one and for several ({0}), the line past the most it lists ({0} how many more), and
	// Add's reason while none is ticked.
	struct FormPickerTexts
	{
		const char*   popup;
		std::string   lead;
		Strings::Text oneSelected;
		Strings::Text selected;
		Strings::Text more;
		Strings::Text needPick;
	};

	// Opens picker `a_popup` with nothing typed, the search focused, the list from `a_source`.
	void OpenFormPicker(State& a_state, FormPickerState& a_picker, const FormPickerSource& a_source, const char* a_popup);

	// The picker popup, opened by OpenFormPicker. Returns true on Add; the source holds the ticked
	// entries.
	bool DrawFormPicker(State& a_state, FormPickerState& a_picker, FormPickerSource& a_source, const FormPickerTexts& a_texts);

	// --- the Situations page (SituationPage.cpp) --------------------------------

	void DrawSituationPage(State& a_state);

	// Starts the Situations page's edits from the request: each situation's name and row, and
	// the Default's pieces. The selected situation and the folded headings follow
	// their situations from `a_before`, the request's situations the edits were made for;
	// none for a situation gone.
	void FillSituationForm(State& a_state, const std::vector<CaptureWindow::SituationInfo>& a_before);

	// Selects `a_situation` (a situation just created), scrolls the Situation List to it and opens
	// its Edit situation popup on the page's next frame; nothing for one the page does not list.
	void SelectSituation(State& a_state, Situations::Situation a_situation);

	// A situation's name or a user's situation's conditions differ from situations.json, or a
	// row from the actor's.
	bool HasSituationEdits(const State& a_state);

	// Saves the page's edits now, a name still being typed ended first. Returns whether a save
	// is on its way; the page takes no input until it ends.
	bool SaveSituationEdits(State& a_state);

	// The star's tooltip from the page's edits, as OutfitBrowser::State::situations from the
	// actor's rows: "For Town, Cold", the situations (never Default) whose edited row holds
	// `a_outfit` by their edited names; "" for none.
	std::string EditedSituationsText(const State& a_state, std::uint32_t a_outfit);

	// The pieces of the outfit selected (SituationForm::viewedOutfit), less those its row leaves
	// off when it was selected under a row that holds it, a layer's over what the actor wears now
	// (OverWorn): what the preview shows. Empty with none selected.
	std::vector<std::size_t> ViewedOutfitPieces(const State& a_state);

	// What the preview shows of the Wardrobe page's selected outfit: as edited, less its unticked
	// items, a layer's over what the actor wears now (OverWorn). Contract: an outfit is selected.
	std::vector<std::size_t> ManagedPreview(const State& a_state);

	// Drags the outfit row just laid out, carrying `a_payload`, shown as a see-through copy of
	// the row (Theme::OutfitDragGhost) named `a_label`, with its `a_grip` and `a_icon` (nullptr
	// for none), under a layer's badge with `a_layer`.
	void OfferOutfitDrag(const OutfitPayload& a_payload, const char* a_label, Theme::Grip a_grip, const OutfitIcons::Icon* a_icon, bool a_layer = false);

	// Where a drop puts what is dragged: a line across the current list at `a_y`.
	void DrawInsertLine(float a_y);

	// Where a drop goes as a whole: a frame from `a_min` to `a_max` (screen pixels), in the
	// current window.
	void DrawDropFrame(ImVec2 a_min, ImVec2 a_max);

	// An outfit's icon as the skins draw it. Contract: the key is a view into `a_icon`, so the
	// result lives no longer than it.
	// With `a_layer`, under the badge of a layer (Theme::RowIcon::badge), its name in
	// kLayerNameRgb and `Layered outfit` over the icon on hover: every outfit icon shows them for
	// a layer, but for an icon field that opens Choose icon (DrawNameField), which keeps its own
	// tooltip.
	inline Theme::RowIcon RowIconOf(const OutfitIcons::Icon& a_icon, bool a_layer)
	{
		Theme::RowIcon icon{ a_icon.key, OutfitIcons::ColorOf(a_icon.color).rgb };
		icon.badge = a_layer;
		icon.nameRgb = a_layer ? kLayerNameRgb : 0;
		icon.tooltip = a_layer ? Strings::Get(Strings::Text::kLayerIconTip) : nullptr;
		return icon;
	}

	inline Theme::RowIcon RowIconOf(const CaptureWindow::ExistingOutfit& a_outfit)
	{
		return RowIconOf(a_outfit.icon, a_outfit.layer);
	}

	// `a_color` as 0xRRGGBB, its alpha dropped.
	inline std::uint32_t RgbOf(const ImVec4& a_color)
	{
		const auto channel = [](float a_value) { return static_cast<std::uint32_t>(std::lround(std::clamp(a_value, 0.0f, 1.0f) * 255.0f)); };
		return channel(a_color.x) << 16 | channel(a_color.y) << 8 | channel(a_color.z);
	}

	// The text colour, 0xRRGGBB: a category's icon has no colour of its own and is drawn in it, as
	// a situation's star is.
	inline std::uint32_t TextRgb()
	{
		return RgbOf(ImGui::GetStyleColorVec4(ImGuiCol_Text));
	}

	// A category's icon `a_key` (FolderInfo::icon) as a row icon, in the text colour.
	inline Theme::RowIcon FolderRowIcon(std::string_view a_key)
	{
		return { a_key, TextRgb() };
	}

	// --- names in popup lines -------------------------------------------------
	//
	// A popup's line (RunLine) names an outfit, a situation or a chest without quotes, after its
	// icon, both in the palette's emphasis; tooltips, HUD messages and errors keep the quotes.
	// Contract: a part's text and key are views into the arguments, which must outlive the line.

	inline Theme::SubtitleRun TextRun(const char* a_text)
	{
		return { .text = a_text };
	}

	// With `a_layer`, as RowIconOf: its icon under a layer's badge with its tooltip, its name in
	// kLayerNameRgb.
	inline Theme::SubtitleRun OutfitRun(const std::string& a_name, const OutfitIcons::Icon& a_icon, bool a_layer)
	{
		return { .text = a_name.c_str(),
			.rowIconKey = a_icon.key,
			.badge = a_layer,
			.rgb = a_layer ? kLayerNameRgb : 0,
			.iconTooltip = a_layer ? Strings::Get(Strings::Text::kLayerIconTip) : nullptr,
			.isName = true };  // Nothing, with no icon, is a name too
	}

	inline Theme::SubtitleRun OutfitRun(const CaptureWindow::ExistingOutfit& a_outfit)
	{
		return OutfitRun(a_outfit.name, a_outfit.icon, a_outfit.layer);
	}

	// An item under name `a_name` after its piece's icon, as its row shows it: no icon for a piece
	// with none or one whose PNG is missing (a stack's key not found draws the default outfit icon).
	inline Theme::SubtitleRun ItemRun(const CaptureWindow::Piece& a_piece, const std::string& a_name)
	{
		Theme::SubtitleRun run{ .text = a_name.c_str(), .isName = true };
		if (Theme::HasOutfitIcon(a_piece.icon)) {
			run.layers[0] = { a_piece.icon, a_piece.iconColor };
		}
		return run;
	}

	// The situation star in `a_color` (SituationIcon). The layer keys outlive the call.
	inline Theme::RowIcon SituationStar(std::string_view a_color)
	{
		Theme::RowIcon icon;
		const auto     faces = SituationIcon::Faces(a_color);
		for (std::size_t i = 0; i < faces.size(); ++i) {
			icon.layers[i] = { faces[i].key, faces[i].rgb };
		}
		return icon;
	}

	// A situation's name after its star. With `a_default`, the Default's form. With `a_color`
	// empty, the line star (the Situations tab's), which a sentence uses for the word situation
	// itself. A colour draws that situation's own star.
	inline Theme::SubtitleRun SituationRun(const char* a_name, bool a_default = false, std::string_view a_color = {})
	{
		if (a_default || a_color.empty()) {
			return { .text = a_name, .icon = a_default ? Theme::HeadingIcon::kBareForm : Theme::HeadingIcon::kStar };
		}
		Theme::SubtitleRun run{ .text = a_name };
		run.layers = SituationStar(a_color).layers;
		return run;
	}

	// Row `a_row`'s name as situations.json has it, the Default's (0) after its form.
	inline Theme::SubtitleRun RowRun(const State& a_state, std::size_t a_row)
	{
		return SituationRun(RowName(a_state, a_row), a_row == 0);
	}

	// A collection's cards: the front in `a_color`, the two behind it turned by kHueStep each
	// (CollectionIcon). The layer keys outlive the call.
	inline Theme::RowIcon ChestIcon(std::string_view a_color)
	{
		const auto     rgb = OutfitIcons::ColorOf(a_color).rgb;
		Theme::RowIcon icon;
		icon.layers[0] = { CollectionIcon::kBack, CollectionIcon::ShiftHue(rgb, CollectionIcon::kHueStep * 2.0f) };
		icon.layers[1] = { CollectionIcon::kMiddle, CollectionIcon::ShiftHue(rgb, CollectionIcon::kHueStep) };
		icon.layers[2] = { CollectionIcon::kFront, rgb };
		return icon;
	}

	// A collection's name as a heading's part, its own coloured cards before it.
	inline Theme::SubtitleRun ChestRun(const std::string& a_name, std::string_view a_color)
	{
		Theme::SubtitleRun run{ .text = a_name.c_str(), .isName = true };
		run.layers = ChestIcon(a_color).layers;
		return run;
	}

	// A group's two figures: the left in `a_color`, the right with 20% black (GroupIcon). The
	// layer keys outlive the call.
	inline Theme::RowIcon GroupRowIcon(std::string_view a_color)
	{
		const auto     rgb = OutfitIcons::ColorOf(a_color).rgb;
		Theme::RowIcon icon;
		icon.layers[0] = { ::GroupIcon::kLeft, rgb };
		icon.layers[1] = { ::GroupIcon::kRight, ::GroupIcon::RightRgb(rgb) };
		return icon;
	}

	// A group's name after its own coloured figures. The name's look stays the sentence's.
	inline Theme::SubtitleRun GroupRun(const std::string& a_name, std::string_view a_color)
	{
		Theme::SubtitleRun run{ .text = a_name.c_str() };
		run.layers = GroupRowIcon(a_color).layers;
		return run;
	}

	// One popup line of `a_parts` (Theme::RunText).
	inline void RunLine(std::initializer_list<Theme::SubtitleRun> a_parts)
	{
		Theme::RunText({ a_parts.begin(), a_parts.size() });
	}

	// A text's parts as a line draws them: its words, with `a_values[n]` where it names {n}
	// (Strings::Pieces); a value the list lacks, or one with no text and no icon, is left out.
	struct TextRuns
	{
		static constexpr std::size_t kMaxParts = 9;  // four values among their words

		std::array<Theme::SubtitleRun, kMaxParts> parts{};
		std::size_t                               count = 0;

		std::span<const Theme::SubtitleRun> Parts() const { return { parts.data(), count }; }
	};

	inline TextRuns RunsOf(Strings::Text a_text, std::initializer_list<Theme::SubtitleRun> a_values)
	{
		TextRuns runs;
		for (const auto& piece : Strings::Pieces(a_text)) {
			if (runs.count == TextRuns::kMaxParts) {
				break;
			}
			if (piece.value < 0) {
				runs.parts[runs.count++] = TextRun(piece.words);
			} else if (static_cast<std::size_t>(piece.value) < a_values.size()) {
				const auto& value = a_values.begin()[piece.value];
				if ((value.text && *value.text) || value.icon != Theme::HeadingIcon::kNone || !value.rowIconKey.empty()) {
					runs.parts[runs.count++] = value;
				}
			}
		}
		return runs;
	}

	// One popup line of text `a_text` with `a_values` in it (RunsOf).
	inline void RunLine(Strings::Text a_text, std::initializer_list<Theme::SubtitleRun> a_values)
	{
		Theme::RunText(RunsOf(a_text, a_values).Parts());
	}

	// What row `a_row` wears now with random off, as a line's part: its outfit, else the row's
	// items not in the Wardrobe.
	Theme::SubtitleRun HeldOutfitRun(const State& a_state, std::size_t a_row, bool a_layer);

	// The outfit the actor wears now (Request::outfitName), or `items that are not a saved
	// outfit` for a row's items, as a line's part; with `a_layer`, the layer they wear over it
	// when they wear one.
	Theme::SubtitleRun WornOutfitRun(const State& a_state, bool a_layer = false);

	// --- The item dropdown (ItemDropdown.cpp; docs/wardrobe-storage.md §8.7) ------

	// The dropdown of piece `a_piece`'s row, on the Dress page or the Wardrobe page's details column
	// (`a_wardrobe`), for library outfit `a_outfit`: where it is (its rect not set) while the target
	// wears that outfit as the base or the layer, on a row that holds it, and the dropdown has
	// something to offer; nullopt where the row has none (a group, a group's member, an NPC whose
	// 3D is not loaded, Save only, an outfit they do not wear).
	std::optional<ItemDropdownAt> ItemDropdownFor(const State& a_state, std::size_t a_piece, std::uint32_t a_outfit, bool a_wardrobe);
	// The item row of piece `a_piece` a dressing in library outfit `a_outfit` on row `a_row` puts
	// on, as the Wardrobe page's Wear Now hands items over (the item dropdown's Use Outfit Default,
	// by the row's designation before the outfit's; nullptr reads the outfit's alone); -1 for none,
	// where a copy goes on or nothing.
	int WornItemOf(const State& a_state, std::size_t a_piece, std::uint32_t a_outfit, const OutfitRows::Row* a_row);
	// The dropdown of piece `a_piece`'s row of collection `a_chest` (docs/wardrobe-storage.md §8.8):
	// in the collection editor (`a_editor`), or under its heading on the Dress page; nullopt where
	// the window lists no real items or the list has fewer than two kinds to choose.
	std::optional<ItemDropdownAt> CollectionDropdownFor(const State& a_state, std::size_t a_piece, std::uint32_t a_chest, bool a_editor);
	// The item row collection `a_chest` shows piece `a_piece` by (§8.8): the best of its kind the
	// target may have at once, else one with no player enchantment, else another real item, a
	// stand-in never written back; DefaultItemOf's with none of those.
	int CollectionItemOf(const State& a_state, std::uint32_t a_chest, std::size_t a_piece);
	// The item row a loaded outfit or collection lists piece `a_piece` on (CaptureWindow.cpp); -1
	// for the piece's own row.
	int SourceItemOf(const State& a_state, const ShownSource& a_source, std::size_t a_piece);
	// The kind collection `a_chest` shows its armor `a_armor` by in this save
	// (ChestInfo::representatives); nullopt for none.
	std::optional<StorageRules::Identity> RepresentativeOf(const State& a_state, std::uint32_t a_chest, std::uint32_t a_armor);
	// A leave of the collection editor the user asked for (Leave): the armor its visit added and
	// that whose kind it chose go to Request::onChestStore; the visit ends.
	void RequestChestStore(State& a_state);
	// Whether the dropdown `a_at` names is open, for its row's arrow (Theme::RowArrow::open).
	bool IsItemDropdownOpen(const State& a_state, const ItemDropdownAt& a_at);
	// The arrow of the row laid out last was clicked: its dropdown `a_at` opens under the row, or
	// closes when it was open.
	void ClickItemDropdown(State& a_state, ItemDropdownAt a_at);
	// The dropdown, drawn in the page's own ID scope after its rows, and a choice made in it.
	void DrawItemDropdown(State& a_state);
	// Take on kTakeLentPopup for the dropdown's choice of a kind only an NPC has (LentAsk::designate),
	// item row `a_row` the one it takes: the choice made as for any other kind.
	void ChooseLentItem(State& a_state, const LentAsk& a_ask, int a_row);

	// Shared with ItemDropdown.cpp (CaptureWindow.cpp, OutfitPages.cpp).
	const CaptureWindow::DesignatedItem* DesignatedFor(const State& a_state, std::uint32_t a_id, std::size_t a_piece);
	PieceMarks                           EnchantMarks(const std::string& a_enchantment, const std::string& a_temper, bool a_byPlayer);
	bool                                 TickableAtOnce(const CaptureWindow::PieceItem& a_item);
	bool                                 ListsRealItems(const State& a_state);
	void                                 TickItemRow(State& a_state, const PieceList& a_list, std::size_t a_piece, int a_item);
	void                                 SortPieces(State& a_state);
	void                                 DrawTakeLentPopup(State& a_state);
	const std::string*                   HoveredMarkText(const PieceMarks& a_marks);
	std::size_t                          TickRow(const State& a_state, std::uint32_t a_outfit);
	bool                                 SavesManageTicks(const State& a_state);
	std::uint32_t                        ManagedOutfitId(const State& a_state);
	void                                 HandTicksSave(State& a_state, CaptureWindow::SituationSave a_save, std::vector<std::size_t> a_preview);
}
