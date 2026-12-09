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
//                         Store Items... (setting on), Back. It stays open over a request, greyed while it
//                         waits, and shows what a request could not move.
//   Wardrobe page       - the Manage Stored Items (N) link and what opens the popup
//   A save's storing    - the note of the items a save stores, and the Store actual items? popup
//                         that holds a save until the setting is chosen (Yes / No / Back)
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

		// One plain item of an armor is stored (StorageRules::MayStore), and both the player and
		// the NPC may carry one: a tick on one unticks the other.
		void UntickSamePlain(const std::vector<CaptureWindow::StorageItem>& a_items, std::vector<bool>& a_ticks, std::size_t a_ticked)
		{
			if (!a_items[a_ticked].plain) {
				return;
			}
			for (std::size_t i = 0; i < a_items.size(); ++i) {
				if (i != a_ticked && a_items[i].plain && a_items[i].piece.armor == a_items[a_ticked].piece.armor) {
					a_ticks[i] = false;
				}
			}
		}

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
						if (on) {
							UntickSamePlain(items, ticks, i);
						}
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

			// Store Items only while the setting is on (Request::onStore); Take whatever it says.
			const char* takeLabel = Strings::Get(Text::kTake);
			const char* storeLabel = Strings::Get(Text::kStoreItemsLink);
			const char* backLabel = Strings::Get(Text::kBack);
			const bool  offersStore = static_cast<bool>(request.onStore);
			if (offersStore) {
				BeginButtonRow({ takeLabel, storeLabel, backLabel });
			} else {
				BeginButtonRow({ takeLabel, backLabel });
			}
			ImGui::BeginDisabled(!request.onTake);
			const bool take = ReasonButton(takeLabel, ReasonIf(rows.empty(), kNeedPiece), Strings::Get(Text::kTakeTip));
			ImGui::EndDisabled();
			ImGui::SameLine();
			bool store = false;
			if (offersStore) {
				store = Theme::Button(storeLabel);
				ImGui::SameLine();
			}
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
		ImGui::BeginDisabled(!request.onStorageList);
		const bool clicked = Theme::LeftLineLink(Strings::Format(Text::kManageStoredItems, request.storage.stored.size()).c_str());
		ImGui::EndDisabled();
		// With the setting off the link is there only for the items still stored (Request::onStore).
		if (ImGui::IsItemHovered()) {
			Theme::Tooltip(Strings::Get(request.onStore ? Text::kManageStoredItemsTip : Text::kManageStoredItemsOffTip));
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

	bool KeepsItems(const State& a_state, const std::vector<std::size_t>& a_pieces)
	{
		return std::ranges::any_of(a_pieces, [&a_state](std::size_t a_piece) {
			const auto& storage = a_state.request.pieces[a_piece].storage;
			return storage.stores || storage.designates;
		});
	}

	namespace
	{
		std::size_t StoredCount(const State& a_state, const std::vector<std::size_t>& a_pieces)
		{
			return static_cast<std::size_t>(std::ranges::count_if(a_pieces, [&a_state](std::size_t a_piece) { return a_state.request.pieces[a_piece].storage.stores; }));
		}
	}

	void DrawStoreNote(const State& a_state, const std::vector<std::size_t>& a_pieces)
	{
		const auto count = StoredCount(a_state, a_pieces);
		if (!a_state.request.storesItems || count == 0) {
			return;
		}
		ImGui::TextUnformatted(Strings::Format(Text::kItemsWillBeStored, count).c_str());
		const bool hovered = ImGui::IsItemHovered();
		if (FocusStandIn("##storeNote") || hovered) {
			Theme::Tooltip(Strings::Get(Text::kItemsWillBeStoredTip));
		}
	}

	bool AsksToStore(State& a_state, const std::vector<std::size_t>& a_pieces, StoreAsk a_then)
	{
		if (!a_state.request.asksToStore || StoredCount(a_state, a_pieces) == 0) {
			return false;
		}
		a_state.storeAsk = a_then;
		ImGui::OpenPopup(kStoreAskPopup);
		return true;
	}

	std::optional<StoreAsk> DrawStoreAskPopup(State& a_state)
	{
		if (!BeginModal(kStoreAskPopup)) {
			return std::nullopt;
		}
		Theme::PopupTitle(Strings::Get(Text::kStoreActualItemsTitle));
		ImGui::TextUnformatted(Strings::Get(Text::kStoreActualItemsBody));
		const char* yesLabel = Strings::Get(Text::kYes);
		const char* noLabel = Strings::Get(Text::kNo);
		const char* backLabel = Strings::Get(Text::kBack);
		BeginButtonRow({ yesLabel, noLabel, backLabel });
		const bool yes = Theme::Button(yesLabel);
		ImGui::SameLine();
		const bool no = Theme::Button(noLabel);
		ImGui::SameLine();
		const bool back = Theme::Button(backLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		std::optional<StoreAsk> then;
		if (yes || no) {
			QueueMenuSound(kOkSound);
			Settings::SetStoreActualItems(yes, "window");
			a_state.request.storesItems = yes;
			a_state.request.asksToStore = false;
			then = std::exchange(a_state.storeAsk, std::nullopt);
			ImGui::CloseCurrentPopup();
		} else if (back) {
			QueueMenuSound(kCancelSound);
			a_state.storeAsk.reset();
			a_state.removeMissing = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return then;
	}
}
