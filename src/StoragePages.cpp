// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Wardrobe page's storage popups and a save's storing (docs/wardrobe-storage.md; see
// CaptureWindow.cpp for the window and the Save page, OutfitPages.cpp for the Wardrobe page,
// CaptureWindowInternal.h for the state).
//
// FILE MAP
//   Requests            - a popup's ticked rows handed to Request::onTake / onStore in an SKSE
//                         task; the window waits (Status::kSaving) for SetOutfits or SetError
//   Store Items         - inside Manage Stored Items: the items that may be stored, the player's
//                         then the NPC's under a heading each, a tick row each; Store, greyed
//                         with none ticked, closes it and asks for the move / Back
//   Manage Stored Items - the stored items, a tick row each; Take, greyed with none ticked,
//                         Store Items..., Back. It stays open over a request, greyed while it
//                         waits, and shows what a request could not move.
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
#include <cfloat>
#include <cstddef>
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
		constexpr float kWidthInFonts = 24.0f;  // a storage popup's content width, in font sizes
		constexpr float kRowsTall = 10.0f;      // a storage list's height in rows, whatever it holds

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

		void SetPopupWidth()
		{
			// Set before the popup begins: the list runs past the content into the window's
			// padding in some skins, which a popup fitted to its content would grow by each frame.
			const float width = ImGui::GetFontSize() * kWidthInFonts + ImGui::GetStyle().WindowPadding.x * 2.0f;
			ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, FLT_MAX));
		}

		float StorageListHeight()
		{
			const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;  // Theme::TickRow's
			return FittedListHeight(rowHeight * kRowsTall, rowHeight);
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

		// --- Store Items --------------------------------------------------------

		void DrawStorableList(State& a_state)
		{
			using Group = CaptureWindow::PieceGroup;
			const auto& request = a_state.request;
			const auto& items = request.storage.storable;
			auto&       ticks = a_state.storage.storeTicks;
			PushListRowSpacing();
			if (Theme::BeginList("storable", StorageListHeight())) {
				const float columnX[] = { Theme::RowIconRoom() };
				for (std::size_t i = 0; i < items.size(); ++i) {
					if (i == 0 || items[i].fromPlayer != items[i - 1].fromPlayer) {
						// The NPC's by name: the Dress page's own heading names the actor in view.
						const auto heading = items[i].fromPlayer ? a_state.headings[GroupIndex(Group::kPlayer)] :
						                                           Strings::Format(Text::kGroupPlayerInventory, request.actorName);
						Theme::ListHeading(heading.c_str(), GroupIcon(items[i].fromPlayer ? Group::kPlayer : Group::kCarried));
					}
					ImGui::PushID(static_cast<int>(i));
					bool on = ticks[i];
					if (DrawItemRow(items[i], on, columnX)) {
						ticks[i] = on;
						QueueMenuSound(kFocusSound);
					}
					ImGui::PopID();
				}
			}
			ImGui::PopStyleVar();
			Theme::EndList();
		}

		// Store Items, inside Manage Stored Items. Returns the rows to store, the frame Store is
		// pressed; empty otherwise.
		// Contract: between Manage Stored Items' BeginModal and EndPopup, every frame.
		std::vector<std::size_t> DrawStoreItemsPopup(State& a_state)
		{
			SetPopupWidth();
			if (!BeginModal(kStoreItemsPopup)) {
				return {};
			}
			const auto& items = a_state.request.storage.storable;
			auto&       ticks = a_state.storage.storeTicks;
			FitTicks(ticks, items.size());
			Theme::PopupTitle(Strings::Get(Text::kStoreItems));
			ImGui::PushTextWrapPos(0.0f);
			if (items.empty()) {
				ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
				ImGui::TextUnformatted(Strings::Get(Text::kNoStorableItems));
				ImGui::PopStyleColor();
			} else {
				ImGui::TextUnformatted(Strings::Get(Text::kStoreItemsHelp));
			}
			ImGui::PopTextWrapPos();
			const auto rows = TickedRows(ticks);
			if (!items.empty()) {
				Theme::CountText(Strings::Format(Text::kStorageSelected, rows.size()).c_str());
				DrawStorableList(a_state);
			}

			const char* storeLabel = Strings::Get(Text::kStore);
			BeginButtonRow({ storeLabel, Strings::Get(Text::kBack) });
			const bool store = ReasonButton(storeLabel, ReasonIf(rows.empty(), kNeedPiece));
			ImGui::SameLine();
			const bool back = Theme::Button(Strings::Get(Text::kBack)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
			EndButtonRow();
			if (store || back) {
				QueueMenuSound(store ? kOkSound : kCancelSound);
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
			// The ticks as they were before this frame's clicks: Store is greyed without one.
			return store ? rows : std::vector<std::size_t>{};
		}

		// --- Manage Stored Items ------------------------------------------------

		void DrawStoredList(State& a_state)
		{
			const auto& items = a_state.request.storage.stored;
			auto&       ticks = a_state.storage.takeTicks;
			PushListRowSpacing();
			if (Theme::BeginList("stored", StorageListHeight())) {
				if (items.empty()) {
					DrawListHint(Strings::Get(Text::kNoStoredItems));
				}
				const float columnX[] = { Theme::RowIconRoom() };
				for (std::size_t i = 0; i < items.size(); ++i) {
					ImGui::PushID(static_cast<int>(i));
					bool on = ticks[i];
					if (DrawItemRow(items[i], on, columnX)) {
						ticks[i] = on;
						QueueMenuSound(kFocusSound);
					}
					ImGui::PopID();
				}
			}
			ImGui::PopStyleVar();
			Theme::EndList();
		}

		void DrawStoredItemsPopup(State& a_state)
		{
			SetPopupWidth();
			if (!BeginModal(kStoredItemsPopup)) {
				return;
			}
			// Before anything is drawn: the Escape that closes Store Items inside is not Back's
			// too, and that popup is gone once it is drawn. Not while a request is waited for.
			const bool  escape = a_state.status == Status::kEditing && ImGui::IsKeyPressed(ImGuiKey_Escape, false) &&
			                     !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
			const auto& request = a_state.request;
			auto&       form = a_state.storage;
			FitTicks(form.takeTicks, request.storage.stored.size());

			Theme::PopupTitle(Strings::Get(Text::kStoredItems));
			ImGui::BeginDisabled(a_state.status != Status::kEditing);
			const auto rows = TickedRows(form.takeTicks);
			Theme::CountText(Strings::Format(Text::kStorageSelected, rows.size()).c_str());
			DrawStoredList(a_state);
			if (!a_state.error.empty()) {
				DrawError(a_state.error);
			}

			const char* takeLabel = Strings::Get(Text::kTake);
			const char* storeLabel = Strings::Get(Text::kStoreItemsLink);
			const char* backLabel = Strings::Get(Text::kBack);
			BeginButtonRow({ takeLabel, storeLabel, backLabel });
			ImGui::BeginDisabled(!request.onTake);
			const bool take = ReasonButton(takeLabel, ReasonIf(rows.empty(), kNeedPiece), Strings::Get(Text::kTakeTip));
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::BeginDisabled(!request.onStore);
			const bool store = Theme::Button(storeLabel);
			ImGui::EndDisabled();
			ImGui::SameLine();
			const bool back = Theme::Button(backLabel) || escape;
			EndButtonRow();
			ImGui::EndDisabled();

			if (take) {
				QueueMenuSound(kOkSound);
				RequestMove(a_state, request.onTake, rows);
			} else if (store) {
				QueueMenuSound(kOkSound);
				form.storeTicks.assign(request.storage.storable.size(), false);
				ImGui::OpenPopup(kStoreItemsPopup);
			}
			if (auto toStore = DrawStoreItemsPopup(a_state); !toStore.empty()) {
				RequestMove(a_state, request.onStore, std::move(toStore));
			}
			if (back) {
				QueueMenuSound(kCancelSound);
				a_state.error.clear();  // a move's: the Wardrobe page under it has nothing to say of it
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
	}

	// --- Wardrobe page --------------------------------------------------------

	bool DrawStorageLink(const State& a_state)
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
		const bool clicked = Theme::LeftLineLink(Strings::Format(Text::kManageStoredItems, stored).c_str());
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
		std::size_t StoredCount(const State& a_state, const std::vector<std::size_t>& a_pieces)
		{
			return static_cast<std::size_t>(std::ranges::count_if(a_pieces, [&a_state](std::size_t a_piece) { return ChosenStorage(a_state, a_piece).stores; }));
		}
	}

	void DrawStoreNote(const State& a_state, const std::vector<std::size_t>& a_pieces)
	{
		const auto count = StoredCount(a_state, a_pieces);
		if (count == 0) {
			return;
		}
		ImGui::TextUnformatted(Strings::Format(Text::kItemsWillBeStored, count).c_str());
		const bool hovered = ImGui::IsItemHovered();
		if (FocusStandIn("##storeNote") || hovered) {
			Theme::Tooltip(Strings::Get(Text::kItemsWillBeStoredTip));
		}
	}

	void DrawGiveNote(const State& a_state, const std::vector<std::size_t>& a_pieces, bool a_dresses)
	{
		if (!a_dresses) {
			return;
		}
		// Those a save keeps in the Wardrobe (Piece::storage) come back from there; the others
		// stay the NPC's.
		auto gifts = GiftPieces(a_state, a_pieces);
		std::erase_if(gifts, [&a_state](std::size_t a_piece) { return ChosenStorage(a_state, a_piece).stores; });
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
			Theme::CountText(Strings::Format(Text::kStoreLog, count).c_str(), false);
			const float textTop = ImGui::GetItemRectMin().y;
			const bool  hovered = ImGui::IsItemHovered();
			const bool  retrieve = Theme::InlineLink(Strings::Get(Text::kRetrieve)) && request.onRetrieve;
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
		}
		DrawRetrievePopup(a_state);
		DrawStorageIntroPopup(a_state);
	}

	// --- Designated items -----------------------------------------------------

	namespace
	{
		// The rows of the popup: of `a_pieces`, those whose armor outfit `a_outfit` designates an
		// item for while the item its row stands for is another (StorageRules::Designates); none for
		// a piece nobody carries, whose designation stays.
		std::vector<DesignationRow> DesignationConflicts(const State& a_state, int a_outfit, const std::vector<std::size_t>& a_pieces)
		{
			std::vector<DesignationRow> rows;
			const auto&                 designated = OutfitAt(a_state, a_outfit).designated;
			for (const auto index : a_pieces) {
				const auto& piece = a_state.request.pieces[index];
				const auto& storage = ChosenStorage(a_state, index);
				if (!storage.item) {
					continue;
				}
				for (std::size_t i = 0; i < designated.size(); ++i) {
					if (designated[i].item.item == piece.armor && !StorageRules::Designates(designated[i].item, *storage.item)) {
						rows.push_back({ .piece = index, .designated = i });
					}
				}
			}
			return rows;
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

		// The rows, three lines each: the piece's name as a heading, then Original (the outfit's
		// designated item) and Current (the item saved now), one of them chosen.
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
					if (row.piece >= request.pieces.size() || row.designated >= a_outfit.designated.size()) {
						continue;  // the lists changed under the popup
					}
					const auto current = CurrentPiece(a_state, row.piece);
					ImGui::PushID(static_cast<int>(i));
					Theme::ListHeading(request.pieces[row.piece].name.c_str(), Theme::HeadingIcon::kNone);
					if (DrawDesignationChoice(a_outfit.designated[row.designated].piece, Text::kOriginalItem, !row.current, columnX)) {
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
