// SPDX-License-Identifier: GPL-3.0-or-later
//
// The item dropdown (docs/wardrobe-storage.md §8.7): an arrow at the right end of a piece's row of
// the outfit the target wears, on the Dress page and in the Wardrobe page's details column, whose
// list chooses which kind of item the target wears for that piece (the row designation,
// OutfitRows::Row::designations). See CaptureWindow.cpp for the Dress page, OutfitPages.cpp for
// the Wardrobe page, CaptureWindowInternal.h for the state.
//
// FILE MAP
//   Entries  - what a piece's dropdown lists, read from its items (Piece::items): Use Outfit
//              Default, the plain kind (named as the armor), one entry per kind
//              (StorageRules::KindsOf) with the best item of it the target may wear now, greyed
//              with its reason when there is none, and under AVAILABLE TO STORE the player's kinds
//              a Store would offer; a collection's row (§8.8) has no Use Outfit Default and no Store
//   Collections - the item a collection's row shows: its kind's best, else a stand-in
//   Choosing - a choice: on the Dress page the row is written (Request::onDesignate) and the
//              piece ticked on the item it wears, the move at the ticks' commit; on the Wardrobe
//              page the row is written and the target dressed at once (onSituationsSave); a kind
//              only an NPC has on loan asks first (kTakeLentPopup); in the collection editor the
//              collection's kind is recorded (onChestRepresent); on a collection's row of the
//              Dress page the tick alone changes
//   Popup    - the dropdown under its row, Store on AVAILABLE TO STORE, and the question of which
//              item to store when the player has several of the kind
//
// Nothing here writes or moves anything: the handlers do (Plugin.cpp), on the game thread.
#include "PCH.h"

#include "CaptureWindowInternal.h"

#include "sarrai/Theme.h"

