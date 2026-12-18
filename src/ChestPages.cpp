// SPDX-License-Identifier: GPL-3.0-or-later
//
// The capture window's chest pages (docs/chest-ui.md; see CaptureWindow.cpp for the window,
// OutfitPages.cpp for the Load page they share, CaptureWindowInternal.h for the state).
//
// FILE MAP
//   Chest list   - the chests by name (the Chests page's, the Load page's with
//                  LoadSource::kChests) and a chest's items read only
//   Chests page  - the tab while Request::offersChests: the chest list, a click opening the
//                  editor on that chest; Create New Chest... (the New chest popup: a colour and a
//                  name, then Create / Cancel, handed to onChestCreate); Escape closes the window
//   Chest editor - the chest's colour and name, and two columns: left the items someone carries that are
//                  not in the chest, under the Dress page's group headings in its order,
//                  then the items taken out that nobody carries under their own heading, a
//                  click putting an item in; right the chest's items, a click taking one out;
//                  Add from Wardrobe... / Add from Chest... open the Load page, whose Add puts
//                  an outfit's or another chest's items in; Dress with Chest... (the
//                  Dress page with the chest loaded), Back, Remove (Remove chest?,
//                  onChestRemove) at the row's right end. An edit is saved shortly after the
//                  last one, or as the page is left (onChestUpdate). Nothing here dresses
//                  anyone. Its items show the kind the collection shows them by, chosen in each
//                  one's item dropdown (onChestRepresent); a leave the user asked for stores an item
//                  of the armor the visit added or chose (onChestStore, docs/wardrobe-storage.md
//                  §8.8).
#include "PCH.h"

#include "CaptureWindowInternal.h"

#include "Utils.h"
#include "sarrai/Theme.h"

#include <imgui.h>

#include <algorithm>
#include <cstring>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace CaptureWindow::Internal
{
	// --- Chest list -----------------------------------------------------------

	const CaptureWindow::ChestInfo& ChestAt(const State& a_state, int a_index)
	{
		return a_state.request.chests[static_cast<std::size_t>(a_index)];
	}

	int IndexOfChest(const State& a_state, std::uint32_t a_id)
	{
		const auto& chests = a_state.request.chests;
		const auto  found = std::ranges::find(chests, a_id, &CaptureWindow::ChestInfo::id);
		return a_id != 0 && found != chests.end() ? static_cast<int>(found - chests.begin()) : -1;
	}

	float RowListHeight(std::size_t a_rows, float a_reserved)
	{
		Theme::PushSmallFont();
		const float countLine = ImGui::GetTextLineHeightWithSpacing();
		Theme::PopSmallFont();
		const float rowHeight = Theme::OutfitRowHeight();
		return FittedListHeight(static_cast<float>((std::max)(a_rows, std::size_t{ 1 })) * rowHeight, rowHeight, a_reserved + countLine);
	}

	int DrawChestList(const State& a_state, int a_selected, int a_except, float a_reserved, Theme::Grip a_grip)
	{
		const auto&       chests = a_state.request.chests;
		const std::size_t listed = chests.size() - (a_except >= 0 ? 1 : 0);
		// No gap between rows: the rows hold the gap themselves (Theme::OutfitRow). Popped before
		// EndList.
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
		int clicked = -1;
		if (Theme::BeginList("chests", RowListHeight(listed, a_reserved))) {
			if (listed == 0) {
				Theme::HintRow(Strings::Get(a_except >= 0 ? Text::kNoOtherChests : Text::kNoChests), a_grip);
			}
			for (std::size_t i = 0; i < chests.size(); ++i) {
				const int index = static_cast<int>(i);
				if (index == a_except) {
					continue;
				}
				ImGui::PushID(index);
				const auto icon = ChestIcon(chests[i].color);
				if (Theme::OutfitRow(chests[i].name.c_str(), a_selected == index, {}, a_grip, &icon)) {
					clicked = index;
				}
				ShowClippedTip();
				ImGui::PopID();
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
		Theme::CountText(Strings::Format(listed == 1 ? Text::kChestsCountOne : Text::kChestsCount, listed).c_str(), false);
		if (clicked >= 0) {
			QueueMenuSound(kFocusSound);
		}
		return clicked;
	}

	void DrawChestDetails(const State& a_state, int a_index, const char* a_hint)
	{
		if (a_index < 0) {
			Theme::LabelText(a_hint);
			return;
		}
		const auto& chest = ChestAt(a_state, a_index);
		Theme::SectionGap();  // as the label beside it opens (Theme::LabelText)
		ImGui::TextUnformatted(chest.name.c_str());
		Theme::AfterFieldGap();
		DrawCountLine(PieceCountText(chest.pieces.size(), chest.unloadedPieces).c_str(), chest.unloaded);
		DrawPieceNames(a_state, chest.pieces);
	}

	// --- Chests page ----------------------------------------------------------

	void FillChestForm(State& a_state, int a_index)
	{
		auto& form = a_state.chest;
		form.chest = a_index;
		form.name.fill('\0');
		form.titleName.clear();
		form.pieces.clear();
		form.takenOut.clear();
		form.color = std::string{ OutfitIcons::kDefaultColor };
		if (a_index >= 0) {
			const auto& chest = ChestAt(a_state, a_index);
			std::strncpy(form.name.data(), chest.name.c_str(), kNameCapacity - 1);
			form.titleName = chest.name;
			form.pieces = chest.pieces;
			form.color = chest.color;
		}
	}

	bool HasChestEdits(const State& a_state)
	{
		const auto& form = a_state.chest;
		if (form.chest < 0) {
			return false;
		}
		const auto& chest = ChestAt(a_state, form.chest);
		return Trimmed(form.name.data()) != chest.name || form.pieces != chest.pieces || form.color != chest.color;
	}

	// Why the chest name typed in `a_name` cannot be saved, for DrawNameField and Create: another
	// chest than the one with id `a_self` (0 for none) has it, trimmed and ASCII case ignored, as
	// Chests refuses it. Empty when none does.
	std::string ChestNameProblem(const State& a_state, const std::array<char, kNameCapacity>& a_name, std::uint32_t a_self)
	{
		const auto name = ExampleMod::TrimWhitespace(a_name.data());
		for (const auto& chest : a_state.request.chests) {
			if (!name.empty() && chest.id != a_self && ExampleMod::CaseInsensitiveEqual(chest.name, name)) {
				return Strings::Format(Text::kChestNameTaken, name);
			}
		}
		return {};
	}

	// Opens the colour popup on the New chest popup (`a_forNew`) or the editor. The choice starts
	// as the colour showing; a hover is forgotten.
	void OpenChestColor(State& a_state, bool a_forNew)
	{
		auto& form = a_state.chest;
		form.colorForNew = a_forNew;
		form.colorPick = a_forNew ? form.newColor : form.color;
		form.colorHover.clear();
		ImGui::OpenPopup(kChestColorPopup);
	}

	// The colour popup: the cards in the colour under the mouse last frame (the choice when none
	// was), then the outfit colours, then OK / Cancel. OK keeps the choice; a change in the editor
	// is saved as any edit is. Hover writes nothing. Escape closes this popup alone.
	void DrawChestColorPopup(State& a_state)
	{
		constexpr int   kColumns = 10;
		constexpr float kTileGap = 2.0f;             // pixels at 1080p, as Choose icon's colours
		constexpr float kSwatchHeightRatio = 0.75f;  // of the frame height
		static_assert(OutfitIcons::kColors.size() % kColumns == 0);

		if (!BeginModal(kChestColorPopup)) {
			return;
		}
		auto&       form = a_state.chest;
		const float gap = kTileGap * Theme::Scale();
		const float width = static_cast<float>(kColumns) * Theme::IconTileSide() + static_cast<float>(kColumns - 1) * gap;
		const auto  preview = ChestIcon(form.colorHover.empty() ? form.colorPick : form.colorHover);
		const float field = Theme::IconFieldWidth();
		const float left = ImGui::GetCursorPosX();
		ImGui::SetCursorPosX(left + (std::max)(0.0f, (width - field) * 0.5f));
		Theme::IconField("##collectionColor", preview, false);
		ImGui::SetCursorPosX(left);

		form.colorHover.clear();
		const float padding = gap * 0.5f;
		const float swatch = (width + gap) / static_cast<float>(kColumns);
		const float swatchHeight = ImGui::GetFrameHeight() * kSwatchHeightRatio + gap;
		Theme::SectionGap();
		const float rowX = ImGui::GetCursorPosX() - padding;
		for (std::size_t i = 0; i < OutfitIcons::kColors.size(); ++i) {
			if (i % kColumns != 0) {
				ImGui::SameLine(0.0f, 0.0f);
			} else {
				if (i > 0) {
					ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y);
				}
				ImGui::SetCursorPosX(rowX);
			}
			const auto& color = OutfitIcons::kColors[i];
			ImGui::PushID(static_cast<int>(i));
			if (Theme::ColorSwatch("##color", color.rgb, form.colorPick == color.key, swatch, swatchHeight, padding)) {
				QueueMenuSound(kFocusSound);
				form.colorPick = color.key;
			}
			if (ImGui::IsItemHovered()) {
				form.colorHover = color.key;
				Theme::Tooltip(Strings::Get(color.name));
			}
			ImGui::PopID();
		}

		BeginButtonRow({ Strings::Get(Text::kOk), Strings::Get(Text::kCancel) });
		const bool ok = Theme::Button(Strings::Get(Text::kOk));
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (ok) {
			std::string& kept = form.colorForNew ? form.newColor : form.color;
			const bool   changed = kept != form.colorPick;
			kept = form.colorPick;
			if (changed && !form.colorForNew) {
				ScheduleAutosave(a_state);
			}
		}
		if (ok || cancel) {
			QueueMenuSound(ok ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}

	// The New chest popup: the colour and the name, then Create (Enter with a name typed that no
	// chest has) / Cancel (Escape). Returns true on Create; the name is State::chest.newName and
	// the colour State::chest.newColor. Escape over the colour popup closes that alone.
	bool DrawCreatePopup(State& a_state)
	{
		if (!BeginModal(kChestCreatePopup)) {
			return false;
		}
		ImGui::TextUnformatted(Strings::Get(Text::kNameNewChest));
		const auto problem = ChestNameProblem(a_state, a_state.chest.newName, 0);
		const auto icon = ChestIcon(a_state.chest.newColor);
		bool       iconClicked = false;
		const bool enter = DrawNameField(a_state, a_state.chest.newName, nullptr, &iconClicked, Strings::Get(Text::kChestName), false, problem,
			Strings::Get(Text::kCollectionColor), false, &icon);
		BeginButtonRow({ Strings::Get(Text::kCreate), Strings::Get(Text::kCancel) });
		const bool  typed = !Trimmed(a_state.chest.newName.data()).empty();
		const char* reason = problem.empty() ? nullptr : problem.c_str();
		const bool  create = ReasonButton(Strings::Get(Text::kCreate), typed ? reason : kNeedName) || enter;
		ImGui::SameLine();
		const bool picking = ImGui::IsPopupOpen(kChestColorPopup);
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || (!picking && ImGui::IsKeyPressed(ImGuiKey_Escape, false));
		EndButtonRow();
		if (create || cancel) {
			QueueMenuSound(create ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		if (iconClicked) {
			QueueMenuSound(kOkSound);
			OpenChestColor(a_state, true);
		}
		DrawChestColorPopup(a_state);
		ImGui::EndPopup();
		return create;
	}

	// Hands the name to onChestCreate; until the handler ends with SetOutfits or SetError the
	// page is greyed.
	// Contract: the handler writes chests.json first and changes nothing on a refused or
	// failed write (CLAUDE.md §2.1).
	void RequestChestCreate(State& a_state)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		auto onCreate = a_state.request.onChestCreate;
		SKSE::GetTaskInterface()->AddTask([onCreate, name = Trimmed(a_state.chest.newName.data()), color = a_state.chest.newColor] { onCreate(name, color); });
	}

	// A click on a chest opens the editor on it. Create New Chest... asks for a name and creates
	// an empty chest; the editor fills it.
	void DrawChestsPage(State& a_state)
	{
		ImGui::BeginDisabled(a_state.status != Status::kEditing);
		const char* createChest = Strings::Get(Text::kCreateNewChest);

		Theme::LabelText(Strings::Get(Text::kSelectChestToOpen));
		const int clicked = DrawChestList(a_state, -1, -1, 0.0f, Theme::Grip::kFlush);  // never selects a row
		if (!a_state.error.empty()) {
			DrawError(a_state.error);
		}
		BeginButtonRow({ { createChest, Theme::HeadingIcon::kChest } });
		ImGui::BeginDisabled(!a_state.request.onChestCreate);
		const bool create = Theme::Button(Theme::HeadingIcon::kChest, createChest);
		ImGui::EndDisabled();
		const bool exit = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
		EndButtonRow();
		ImGui::EndDisabled();

		if (clicked >= 0) {
			FillChestForm(a_state, clicked);
			// The editor's visit begins (docs/wardrobe-storage.md §8.8).
			auto& form = a_state.chest;
			form.visitChest = ChestAt(a_state, clicked).id;
			form.visitPieces = form.pieces;
			form.chosen.clear();
			GoToPage(a_state, Page::kChestEdit);
		} else if (create) {
			QueueMenuSound(kOkSound);
			a_state.chest.newName.fill('\0');
			a_state.chest.newColor = std::string{ OutfitIcons::kDefaultColor };
			a_state.error.clear();
			a_state.focusNameField = true;
			ImGui::OpenPopup(kChestCreatePopup);
		} else if (exit) {
			RequestLeave(a_state, { .exit = true });
		}
		if (DrawCreatePopup(a_state)) {
			RequestChestCreate(a_state);
		}
	}

	// --- Chest editor ---------------------------------------------------------

	// Puts item `a_piece` in the chest; it leaves the taken-out items.
	void PutIn(State& a_state, std::size_t a_piece)
	{
		auto&      form = a_state.chest;
		const auto at = std::ranges::lower_bound(form.pieces, a_piece);
		if (at == form.pieces.end() || *at != a_piece) {
			form.pieces.insert(at, a_piece);
		}
		std::erase(form.takenOut, a_piece);
		ScheduleAutosave(a_state);
	}

	// Takes item `a_piece` out; one nobody carries stays listed left, under Taken Out of Chest,
	// until the page is left.
	void TakeOut(State& a_state, std::size_t a_piece)
	{
		auto& form = a_state.chest;
		std::erase(form.pieces, a_piece);
		ScheduleAutosave(a_state);
		if (a_state.request.pieces[a_piece].group != CaptureWindow::PieceGroup::kNotCarried) {
			return;
		}
		const auto at = std::ranges::lower_bound(form.takenOut, a_piece);
		if (at == form.takenOut.end() || *at != a_piece) {
			form.takenOut.insert(at, a_piece);
		}
	}

	void AddToChest(State& a_state, const std::vector<std::size_t>& a_pieces)
	{
		for (const auto piece : a_pieces) {
			PutIn(a_state, piece);
		}
	}

	// Whether the left column lists the piece: someone carries it, it is not in the chest, and a
	// chest may take it (not Piece::npcOnly, which the write would refuse).
	bool IsOutside(const State& a_state, std::size_t a_piece)
	{
		const auto& piece = a_state.request.pieces[a_piece];
		return piece.group != CaptureWindow::PieceGroup::kNotCarried && !piece.npcOnly && !std::ranges::binary_search(a_state.chest.pieces, a_piece);
	}

	// The rows and headings the left column lists: the pieces outside the chest under their
	// groups' headings, then the taken-out items under theirs.
	struct OutsideCount
	{
		std::size_t rows = 0;
		std::size_t headings = 0;
	};

	OutsideCount CountOutside(const State& a_state)
	{
		OutsideCount count;
		std::size_t  group = kPieceGroupCount;
		for (const auto i : a_state.pieceOrder) {
			if (!IsOutside(a_state, i)) {
				continue;
			}
			if (GroupIndex(a_state.request.pieces[i].group) != group) {
				group = GroupIndex(a_state.request.pieces[i].group);
				++count.headings;
			}
			++count.rows;
		}
		if (!a_state.chest.takenOut.empty()) {
			++count.headings;
			count.rows += a_state.chest.takenOut.size();
		}
		return count;
	}

	// Both columns' lists are as tall as the taller one's rows (one row at least), capped as
	// FittedListHeight caps it with the two links under the left one, a frame's height each at
	// most. With the rows' spacing, none, pushed here: FittedListHeight takes the current
	// spacing off the rows' height, and the page's own would leave a scroll bar.
	// Contract: called at the left list's top, level with the right one's.
	float EditorListHeight(const State& a_state)
	{
		constexpr float kLinksUnder = 2.0f;

		const float rowHeight = Theme::OutfitRowHeight();
		const auto  outside = CountOutside(a_state);
		const float left = static_cast<float>(outside.rows) * rowHeight + static_cast<float>(outside.headings) * Theme::ListHeadingHeight();
		const float right = static_cast<float>(a_state.chest.pieces.size()) * rowHeight;
		const float links = kLinksUnder * ImGui::GetFrameHeightWithSpacing();
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
		const float height = FittedListHeight((std::max)({ left, right, rowHeight }), rowHeight, links);
		ImGui::PopStyleVar();
		return height;
	}

	// An item's row: its icon and name. Returns true when clicked.
	bool DrawItemRow(const State& a_state, std::size_t a_piece)
	{
		const auto&          piece = a_state.request.pieces[a_piece];
		const Theme::RowIcon icon{ piece.icon, piece.iconColor };
		ImGui::PushID(static_cast<int>(a_piece));
		const bool clicked = Theme::OutfitRow(piece.name.c_str(), false, {}, Theme::Grip::kFlush, &icon);
		ShowClippedTip();
		ImGui::PopID();
		return clicked;
	}

	// Left column: the items outside the chest under the Dress page's group headings, in
	// its order (State::pieceOrder), then the taken-out items. Returns the item clicked.
	std::optional<std::size_t> DrawItemsOutside(const State& a_state, float a_height)
	{
		const auto&                pieces = a_state.request.pieces;
		std::optional<std::size_t> clicked;
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
		if (Theme::BeginList("outside", a_height)) {
			std::size_t group = kPieceGroupCount;
			std::size_t listed = 0;
			for (const auto i : a_state.pieceOrder) {
				if (!IsOutside(a_state, i)) {
					continue;
				}
				if (GroupIndex(pieces[i].group) != group) {
					group = GroupIndex(pieces[i].group);
					Theme::ListHeading(a_state.headings[group].c_str(), GroupIcon(pieces[i].group));
				}
				if (DrawItemRow(a_state, i)) {
					clicked = i;
				}
				++listed;
			}
			if (!a_state.chest.takenOut.empty()) {
				Theme::ListHeading(Strings::Get(Text::kTakenOutOfChest), Theme::HeadingIcon::kChest);
				for (const auto i : a_state.chest.takenOut) {
					if (DrawItemRow(a_state, i)) {
						clicked = i;
					}
					++listed;
				}
			}
			if (listed == 0) {
				Theme::HintRow(Strings::Get(Text::kNoItemsToPutIn), Theme::Grip::kFlush);
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
		return clicked;
	}

	// An item of the chest: the item the collection shows it by (CollectionItemOf), its name and its
	// enchantment and tempering marks, else the armor's name, and with a kind to choose the item
	// dropdown's chevron (docs/wardrobe-storage.md §8.8), whose click opens it. Returns true when
	// the row is clicked.
	bool DrawInsideRow(State& a_state, std::size_t a_piece)
	{
		const auto&              piece = a_state.request.pieces[a_piece];
		const auto               chestId = a_state.chest.chest >= 0 ? ChestAt(a_state, a_state.chest.chest).id : 0;
		const int                shown = chestId != 0 && ListsRealItems(a_state) ? CollectionItemOf(a_state, chestId, a_piece) : -1;
		const auto*              item = shown >= 0 ? &piece.items[static_cast<std::size_t>(shown)] : nullptr;
		const auto               name = item && !item->item.name.empty() ? item->item.name : piece.name;
		const auto               marks = item ? EnchantMarks(item->enchantment, item->temper, item->item.enchantment != 0) : PieceMarks{};
		const auto               dropdown = chestId != 0 ? CollectionDropdownFor(a_state, a_piece, chestId, true) : std::nullopt;
		bool                     arrowClicked = false;
		const Theme::OutfitMarks rowMarks{ .chevron = dropdown ? Theme::RowChevron::kDown : Theme::RowChevron::kNone,
			.chevronClicked = &arrowClicked,
			.nameMarks = marks.Shown() };
		const Theme::RowIcon     icon{ piece.icon, piece.iconColor };
		ImGui::PushID(static_cast<int>(a_piece));
		const bool clicked = Theme::OutfitRow(name.c_str(), false, rowMarks, Theme::Grip::kFlush, &icon);
		if (const auto* hint = HoveredMarkText(marks)) {
			Theme::Tooltip(hint->c_str());
		} else {
			ShowClippedTip();
		}
		if (arrowClicked) {
			ClickItemDropdown(a_state, *dropdown);
		}
		ImGui::PopID();
		return clicked && !arrowClicked;
	}

	// Right column: the chest's items in the Dress page's order. Returns the item clicked.
	std::optional<std::size_t> DrawItemsInside(State& a_state, float a_height)
	{
		const auto&                inside = a_state.chest.pieces;
		std::optional<std::size_t> clicked;
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
		if (Theme::BeginList("inside", a_height)) {
			if (inside.empty()) {
				Theme::HintRow(Strings::Get(Text::kEmpty), Theme::Grip::kFlush);
			}
			for (const auto i : a_state.pieceOrder) {
				if (!std::ranges::binary_search(inside, i)) {
					continue;
				}
				if (DrawInsideRow(a_state, i)) {
					clicked = i;
				}
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
		return clicked;
	}

	enum class ChestAction
	{
		kNone,
		kDress,
		kRemove,
		kBack
	};

	// Dress with Chest... and Back centred, Remove a link at the row's right end, as the
	// Wardrobe page's. Dress is greyed while the chest as edited has no loaded item.
	ChestAction DrawChestButtons(const State& a_state)
	{
		const char* dressWithChest = Strings::Get(Text::kDressWithChest);

		const char* noDress = a_state.chest.pieces.empty() ? static_cast<const char*>(kNoLoadedPiece) : nullptr;
		BeginButtonRow({ { dressWithChest, Theme::HeadingIcon::kBareForm }, Strings::Get(Text::kBack) });
		const bool dress = ReasonButton(dressWithChest, noDress, nullptr, Theme::HeadingIcon::kBareForm);
		ImGui::SameLine();
		const bool back = Theme::Button(Strings::Get(Text::kBack)) || (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId));
		ImGui::BeginDisabled(!a_state.request.onChestRemove);
		const bool remove = Theme::LineLink(Theme::LinkIcon::kMinus, Strings::Get(Text::kRemove));
		ImGui::EndDisabled();
		if (dress) {
			return ChestAction::kDress;
		}
		if (remove) {
			return ChestAction::kRemove;
		}
		return back ? ChestAction::kBack : ChestAction::kNone;
	}

	// Hands the edits to onChestUpdate; until the handler ends with SetOutfits or SetError the
	// page takes no input. Contract: as RequestChestCreate's.
	void RequestChestUpdate(State& a_state)
	{
		const auto& form = a_state.chest;
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.autosaveAt = 0.0;
		a_state.quietSave = true;
		CaptureWindow::ChestEdit edit{ .chest = ChestAt(a_state, form.chest).id, .name = Trimmed(form.name.data()), .color = form.color, .pieces = form.pieces };
		auto                     onUpdate = a_state.request.onChestUpdate;
		SKSE::GetTaskInterface()->AddTask([onUpdate, edit = std::move(edit)] { onUpdate(edit); });
	}

	void RequestChestStore(State& a_state)
	{
		auto&       form = a_state.chest;
		const auto  visit = std::exchange(form.visitChest, 0);
		const auto  start = std::exchange(form.visitPieces, {});
		const auto  chosen = std::exchange(form.chosen, {});
		const int   chest = IndexOfChest(a_state, visit);
		const auto& request = a_state.request;
		if (chest < 0 || !request.onChestStore) {
			return;
		}
		// The chest as written: the leave saved its edits first, or gave up those refused.
		std::vector<CaptureWindow::ChestStoreItem> items;
		for (const auto piece : ChestAt(a_state, chest).pieces) {
			if (std::ranges::binary_search(start, piece) && std::ranges::find(chosen, piece) == chosen.end()) {
				continue;
			}
			const auto armor = request.pieces[piece].armor;
			items.push_back({ .armor = armor, .kind = RepresentativeOf(a_state, visit, armor) });
		}
		if (items.empty()) {
			return;
		}
		a_state.status = Status::kSaving;
		a_state.error.clear();
		SKSE::GetTaskInterface()->AddTask([onStore = request.onChestStore, items = std::move(items)] { onStore(items); });
	}

	// Hands the chest to onChestRemove. Contract: as RequestChestCreate's.
	void RequestChestRemove(State& a_state)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		auto onRemove = a_state.request.onChestRemove;
		SKSE::GetTaskInterface()->AddTask([onRemove, chest = ChestAt(a_state, a_state.chest.chest).id] { onRemove(chest); });
	}

	// The name as entered: an empty one, or one another chest has (ASCII case ignored), gives
	// way to the name as saved, with no message. A new name goes to the title and is saved as
	// any edit is. Contract: the field is not being typed in.
	void SettleChestName(State& a_state)
	{
		auto& form = a_state.chest;
		if (form.chest < 0) {
			return;
		}
		const auto& saved = ChestAt(a_state, form.chest);
		auto        entered = Trimmed(form.name.data());
		const bool  taken = std::ranges::any_of(a_state.request.chests, [&saved, &entered](const CaptureWindow::ChestInfo& a_chest) {
			return a_chest.id != saved.id && ExampleMod::CaseInsensitiveEqual(a_chest.name, entered);
		});
		if (entered.empty() || taken) {
			entered = saved.name;
			form.name.fill('\0');
			std::strncpy(form.name.data(), entered.c_str(), kNameCapacity - 1);
		}
		if (entered != form.titleName) {
			form.titleName = std::move(entered);
			ScheduleAutosave(a_state);
		}
	}

	bool SaveChestEdits(State& a_state)
	{
		SettleChestName(a_state);
		if (!a_state.request.onChestUpdate || !HasChestEdits(a_state)) {
			return false;
		}
		RequestChestUpdate(a_state);
		return true;
	}

	// Names the chest, then Remove / Cancel. Returns true on Remove.
	bool DrawChestRemovePopup(const State& a_state)
	{
		if (!BeginModal(kChestRemovePopup)) {
			return false;
		}
		if (a_state.chest.chest < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return false;
		}
		RunLine(Text::kRemoveChest, { ChestRun(ChestAt(a_state, a_state.chest.chest).name, a_state.chest.color) });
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

	// The name field, the two columns and their links, then Dress with Chest... / Back /
	// Remove. A click on an item
	// moves it to the other column; every edit is saved shortly after the last one, or as the
	// page is left.
	void DrawChestEditPage(State& a_state)
	{
		auto& form = a_state.chest;
		BeginPageDisabled(a_state);
		// A name another chest has shows why while it is typed, and gives way once entered.
		const auto icon = ChestIcon(form.color);
		bool       iconClicked = false;
		DrawNameField(a_state, form.name, nullptr, &iconClicked, Strings::Get(Text::kChestName), false,
			form.chest >= 0 ? ChestNameProblem(a_state, form.name, ChestAt(a_state, form.chest).id) : std::string{},
			Strings::Get(Text::kCollectionColor), false, &icon);
		// The name counts once it is entered: Enter or the field losing focus. Polled, as a
		// link's click can leave the page in the frame the field lets go.
		const bool nameActive = ImGui::IsItemActive();
		if (!nameActive) {
			SettleChestName(a_state);
		}
		std::optional<std::size_t> putIn;
		std::optional<std::size_t> takeOut;
		CountLinks                 links;
		if (BeginColumns("chest")) {
			NextColumn();
			ResetCellBaseline();
			Theme::LabelText(Strings::Get(Text::kChestItems), Theme::HeadingIcon::kBackpack);
			Theme::AfterFieldGap();
			const auto rows = CountOutside(a_state).rows;
			Theme::CountText(Strings::Format(rows == 1 ? Text::kItemsCountOne : Text::kItemsCount, rows).c_str());
			const float height = EditorListHeight(a_state);
			putIn = DrawItemsOutside(a_state, height);
			const auto* noOutfits = ReasonIf(a_state.request.existingOutfits.empty(), kNoOutfits);
			links.wardrobe = DrawCountLink(a_state, Strings::Get(Text::kAddFromWardrobe), noOutfits, Strings::Get(Text::kAddToChestFromWardrobeTip), Theme::HeadingIcon::kWardrobe,
				Theme::LinkLine::kNext);
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + kLinkRowGap * Theme::Scale());
			const auto* noOtherChests = ReasonIf(a_state.request.chests.size() <= 1, Strings::Get(Text::kNoOtherChests));
			links.chest = DrawCountLink(a_state, Strings::Get(Text::kAddFromChest), noOtherChests, Strings::Get(Text::kAddToChestFromChestTip), Theme::HeadingIcon::kChest,
				Theme::LinkLine::kNext);
			NextColumn();
			ResetCellBaseline();
			Theme::LabelText(Strings::Get(Text::kInChest), Theme::HeadingIcon::kChest);
			Theme::AfterFieldGap();
			if (form.chest >= 0) {
				const auto& chest = ChestAt(a_state, form.chest);
				DrawCountLine(PieceCountText(form.pieces.size(), chest.unloadedPieces).c_str(), chest.unloaded);
			} else {
				Theme::CountText(PieceCountText(form.pieces.size(), 0).c_str());
			}
			takeOut = DrawItemsInside(a_state, height);
			EndColumns();
		}
		DrawItemDropdown(a_state);  // greyed with the page while a write runs
		if (!a_state.error.empty()) {
			DrawError(a_state.error);
		}
		const auto action = DrawChestButtons(a_state);
		EndButtonRow();
		EndPageDisabled();
		// While a write runs only Escape gets past BeginDisabled; it does nothing then, as the
		// greyed buttons do nothing.
		if (a_state.status != Status::kEditing) {
			return;
		}

		if (putIn) {
			QueueMenuSound(kFocusSound);
			PutIn(a_state, *putIn);
		} else if (takeOut) {
			QueueMenuSound(kFocusSound);
			TakeOut(a_state, *takeOut);
		}
		if (links.wardrobe || links.chest) {
			QueueMenuSound(kOkSound);
			a_state.previewedOutfit = -1;
			a_state.previewedChest = -1;
			a_state.loadTarget = LoadTarget::kChest;
			a_state.loadSource = links.chest ? LoadSource::kChests : LoadSource::kOutfits;
			GoToPage(a_state, Page::kLoad);
		}
		switch (action) {
		case ChestAction::kDress:
			// Saves the edits first, as Back does; the Dress page then loads the chest as written.
			QueueMenuSound(kOkSound);
			RequestLeave(a_state, { .page = Page::kCapture, .loadChest = ChestAt(a_state, form.chest).id });
			break;
		case ChestAction::kRemove:
			QueueMenuSound(kOkSound);
			ImGui::OpenPopup(kChestRemovePopup);
			break;
		case ChestAction::kBack:
			QueueMenuSound(kCancelSound);
			RequestLeave(a_state, { .page = Page::kChests });
			break;
		case ChestAction::kNone:
			break;
		}
		if (iconClicked) {
			QueueMenuSound(kOkSound);
			OpenChestColor(a_state, false);
		}
		DrawChestColorPopup(a_state);
		if (DrawChestRemovePopup(a_state)) {
			RequestChestRemove(a_state);
		}
		// Contract: not while the name is typed, as a save would write it half typed, nor once a
		// link went to the Load page, whose Add a save's SetOutfits could undo; back here it runs.
		if (a_state.page == Page::kChestEdit && !nameActive && TakeAutosaveDue(a_state)) {
			SaveChestEdits(a_state);
		}
	}
}