#include <imgui.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace CaptureWindow::Internal
{
	namespace
	{
		using Place = CaptureWindow::ItemPlace;

		// --- Entries ----------------------------------------------------------

		// One entry of the dropdown.
		struct KindEntry
		{
			enum class What
			{
				kOutfitDefault,  // Use Outfit Default: the row designates nothing
				kNoEnchantment,  // the plain kind, named as the armor
				kKind            // a kind with a player enchantment or a name of the player's
			};
			What                   what = What::kKind;
			StorageRules::Identity values;  // the kind (StorageRules::KindOf); the armor alone for kNoEnchantment
			std::string            label;
			// The item it wears on the Dress page, the best of it the target may wear now (an index
			// into Piece::items); -1 for none: a copy where one is given, else nothing.
			int row = -1;
			// With no `row`: one on loan to an NPC it may be taken from, which a choice asks for
			// first; -1 for none.
			int         lentRow = -1;
			int         shown = -1;      // the item whose marks it shows; -1 for none
			std::string reason;          // why it is greyed; "" while it can be chosen
			bool        chosen = false;  // the row's designation now
			// Use Outfit Default's: the item the outfit designates for the piece, in its label and
			// tooltip; null for none, which shows the armor alone.
			// Contract: into the state's outfits, read in the frame EntriesOf ran.
			const CaptureWindow::DesignatedItem* outfitDefault = nullptr;
		};

		// A kind of the player's AVAILABLE TO STORE lists: its items' rows (indices into Piece::items).
		struct StoreEntry
		{
			StorageRules::Identity values;
			std::string            label;
			std::vector<int>       rows;
		};

		struct ItemEntries
		{
			std::vector<KindEntry>                entries;
			std::vector<StoreEntry>               store;
			std::size_t                           choices = 0;  // the entries but Use Outfit Default that can be chosen
			std::optional<StorageRules::Identity> designation;  // the row's now
		};

		// Whether `a_left` and `a_right` are one row's dropdown: the same piece, page and collection.
		bool SameDropdown(const ItemDropdownAt& a_left, const ItemDropdownAt& a_right)
		{
			return a_left.piece == a_right.piece && a_left.wardrobe == a_right.wardrobe && a_left.chest == a_right.chest && a_left.editor == a_right.editor;
		}

		// Whether the target may wear item row `a_item` as the page hands items over: not greyed, not on
		// loan to an NPC (a choice asks first), not a stored one that dresses in a copy (it never goes
		// on; the plain entry's copy is the same), and on the Wardrobe page not the player's, which its
		// dressing never hands over (AVAILABLE TO STORE lists them).
		bool Wearable(const CaptureWindow::PieceItem& a_item, bool a_wardrobe)
		{
			// On the Wardrobe page an item kept for the player's outfits is not either: its choice dresses
			// them at once, which never lends it (docs/wardrobe-storage.md §8.9).
			return a_item.unavailable.empty() && a_item.lentTo == 0 && a_item.copyOnly.empty() &&
			       !(a_wardrobe && (a_item.place == Place::kPlayer || !a_item.kept.empty()));
		}

		// The order a choice takes items of equal tempering in: the one the target wears, then theirs,
		// then a stored one (lent), then the player's (handed over).
		int PlaceRank(const CaptureWindow::PieceItem& a_item)
		{
			if (a_item.worn) {
				return 0;
			}
			switch (a_item.place) {
			case Place::kTarget:
				return 1;
			case Place::kStorage:
				return 2;
			default:
				return 3;
			}
		}

		// The rows of `a_piece`'s items the target may wear (Wearable), in PlaceRank's order.
		std::vector<int> WearableRows(const CaptureWindow::Piece& a_piece, bool a_wardrobe)
		{
			std::vector<int> rows;
			for (std::size_t i = 0; i < a_piece.items.size(); ++i) {
				if (Wearable(a_piece.items[i], a_wardrobe)) {
					rows.push_back(static_cast<int>(i));
				}
			}
			std::ranges::stable_sort(rows, {}, [&a_piece](int a_row) { return PlaceRank(a_piece.items[static_cast<std::size_t>(a_row)]); });
			return rows;
		}

		std::vector<StorageRules::Identity> ValuesOf(const CaptureWindow::Piece& a_piece, const std::vector<int>& a_rows)
		{
			std::vector<StorageRules::Identity> values;
			for (const int row : a_rows) {
				values.push_back(a_piece.items[static_cast<std::size_t>(row)].item);
			}
			return values;
		}

		// The row of `a_rows` a dressing puts on for designated item `a_designated` (as
		// StorageRules::DesignatedFor gives it); -1 for none.
		int PickedRow(const CaptureWindow::Piece& a_piece, const std::vector<int>& a_rows, const std::optional<StorageRules::Identity>& a_designated)
		{
			const auto picked = StorageRules::PickedFor(ValuesOf(a_piece, a_rows), a_designated);
			return picked ? a_rows[*picked] : -1;
		}

		// The most tempered row of `a_rows` of kind `a_kind`; -1 for none.
		int BestRow(const CaptureWindow::Piece& a_piece, const std::vector<int>& a_rows, const StorageRules::Identity& a_kind)
		{
			const auto best = StorageRules::BestOfKind(ValuesOf(a_piece, a_rows), a_kind);
			return best ? a_rows[*best] : -1;
		}

		// The first row of `a_piece`'s items matching `a_match`; -1 for none.
		template <class Match>
		int FirstRow(const CaptureWindow::Piece& a_piece, Match&& a_match)
		{
			const auto found = std::ranges::find_if(a_piece.items, a_match);
			return found != a_piece.items.end() ? static_cast<int>(found - a_piece.items.begin()) : -1;
		}

		std::string KindLabel(const CaptureWindow::Piece& a_piece, const StorageRules::Identity& a_kind)
		{
			return a_kind.name.empty() ? a_piece.name : a_kind.name;
		}

		// The entry of kind `a_kind`: the best item of it the target may wear, else one on loan to an
		// NPC it may be taken from, else greyed with the reason its item gives (`Worn by {0}.`, `Only
		// followers take items from the Wardrobe.`), or, for a kind no item stands for, that it could
		// not be found.
		KindEntry KindEntryOf(const CaptureWindow::Piece& a_piece, const std::vector<int>& a_wearable, const StorageRules::Identity& a_kind, bool a_wardrobe)
		{
			KindEntry entry{ .values = a_kind, .label = KindLabel(a_piece, a_kind) };
			entry.row = BestRow(a_piece, a_wearable, a_kind);
			const auto ofKind = [&](const CaptureWindow::PieceItem& a_item) {
				return StorageRules::Designates(a_kind, a_item.item) && !(a_wardrobe && a_item.place == Place::kPlayer);
			};
			if (entry.row < 0) {
				entry.lentRow = FirstRow(a_piece, [&](const CaptureWindow::PieceItem& a_item) { return ofKind(a_item) && a_item.unavailable.empty() && a_item.lentTo != 0; });
			}
			const int first = FirstRow(a_piece, ofKind);
			entry.shown = entry.row >= 0 ? entry.row : entry.lentRow >= 0 ? entry.lentRow :
			                                                                first;
			if (entry.row < 0 && entry.lentRow < 0) {
				const auto* item = first >= 0 ? &a_piece.items[static_cast<std::size_t>(first)] : nullptr;
				entry.reason = !item ? std::string{} : !item->unavailable.empty() ? item->unavailable :
				                                   a_wardrobe                     ? item->kept :
				                                                                    std::string{};
				if (entry.reason.empty()) {
					entry.reason = Strings::Get(Text::kSavedItemNotFound);
				}
			}
			return entry;
		}

		// AVAILABLE TO STORE (the Wardrobe page, for an NPC who borrows): the player's items of a kind
		// with a player enchantment or a name that no entry offers, a favorite and an item on loan to
		// the player left out (no Store takes them).
		std::vector<StoreEntry> StoreEntriesOf(const CaptureWindow::Piece& a_piece, const std::vector<StorageRules::Identity>& a_kinds)
		{
			std::vector<StoreEntry> store;
			for (std::size_t i = 0; i < a_piece.items.size(); ++i) {
				const auto& item = a_piece.items[i];
				const auto  ofItem = [&item](const StorageRules::Identity& a_kind) { return StorageRules::Designates(a_kind, item.item); };
				if (item.place != Place::kPlayer || item.favorite || !item.onLoan.empty() || StorageRules::IsPlainKind(item.item) || std::ranges::any_of(a_kinds, ofItem)) {
					continue;
				}
				const auto listed = std::ranges::find_if(store, [&](const StoreEntry& a_entry) { return ofItem(a_entry.values); });
				if (listed != store.end()) {
					listed->rows.push_back(static_cast<int>(i));
				} else {
					store.push_back({ .values = StorageRules::KindOf(item.item), .label = KindLabel(a_piece, item.item), .rows = { static_cast<int>(i) } });
				}
			}
			return store;
		}

		// The dropdown of `a_at` as the target's items and their row are now.
		// Contract: `a_at` names a piece of request.pieces and a row of request.assigned.
		ItemEntries EntriesOf(const State& a_state, const ItemDropdownAt& a_at)
		{
			using What = KindEntry::What;
			const auto&                           request = a_state.request;
			const auto&                           piece = request.pieces[a_at.piece];
			ItemEntries                           entries;
			const bool                            collection = a_at.chest != 0;
			const CaptureWindow::DesignatedItem*  outfitDefault = nullptr;
			std::optional<StorageRules::Identity> defaultKind;
			if (collection) {
				// The collection editor's choice is the collection's kind; the Dress page's, the kind of the
				// item its row shows.
				const int shown = a_at.editor ? -1 : CollectionItemOf(a_state, a_at.chest, a_at.piece);
				entries.designation = a_at.editor ? RepresentativeOf(a_state, a_at.chest, piece.armor) :
				                      shown >= 0  ? std::optional{ StorageRules::KindOf(piece.items[static_cast<std::size_t>(shown)].item) } :
				                                    std::nullopt;
			} else {
				entries.designation = OutfitRows::DesignationOf(request.assigned[a_at.row].row, a_at.outfit, piece.armor);
				outfitDefault = DesignatedFor(a_state, a_at.outfit, a_at.piece);
				defaultKind = outfitDefault ? std::optional{ outfitDefault->item } : std::nullopt;
			}
			const auto  wearable = WearableRows(piece, a_at.wardrobe);
			const bool  copies = !request.actorIsPlayer || !request.carriedOnly;  // where no item fits: an NPC's copy, the player's with Items and copies
			const auto& designation = entries.designation;
			const bool  designatesPlain = designation && StorageRules::IsPlainKind(*designation);
			auto&       list = entries.entries;

			if (!collection) {
				list.push_back({ .what = What::kOutfitDefault,
					.label = Strings::Get(Text::kUseOutfitDefault),
					.row = PickedRow(piece, wearable, defaultKind),
					.chosen = !designation,
					.outfitDefault = outfitDefault });
			}
			KindEntry plain{ .what = What::kNoEnchantment, .values = { .item = piece.armor }, .label = piece.name, .chosen = designatesPlain };
			plain.row = PickedRow(piece, wearable, std::nullopt);
			plain.shown = plain.row;
			if (plain.row < 0 && !copies) {
				plain.reason = Strings::Get(Text::kNoUnenchantedAvailable);
			}
			list.push_back(std::move(plain));

			// The kinds of the items the dropdown offers, and the row's and the outfit's own when no
			// item stands for them (a designation keeps its kind while it is away).
			std::vector<StorageRules::Identity> offered;
			for (const auto& item : piece.items) {
				if (!(a_at.wardrobe && item.place == Place::kPlayer)) {
					offered.push_back(item.item);
				}
			}
			auto kinds = StorageRules::KindsOf(offered);
			for (const auto& kept : { designation, defaultKind }) {
				if (kept && !StorageRules::IsPlainKind(*kept) && std::ranges::none_of(kinds, [&](const StorageRules::Identity& a_kind) { return StorageRules::Designates(a_kind, *kept); })) {
					kinds.push_back(StorageRules::KindOf(*kept));
				}
			}
			for (const auto& kind : kinds) {
				auto entry = KindEntryOf(piece, wearable, kind, a_at.wardrobe);
				entry.chosen = designation && !designatesPlain && StorageRules::Designates(*designation, kind);
				list.push_back(std::move(entry));
			}
			if (a_at.wardrobe && !request.actorIsPlayer && request.borrowsStored && request.onStoreItem) {
				entries.store = StoreEntriesOf(piece, kinds);
			}
			entries.choices = static_cast<std::size_t>(std::ranges::count_if(list, [](const KindEntry& a_entry) {
				return a_entry.what != What::kOutfitDefault && a_entry.reason.empty() && (a_entry.row >= 0 || a_entry.lentRow >= 0 || a_entry.what == What::kNoEnchantment);
			}));
			return entries;
		}

		// An outfit's opens with two choices or more, a kind to store, or a designation of the row's
		// to end (Use Outfit Default stays usable whatever the other entries); a collection's with two
		// choices or more, or in the editor with a kind recorded.
		bool Opens(const ItemDropdownAt& a_at, const ItemEntries& a_entries)
		{
			if (a_at.chest != 0) {
				return a_entries.choices >= 2 || (a_at.editor && a_entries.designation.has_value());
			}
			return a_entries.choices >= 2 || !a_entries.store.empty() || a_entries.designation.has_value();
		}

		// Opens of the entries of `a_at`, read once while the request stays as it is
		// (State::dropdownOpens): the rows ask every frame.
		bool OpensNow(const State& a_state, const ItemDropdownAt& a_at)
		{
			auto&      known = a_state.dropdownOpens;
			const auto found = std::ranges::find_if(known, [&a_at](const std::pair<ItemDropdownAt, bool>& a_known) {
				const auto& at = a_known.first;
				return at.piece == a_at.piece && at.outfit == a_at.outfit && at.row == a_at.row && at.wardrobe == a_at.wardrobe && at.chest == a_at.chest &&
				       at.editor == a_at.editor;
			});
			if (found != known.end()) {
				return found->second;
			}
			const bool opens = Opens(a_at, EntriesOf(a_state, a_at));
			known.emplace_back(a_at, opens);
			return opens;
		}

		// The index of `a_situation`'s row in request.assigned; nullopt for one it lacks.
		std::optional<std::size_t> RowIndexOf(const State& a_state, Situations::Situation a_situation)
		{
			const auto& situations = a_state.request.situations;
			const auto  found = std::ranges::find(situations, a_situation, &CaptureWindow::SituationInfo::situation);
			const auto  index = static_cast<std::size_t>(found - situations.begin());
			return found != situations.end() && index < a_state.request.assigned.size() ? std::optional{ index } : std::nullopt;
		}

		// --- Choosing ---------------------------------------------------------

		// The Dress page's choice: the row written at once, nobody dressed (Request::onDesignate).
		// Contract: the handler ends with SetOutfits or SetError, which ends the wait this starts.
		void SendChoice(State& a_state, const CaptureWindow::ItemDesignation& a_choice)
		{
			a_state.status = Status::kSaving;
			a_state.quietSave = true;
			a_state.error.clear();
			SKSE::GetTaskInterface()->AddTask([onDesignate = a_state.request.onDesignate, a_choice] { onDesignate(a_choice); });
		}

		// The Dress page's choice of an item row (-1: the piece's own, a copy or nothing): the piece
		// ticked on it, as a click on the row ticks it; it goes on with the ticks. The piece's own row
		// is listed beside its items while ticked (SortPieces).
		void ChooseOnDressPage(State& a_state, std::size_t a_piece, int a_row, const CaptureWindow::ItemDesignation& a_choice)
		{
			TickItemRow(a_state, InventoryPieces(a_state), a_piece, a_row);
			if (a_row < 0) {
				SortPieces(a_state);
			}
			SendChoice(a_state, a_choice);
		}

		// The Wardrobe page's choice: the row as the game has it with the designation, the page's
		// ticks of that row with it (ManageTicksSave's), saved as the Situations page saves a row,
		// which dresses the target at once; `a_recall`, an item on loan to an NPC, comes back first.
		// Contract: the handler writes the row first and changes nothing for a refused or failed write.
		void SaveWardrobeChoice(State& a_state, std::size_t a_row, const CaptureWindow::ItemDesignation& a_choice, std::vector<CaptureWindow::TickedItem> a_recall)
		{
			auto edited = a_state.request.assigned[a_row].row;
			if (a_state.manage.outfit >= 0 && ManagedOutfitId(a_state) == a_choice.outfit && SavesManageTicks(a_state) && TickRow(a_state, a_choice.outfit) == a_row) {
				OutfitRows::SetExcluded(edited, a_choice.outfit, a_state.manage.excluded);
			}
			OutfitRows::SetDesignation(edited, a_choice.outfit, a_choice.armor, a_choice.item);
			CaptureWindow::SituationSave save;
			save.rows.push_back({ .situation = a_choice.row, .row = std::move(edited) });
			save.recall = std::move(a_recall);
			HandTicksSave(a_state, std::move(save), ManagedPreview(a_state));
		}

		// The collection editor's choice: the kind recorded at once (Request::onChestRepresent), the
		// piece noted as chosen in this visit, whose leave stores an item of it.
		// Contract: the handler ends with SetOutfits or SetError, which ends the wait this starts.
		void SendRepresentative(State& a_state, const ItemDropdownAt& a_at, const StorageRules::Identity& a_kind)
		{
			auto& chosen = a_state.chest.chosen;
			if (std::ranges::find(chosen, a_at.piece) == chosen.end()) {
				chosen.push_back(a_at.piece);
			}
			a_state.status = Status::kSaving;
			a_state.quietSave = true;
			a_state.error.clear();
			SKSE::GetTaskInterface()->AddTask(
				[onRepresent = a_state.request.onChestRepresent, chest = a_at.chest, armor = a_state.request.pieces[a_at.piece].armor, a_kind] { onRepresent(chest, armor, a_kind); });
		}

		// A collection's choice: in the editor its kind; on the Dress page the tick alone, for that
		// wearing, an item on loan to an NPC after the word a tick on it asks (LentAsk), the piece's
		// own row for a copy.
		void ChooseForCollection(State& a_state, const ItemDropdownAt& a_at, const KindEntry& a_entry)
		{
			if (a_at.editor) {
				SendRepresentative(a_state, a_at, a_entry.values);
				return;
			}
			if (a_entry.row < 0 && a_entry.lentRow >= 0) {
				const auto& item = a_state.request.pieces[a_at.piece].items[static_cast<std::size_t>(a_entry.lentRow)];
				if (item.lentWorn) {
					a_state.lentAsk = LentAsk{ .piece = a_at.piece, .item = item.item, .lentTo = item.lentTo };
					a_state.openLentAsk = true;
					return;
				}
			}
			const int row = a_entry.row >= 0 ? a_entry.row : a_entry.lentRow;
			TickItemRow(a_state, InventoryPieces(a_state), a_at.piece, row);
			if (row < 0) {
				SortPieces(a_state);
			}
		}

		void Choose(State& a_state, const ItemDropdownAt& a_at, const KindEntry& a_entry)
		{
			if (a_at.chest != 0) {
				ChooseForCollection(a_state, a_at, a_entry);
				return;
			}
			const auto&                    piece = a_state.request.pieces[a_at.piece];
			CaptureWindow::ItemDesignation choice{ .outfit = a_at.outfit, .armor = piece.armor, .row = a_state.request.situations[a_at.row].situation };
			if (a_entry.what != KindEntry::What::kOutfitDefault) {
				choice.item = a_entry.values;
			}
			if (a_entry.row < 0 && a_entry.lentRow >= 0) {
				const auto& item = piece.items[static_cast<std::size_t>(a_entry.lentRow)];
				a_state.lentAsk = LentAsk{ .piece = a_at.piece, .item = item.item, .lentTo = item.lentTo, .designate = choice, .wardrobe = a_at.wardrobe };
				a_state.openLentAsk = true;
				return;
			}
			if (a_at.wardrobe) {
				SaveWardrobeChoice(a_state, a_at.row, choice, {});
			} else {
				ChooseOnDressPage(a_state, a_at.piece, a_entry.row, choice);
			}
		}

		// Store's request: one of the player's items with the values `a_item` (Request::onStoreItem).
		// Contract: the handler ends as onStore does, with SetOutfits or SetError.
		void RequestStoreItem(State& a_state, const StorageRules::Identity& a_item)
		{
			a_state.status = Status::kSaving;
			a_state.error.clear();
			SKSE::GetTaskInterface()->AddTask([onStoreItem = a_state.request.onStoreItem, a_item] { onStoreItem(a_item); });
		}

		// --- Popup ------------------------------------------------------------

		// The player's row of the piece's items with the values `a_item`; nullptr for none.
		const CaptureWindow::PieceItem* PlayerRowOf(const CaptureWindow::Piece& a_piece, const StorageRules::Identity& a_item)
		{
			const auto found = std::ranges::find_if(a_piece.items,
				[&a_item](const CaptureWindow::PieceItem& a_row) { return a_row.place == Place::kPlayer && StorageRules::SameItem(a_row.item, a_item); });
			return found != a_piece.items.end() ? &*found : nullptr;
		}

		// The question of which item a Store takes, over the dropdown: one row per item of the kind
		// the player has, the first chosen, then Store / Cancel (Escape). It closes once one of
		// them is no longer the player's (a reply read their items again).
		void DrawStoreWhichPopup(State& a_state)
		{
			if (!BeginModal(kStoreWhichPopup)) {
				return;
			}
			const auto& pieces = a_state.request.pieces;
			auto&       which = a_state.storeWhich;
			if (!which || which->piece >= pieces.size() || which->items.empty() ||
				std::ranges::any_of(which->items, [&](const StorageRules::Identity& a_item) { return !PlayerRowOf(pieces[which->piece], a_item); })) {
				which.reset();
				ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
				return;
			}
			const auto& piece = pieces[which->piece];
			ImGui::TextUnformatted(Strings::Get(Text::kStoreWhichItem));
			for (std::size_t k = 0; k < which->items.size(); ++k) {
				const auto& item = *PlayerRowOf(piece, which->items[k]);
				const auto  marks = ItemMarksOf(item);
				bool        ticked = which->chosen == k;
				ImGui::PushID(static_cast<int>(k));
				if (Theme::DropdownRow(item.name.c_str(), &ticked, false, { .icon = { piece.icon, piece.iconColor }, .marks = marks.Shown() })) {
					QueueMenuSound(kFocusSound);
					which->chosen = k;
				}
				if (const auto* hint = HoveredMarkText(marks)) {
					Theme::Tooltip(hint->c_str());
				}
				ImGui::PopID();
			}
			const char* storeLabel = Strings::Get(Text::kStore);
			const char* cancelLabel = Strings::Get(Text::kCancel);
			BeginButtonRow({ storeLabel, cancelLabel });
			const bool store = Theme::Button(storeLabel);
			ImGui::SameLine();
			const bool cancel = Theme::Button(cancelLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
			EndButtonRow();
			if (store || cancel) {
				QueueMenuSound(store ? kOkSound : kCancelSound);
				if (store) {
					RequestStoreItem(a_state, which->items[which->chosen]);
				}
				which.reset();
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		// Store on AVAILABLE TO STORE's row `a_entry`: the item at once when the player has one row of
		// the kind, else the question of which first.
		void StoreKind(State& a_state, std::size_t a_piece, const StoreEntry& a_entry)
		{
			if (a_entry.rows.size() == 1) {
				const auto& item = a_state.request.pieces[a_piece].items[static_cast<std::size_t>(a_entry.rows.front())];
				RequestStoreItem(a_state, item.item);
				return;
			}
			StoreWhich which{ .piece = a_piece };
			for (const auto row : a_entry.rows) {
				which.items.push_back(a_state.request.pieces[a_piece].items[static_cast<std::size_t>(row)].item);
			}
			a_state.storeWhich = std::move(which);
			a_state.openStoreWhich = true;
		}

		// An entry's row as DropdownRow draws it: the piece's icon before its label, Use Outfit
		// Default's in place of the label's "{0}" with the marks of the item the outfit designates
		// (no tempering: a designation has none), and the marks of the item the entry shows.
		struct EntryLook
		{
			Theme::RowIcon icon;
			PieceMarks     marks;
			PieceMarks     value;
			bool           inner = false;

			// Contract: spans into this look, which outlives the row drawn with it.
			Theme::DropdownRowLook Look() const
			{
				return inner ? Theme::DropdownRowLook{ .marks = marks.Shown(), .inner = &icon, .innerMarks = value.Shown() } :
				               Theme::DropdownRowLook{ .icon = icon, .marks = marks.Shown() };
			}
		};

		// The look of `a_entry`, its item's marks as its row shows them while the Dress page's tick
		// is on row `a_tickedRow` (-1 for none).
		EntryLook EntryLookOf(const CaptureWindow::Piece& a_piece, const KindEntry& a_entry, int a_tickedRow)
		{
			EntryLook look{ .icon = { a_piece.icon, a_piece.iconColor } };
			if (a_entry.shown >= 0) {
				look.marks = ItemMarksOf(a_piece.items[static_cast<std::size_t>(a_entry.shown)], a_entry.shown == a_tickedRow);
			}
			if (a_entry.what == KindEntry::What::kOutfitDefault) {
				look.inner = true;
				if (a_entry.outfitDefault) {
					look.value = PieceMarksOf(a_entry.outfitDefault->piece);
				}
			}
			return look;
		}

		// Use Outfit Default's tooltip: the item the outfit designates, its icon and name (the
		// armor's while it designates none), then its enchantment.
		void DrawOutfitDefaultTip(const CaptureWindow::Piece& a_piece, const KindEntry& a_entry)
		{
			const auto* item = a_entry.outfitDefault ? &a_entry.outfitDefault->piece : nullptr;
			Theme::BeginTooltip();
			Theme::IconText((item ? item->name : a_piece.name).c_str(), { a_piece.icon, a_piece.iconColor });
			if (item && !item->enchantment.empty()) {
				ImGui::TextUnformatted(item->enchantment.c_str());
			}
			Theme::EndTooltip();
		}

		// An entry's row (EntryLookOf), greyed with its reason, else on hover who has a kind only on
		// loan and that choosing it takes it from them, what Use Outfit Default wears, or what the
		// plain kind does. Returns true when clicked.
		bool DrawEntry(const CaptureWindow::Piece& a_piece, const KindEntry& a_entry, int a_tickedRow)
		{
			using What = KindEntry::What;
			const auto* shown = a_entry.shown >= 0 ? &a_piece.items[static_cast<std::size_t>(a_entry.shown)] : nullptr;
			const auto  look = EntryLookOf(a_piece, a_entry, a_tickedRow);
			bool        ticked = a_entry.chosen;
			ImGui::BeginDisabled(!a_entry.reason.empty());
			const bool clicked = Theme::DropdownRow(a_entry.label.c_str(), &ticked, false, look.Look());
			const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
			ImGui::EndDisabled();
			if (const auto* hint = HoveredMarkText(look.marks)) {
				Theme::Tooltip(hint->c_str());
			} else if (hovered && !a_entry.reason.empty()) {
				Theme::Tooltip(a_entry.reason.c_str());
			} else if (hovered && a_entry.row < 0 && a_entry.lentRow >= 0 && shown) {
				Theme::Tooltip((shown->holder + "\n" + Strings::Get(Text::kChoosingTakesIt)).c_str());
			} else if (hovered && a_entry.what == What::kOutfitDefault) {
				DrawOutfitDefaultTip(a_piece, a_entry);
			} else if (hovered && a_entry.what == What::kNoEnchantment) {
				Theme::Tooltip(Strings::Get(Text::kWearsUnenchanted));
			}
			return clicked;
		}

		// A row of AVAILABLE TO STORE's marks: those of its first item and the inventory mark after
		// them (`In your inventory.`, `a_inventory`).
		PieceMarks StoreMarksOf(const CaptureWindow::Piece& a_piece, const StoreEntry& a_entry, const std::string& a_inventory)
		{
			auto marks = ItemMarksOf(a_piece.items[static_cast<std::size_t>(a_entry.rows.front())]);
			if (marks.count < marks.marks.size()) {
				marks.marks[marks.count] = { Theme::HeadingIcon::kBackpack, TextRgb() };
				marks.texts[marks.count] = &a_inventory;
				++marks.count;
			}
			return marks;
		}

		// A row of AVAILABLE TO STORE: the piece's icon, its label greyed, its marks (StoreMarksOf),
		// and the link `Store` at its right end. Returns true when Store is clicked.
		bool DrawStoreRow(const CaptureWindow::Piece& a_piece, const StoreEntry& a_entry, const std::string& a_inventory)
		{
			const auto   marks = StoreMarksOf(a_piece, a_entry, a_inventory);
			const ImVec2 top = ImGui::GetCursorScreenPos();
			bool         ticked = false;
			ImGui::SetNextItemAllowOverlap();  // Store lies over its right end
			ImGui::BeginDisabled();
			Theme::DropdownRow(a_entry.label.c_str(), &ticked, false, { .icon = { a_piece.icon, a_piece.iconColor }, .marks = marks.Shown() });
			ImGui::EndDisabled();
			if (const auto* hint = HoveredMarkText(marks)) {
				Theme::Tooltip(hint->c_str());
			}
			// LineLink goes on the line of the item before it: a zero-wide item of the row's height at
			// the row's start makes that the row's line, so the link sits at its right end, centred on
			// it, and is the row's last item (no cursor left moved for ImGui to report).
			const float height = ImGui::GetItemRectMax().y - top.y;
			ImGui::SetCursorScreenPos(top);
			ImGui::Dummy(ImVec2(0.0f, height));
			return Theme::LineLink(Strings::Get(Text::kStore));
		}
	}

	std::optional<ItemDropdownAt> ItemDropdownFor(const State& a_state, std::size_t a_piece, std::uint32_t a_outfit, bool a_wardrobe)
	{
		const auto& request = a_state.request;
		if (!request.onDesignate || !ListsRealItems(a_state) || request.member || a_outfit == 0 || a_piece >= request.pieces.size()) {
			return std::nullopt;
		}
		const bool base = a_outfit == request.wornOutfit;
		if (!base && a_outfit != request.wornLayer) {
			return std::nullopt;
		}
		const auto  situation = base ? std::optional{ request.wornFor } : request.wornLayerFor;
		const auto  row = situation ? RowIndexOf(a_state, *situation) : std::nullopt;
		const auto* outfit = KnownOutfit(a_state, a_outfit);
		if (!row || !outfit || !OutfitRows::Holds(request.assigned[*row].row, a_outfit) || !HasPiece(*outfit, a_piece)) {
			return std::nullopt;
		}
		const ItemDropdownAt at{ .piece = a_piece, .outfit = a_outfit, .row = *row, .wardrobe = a_wardrobe };
		return OpensNow(a_state, at) ? std::optional{ at } : std::nullopt;
	}

	int WornItemOf(const State& a_state, std::size_t a_piece, std::uint32_t a_outfit, const OutfitRows::Row* a_row)
	{
		const auto& piece = a_state.request.pieces[a_piece];
		const auto* outfitDefault = DesignatedFor(a_state, a_outfit, a_piece);
		const auto  designated = StorageRules::DesignatedFor(a_row ? OutfitRows::DesignationOf(*a_row, a_outfit, piece.armor) : std::nullopt,
			outfitDefault ? std::optional{ outfitDefault->item } : std::nullopt);
		return PickedRow(piece, WearableRows(piece, true), designated);
	}

	std::optional<ItemDropdownAt> CollectionDropdownFor(const State& a_state, std::size_t a_piece, std::uint32_t a_chest, bool a_editor)
	{
		const auto& request = a_state.request;
		const int   chest = IndexOfChest(a_state, a_chest);
		if (!ListsRealItems(a_state) || chest < 0 || a_piece >= request.pieces.size() || (a_editor && !request.onChestRepresent) ||
			!std::ranges::binary_search(ChestAt(a_state, chest).pieces, a_piece)) {
			return std::nullopt;
		}
		const ItemDropdownAt at{ .piece = a_piece, .chest = a_chest, .editor = a_editor };
		return OpensNow(a_state, at) ? std::optional{ at } : std::nullopt;
	}

	std::optional<StorageRules::Identity> RepresentativeOf(const State& a_state, std::uint32_t a_chest, std::uint32_t a_armor)
	{
		const int chest = IndexOfChest(a_state, a_chest);
		if (chest < 0) {
			return std::nullopt;
		}
		const auto& kinds = ChestAt(a_state, chest).representatives;
		const auto  found = std::ranges::find(kinds, a_armor, &StorageRules::Identity::item);
		return found != kinds.end() ? std::optional{ *found } : std::nullopt;
	}

	int CollectionItemOf(const State& a_state, std::uint32_t a_chest, std::size_t a_piece)
	{
		const auto& piece = a_state.request.pieces[a_piece];
		const auto  rows = WearableRows(piece, false);  // as a tick takes them at once (TickableAtOnce)
		if (const auto kind = RepresentativeOf(a_state, a_chest, piece.armor)) {
			if (const int best = BestRow(piece, rows, *kind); best >= 0) {
				return best;
			}
		}
		if (const int plain = PickedRow(piece, rows, std::nullopt); plain >= 0) {
			return plain;
		}
		const auto values = ValuesOf(piece, rows);
		const auto best = std::ranges::max_element(values, {}, &StorageRules::Identity::health);  // the first of equals
		return best != values.end() ? rows[static_cast<std::size_t>(best - values.begin())] : DefaultItemOf(piece);
	}

	bool IsItemDropdownOpen(const State& a_state, const ItemDropdownAt& a_at)
	{
		const auto& open = a_state.itemDropdown;
		return open && SameDropdown(*open, a_at);
	}

	void ClickItemDropdown(State& a_state, ItemDropdownAt a_at)
	{
		// A press on the arrow of the dropdown open closed it as it began (a click outside it): this
		// click leaves it closed.
		const auto closed = std::exchange(a_state.itemDropdownClosedByPress, std::nullopt);
		if (closed && SameDropdown(*closed, a_at)) {
			return;
		}
		QueueMenuSound(kFocusSound);
		a_at.min = ImGui::GetItemRectMin();
		a_at.max = ImGui::GetItemRectMax();
		a_state.itemDropdown = a_at;
		a_state.openItemDropdown = true;
		a_state.storeWhich.reset();
	}

	// Contract: in the page's ID scope (the Dress page's, the Wardrobe page's), the same every frame
	// while it is open, after the rows whose arrows open it.
	void DrawItemDropdown(State& a_state)
	{
		if (a_state.itemDropdownClosedByPress && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
			a_state.itemDropdownClosedByPress.reset();  // that press ended elsewhere
		}
		if (!a_state.itemDropdown) {
			return;
		}
		const auto  at = *a_state.itemDropdown;
		const auto& request = a_state.request;
		const bool  rowGone = at.chest == 0 && (at.row >= request.assigned.size() || at.row >= request.situations.size());
		if (at.piece >= request.pieces.size() || rowGone || (at.chest != 0 && IndexOfChest(a_state, at.chest) < 0)) {
			a_state.itemDropdown.reset();
			return;
		}
		if (std::exchange(a_state.openItemDropdown, false)) {
			Theme::OpenRowDropdown(kItemDropdown);
		}
		const auto&       piece = request.pieces[at.piece];
		const auto        entries = EntriesOf(a_state, at);
		const std::string inventory = Strings::Get(Text::kInYourInventory);
		Theme::PushSmallFont();  // LineLink's
		const float linkWidth = ImGui::CalcTextSize(Strings::Get(Text::kStore)).x;
		ImGui::PopFont();
		float width = 0.0f;
		for (const auto& entry : entries.entries) {
			const auto look = EntryLookOf(piece, entry, -1);
			width = (std::max)(width, Theme::DropdownRowWidth(entry.label.c_str(), false, look.Look()));
		}
		const Theme::RowIcon icon{ piece.icon, piece.iconColor };
		for (const auto& entry : entries.store) {
			const auto marks = StoreMarksOf(piece, entry, inventory);
			width = (std::max)(width, Theme::DropdownRowWidth(entry.label.c_str(), false, { .icon = icon, .marks = marks.Shown() }) + ImGui::GetStyle().ItemSpacing.x + linkWidth);
		}
		// The Dress page's item row ticked for the piece; as the Wardrobe page's and the collection
		// editor's choices stand, nothing moves.
		const bool                 dressPage = !at.wardrobe && !at.editor && a_state.pieceTicked && at.piece < a_state.pieceItem.size();
		const int                  tickedRow = dressPage && a_state.pieceTicked[at.piece] ? a_state.pieceItem[at.piece] : -1;
		const bool                 open = Theme::BeginRowDropdown(kItemDropdown, at.min.x, at.min.y, at.max.x, at.max.y, width);
		std::optional<std::size_t> picked;
		std::optional<std::size_t> stored;
		if (open) {
			for (std::size_t i = 0; i < entries.entries.size(); ++i) {
				ImGui::PushID(static_cast<int>(i));
				if (DrawEntry(piece, entries.entries[i], tickedRow)) {
					picked = i;
				}
				ImGui::PopID();
			}
			if (!entries.store.empty()) {
				Theme::LabelText(Strings::Get(Text::kAvailableToStore));
				for (std::size_t i = 0; i < entries.store.size(); ++i) {
					ImGui::PushID(static_cast<int>(entries.entries.size() + i));
					if (DrawStoreRow(piece, entries.store[i], inventory)) {
						stored = i;
					}
					ImGui::PopID();
				}
			}
			if (std::exchange(a_state.openStoreWhich, false)) {
				ImGui::OpenPopup(kStoreWhichPopup);
			}
			DrawStoreWhichPopup(a_state);
			if (picked) {
				ImGui::CloseCurrentPopup();
			}
		}
		Theme::EndRowDropdown(open);
		if (!open) {
			if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
				a_state.itemDropdownClosedByPress = at;
			}
			a_state.itemDropdown.reset();
			a_state.storeWhich.reset();
			return;
		}
		if (picked) {
			QueueMenuSound(kOkSound);
			a_state.itemDropdown.reset();
			Choose(a_state, at, entries.entries[*picked]);
		} else if (stored) {
			QueueMenuSound(kOkSound);
			StoreKind(a_state, at.piece, entries.store[*stored]);
		}
	}

	void ChooseLentItem(State& a_state, const LentAsk& a_ask, int a_row)
	{
		const auto& choice = *a_ask.designate;
		if (!a_ask.wardrobe) {
			ChooseOnDressPage(a_state, a_ask.piece, a_row, choice);
			return;
		}
		const auto row = RowIndexOf(a_state, choice.row);
		if (!row) {
			return;
		}
		const auto& item = a_state.request.pieces[a_ask.piece].items[static_cast<std::size_t>(a_row)];
		SaveWardrobeChoice(a_state, *row, choice, { { .piece = a_ask.piece, .item = item.item, .place = item.place, .lentTo = item.lentTo, .worn = item.lentWorn } });
	}
}
